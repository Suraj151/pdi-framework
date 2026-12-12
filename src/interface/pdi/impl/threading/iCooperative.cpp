/*************************** Cooperative Interface ****************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

The ready and sleeping lists every cooperative scheduler keeps, and the choice
of the task to run next; a port supplies only how a task gets and gives back
its turn.

Author          : Suraj I.
created Date    : 11th Dec 2026
******************************************************************************/

#include <interface/pdi.h>

#ifdef ENABLE_CONTEXTUAL_EXECUTION

/**
 * Puts a task on the ready list once, marked ready; called inside the
 * critical section.
 */
void iCooperativeScheduler::add_to_ready(iCooperative* f)
{
    if (nullptr == f) return;
    for (size_t i = 0; i < m_ready.size(); ++i) {
        if (m_ready[i] == f) return;
    }
    f->state = CooperativeState::Ready;
    m_ready.push_back(f);
}

/**
 * Takes a task off the ready list; called inside the critical section.
 */
void iCooperativeScheduler::remove_from_ready(iCooperative* f)
{
    for (size_t i = 0; i < m_ready.size(); ++i) {
        if (m_ready[i] == f) { m_ready[i] = m_ready.back(); m_ready.pop_back(); break; }
    }
}

/**
 * Takes a task off the sleeping list; called inside the critical section.
 */
void iCooperativeScheduler::remove_from_sleepers(iCooperative* f)
{
    for (size_t i = 0; i < m_sleepers.size();) {
        if (m_sleepers[i].m_task == f) { m_sleepers[i] = m_sleepers.back(); m_sleepers.pop_back(); }
        else { ++i; }
    }
}

/**
 * Puts a task on the sleeping list until the given time; called inside the
 * critical section.
 */
void iCooperativeScheduler::add_sleeper(iCooperative* f, uint32_t wake_ms)
{
    cooperative_sleeper_t sleeper;
    sleeper.m_wake_ms = wake_ms;
    sleeper.m_task = f;
    m_sleepers.push_back(sleeper);
}

/**
 * Moves every sleeper whose time has come to the ready list.
 */
void iCooperativeScheduler::wake_due_sleepers(uint32_t now)
{
    CRITICAL_SECTION_ENTER
    for (size_t i = 0; i < m_sleepers.size();) {
        cooperative_sleeper_t sleeper = m_sleepers[i];
        if (nullptr != sleeper.m_task && (int32_t)(now - sleeper.m_wake_ms) >= 0) {
            add_to_ready(sleeper.m_task);
            m_sleepers[i] = m_sleepers.back();
            m_sleepers.pop_back();
        } else {
            ++i;
        }
    }
    CRITICAL_SECTION_EXIT
}

/**
 * Takes the ready task to run next off the list: highest priority, each
 * task waiting raising its own score so none starves; nullptr when none.
 */
iCooperative* iCooperativeScheduler::pick_next_ready()
{
    iCooperative* best = nullptr;
    int32_t bestScore = -1;

    CRITICAL_SECTION_ENTER
    for (uint16_t i = 0; i < m_ready.size(); ++i) {

        iCooperative* f = m_ready[i];
        pdiutil::task_id_t id = f->task_id;
        CRITICAL_SECTION_EXIT
        pdiutil::task_priority_t priority = 0;
        bool known = __task_scheduler.getTaskPriority(id, priority);
        CRITICAL_SECTION_ENTER
        if (!known || i >= m_ready.size() || m_ready[i] != f) continue;

        int32_t score = (int32_t)priority + f->wait_ticks;
        if (score > bestScore) {
            bestScore = score;
            best = f;
        }
        if (f->wait_ticks < 255) f->wait_ticks++;
    }

    if (nullptr != best) {
        best->wait_ticks = 0;
        remove_from_ready(best);
    }
    CRITICAL_SECTION_EXIT
    return best;
}

#endif
