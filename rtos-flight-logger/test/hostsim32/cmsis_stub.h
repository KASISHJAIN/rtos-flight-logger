#pragma once
#include <stdint.h>
typedef struct { volatile uint32_t CTRL; volatile uint32_t CYCCNT; } DWT_Type;
typedef struct { volatile uint32_t DEMCR; } CoreDebug_Type;
extern DWT_Type*        DWT;
extern CoreDebug_Type*  CoreDebug;
#define DWT_CTRL_CYCCNTENA_Msk     (1u << 0)
#define CoreDebug_DEMCR_TRCENA_Msk (1u << 24)
extern uint32_t SystemCoreClock;
uint32_t __get_PRIMASK();
void     __disable_irq();
void     __enable_irq();
void     NVIC_SystemReset();
