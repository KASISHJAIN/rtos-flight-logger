# What to do before the parts arrive

You have the board, and the board is the part that matters. Everything below
runs on a bare Nucleo-F446RE with nothing plugged into it.

Experiment 1 is the headline measurement. Experiments 2–4 produce the answers
you can't get any other way — a stack size you measured rather than guessed,
and a watchdog you have actually watched fire.

---

## Step 0: toolchain

Easiest path is VS Code with the **PlatformIO IDE** extension. Command line
works too:

```bash
pip install -U platformio
```

Then, from the project folder:

```bash
pio run -e nucleo_rtos -t upload -t monitor
```

The first build downloads the STM32 platform and the libraries, which takes a
few minutes. The Nucleo needs no driver on macOS or Linux and shows up as a
USB mass-storage device plus a serial port; on Linux you may need PlatformIO's
udev rules before upload works without `sudo`. The port is typically
`/dev/ttyACM0` on Linux, `/dev/cu.usbmodem*` on macOS, `COMx` on Windows.

You should see, within a few seconds:

```
# === RTOS flight logger (rtos build) ===
# [INIT] sensor: SIMULATED
# [INIT] sink: serial
# [INIT] pad pressure 101325.xx Pa
# [INIT] tasks created
0,1234567,0,101325.00,21.00,0.03,1
...
# [STATE] ARMED -> BOOST  alt=12.4 m  rate=22.1 m/s  t=3550 ms
```

If the scheduler never starts, or high water marks come back unavailable, see
the `FreeRTOSConfig.h` note in `HARDWARE.md`.

---

## Experiment 1 — the A/B measurement

```bash
pio run -e nucleo_base -t upload
python3 tools/capture_serial.py /dev/ttyACM0 --out base_sim.csv --seconds 300

pio run -e nucleo_rtos -t upload
python3 tools/capture_serial.py /dev/ttyACM0 --out rtos_sim.csv --seconds 300

python3 tools/analyze_jitter.py base_sim.csv rtos_sim.csv --nominal 50
```

**What to expect.** The baseline mean should land well above 50 ms — around
70–75 ms — because `delay(50)` is relative and the 20 ms simulated conversion
plus the write get added to every cycle. Its p99 should be up near 250 ms,
wherever the injected stall landed. The RTOS mean should sit on 50.0 ms with a
standard deviation under a millisecond, because `vTaskDelayUntil` absorbs the
work instead of accumulating it.

**Be precise about what this run shows.** With `LOG_SINK=1` the sink is the
serial port, which at 20 rows per second is nowhere near saturated — so the
disturbance here is almost entirely the injected 180 ms stall, not a sink
stalling on its own. That makes it a clean demonstration of the *scheduling*
difference and an honest one to describe as such. The headline number for the
résumé still wants a real SD card, because a real card is what stalls
unpredictably.

Record both, injected and clean (`-D INJECT_SD_STALL=0`):

| run | mean (ms) | sd (ms) | p99 (ms) | worst (ms) |
|---|---|---|---|---|
| baseline, stall injected | | | | |
| RTOS, stall injected | | | | |
| baseline, clean | | | | |
| RTOS, clean | | | | |

---

## Experiment 2 — size the stacks from evidence

Let the RTOS build run a full simulated flight (about 100 s covers launch
through landing), then read the last diagnostics block:

```
# stack sensor  free_min=1104 B of 1536 B (28% used)
# stack logger  free_min=1832 B of 2560 B (28% used)
...
```

`uxTaskGetStackHighWaterMark` reports the **smallest** free stack that task has
ever had, so those numbers are worst-case over the whole flight, not a
snapshot.

Now tighten them. Set each stack in `config.h` to roughly twice the measured
usage, reflash, run again, and confirm the high water marks moved as predicted
and nothing crashed. Keep the before and after numbers.

Under about 15% free, raise it — a stack overflow corrupts memory silently and
the eventual failure looks like something else entirely. Over about 60% free,
lower it.

**What this lets you say:** "I sized each task's stack from measured high
water marks rather than guessing, and here are the before and after numbers."
That is a specific, checkable answer to a question that is asked constantly.

---

## Experiment 3 — watch the watchdog actually fire

Three faults, three different things learned. Each one runs normally for 15 s
first, so you can see healthy operation before the break.

```bash
# a hung low-priority task
pio run -e nucleo_rtos -t upload -t monitor \
  --project-option="build_flags=-D SENSOR_SIM=1 -D LOG_SINK=1 -D BUILD_BASELINE=0 -D FAULT_INJECT=1"
```

Expect `[FAULT] state task going quiet`, then about a second later
`[WDOG] state silent 10xx ms (limit 1000) -- rebooting`, then on the next boot
`[WDOG] recovered: 'state' task was silent 10xx ms before reset`. That last
line came out of `.noinit` RAM, which survives the reset.

Now `FAULT_INJECT=2` (hang the *sensor* task instead). Same shape, but it
reboots in ~250 ms rather than ~1 s, because the sampler's budget is tighter.
That is the per-task-timeout argument demonstrated rather than asserted.

Then the interesting one — a deadlock, with the state timeout widened so you
can watch what happens before the reboot:

```bash
pio run -e nucleo_rtos -t upload -t monitor \
  --project-option="build_flags=-D SENSOR_SIM=1 -D LOG_SINK=1 -D BUILD_BASELINE=0 -D FAULT_INJECT=3 -D WDOG_TMO_STATE_MS=15000"
```

The state task takes the mutex and never gives it back. Watch two things in
the diagnostics: `lock_timeouts` climbing, and the sampling interval staying
at 50 ms anyway. That is the 2 ms timeout in `fs_publish` earning its place —
the task with the deadline declines to wait on a lock indefinitely, logs the
failure, and keeps its cadence. Then the watchdog reboots the board.

**What this lets you say:** "My watchdog caught a deadlock I injected on
purpose, in 1.0 s, and named the task that hung. The sampler kept its 50 ms
deadline throughout because it won't block on a mutex for more than 2 ms."

---

## Experiment 4 — fill the queue on purpose

```bash
pio run -e nucleo_rtos -t upload -t monitor \
  --project-option="build_flags=-D SENSOR_SIM=1 -D LOG_SINK=1 -D BUILD_BASELINE=0 -D FAULT_INJECT=4"
```

The logger now takes 500 ms per write while records arrive every 50 ms — a
permanent deficit rather than a stall. Watch `queue depth` and `high` climb to
128 over roughly seven seconds, then `drops` start counting up.

Three things worth noticing, and they're the answer to "what happens when your
queue fills":

- The sampling interval **does not move**. Sends are non-blocking, so the
  sampler drops a record rather than waiting — which is the correct trade when
  the alternative is missing the next sample.
- `drops` is the early warning. A queue that fills isn't a hiccup, it means
  the design is under-provisioned for this sink.
- `seq` in the log has gaps, and the gaps are exactly the drops. The data says
  what it lost, which is better than quietly interpolating.

Try `-D FAULT_SLOW_LOGGER_US=100000` too (100 ms per write, still a deficit
but a smaller one) and see how much longer the 128-deep queue holds out. The
ratio between arrival rate, service rate and queue depth is the whole design,
and now you have numbers for it.

---

## While that's running: the host tests

```bash
make -C test run        # flight logic against synthetic trajectories
make -C test syntax     # compile-check every firmware file, every configuration
```

Worth reading `test/test_flight_logic.cpp` before the hardware lands. It's the
piece that found the landing detector could never fire, and it's the clearest
thing in the repo to talk through in an interview: four synthetic flights, one
of them 120 s of pure sensor noise asserting that noise never looks like a
launch.
