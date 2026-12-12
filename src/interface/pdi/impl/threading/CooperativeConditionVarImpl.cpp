/*************************** Cooperative Condvar ******************************
This file is part of the PDI stack.

This is free software. You can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
Created Date    : 11th Dec 2026
******************************************************************************/

#include <interface/pdi.h>
#include "CooperativeConditionVarImpl.h"

#ifdef ENABLE_CONTEXTUAL_EXECUTION

/**
 * Lets the mutex go, yields until a notify reaches this wait, then takes
 * the mutex again; called from a cooperative task holding the mutex.
 */
void CooperativeConditionVarImpl::wait(iMutex& mtx){

    uint32_t ticket = 0;
    CRITICAL_SECTION_ENTER
    ticket = m_next_ticket++;
    CRITICAL_SECTION_EXIT

    mtx.unlock();
    for (;;) {
        bool woken = false;
        CRITICAL_SECTION_ENTER
        woken = (int32_t)(m_woken_upto - ticket) > 0;
        CRITICAL_SECTION_EXIT
        if (woken) break;
        __i_cooperative_scheduler.yield();
    }
    mtx.lock();
}

/**
 * Wakes the longest waiting task, if any waits.
 */
void CooperativeConditionVarImpl::notify_one(){

    CRITICAL_SECTION_ENTER
    if ((int32_t)(m_next_ticket - m_woken_upto) > 0) m_woken_upto++;
    CRITICAL_SECTION_EXIT
}

/**
 * Wakes every task waiting now.
 */
void CooperativeConditionVarImpl::notify_all(){

    CRITICAL_SECTION_ENTER
    m_woken_upto = m_next_ticket;
    CRITICAL_SECTION_EXIT
}

#endif
