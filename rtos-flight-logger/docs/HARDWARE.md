# Hardware: what to order, how to wire it, what fits in RAM

The firmware builds and runs **today with nothing attached** — see "Start
before the parts arrive" at the bottom. This document is for when the box
turns up.

---

## Board

**Nucleo-F446RE** — already on the bench, and the right board for this. 128 KB
of SRAM, Cortex-M4F at 180 MHz, onboard ST-Link and virtual COM port, so no
separate programmer and no USB-serial adapter. `nucleo_rtos` and `nucleo_base`
in `platformio.ini` target it; nothing else needs changing.

The hardware FPU matters more here than the headline clock speed: the altitude
maths, the rate filter and the interval statistics are all `float`, and on a
Cortex-M3 part every one of those is a software library call inside the 50 ms
budget.

`platformio.ini` also carries envs for the F401RE (identical pinout) and for a
Blue Pill F103, in case something smaller than a Nucleo ends up in the
airframe — a 20 KB part changes the RAM arithmetic, which is why the budget
below lists both.

## Parts still to order

| Part | What to look for | Notes |
|---|---|---|
| BMP280 breakout | **I2C**, 3.3 V | The bare GY-BMP280-3.3 modules are fine. Check the address: some are 0x76, some 0x77 — `BMP280_I2C_ADDR` in `config.h` |
| microSD breakout | **3.3 V native**, SPI | See the trap below — this is the one to get right |
| microSD card | 8–32 GB, FAT32 | Buy **two different brands**: stall behaviour belongs to the card's controller, so two cards are two data points |
| Breadboard + jumper wires | female-to-male if the breakouts arrive unsoldered | The Nucleo has female headers |

Nothing else — the Nucleo covers the programmer and the serial port itself.

### The SD module trap

Most of the cheap blue "SD Card Module" boards are built for 5 V Arduinos:
they carry a 3.3 V regulator and a level shifter on the SPI lines. Driven from
a 3.3 V STM32 they often half-work — writes succeed on the bench and fail
under load, which is indistinguishable from the bug you're trying to measure.

Get a module whose datasheet says 3.3 V logic directly (Adafruit 254,
SparkFun's microSD breakout, or any bare breakout with no regulator and no
shifter). If you already own a 5 V-style module, power it from 5 V and accept
that the level shifter is in your signal path — then don't trust marginal
timing results from it.

## Wiring

### Nucleo-F446RE (Arduino header pin names in brackets; F401RE is identical)

| Signal | Pin | To |
|---|---|---|
| 3V3 | 3V3 | BMP280 VCC, SD VCC |
| GND | GND | both GND |
| I2C SCL | PB8 (D15) | BMP280 SCL |
| I2C SDA | PB9 (D14) | BMP280 SDA |
| SPI SCK | PA5 (D13) | SD SCK |
| SPI MISO | PA6 (D12) | SD MISO / DO |
| SPI MOSI | PA7 (D11) | SD MOSI / DI |
| SD CS | PB6 (D10) | SD CS |

### ESP32 devkit (30-pin), for the micro-USB path

| Signal | Pin | To |
|---|---|---|
| 3V3 | 3V3 | sensor VCC, SD `3v3` |
| GND | GND | both GND |
| I2C SCL | GPIO22 | sensor SCL |
| I2C SDA | GPIO21 | sensor SDA |
| SPI SCK | GPIO18 | SD CLK |
| SPI MISO | GPIO19 | SD MISO |
| SPI MOSI | GPIO23 | SD MOSI |
| SD CS | GPIO5 | SD CS |

### Blue Pill (STM32F103C8)

| Signal | Pin | To |
|---|---|---|
| 3V3 | 3V3 | BMP280 VCC, SD VCC |
| GND | G | both GND |
| I2C SCL | PB6 | BMP280 SCL |
| I2C SDA | PB7 | BMP280 SDA |
| SPI SCK | PA5 | SD SCK |
| SPI MISO | PA6 | SD MISO / DO |
| SPI MOSI | PA7 | SD MOSI / DI |
| SD CS | PA4 | SD CS |

`PIN_SD_CS_DEFAULT` in `config.h` already matches each board. Most BMP280
breakouts include the I2C pull-ups; if yours is bare, add 4.7 kΩ from SCL and
SDA to 3V3.

## Does it fit in RAM?

Not a worry on this board, but worth being able to do: on a 20 KB part, five
task stacks plus a queue plus FatFs is most of the memory, and "it fits" is a
calculation, not a hope.

| | Nucleo (F446, 128 KB) | Blue Pill (F103, 20 KB) |
|---|---|---|
| 5 task stacks | 6,912 B | 3,968 B |
| TCBs + idle task | ~1,100 B | ~1,100 B |
| Sample queue | 128 × 32 B = 4,096 B | 32 × 32 B = 1,024 B |
| Mutex | ~80 B | ~80 B |
| → FreeRTOS heap needed | ~12.2 KB → set 16 KB | ~6.2 KB → set 8 KB |
| `FlightLogic` (.bss) | 896 B | 896 B |
| SD library + FatFs | ~1.1 KB | ~1.1 KB |
| Wire + Serial buffers | ~250 B | ~250 B |
| ISR / main stack | ~1 KB | ~1 KB |
| **Total** | **~19.5 KB of 128 KB** | **~11.3 KB of 20 KB** |

With 128 KB there is no reason to be stingy, so the stacks start generous and
get trimmed from measured high water marks — which is the right direction to
work in. The queue is 128 deep on this board: 6.4 s of slack, enough that even
a pathological card cannot drop a sample.

The 32-byte record is why the queue fits: see the field-ordering note in
`sample_record.h`.

If the RTOS build prints `scheduler returned: out of FreeRTOS heap`, that
figure is what you got wrong — raise `configTOTAL_HEAP_SIZE`. If the stats
task prints that high water marks are unavailable, set
`INCLUDE_uxTaskGetStackHighWaterMark` to 1; both live in the STM32duino
FreeRTOS library's `FreeRTOSConfig.h`, which you can override with a local
copy in the project.

## The ESP32 path

The ESP32 devkit takes a **micro-USB** cable, runs the same firmware from the
`esp32_*` envs, and is 3.3 V like the Nucleo — so the same sensor and the same
SD breakout wire to it unchanged. If the Nucleo's Mini-B cable is the thing
holding everything up, do the whole bring-up and the whole A/B on the ESP32
first, then repeat it on the Nucleo when the cable arrives.

Two honest differences to keep in mind when writing it up: FreeRTOS on ESP32
comes bundled inside the Arduino core rather than being a port you added, and
the chip is dual-core (the firmware pins every task to one core on purpose, so
the preemption result still means what it says).

## Bring-up order

Change one thing at a time. Each step has its own failure mode and mixing
them wastes an evening.

1. **The self-test, first.** `pio run -e nucleo_bringup -t upload -t monitor`.
   No FreeRTOS, no tasks — so anything that fails here is wiring or the card,
   not scheduling. It scans the I2C bus and reports the BMP280's actual
   address, measures the sensor's real noise and read latency, initialises the
   card, writes 2,000 records while timing every one, reads the file back to
   check the card kept what it accepted, and then tells you whether this card
   stalls on its own.

   That last verdict decides how the real measurement gets run: a card that
   stalls by itself means `INJECT_SD_STALL=0` and an honest headline number; a
   card that never stalls means keeping the injection and saying so. Run it on
   both cards — that is what the second card is for.

   It also hands you measured values for `SIM_CONVERSION_US`, `SIM_NOISE_M`
   and `STALL_US`, which are currently guesses in `config.h`.
2. **Simulated, no hardware.** `pio run -e nucleo_rtos -t upload -t monitor`
   with the defaults. Synthetic sensor, serial sink — the full RTOS stack with
   nothing attached.
3. **Sensor only.** `-D SENSOR_SIM=0 -D LOG_SINK=1`. Breathe on the board —
   altitude should move a metre or two. If `sensor init failed`, try the other
   I2C address before suspecting the wiring.
4. **Card only.** `-D SENSOR_SIM=1 -D LOG_SINK=0`. Confirm a `rtos_000.csv`
   appears with sane rows. Format the card FAT32 if `sink init failed`.
5. **Both.** `-D SENSOR_SIM=0 -D LOG_SINK=0`. This is flight configuration.
6. **A/B with the real card.** `docs/MEASUREMENT.md`.

## Start before the parts arrive

`SENSOR_SIM=1` flies the synthetic trajectory from `src/sim_profile.cpp` —
the same one the host test uses — against the real clock, and charges itself
20 ms of busy-wait per read to stand in for the BMP280's conversion time.
`LOG_SINK=1` writes records to the serial port, which blocks when the UART
buffer fills, so it behaves like a slow sink. With `INJECT_SD_STALL` on, the
stall is there too.

Which means the entire experiment — preemption, queue backpressure, the
watchdog, the interval statistics — runs on a bare board with no sensor and
no card in it:

```bash
pio run -e nucleo_base -t upload                       # baseline
python3 tools/capture_serial.py /dev/ttyACM0 --out base_sim.csv --seconds 300
pio run -e nucleo_rtos -t upload                       # RTOS
python3 tools/capture_serial.py /dev/ttyACM0 --out rtos_sim.csv --seconds 300
python3 tools/analyze_jitter.py base_sim.csv rtos_sim.csv --nominal 50
```

Label those numbers as simulated-sink when you talk about them. They
demonstrate the scheduling difference honestly; the headline result still
wants a real card, because a real card is what stalls unpredictably.
