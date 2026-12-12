/********************************* Cooperative ********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 9th Dec 2026
******************************************************************************/

#include "Cooperative.h"
#include "Preemptive.h"

#ifdef ENABLE_CONTEXTUAL_EXECUTION
#include "../DeviceControlInterface.h"
#include <unistd.h>

/**
 * Marks a cooperative task's thread ended when its frame is left, by the task's
 * return or by the unwinding that ends it.
 */
struct CooperativeEnd
{
    Cooperative* m_task;
    ~CooperativeEnd() { __i_cooperative_scheduler.leave(m_task); }
};

static thread_local Cooperative *s_coop_self = nullptr;

/**
 * The record of the task the caller runs, preemptive or cooperative, nullptr on
 * the loop; every port supplies it, safe to ask before its schedulers are built.
 */
iExecutive* pdi_running_executive()
{
    if (nullptr != s_coop_self) return s_coop_self;
    return PreemptiveScheduler::running_executive();
}

/**
 * The thread of a cooperative task: it waits for its first turn, runs the task and hands the processor back.
 */
static void *coop_trampoline(void *arg)
{
    Cooperative* f = static_cast<Cooperative*>(arg);
    s_coop_self = f;
    CooperativeEnd end = { f };
    __i_cooperative_scheduler.wait_turn(f);

    if (f->state == CooperativeState::Running) {
        task_t* t = __task_scheduler.get_task(f->task_id);
        if (t && t->m_task) t->m_task();
    }
    return nullptr;
}

/**
 * Makes an empty scheduler.
 */
CooperativeScheduler::CooperativeScheduler() {}

/**
 * Forgets the ready and sleeping lists.
 */
CooperativeScheduler::~CooperativeScheduler()
{
    m_sleepers.clear();
    m_ready.clear();
}

/**
 * Makes the task's thread, which waits until the loop first picks it.
 */
int CooperativeScheduler::schedule_task(task_t* task, uint32_t stacksize)
{
    if (task->m_task_mode != TASK_MODE_COOPERATIVE) return TASK_ERROR_INVALID_MODE;
    Cooperative* f = pdiutil::safe_new<Cooperative>();
    if (!f) return PDI_ERR_NO_MEM;
    task->m_task_exec = f;

    f->stack      = nullptr;
    f->stack_size = stacksize;
    f->state      = CooperativeState::Ready;
    f->task_id    = task->m_task_id;
    f->arg        = static_cast<void*>(f);

    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setstacksize(&attr, (stacksize > HOST_TASK_STACK_MIN) ? stacksize : HOST_TASK_STACK_MIN);
    pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
    int rc = pthread_create(&f->m_thread, &attr, coop_trampoline, f);
    pthread_attr_destroy(&attr);
    if (0 != rc) {
        pdiutil::safe_delete(f);
        task->m_task_exec = nullptr;
        return TASK_ERROR_CREATION_FAILED;
    }

    CRITICAL_SECTION_ENTER
    add_to_ready(f);
    CRITICAL_SECTION_EXIT
    return 0;
}

/**
 * The task the calling thread runs, or -1 from anywhere else.
 */
pdiutil::task_id_t CooperativeScheduler::current_task()
{
    Cooperative* f = m_current;
    return (nullptr != f && pthread_equal(pthread_self(), f->m_thread)) ? f->task_id : -1;
}

/**
 * Waits for the calling task's next turn; a task ended meanwhile leaves, unwinding,
 * instead of running on.
 */
void CooperativeScheduler::wait_turn(Cooperative* f)
{
    f->m_resume_sem.take();
    bool ended = false, asked = false;
    CRITICAL_SECTION_ENTER
    ended = f->m_orphan || f->m_end;
    asked = f->m_cancel;
    CRITICAL_SECTION_EXIT
    if (ended || (asked && !f->holds_locks())) {
        f->leaving();
        pthread_exit(nullptr);
    }
}

/**
 * Ends the calling task's thread here when it was asked to end, before it gives
 * up the turn it holds.
 */
void CooperativeScheduler::leave_if_ended(Cooperative* f)
{
    bool ended = false, asked = false;
    CRITICAL_SECTION_ENTER
    ended = f->m_end;
    asked = f->m_cancel;
    CRITICAL_SECTION_EXIT
    if (ended || (asked && !f->holds_locks())) {
        f->leaving();
        pthread_exit(nullptr);
    }
}

/**
 * Marks the calling task's thread ended once it has left the task for good, handing
 * back its turn, or freeing its record when the loop dropped it already.
 */
void CooperativeScheduler::leave(Cooperative* f)
{
    bool gone = false;
    CRITICAL_SECTION_ENTER
    f->state = CooperativeState::Finished;
    f->m_ended = true;
    gone = f->m_orphan;
    CRITICAL_SECTION_EXIT
    if (gone) {
        pdiutil::safe_delete(f);
        return;
    }
    m_sched_sem.give();
}

/**
 * Mutes the calling task and gives the processor back to the loop.
 */
void CooperativeScheduler::mute()
{
    Cooperative* f = m_current;
    if (!f) return;
    if (!pthread_equal(pthread_self(), f->m_thread)) return;
    leave_if_ended(f);

    if (f->state == CooperativeState::Running) {
        f->state = CooperativeState::Mute;
    }
    m_sched_sem.give();
    wait_turn(f);
}

/**
 * Gives the processor back to the loop, the calling task staying ready.
 */
void CooperativeScheduler::yield()
{
    Cooperative* f = m_current;
    if (!f) return;
    if (!pthread_equal(pthread_self(), f->m_thread)) return;
    leave_if_ended(f);

    if (f->state == CooperativeState::Running) {
        CRITICAL_SECTION_ENTER
        add_to_ready(f);
        CRITICAL_SECTION_EXIT
    }
    m_sched_sem.give();
    wait_turn(f);
}

/**
 * Gives the processor back to the loop for at least ms milliseconds.
 */
void CooperativeScheduler::sleep(uint32_t ms)
{
    Cooperative* f = m_current;
    if (!f) return;
    if (!pthread_equal(pthread_self(), f->m_thread)) return;
    leave_if_ended(f);

    f->state = CooperativeState::Sleeping;
    CRITICAL_SECTION_ENTER
    add_sleeper(f, (uint32_t)__i_dvc_ctrl.millis_now() + ms);
    CRITICAL_SECTION_EXIT

    m_sched_sem.give();
    wait_turn(f);
}

/**
 * Wakes the due sleepers, then hands the processor to the next ready task.
 */
void CooperativeScheduler::run()
{
    wake_due_sleepers((uint32_t)__i_dvc_ctrl.millis_now());

    if (m_current) return;
    if (m_ready.empty()) return;

    Cooperative* next = static_cast<Cooperative*>(pick_next_ready());
    if (!next) return;

    CRITICAL_SECTION_ENTER
    m_current = next;
    next->state = CooperativeState::Running;
    next->m_started = true;
    CRITICAL_SECTION_EXIT

    next->m_resume_sem.give();
    m_sched_sem.take();

    Cooperative* finished = (m_current && m_current->state == CooperativeState::Finished) ? m_current : nullptr;
    m_current = nullptr;
    if (finished) destroy_cooperative(finished);
}

/**
 * Drops a task; one still waiting for a turn is woken to free itself and end.
 */
void CooperativeScheduler::destroy_cooperative(Cooperative* f)
{
    if (!f) return;

    bool waiting = false;
    __task_scheduler.releaseTask(f->task_id);
    CRITICAL_SECTION_ENTER
    remove_from_sleepers(f);
    remove_from_ready(f);
    if (m_current == f) m_current = nullptr;
    waiting = !f->m_ended;
    f->m_orphan = waiting;
    if (waiting) {
        f->m_resume_sem.give();
    }
    CRITICAL_SECTION_EXIT

    if (!waiting) {
        pdiutil::safe_delete(f);
    }
}

/**
 * Takes the task off the ready and sleeping lists until it is resumed.
 */
void Cooperative::suspend()
{
    if (state == CooperativeState::Mute) return;
    CRITICAL_SECTION_ENTER
    __i_cooperative_scheduler.remove_from_ready(this);
    __i_cooperative_scheduler.remove_from_sleepers(this);
    CRITICAL_SECTION_EXIT
    state = CooperativeState::Mute;
}

/**
 * Puts a suspended task back on the ready list.
 */
void Cooperative::resume()
{
    if (state != CooperativeState::Mute) return;
    CRITICAL_SECTION_ENTER
    __i_cooperative_scheduler.add_to_ready(this);
    CRITICAL_SECTION_EXIT
}

/**
 * Ends a task never given a turn at once; one that has run leaves, unwinding, on
 * its next turn.
 */
void Cooperative::end_now()
{
    CRITICAL_SECTION_ENTER
    if (!m_started) {
        __i_cooperative_scheduler.remove_from_ready(this);
        __i_cooperative_scheduler.remove_from_sleepers(this);
        state = CooperativeState::Finished;
    } else if (!m_ended) {
        m_end = true;
        if (__i_cooperative_scheduler.m_current != this) {
            __i_cooperative_scheduler.remove_from_sleepers(this);
            __i_cooperative_scheduler.add_to_ready(this);
        }
    }
    CRITICAL_SECTION_EXIT
}

/**
 * Puts a stopped or sleeping task on the ready list, so it reaches the release
 * of what it holds.
 */
void Cooperative::wake()
{
    CRITICAL_SECTION_ENTER
    if (__i_cooperative_scheduler.m_current != this && !m_ended) {
        if (state == CooperativeState::Mute) state = CooperativeState::Ready;
        __i_cooperative_scheduler.remove_from_sleepers(this);
        __i_cooperative_scheduler.add_to_ready(this);
    }
    CRITICAL_SECTION_EXIT
}

/**
 * Whether the task's thread has left the task for good, or was ended before it
 * ever entered it.
 */
bool Cooperative::is_finished()
{
    bool done = false;
    CRITICAL_SECTION_ENTER
    done = (state == CooperativeState::Finished);
    CRITICAL_SECTION_EXIT
    return done;
}

/**
 * Hands the task to the scheduler to be dropped.
 */
void Cooperative::reap()
{
    __i_cooperative_scheduler.destroy_cooperative(this);
}




/**
 * Runs one turn of the cooperative tasks from another scheduler.
 */
void CooperativeScheduler::yield_from_othersched()
{
    if (!can_yield_from_othersched()) return;
    m_othersched_active = true;
    run();
    m_othersched_active = false;
}

/**
 * Runs the cooperative tasks from another scheduler for ms milliseconds.
 */
void CooperativeScheduler::sleep_from_othersched(uint32_t ms)
{
    if (!can_sleep_from_othersched()) return;
    m_othersched_active = true;

    uint32_t exitms = (uint32_t)__i_dvc_ctrl.millis_now() + ms;
    while ((int32_t)((uint32_t)__i_dvc_ctrl.millis_now() - exitms) < 0) {
        run();
        usleep(1000);
    }

    m_othersched_active = false;
}


CooperativeScheduler __i_cooperative_scheduler;

#endif
