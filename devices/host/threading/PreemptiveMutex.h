/**************************** Preemptive Mutex *******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

A recursive mutex held against every other thread of the host, so a caller
holding it may call another guarded call.

Author          : Suraj I.
created Date    : 9th Dec 2026
******************************************************************************/

#ifndef _HOST_PREEMPTIVE_MUTEX_H_
#define _HOST_PREEMPTIVE_MUTEX_H_

#include "../host.h"
#include <interface/pdi/threading/iMutex.h>
#include <mutex>

#ifdef ENABLE_CONTEXTUAL_EXECUTION

class PreemptiveMutex : public iMutex {
    std::recursive_mutex m_mutex;
public:
    PreemptiveMutex() {}
    virtual ~PreemptiveMutex() {}

    /**
     * Waits until no other thread holds the mutex, then holds it once more.
     */
    void lock() override;

    /**
     * Gives back one hold.
     */
    void unlock() override;

    /**
     * Holds the mutex; the host has no interrupts to keep out besides.
     */
    void critical_lock() override;

    /**
     * Gives back what critical_lock() took.
     */
    void critical_unlock() override;

    /**
     * Holds the mutex when no other thread does, without waiting.
     */
    bool try_lock() override;
};

#endif

#endif
