#include "timebase.h"
#include <Arduino.h>

#if defined(ESP32)
  #include <esp_timer.h>

void     tb_init()       {}
uint64_t tb_micros64()   { return (uint64_t)esp_timer_get_time(); }

#else   // ---------------------------------------------------- STM32 (DWT)

static uint32_t s_cycles_per_us = 1;
static uint32_t s_last_cyc      = 0;
static uint64_t s_cyc_high      = 0;   // accumulated wraps, in cycles
static bool     s_have_dwt      = false;

void tb_init() {
#if defined(DWT) && defined(CoreDebug)
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0;
    DWT->CTRL  |= DWT_CTRL_CYCCNTENA_Msk;
    s_have_dwt  = (DWT->CYCCNT != 0) || true;   // enabled; counts from here
#endif
    s_cycles_per_us = SystemCoreClock / 1000000UL;
    if (s_cycles_per_us == 0) s_cycles_per_us = 1;
    s_last_cyc = 0;
    s_cyc_high = 0;
}

uint64_t tb_micros64() {
#if defined(DWT)
    if (s_have_dwt) {
        // Interrupts off for the read-and-extend: two tasks calling this
        // concurrently could otherwise each see a wrap and double-count it.
        uint32_t primask = __get_PRIMASK();
        __disable_irq();
        uint32_t now = DWT->CYCCNT;
        if (now < s_last_cyc) s_cyc_high += 0x100000000ULL;   // wrapped
        s_last_cyc = now;
        uint64_t total = s_cyc_high + now;
        if (!primask) __enable_irq();
        return total / s_cycles_per_us;
    }
#endif
    // Fallback for parts without DWT: 32-bit micros(), extended the same way.
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    uint32_t now = micros();
    if (now < s_last_cyc) s_cyc_high += 0x100000000ULL;
    s_last_cyc = now;
    uint64_t total = s_cyc_high + now;
    if (!primask) __enable_irq();
    return total;
}
#endif

void tb_busy_wait_us(uint32_t us) {
    uint64_t t0 = tb_micros64();
    while ((tb_micros64() - t0) < us) { /* spin, on purpose */ }
}
