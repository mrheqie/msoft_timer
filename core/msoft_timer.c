/**
 * @file    msoft_timer.c
 * @brief   Soft Timer Library - Core Implementation
 * @details Implements a delta-list software timer scheduler on top of a
 *          single hardware timer.  See msoft_timer.h for the public API.
 */

#include "msoft_timer.h"
#include <string.h>


#if MSOFT_TIMER_EN

/*============================================================================
 * Module-Level State
 *============================================================================*/

/** The single global timer controller instance */
static struct msoft_timer_ctl_t msoft_timer_ctl;


/*============================================================================
 * Internal Helpers
 *============================================================================*/

/**
 * @brief  Re-arm the hardware timer to the nearest pending deadline.
 * @param  ctimer_id  The timer slot being created/started (skipped during
 *                    elapsed-time compensation).
 * @param  last_en    The timer_en_mask value BEFORE the new timer was added.
 * @note   Called from within critical sections inherited from the caller
 *         (msoft_timer_creat or msoft_timer_start).
 */
static void msoft_timer_restart(uint32_t ctimer_id, uint32_t last_en)
{
    uint32_t remain_ms;

    remain_ms = msoft_timer_ctl.get_timer_ll_remain_val();
    if (last_en == 0) {
        remain_ms = 0;
    }

    /*
     * Compute how much wall-clock time has passed since the HW timer was
     * last armed.  If the counter wrapped or was re-programmed, fall back
     * to the full last-interval as a best-effort estimate.
     */
    uint32_t passed_time;
    if (msoft_timer_ctl.timer_last_interv >= remain_ms) {
        passed_time = msoft_timer_ctl.timer_last_interv - remain_ms;
    } else {
        passed_time = msoft_timer_ctl.timer_last_interv;
    }

    /* Adjust all OTHER active timers for elapsed time, find the minimum */
    uint32_t min_time = 0xFFFFFFFFU;
    for (int i = 0; i < MSOFT_TIMER_NUM_MAX; i++) {
        uint32_t c_idx = 1UL << i;

        if (msoft_timer_ctl.timer_en_mask & c_idx) {

            if (ctimer_id != (uint32_t)i) {
                if (msoft_timer_ctl.task[i].dest_ticker > passed_time) {
                    msoft_timer_ctl.task[i].dest_ticker -= passed_time;
                } else {
                    msoft_timer_ctl.task[i].dest_ticker = 1;
                }
            }

            if (msoft_timer_ctl.task[i].dest_ticker < min_time) {
                min_time = msoft_timer_ctl.task[i].dest_ticker;
            }
        }
    }

    if (min_time != 0xFFFFFFFFU) {
        msoft_timer_ctl.timer_last_interv = min_time;
        msoft_timer_ctl.msoft_timer_ll_set(min_time, msoft_timer_ll_int_ov_prc);
    }
}


/*============================================================================
 * ISR Context — Hardware Timer Overflow Handler
 *============================================================================*/

/**
 * @brief  Called from the platform LL hardware-timer ISR.
 * @note   Runs with interrupts disabled by hardware.  Do NOT add critical
 *         section guards here — the HW already masked interrupts.
 */
void msoft_timer_ll_int_ov_prc(void)
{
    uint32_t min_time = 0xFFFFFFFFU;

    for (int i = 0; i < MSOFT_TIMER_NUM_MAX; i++) {
        uint32_t c_idx = 1UL << i;

        if (msoft_timer_ctl.timer_en_mask & c_idx) {

            /* Decrement the countdown */
            if (msoft_timer_ctl.task[i].dest_ticker >= msoft_timer_ctl.timer_last_interv) {
                msoft_timer_ctl.task[i].dest_ticker -= msoft_timer_ctl.timer_last_interv;
            } else {
                msoft_timer_ctl.task[i].dest_ticker = 0;
            }

            /* Has this timer expired? */
            if (0 == msoft_timer_ctl.task[i].dest_ticker) {

                if (msoft_timer_ctl.task[i].is_real_time_task) {
                    /* Real-time: fire directly in ISR */
                    msoft_timer_ctl.task[i].task_cb_fun();
                } else {
                    /* Deferred: queue for main-loop processing */
                    msoft_timer_ctl.timer_ov_mask |= c_idx;
                }

                if (msoft_timer_ctl.timer_loop_mask & c_idx) {
                    /* Periodic: reload */
                    msoft_timer_ctl.task[i].dest_ticker =
                        msoft_timer_ctl.task[i].loop_interv;
                    if (msoft_timer_ctl.task[i].dest_ticker < min_time) {
                        min_time = msoft_timer_ctl.task[i].dest_ticker;
                    }
                } else {
                    /* One-shot: disable */
                    msoft_timer_ctl.timer_en_mask &= ~c_idx;
                }
            } else {
                /* Not expired yet — track the nearest deadline */
                if (msoft_timer_ctl.task[i].dest_ticker < min_time) {
                    min_time = msoft_timer_ctl.task[i].dest_ticker;
                }
            }
        }
    }

    /* Re-arm hardware timer to the nearest deadline */
    if (min_time != 0xFFFFFFFFU) {
        msoft_timer_ctl.timer_last_interv = min_time;
        msoft_timer_ctl.msoft_timer_ll_set(min_time, msoft_timer_ll_int_ov_prc);
    }

    /* All timers stopped — disable the hardware timer */
    if (msoft_timer_ctl.timer_en_mask == 0) {
        msoft_timer_ctl.timer_last_interv = 0;
        msoft_timer_ctl.msoft_timer_ll_set(0, NULL);
    }
}


/*============================================================================
 * Main-Loop Context — Deferred Callback Processing
 *============================================================================*/

void msoft_timer_ov_check_prc(void)
{
    for (int i = 0; i < MSOFT_TIMER_NUM_MAX; i++) {
        uint32_t c_idx = 1UL << i;

        MSOFT_TIMER_ENTER_CRITICAL();
        uint32_t pending = msoft_timer_ctl.timer_ov_mask & c_idx;
        if (pending) {
            msoft_timer_ctl.timer_ov_mask &= ~c_idx;
        }
        MSOFT_TIMER_EXIT_CRITICAL();

        if (pending) {
            if (msoft_timer_ctl.task[i].task_cb_fun) {
                msoft_timer_ctl.task[i].task_cb_fun();
            }
        }
    }
}


/*============================================================================
 * Public API
 *============================================================================*/

void msoft_timer_init(struct msoft_timer_init_t *p_init)
{
    memset(&msoft_timer_ctl, 0, sizeof(msoft_timer_ctl));

    msoft_timer_ctl.msoft_timer_ll_set      = p_init->msoft_timer_ll_set;
    msoft_timer_ctl.get_timer_ll_remain_val  = p_init->get_timer_ll_remain_val;
}


uint32_t msoft_timer_creat(struct msoft_timer_creat_para_t *para)
{
    uint32_t creat_id = INVALID_TIMER_ID;

    MSOFT_TIMER_ENTER_CRITICAL();

    for (int i = 0; i < MSOFT_TIMER_NUM_MAX; i++) {
        uint32_t c_idx = 1UL << i;

        if ((c_idx & msoft_timer_ctl.timer_use_mask) == 0) {
            /* Claim the slot */
            msoft_timer_ctl.timer_use_mask |= c_idx;
            msoft_timer_ctl.task[i].task_cb_fun      = para->task_cb_fun;
            msoft_timer_ctl.task[i].dest_ticker       = para->interv;
            msoft_timer_ctl.task[i].is_real_time_task = para->is_real_time_task;
            creat_id = (uint32_t)i;

            if (para->is_loop) {
                msoft_timer_ctl.timer_loop_mask |= c_idx;
                msoft_timer_ctl.task[i].loop_interv = para->interv;
            }

            if (para->is_start_atonce) {
                uint32_t last_en = msoft_timer_ctl.timer_en_mask;
                msoft_timer_ctl.timer_en_mask |= c_idx;
                msoft_timer_restart(creat_id, last_en);
            }
            break;
        }
    }

    MSOFT_TIMER_EXIT_CRITICAL();
    return creat_id;
}


uint32_t msoft_timer_start(uint32_t timer_id, uint32_t interv, uint8_t is_loop)
{
    /* Bug-fix: was '>', now '>=' to prevent OOB access at index == NUM_MAX */
    if (timer_id >= (uint32_t)MSOFT_TIMER_NUM_MAX) {
        return 1;
    }

    uint32_t timer_mask = 1UL << timer_id;

    MSOFT_TIMER_ENTER_CRITICAL();

    if (msoft_timer_ctl.timer_use_mask & timer_mask) {
        uint32_t last_en = msoft_timer_ctl.timer_en_mask;

        msoft_timer_ctl.timer_en_mask |= timer_mask;

        if (is_loop) {
            msoft_timer_ctl.timer_loop_mask |= timer_mask;
            msoft_timer_ctl.task[timer_id].loop_interv = interv;
        } else {
            msoft_timer_ctl.timer_loop_mask &= ~timer_mask;
        }

        msoft_timer_ctl.task[timer_id].dest_ticker = interv;
        msoft_timer_restart(timer_id, last_en);
    }

    MSOFT_TIMER_EXIT_CRITICAL();
    return 0;
}


uint32_t msoft_timer_stop(uint32_t timer_id)
{
    uint32_t timer_mask = 1UL << timer_id;

    MSOFT_TIMER_ENTER_CRITICAL();

    /* Clear any pending deferred callback to prevent spurious fire */
    msoft_timer_ctl.timer_ov_mask &= ~timer_mask;

    msoft_timer_ctl.timer_en_mask &= ~timer_mask;

    if (msoft_timer_ctl.timer_en_mask == 0) {
        msoft_timer_ctl.timer_last_interv = 0;
        msoft_timer_ctl.msoft_timer_ll_set(0, NULL);
    }

    MSOFT_TIMER_EXIT_CRITICAL();
    return 0;
}


uint32_t msoft_timer_delete(uint32_t timer_id)
{
    uint32_t timer_mask = 1UL << timer_id;

    MSOFT_TIMER_ENTER_CRITICAL();

    /* Clear pending callback (same rationale as msoft_timer_stop) */
    msoft_timer_ctl.timer_ov_mask &= ~timer_mask;
    msoft_timer_ctl.timer_en_mask  &= ~timer_mask;
    msoft_timer_ctl.timer_use_mask &= ~timer_mask;

    MSOFT_TIMER_EXIT_CRITICAL();
    return 0;
}

#endif /* MSOFT_TIMER_EN */
