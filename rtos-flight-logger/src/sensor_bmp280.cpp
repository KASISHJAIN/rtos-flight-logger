#include "config.h"
#if !SENSOR_SIM

#include "sensor.h"
#include "sensor_probe.h"
#include "log.h"
#include <stdint.h>
#include <stdio.h>
#include <Wire.h>
#include <Adafruit_BMP280.h>
#include <Adafruit_BME280.h>

// Handles either chip, decided at runtime from the chip ID. The purple
// GY-BM "ME/PM 280" boards ship as BMP280 or BME280 on the same PCB, and the
// Adafruit libraries reject the wrong one outright -- which looks exactly
// like a wiring fault. Probing first turns a confusing failure into a line
// of log output.
static Adafruit_BMP280 s_bmp;
static Adafruit_BME280 s_bme;
static bool    s_is_bme  = false;
static uint8_t s_addr    = 0;
static char    s_name[32];

bool sensor_begin() {
    Wire.begin();

    // Try the configured address, then the other one. These breakouts ship
    // as 0x76 or 0x77 depending on how SDO is strapped.
    const uint8_t candidates[2] = { BMP280_I2C_ADDR,
                                    (BMP280_I2C_ADDR == 0x76) ? (uint8_t)0x77
                                                              : (uint8_t)0x76 };
    uint8_t chip = 0;
    for (int i = 0; i < 2 && !s_addr; i++) {
        uint8_t id = baro_read_chip_id(candidates[i]);
        if (id) { s_addr = candidates[i]; chip = id; }
    }
    if (!s_addr) {
        LOGF("[SENSOR] nothing answered at 0x76 or 0x77");
        return false;
    }
    LOGF("[SENSOR] chip id 0x%02X (%s) at 0x%02X",
         chip, baro_chip_name(chip), s_addr);

    if (chip == 0x60) {
        s_is_bme = true;
        if (!s_bme.begin(s_addr)) return false;
        // Same intent as the BMP280 settings below: heavy oversampling on
        // pressure, light on temperature, humidity off because it costs
        // conversion time and this is an altimeter.
        s_bme.setSampling(Adafruit_BME280::MODE_NORMAL,
                          Adafruit_BME280::SAMPLING_X2,    // temperature
                          Adafruit_BME280::SAMPLING_X16,   // pressure
                          Adafruit_BME280::SAMPLING_NONE,  // humidity
                          Adafruit_BME280::FILTER_X2,
                          Adafruit_BME280::STANDBY_MS_0_5);
        snprintf(s_name, sizeof(s_name), "BME280 @0x%02X", s_addr);
    } else {
        s_is_bme = false;
        if (!s_bmp.begin(s_addr)) return false;
        // Oversampling buys resolution and costs conversion time, and
        // conversion time is the floor on the sampling period. x16 on
        // pressure is ~20 ms: comfortable inside 50 ms, impossible inside 10.
        s_bmp.setSampling(Adafruit_BMP280::MODE_NORMAL,
                          Adafruit_BMP280::SAMPLING_X2,
                          Adafruit_BMP280::SAMPLING_X16,
                          Adafruit_BMP280::FILTER_X2,
                          Adafruit_BMP280::STANDBY_MS_1);
        snprintf(s_name, sizeof(s_name), "BMP280 @0x%02X", s_addr);
    }
    return true;
}

void sensor_read(float* pressure_pa, float* temp_c) {
    if (s_is_bme) {
        *temp_c      = s_bme.readTemperature();
        *pressure_pa = s_bme.readPressure();
    } else {
        *temp_c      = s_bmp.readTemperature();
        *pressure_pa = s_bmp.readPressure();
    }
}

const char* sensor_name() { return s_name; }

#endif
