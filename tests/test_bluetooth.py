"""Bluetooth: our compiled driver together with the chip's real ROM and a pretend radio.

The radio only does what we believe the real one does: it has a clock, a timer and a list of orders, and says "done"
after each order. Checked: the watch's name and address go out at the right moments, memory stays in its own area,
switching off and on again works, and a radio that does not answer gives an error instead of a freeze. Then a pretend
phone connects, looks for the service and talks like the Mibro app.
"""

import struct
import subprocess
import sys

from emulator import BUILD, PRIVATE
from unicorn import *
from unicorn.arm_const import *


def aes(key, data):
    """AES-128 of one block: what the radio's own encryption part does."""

    def twice(x):
        return x << 1 ^ (x >> 7) * 0x11B

    box, p, q = [0x63] * 256, 1, 1
    while True:
        p ^= twice(p)
        q ^= q << 1
        q ^= q << 2
        q = (q ^ q << 4) & 0xFF
        q ^= (q >> 7) * 0x09
        x = q
        for shift in range(1, 5):
            x ^= (q << shift | q >> 8 - shift) & 0xFF
        box[p] = x ^ 0x63
        if p == 1:
            break
    k, rc, state = list(key), 1, [a ^ b for a, b in zip(data, key, strict=True)]
    for turn in range(10):
        t = [box[k[13]] ^ rc, box[k[14]], box[k[15]], box[k[12]]]
        rc = twice(rc)
        for i in range(16):
            k[i] ^= t[i] if i < 4 else k[i - 4]
        state = [box[state[(i + 4 * (i % 4)) % 16]] for i in range(16)]
        if turn < 9:
            mixed = []
            for c in range(0, 16, 4):
                a = state[c : c + 4]
                every = a[0] ^ a[1] ^ a[2] ^ a[3]
                mixed += [a[i] ^ every ^ twice(a[i] ^ a[(i + 1) % 4]) for i in range(4)]
            state = mixed
        state = [a ^ b for a, b in zip(state, k, strict=True)]
    return bytes(state)


def secret(key, data):
    """The same, lowest byte first, as Bluetooth writes keys."""
    return aes(key[::-1], data[::-1])[::-1]


assert aes(bytes(range(16)), bytes.fromhex("00112233445566778899aabbccddeeff")).hex() == (
    "69c4e0d86a7b0430d8cdb78070b4c55a"
)

ROM, RAM, IP, AIR = 0x08000000, 0x20000000, 0x41300000, 0x41310000
END = 0x10000000  # code "returns" to here
ADDRESS = bytes.fromhex("665544332211")
CLOCK = 128  # processor steps in a microsecond
OFF, STARTING, VISIBLE, FAILED, CONNECTED = range(5)

names = subprocess.run(["llvm-nm", str(BUILD / "os.elf")], capture_output=True, text=True, check=True).stdout
SYMBOL = {line.split()[2]: int(line.split()[0], 16) for line in names.splitlines() if len(line.split()) == 3}


class Watch:
    def __init__(self, radio_works=True, address=ADDRESS, repairs_work=True):
        self.repairs_work = repairs_work
        self.works, self.steps, self.pending, self.orders, self.sent = radio_works, 0, 0, [], []
        self.latched, self.lowest, self.outside = 0, RAM + 0x40000, set()
        self.enabled, self.phone, self.tuned, self.unclocked = 0, None, False, 0
        self.keys = []
        self.uc = uc = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
        uc.ctl_set_cpu_model(UC_CPU_ARM_CORTEX_M4)
        for start, size in (
            (0, 0x1000),
            (ROM, 0x40000),
            (RAM, 0x40000),
            (END, 0x1000),
            (0x40000000, 0x2000000),
            (0xE0000000, 0x100000),
        ):
            uc.mem_map(start, size)
        uc.mem_write(ROM, (PRIVATE / "chip_rom.bin").read_bytes())
        # chip_rom.bin was read while the original's repairs were on: they hide the first instruction of five routines.
        # The rest of each routine shows what it must be.
        for at, first in (
            (0x08036AC4, "2de9f74f"),  # push {r0-r2, r4-r11, lr}
            (0x08036E32, "2de9f04f"),  # push {r4-r11, lr}
            (0x08017176, "70b50446"),  # push {r4-r6, lr}; mov r4, r0
            (0x0801BC10, "2de9f047"),  # push {r4-r10, lr}
        ):
            uc.mem_write(at, bytes.fromhex(first))
        uc.reg_write(UC_ARM_REG_SP, 0x2003E740)
        uc.emu_start(0x08038F85, 0x080003CE)  # the ROM fills its own memory, as at every start
        for name, at in (("data", 0x20000400), ("code", 0x20028C00), ("far", 0x20038B00)):
            uc.mem_write(at, (BUILD / f"{name}.bin").read_bytes())
        uc.mem_write(0x20037C83, address)
        uc.mem_write(0xE000ED88, struct.pack("<I", 0xF << 20))
        # what the original leaves behind: helpers that are gone, and five repairs that point to them
        uc.mem_write(0x2003ECE8, struct.pack("<12I", *[0x00023001] * 12))
        uc.mem_write(0x40008000, struct.pack("<I", 31))
        uc.hook_add(UC_HOOK_MEM_READ, self.read, begin=0x40000000, end=0xE00FFFFF)
        uc.hook_add(UC_HOOK_MEM_WRITE, self.write, begin=0x40000000, end=0xE00FFFFF)
        uc.hook_add(UC_HOOK_MEM_WRITE, self.write_ram, begin=RAM, end=RAM + 0x3FFFF)
        uc.hook_add(UC_HOOK_BLOCK, self.block)

    def word(self, at):
        return struct.unpack("<I", self.uc.mem_read(at, 4))[0]

    def put(self, at, value):
        self.uc.mem_write(at, struct.pack("<I", value & 0xFFFFFFFF))

    def half_slots(self):  # the radio's clock: steps of 312.5 us
        return self.steps * 2 // (CLOCK * 625)

    def block(self, uc, at, size, _):
        self.steps += size // 2
        self.lowest = min(self.lowest, uc.reg_read(UC_ARM_REG_SP))

    def write_ram(self, uc, access, at, size, value, _):
        """Nothing but the driver's own memory, the stack and the ROM's memory may change."""
        ours = SYMBOL["far_start"] <= at < 0x2003DF00 or 0x20037CC0 <= at < 0x20038AF0
        ours |= 0x20037B80 <= at < 0x20037C00  # the key, and tables that nobody clears
        variables = SYMBOL["bss_start"] <= at < SYMBOL["bss_end"]
        if not (ours or variables or 0x2003E740 <= at < 0x2003FFD0):
            self.outside.add(at)

    def read(self, uc, access, at, size, value, _):
        if at == 0xE000E018:  # SysTick, counts down
            self.steps += 8
            self.put(at, -self.steps & 0xFFFFFF)
        elif at in (IP, IP + 0x1C) and self.works:
            self.put(IP, self.word(IP) & 0x7FFFFFFF)
            self.put(IP + 0x1C, self.half_slots() & 0xFFFFFFF)
            self.put(IP + 0x20, 624 - self.steps * 2 // CLOCK % 625)
        elif at == IP + 0x10:
            self.put(at, self.pending)
        elif at == 0x400E0000:  # its slow timer takes over new settings
            self.put(at, self.word(at) & ~0x1000000)
        elif at == 0x4000100C and self.repairs_work:  # a request that the chip takes over
            self.put(at, 0 if self.word(at) == 8 else 0x10)

    def write(self, uc, access, at, size, value, _):
        value &= 0xFFFFFFFF
        if at == IP + 0x18:
            self.pending &= ~value
        elif at == IP and value & 0x8000000:  # "interrupt me"
            self.orders.append(None)
        elif at == IP + 0xB0 and value & 1:  # encrypt a block
            place = AIR + self.word(IP + 0xC4)
            key = bytes(self.uc.mem_read(IP + 0xB4, 16))
            self.uc.mem_write(place + 16, secret(key, bytes(self.uc.mem_read(place, 16))))
            self.keys.append(key)
            self.orders.append("encrypted")
        elif at == IP + 0x100 and value >> 31:
            self.orders.append(value & 15)
        elif (
            at >> 16 == 0x400A and at not in (0x400A00D0, 0x400A0030) and at < 0x400A2000
        ):  # not the converter
            self.tuned = True
        elif at in (0xE000E100, 0xE000E104):
            self.enabled |= value << (at & 4) * 8

    def call(self, at):
        self.uc.reg_write(UC_ARM_REG_SP, 0x20038AF0)
        self.uc.reg_write(UC_ARM_REG_LR, END | 1)
        self.uc.emu_start(at | 1, END, count=3_000_000)
        assert self.uc.reg_read(UC_ARM_REG_PC) == END, f"stuck at {self.uc.reg_read(UC_ARM_REG_PC):x}"

    def interrupt(self, bit):
        if self.word(IP + 0x0C) >> bit & 1:
            self.pending |= 1 << bit
            self.call(self.word(0x20038B00 + 16 * 4))  # through our own interrupt table
            self.lowest_interrupt()

    def lowest_interrupt(self):
        while self.word(0xE000ED04) >> 28 & 1:
            self.put(0xE000ED04, 0)
            self.call(self.word(0x20038B00 + 14 * 4))

    def state(self):
        return self.word(SYMBOL["bt_state"]), self.word(SYMBOL["bt_why"])

    def run(self, seconds, every_ms=16):
        """Time passes: interrupts at their moment, our main loop every now and then."""
        end = self.steps + int(seconds * 1e6 * CLOCK)
        while self.steps < end:
            loop_at = self.steps + every_ms * 1000 * CLOCK
            self.put(SYMBOL["now"], self.steps // (CLOCK * 1000))
            self.call(SYMBOL["bt_work"])
            self.lowest_interrupt()
            while True:
                if self.orders:
                    order = self.orders.pop(0)
                    if order == "encrypted":
                        self.interrupt(7)
                    elif order is None:
                        self.put(IP, self.word(IP) & ~0x8000000)
                        self.interrupt(12)
                    else:
                        self.transmit(order)
                    continue
                enabled = self.word(IP + 0x0C)
                timers = [
                    (self.word(IP + at) - self.half_slots()) & 0xFFFFFFF
                    for at, bit in ((0xE4, 9), (0xE8, 10), (0xEC, 11))
                    if enabled >> bit & 1
                ]
                bits = [bit for bit in (9, 10, 11) if enabled >> bit & 1]
                wait = min(timers, default=1 << 28)
                wait = 0 if wait > 1 << 27 and timers else wait
                at = max(self.steps, (self.half_slots() + wait) * 625 * CLOCK // 2 + 100)
                if not timers or at > loop_at:
                    break
                self.steps = at
                self.interrupt(bits[timers.index(min(timers))])
            self.steps = max(self.steps, loop_at)

    def transmit(self, order):
        entry = AIR + 16 * order
        status, low, high = struct.unpack("<3H", self.uc.mem_read(entry, 6))
        at = low | high << 16
        assert 0 <= (at - self.half_slots()) & 0xFFFFFFF < 1 << 20, "order for the past"
        self.sent.append(at)
        power = self.word(0x400A00D0) & 0x21E18 == 0x21E18 and self.word(0x400A0030) & 4
        self.unclocked += bool(self.word(0x40001074) | self.word(0x4000107C)) or not power
        self.steps = max(self.steps, (at * 625 // 2 + 3000) * CLOCK)
        if self.phone:
            place = self.half(entry + 8) * 2
            if self.phone.event((place - 0x14E) // 90, at):
                self.interrupt(2)  # received
                self.interrupt(1)  # sent
        self.uc.mem_write(entry, struct.pack("<H", status & ~0x38 | 3 << 3))
        self.interrupt(5)

    def half(self, at):
        return struct.unpack("<H", self.uc.mem_read(at, 2))[0]

    def put_half(self, at, *values):
        self.uc.mem_write(at, struct.pack(f"<{len(values)}H", *values))

    def receive(self, activity, at, header, data):
        """A packet from the air: into the next free place of the radio's memory."""
        place = AIR + 0x682 + 20 * self.uc.mem_read(0x2003F884 + 0xD8, 1)[0]
        assert not self.half(place) >> 15, "no free place for a packet"
        self.uc.mem_write(AIR + self.half(place + 18), data)
        clock = (at & 0xFFFF, at >> 16)
        self.put_half(place + 2, 0, header | len(data) << 8, 0x40, *clock, 300 | activity << 11, 0, 0)
        self.put_half(place, self.half(place) | 0x8000)


class Phone:
    """Connects to the first advert, then swaps packets with the watch at every connection event."""

    INTERVAL = 24  # x 1.25 ms

    def __init__(self, watch):
        self.w, self.first, self.out, self.got, self.control, self.leaving = watch, None, [], [], [], False
        watch.phone, self.encrypted = self, None
        self.agrees = False  # to calmer visits
        self.wish, self.change, self.visits = (
            None,
            None,
            0,
        )  # calmer visits: asked for, and from which visit on

    def event(self, activity, at):
        w, place = self.w, AIR + 0x14E + 90 * activity
        if w.half(place) & 31 != 3:  # an advert
            if self.first is None:
                times = struct.pack("<BHHHH", 2, 5, self.INTERVAL, 0, 400)
                w.receive(
                    activity,
                    at + 1,
                    5,
                    bytes(6) + ADDRESS + bytes.fromhex("d6be898e112233") + times + b"\xff" * 4 + b"\x1f\x25",
                )
                self.first = at + 3 + 4 + 5 * 4
            return
        if self.leaving:
            return
        step = self.INTERVAL * 4
        turn = round((at - self.first) / step)
        self.visits += 1
        if self.change is not None and turn >= self.change:  # the new rhythm begins here
            self.first, self.change = self.first + self.change * step, None
            self.INTERVAL = self.wish[1]
            step = self.INTERVAL * 4
            turn = round((at - self.first) / step)
        anchor = self.first + turn * step
        assert abs(anchor - at) < 12, f"the watch listens {(at - anchor) * 0.3125} ms beside the moment"
        kind, data = self.out.pop(0) if self.out else (1, b"")
        check_bytes = 4 if self.encrypted == "06" else 0  # follow every packet; the radio checks them
        w.receive(activity, anchor, kind, data + bytes(check_bytes if data else 0))
        order = w.half(place + 0x16A - 0x14E)
        while not w.half(AIR + order) >> 15:
            following, header, start = struct.unpack("<3H", w.uc.mem_read(AIR + order, 6))
            packet = bytes(w.uc.mem_read(AIR + start, (header >> 8) - (check_bytes if header >> 8 else 0)))
            if header & 3 == 3:
                self.control.append((3, packet))
            elif not self.asked(packet):
                self.got.append((header & 3, packet))
            w.put_half(AIR + order, following | 0x8000)
            order = following & 0x7FFF
        w.put_half(place + 0x16A - 0x14E, order)
        for _, packet in self.control:
            if packet[0] in (0x08, 0x0E):  # what can you do?
                self.out.append((3, b"\x09" + bytes(8)))
            elif packet[0] == 0x0C:
                self.out.append((3, bytes.fromhex("0c0900000000")))
            elif packet[0] == 5:  # the watch starts to encrypt, so do we
                self.out.append((3, b"\x06"))
            elif packet[0] in (6, 0x0D, 0x11):
                self.encrypted = packet[:1].hex()
            elif packet[0] == 0x0F:  # the watch would like calmer visits
                self.wish = struct.unpack("<4H", packet[1:9])
                if not self.agrees:
                    self.out.append((3, bytes.fromhex("110f3b")))
                    continue
                self.change = turn + 6
                self.out.append(
                    (3, struct.pack("<BBHHHHH", 0, 2, 0, self.wish[1], 0, self.wish[3], self.change))
                )
            elif packet[0] == 0x14:
                self.out.append((3, bytes.fromhex("151b0048011b004801")))
        self.control.clear()
        return True

    def tell(self, *packets, channel=4):
        self.out += [(2, struct.pack("<HH", len(p), channel) + p) for p in packets]

    def asked(self, packet):
        """The watch may ask the phone too. This phone has nothing to offer."""
        if packet[2:4] == b"\x04\x00" and packet[4] in (2, 4, 6, 8, 10, 0x12):
            self.tell(b"\x01" + packet[4:7] + b"\x0a")
            return True
        return False

    def say(self, request, seconds=0.3, channel=4):
        """Sends one request; gives back everything the watch says in that time."""
        self.got.clear()
        self.out.append((2, struct.pack("<HH", len(request), channel) + request))
        self.w.run(seconds)
        answers, whole = [], b""
        for kind, packet in self.got:
            whole = packet if kind == 2 else whole + packet
            if len(whole) >= 4 and len(whole) == 4 + struct.unpack("<H", whole[:2])[0]:
                assert whole[2] == channel, whole.hex()
                answers.append(whole[4:])
        return answers


class IPhone(Phone):
    """Has notifications, but only for a watch that is paired (Apple Notification Center Service)."""

    NAME = bytes.fromhex("d0002d121e4b0fa4994eceb531f40579")
    KINDS = {
        0x20: bytes.fromhex("0028"),
        0x21: bytes.fromhex("0328"),
        0x22: bytes.fromhex("bd1da299e625588cd94201630d12bf9f"),  # what is new
        0x23: bytes.fromhex("0229"),
        0x24: bytes.fromhex("0328"),
        0x25: bytes.fromhex("d9d9aafdbd9b2198a849e145f3d8d169"),  # questions
        0x26: bytes.fromhex("0328"),
        0x27: bytes.fromhex("fb7b7cce6ab344beb54bd624e9c6ea22"),  # answers
        0x28: bytes.fromhex("0229"),
    }

    def __init__(self, watch, hidden=0):
        super().__init__(watch)
        self.hidden = hidden  # so many searches find nothing
        self.silent = False  # does not answer questions
        self.allowed = True  # did its owner tap "Allow"? If not, it says yes to listening and forgets it
        self.on, self.wants_pairing, self.news, self.questions = [], 0, {}, []

    def asked(self, packet):
        channel, data = packet[2], packet[4:]
        if channel == 6 and data[0] == 0x0B:
            self.wants_pairing += 1
            return True
        if channel != 4 or data[0] not in (2, 4, 6, 8, 10, 0x12):
            return False
        no = b"\x01" + data[:3]
        if data[0] == 6 and self.hidden:
            self.hidden -= 1
            self.tell(no + b"\x0a")
        elif data[0] == 6:
            first, last, kind = struct.unpack("<HHH", data[1:7])
            here = kind == 0x2800 and data[7:] == self.NAME and first <= 0x20 <= last
            self.tell(bytes.fromhex("0720002800") if here else no + b"\x0a")
        elif data[0] == 4:
            first, last = struct.unpack("<HH", data[1:5])
            left = [(at, kind) for at, kind in self.KINDS.items() if first <= at <= last]
            same = []
            for at, kind in left[: 5 if left and len(left[0][1]) == 2 else 1]:
                if len(kind) != len(left[0][1]):
                    break
                same.append(struct.pack("<H", at) + kind)
            self.tell(bytes([5, 1 if len(left[0][1]) == 2 else 2]) + b"".join(same) if left else no + b"\x0a")
        elif data[0] == 0x12 and self.encrypted != "06":
            self.tell(no + b"\x05")
        elif data[0] == 0x12:
            at, value = data[1] | data[2] << 8, data[3:]
            self.tell(b"\x13")
            if at == 0x25:
                self.questions.append(value)
                if not self.silent:
                    self.answer(value)
            else:
                assert value in (b"\x01\x00", b"\x00\x00")
                self.on = [a for a in self.on if a != at] + [at] * (value[0] and self.allowed)
        else:
            self.tell(no + b"\x06")
        return True

    def answer(self, question):
        assert question[0] == 0 and question[5:] == bytes.fromhex("00012000037800"), question.hex()
        whole = question[:5]
        for kind, words in zip((0, 1, 3), self.news[question[1:5]], strict=True):
            whole += struct.pack("<BH", kind, len(words)) + words
        self.tell(*(b"\x1b\x27\x00" + whole[i : i + 20] for i in range(0, len(whole), 20)))

    def notify(self, number, app, title, words, flags=0, category=4, kind=0):
        number = struct.pack("<I", number)
        self.news[number] = (app.encode(), title.encode(), words.encode())
        if 0x23 in self.on:
            self.tell(b"\x1b\x22\x00" + bytes([kind, flags, category, 1]) + number)


def check(text, ok):
    print("  ok " if ok else "WRONG", text)
    if not ok:
        sys.exit(1)


w = Watch()  # the watchdog is also a routine of the ROM
DOG, LOAD, LEFT, SWITCHES = 0x400F0000, 0x400F0018, 0x400F001C, 0x400E0024


def reload_dog(uc, access, at, size, value, _):
    """As seen on the watch: a new number alone does nothing, bit 3 of +14 puts it in the counter."""
    if value & 8:
        w.put(LEFT, w.word(LOAD))


w.uc.hook_add(UC_HOOK_MEM_WRITE, reload_dog, begin=DOG + 0x14, end=DOG + 0x14)
w.put(DOG, 0x80)  # ready
w.put(SWITCHES, 1 << 27)
w.call(SYMBOL["watchdog_start"])
check("watchdog: 16 seconds, and on", w.word(LEFT) == 16 * 32768 and w.word(DOG + 0x14) & 9 == 9)
check("watchdog: no longer paused", not w.word(SWITCHES) >> 27 & 1)
for second in range(1, 41):
    w.put(LEFT, w.word(LEFT) - 32768)
    w.put(SYMBOL["now"], second * 1000)
    w.call(SYMBOL["watchdog_feed"])
    assert w.word(LEFT) > 14 * 32768, f"WRONG watchdog: not fed after {second} s"
check("watchdog: fed for 40 seconds", True)

w = Watch()
w.call(SYMBOL["bt_start"])
check("the original's tuning of the radio stays", not w.tuned)
check("the analog part has its clock and power at every advert", w.unclocked == 0)

other = Watch()
other.put(0x40001074, 1)
other.put(0x4000107C, 1)
other.call(SYMBOL["bt_start"])
other.run(0.5)
other.call(SYMBOL["battery_raw"])  # shares the clock
other.sent.clear()
other.run(1)
check("measuring the battery leaves the radio's clock on", len(other.sent) > 3 and other.unclocked == 0)
other.call(SYMBOL["bt_stop"])
other.call(SYMBOL["battery_raw"])
check("without Bluetooth the clock goes off", other.word(0x40001074) == other.word(0x4000107C) == 1)
check("starting", w.state() == (STARTING, 0))
w.run(0.2)
check("visible", w.state() == (VISIBLE, 0))
w.sent.clear()
w.run(10)
gaps = [(b - a) * 0.3125 for a, b in zip(w.sent, w.sent[1:], strict=False)]
print(f"      {len(w.sent)} adverts in 10 s, {min(gaps):.1f} to {max(gaps):.1f} ms apart")
check("an advert every 200 to 210 ms", len(w.sent) >= 47 and min(gaps) >= 200 and max(gaps) <= 211)
air = bytes(w.uc.mem_read(AIR, 0x4000))
check("the name is in the advert", bytes([2, 1, 6, 10, 9]) + b"Mibro Air" in air)
check("the watch's own address is used", ADDRESS in air)
check("only the interrupts we have a routine for", not w.enabled & ~0x81)
check("no other memory touched", not w.outside)
used = 0x20038AF0 - w.lowest
print(f"      deepest stack: {used} bytes")
check("the stack stays small", used < 1500)
w.run(3, every_ms=300)
check("a slow main loop does no harm", w.state() == (VISIBLE, 0))

w.call(SYMBOL["bt_stop"])
w.sent.clear()
w.orders.clear()
w.run(1)
check("off: silent", w.state()[0] == OFF and not w.sent)
w.call(SYMBOL["bt_start"])
w.run(2)
check("on again", w.state() == (VISIBLE, 0) and len(w.sent) >= 8)

w = Watch(radio_works=False)
w.call(SYMBOL["bt_start"])
check("a radio without answer: code 2, no freeze", w.state() == (FAILED, 2))
w = Watch()
w.call(SYMBOL["bt_start"])
w.run(0.1)
phone = Phone(w)
phone.agrees = True
w.run(9)
check("the first ten seconds: as the phone likes", phone.wish is None)
w.run(3)
check("then the watch asks for calmer visits", phone.wish == (144, 156, 0, 500))
phone.visits = 0
w.run(10)
print(f"      {phone.visits} visits in 10 s (it was 333)")
check("and follows the new rhythm", w.state()[0] == CONNECTED and 45 <= phone.visits <= 55)
answer = phone.say(struct.pack("<BHHH", 0x10, 1, 0xFFFF, 0x2800), 1)
check("it still answers", answer and answer[0][0] == 0x11)
check("no other memory touched", not w.outside)
w = Watch(repairs_work=False)
w.call(SYMBOL["bt_start"])
check("repairs that stay on: code 4, no freeze", w.state() == (FAILED, 4))
w = Watch(address=bytes(6))
w.call(SYMBOL["bt_start"])
check("no address: code 1", w.state() == (FAILED, 1))

w = Watch()
w.call(SYMBOL["bt_start"])
w.run(0.1)
phone = Phone(w)
w.run(1)
check("a phone connects", w.state()[0] == CONNECTED)
found, start = {}, 1
while True:
    answer = phone.say(struct.pack("<BHHH", 0x10, start, 0xFFFF, 0x2800))
    if not answer or answer[0][0] != 0x11:
        break
    size = answer[0][1]
    for i in range(2, len(answer[0]), size):
        low, high = struct.unpack("<HH", answer[0][i : i + 4])
        found[answer[0][i + 4 : i + size][::-1].hex()] = (low, high)
    start = high + 1
UART = "6e40000{}b5a3f393e0a9e50e24dcca9e"
check("it finds the service", UART.format(1) in found)
low, high = found[UART.format(1)]
places, start = {}, low
while True:
    answer = phone.say(struct.pack("<BHHH", 8, start, high, 0x2803))
    if not answer or answer[0][0] != 9:
        break
    at, kind, value = struct.unpack("<HBH", answer[0][2:7])
    places[answer[0][7:][::-1].hex()] = (value, kind)
    start = at + 1
check(
    "and the two places in it",
    {name: kind for name, (_, kind) in places.items()} == {UART.format(3): 0x10, UART.format(2): 4},
)
notify, write = places[UART.format(3)][0], places[UART.format(2)][0]
check("packets can be longer", phone.say(struct.pack("<BH", 2, 23))[0][0] == 3)
check(
    "the switch for news is after it",
    phone.say(struct.pack("<BHH", 4, notify + 1, notify + 1))[0].hex().endswith("0229"),
)


def app(message, mark=0xAB):
    """Sends a message the way the app does and puts the watch's packets together again."""
    whole = bytes([mark, len(message) >> 8, len(message) & 255]) + message
    packets, rest, count = [whole[:20]], whole[20:], 0
    while rest:
        packets.append(bytes([count]) + rest[:19])
        rest, count = rest[19:], count + 1
    for packet in packets[:-1]:
        phone.out.append((2, struct.pack("<HHBH", len(packet) + 3, 4, 0x52, write) + packet))
    answers = phone.say(struct.pack("<BH", 0x52, write) + packets[-1], 0.5)
    result = []
    for a in answers:
        assert a[:3] == struct.pack("<BH", 0x1B, notify) and a[3] == 0xAB and len(a) == 6 + a[5], a.hex()
        result.append(a[6:].hex())
    return result


def put(name, value):
    w.put(SYMBOL[name], value)


for name, value in dict(steps=70000, sl_light=125, sl_deep=61, usb=1, percent=87).items():
    put(name, value)
check("silent until the phone switches the news on", app(bytes.fromhex("ff9180")) == [])
on = phone.say(struct.pack("<BHH", 0x12, notify + 1, 1), 0.6)
check("news on", on[0] == b"\x13")
hello = [a[6:8].hex() for a in on[1:]]
check("the watch says hello by itself: battery, version", hello == ["ff91", "ff92", "ff9b"])
check("it knows the app's first message, which needs no answer", app(bytes.fromhex("ff20800200")) == [])
check("it stays on", phone.say(struct.pack("<BH", 0x0A, notify + 1)) == [bytes.fromhex("0b0100")])
check("battery", app(bytes.fromhex("ff9180")) == ["ff91800157"])
check("version", [len(a) // 2 for a in app(bytes.fromhex("ff9280"))] == [17, 17])
check("steps and sleep", app(bytes.fromhex("ff5180")) == ["ff5108011170000af00205010100"])
app(bytes.fromhex("ff93800007ea0c1f173b32"))
w.call(SYMBOL["phone_work"])
clock = [w.word(SYMBOL[name]) for name in ("year", "month", "day", "weekday", "tod")]
check("date and time", clock == [26, 12, 31, 4, 23 * 3600 + 59 * 60 + 50])
for wrong in ("07ea0d1f173b32", "07ea0c1f183b32", "07ea0c00173b32", "ffff0c1f173b32"):
    app(bytes.fromhex("ff938000" + wrong))
    w.call(SYMBOL["phone_work"])
check(
    "an impossible date changes nothing",
    clock == [w.word(SYMBOL[n]) for n in ("year", "month", "day", "weekday", "tod")],
)


def minute(day, hour, minutes):
    """Does an alarm of the app ring now? day: 0 = Sunday."""
    put("weekday", day)
    w.uc.reg_write(UC_ARM_REG_R0, hour * 60 + minutes)
    w.call(SYMBOL["phone_minute"])
    return w.uc.reg_read(UC_ARM_REG_R0)


put("phone_alarm", 1234)  # an old one, which the phone no longer has
app(bytes.fromhex("ff738000 01 07 1e 1f"))  # 7:30 from Monday to Friday
app(bytes.fromhex("ff738007 01 17 3b 80"))  # 23:59, only once
app(bytes.fromhex("ff738003 00 09 00 7f"))  # off
app(bytes.fromhex("ff738008 01 09 00 7f"))  # there is no ninth
check("an alarm on Monday and Friday", minute(1, 7, 30) and minute(5, 7, 30))
check(
    "not in the weekend, not at another time", not (minute(0, 7, 30) or minute(6, 7, 30) or minute(1, 7, 31))
)
check("an alarm that is off", not minute(1, 9, 0))
check("only once", minute(3, 23, 59) and not minute(4, 23, 59))
check("the old alarm is gone", not minute(1, 1234 // 60, 1234 % 60))
put("tod", 12 * 3600)
app(bytes.fromhex("ff768001 16 00 07 00"))  # do not disturb from 22:00 to 7:00
check("do not disturb: not yet", w.word(SYMBOL["dnd"]) == 0)
minute(1, 22, 0)
check("do not disturb: begins", w.word(SYMBOL["dnd"]) == 1)
minute(1, 7, 0)
check("do not disturb: ends", w.word(SYMBOL["dnd"]) == 0)
put("tod", 3 * 3600)
app(bytes.fromhex("ff768001 16 00 07 00"))
check("do not disturb: set in the night", w.word(SYMBOL["dnd"]) == 1)
app(bytes.fromhex("ff768000 16 00 07 00"))
check("do not disturb: off", w.word(SYMBOL["dnd"]) == 0)
app(bytes.fromhex("ff758001 08 1e 14 00"))
hours = struct.unpack("<3h", w.uc.mem_read(SYMBOL["move_time"], 6))
check("the reminder to move: its hours", hours == (1, 510, 1200) and w.word(SYMBOL["move_on"]) == 1)
phone.got.clear()
put("phone_rings", 1)
w.run(0.3)
check("find my phone: ring", [p[-7:].hex() for _, p in phone.got] == ["ab0004ff7d8001"])
phone.got.clear()
w.call(SYMBOL["phone_work"])  # the page was left
w.run(0.3)
check("find my phone: stop", [p[-7:].hex() for _, p in phone.got] == ["ab0004ff7d8000"])
count = w.word(SYMBOL["phone_count"])
app(bytes.fromhex("ff728001") + b"A long message from somebody, in more than three packets of twenty bytes")
check("a long message", w.word(SYMBOL["phone_count"]) == count + 1)


def notice(kind, state, words):
    """The message that the watch keeps, as (app, text), after the app sent it."""
    app(bytes([0xFF, 0x72, 0x80, kind, state]) + words)
    at = SYMBOL["box"] + 124 * (w.word(SYMBOL["notice_count"]) % 8)
    kept = bytes(w.uc.mem_read(at, 124))
    return kept[0], kept[3:].split(b"\0")[0].decode("ascii")


check(
    "a message with accents, quotes and emoji",
    notice(10, 2, "Zoë: “It’s 5 €”… 😀 ok".encode()) == (10, 'Zoe: "It\'s 5 "... ok'),
)
check("only emoji", notice(23, 2, "😀😀".encode()) == (23, "New message"))
check("nothing at all", notice(3, 2, b"") == (23, "New message"))
check("too long: cut", notice(4, 2, b"x" * 300) == (4, "x" * 118))
check("half a letter at the end", notice(200, 2, b"hi \xe2\x80") == (200, "hi "))
count = w.word(SYMBOL["notice_count"])
notice(10, 1, b"a setting")
check("a setting is not a message", w.word(SYMBOL["notice_count"]) == count)
for bad in (b"", b"\xff", b"\x00" * 200, b"\xff" * 319):
    app(bad)
for bad in (b"", b"\xab", b"\xab\xff\xff", b"\x07" * 20):
    phone.say(struct.pack("<BH", 0x52, write) + bad)
check("nonsense does no harm", app(bytes.fromhex("ff9180")) == ["ff91800157"])
w.run(20, every_ms=200)
check(
    "still connected with a slow main loop",
    w.state() == (CONNECTED, 0) and app(bytes.fromhex("ff9180")) == ["ff91800157"],
)


def confirm(rand, ask, reply):
    """c1 of the Bluetooth standard, for a pairing without a number to compare."""
    first = secret(bytes(16), bytes(a ^ b for a, b in zip(rand, b"\x00\x01" + ask + reply, strict=True)))
    second = ADDRESS + bytes(6) + bytes(4)
    return secret(bytes(16), bytes(a ^ b for a, b in zip(first, second, strict=True)))


def pairing():
    ask, mine = bytes.fromhex("01030001100201"), bytes(range(1, 17))
    reply = phone.say(ask, channel=6)[0]
    assert reply[0] == 2, reply.hex()
    theirs = phone.say(b"\x03" + confirm(mine, ask, reply), channel=6)[0]
    rand = phone.say(b"\x04" + mine, channel=6)[0]
    assert theirs[0] == 3 and rand[0] == 4
    check("the watch proves the pairing", theirs[1:] == confirm(rand[1:], ask, reply))
    return secret(bytes(16), mine[:8] + rand[1:9])


def encrypt(name):
    """name: which key, 8 and 2 bytes. Gives back the keys that the watch then used."""
    phone.encrypted = None
    phone.out.append((3, b"\x03" + name + bytes(range(12))))
    phone.got.clear()
    w.keys.clear()
    w.run(1)
    return w.keys


def bond():
    return bytes(w.uc.mem_read(SYMBOL["bt_bond"], 26))


key = pairing()
check(
    "the talk is encrypted with the key of the pairing", key in encrypt(bytes(10)) and phone.encrypted == "06"
)
given = {packet[4]: packet[5:] for _, packet in phone.got if packet[2] == 6}
lasting, named = given[6][:16], given[7][2:10] + given[7][:2]
check("no key kept before the pairing is finished", bond() == bytes(26))
phone.say(b"\x08" + bytes(range(16)), channel=6)
phone.say(b"\x09" + bytes(7), channel=6)
check("the watch keeps the key it gave", bond() == lasting + named[8:] + named[:8] and any(lasting))
check("still talking after the pairing", app(bytes.fromhex("ff9180")) == ["ff91800157"])

phone.out.append((3, b"\x02\x13"))  # the phone says goodbye
w.run(1)
w.sent.clear()
w.run(2)
check(
    "one visit, ended by the phone, two questions about pairing",
    [w.word(SYMBOL[n]) for n in ("bt_visits", "bt_end", "bt_pairs")] == [1, 0x13, 2],
)
check("after goodbye: visible again", w.state() == (VISIBLE, 0) and len(w.sent) >= 8)
phone = Phone(w)
w.run(1)
check("the phone comes back", w.state() == (CONNECTED, 0))
check("the kept key works", lasting in encrypt(named) and phone.encrypted == "06")
check("a stranger's key does not", not encrypt(bytes(range(10))) or phone.encrypted != "06")
w.phone = None
check("news is off again", app(bytes.fromhex("ff9180")) == [])
phone.leaving = True  # walks away without a word
w.run(8)
check("a lost phone: visible again", w.state() == (VISIBLE, 0))
clock = {SYMBOL["year"], SYMBOL["month"], *range(0x2003FFD0, 0x2003FFE8, 4)}  # set, and noted for a restart
clock |= {SYMBOL["move_time"] + i for i in (0, 2, 4)}  # the reminder to move
check("no other memory touched", w.outside <= clock)
used = 0x20038AF0 - w.lowest
print(f"      deepest stack: {used} bytes")
check("the stack stays small", used < 1500)
w.call(SYMBOL["bt_stop"])
check("off while a phone is near", w.state()[0] == OFF)

w = Watch()  # an iPhone, which keeps its notifications to itself until the watch is paired
w.uc.mem_write(SYMBOL["pools"], b"\xa5" * 0x1F00)
w.call(SYMBOL["bt_start"])
w.run(0.1)
phone = IPhone(w, hidden=1)
w.run(2)
check("iPhone: nothing yet", phone.wants_pairing == 0 and w.word(SYMBOL["iphone_step"]) == 0)
w.run(8)
check("iPhone: the watch finds the notifications and asks to pair", phone.wants_pairing == 1 and not phone.on)
phone.allowed = False
key = pairing()
check("iPhone: encrypted", key in encrypt(bytes(10)) and phone.encrypted == "06")
given = {packet[4]: packet[5:] for _, packet in phone.got if packet[2] == 6}
named = given[7][2:10] + given[7][:2]
phone.say(b"\x08" + bytes(range(16)), channel=6)
phone.say(b"\x09" + bytes(7), channel=6)
w.run(1)
check("iPhone: listens too early, before Allow", w.word(SYMBOL["iphone_step"]) == 5 and not phone.on)
phone.allowed = True
w.run(10)
check("iPhone: listens again after Allow, first to the answers", phone.on == [0x28, 0x23])


def kept(back=0):
    at = SYMBOL["box"] + 124 * ((w.word(SYMBOL["notice_count"]) - back) % 8)
    raw = bytes(w.uc.mem_read(at, 124))
    kind = 0 if raw[0] >= 128 else raw[0]  # an app without a name
    return kind, raw[3:].split(b"\0")[0].decode("ascii").replace("\1", ": ").removeprefix(": ")


phone.notify(0x01020304, "net.whatsapp.WhatsApp", "Zoë", "Don’t forget the café at 19:30! 😀")
w.run(1)
check("iPhone: a message", kept() == (10, "Zoe: Don't forget the cafe at 19:30! "))
check("iPhone: it pops up", w.word(SYMBOL["seen"]) == 0)
phone.notify(5, "net.whatsapp.WhatsApp", "Old", "before we came", flags=0x35)
w.run(1)
check("iPhone: one that was there is kept too", kept() == (10, "Old: before we came"))
check("iPhone: but does not pop up", w.word(SYMBOL["seen"]) == 1 and w.word(SYMBOL["notice_count"]) == 2)
phone.notify(5, "net.whatsapp.WhatsApp", "Old", "before we came", flags=0x35)
w.run(1)
check("iPhone: and not twice", w.word(SYMBOL["notice_count"]) == 2)
phone.notify(6, "com.apple.mobilephone", "Mum", "Incoming call", category=1)
phone.notify(7, "com.apple.mobilephone", "Dad", "Missed call", category=2)
phone.notify(8, "some.new.app", "", "x" * 120)
w.run(3)
check(
    "iPhone: three at once, in order",
    [kept(2), kept(1), kept()] == [(1, "Mum: Incoming call"), (2, "Dad: Missed call"), (0, "x" * 117)],
)
phone.notify(9, "ph.telegra.Telegraph", "", "")
w.run(1)
check("iPhone: without words", kept() == (23, "New message"))
for i in range(12):
    phone.notify(20 + i, "com.apple.MobileSMS", "T" * 32, f"number {i}")
w.run(8)
check("iPhone: a flood does not stop it", kept() == (3, "T" * 32 + ": number 11"))
count = w.word(SYMBOL["notice_count"])
phone.notify(60, "net.whatsapp.WhatsApp", "Ann", "hello", kind=1)
w.run(1)
phone.notify(60, "net.whatsapp.WhatsApp", "Ann", "hello", kind=1)
w.run(1)
check(
    "iPhone: a changed one counts too, once",
    kept() == (10, "Ann: hello") and w.word(SYMBOL["notice_count"]) == count + 1,
)
phone.silent = True
phone.notify(61, "net.whatsapp.WhatsApp", "Ann", "its answer gets lost")
phone.notify(62, "com.hammerandchisel.discord", "Bob", "the next one")
w.run(1)
phone.silent = False
w.run(4)
check("iPhone: a lost answer does not block the next", kept() == (27, "Bob: the next one"))
for i in range(14):
    phone.notify(70 + i, "com.apple.MobileSMS", "Bank", f"old {i}", flags=0x35)
w.run(6)
check("iPhone: 14 old ones at once", kept() == (3, "Bank: old 13") and kept(6) == (3, "Bank: old 7"))
count = w.word(SYMBOL["notice_count"])
phone.notify(90, "net.whatsapp.WhatsApp", "Ann", "among the advertisements", flags=0x35)
for i in range(26):
    phone.notify(91 + i, "a.shop", "Sale", f"offer {i}", flags=0x35)
phone.notify(120, "net.whatsapp.WhatsApp", "Bob", "last", flags=0x35)
w.run(8)
check(
    "iPhone: 28 old ones, none lost, and one shop does not fill the list",
    [kept(2), kept(1), kept()]
    == [(10, "Ann: among the advertisements"), (0, "Sale: offer 25"), (10, "Bob: last")]
    and w.word(SYMBOL["notice_count"]) == count + 3,
)
for i in range(2):
    phone.notify(130 + i, "a.shop", "Sale", f"new offer {i}")
w.run(2)
check("iPhone: new ones all count", [kept(1), kept()] == [(0, "Sale: new offer 0"), (0, "Sale: new offer 1")])
for junk in (b"", b"\x00", b"\xff" * 20, b"\x01" * 20, bytes(20)):
    phone.tell(b"\x1b\x27\x00" + junk, b"\x1b\x22\x00" + junk[:7])
w.run(1)
phone.notify(50, "com.apple.mobilemail", "Post", "ok")
w.run(1)
check("iPhone: nonsense does no harm", kept() == (4, "Post: ok"))
phone.say(struct.pack("<BHH", 0x12, notify + 1, 1), 0.6)
phone.notify(51, "com.apple.mobilemail", "Post", "while the app talks")
check("iPhone: the app works beside it", app(bytes.fromhex("ff9180"))[0].startswith("ff9180"))
w.run(1)
check("iPhone: and so do the notifications", kept() == (4, "Post: while the app talks"))

phone.out.append((3, b"\x02\x13"))
w.run(1.5)
phone = IPhone(w)
w.run(2)
check("iPhone comes back: the watch asks for the old key", phone.wants_pairing == 1 and not phone.on)
encrypt(named)
w.run(1)
check("iPhone comes back: listening again", phone.on == [0x28, 0x23])
phone.notify(60, "com.apple.mobilemail", "Post", "again")
w.run(1)
check("iPhone comes back: a message", kept() == (4, "Post: again"))
phone.agrees = True
w.run(12)
check("iPhone: calmer visits", phone.INTERVAL == 156)
count = w.word(SYMBOL["notice_count"])
for i in range(8):
    phone.notify(200 + i, "com.apple.mobilemail", "Post", f"slowly {i}")
w.run(20)
check(
    "iPhone: still every notification",
    kept() == (4, "Post: slowly 7") and w.word(SYMBOL["notice_count"]) == count + 8,
)
phone.out.append((3, b"\x02\x13"))
w.run(1.5)
phone = IPhone(w)
w.run(1)
encrypt(bytes(range(10)))
message_pool = SYMBOL["pools"] + 0x800 + 0x300
unused = bytes(w.uc.mem_read(message_pool, 0xC00)).count(0xA5)
print(f"      {unused} bytes for messages never used")
check("enough memory for messages", unused > 0x400)
check("the key is marked as new", w.word(SYMBOL["bt_bond"] + 28) == 0x444E4F42)
check("iPhone with an old key: the watch knows", w.word(SYMBOL["iphone_why"]) == 255)
check("no other memory touched", not w.outside)
used = 0x20038AF0 - w.lowest
print(f"      deepest stack: {used} bytes")
check("the stack stays small", used < 1500)
