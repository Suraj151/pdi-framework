/***************************** Execution Interface ****************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

The rule every port shares for ending a task: never while it holds a framework
lock. A port supplies only how to stop, wake and end one of its tasks, and how
to tell what it holds when its kernel already knows.

Author          : Suraj I.
created Date    : 11th Dec 2026
******************************************************************************/

#include <interface/pdi.h>

volatile int __pdi_pending_ends = 0;

/**
 * Ends the task, never while it holds a framework lock: holding none it ends
 * at once, else it is flagged and woken, and ends itself once it holds none.
 */
void iExecutive::terminate()
{
    bool asked = false;
    CRITICAL_SECTION_ENTER
    asked = m_cancel;
    CRITICAL_SECTION_EXIT
    if (asked) return;
    freeze();
    if (!holds_locks()) {
        end_now();
        return;
    }
    CRITICAL_SECTION_ENTER
    m_cancel = true;
    __pdi_pending_ends = __pdi_pending_ends + 1;
    CRITICAL_SECTION_EXIT
    wake();
}

/**
 * Counts a framework lock the task took, called by a mutex at the point
 * the lock became the task's.
 */
void iExecutive::lock_taken()
{
    __atomic_store_n(&m_locks_held, (uint16_t)(__atomic_load_n(&m_locks_held, __ATOMIC_RELAXED) + 1), __ATOMIC_RELEASE);
}

/**
 * Counts a framework lock the task let go; the end, if one was asked, is
 * taken by end_if_asked() where the port can end a task.
 */
void iExecutive::lock_released()
{
    uint16_t held = __atomic_load_n(&m_locks_held, __ATOMIC_RELAXED);
    if (held > 0) __atomic_store_n(&m_locks_held, (uint16_t)(held - 1), __ATOMIC_RELEASE);
}

/**
 * Ends the calling task when an end was asked of it and it holds no lock;
 * for ports whose mutex does not count holds.
 */
void iExecutive::end_if_asked()
{
    bool asked = false;
    CRITICAL_SECTION_ENTER
    asked = m_cancel;
    CRITICAL_SECTION_EXIT
    if (!asked || holds_locks()) return;
    leaving();
    end_self();
}

/**
 * Notes the task left on its own, for one whose end was still pending.
 */
void iExecutive::leaving()
{
    CRITICAL_SECTION_ENTER
    if (m_cancel) {
        m_cancel = false;
        __pdi_pending_ends = __pdi_pending_ends - 1;
    }
    CRITICAL_SECTION_EXIT
}
