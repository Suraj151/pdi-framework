/********************************* Cooperative ********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Tasks on their own thread that run one at a time: the loop hands one the
processor and waits until it yields, sleeps, mutes or ends.

Author          : Suraj I.
created Date    : 9th Dec 2026
******************************************************************************/

#ifndef _HOST_COOPERATIVE_H_
#define _HOST_COOPERATIVE_H_

#include "../host.h"
#include <interface/pdi/threading/cooperative/iCooperative.h>
#include "HostSemaphore.h"
#include <pthread.h>

#ifdef ENABLE_CONTEXTUAL_EXECUTION

#define HOST_TASK_STACK_MIN (1024 * 1024)   /* least stack a host task thread gets, whatever the task asked */

class Cooperative : public iCooperative {
public:
    virtual ~Cooperative() {}

    pthread_t m_thread;
    HostSemaphore m_resume_sem;
    bool m_orphan = false;
    bool m_ended = false;
    bool m_end = false;
    bool m_started = false;

    /**
     * Takes the task off the ready and sleeping lists until it is resumed.
     */
    void suspend() override;

    /**
     * Puts a suspended task back on the ready list.
     */
    void resume() override;

    /**
     * Ends a task never given a turn at once; one that has run leaves, unwinding, on
     * its next turn.
     */
    void end_now() override;

    /**
     * Puts a stopped or sleeping task on the ready list, so it reaches the release
     * of what it holds.
     */
    void wake() override;

    /**
     * Whether the task's thread has left the task for good, or was ended before it
     * ever entered it.
     */
    bool is_finished() override;

    /**
     * Hands the task to the scheduler to be dropped.
     */
    void reap() override;
};

class CooperativeScheduler : public iCooperativeScheduler {
    HostSemaphore m_sched_sem;
    bool m_othersched_active = false;
public:
    /**
     * Makes an empty scheduler.
     */
    CooperativeScheduler();

    /**
     * Forgets the ready and sleeping lists.
     */
    virtual ~CooperativeScheduler();

    /**
     * Makes the task's thread, which waits until the loop first picks it.
     */
    int schedule_task(task_t* task, uint32_t stacksize) override;

    /**
     * Mutes the calling task and gives the processor back to the loop.
     */
    void mute() override;

    /**
     * Gives the processor back to the loop, the calling task staying ready.
     */
    void yield() override;

    /**
     * Gives the processor back to the loop for at least ms milliseconds.
     */
    void sleep(uint32_t ms) override;

    /**
     * Wakes the due sleepers, then hands the processor to the next ready task.
     */
    void run() override;

    /**
     * The loop's turn for the cooperative tasks.
     */
    void tick_from_loop() override { run(); }

    /**
     * The task the calling thread runs, or -1 from anywhere else.
     */
    pdiutil::task_id_t current_task() override;

    /**
     * The semaphore a task gives when it hands the processor back.
     */
    HostSemaphore &get_sched_sem() { return m_sched_sem; }

    Cooperative* m_current = nullptr;

    /**
     * Drops a task; one still waiting for a turn is woken to free itself and end.
     */
    void destroy_cooperative(Cooperative* f) override;

    /**
     * Runs one turn of the cooperative tasks from another scheduler.
     */
    void yield_from_othersched() override;

    /**
     * Runs the cooperative tasks from another scheduler for ms milliseconds.
     */
    void sleep_from_othersched(uint32_t ms) override;

    /**
     * Whether another scheduler may run a turn now.
     */
    bool can_yield_from_othersched() override { return !m_othersched_active && !m_current; }

    /**
     * Whether another scheduler may sleep through turns now.
     */
    bool can_sleep_from_othersched() override { return !m_othersched_active && !m_current; }

    /**
     * Waits for the calling task's next turn; a task ended meanwhile leaves, unwinding,
     * instead of running on.
     */
    void wait_turn(Cooperative* f);

    /**
     * Ends the calling task's thread here when it was asked to end, before it gives
     * up the turn it holds.
     */
    void leave_if_ended(Cooperative* f);

    /**
     * Marks the calling task's thread ended once it has left the task for good, handing
     * back its turn, or freeing its record when the loop dropped it already.
     */
    void leave(Cooperative* f);
};

#endif

#endif
