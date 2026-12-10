# Measurement protocol

The claim is "the sampling interval holds under SD load." That is only worth
making if the two builds were measured under conditions that differed in
nothing but the scheduler.

## What gets recorded

Every sample carries `dt_us`: the microseconds between this wake and the
previous one, taken from the DWT cycle counter (`tb_micros64()`) inside the
sampling path itself — not derived afterwards from row timestamps, and not measured by
anything that could itself be delayed by the thing being measured.

The board also prints live stats every 5 s (`stats` task): online mean and
standard deviation of the interval, an absolute-error histogram, queue high
water mark, dropped sends, mutex timeouts, and per-task stack high water
marks. The SD log is the source of truth; the serial output is for watching it
happen.

## Keep identical between runs

- Same board, same BMP280, **same SD card**, same card formatting, same
  `SENSOR_SIM` and `LOG_SINK` setting.
- Same `SAMPLE_PERIOD_MS` (50) and same BMP280 oversampling — `SAMPLING_X16`
  on pressure is ~20 ms of conversion, which sets the floor on the period.
- Same `INJECT_SD_STALL`, `STALL_EVERY_N_WRITES`, `STALL_US`, `FLUSH_EVERY_N`.
- Same run length. 10 minutes at 20 Hz is ~12,000 samples, enough that the
  p99.9 means something.
- Both runs on the bench at rest, or both in the same thermal/vibration
  conditions. Don't compare a bench run to a car-ride run.

## Procedure

1. `pio run -e nucleo_base -t upload -t monitor` — run ~10 min, note the file
   name it prints (`/base_000.csv`).
2. `pio run -e nucleo_rtos -t upload -t monitor` — run ~10 min, note
   `/rtos_000.csv`.
3. Repeat both with `INJECT_SD_STALL 0` for the clean comparison.
4. Pull the card (or capture the serial port with `tools/capture_serial.py`
   when `LOG_SINK=1`), then:

```bash
python3 tools/analyze_jitter.py base_000.csv rtos_000.csv --nominal 50 \
    --plot interval.png
```

5. Run the pair at least three times. If the third run disagrees with the
   first two, the difference isn't the scheduler.

## Reading the output

- **std deviation** — the headline. How tightly the interval is held.
- **worst case / worst overshoot** — the other headline. The single longest
  gap in the flight, which is the one that loses apogee.
- **mean interval** — expect the baseline mean to sit well above nominal, not
  just its spikes. That's `delay()` being relative: sensor conversion and the
  write get added to every cycle, so a 50 ms period becomes ~72 ms plus
  stalls. The RTOS mean should land on 50 ms almost exactly.
- **p99 vs p99.9** — where the stalls hide. A good baseline median next to a
  terrible p99 is the exact shape of the problem.
- **samples >1.5× nominal** — missed deadlines, as a count and a percentage.

## Sizing the stacks with evidence

`uxTaskGetStackHighWaterMark` reports the smallest amount of free stack a task
has ever had. Run a full flight profile, then read the `stats` output:

- under ~15% free → raise the stack; silent overflow corrupts memory and the
  failure looks like something else entirely.
- over ~60% free → lower it; that RAM is doing nothing.

Record the final numbers. "I sized each stack from measured high water marks,
not guesses" is a specific, checkable answer.

## Writing it up

Fill the bracketed numbers from your own runs — don't estimate them:

> Rebuilt rocket avionics firmware on FreeRTOS (ESP32), splitting a single
> 20 Hz polling loop into prioritized sensor, logging, and flight-state tasks
> communicating over a queue, so slow SD writes could no longer block
> sampling; cut sampling-interval standard deviation from [fill] ms to
> [fill] ms and worst-case interval from [fill] ms to [fill] ms over
> [fill]-sample bench runs.

Then keep a second, smaller fact in reserve for the interview rather than the
page: the per-task watchdog, the mutex-vs-semaphore reasoning, or the landing
detector the host test disproved.
