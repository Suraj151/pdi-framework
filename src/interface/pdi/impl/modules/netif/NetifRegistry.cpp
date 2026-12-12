/***************************** Netif Registry **********************************
This file is part of the PDI Stack.

This is free software. You can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
Created Date    : 27th Aug 2026
******************************************************************************/

#include <config/Config.h>

#ifdef ENABLE_NETWORK_SERVICE

#include "NetifRegistry.h"
#include <interface/pdi.h>
#include <interface/pdi/threading/iMutex.h>

NetifRegistry __netif_registry;

NetifRegistry::NetifRegistry() : m_stack(nullptr), m_count(0)
#ifdef ENABLE_CONTEXTUAL_EXECUTION
  , m_lock(nullptr)
#endif
{
    for (uint8_t i = 0; i < NETIF_MAX_REGISTERED; i++) {
        m_netifs[i] = nullptr;
    }
}

/**
 * Take an interface into the table, refusing a duplicate name or a full
 * table rather than shadowing what is already there.
 */
int8_t NetifRegistry::registerNetif(iNetifInterface *netif) {
    if (nullptr == netif || nullptr == netif->name()) {
        return PDI_ERR_NULL_PTR;
    }

    PDI_LOCK_GUARD(m_lock);

    if (m_count >= NETIF_MAX_REGISTERED) {
        return PDI_ERR_NO_SPACE;
    }

    if (nullptr != find(netif->name())) {
        return PDI_ERR_EXISTS;
    }

    __atomic_store_n(&m_netifs[m_count], netif, __ATOMIC_RELEASE);
    __atomic_store_n(&m_count, (uint8_t)(m_count + 1), __ATOMIC_RELEASE);

    return (int8_t)(m_count - 1);
}

/**
 * Drop an interface, for a link that goes away while the device runs.
 */
bool NetifRegistry::unregisterNetif(iNetifInterface *netif) {
    if (nullptr == netif) {
        return false;
    }

    PDI_LOCK_GUARD(m_lock);

    for (uint8_t i = 0; i < m_count; i++) {
        if (m_netifs[i] != netif) continue;

        for (uint8_t j = i; j + 1 < m_count; j++) {
            __atomic_store_n(&m_netifs[j], m_netifs[j + 1], __ATOMIC_RELEASE);
        }

        __atomic_store_n(&m_count, (uint8_t)(m_count - 1), __ATOMIC_RELEASE);
        __atomic_store_n(&m_netifs[m_count], (iNetifInterface *)nullptr, __ATOMIC_RELEASE);
        return true;
    }

    return false;
}

/**
 * The interface answering to a name, or nullptr when none does.
 */
iNetifInterface *NetifRegistry::find(const char *name) const {
    if (nullptr == name) {
        return nullptr;
    }

    for (uint8_t i = 0; i < count(); i++) {
        iNetifInterface *netif = at(i);
        if (nullptr == netif) continue;
        const char *have = netif->name();
        if (nullptr != have && 0 == strcmp(have, name)) {
            return netif;
        }
    }

    return nullptr;
}

#ifdef ENABLE_CONTEXTUAL_EXECUTION
/**
 * Makes this resource's lock now, before any task can race to make it.
 */
void NetifRegistry::initLock() {
    PDI_LOCK_INIT(m_lock);
}
#endif

#endif
