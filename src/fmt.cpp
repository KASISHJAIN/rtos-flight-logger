#include "fmt.h"
#include <math.h>

static char* rev_digits(char* p, uint64_t v) {
    char buf[20];
    int n = 0;
    do { buf[n++] = (char)('0' + (v % 10)); v /= 10; } while (v);
    while (n) *p++ = buf[--n];
    return p;
}

char* fmt_u64(char* p, uint64_t v) { return rev_digits(p, v); }
char* fmt_u32(char* p, uint32_t v) { return rev_digits(p, v); }

char* fmt_i64(char* p, int64_t v) {
    if (v < 0) { *p++ = '-'; return rev_digits(p, (uint64_t)(-(v + 1)) + 1ULL); }
    return rev_digits(p, (uint64_t)v);
}

char* fmt_i32(char* p, int32_t v) { return fmt_i64(p, (int64_t)v); }

char* fmt_fixed2(char* p, float v) {
    if (isnan(v)) return fmt_str(p, "nan");
    if (isinf(v)) return fmt_str(p, v < 0 ? "-inf" : "inf");
    bool neg = (v < 0.0f);
    if (neg) v = -v;
    // Round at the hundredth, then split: no float formatting anywhere.
    uint64_t scaled = (uint64_t)(v * 100.0f + 0.5f);
    if (neg && scaled) *p++ = '-';
    p = rev_digits(p, scaled / 100);
    *p++ = '.';
    uint32_t frac = (uint32_t)(scaled % 100);
    *p++ = (char)('0' + frac / 10);
    *p++ = (char)('0' + frac % 10);
    return p;
}

char* fmt_str(char* p, const char* s) {
    while (*s) *p++ = *s++;
    return p;
}
