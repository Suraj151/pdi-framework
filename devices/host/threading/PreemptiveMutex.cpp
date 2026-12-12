/**************************** Preemptive Mutex *******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 9th Dec 2026
******************************************************************************/

#include "PreemptiveMutex.h"
#include "Preemptive.h"

#ifdef ENABLE_CONTEXTUAL_EXECUTION

/**
 * Waits until no other thread holds the mutex, then holds it once more.
 */
void PreemptiveMutex::lock()
{
    m_mutex.lock();
    iExecutive *by = pdi_running_executive();
    if (nullptr != by) by->lock_taken();
}

/**
 * Gives back one hold.
 */
void PreemptiveMutex::unlock()
{
    iExecutive *by = pdi_running_executive();
    if (nullptr != by) by->lock_released();
    m_mutex.unlock();
}

/**
 * Holds the mutex; the host has no interrupts to keep out besides.
 */
void PreemptiveMutex::critical_lock()
{
    lock();
}

/**
 * Gives back what critical_lock() took.
 */
void PreemptiveMutex::critical_unlock()
{
    unlock();
}

/**
 * Holds the mutex when no other thread does, without waiting.
 */
bool PreemptiveMutex::try_lock()
{
    bool taken = m_mutex.try_lock();
    iExecutive *by = taken ? pdi_running_executive() : nullptr;
    if (nullptr != by) by->lock_taken();
    return taken;
}

#endif
