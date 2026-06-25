/**
 * @file    platform.h
 * @brief   Platform abstraction for STM32F103C8T6 (Blue Pill) Wokwi test.
 */

#ifndef _PLATFORM_H_
#define _PLATFORM_H_

#include <stdint.h>

void platform_init(void);

void platform_uart_putc(char c);
void platform_uart_puts(const char *s);
void platform_uart_print_dec(uint32_t val);

/* LED 0 = PC13 (active-low), LED 1 = PA0, LED 2 = PA1 (active-high) */
void platform_led_on (int n);
void platform_led_off(int n);
void platform_led_toggle(int n);

#endif
