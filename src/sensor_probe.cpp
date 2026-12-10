#include "sensor_probe.h"
#include <Wire.h>

uint8_t baro_read_chip_id(uint8_t addr) {
    Wire.beginTransmission(addr);
    Wire.write(0xD0);
    if (Wire.endTransmission() != 0) return 0x00;
    if (Wire.requestFrom((int)addr, 1) != 1) return 0x00;
    return (uint8_t)Wire.read();
}

const char* baro_chip_name(uint8_t chip_id) {
    switch (chip_id) {
        case 0x58: return "BMP280";
        case 0x60: return "BME280";
        case 0x61: return "BME680";
        case 0x56:
        case 0x57: return "BMP280 (early sample)";
        default:   return "unknown";
    }
}
