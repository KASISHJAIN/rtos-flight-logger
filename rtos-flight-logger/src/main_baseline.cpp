// ---------------------------------------------------------------------------
// BASELINE -- the version being argued against.
//
// One loop(), everything in order: read the sensor, write the log, repeat.
//
// It shares the sensor driver, the sink, the timebase, the altitude maths and
// the record format with the RTOS build. Only the scheduling differs, which
// is the whole reason the comparison is worth anything.
// ---------------------------------------------------------------------------
#include "config.h"
#if BUILD_BASELINE

#include <Arduino.h>
#include "sample_record.h"
#include "record.h"
#include "sensor.h"
#include "sink.h"
#include "timebase.h"
#include "jitter.h"
#include "log.h"
#include "fmt.h"

static float       s_ground_pa = 101325.0f;
static JitterStats s_jitter;

static void fatal(const char* msg) {
    for (;;) { LOGF("[FATAL] %s", msg); delay(2000); }
}

void setup() {
    log_init(SERIAL_BAUD);
    tb_init();
    LOGF("=== baseline (single loop) flight logger ===");

    if (!sensor_begin()) fatal("sensor init failed");
    if (!sink_begin())   fatal("log sink init failed");
    LOGF("[INIT] sensor: %s  sink: %s", sensor_name(), sink_name());

    double sum = 0.0;
    for (int i = 0; i < 40; i++) {
        float p, t;
        sensor_read(&p, &t);
        sum += p;
        delay(5);
    }
    s_ground_pa = (float)(sum / 40);
    jit_reset(&s_jitter);
}

void loop() {
    static uint32_t seq = 0, written = 0;
    static uint64_t prev_us = 0;

    SampleRecord r;
    r.seq   = seq++;
    r.t_us  = tb_micros64();
    r.dt_us = prev_us ? (int32_t)(r.t_us - prev_us) : 0;
    prev_us = r.t_us;

    sensor_read(&r.pressure_pa, &r.temp_c);
    r.altitude_m = pressure_to_altitude_m(r.pressure_pa, s_ground_pa);
    r.phase      = 0;

    char line[96];
    char* end = format_record(line, &r);
    sink_write(line, (uint32_t)(end - line));        // <-- stalls here

    if (++written % FLUSH_EVERY_N == 0) sink_flush();
#if INJECT_SD_STALL
    if (written % STALL_EVERY_N_WRITES == 0) tb_busy_wait_us(STALL_US);
#endif

    jit_add(&s_jitter, r.dt_us, SAMPLE_PERIOD_MS * 1000);
    if (written % 100 == 0) {
        LOGF("interval us: n=%lu mean=%ld sd=%ld max=%ld",
             (unsigned long)s_jitter.n, (long)s_jitter.mean_us,
             (long)jit_stddev_us(&s_jitter), (long)s_jitter.max_us);
    }

    // The whole problem in one line. delay() is relative: it sleeps 50 ms
    // starting NOW, so everything above -- sensor conversion, the write, the
    // sink's housekeeping -- is ADDED to the interval rather than absorbed
    // into it. The period is 50 ms plus however long this cycle took.
    delay(SAMPLE_PERIOD_MS);
}

#endif  // BUILD_BASELINE
