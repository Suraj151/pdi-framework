/********************************* Preemptive *********************************
This file is part of the PDI stack.

This is free software. You can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
Created Date    : 1st June 2025
******************************************************************************/

#ifndef __ESP866_PREEMPTIVE_H__
#define __ESP866_PREEMPTIVE_H__

#include "../esp8266.h"
#include <interface/pdi/threading/preemptive/iPreemptive.h>
#include "XtensaTimer.h"


class PreemptiveMutex;

// Preemptive
class Preemptive : public iPreemptive {
public:
    virtual ~Preemptive();

    XtensaContext ctx;
    task_t* m_entry = nullptr;

    void suspend() override;
    void resume() override;
    bool is_finished() override;

    /**
     * Puts a stopped task back among the ready ones.
     */
    void wake() override;

    /**
     * Ends the task where it stands: off every queue and every lock's waiters,
     * never to be switched to again.
     */
    void end_now() override;

    /**
     * Ends the calling task: marked finished and switched away from for good.
     */
    void end_self() override;
    void reap() override;
};

// Preemptive(thread) scheduler
class PreemptiveScheduler : public iPreemptiveScheduler {
    bool preemptiveisr_active = false;
public:
    PreemptiveScheduler();
    virtual ~PreemptiveScheduler();

    int schedule_task(task_t* task, uint32_t stacksize) override;
    void mute() override;
    void yield() override;
    void sleep(uint32_t ms) override;
    void IRAM_ATTR run() override;

    void enable_sched() override;
    void disable_sched() override;

    static IRAM_ATTR void exit();

    /**
     * The record of the task now running, nullptr on the loop.
     */
    iExecutive* current_executive() override { return current; }

    Preemptive* current = nullptr;
    struct SleepItem { uint32_t wake_ms; Preemptive* f = nullptr; };
    Preemptive* m_ready[TASK_QUEUE_MAX];
    uint16_t m_ready_count = 0;
    SleepItem m_sleepers[TASK_QUEUE_MAX];
    uint16_t m_sleeper_count = 0;

    void destroy_preemptive(Preemptive* f) override;

    /**
     * Take a finished task off every queue and free it, leaving the task table
     * untouched so no lock is needed.
     */
    void release_preemptive(Preemptive* f);

    /**
     * The record of the running scheduler context: the current task, or the
     * loop's own record before the first switch has taken it.
     */
    Preemptive* caller() const;

    void IRAM_ATTR add_to_ready(Preemptive* f) override;
    void IRAM_ATTR remove_from_ready(Preemptive* f) override;
    void IRAM_ATTR remove_from_sleepers(Preemptive* f) override;

    Preemptive* IRAM_ATTR pick_next_ready() override;

    // Returns true if we're currently executing on a preemptive task's own
    // stack (i.e. on `current`'s stack range, or on the main-loop / cont
    // stack tracked as __non_preemptive). Returns false in SDK / lwIP / ISR
    // callback contexts where the running code is not the task pointed to
    // by `current` — in those contexts, calling mute() would park an
    // unrelated task and the spin in exit() would deadlock.
    bool is_task_context() const;

    // Returns true if the running stack belongs to the scheduler, i.e. a task
    // stack or the main loop cont stack. False in SDK / lwIP / ISR callback
    // contexts, which must never be parked or switched away from.
    bool is_scheduler_context() const;
#ifdef DEVICE_AVOID_SDK_STACK_CONTEXT_SWITCH
    // Returns true if the interrupted context identified by `sp` may be
    // switched away from. Only the main loop stack and our own task stacks
    // qualify. The sdk carries lwIP and its callbacks on a separate stack,
    // switching away from that lets a task reenter code that is not reentrant.
    bool IRAM_ATTR is_switchable_context(uint32_t sp) const;
#endif
    bool is_sched_active() const {
        return current != nullptr && preemptiveisr_active;
    }
};

#endif
