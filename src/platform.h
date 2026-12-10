#pragma once
#include <Arduino.h>
#include "timebase.h"

// ---------------------------------------------------------------------------
// Thin shim over the differences between FreeRTOS ports, so the task code
// reads the same on STM32 and ESP32.
//
// Three things actually differ and all three have bitten people:
//   1. stack depth units -- bytes on ESP32, words everywhere else;
//   2. task creation -- ESP32 wants a core affinity;
//   3. how a variable survives a software reset.
// ---------------------------------------------------------------------------

#if defined(ESP32)
  #include <freertos/FreeRTOS.h>
  #include <freertos/task.h>
  #include <freertos/queue.h>
  #include <freertos/semphr.h>
  #include <esp_system.h>

  #define STACK(bytes)  (bytes)
  // Pin every task to one core on purpose: spreading them across two cores
  // would hide the preemption this project exists to demonstrate.
  #define APP_CORE 1
  #define TASK_CREATE(fn, name, stack, prio, handle) \
      xTaskCreatePinnedToCore((fn), (name), STACK(stack), nullptr, (prio), (handle), APP_CORE)

  #define PLAT_PERSIST RTC_DATA_ATTR               // survives a software reset
  static inline void plat_reboot() { esp_restart(); }

#else   // ------------------------------------------------------------ STM32
  #include <STM32FreeRTOS.h>

  #define STACK(bytes)  ((bytes) / sizeof(StackType_t))
  #define TASK_CREATE(fn, name, stack, prio, handle) \
      xTaskCreate((fn), (name), STACK(stack), nullptr, (prio), (handle))

  // .noinit is not cleared by the startup code, so a variable here survives
  // NVIC_SystemReset(). This is how the watchdog reports which task hung on
  // the boot AFTER the reset. (RTC backup registers would also work and
  // survive a power cycle, at the cost of enabling the backup domain.)
  #define PLAT_PERSIST __attribute__((section(".noinit")))
  static inline void plat_reboot() { NVIC_SystemReset(); }
#endif

static inline uint64_t plat_micros64() { return tb_micros64(); }
