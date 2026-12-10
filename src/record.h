#pragma once
#include "sample_record.h"

// Shared by the RTOS logger task and the baseline loop, so the two logs are
// byte-comparable and neither build gets its own subtly different maths.
float pressure_to_altitude_m(float pressure_pa, float ground_pa);
char* format_record(char* p, const SampleRecord* r);   // returns one past the end
