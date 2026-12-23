/* Keeping a copy of this system in the picture chip, so the watch can start it without the PC.
   Two places of 128 KB in the unused part of the chip. Written only if the PC script put STOR at 0x20037CA0.
 */
#include "storage/system_store.h"

#include "common.h"
#include "drivers/flash.h"
#include "drivers/memory_map.h"
#include "drivers/timing.h"

SMALL_CODE_BEGIN

#define PLACE 0x750000u

#define PLACE_SIZE 0x20000u

extern u8 data_start[], data_end[], far_start[], far_end[], code_start[], code_end[];

FAR u32 put_hash(u32 h, const u32 *p, int n) {
    for (int i = 0; i < n; i++) {
        h = (h ^ p[i]) * 16777619u, h ^= h >> 15;
    }
    return h;
}

FAR static void place_change(u32 cmd, u32 at, void *p, u32 how) {
    if (STORE_KEY != 0x53544F52 || !keep_ok || at < PLACE || at >= PLACE + 2 * PLACE_SIZE) {
        return;
    }
    sf0(0x06000000, 0, 0x0802);
    sf0(cmd << 24 | at, p, how);
    sf0_ready();
}

FAR static void place_read(u32 at) {
    for (int i = 0; i < 64; i++) {
        page_[i] = 0;
    }
    sf0(0x0B000000 | at, page_, 256 << 16 | 0x2801);
}

FAR static int place_kind(u32 at, u32 *no) {
    place_read(at);
    *no = 0;
    int blank = 1;
    for (int i = 0; i < 64; i++) {
        if (page_[i] != ~0u) {
            blank = 0;
        }
    }
    if (blank) {
        return 0;
    }
    if (page_[0] != 0x534F494D) {
        return 3;
    }
    if (page_[63] != put_hash(0x1234567, page_, 63)) {
        return 2;
    }
    *no = page_[1];
    return 1;
}

FAR void store_self(void) {
    STORE_LOG[0] = STORE_LOG[1] = 0;
    if (STORE_KEY != 0x53544F52) {
        return;
    }
    if (REG(0x40001010) & 1) {
        STORE_LOG[0] = 0xE1;
        return;
    }
    keep_ok = 1;
    sf0(0xAB000000, 0, 0x0802);
    wait_us(100);
    if ((sf0(0x9F000000, 0, 0x2001) & 0xFFFFFF) != 0x5E4017) {
        STORE_LOG[0] = 0xE2;
        return;
    }
    u32 na, nb;
    int a = place_kind(PLACE, &na), b = place_kind(PLACE + PLACE_SIZE, &nb);
    if (a == 3 || b == 3) {
        STORE_LOG[0] = 0xE3;
        return;
    }
    /* the older or empty place; the newest good copy stays */
    int second = a == 1 && (b != 1 || nb < na);
    u32 base = PLACE + (second ? PLACE_SIZE : 0), no = (na > nb ? na : nb) + 1;
    int kind = second ? b : a;

    struct {
        u32 to, len, hash;
    } part[3] = {{(u32)data_start, data_end - data_start, 0},
                 {(u32)code_start, code_end - code_start, 0},
                 {(u32)far_start, far_end - far_start, 0}};

    u32 total = 256;
    for (int k = 0; k < 3; k++) {
        total += (part[k].len + 255) & ~255u;
    }
    if (total > PLACE_SIZE) {
        STORE_LOG[0] = 0xE4;
        return;
    }
    /* first time: everything there must be empty */
    if (!kind) {
        for (u32 at = base; at < base + total && keep_ok; at += 256) {
            u32 q;
            if (place_kind(at, &q)) {
                STORE_LOG[0] = 0xE3;
                return;
            }
        }
    }
    /* the first block goes last, so a power cut leaves a mark that this place is mine */
    if (kind) {
        for (u32 at = base + PLACE_SIZE; at > base;) {
            place_change(0x20, at -= 4096, 0, 0x2002);
        }
    }
    for (int i = 0; i < 64; i++) {
        page_[i] = ~0u;
    }
    page_[0] = 0x534F494D;
    place_change(0x02, base, page_, 256 << 16 | 0x2002);
    u32 at = base + 256;
    int bad = 0;
    for (int k = 0; k < 3; k++) {
        part[k].hash = put_hash(0x1234567, (u32 *)part[k].to, part[k].len / 4);
        for (u32 i = 0; i < part[k].len && keep_ok; i += 256, at += 256) {
            u32 n = part[k].len - i;
            if (n > 256) {
                n = 256;
            }
            const u32 *from = (u32 *)(part[k].to + i);
            for (u32 j = 0; j < 64; j++) {
                page_[j] = j * 4 < n ? from[j] : ~0u;
            }
            place_change(0x02, at, page_, 256 << 16 | 0x2002);
            place_read(at);
            for (u32 j = 0; j < n / 4; j++) {
                if (page_[j] != from[j]) {
                    bad = 1;
                }
            }
        }
    }
    if (bad || !keep_ok) {
        STORE_LOG[0] = 0xE5;
        return;
    }
    for (int i = 0; i < 64; i++) {
        page_[i] = 0;
    }
    page_[0] = 0x534F494D;
    page_[1] = no;
    page_[2] = 3;
    page_[3] = (u32)code_start;
    for (int k = 0; k < 3; k++) {
        page_[4 + k * 3] = part[k].to;
        page_[5 + k * 3] = part[k].len;
        page_[6 + k * 3] = part[k].hash;
    }
    page_[63] = put_hash(0x1234567, page_, 63);
    place_change(0x02, base, page_, 256 << 16 | 0x2002);
    u32 got;
    int ok = place_kind(base, &got) == 1 && got == no && keep_ok;
    STORE_LOG[1] = no;
    STORE_LOG[0] = ok ? 1 : 0xE6;
    STORE_KEY = 0;
}

SMALL_CODE_END
