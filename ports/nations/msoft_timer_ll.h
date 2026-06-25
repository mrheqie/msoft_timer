/**
 * @file    msoft_timer_ll.h
 * @brief   Soft Timer — Low-Level Port for Nations N32G430 MCU
 * @note    Compile with: msoft_timer_ll.c, and add core/ to include path.
 */

#ifndef _MSOFT_TIMER_LL_H_
#define _MSOFT_TIMER_LL_H_

#include <stdint.h>

uint32_t msoft_timer_ll_get(void);
void     msoft_timer_ll_set(uint32_t time_ms, void (*timer_ll_ov_cb)(void));

#endif /* _MSOFT_TIMER_LL_H_ */
