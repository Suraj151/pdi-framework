/******************************* Mutex Interface *****************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 1st Jan 2024
******************************************************************************/

#ifndef _I_THREADING_MUTEX_INTERFACE_H_
#define _I_THREADING_MUTEX_INTERFACE_H_

#include <interface/interface_includes.h>

class iMutex {
public:
    virtual ~iMutex() {}
    virtual void lock() = 0;
    virtual void unlock() = 0;

    virtual void critical_lock() = 0;
    virtual void critical_unlock() = 0;

    virtual bool try_lock() { return true; }
};

class iScopedLock {
    iMutex *m_mutex;

public:
    iScopedLock(iMutex *mutex) : m_mutex(mutex) {
        if (nullptr != m_mutex) m_mutex->lock();
    }

    ~iScopedLock() {
        if (nullptr != m_mutex) m_mutex->unlock();
    }

    iScopedLock(const iScopedLock&) = delete;
    iScopedLock& operator=(const iScopedLock&) = delete;
};

class iScopedUnlock {
    iMutex *m_mutex;
public:
    iScopedUnlock(iMutex *mutex) : m_mutex(mutex) {
        if (nullptr != m_mutex) m_mutex->unlock();
    }
    ~iScopedUnlock() {
        if (nullptr != m_mutex) m_mutex->lock();
    }
    iScopedUnlock(const iScopedUnlock&) = delete;
    iScopedUnlock& operator=(const iScopedUnlock&) = delete;
};

class iScopedLockPair {
    iScopedLock m_first;
    iScopedLock m_second;
public:
    iScopedLockPair(iMutex *a, iMutex *b) : m_first(a < b ? a : b), m_second(a < b ? b : a) {}
    iScopedLockPair(const iScopedLockPair&) = delete;
    iScopedLockPair& operator=(const iScopedLockPair&) = delete;
};

#ifdef ENABLE_CONTEXTUAL_EXECUTION
/**
 * The lock a resource's pointer holds, made on its first use; of two made at once one is kept.
 */
iMutex *pdiLockOf(iMutex *&lock);

#define PDI_LOCK_INIT(lock) ((void)pdiLockOf(lock))   /* makes the resource's lock now rather than at its first use */
#define PDI_LOCK_GUARD(lock) iScopedLock _pdi_guard(pdiLockOf(lock))   /* holds the resource's lock for the rest of the scope */
#define PDI_LOCK_RELEASE(lock) iScopedUnlock _pdi_release(lock)   /* lets go of a held lock for the rest of the scope, taking it back after */
#define PDI_LOCK_GUARD_PAIR(a, b) iScopedLockPair _pdi_guard_pair(pdiLockOf(a), pdiLockOf(b))   /* holds two resources' locks, always taken in one order */
#else
#define PDI_LOCK_INIT(lock) ((void)0)
#define PDI_LOCK_GUARD(lock) ((void)0)
#define PDI_LOCK_RELEASE(lock) ((void)0)
#define PDI_LOCK_GUARD_PAIR(a, b) ((void)0)
#endif

#endif