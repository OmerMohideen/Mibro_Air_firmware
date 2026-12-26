# SDK, data sheets and links

Checked on 23 December 2026. Links may change. The CSDN pages sometimes show an error first: reload, or wait a few seconds.

## Is an SDK used?

**No.** The system, bootloader and installer are our own C code, without any maker's library. The addresses in [HARDWARE.md](HARDWARE.md) were worked out from the watch's own firmware. A few routines that are already in the watch are called: some in the original firmware (taking over the screen, restarting) and one in the chip's own memory (setting up a pin).

## The chip

HS6621AG by OnMicro (昂瑞微). From the maker's full data sheet V1.4 (3 September 2020). These points were not measured on this watch, unless HARDWARE.md says so.

- Cortex-M4F up to 128 MHz, 256 KB RAM, 256 KB ROM, 8 Mbit (1 MB) flash. The sister chip HS6621AF has 4 Mbit and no charger
- 48-pin QFN, 6 x 6 mm, up to 30 pins for general use. Any digital function can go to any pin
- Bluetooth Low Energy 5.0, controller and host, and a 2.4 GHz mode of its own
- 12-bit ADC with five inputs (pins 2, 3, 7, 8 and 9), and a 16-bit audio ADC
- 4 DMA channels, three 32-bit timers, 3 I2C, 2 SPI, 2 UART, I2S, AES, RTC, watchdog, touch sensor and keyboard controllers
- Clocks: 32 MHz and 32.768 kHz, each from a crystal or from inside the chip
- Supply 1.8 to 3.6 V. Charger input 4.5 to 5.5 V, charging at 100 mA or 300 mA

It gives **no memory map, no register addresses and no SDK**. For registers it points to the drivers in the SDK. That is why HARDWARE.md exists.

### What it confirms

| Found on the watch | In the data sheet |
|---|---|
| 1 MB start chip, motor on pin 36 | only the AG has 8 Mbit and a pin 36, so the watch really has the AG |
| battery voltage on pin 7 | pin 7 is one of the five ADC inputs |
| 128 MHz, 256 KB RAM, 256 KB ROM | the same |

### Sleep, for a longer battery life

| Mode | What stays on | What wakes it |
|---|---|---|
| Active | everything | |
| Sleep | both clocks, chosen parts. The processor waits | an interrupt |
| Extended sleep | 32 kHz clock, Bluetooth timer, only the RAM chosen to be kept | a timer or any pin |
| Deep sleep | almost nothing, no clocks | only a pin |

- Figures from the maker, at 3.3 V: deep sleep 4 uA, processor active 1.23 mA with the built-in DC-DC converter or 2.5 mA without, Bluetooth peak 5.5 to 6 mA with it. The screen and sensors come on top. The clock speed for "active" is not given.
- Pins keep their last state during sleep.
- Our system only uses the first two modes. **Extended sleep looks best for a watch:** the clock runs on, and the button, touch or a timer could wake it.
- Not known: the registers that start extended sleep, which RAM can be kept, and whether the DC-DC converter is on in this watch.
- Also not known: how to choose the charging current.

## Documents

| What | Where | State |
|---|---|---|
| Short data sheet, HS6621AG/AF | [Richardson RFPD](https://shop.richardsonrfpd.com/docs/rfpd/HS6621.pdf) | read. Opens only in a normal browser |
| Full data sheet V1.4, HS6621AG/AF, 32 pages (English) | [GitCode](https://gitcode.com/Open-source-documentation-tutorial/c49f9/blob/main/HS6621AG_HS6621AF_datasheet_V1.4.pdf), described on [CSDN](https://blog.csdn.net/gitblog_06774/article/details/147454341). A copy, not the maker's own site | text read. **Start with this one** |
| Guide: installing the SDK, loading with J-Link (Chinese, 2021) | [CSDN](https://blog.csdn.net/qq_39209508/article/details/120725011) | read. For the HS6621C |
| Using the maker's SDK with Keil (Chinese) | [OnMicro forum](https://bbs.onmicro.com.cn/m/BLEzhzl/205.html) | read. Written for the HS6621C |
| Setting up Keil and loading the chip (Chinese, PDF) | [OnMicro forum](https://bbs.onmicro.com.cn/6621CxB_6621CxC/82.html) | page works, PDF not read. For the 6621C |
| OnMicro forum, to ask for an SDK (Chinese) | [bbs.onmicro.com.cn](https://bbs.onmicro.com.cn) | has sections for sister chips, none for the HS6621AG |
| Radio approval, with photos of the inside | [FCC ID 2AXCI-XPAW001A](https://fccid.io/2AXCI-XPAW001A) | seen |

## The maker's SDK

- The CSDN guide names `HS6621_SDK_2056_M.rar`, for Keil, with the examples `ble_app_central_and_peripheral`, `ble_app_com` and `ble_app_simple_server`. **It is for the HS6621C.** No official public download was found, and no SDK for the HS6621AG.
- **Do not use an HS6621C SDK as it is.** That is another chip, with 64 KB RAM and 64 MHz.

### Signs of it in the watch

Names of source files are still in the original firmware and in the chip's ROM. They show which Bluetooth parts exist:

| Name | What it normally is | Where |
|---|---|---|
| `ancs` | notifications from an iPhone | original firmware |
| `hogp/hogpd` | acting as a keyboard or remote, such as for music or the camera | original firmware |
| `onmicro_dfu` | updating the firmware over Bluetooth | original firmware |
| `simple_server` | the SDK's example for sending and receiving data | original firmware |
| `tspp/tspps` | sending data like a serial cable | original firmware |
| `gap`, `gatt`, `l2c` | the upper layers of Bluetooth Low Energy | chip ROM |
| `llc`, `lld` | the lower layers, close to the radio | chip ROM |
| `ota/otas` | another update service | chip ROM |

So the firmware was very likely made with OnMicro's SDK, and a large part of the Bluetooth code is in the ROM. How our system starts it is in [HARDWARE.md](HARDWARE.md), section 11.

### What would help most

1. The list of names and addresses of the ROM functions (often a `.txt`, `.sym` or `.lib` file). This matters most for Bluetooth.
2. The register header files, to compare with HARDWARE.md.
3. How sleep, the watchdog and the charger are set.
4. The memory the Bluetooth code needs, so that our system does not use the same place.

### Safety and licence

- Treat a copy from a download site as untrusted. Do not run any `.exe` from it.
- Do not put the SDK or data sheets in this repository unless their licence allows it. Link to them.
- Never use its flash tool on the watch. It may erase the whole chip.
