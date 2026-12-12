/********************************* Preemptive *********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 9th Dec 2026
******************************************************************************/

#include "Preemptive.h"

#ifdef ENABLE_CONTEXTUAL_EXECUTION
#include "../DeviceControlInterface.h"
#include <sched.h>
#include <unistd.h>

#define HOST_PREEMPTIVE_SLEEP_SLICE_MS 5    /* longest a sleeping task goes without looking for a stop or an end */

static thread_local Preemptive *s_self = nullptr;

/**
 * Marks a preemptive task's thread ended when its frame is left, by the task's
 * return or by the unwinding that ends it.
 */
struct PreemptiveEnd
{
    Preemptive* m_task;
    ~PreemptiveEnd() { __i_preemptive_scheduler.leave(m_task); }
};

/**
 * The thread of a preemptive task: it runs the task beside the loop and ends.
 */
static void *preemptive_trampoline(void *arg)
{
    Preemptive* f = static_cast<Preemptive*>(arg);
    s_self = f;
    PreemptiveEnd end = { f };
    __i_preemptive_scheduler.checkpoint(f);
    CRITICAL_SECTION_ENTER
    if (f->state == PreemptiveState::Ready) f->state = PreemptiveState::Running;
    CRITICAL_SECTION_EXIT
    task_t* t = __task_scheduler.get_task(f->task_id);
    if (t && t->m_task) t->m_task();
    return nullptr;
}

/**
 * Makes an empty scheduler.
 */
PreemptiveScheduler::PreemptiveScheduler() {}

/**
 * Forgets the task list.
 */
PreemptiveScheduler::~PreemptiveScheduler()
{
    m_tasks.clear();
}

/**
 * Starts the task's thread at once.
 */
int PreemptiveScheduler::schedule_task(task_t* task, uint32_t stacksize)
{
    if (task->m_task_mode != TASK_MODE_PREEMPTIVE) return TASK_ERROR_INVALID_MODE;
    Preemptive* f = pdiutil::safe_new<Preemptive>();
    if (!f) return PDI_ERR_NO_MEM;
    task->m_task_exec = f;

    f->stack      = nullptr;
    f->stack_size = stacksize;
    f->state      = PreemptiveState::Ready;
    f->task_id    = task->m_task_id;
    f->arg        = static_cast<void*>(f);

    CRITICAL_SECTION_ENTER
    m_tasks.push_back(f);
    CRITICAL_SECTION_EXIT

    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setstacksize(&attr, (stacksize > HOST_TASK_STACK_MIN) ? stacksize : HOST_TASK_STACK_MIN);
    pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
    int rc = pthread_create(&f->m_thread, &attr, preemptive_trampoline, f);
    pthread_attr_destroy(&attr);
    if (0 != rc) {
        CRITICAL_SECTION_ENTER
        for (size_t i = 0; i < m_tasks.size(); ++i) {
            if (m_tasks[i] == f) { m_tasks[i] = m_tasks.back(); m_tasks.pop_back(); break; }
        }
        CRITICAL_SECTION_EXIT
        pdiutil::safe_delete(f);
        task->m_task_exec = nullptr;
        return TASK_ERROR_CREATION_FAILED;
    }
    return 0;
}

/**
 * The task the calling thread runs, or -1 from anywhere else.
 */
pdiutil::task_id_t PreemptiveScheduler::current_task()
{
    return (nullptr != s_self) ? s_self->task_id : -1;
}

/**
 * Where a task meets a stop or an end asked of it; an ended task holding a
 * framework lock runs on until it holds none, so it never leaves work half done.
 */
void PreemptiveScheduler::checkpoint(Preemptive* f)
{
    if (!f) return;
    for (;;) {
        bool cancel = false, stopped = false;
        CRITICAL_SECTION_ENTER
        cancel = f->m_end || f->m_cancel;
        stopped = (f->state == PreemptiveState::Mute);
        CRITICAL_SECTION_EXIT
        if (cancel) {
            if (!f->holds_locks()) {
                f->leaving();
                pthread_exit(nullptr);
            }
            return;
        }
        if (!stopped) return;
        f->m_resume_sem.take();
    }
}

/**
 * Marks the calling task's thread ended once it has left the task for good, freeing
 * its record when the loop dropped it already.
 */
void PreemptiveScheduler::leave(Preemptive* f)
{
    bool gone = false;
    CRITICAL_SECTION_ENTER
    f->state = PreemptiveState::Finished;
    f->m_ended = true;
    gone = f->m_orphan;
    CRITICAL_SECTION_EXIT
    s_self = nullptr;
    if (gone) pdiutil::safe_delete(f);
}

/**
 * Stops the task at its next yield, sleep or mute.
 */
void Preemptive::suspend()
{
    CRITICAL_SECTION_ENTER
    if (state != PreemptiveState::Mute && state != PreemptiveState::Finished) {
        state = PreemptiveState::Mute;
    }
    CRITICAL_SECTION_EXIT
}

/**
 * Lets a stopped task run on.
 */
void Preemptive::resume()
{
    CRITICAL_SECTION_ENTER
    if (state == PreemptiveState::Mute) {
        state = PreemptiveState::Running;
        m_resume_sem.give();
    }
    CRITICAL_SECTION_EXIT
}

/**
 * Ends the task at its next yield, sleep or mute; a thread cannot be
 * stopped from outside.
 */
void Preemptive::end_now()
{
    CRITICAL_SECTION_ENTER
    m_end = true;
    m_resume_sem.give();
    CRITICAL_SECTION_EXIT
}

/**
 * Lets a stopped task run on, so it reaches the release of what it holds.
 */
void Preemptive::wake()
{
    CRITICAL_SECTION_ENTER
    if (state == PreemptiveState::Mute) state = PreemptiveState::Running;
    m_resume_sem.give();
    CRITICAL_SECTION_EXIT
}

/**
 * The record of the task the calling thread runs, nullptr from anywhere else.
 */
iExecutive* PreemptiveScheduler::current_executive()
{
    return s_self;
}

/**
 * The same record, readable before the scheduler object is built, for
 * mutexes used by constructors that run first.
 */
iExecutive* PreemptiveScheduler::running_executive()
{
    return s_self;
}

/**
 * Whether the task's thread has left the task for good, by its return or by unwinding.
 */
bool Preemptive::is_finished()
{
    bool done = false;
    CRITICAL_SECTION_ENTER
    done = (state == PreemptiveState::Finished);
    CRITICAL_SECTION_EXIT
    return done;
}

/**
 * Hands the task to the scheduler to be dropped.
 */
void Preemptive::reap()
{
    __i_preemptive_scheduler.destroy_preemptive(this);
}

/**
 * Stops the calling task until it is resumed.
 */
void PreemptiveScheduler::mute()
{
    Preemptive* f = s_self;
    if (!f) return;
    CRITICAL_SECTION_ENTER
    if (f->state == PreemptiveState::Running) {
        f->state = PreemptiveState::Mute;
    }
    CRITICAL_SECTION_EXIT
    checkpoint(f);
}

/**
 * Lets other threads run, meeting a stop or an end asked of the calling task.
 */
void PreemptiveScheduler::yield()
{
    checkpoint(s_self);
    sched_yield();
}

/**
 * Sleeps the calling task for ms milliseconds, meeting a stop or an end on the way.
 */
void PreemptiveScheduler::sleep(uint32_t ms)
{
    Preemptive* f = s_self;
    if (f) {
        CRITICAL_SECTION_ENTER
        if (f->state == PreemptiveState::Running) f->state = PreemptiveState::Sleeping;
        CRITICAL_SECTION_EXIT
    }
    uint32_t start = (uint32_t)__i_dvc_ctrl.millis_now();
    for (;;) {
        checkpoint(f);
        uint32_t spent = (uint32_t)__i_dvc_ctrl.millis_now() - start;
        if (spent >= ms) break;
        uint32_t left = ms - spent;
        usleep(1000 * ((left < HOST_PREEMPTIVE_SLEEP_SLICE_MS) ? left : HOST_PREEMPTIVE_SLEEP_SLICE_MS));
    }
    if (f) {
        CRITICAL_SECTION_ENTER
        if (f->state == PreemptiveState::Sleeping) f->state = PreemptiveState::Running;
        CRITICAL_SECTION_EXIT
    }
}

/**
 * Drops a task; one still running frees itself when it reaches its end.
 */
void PreemptiveScheduler::destroy_preemptive(Preemptive* f)
{
    if (!f) return;
    bool running = false;
    __task_scheduler.releaseTask(f->task_id);
    CRITICAL_SECTION_ENTER
    for (size_t i = 0; i < m_tasks.size(); ++i) {
        if (m_tasks[i] == f) { m_tasks[i] = m_tasks.back(); m_tasks.pop_back(); break; }
    }
    running = !f->m_ended;
    f->m_orphan = running;
    f->m_end = true;
    if (running) {
        f->m_resume_sem.give();
    }
    CRITICAL_SECTION_EXIT
    if (!running) {
        pdiutil::safe_delete(f);
    }
}

PreemptiveScheduler __i_preemptive_scheduler;

#endif
