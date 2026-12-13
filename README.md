# RTOS Flight Logger

[![CI](https://github.com/KASISHJAIN/rtos-flight-logger/actions/workflows/ci.yml/badge.svg)](https://github.com/KASISHJAIN/rtos-flight-logger/actions/workflows/ci.yml)

A FreeRTOS rebuild of a single-loop rocket avionics logger, built to answer
one question with numbers: **does the sampling interval hold when the log
sink stalls?**

Target: STM32 Nucleo-F446RE. Envs for the F401RE, a Blue Pill F103 and ESP32
are there too. Same
BMP280, same SD card, same 20 Hz sampling, same CSV format as the original.
The only thing that changed is who decides what runs when.

It runs **right now with no sensor and no SD card attached**:
[docs/EXPERIMENTS.md](docs/EXPERIMENTS.md) has four experiments that need only
the bare board, and [docs/HARDWARE.md](docs/HARDWARE.md) has the wiring and
parts list for when they arrive.

---

## The problem, concretely

In the single-loop version, one cycle is: read the sensor, write the card,
`delay(50)`. An SD write is normally a millisecond or two, but every so often
the card goes off to do wear levelling or erase a block and returns tens to
hundreds of milliseconds later. The loop is stuck for all of it, and because
`delay()` is *relative* — it sleeps 50 ms starting now — that time is **added**
to the interval rather than absorbed into it.

So the sampling period isn't 50 ms. It's 50 ms plus however long this cycle
happened to take, and the mean drifts along with the worst case. On a rocket
that is the difference between catching apogee and interpolating through it.

## The fix, structurally

Five tasks, one queue, one mutex, one watchdog:

| Task     | Prio | Period | Why it exists |
|----------|------|--------|---------------|
| `wdog`   | 5    | 100 ms | Watches the other four check in; reboots the board if one goes quiet |
| `sensor` | 4    | 50 ms  | The one job with a deadline. Outranks everything but the watchdog |
| `state`  | 3    | 100 ms | Flight state machine: pad → boost → coast → apogee → descent → landed |
| `logger` | 2    | event  | Drains the queue to the sink. Allowed to be slow |
| `stats`  | 1    | 5 s    | Diagnostics. First thing to be starved, and nothing is lost if it is |

When the logger is stuck mid-write, the sensor task preempts it, takes its
reading on schedule, and hands the core back. The slow write still happens —
it just can't hold the sensor hostage.

Five decisions carry most of the behaviour:

- **`vTaskDelayUntil`, not `vTaskDelay`.** Absolute wake times against a fixed
  origin, so work done inside the loop is absorbed and drift cannot
  accumulate. (`src/sensor_task.cpp`)
- **A queue between sensor and logger.** The sensor task hands off a 32-byte
  record and goes straight back to sampling; it never waits on the sink. Sends
  are non-blocking — a full queue drops and counts rather than stalling the
  sampler, which would be the original bug in a new hat. Depth 64 = 3.2 s of
  slack at 64, and 6.4 s at the 128 the F446 can afford (32 on a 20 KB F103).
- **A mutex, not a binary semaphore, on shared flight state.** Priority
  inheritance: if the low-priority state task holds the lock when the sensor
  task wants it, the holder is boosted so it finishes and releases, instead of
  being preempted by mid-priority work while the sampler waits. The sensor
  task also takes the lock with a 2 ms timeout and counts failures — the task
  with the deadline doesn't get to block forever. (`src/flight_state.cpp`)
- **Per-task watchdog timeouts.** 250 ms for the sensor, 3 s for the logger. A
  single global timeout would either let a hung sampler run for seconds or
  reboot the board every time the card did housekeeping. The culprit is
  written to `.noinit` RAM, which survives `NVIC_SystemReset()`, so the reason
  lands in the next boot's log. (`src/watchdog.cpp`)
- **The DWT cycle counter as the timebase.** A free-running 32-bit counter at
  the core clock, extended to 64 bits, untouched by the RTOS — so the
  measurement doesn't depend on the thing being measured. Both builds use the
  same clock. (`src/timebase.cpp`)

## Layout

```
src/
  main_rtos.cpp      setup: calibrate, create tasks, start the scheduler
  main_baseline.cpp  the single-loop version, for the A/B
  config.h           every tunable: build mode, pins, periods, priorities, stacks
  platform.h         port shim (stack units, task creation, reset, persistence)
  timebase.*         64-bit microsecond clock, FreeRTOS-free, shared by both builds
  sensor.h           one interface, two implementations:
  sensor_bmp280.cpp    the real sensor
  sensor_sim.cpp       synthetic flight, so the board flies with nothing attached
  sink.h             one interface, two implementations:
  sink_sd.cpp          SD card
  sink_serial.cpp      serial port, which also blocks when it backs up
  sensor_task.cpp    20 Hz sampling, vTaskDelayUntil, non-blocking queue send
  logger_task.cpp    queue drain, periodic flush, stall injection
  state_task.cpp     drives the state machine off mutex-protected snapshots
  stats_task.cpp     interval stats, queue high water, stack high water marks
  flight_logic.*     the state machine itself — no FreeRTOS, no Arduino, testable
  flight_state.*     the mutex wrapper around shared state
  watchdog.*         heartbeat registry, sweeper, reset-reason persistence
  record.*           altitude maths + CSV row formatting, shared by both builds
  fmt.*              printf-free number formatting (see below)
  jitter.*           Welford online mean/variance of the measured interval
  sim_profile.*      the synthetic trajectory, shared by the sim sensor and the test
test/                host build of flight_logic + synthetic flight tests
test/hostsim*/       stub headers, for syntax-checking the firmware off-target
tools/analyze_jitter.py    turns two logs into the headline numbers
tools/capture_serial.py    serial capture → CSV
sample_logs/         SIMULATED logs, only to prove the tooling runs
```

### Why no `printf` in the log path

newlib-nano — the C library every small STM32 project links against — ships
with 64-bit integer and floating-point `printf` support compiled **out** by
default, so `%llu` and `%.2f` quietly print garbage. And Arduino's `Print`
class has no `printf` at all on STM32; ESP32 adds one, which is an easy way
to write code that only compiles on one of them. So records are built by
`src/fmt.cpp` and diagnostics go through `LOGF`, which is documented to take
integers and strings only. The syntax check enforces the first half of this:
the STM32 stub `Serial` deliberately has no `printf` member, so a stray call
fails to compile on the host.

## Build

```bash
pio run -e nucleo_bringup -t upload -t monitor    # hardware self-test, run this first
```

No FreeRTOS and no tasks: it reports the BMP280's real address, its measured
noise and read latency, whether the card keeps what it accepts, and whether
the card stalls on its own — which is what decides whether the A/B needs the
injected stall at all.

```bash
pio run -e nucleo_rtos -t upload -t monitor     # RTOS build
pio run -e nucleo_base -t upload -t monitor     # single-loop baseline
```

Envs: `nucleo_rtos`, `nucleo_base` (F446RE), `nucleo401_rtos`,
`nucleo401_base`, `bluepill_rtos`, `bluepill_base`, `esp32_rtos`,
`esp32_base`. The two builds share every source file except the
entry point — same sensor driver, same sink, same timebase, same record
format — so the comparison differs only in scheduling.

Defaults are `SENSOR_SIM=1 LOG_SINK=1` (nothing attached). Set both to 0 for
real hardware; `docs/HARDWARE.md` has the wiring, the parts list and the
bring-up order.

## Test, off-target

```bash
make -C test run        # flight logic against synthetic trajectories
make -C test syntax     # compile-check all firmware: both ports, both builds
```

`make run` checks phase ordering, launch and apogee timing, recorded apogee
altitude, and — the one that matters on the pad — that sensor noise alone
never looks like a launch (including at 3× noise).

It earned its keep immediately: it proved the original landing detector could
never fire. Differentiating a barometer this noisy at 20 Hz leaves several m/s
of noise on the rate even after filtering, so a 0.6 m/s threshold was
unreachable. Landing now uses peak-to-peak altitude over a 2 s window, which
averages the noise down instead of amplifying it. Apogee still uses the
filtered rate, where the signal is tens of m/s and the noise doesn't matter.

`make syntax` builds every firmware file four ways (STM32 and ESP32 × RTOS and
baseline, each in simulated and hardware configuration) against stub headers,
so a typo in a task file surfaces in a second instead of at flash time.

## Fault injection

`FAULT_INJECT` in `config.h` deliberately breaks one thing at a time: a hung
task, a hung sampler, a mutex held forever, a logger in permanent deficit.
Protection you have never seen trigger is a guess, so each one has an
experiment and an expected output in `docs/EXPERIMENTS.md`.

## The measurement

See [docs/MEASUREMENT.md](docs/MEASUREMENT.md). Short version: run both builds
under identical conditions, then

```bash
python3 tools/analyze_jitter.py base_000.csv rtos_000.csv --nominal 50
```

The two numbers to report are **standard deviation of the interval** and
**worst-case interval**.

`INJECT_SD_STALL` adds a deterministic 180 ms busy-wait every 40th write,
identical in both builds, so the comparison is reproducible instead of waiting
on the card's whims. Run it both ways — injected for repeatability, clean for
honesty — and report the clean numbers as the result.

## Results

Five-minute bench runs on an ESP32-D0WD-V3 at 240 MHz, both builds on the
same board under identical conditions.

| run | samples | mean (ms) | std deviation (ms) | p99 (ms) | worst case (ms) | missed deadlines |
|---|---|---|---|---|---|---|
| baseline, single loop | 4,007 | 74.49 | 28.08 | 250.00 | 250.00 | 2.50% |
| RTOS, five tasks | 5,970 | 50.00 | **0.01** | 50.01 | 50.48 | **0.00%** |

"Missed deadlines" counts samples arriving more than 1.5x the nominal 50 ms
interval. Raw logs are in `logs/`.

Two separate effects show up here:

- **The baseline median is 70 ms, not 50.** `delay()` is relative, so the
  sensor conversion and the write are added to every cycle rather than
  absorbed into it. The RTOS build does the same work and still lands on
  50.00 ms, because `vTaskDelayUntil` wakes at absolute times.
- **The baseline p99 is 250 ms.** That is the injected stall, and it is where
  2.5% of samples went missing. The RTOS build's p99 is 50.01 ms: the sensor
  task preempts the stalled logger and keeps its cadence.

### Conditions, stated plainly

These runs used the **simulated sensor** (`SENSOR_SIM=1`, charging itself
20 ms of busy-wait per read to stand in for a BMP280 conversion) and the
**serial sink** (`LOG_SINK=1`), with `INJECT_SD_STALL=1` applying an
identical 180 ms stall every 40th write to **both** builds. So this measures
the scheduling difference under a controlled, reproducible disturbance --
not a real SD card's unpredictable housekeeping. The real-card measurement
is the next step; see [docs/MEASUREMENT.md](docs/MEASUREMENT.md).

### Stack usage, measured

From the same runs, via `uxTaskGetStackHighWaterMark`:

| task | allocated | peak used |
|---|---|---|
| sensor | 3,072 B | 18% |
| logger | 4,608 B | 19% |
| state | 2,560 B | 63% |
| wdog | 2,048 B | 23% |

The state task is the one carrying real depth; the rest are oversized and
could be trimmed.

## Scope

One project using FreeRTOS tasks, queues, a mutex and a watchdog, with the
timing measured before and after. That's what it is; it isn't production RTOS
experience, and it shouldn't be described as more than it is.
