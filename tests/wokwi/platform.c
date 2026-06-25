/**
 * @file    platform.c
 * @brief   Platform layer for STM32F103C8T6 (Blue Pill) Wokwi test.
 *
 * Clocks:   HSI = 8 MHz (AHB / APB1 / APB2, no prescaler)
 * USART1:   PA9(TX) / PA10(RX), 115200-8N1 polling
 * LEDs:     PC13 (built-in, active-low), PA0 + PA1 (active-high)
 * TIM2:     APB1 @ 8 MHz → PSC=7999 → 1 kHz tick (used by LL port)
 *
 * No sleep / no RTC — minimal hardware dependence for reliable
 * Wokwi simulation of the soft-timer scheduling logic.
 */

#include "platform.h"

/*============================================================================
 * Register Definitions
 *============================================================================*/

/* --- RCC --- */
#define RCC_BASE            0x40021000U
#define RCC_CFGR            (*(volatile uint32_t *)(RCC_BASE + 0x04U))
#define RCC_APB1ENR         (*(volatile uint32_t *)(RCC_BASE + 0x1CU))
#define RCC_APB2ENR         (*(volatile uint32_t *)(RCC_BASE + 0x18U))

#define RCC_APB1ENR_TIM2EN      (1U << 0)
#define RCC_APB2ENR_IOPAEN      (1U << 2)
#define RCC_APB2ENR_IOPCEN      (1U << 4)
#define RCC_APB2ENR_USART1EN    (1U << 14)

/* --- NVIC --- */
#define NVIC_ISER0          (*(volatile uint32_t *)0xE000E100U)

/* --- GPIO --- */
typedef struct {
    volatile uint32_t CRL;
    volatile uint32_t CRH;
    volatile uint32_t IDR;
    volatile uint32_t ODR;
    volatile uint32_t BSRR;
    volatile uint32_t BRR;
    volatile uint32_t LCKR;
} GPIO_TypeDef;

#define GPIOA_BASE          0x40010800U
#define GPIOC_BASE          0x40011000U
#define GPIOA               ((GPIO_TypeDef *)GPIOA_BASE)
#define GPIOC               ((GPIO_TypeDef *)GPIOC_BASE)

/* --- USART1 --- */
typedef struct {
    volatile uint32_t SR;
    volatile uint32_t DR;
    volatile uint32_t BRR;
    volatile uint32_t CR1;
    volatile uint32_t CR2;
    volatile uint32_t CR3;
    volatile uint32_t GTPR;
} USART_TypeDef;

#define USART1_BASE         0x40013800U
#define USART1              ((USART_TypeDef *)USART1_BASE)

#define USART_SR_TXE        (1U << 7)
#define USART_CR1_TE        (1U << 3)
#define USART_CR1_UE        (1U << 13)


/*============================================================================
 * USART1 — Polling TX
 *============================================================================*/

static void usart1_init(void)
{
    /* PA9  = TX: alternate-function push-pull, 2 MHz */
    GPIOA->CRH &= ~(0xFU << 4);
    GPIOA->CRH |=  (0xBU << 4);

    /* PA10 = RX: input floating */
    GPIOA->CRH &= ~(0xFU << 8);
    GPIOA->CRH |=  (0x4U << 8);

    /* 115200 baud @ 8 MHz HSI */
    USART1->BRR  = 0x45;
    USART1->CR1 |= USART_CR1_TE;
    USART1->CR1 |= USART_CR1_UE;
}

void platform_uart_putc(char c)
{
    volatile int timeout = 500000;
    while (!(USART1->SR & USART_SR_TXE) && --timeout > 0);
    USART1->DR = (uint8_t)c;
}

void platform_uart_puts(const char *s)
{
    while (*s) platform_uart_putc(*s++);
}

void platform_uart_print_dec(uint32_t val)
{
    char buf[12];
    int  pos = 11;
    buf[pos--] = '\0';
    if (val == 0) {
        buf[pos--] = '0';
    } else {
        while (val > 0 && pos >= 0) {
            buf[pos--] = '0' + (val % 10);
            val /= 10;
        }
    }
    platform_uart_puts(&buf[pos + 1]);
}


/*============================================================================
 * LEDs
 *============================================================================*/

static void gpio_leds_init(void)
{
    /* PC13: push-pull, 50 MHz (built-in LED, active-low) */
    GPIOC->CRH &= ~(0xFU << 20);
    GPIOC->CRH |=  (0x3U << 20);

    /* PA0: push-pull, 50 MHz */
    GPIOA->CRL &= ~(0xFU << 0);
    GPIOA->CRL |=  (0x3U << 0);

    /* PA1: push-pull, 50 MHz */
    GPIOA->CRL &= ~(0xFU << 4);
    GPIOA->CRL |=  (0x3U << 4);

    /* All off */
    GPIOC->BSRR = (1U << 13);
    GPIOA->BRR  = (1U << 0);
    GPIOA->BRR  = (1U << 1);
}

void platform_led_on(int n)
{
    switch (n) {
    case 0: GPIOC->BRR  = (1U << 13); break;
    case 1: GPIOA->BSRR = (1U << 0);  break;
    case 2: GPIOA->BSRR = (1U << 1);  break;
    }
}

void platform_led_off(int n)
{
    switch (n) {
    case 0: GPIOC->BSRR = (1U << 13); break;
    case 1: GPIOA->BRR  = (1U << 0);  break;
    case 2: GPIOA->BRR  = (1U << 1);  break;
    }
}

void platform_led_toggle(int n)
{
    switch (n) {
    case 0:
        if (GPIOC->ODR & (1U << 13))
            GPIOC->BRR  = (1U << 13);
        else
            GPIOC->BSRR = (1U << 13);
        break;
    case 1:
        if (GPIOA->ODR & (1U << 0))
            GPIOA->BRR  = (1U << 0);
        else
            GPIOA->BSRR = (1U << 0);
        break;
    case 2:
        if (GPIOA->ODR & (1U << 1))
            GPIOA->BRR  = (1U << 1);
        else
            GPIOA->BSRR = (1U << 1);
        break;
    }
}


/*============================================================================
 * Platform Init
 *============================================================================*/

void platform_init(void)
{
    /* 1. HSI = 8 MHz, no prescalers on AHB / APB1 / APB2 */
    RCC_CFGR = 0x00000000U;

    /* 2. Enable peripheral clocks: GPIOA/C, USART1, TIM2 */
    RCC_APB2ENR |= RCC_APB2ENR_IOPAEN
                |  RCC_APB2ENR_IOPCEN
                |  RCC_APB2ENR_USART1EN;
    RCC_APB1ENR |= RCC_APB1ENR_TIM2EN;

    for (volatile int i = 0; i < 100; i++) __asm__("nop");

    /* 3. GPIOs and USART */
    gpio_leds_init();
    usart1_init();

    /* 4. Enable TIM2 IRQ in NVIC (IRQ #28 → ISER0 bit 28) */
    NVIC_ISER0 = (1U << 28);
}
