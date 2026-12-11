#pragma once
#include <stdint.h>

// ---------------------------------------------------------------------------
// Diagnostic logging to the console.
//
// Arduino's Print class has no printf(); ESP32 adds one, STM32duino does not.
// So diagnostics go through diag_printf, which is vsnprintf-based and
// therefore subject to the newlib-nano limits described in fmt.h:
//
//   USE %d %ld %lu %u %s %c and nothing else.
//   NEVER %f or %llu -- format those with fmt_fixed2 / fmt_u64 first.
//
// Diagnostic lines are prefixed so a serial capture can be split back into
// CSV rows and human text:  '#' = diagnostics, everything else = data.
// ---------------------------------------------------------------------------

void log_init(uint32_t baud);
void diag_printf(const char* fmt, ...);
void log_raw(const char* buf, uint32_t len);   // data path: no prefix added
void log_flush();

#define LOGF(...) diag_printf(__VA_ARGS__)
