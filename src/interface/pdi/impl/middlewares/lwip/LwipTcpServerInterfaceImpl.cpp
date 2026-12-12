/********************** lwIP TCP Server Interface Impl **************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 11th Dec 2026
******************************************************************************/

#include "LwipTcpServerInterfaceImpl.h"

#if defined(ENABLE_NETWORK_SERVICE) && defined(PDI_NET_STACK_LWIP)

/**
 * Starts closed; a connection may wait 30 s to be accepted.
 */
LwipTcpServerInterfaceImpl::LwipTcpServerInterfaceImpl() :
    m_serverPcb(nullptr),
    m_onAcceptCallbk(nullptr),
    m_onAcceptCallbkArg(nullptr) {
    m_pending.setTimeout(30000);
}

/**
 * Closes the server.
 */
LwipTcpServerInterfaceImpl::~LwipTcpServerInterfaceImpl() {
    close();
}

/**
 * @brief Binds to a local address and port and starts taking connections; a backlog of 0
 * keeps the waiting limit already set.
 *
 * @param address The local address, 0.0.0.0 for any.
 * @param port The local port.
 * @param backlog How many may wait; 0 keeps the waiting limit already set.
 * @return 0, or a negative error code.
 */
int32_t LwipTcpServerInterfaceImpl::listen(const ipaddress_t &address, uint16_t port, uint8_t backlog) {

    close();

    lwip_lock_t lock;
    pdi_lwip_lock(lock);

    m_serverPcb = tcp_new();
    if (!m_serverPcb) {
        pdi_lwip_unlock(lock);
        return PDI_ERR_NO_MEM;
    }

    ipaddress_t a = address;
    ip_addr_t local;
    IP_ADDR4(&local, a[0], a[1], a[2], a[3]);
    err_t err = tcp_bind(m_serverPcb, &local, port);
    if (err != ERR_OK) {
        tcp_close(m_serverPcb);
        m_serverPcb = nullptr;
        pdi_lwip_unlock(lock);
        return PDI_ERR_FROM_LWIP(err);
    }

    tcp_setprio(m_serverPcb, TCP_PRIO_MIN);
    if (0 != backlog) {
        m_pending.setLimit(backlog);
    }
    m_serverPcb = tcp_listen_with_backlog(m_serverPcb, m_pending.limit());
    if (!m_serverPcb) {
        pdi_lwip_unlock(lock);
        return PDI_ERR_NO_MEM;
    }

    tcp_arg(m_serverPcb, this);
    tcp_accept(m_serverPcb, &LwipTcpServerInterfaceImpl::onAccept);
    pdi_lwip_unlock(lock);
    return 0;
}

/**
 * @brief Stops listening and drops the connections still waiting.
 */
void LwipTcpServerInterfaceImpl::close() {
    lwip_lock_t lock;
    pdi_lwip_lock(lock);
    m_pending.clear();
    if (m_serverPcb) {
        tcp_arg(m_serverPcb, nullptr);
        tcp_accept(m_serverPcb, nullptr);
        tcp_close(m_serverPcb);
        m_serverPcb = nullptr;
    }
    pdi_lwip_unlock(lock);
}

/**
 * @brief The callback run when a connection arrives.
 */
void LwipTcpServerInterfaceImpl::setOnAcceptClientEventCallback(CallBackVoidPointerArgFn callbk, void *arg) {
    m_onAcceptCallbk = callbk;
    m_onAcceptCallbkArg = arg;
}

/**
 * @brief Whether a connection waits to be accepted.
 */
bool LwipTcpServerInterfaceImpl::hasClient() const {
    lwip_lock_t lock;
    pdi_lwip_lock(lock);
    bool waiting = m_pending.waiting();
    pdi_lwip_unlock(lock);
    return waiting;
}

/**
 * @brief Take the oldest waiting connection and build its client; the
 *        connection is aborted when no client could be built.
 *
 * @return The client, or nullptr when none waits or none could be built.
 */
iClientInterface *LwipTcpServerInterfaceImpl::accept() {
    iClientInterface *client = nullptr;
    lwip_lock_t lock;
    pdi_lwip_lock(lock);
    struct tcp_pcb *pcb = m_pending.take();
    if (nullptr != pcb) {
        client = makeClient(pcb);
        if (nullptr == client) {
            tcp_abort(pcb);
        }
    }
    pdi_lwip_unlock(lock);
    return client;
}

/**
 * @brief How long a connection may wait to be accepted.
 */
void LwipTcpServerInterfaceImpl::setTimeout(uint32_t timeout_ms) {
    m_pending.setTimeout(timeout_ms);
}

/**
 * @brief How many connections may wait at once, taken at the next listen().
 */
void LwipTcpServerInterfaceImpl::setWaitingLimit(uint8_t limit) {
    m_pending.setLimit(limit);
}

/**
 * @brief lwIP's accept callback: holds the connection for accept() and tells
 *        the owner, or aborts it when no more may wait.
 */
err_t LwipTcpServerInterfaceImpl::onAccept(void *arg, struct tcp_pcb *newpcb, err_t err) {
    LwipTcpServerInterfaceImpl *listener = static_cast<LwipTcpServerInterfaceImpl *>(arg);
    if (!listener || !newpcb) return ERR_VAL;
    tcp_setprio(newpcb, TCP_PRIO_MAX);

    if (!listener->m_pending.hold(newpcb)) {
        tcp_abort(newpcb);
        return ERR_ABRT;
    }

    if (listener->m_onAcceptCallbk) {
        listener->m_onAcceptCallbk(listener->m_onAcceptCallbkArg);
    }

    return ERR_OK;
}

#endif
