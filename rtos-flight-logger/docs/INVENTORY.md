# Component inventory

Catalogued from photos, Dec 2026. The "notes" column is the thing that will
otherwise cost an evening.

## Boards

| Item | Interface / port | Voltage | Notes |
|---|---|---|---|
| **STM32 Nucleo-F446RE** (MB1136 rev C) | **USB Mini-B** (CN1) | USB-powered | 128 KB SRAM, Cortex-M4F @ 180 MHz, onboard ST-LINK + virtual COM. Mini-B cable still needed |
| **ESP32 devkit** (ESP-32 WROOM, 30-pin) | **micro-USB** | USB-powered, 3.3 V I/O | Dual core, WiFi + BT, FreeRTOS built into the Arduino core |
| **ELEGOO UNO R3** | **USB type-B** (printer cable) | 5 V I/O | ATmega328P, 2 KB SRAM — too small for the 5-task logger, fine for small tests |
| **Raspberry Pi Zero W v1.1** | micro-USB (×2), mini-HDMI | 5 V | Linux SBC. GPIO header **not soldered**. Has a heatsink and a card in it |

## Sensors

| Item | Interface | Voltage | Notes |
|---|---|---|---|
| **GY-BM ME/PM 280** (purple) | I²C (0x76/0x77) or SPI | 3.3 V | Pressure + temp. **Could be BMP280 or BME280** — the firmware now probes chip ID 0xD0 and handles both. Pins **not soldered** |
| DHT11 module | 1-wire digital | 3.3–5 V | ±2 °C, 1 % humidity steps, 1 Hz max. Low precision by design |
| HC-SR501 PIR | Digital out | 5 V | BISS0001. Trimpots for sensitivity and hold time; jumper for retrigger mode |
| IR obstacle sensor (Flying-Fish) | Digital out | 3.3–5 V | LM393 + trimpot. Reflective, not ranging — no distance reading |
| LDR light sensor module | Digital out | 3.3–5 V | LM393 + trimpot. `VCC GND DO` |

## Storage

| Item | Interface | Voltage | Notes |
|---|---|---|---|
| **microSD breakout (V474)** | SPI | **3.3 V native** | `3v3 CS MOSI CLK MISO GND`, on-board 10 K pull-ups. No regulator, no level shifter — the right kind |
| **JUANWE 16 GB microSDHC** | — | — | **SDHC, so FAT32 formats natively.** Use this one for the logger |
| Samsung EVO Plus 64 GB | — | — | SDXC/exFAT. Arduino's SD library can't read exFAT, and 64 GB won't format FAT32 from the normal OS dialog. Also may be the Pi's boot card — check before erasing |

## Output and actuators

| Item | Interface | Voltage | Notes |
|---|---|---|---|
| OLED 128×64 (GME12864 V3.22) | I²C | 3.3–5 V | SSD1306-class. Address jumper set to **0x3C**; header soldered |
| 2-channel relay module | 2 digital inputs | 5 V coils | SRD-05VDC, opto-isolated, 10 A @ 250 VAC. Driving IN from 3.3 V logic is marginal — check it actually clicks before trusting it |
| LEDs, 3 mm and 5 mm | — | — | Red, green, yellow, blue, white |

## Passives and mechanical

| Item | Notes |
|---|---|
| Resistor assortment, 1 % metal film | Labelled bags including 10 K, 100 K, 1 M. 10 K works as an I²C pull-up at 100 kHz |
| B10K potentiometer | 10 KΩ linear |
| Tactile pushbuttons + coloured caps | Red, blue, white, black |
| Electrolytic + ceramic capacitors | Assorted, in small bags |
| DIP IC sockets | Assorted |
| Jumper wires | Large bundle, mostly male-to-male |
| Breadboard | — |

## Cables on hand

| Cable | Fits |
|---|---|
| micro-USB | ESP32 devkit, Pi Zero |
| USB type-B | ELEGOO UNO |
| mini-HDMI | Pi Zero |
| **USB Mini-B** | **Missing** — the only thing blocking the Nucleo |

## Gaps worth filling

- **USB Mini-B cable** for the Nucleo.
- **Female-to-male jumper wires** — the bundle looks mostly male-to-male, and
  the Nucleo's headers are female.
- A soldering iron, for the purple sensor's header (6 joints) and the Pi
  Zero's GPIO if that ever matters.
