#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stddef.h>
#define F(x) (x)
struct __FlashStringHelper;
class SerialStub {
public:
    void begin(unsigned long) {}
    void println() {}
    void println(const char*) {}
    void print(const char*) {}
    int  printf(const char*, ...) { return 0; }
    void flush() {}
    void write(const uint8_t*, size_t) {}
};
extern SerialStub Serial;
void delay(unsigned long);
unsigned long millis();
unsigned long micros();
class EspStub { public: uint32_t getFreeHeap() { return 0; } };
extern EspStub ESP;
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "esp_timer.h"
#include "esp_system.h"
