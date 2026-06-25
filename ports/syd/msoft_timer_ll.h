/**
 * @file    msoft_timer_ll.h
 * @brief   Soft Timer — Low-Level Port for SYD MCU Platform
 * @note    Compile with: msoft_timer_ll.c, and add core/ to include path.
 */

#ifndef _MSOFT_TIMER_LL_H_
#define _MSOFT_TIMER_LL_H_

#include <stdint.h>

/*----------------------------------------------------------------------------
 * Hardware Timer Register Map (disabled — provided for reference)
 *----------------------------------------------------------------------------*/
#if 0
#define     __IO    volatile
#define TIMER_CTRL_BASE         0x50001000UL

/* ============================ TIMER =========================== */
typedef struct
{
    /* 0x00~0x2F */
    __IO  uint8_t  RSVD00[48];
    /* 0x30 */
    __IO  uint8_t  TIMER_0_EN:1;
    __IO  uint8_t  TIMER_1_EN:1;
    __IO  uint8_t  TIMER_2_EN:1;
    __IO  uint8_t  TIMER_3_EN:1;
    __IO  uint8_t  TIMER_0_RGLR:1;   //reload enable
    __IO  uint8_t  TIMER_1_RGLR:1;
    __IO  uint8_t  TIMER_2_RGLR:1;
    __IO  uint8_t  TIMER_3_RGLR:1;
    /* 0x31 */
    __IO  uint8_t  TIMER_0_INT_CLR:1;
    __IO  uint8_t  TIMER_1_INT_CLR:1;
    __IO  uint8_t  TIMER_2_INT_CLR:1;
    __IO  uint8_t  TIMER_3_INT_CLR:1;
    __IO  uint8_t  RSVD31:4;
    /* 0x32 */
    __IO  uint8_t  TIMER_0_INT_MASK:1;    //Don't mask TIMER_0_INT_STATUS
    __IO  uint8_t  TIMER_1_INT_MASK:1;    //Don't mask TIMER_1_INT_STATUS
    __IO  uint8_t  TIMER_2_INT_MASK:1;    //Don't mask TIMER_2_INT_STATUS
    __IO  uint8_t  TIMER_3_INT_MASK:1;    //Don't mask TIMER_3_INT_STATUS
    __IO  uint8_t  RSVD32:4;
    /* 0x33 */
    __IO  uint8_t  TIMER_0_INT_STATUS:1;
    __IO  uint8_t  TIMER_1_INT_STATUS:1;
    __IO  uint8_t  TIMER_2_INT_STATUS:1;
    __IO  uint8_t  TIMER_3_INT_STATUS:1;
    __IO  uint8_t  RSVD33:4;
    /* 0x34~0x37 */
    __IO  uint32_t  TIMER_0_VAL;
    /* 0x38~0x3b */
    __IO  uint32_t  TIMER_1_VAL;
    /* 0x3C~0x3F */
    __IO  uint32_t  TIMER_2_VAL;
    /* 0x40~0x43 */
    __IO  uint32_t  TIMER_3_VAL;
    /* 0x44~0x47 */
    __IO  uint32_t  TIMER_0_CNT;
    /* 0x48~0x4b */
    __IO  uint32_t  TIMER_1_CNT;
    /* 0x4C~0x4F */
    __IO  uint32_t  TIMER_2_CNT;
    /* 0x50~0x53 */
    __IO  uint32_t  TIMER_3_CNT;
} TIMER_CTRL_TYPE;
#endif /* 0 */

/*----------------------------------------------------------------------------
 * Public API — LL Interface
 *----------------------------------------------------------------------------*/
uint32_t msoft_timer_ll_get(void);
void     msoft_timer_ll_set(uint32_t time_ms, void (*timer_ll_ov_cb)(void));

#endif /* _MSOFT_TIMER_LL_H_ */
