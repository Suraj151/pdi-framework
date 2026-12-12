/*************************** Preemptive Muitex ******************************
This file is part of the PDI stack.

This is free software. You can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
Created Date    : 1st June 2025
******************************************************************************/

#include "PreemptiveMutex.h"
#include "Cooperative.h"

/**
 * Constructor
 */
PreemptiveMutex::PreemptiveMutex() : m_locked(false), m_owner(nullptr), m_depth(0) {
    // Pre-reserve waiters so push_back() in lock() never reallocates.
    m_waiters.reserve(MAX_SCHEDULABLE_TASKS);
}

/**
 * Destructor
 */
PreemptiveMutex::~PreemptiveMutex() {

    while (!m_waiters.empty()) {
        
        Preemptive* f = m_waiters.front();
        m_waiters.erase(m_waiters.begin());
        f->m_waiting_on = nullptr;
        __i_preemptive_scheduler.add_to_ready(f);
    }
    m_locked = false;
    m_owner = nullptr;
    m_depth = 0;
}

/**
 * Who asks for a lock: the running cooperative task, else the scheduler's caller
 * (a preemptive task or the loop); nullptr from an sdk callback, which may hold none.
 */
static const void* lock_identity(iExecutive*& by, bool& coop){

    by = pdi_running_executive();
    coop = (nullptr != by && by == static_cast<iExecutive*>(__i_cooperative_scheduler.current));
    if (coop) return by;
    if (!__i_preemptive_scheduler.is_scheduler_context()) return nullptr;
    return __i_preemptive_scheduler.caller();
}

/**
 * Lock this mutex: a preemptive task waits parked among the waiters, a
 * cooperative one gives up its turn until the lock is free.
 */
void PreemptiveMutex::lock(){

    iExecutive* by = nullptr;
    bool coop = false;
    const void* me = lock_identity(by, coop);
    if (nullptr == me) return;

    while (true) {

        CRITICAL_SECTION_ENTER

        if (!m_locked) {

            m_locked = true;
            m_owner = me;
            m_depth = 1;
            if (by) by->lock_taken();
            CRITICAL_SECTION_EXIT
            return;
        }

        // re-entry by the holder counts a level rather than taking it again, so the
        // matching unlock releases only the level it paired with
        if (me == m_owner) {

            m_depth++;
            if (by) by->lock_taken();
            CRITICAL_SECTION_EXIT
            return;
        }

        if (coop) {

            CRITICAL_SECTION_EXIT
            __i_cooperative_scheduler.yield();
            continue;
        }

        if (__i_preemptive_scheduler.current) {

            Preemptive* self = __i_preemptive_scheduler.caller();
            m_waiters.push_back(self);
            self->m_waiting_on = this;
            __i_preemptive_scheduler.mute(); // park this current preemptive

            CRITICAL_SECTION_EXIT
            return;
        }

        CRITICAL_SECTION_EXIT
    }
}

/**
 * Unlock this mutex
 */
void PreemptiveMutex::unlock(){

    iExecutive* by = nullptr;
    bool coop = false;
    const void* me = lock_identity(by, coop);
    if (nullptr == me) return;

    CRITICAL_SECTION_ENTER

    // Only owner can unlock
    if (me != m_owner) {

        CRITICAL_SECTION_EXIT
        return;
    }

    if (by) by->lock_released();

    // an outer level still holds it, so nothing is handed on yet
    if (m_depth > 1) {

        m_depth--;
        CRITICAL_SECTION_EXIT
        if (by) by->end_if_asked();
        return;
    }

    if (!m_waiters.empty()) {

        Preemptive* f = m_waiters.front();     // FIFO;
        m_waiters.erase(m_waiters.begin());
        f->m_waiting_on = nullptr;
        f->lock_taken();
        m_owner = f;
        m_depth = 1;
        __i_preemptive_scheduler.add_to_ready(f);
    } else {

        m_locked = false;
        m_owner = nullptr;
        m_depth = 0;
    }

    CRITICAL_SECTION_EXIT
    if (by) by->end_if_asked();
}

/**
 * Lock this mutex and enable critical section.
 */
void PreemptiveMutex::critical_lock(){

    lock();
    cli();
}

/**
 * Unlock this mutex and enable critical section.
 */
void PreemptiveMutex::critical_unlock(){

    sei();
    unlock();
}

/**
 * Best-effort acquire. Returns true if we got the mutex, false otherwise.
 * Never calls mute() — safe in SDK / lwIP / NMI callback contexts where
 * mute() would park the wrong task and deadlock. Caller must unlock() iff
 * this returns true.
 */
/**
 * Drops a task ended while it waited, so the lock is never handed to it;
 * called with interrupts masked.
 */
void PreemptiveMutex::forget(Preemptive* f){

    for (size_t i = 0; i < m_waiters.size(); ++i) {
        if (m_waiters[i] == f) {
            m_waiters.erase(m_waiters.begin() + i);
            break;
        }
    }
    f->m_waiting_on = nullptr;
}

bool PreemptiveMutex::try_lock(){

    iExecutive* by = nullptr;
    bool coop = false;
    const void* me = lock_identity(by, coop);
    if (nullptr == me) return false;

    CRITICAL_SECTION_ENTER

    if (!m_locked) {
        m_locked = true;
        m_owner = me;
        m_depth = 1;
        if (by) by->lock_taken();
        CRITICAL_SECTION_EXIT
        return true;
    }

    // Re-entrant: already own it. Treat as success so caller's matching
    // unlock() pairing stays correct. (Mirrors regular lock() behavior.)
    if (me == m_owner) {
        m_depth++;
        if (by) by->lock_taken();
        CRITICAL_SECTION_EXIT
        return true;
    }

    CRITICAL_SECTION_EXIT
    return false;
}

PreemptiveMutex __lwip_mutex;
