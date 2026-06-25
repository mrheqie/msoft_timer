/**
 * @file    msoft_timer.h
 * @brief   Soft Timer Library - Core Header
 * @details A platform-agnostic software timer scheduler that multiplexes
 *          multiple virtual timers onto a single hardware timer.
 *          Supports one-shot and periodic timers with optional ISR-context
 *          (real-time) callback execution.
 *
 * Usage:
 *   1. Implement msoft_timer_ll_set() and msoft_timer_ll_get() for your MCU.
 *   2. Call msoft_timer_init() with pointers to those two functions.
 *   3. Create timers with msoft_timer_creat().
 *   4. Call msoft_timer_ov_check_prc() periodically in your main loop.
 *   5. Wire the hardware timer ISR to call msoft_timer_ll_int_ov_prc().
 */

#ifndef _MSOFT_TIMER_H_
#define _MSOFT_TIMER_H_

#include <stdint.h>

/*----------------------------------------------------------------------------
 * Configuration
 *----------------------------------------------------------------------------*/
#define MSOFT_TIMER_EN          1

#define MSOFT_TIMER_NUM_MAX     10      /* Max timer slots (max 32)        */
#define INVALID_TIMER_ID        0xFFFFFFFFU

#if (MSOFT_TIMER_NUM_MAX > 32)
#error "MSOFT_TIMER_NUM_MAX must not exceed 32 (limited by uint32_t bitmask)"
#endif

/*----------------------------------------------------------------------------
 * Critical Section Macros (platform auto-detection)
 *
 * These guard shared-state mutations in main-loop functions against the
 * hardware timer ISR.  Override by defining your own macros BEFORE
 * including this header:
 *
 *   #define MSOFT_TIMER_ENTER_CRITICAL()  my_enter_critical()
 *   #define MSOFT_TIMER_EXIT_CRITICAL()   my_exit_critical()
 *   #include "msoft_timer.h"
 *----------------------------------------------------------------------------*/
#ifndef MSOFT_TIMER_ENTER_CRITICAL

  /* ARM Cortex-M: CMSIS intrinsics (GCC, ARMCC, Clang for ARM) */
  #if defined(__CC_ARM) || defined(__ARMCC_VERSION) || \
      (defined(__GNUC__) && (defined(__ARM_ARCH_6M__)  || \
                             defined(__ARM_ARCH_7M__)  || \
                             defined(__ARM_ARCH_7EM__) || \
                             defined(__ARM_ARCH_8M_BASE__) || \
                             defined(__ARM_ARCH_8M_MAIN__)))
    /**
     * Use inline assembly rather than CMSIS __disable_irq() /
     * __enable_irq() so the library compiles on bare-metal
     * toolchains without CMSIS headers.
     */
    #define MSOFT_TIMER_ENTER_CRITICAL()  __asm__ volatile("cpsid i" ::: "memory")
    #define MSOFT_TIMER_EXIT_CRITICAL()   __asm__ volatile("cpsie i" ::: "memory")

  /* IAR for ARM */
  #elif defined(__ICCARM__)
    #define MSOFT_TIMER_ENTER_CRITICAL()  __disable_interrupt()
    #define MSOFT_TIMER_EXIT_CRITICAL()   __enable_interrupt()

  /* AVR (Arduino Uno, etc.) */
  #elif defined(__AVR__)
    #include <avr/interrupt.h>
    #define MSOFT_TIMER_ENTER_CRITICAL()  cli()
    #define MSOFT_TIMER_EXIT_CRITICAL()   sei()

  /* Unknown platform — user MUST provide definitions */
  #else
    #define MSOFT_TIMER_ENTER_CRITICAL_NEED_DEFINITION
    #warning "MSOFT_TIMER: no critical-section implementation for this platform." \
             "Define MSOFT_TIMER_ENTER_CRITICAL() / MSOFT_TIMER_EXIT_CRITICAL()" \
             " before including msoft_timer.h."
  #endif
#endif /* MSOFT_TIMER_ENTER_CRITICAL */

/*----------------------------------------------------------------------------
 * Type Definitions
 *----------------------------------------------------------------------------*/

/** Hardware timer overflow callback type */
typedef void (*timer_ll_ov_cb_t)(void);

/** Per-timer task descriptor */
struct msoft_timer_task_t {
    uint32_t dest_ticker;           /* Remaining ticks until fire            */
    uint32_t loop_interv;           /* Reload value for periodic timers      */
    void   (*task_cb_fun)(void);    /* User callback                         */
    uint8_t  is_real_time_task;     /* 1 = fire in ISR, 0 = deferred         */
};

/** Central timer controller (global singleton) */
struct msoft_timer_ctl_t {
    uint32_t timer_last_interv;     /* Duration HW timer was last set for    */
    uint32_t timer_use_mask;        /* Bitmask: slots in use (created)       */
    uint32_t timer_en_mask;         /* Bitmask: slots counting down          */
    uint32_t timer_loop_mask;       /* Bitmask: periodic slots               */
    uint32_t timer_ov_mask;         /* Bitmask: pending deferred callbacks   */
    struct msoft_timer_task_t task[MSOFT_TIMER_NUM_MAX];
    void   (*msoft_timer_ll_set)(uint32_t set_ms, timer_ll_ov_cb_t ov_cb);
    uint32_t (*get_timer_ll_remain_val)(void);
};

/** Parameters for creating a timer */
struct msoft_timer_creat_para_t {
    uint32_t interv;                /* Interval in milliseconds              */
    uint8_t  is_start_atonce;       /* 1 = start immediately after create    */
    uint8_t  is_loop;               /* 1 = periodic, 0 = one-shot            */
    uint8_t  is_real_time_task;     /* 1 = callback in ISR context           */
    void   (*task_cb_fun)(void);    /* User callback function                */
};

/** Parameters for initializing the scheduler */
struct msoft_timer_init_t {
    void   (*msoft_timer_ll_set)(uint32_t set_ms, timer_ll_ov_cb_t ov_cb);
    uint32_t (*get_timer_ll_remain_val)(void);  /* Returns remaining ms      */
};

/*----------------------------------------------------------------------------
 * Public API
 *----------------------------------------------------------------------------*/

/**
 * @brief  Initialize the soft-timer scheduler.
 * @param  p_init  Pointer to init struct with LL function pointers.
 * @note   Must be called before any other API function.
 */
void msoft_timer_init(struct msoft_timer_init_t *p_init);

/**
 * @brief  Create a new software timer.
 * @param  para  Timer parameters (interval, loop, callback, etc.).
 * @return Timer ID (0..MSOFT_TIMER_NUM_MAX-1) on success, INVALID_TIMER_ID
 *         if no free slot is available.
 */
uint32_t msoft_timer_creat(struct msoft_timer_creat_para_t *para);

/**
 * @brief  Start (or restart) an existing timer with a new interval.
 * @param  timer_id  Timer ID returned by msoft_timer_creat().
 * @param  interv    New interval in milliseconds.
 * @param  is_loop   1 = periodic, 0 = one-shot.
 * @return 0 on success, 1 if timer_id is out of range.
 */
uint32_t msoft_timer_start(uint32_t timer_id, uint32_t interv, uint8_t is_loop);

/**
 * @brief  Stop a running timer.
 * @param  timer_id  Timer ID.
 * @return 0 on success (always succeeds for valid ID).
 */
uint32_t msoft_timer_stop(uint32_t timer_id);

/**
 * @brief  Delete a timer and release its slot.
 * @param  timer_id  Timer ID.
 * @return 0 on success.
 */
uint32_t msoft_timer_delete(uint32_t timer_id);

/**
 * @brief  Process deferred (non-real-time) timer callbacks.
 * @note   Call this periodically from your main loop / super-loop.
 *         Real-time timers fire directly in the ISR and skip this queue.
 */
void msoft_timer_ov_check_prc(void);

/**
 * @brief  Hardware timer ISR entry point.
 * @note   The platform LL ISR MUST call this function when the hardware
 *         timer overflows / matches.
 */
void msoft_timer_ll_int_ov_prc(void);

#endif /* _MSOFT_TIMER_H_ */
