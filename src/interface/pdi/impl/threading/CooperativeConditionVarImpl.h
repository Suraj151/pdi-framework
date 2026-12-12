/************************** Cooperative Condvar *******************************
This file is part of the PDI stack.

This is free software. You can redistribute it and/or modify it but without any
warranty.

A condition variable for cooperative tasks: a waiter takes a ticket, lets its
mutex go and yields until a notify reaches its ticket, then takes the mutex
again. Wakes go in the order the waits began and none is lost.

Author          : Suraj I.
Created Date    : 11th Dec 2026
******************************************************************************/

#ifndef _COOPERATIVE_CONDITION_VAR_H_
#define _COOPERATIVE_CONDITION_VAR_H_

#include <interface/interface_includes.h>
#include <interface/pdi/threading/iCondvar.h>

#ifdef ENABLE_CONTEXTUAL_EXECUTION

class CooperativeConditionVarImpl : public iConditionVar {
    volatile uint32_t m_next_ticket = 0;
    volatile uint32_t m_woken_upto = 0;
public:
    virtual ~CooperativeConditionVarImpl() {}

    /**
     * Lets the mutex go, yields until a notify reaches this wait, then takes
     * the mutex again; called from a cooperative task holding the mutex.
     */
    void wait(iMutex& mtx) override;

    /**
     * Wakes the longest waiting task, if any waits.
     */
    void notify_one() override;

    /**
     * Wakes every task waiting now.
     */
    void notify_all() override;
};

#endif

#endif
