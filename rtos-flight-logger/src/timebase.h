#pragma once
#include <stdint.h>

// ---------------------------------------------------------------------------
// 64-bit microsecond timebase. Deliberately free of FreeRTOS, because the
// baseline build has no scheduler and BOTH builds must timestamp with the
// same clock -- otherwise the A/B comparison is measuring two different
// rulers.
//
// STM32: the DWT cycle counter, a free-running 32-bit counter clocked at the
//        core frequency. Sub-microsecond resolution, and unlike SysTick it is
//        not touched by the RTOS. It wraps every ~60 s at 72 MHz, so
//        tb_micros64() extends it to 64 bits -- which requires being called
//        more than once per wrap. The 20 Hz sampler qualifies by a wide
//        margin; nothing else should be the sole caller.
// ESP32: esp_timer_get_time(), already 64-bit microseconds.
// ---------------------------------------------------------------------------

void     tb_init();
uint64_t tb_micros64();
void     tb_busy_wait_us(uint32_t us);   // blocking spin; does NOT yield
