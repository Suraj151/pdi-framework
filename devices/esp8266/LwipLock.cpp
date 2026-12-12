/******************************* lwIP Lock *************************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 11th Dec 2026
******************************************************************************/

#include <interface/pdi/impl/middlewares/lwip/LwipLock.h>
#include "threading/PreemptiveMutex.h"

/**
 * Takes the lwIP lock when preemptive contexts can reach the stack; with only the
 * loop running there is no one to keep out.
 */
void pdi_lwip_lock(lwip_lock_t &state) {
  state.m_taken = false;
#ifdef ENABLE_CONTEXTUAL_EXECUTION
  __lwip_mutex.critical_lock();
  state.m_taken = true;
#endif
}

/**
 * Gives back what pdi_lwip_lock() took.
 */
void pdi_lwip_unlock(lwip_lock_t &state) {
#ifdef ENABLE_CONTEXTUAL_EXECUTION
  if (state.m_taken) {
    __lwip_mutex.critical_unlock();
    state.m_taken = false;
  }
#endif
}
