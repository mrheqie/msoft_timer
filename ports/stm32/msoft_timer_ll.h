/**
 * @file    msoft_timer_ll.h
 * @brief   Soft Timer — STM32F103 LL Port using TIM2 one-pulse mode.
 *
 * TIM2 is a 32-bit timer on APB1 (8 MHz).  Prescaler 7999 → 1 kHz tick.
 * Each timer tick = 1 ms exactly, no conversion needed.
 */

#ifndef _MSOFT_TIMER_LL_H_
#define _MSOFT_TIMER_LL_H_

#include <stdint.h>

uint32_t msoft_timer_ll_get(void);
void     msoft_timer_ll_set(uint32_t time_ms, void (*timer_ll_ov_cb)(void));

#endif
