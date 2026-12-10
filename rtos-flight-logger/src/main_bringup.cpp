// ---------------------------------------------------------------------------
// Hardware bring-up self-test. No FreeRTOS, no tasks, nothing to schedule --
// so a failure here is a wiring or a card problem and nothing else.
//
// It answers four questions, in order, and stops at the first one that fails:
// The sensor sections and the card sections are independent, so this is also
// the right thing to run with only one of the two wired up.
//
//   1. Is the BMP280 on the bus, and at which address?
//   2. How noisy is it really, and how long does a read actually take?
//   3. Does the SD card initialise, and does a file survive a read-back?
//   4. How long do writes actually take -- and does this card stall on its
//      own, or does the experiment need the injected stall to be repeatable?
//
// Question 4 is the interesting one. SIM_CONVERSION_US, SIM_NOISE_M and
// STALL_US in config.h are currently educated guesses; this replaces all
// three with measurements from the hardware in front of you.
// ---------------------------------------------------------------------------
#include "config.h"
#if BUILD_BRINGUP

#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
#include <SD.h>
#include <Adafruit_BMP280.h>
#include "sensor_probe.h"
#include "timebase.h"
#include "jitter.h"
#include "record.h"
#include "log.h"
#include "fmt.h"
#include <math.h>

static Adafruit_BMP280 bmp;
static uint8_t         bmp_addr = 0;

static void say_fixed(const char* label, float v, const char* unit) {
    char buf[20];
    *fmt_fixed2(buf, v) = 0;
    LOGF("    %-22s %s %s", label, buf, unit);
}

static void say_stats(const char* what, const JitterStats* j) {
    LOGF("    %-22s n=%lu min=%lu mean=%lu max=%lu us",
         what, (unsigned long)j->n, (unsigned long)j->min_us,
         (unsigned long)j->mean_us, (unsigned long)j->max_us);
    LOGF("    %-22s <1ms=%lu <2=%lu <5=%lu <10=%lu <20=%lu <50=%lu <100=%lu >=100=%lu",
         "distribution",
         (unsigned long)j->hist[0], (unsigned long)j->hist[1],
         (unsigned long)j->hist[2], (unsigned long)j->hist[3],
         (unsigned long)j->hist[4], (unsigned long)j->hist[5],
         (unsigned long)j->hist[6], (unsigned long)j->hist[7]);
}

// ---- 1. I2C scan ----------------------------------------------------------
static bool scan_i2c() {
    LOGF("[1] scanning I2C bus");
    int found = 0;
    for (uint8_t a = 0x08; a <= 0x77; a++) {
        Wire.beginTransmission(a);
        if (Wire.endTransmission() == 0) {
            LOGF("    device at 0x%02X%s", a,
                 (a == 0x76 || a == 0x77) ? "  <- BMP280/BME280 address" : "");
            found++;
            if (a == 0x76 || a == 0x77) bmp_addr = a;
        }
    }
    if (!found) {
        LOGF("    nothing responded. Check 3V3 and GND first, then SDA/SCL "
             "(PB9/PB8 on the Nucleo), then add 4.7k pull-ups to 3V3.");
        return false;
    }
    if (!bmp_addr) {
        LOGF("    devices found, but none at 0x76 or 0x77 -- that is not a BMP280");
        return false;
    }
    LOGF("    using 0x%02X", bmp_addr);
    return true;
}

// ---- 2. sensor noise and conversion time ---------------------------------
static bool test_sensor() {
    LOGF("[2] barometer at 0x%02X", bmp_addr);

    // Settle which chip this actually is before any driver gets involved.
    uint8_t chip = baro_read_chip_id(bmp_addr);
    LOGF("    chip id 0x%02X -> %s", chip, baro_chip_name(chip));
    if (chip == 0x60) {
        LOGF("    this is a BME280, not a BMP280. The firmware handles both; "
             "nothing to change. This self-test only drives the BMP280 path, "
             "so sections below are skipped.");
        return false;
    }
    if (chip != 0x58 && chip != 0x56 && chip != 0x57) {
        LOGF("    not a Bosch pressure sensor at this address");
        return false;
    }
    if (!bmp.begin(bmp_addr)) {
        LOGF("    begin() failed at an address that answered");
        return false;
    }
    bmp.setSampling(Adafruit_BMP280::MODE_NORMAL,
                    Adafruit_BMP280::SAMPLING_X2,
                    Adafruit_BMP280::SAMPLING_X16,
                    Adafruit_BMP280::FILTER_X2,
                    Adafruit_BMP280::STANDBY_MS_1);

    // Ground reference from the first 40 reads.
    double sum = 0.0;
    for (int i = 0; i < 40; i++) { sum += bmp.readPressure(); delay(10); }
    float ground = (float)(sum / 40);
    say_fixed("pad pressure", ground, "Pa");
    say_fixed("temperature", bmp.readTemperature(), "C");

    // Conversion time, and altitude noise at rest. Both are config constants
    // the simulation has been guessing.
    JitterStats conv; jit_reset(&conv);
    double a_sum = 0.0, a_sq = 0.0;
    float  a_min = 1e9f, a_max = -1e9f;
    for (int i = 0; i < BRINGUP_SENSOR_SAMPLES; i++) {
        uint64_t t0 = tb_micros64();
        float p = bmp.readPressure();
        float t = bmp.readTemperature();
        uint64_t t1 = tb_micros64();
        (void)t;
        jit_add(&conv, (int32_t)(t1 - t0), 0);
        float alt = pressure_to_altitude_m(p, ground);
        a_sum += alt; a_sq += (double)alt * alt;
        if (alt < a_min) a_min = alt;
        if (alt > a_max) a_max = alt;
        delay(SAMPLE_PERIOD_MS);
    }
    int n = BRINGUP_SENSOR_SAMPLES;
    double mean = a_sum / n;
    double sd   = sqrt((a_sq / n) - mean * mean);
    say_stats("read latency", &conv);
    say_fixed("altitude noise (1 sigma)", (float)sd, "m");
    say_fixed("altitude peak-to-peak", a_max - a_min, "m");
    LOGF("    -> set SIM_CONVERSION_US to about %lu and SIM_NOISE_M to the "
         "sigma above", (unsigned long)conv.mean_us);
    return true;
}

// ---- 3 & 4. card init, read-back, and write latency ----------------------
static bool test_card() {
    LOGF("[3] SD card");
    if (!SD.begin(PIN_SD_CS)) {
        LOGF("    begin() failed. Check CS is PB6/D10, that the module is "
             "powered correctly for its type (bare board -> 3V3, board with a "
             "regulator -> 5V), and that the card is FAT32.");
        return false;
    }
    if (SD.exists("/bringup.csv")) SD.remove("/bringup.csv");
    File f = SD.open("/bringup.csv", FILE_WRITE);
    if (!f) { LOGF("    cannot create /bringup.csv"); return false; }
    LOGF("    card initialised, /bringup.csv open");

    LOGF("[4] write latency over %d records", BRINGUP_SD_WRITES);
    JitterStats w, fl;
    jit_reset(&w); jit_reset(&fl);
    char line[64];
    uint32_t over10 = 0, over50 = 0, over100 = 0;
    uint64_t worst_at = 0;
    int32_t  worst_us = 0;

    for (int i = 0; i < BRINGUP_SD_WRITES; i++) {
        char* p = line;
        p = fmt_u32(p, (uint32_t)i);            *p++ = ',';
        p = fmt_u64(p, tb_micros64());          *p++ = ',';
        p = fmt_fixed2(p, 101325.0f);           *p++ = ',';
        p = fmt_fixed2(p, 21.25f);              *p++ = '\n';

        uint64_t t0 = tb_micros64();
        f.write((const uint8_t*)line, (size_t)(p - line));
        int32_t dt = (int32_t)(tb_micros64() - t0);
        jit_add(&w, dt, 0);
        if (dt > 10000)  over10++;
        if (dt > 50000)  over50++;
        if (dt > 100000) over100++;
        if (dt > worst_us) { worst_us = dt; worst_at = (uint64_t)i; }

        if ((i + 1) % FLUSH_EVERY_N == 0) {
            uint64_t t2 = tb_micros64();
            f.flush();
            jit_add(&fl, (int32_t)(tb_micros64() - t2), 0);
        }
    }
    f.close();

    say_stats("write", &w);
    say_stats("flush", &fl);
    LOGF("    writes over 10 ms: %lu   over 50 ms: %lu   over 100 ms: %lu",
         (unsigned long)over10, (unsigned long)over50, (unsigned long)over100);
    LOGF("    worst single write: %lu us (record %lu)",
         (unsigned long)worst_us, (unsigned long)worst_at);

    // Read-back: a write that returned without error still has to be there.
    File r = SD.open("/bringup.csv", FILE_READ);
    if (!r) { LOGF("    cannot reopen the file for read-back"); return false; }
    uint32_t lines = 0;
    while (r.available()) if (r.read() == '\n') lines++;
    LOGF("    read-back: %lu lines of %d expected, %lu bytes",
         (unsigned long)lines, BRINGUP_SD_WRITES, (unsigned long)r.size());
    r.close();
    if (lines != (uint32_t)BRINGUP_SD_WRITES) {
        LOGF("    MISMATCH -- the card accepted writes it did not keep. Try the "
             "other card and the other power arrangement before trusting any "
             "timing from this one.");
        return false;
    }

    // The verdict that decides how the real measurement gets run.
    LOGF("    verdict:");
    if (over50) {
        LOGF("      this card stalls on its own (%lu writes over 50 ms, worst "
             "%lu ms). Run the A/B with INJECT_SD_STALL=0 -- the card supplies "
             "the disturbance, and that is the honest headline number.",
             (unsigned long)over50, (unsigned long)(worst_us / 1000));
    } else if (over10) {
        LOGF("      mild stalls only (%lu writes over 10 ms, worst %lu ms). "
             "Run the A/B both ways: clean for the honest number, injected for "
             "a reproducible one.",
             (unsigned long)over10, (unsigned long)(worst_us / 1000));
    } else {
        LOGF("      no stall over 10 ms in %d writes. Either this card is very "
             "well behaved or the test is too short -- raise BRINGUP_SD_WRITES "
             "to 20000 and retry. If it stays clean, keep INJECT_SD_STALL=1 and "
             "say plainly that the stall was injected.", BRINGUP_SD_WRITES);
    }
    LOGF("      set STALL_US to the worst case above (%lu us) so the injected "
         "stall matches this card.", (unsigned long)worst_us);
    return true;
}

void setup() {
    log_init(SERIAL_BAUD);
    tb_init();
    LOGF("=== hardware bring-up self-test ===");
#if defined(ESP32)
    LOGF("sample period %d ms", SAMPLE_PERIOD_MS);
#else
    LOGF("core clock %lu Hz, sample period %d ms",
         (unsigned long)SystemCoreClock, SAMPLE_PERIOD_MS);
#endif

    LOGF("sections are independent: run this with only the card wired, or "
         "only the sensor, and ignore the other one's complaints");

    Wire.begin();
    bool sensor_ok = scan_i2c() && test_sensor();
    bool card_ok   = test_card();

    LOGF("=== summary: sensor %s, card %s ===",
         sensor_ok ? "OK" : "not working (or not wired)",
         card_ok   ? "OK" : "not working (or not wired)");
}

void loop() { delay(1000); }

#endif  // BUILD_BRINGUP
