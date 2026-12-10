#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stddef.h>
#define F(x) (x)
#define PA4 4
#define PB6 22
#define STM32F4xx 1
// NOTE: no printf() member, on purpose. Arduino's Print class has none on
// STM32, so if any firmware file calls Serial.printf this syntax check fails
// here instead of at flash time.
class SerialStub {
public:
    void begin(unsigned long) {}
    void println(const char*) {}
    void print(const char*) {}
    void flush() {}
    void write(const uint8_t*, size_t) {}
};
extern SerialStub Serial;
void delay(unsigned long);
unsigned long millis();
unsigned long micros();
#include "cmsis_stub.h"
#include <STM32FreeRTOS.h>
