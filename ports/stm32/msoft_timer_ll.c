/**
 * @file    msoft_timer_ll.c
 * @brief   Soft Timer — STM32F103 LL Port using TIM2 (manual stop).
 *
 * TIM2 @ 1 kHz tick (8 MHz / 8000).  We stop the timer manually in
 * the ISR instead of relying on one-pulse mode — more robust in
 * simulation.
 */

#include "msoft_timer_ll.h"
#include "msoft_timer.h"
#include <stddef.h>
#include <stdint.h>

typedef struct {
    volatile uint32_t CR1, CR2, SMCR, DIER, SR, EGR;
    volatile uint32_t CCMR1, CCMR2, CCER, CNT, PSC, ARR;
    uint32_t          _pad1;
    volatile uint32_t CCR1, CCR2, CCR3, CCR4;
    uint32_t          _pad2;
    volatile uint32_t DCR, DMAR;
} TIM_TypeDef;

#define TIM2_BASE       0x40000000U
#define TIM2            ((TIM_TypeDef *)TIM2_BASE)

#define TIM_CR1_CEN     (1U << 0)
#define TIM_DIER_UIE    (1U << 0)
#define TIM_SR_UIF      (1U << 0)

#define TIM2_PSC        7999        /* 8 MHz / 8000 = 1 kHz */


static void (*ov_callback)(void) = NULL;

void msoft_timer_ll_set(uint32_t time_ms, void (*timer_ll_ov_cb)(void))
{
    TIM2->CR1  &= ~TIM_CR1_CEN;       /* Stop                     */
    TIM2->DIER &= ~TIM_DIER_UIE;      /* Disable IRQ              */
    TIM2->SR   &= ~TIM_SR_UIF;        /* Clear pending flag       */

    if (time_ms == 0) {
        ov_callback = NULL;
        return;
    }

    ov_callback = timer_ll_ov_cb;

    TIM2->PSC  = TIM2_PSC;
    TIM2->ARR  = time_ms;
    TIM2->CNT  = 0;
    TIM2->EGR  = 1U;                  /* Latch shadow registers   */
    TIM2->SR   &= ~TIM_SR_UIF;
    TIM2->DIER = TIM_DIER_UIE;
    TIM2->CR1  |= TIM_CR1_CEN;        /* Start (continuous mode)  */
}

uint32_t msoft_timer_ll_get(void)
{
    if (TIM2->CR1 & TIM_CR1_CEN) {
        return TIM2->ARR - TIM2->CNT;
    }
    return 0;
}

void TIM2_IRQHandler(void)
{
    if (TIM2->SR & TIM_SR_UIF) {
        TIM2->SR   &= ~TIM_SR_UIF;
        TIM2->CR1  &= ~TIM_CR1_CEN;   /* Manual stop              */
        TIM2->DIER &= ~TIM_DIER_UIE;

        if (ov_callback != NULL) {
            ov_callback();
        }
    }
}
