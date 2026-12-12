/********************************* Preemptive *********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Tasks on their own thread that run beside the loop. A host thread cannot be
stopped from outside, so a stop or an end takes effect at the task's next
yield, sleep or mute.

Author          : Suraj I.
created Date    : 9th Dec 2026
******************************************************************************/

#ifndef _HOST_PREEMPTIVE_H_
#define _HOST_PREEMPTIVE_H_

#include "../host.h"
#include <interface/pdi/threading/preemptive/iPreemptive.h>
#include "HostSemaphore.h"
#include "Cooperative.h"
#include <pthread.h>

#ifdef ENABLE_CONTEXTUAL_EXECUTION

class Preemptive : public iPreemptive {
public:
    virtual ~Preemptive() {}

    pthread_t m_thread;
    HostSemaphore m_resume_sem;
    bool m_ended = false;
    bool m_orphan = false;
    bool m_end = false;

    /**
     * Stops the task at its next yield, sleep or mute.
     */
    void suspend() override;

    /**
     * Lets a stopped task run on.
     */
    void resume() override;

    /**
     * Ends the task at its next yield, sleep or mute; a thread cannot be
     * stopped from outside.
     */
    void end_now() override;

    /**
     * Lets a stopped task run on, so it reaches the release of what it holds.
     */
    void wake() override;

    /**
     * Whether the task's thread has left the task for good, by its return or by unwinding.
     */
    bool is_finished() override;

    /**
     * Hands the task to the scheduler to be dropped.
     */
    void reap() override;
};

class PreemptiveScheduler : public iPreemptiveScheduler {
public:
    /**
     * Makes an empty scheduler.
     */
    PreemptiveScheduler();

    /**
     * Forgets the task list.
     */
    virtual ~PreemptiveScheduler();

    /**
     * Starts the task's thread at once.
     */
    int schedule_task(task_t* task, uint32_t stacksize) override;

    /**
     * Stops the calling task until it is resumed.
     */
    void mute() override;

    /**
     * Lets other threads run, meeting a stop or an end asked of the calling task.
     */
    void yield() override;

    /**
     * Sleeps the calling task for ms milliseconds, meeting a stop or an end on the way.
     */
    void sleep(uint32_t ms) override;

    /**
     * Nothing to do: the tasks run on their own threads.
     */
    void run() override {}

    /**
     * The task the calling thread runs, or -1 from anywhere else.
     */
    pdiutil::task_id_t current_task() override;

    /**
     * The record of the task the calling thread runs, nullptr from anywhere else.
     */
    iExecutive* current_executive() override;

    /**
     * The same record, readable before the scheduler object is built, for
     * mutexes used by constructors that run first.
     */
    static iExecutive* running_executive();

    pdiutil::vector<Preemptive*> m_tasks;

    /**
     * Drops a task; one still running frees itself when it reaches its end.
     */
    void destroy_preemptive(Preemptive* f) override;

    /**
     * Where a task meets a stop or an end asked of it; an ended task holding a
     * framework lock runs on until it holds none, so it never leaves work half done.
     */
    void checkpoint(Preemptive* f);

    /**
     * Marks the calling task's thread ended once it has left the task for good, freeing
     * its record when the loop dropped it already.
     */
    void leave(Preemptive* f);
};

#endif

#endif
