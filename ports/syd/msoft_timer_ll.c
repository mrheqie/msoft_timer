/**
 * @file    msoft_timer_ll.c
 * @brief   Soft Timer — Low-Level Port for SYD MCU Platform
 * @details Uses SYD hardware timer #2 clocked at 32,768 Hz (RTC crystal).
 *          Conversion:  set_reg = 32768 * time_ms / 1000
 *                       rem_ms  = reg_cnt * 1000 / 32768
 */

#include "msoft_timer_ll.h"
#include "msoft_timer.h"
#include "ARMCM0.h"
#include "SEGGER_RTT.h"

#define SYD_TIMER_NUM   2

#define SYD_TIMER_GEN_(NUM, FUN)    TIMER_##NUM##FUN
#define SYD_TIMER_GEN(NUM, FUN)     SYD_TIMER_GEN_(NUM, FUN)
#define SYD_TIMER_USED(FUN)         SYD_TIMER_GEN(SYD_TIMER_NUM, FUN)

#define SYD_TIMER_IRQ_NUM_(NUM)     TIMER##NUM##_IRQn
#define SYD_TIMER_IRQ_NUM(NUM)      SYD_TIMER_IRQ_NUM_(NUM)
#define SYD_TIMER_IRQ_USED          SYD_TIMER_IRQ_NUM(SYD_TIMER_NUM)

static TIMER_CTRL_TYPE * TIMER_CTRL = ((TIMER_CTRL_TYPE *) TIMER_CTRL_BASE);
static void (*timer_callback)(void) = NULL;
extern void delay_us(uint16_t n);


void msoft_timer_ll_set(uint32_t time_ms, void (*timer_ll_ov_cb)(void))
{
    if (0 == time_ms) {
        TIMER_CTRL->SYD_TIMER_USED(_EN) = 0;
        delay_us(50);
        return;
    }

    __IO uint32_t set_reg_v = 32768 * time_ms / 1000;

    /* If the timer is already running, stop it first */
    if (TIMER_CTRL->SYD_TIMER_USED(_EN)) {
        NVIC_DisableIRQ(SYD_TIMER_IRQ_USED);
        TIMER_CTRL->SYD_TIMER_USED(_EN) = 0;
        delay_us(50);
    }

    TIMER_CTRL->SYD_TIMER_USED(_VAL) = set_reg_v;
    TIMER_CTRL->SYD_TIMER_USED(_VAL) = set_reg_v;
    TIMER_CTRL->SYD_TIMER_USED(_VAL) = set_reg_v;
    delay_us(100);

    TIMER_CTRL->SYD_TIMER_USED(_RGLR)     = 1;   /* 1: reload enable         */
    TIMER_CTRL->SYD_TIMER_USED(_INT_MASK) = 0;   /* 1: mask int              */
    timer_callback = ((void (*)(void))timer_ll_ov_cb);

    TIMER_CTRL->SYD_TIMER_USED(_INT_CLR) = 1;
    NVIC_EnableIRQ(SYD_TIMER_IRQ_USED);
    TIMER_CTRL->SYD_TIMER_USED(_EN) = 1;
    delay_us(50);
}


uint32_t msoft_timer_ll_get(void)
{
    uint32_t reg_cnt = 0;
    if (TIMER_CTRL->SYD_TIMER_USED(_EN)) {
        reg_cnt = TIMER_CTRL->SYD_TIMER_USED(_CNT);
    }
    return reg_cnt * 1000 / 32768;
}


void TIMER20_IRQHandler(void)
{
    if (TIMER_CTRL->SYD_TIMER_USED(_INT_STATUS) == 1) {
        TIMER_CTRL->SYD_TIMER_USED(_INT_CLR) = 1;
        if (timer_callback != NULL) {
            (timer_callback)();
        }
    }
}


/*----------------------------------------------------------------------------
 * On-Chip Test (disabled — set to 1 for local testing)
 *----------------------------------------------------------------------------*/
#if 0
static uint32_t test_timer[10] = {0};
uint32_t test_timer0;

void test_stimer0cb(void)
{
    static uint32_t tick_cnt0 = 0;
    tick_cnt0++;
    if ((tick_cnt0 % 1000) == 0) {
        if ((tick_cnt0 / 1000) == 10) {
            msoft_timer_delete(test_timer0);
        }
    }
}

uint32_t test_timer1;

void test_stimer1cb(void)
{
    static uint32_t tick_cnt1 = 0;
    tick_cnt1++;
    if ((tick_cnt1 % 5) == 0) {
        if ((tick_cnt1 / 5) == 3) {
            msoft_timer_delete(test_timer1);
        }
    }
}

void soft_timer_test_init(void)
{
    struct msoft_timer_init_t msoft_timer_init_p;
    msoft_timer_init_p.get_timer_ll_remain_val = msoft_timer_ll_get;
    msoft_timer_init_p.msoft_timer_ll_set       = msoft_timer_ll_set;
    msoft_timer_init(&msoft_timer_init_p);

    struct msoft_timer_creat_para_t msoft_timer_creat_para;

    msoft_timer_creat_para.interv            = 1;
    msoft_timer_creat_para.is_loop           = 1;
    msoft_timer_creat_para.is_start_atonce   = 1;
    msoft_timer_creat_para.task_cb_fun       = test_stimer0cb;
    test_timer0 = msoft_timer_creat(&msoft_timer_creat_para);

    msoft_timer_creat_para.interv            = 1000;
    msoft_timer_creat_para.is_loop           = 1;
    msoft_timer_creat_para.is_start_atonce   = 1;
    msoft_timer_creat_para.task_cb_fun       = test_stimer1cb;
    test_timer1 = msoft_timer_creat(&msoft_timer_creat_para);
}
#endif /* 0 */
