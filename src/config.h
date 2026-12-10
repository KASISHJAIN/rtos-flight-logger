#pragma once
// ---------------------------------------------------------------------------
// Build-time configuration. Everything you would tune per airframe, per
// board, or per experiment is here.
// ---------------------------------------------------------------------------

// ---- Which build ----------------------------------------------------------
// BUILD_BASELINE selects the single-loop version. Both builds share this
// file, the sensor driver, the sink, the timebase and the record format, so
// the ONLY difference between them is who decides what runs when. That is
// what makes the comparison worth reporting.
#ifndef BUILD_BASELINE
#define BUILD_BASELINE 0
#endif
// Hardware self-test: no FreeRTOS, no tasks. Characterises the sensor and
// the card so the numbers the simulation assumes can be replaced with
// measured ones. See docs/HARDWARE.md.
#ifndef BUILD_BRINGUP
#define BUILD_BRINGUP 0
#endif

#if BUILD_BRINGUP
#define BUILD_TAG "bringup"
#elif BUILD_BASELINE
#define BUILD_TAG "base"
#else
#define BUILD_TAG "rtos"
#endif

// ---- Bring-up self-test parameters ---------------------------------------
#define BRINGUP_SENSOR_SAMPLES  200    // for noise and conversion-time stats
#define BRINGUP_SD_WRITES       2000   // ~100 s of flight at 20 Hz

// ---- Sensor ---------------------------------------------------------------
// 1 = synthetic flight profile (no BMP280 needed), 0 = real BMP280.
#ifndef SENSOR_SIM
#define SENSOR_SIM 1
#endif
#define BMP280_I2C_ADDR      0x76      // 0x77 on some breakouts
#define SIM_CONVERSION_US    20000UL   // stand-in for BMP280 x16 conversion
#define SIM_NOISE_M          0.6f      // roughly what a BMP280 actually does
#define SIM_SEA_LEVEL_PA     101325.0f

// ---- Sink -----------------------------------------------------------------
#define LOG_SINK_SD          0
#define LOG_SINK_SERIAL      1
#ifndef LOG_SINK
#define LOG_SINK LOG_SINK_SERIAL       // no card required until one exists
#endif
#define PIN_SD_CS            PIN_SD_CS_DEFAULT
#define CSV_HEADER           "seq,t_us,dt_us,pressure_pa,temp_c,alt_m,phase"
#define SERIAL_BAUD          115200

// ---- Timing ---------------------------------------------------------------
// The whole point of the project: this interval must hold under load.
#define SAMPLE_PERIOD_MS     50        // 20 Hz sampling
#define STATE_PERIOD_MS      100       // flight-state evaluation
#define WDOG_PERIOD_MS       100       // watchdog sweep
#define STATS_PERIOD_MS      5000      // diagnostics print

// ---- Task priorities (higher number = higher priority) --------------------
// Sampling outranks everything except the watchdog: it is the one job that
// must happen on time. Logging is deliberately the lowest real work.
#define PRIO_WDOG            5
#define PRIO_SENSOR          4
#define PRIO_STATE           3
#define PRIO_LOGGER          2
#define PRIO_STATS           1

// ---- Per-board memory -----------------------------------------------------
// Stack sizes are given in BYTES here and converted by STACK() in
// platform.h, because ESP32 takes a byte count and every other FreeRTOS port
// takes a word count. Getting that wrong gives you a stack a quarter of the
// intended size and a silent overflow weeks later.
#if defined(ESP32)
  #define PIN_SD_CS_DEFAULT  5
  #define STACK_SENSOR_B     3072
  #define STACK_LOGGER_B     4608
  #define STACK_STATE_B      2560
  #define STACK_WDOG_B       2048
  #define STACK_STATS_B      2816
  #define SAMPLE_QUEUE_LEN   64
#elif defined(STM32F1xx)
  // Blue Pill class: 20 KB of SRAM total. Everything is tight; see
  // docs/HARDWARE.md for the full budget.
  #define PIN_SD_CS_DEFAULT  PA4
  #define STACK_SENSOR_B     768
  #define STACK_LOGGER_B     1280
  #define STACK_STATE_B      640
  #define STACK_WDOG_B       512
  #define STACK_STATS_B      768
  #define SAMPLE_QUEUE_LEN   32          // 32 * 32 B = 1 KB, 1.6 s of slack
#else
  // Nucleo F4 class (F446RE: 128 KB SRAM, M4F at 180 MHz; F401RE: 96 KB, 84
  // MHz). Room to be comfortable, so these stacks are sized for headroom and
  // then trimmed from measured high water marks rather than the reverse.
  #define PIN_SD_CS_DEFAULT  PB6         // D10 on the Nucleo-64 Arduino header
  #define STACK_SENSOR_B     1536
  #define STACK_LOGGER_B     2560
  #define STACK_STATE_B      1024
  #define STACK_WDOG_B       512
  #define STACK_STATS_B      1280
  #define SAMPLE_QUEUE_LEN   128         // 128 * 32 B = 4 KB, 6.4 s of slack
#endif

// ---- Per-task watchdog timeouts (ms) --------------------------------------
// Each timeout is sized to that task's worst legitimate case. The logger is
// allowed to be slow (SD housekeeping is not a fault); the sensor task is not.
// Overridable from the command line (-D WDOG_TMO_STATE_MS=15000) so an
// experiment can widen one timeout without editing this file.
#ifndef WDOG_TMO_SENSOR_MS
#define WDOG_TMO_SENSOR_MS   250
#endif
#ifndef WDOG_TMO_LOGGER_MS
#define WDOG_TMO_LOGGER_MS   3000
#endif
#ifndef WDOG_TMO_STATE_MS
#define WDOG_TMO_STATE_MS    1000
#endif
#ifndef WDOG_TMO_STATS_MS
#define WDOG_TMO_STATS_MS    20000
#endif

// ---- Flight detection -----------------------------------------------------
#define LAUNCH_ALT_M         10.0f      // AGL that counts as "off the pad"
#define LAUNCH_RATE_MPS      5.0f
#define BURNOUT_RATE_FRAC    0.70f      // boost->coast at 70% of peak rate
#define APOGEE_CONSEC        3          // consecutive descending samples
#define LAND_SPREAD_M        3.0f       // peak-to-peak altitude over the window
#define LAND_WINDOW_MS       2000
#define LAND_ALT_M           15.0f
#define LAND_HOLD_MS         3000

// ---- Measurement harness --------------------------------------------------
// A real SD card stalls unpredictably, which makes an A/B hard to reproduce.
// INJECT_SD_STALL adds a deterministic, non-yielding busy-wait inside the
// write path so both builds see the identical insult. Run the A/B both ways:
// injected (reproducible) and clean (honest).
#define INJECT_SD_STALL      1
#define STALL_EVERY_N_WRITES 40
#define STALL_US             180000UL   // 180 ms, in the range a real card hits
// The injected stall is a busy-wait, so the idle task gets no time during it.
// 180 ms is well inside any default task-watchdog window; past a few seconds
// expect the platform's own watchdog to complain.

#define FLUSH_EVERY_N        10         // flush to the card every N records

// ---- Fault injection (see docs/EXPERIMENTS.md) ----------------------------
// Deliberately break one thing, to find out whether the protection actually
// works. A watchdog nobody has seen fire is a guess.
#define FAULT_NONE           0
#define FAULT_HANG_STATE     1   // state task stops checking in
#define FAULT_HANG_SENSOR    2   // sensor task stops checking in (tighter timeout)
#define FAULT_DEADLOCK       3   // state task takes the mutex and never releases it
#define FAULT_SLOW_LOGGER    4   // logger falls permanently behind; queue fills
#ifndef FAULT_INJECT
#define FAULT_INJECT         FAULT_NONE
#endif
#define FAULT_AFTER_MS       15000     // let it run normally first, then break it
#define FAULT_SLOW_LOGGER_US 500000UL  // 0.5 s per write vs 50 ms of arrivals
