/******************************* lwIP Lock *************************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 11th Dec 2026
******************************************************************************/

#ifndef _LWIP_LOCK_H_
#define _LWIP_LOCK_H_

#include <config/Config.h>

#if defined(ENABLE_NETWORK_SERVICE) && defined(PDI_NET_STACK_LWIP)

/**
 * @brief What a taken lwIP lock needs to be given back: whether this call took it,
 *        so a caller already holding it, or running on the stack's own thread, does
 *        not take or give it twice.
 */
struct lwip_lock_t {
  bool m_taken;
  lwip_lock_t() : m_taken(false) {}
};

/**
 * @brief Take the lock that guards the lwIP raw API, as the port's stack needs it;
 *        defined by each port that runs on lwIP.
 * @param state Records whether this call took it.
 */
void pdi_lwip_lock(lwip_lock_t &state);

/**
 * @brief Give back what pdi_lwip_lock() took; defined by each port that runs on lwIP.
 * @param state The state pdi_lwip_lock() filled.
 */
void pdi_lwip_unlock(lwip_lock_t &state);

#ifndef LWIP_CHAIN_GUARD_BEGIN
/* guards a connection's receive chain that the stack's callback and the reader share; pointer moves only, never an lwIP call */
#define LWIP_CHAIN_GUARD_BEGIN NESTED_CRITICAL_SECTION_ENTER
#endif

#ifndef LWIP_CHAIN_GUARD_END
/* ends LWIP_CHAIN_GUARD_BEGIN */
#define LWIP_CHAIN_GUARD_END NESTED_CRITICAL_SECTION_EXIT
#endif

#endif

#endif
