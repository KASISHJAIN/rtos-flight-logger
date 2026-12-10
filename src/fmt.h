#pragma once
#include <stdint.h>
#include <stddef.h>

// ---------------------------------------------------------------------------
// Hand-rolled number formatting, used everywhere a log line is built.
//
// Two reasons, both practical. newlib-nano -- the C library every small STM32
// project links against -- ships with 64-bit integer and floating-point
// printf support compiled OUT by default, so "%llu" and "%.2f" silently
// print garbage. And snprintf in the per-sample write path costs more time
// and stack than the formatting is worth.
//
// Each function writes at p and returns a pointer one past the last character
// written. Nothing is null-terminated; the caller knows the length.
// ---------------------------------------------------------------------------

char* fmt_u32(char* p, uint32_t v);
char* fmt_i32(char* p, int32_t v);
char* fmt_u64(char* p, uint64_t v);
char* fmt_i64(char* p, int64_t v);
char* fmt_fixed2(char* p, float v);     // two decimal places
char* fmt_str(char* p, const char* s);
