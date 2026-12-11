#include "log.h"
#include <Arduino.h>
#include <stdarg.h>
#include <stdio.h>

void log_init(uint32_t baud) {
    Serial.begin(baud);
    delay(300);
}

void diag_printf(const char* fmt, ...) {
    char buf[160];
    buf[0] = '#';
    buf[1] = ' ';
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf + 2, sizeof(buf) - 4, fmt, ap);
    va_end(ap);
    if (n < 0) return;
    uint32_t len = (uint32_t)n + 2;
    if (len > sizeof(buf) - 2) len = sizeof(buf) - 2;
    buf[len++] = '\n';
    Serial.write((const uint8_t*)buf, len);
}

void log_raw(const char* buf, uint32_t len) {
    Serial.write((const uint8_t*)buf, len);
}

void log_flush() { Serial.flush(); }
