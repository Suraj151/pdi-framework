/******************************* lwIP Lock *************************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 11th Dec 2026
******************************************************************************/

#include <interface/pdi/impl/middlewares/lwip/LwipLock.h>

extern "C" {
  #include "lwip/tcpip.h"
}

/**
 * Takes the tcpip core lock unless this thread already holds it, which the stack's
 * own thread does while it runs a callback.
 */
void pdi_lwip_lock(lwip_lock_t &state) {
  state.m_taken = false;
#if LWIP_TCPIP_CORE_LOCKING
  if (!sys_thread_tcpip(LWIP_CORE_LOCK_QUERY_HOLDER)) {
    LOCK_TCPIP_CORE();
    state.m_taken = true;
  }
#endif
}

/**
 * Gives back the tcpip core lock when pdi_lwip_lock() took it.
 */
void pdi_lwip_unlock(lwip_lock_t &state) {
#if LWIP_TCPIP_CORE_LOCKING
  if (state.m_taken) {
    UNLOCK_TCPIP_CORE();
    state.m_taken = false;
  }
#endif
}
