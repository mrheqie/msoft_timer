/**
 * @file    msoft_timer_ll.c
 * @brief   Soft Timer — Low-Level Port for Nations N32G430 MCU (ARM Cortex-M4)
 * @details Uses TIM6 basic timer with prescaler = BSTIMClockFrequency / 1000
 *          so the auto-reload register is programmed directly in milliseconds.
 */

#include "n32g430_tim.h"
#include "msoft_timer_ll.h"
#include "msoft_timer.h"
#include <SEGGER_RTT.h>


uint32_t BSTIMClockFrequency = 0;
static void (*timer_callback)(void) = NULL;


/*******************************************************************************
 * RCC / NVIC / TIM Helpers
 ******************************************************************************/

uint32_t Common_BSTIM_RCC_Initialize(TIM_Module *TIMx, uint32_t hclk_division)
{
    uint32_t BSTIM_clock;
    RCC_ClocksType RCC_Clocks;

    RCC_AHB_Peripheral_Clock_Enable(RCC_AHB_PERIPH_GPIOA  |
                                    RCC_AHB_PERIPH_GPIOB  |
                                    RCC_AHB_PERIPH_GPIOC  |
                                    RCC_AHB_PERIPH_GPIOD);
    RCC_APB2_Peripheral_Clock_Enable(RCC_APB2_PERIPH_AFIO);
    RCC_Pclk1_Config(hclk_division);
    RCC_APB1_Peripheral_Clock_Enable(RCC_APB1_PERIPH_TIM6);
    RCC_Clocks_Frequencies_Value_Get(&RCC_Clocks);

    if (RCC_Clocks.HclkFreq > RCC_Clocks.Pclk1Freq) {
        BSTIM_clock = RCC_Clocks.Pclk1Freq * 2;
    } else {
        BSTIM_clock = RCC_Clocks.Pclk1Freq;
    }
    return BSTIM_clock;
}


void Common_TIM_NVIC_Initialize(IRQn_Type IRQ_number, FunctionalState command)
{
    NVIC_InitType NVIC_InitStructure;
    NVIC_InitStructure.NVIC_IRQChannel                = IRQ_number;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 0;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority     = 1;

    if (ENABLE == command) {
        NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
    } else {
        NVIC_InitStructure.NVIC_IRQChannelCmd = DISABLE;
    }
    NVIC_Initializes(&NVIC_InitStructure);
}


void Common_TIM_Base_Initialize(TIM_Module *TIMx, uint16_t period, uint16_t prescaler)
{
    TIM_TimeBaseInitType TIM_TimeBaseStructure;
    TIM_Base_Struct_Initialize(&TIM_TimeBaseStructure);
    TIM_TimeBaseStructure.Period    = period;
    TIM_TimeBaseStructure.Prescaler = prescaler;
    TIM_TimeBaseStructure.ClkDiv    = 0;
    TIM_TimeBaseStructure.CntMode   = TIM_CNT_MODE_UP;
    TIM_Base_Initialize(TIMx, &TIM_TimeBaseStructure);
}


/*******************************************************************************
 * LL Interface Implementation
 ******************************************************************************/

void msoft_timer_ll_init(void)
{
    BSTIMClockFrequency = Common_BSTIM_RCC_Initialize(TIM6, RCC_HCLK_DIV4);
    Common_TIM_NVIC_Initialize(TIM6_IRQn, ENABLE);
    TIM_Base_Reload_Mode_Set(TIM6, TIM_PSC_RELOAD_MODE_UPDATE);
    TIM_Interrupt_Enable(TIM6, TIM_INT_UPDATE);
    TIM_Off(TIM6);
}


void msoft_timer_ll_set(uint32_t time_ms, void (*timer_ll_ov_cb)(void))
{
    if (0 == time_ms) {
        TIM6->AR = 0;
        TIM_Off(TIM6);
        return;
    }

    timer_callback = ((void (*)(void))timer_ll_ov_cb);

    TIM6->CNT    = 0;
    TIM6->AR     = time_ms;
    TIM6->PSC    = BSTIMClockFrequency / 1000;
    TIM6->EVTGEN = TIM_PSC_RELOAD_MODE_UPDATE;
    TIM6->CTRL1 |= TIM_ON;
}


uint32_t msoft_timer_ll_get(void)
{
    return TIM_Auto_Reload_Get(TIM6) - TIM_Base_Count_Get(TIM6);
}


void TIM6_IRQHandler(void)
{
    if (TIM_Interrupt_Status_Get(TIM6, TIM_INT_UPDATE) != RESET) {
        if (timer_callback != NULL) {
            (timer_callback)();
        }
        TIM_Interrupt_Status_Clear(TIM6, TIM_INT_UPDATE);
    }
}


/*----------------------------------------------------------------------------
 * On-Chip Test (disabled — set to 1 for local testing only)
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
    if ((tick_cnt1 % 1) == 0) {
        SEGGER_RTT_printf(0, "Notify tick_cnt1 = %d\r\n", tick_cnt1);
        if ((tick_cnt1 / 1) == 30) {
            msoft_timer_delete(test_timer1);
        }
    }
}

void soft_timer_test_init(void)
{
    struct msoft_timer_init_t msoft_timer_init_p;
    msoft_timer_init_p.get_timer_ll_remain_val = msoft_timer_ll_get;
    msoft_timer_init_p.msoft_timer_ll_set       = msoft_timer_ll_set;
    msoft_timer_ll_init();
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
