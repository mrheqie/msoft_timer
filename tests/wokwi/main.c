/**
 * @file    main.c
 * @brief   MSoft Timer — Wokwi Integration Test on STM32F103C8T6 (Blue Pill).
 *
 * Three software timers multiplexed onto a single TIM2 hardware timer.
 * Everything prints to USART1 (115200 baud) so the Serial Monitor shows
 * timer activity in real time.
 *
 *   Timer A  500 ms  periodic → toggles PC13 (built-in blue LED)
 *   Timer B 1000 ms  periodic → toggles PA0  (external green LED)
 *   Timer C 3000 ms  one-shot → flashes PA1, prints, deletes self
 */

#include "platform.h"
#include "msoft_timer.h"
#include "msoft_timer_ll.h"

static uint32_t timer_a_id, timer_b_id, timer_c_id;

static void timer_a_cb(void)
{
    static uint32_t n = 0;
    platform_led_toggle(0);          /* PC13 — 1 Hz blink */
    n++;
    if ((n & 0x03U) == 0) {         /* every 2 s */
        platform_uart_puts("[A] tick 2s\r\n");
    }
}

static void timer_b_cb(void)
{
    platform_led_toggle(1);          /* PA0 green */
    platform_uart_puts("[B] 1s\r\n");
}

static void timer_c_cb(void)
{
    platform_led_on(2);              /* PA1 yellow flash */
    platform_uart_puts("\r\n===== [C] ONE-SHOT FIRED @ 3s =====\r\n");

    for (volatile int i = 0; i < 40000; i++) __asm__("nop");
    platform_led_off(2);

    msoft_timer_delete(timer_c_id);
    platform_uart_puts("[C] deleted\r\n\r\n");
}

int main(void)
{
    platform_init();

    /* Startup blink ×3 — confirm firmware alive */
    for (int k = 0; k < 3; k++) {
        platform_led_on(0);
        for (volatile int i = 0; i < 80000; i++) __asm__("nop");
        platform_led_off(0);
        for (volatile int i = 0; i < 80000; i++) __asm__("nop");
    }

    platform_uart_puts("\r\n===== MSoft Timer — STM32F103 Wokwi =====\r\n");
    platform_uart_puts("  TIM2 @1kHz | 3 SW timers | 115200bd\r\n\r\n");

    struct msoft_timer_init_t init;
    init.msoft_timer_ll_set       = msoft_timer_ll_set;
    init.get_timer_ll_remain_val  = msoft_timer_ll_get;
    msoft_timer_init(&init);

    struct msoft_timer_creat_para_t p;
    p.is_start_atonce   = 1;
    p.is_real_time_task = 0;

    p.interv = 500;  p.is_loop = 1;  p.task_cb_fun = timer_a_cb;
    timer_a_id = msoft_timer_creat(&p);
    platform_uart_puts("[Init] Timer A  500ms loop → PC13\r\n");

    p.interv = 1000;  p.is_loop = 1;  p.task_cb_fun = timer_b_cb;
    timer_b_id = msoft_timer_creat(&p);
    platform_uart_puts("[Init] Timer B 1000ms loop → PA0\r\n");

    p.interv = 3000;  p.is_loop = 0;  p.task_cb_fun = timer_c_cb;
    timer_c_id = msoft_timer_creat(&p);
    platform_uart_puts("[Init] Timer C 3000ms 1shot → PA1\r\n\r\n");

    while (1) {
        msoft_timer_ov_check_prc();
    }
}
