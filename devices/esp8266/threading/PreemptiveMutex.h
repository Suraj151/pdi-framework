/**************************** Preemptive Mutex *******************************
This file is part of the PDI stack.

This is free software. You can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
Created Date    : 1st June 2025
******************************************************************************/

#ifndef __ESP866_PREEMPTIVE_MUTEX_H__
#define __ESP866_PREEMPTIVE_MUTEX_H__

#include "../esp8266.h"
#include <interface/pdi/threading/iMutex.h>
#include "Preemptive.h"

class PreemptiveMutex : public iMutex {
    bool m_locked = false;
    pdiutil::vector<Preemptive*> m_waiters;
    const void* m_owner = nullptr;
    uint16_t m_depth = 0;
public:
    PreemptiveMutex();
    virtual ~PreemptiveMutex();
    void lock() override;
    void unlock() override;

    void critical_lock() override;
    void critical_unlock() override;

    bool try_lock() override;

    /**
     * Drops a task ended while it waited, so the lock is never handed to it;
     * called with interrupts masked.
     */
    void forget(Preemptive* f);
};

/**
 * Shared lock for the lwip core. lwip is not reentrant, so every context that
 * calls into it from our own code takes this one instead of a per object lock.
 */
extern PreemptiveMutex __lwip_mutex;

#endif
