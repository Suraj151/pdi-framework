/*************************** Preemptive Mutex ********************************
This file is part of the PDI stack.

This is free software. You can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
Created Date    : 1st Jan 2026
******************************************************************************/

#include "PreemptiveMutex.h"

static PreemptiveMutex* s_mutexes = nullptr;

PreemptiveMutex::PreemptiveMutex() {
    m_mutex = xSemaphoreCreateRecursiveMutex();
    CRITICAL_SECTION_ENTER
    m_next = s_mutexes;
    s_mutexes = this;
    CRITICAL_SECTION_EXIT
}

PreemptiveMutex::~PreemptiveMutex() {
    CRITICAL_SECTION_ENTER
    for (PreemptiveMutex** at = &s_mutexes; nullptr != *at; at = &(*at)->m_next) {
        if (*at == this) { *at = m_next; break; }
    }
    CRITICAL_SECTION_EXIT
    if (m_mutex) {
        vSemaphoreDelete(m_mutex);
        m_mutex = nullptr;
    }
}

/**
 * Whether the given task holds any framework mutex, read from the holder
 * each mutex records.
 */
bool PreemptiveMutex::heldBy(TaskHandle_t task) {
    if (nullptr == task) return false;
    bool held = false;
    CRITICAL_SECTION_ENTER
    for (PreemptiveMutex* m = s_mutexes; nullptr != m && !held; m = m->m_next) {
        held = (nullptr != m->m_mutex && task == xSemaphoreGetMutexHolder(m->m_mutex));
    }
    CRITICAL_SECTION_EXIT
    return held;
}

void PreemptiveMutex::lock(){
    if (!m_mutex) return;
    xSemaphoreTakeRecursive(m_mutex, portMAX_DELAY);
}

void PreemptiveMutex::unlock(){
    if (!m_mutex) return;
    xSemaphoreGiveRecursive(m_mutex);
    if (0 != __atomic_load_n(&__pdi_pending_ends, __ATOMIC_ACQUIRE)) {
        iExecutive* f = pdi_running_executive();
        if (f) f->end_if_asked();
    }
}

void PreemptiveMutex::critical_lock(){
    lock();
    portDISABLE_INTERRUPTS();
}

void PreemptiveMutex::critical_unlock(){
    portENABLE_INTERRUPTS();
    unlock();
}

bool PreemptiveMutex::try_lock(){
    if (!m_mutex) return false;
    return xSemaphoreTakeRecursive(m_mutex, 0) == pdTRUE;
}
