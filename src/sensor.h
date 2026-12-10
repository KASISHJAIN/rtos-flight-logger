#pragma once
#include <stdint.h>

// One interface, two implementations (sensor_bmp280.cpp / sensor_sim.cpp),
// selected by SENSOR_SIM in config.h. The task code never knows which it got,
// which is what lets the whole RTOS stack be exercised and measured before
// the hardware arrives.
bool        sensor_begin();
void        sensor_read(float* pressure_pa, float* temp_c);
const char* sensor_name();
