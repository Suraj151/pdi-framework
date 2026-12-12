/******************************* Mutex Interface *****************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 9th Dec 2026
******************************************************************************/

#include <interface/pdi/threading/iMutex.h>

#ifdef ENABLE_CONTEXTUAL_EXECUTION

#include <interface/pdi.h>

/**
 * The lock a resource's pointer holds, made on its first use; of two made at once one is kept.
 */
iMutex *pdiLockOf(iMutex *&lock)
{
    iMutex *made = __atomic_load_n(&lock, __ATOMIC_ACQUIRE);
    if (nullptr != made)
    {
        return made;
    }
    iMutex *fresh = __i_instance.getNewPreemptiveMutexInstance();
    CRITICAL_SECTION_ENTER
    made = __atomic_load_n(&lock, __ATOMIC_ACQUIRE);
    if (nullptr == made)
    {
        __atomic_store_n(&lock, fresh, __ATOMIC_RELEASE);
        made = fresh;
        fresh = nullptr;
    }
    CRITICAL_SECTION_EXIT
    pdiutil::safe_delete(fresh);
    return made;
}

#endif
