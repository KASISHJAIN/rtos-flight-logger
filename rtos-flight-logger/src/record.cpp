#include "record.h"
#include "fmt.h"
#include <math.h>

// International Standard Atmosphere, referenced to the pad instead of sea
// level so altitude comes out AGL and the pad reads zero.
float pressure_to_altitude_m(float pressure_pa, float ground_pa) {
    return 44330.0f * (1.0f - powf(pressure_pa / ground_pa, 1.0f / 5.255f));
}

char* format_record(char* p, const SampleRecord* r) {
    p = fmt_u32(p, r->seq);              *p++ = ',';
    p = fmt_u64(p, r->t_us);             *p++ = ',';
    p = fmt_i32(p, r->dt_us);            *p++ = ',';
    p = fmt_fixed2(p, r->pressure_pa);   *p++ = ',';
    p = fmt_fixed2(p, r->temp_c);        *p++ = ',';
    p = fmt_fixed2(p, r->altitude_m);    *p++ = ',';
    p = fmt_u32(p, r->phase);            *p++ = '\n';
    return p;
}
