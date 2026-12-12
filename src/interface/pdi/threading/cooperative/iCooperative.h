/*************************** Cooperative Interface ****************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 1st Jan 2024
******************************************************************************/

#ifndef _I_THREADING_COOPERATIVE_INTERFACE_H_
#define _I_THREADING_COOPERATIVE_INTERFACE_H_

#include <interface/interface_includes.h>
#include "../iExecution.h"

// Cooperative status
using CooperativeState = ExecState;

// Cooperative interface
class iCooperative : public iExecutive{
public:
    virtual ~iCooperative() {}

    uint8_t* stack_raw = nullptr;   // raw block for deletion
    CooperativeState state = CooperativeState::Ready;
    // int effective_priority = 0; // base_priority + aging boost
    int wait_ticks = 0; // counts how many times skipped
};

// forward declaration
class Cooperative;

// Cooperative Sheduler interface
struct cooperative_sleeper_t {
    uint32_t m_wake_ms;
    iCooperative* m_task;
};

class iCooperativeScheduler : public iExecutionScheduler {
public:
    virtual ~iCooperativeScheduler() {}

    virtual void destroy_cooperative(Cooperative* f) {}

    /**
     * Puts a task on the ready list once, marked ready; called inside the
     * critical section.
     */
    void add_to_ready(iCooperative* f);

    /**
     * Takes a task off the ready list; called inside the critical section.
     */
    void remove_from_ready(iCooperative* f);

    /**
     * Takes a task off the sleeping list; called inside the critical section.
     */
    void remove_from_sleepers(iCooperative* f);

    /**
     * Puts a task on the sleeping list until the given time; called inside the
     * critical section.
     */
    void add_sleeper(iCooperative* f, uint32_t wake_ms);

    /**
     * Moves every sleeper whose time has come to the ready list.
     */
    void wake_due_sleepers(uint32_t now);

    /**
     * Takes the ready task to run next off the list: highest priority, each
     * task waiting raising its own score so none starves; nullptr when none.
     */
    iCooperative* pick_next_ready();

    pdiutil::vector<iCooperative*> m_ready;
    pdiutil::vector<cooperative_sleeper_t> m_sleepers;
};

#endif