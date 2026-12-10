#pragma once
#include <stdint.h>

// Reads register 0xD0 (chip ID) from a Bosch sensor over I2C, without any
// driver library involved. This is the only reliable way to tell a BMP280
// from a BME280: the purple GY-BM "ME/PM 280" boards use one PCB for both,
// and the silkscreen says nothing useful.
//
//   0x58 = BMP280     0x60 = BME280     0x61 = BME680
//   0x56, 0x57 = BMP280 engineering samples
//
// Returns 0x00 if nothing answers at that address.
uint8_t  baro_read_chip_id(uint8_t addr);
const char* baro_chip_name(uint8_t chip_id);
