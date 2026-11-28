/************************* TCP Server Interface *******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 1st May 2025
******************************************************************************/
#include "TcpServerInterface.h"
#include "DeviceControlInterface.h"

#define TCP_GUARD_BEGIN \
    bool _pdi_need_lock = !sys_thread_tcpip(LWIP_CORE_LOCK_QUERY_HOLDER); \
    if (_pdi_need_lock) { LOCK_LWIP_TCPIP_CORE; }
#define TCP_GUARD_END \
    if (_pdi_need_lock) { UNLOCK_LWIP_TCPIP_CORE; }


TcpServerInterface::TcpServerInterface():
    m_serverPcb(nullptr),
    m_onAcceptCallbk(nullptr),
    m_onAcceptCallbkArg(nullptr) {
    m_pending.setTimeout(30000);
}

TcpServerInterface::~TcpServerInterface() {
    close();
}

/**
 * @brief begines listening on the specified port.
 * @param port The port number to listen on.
 * @return 0 on success, negative error code on failure.
 */
int32_t TcpServerInterface::begin(uint16_t port) {
    close();

    TCP_GUARD_BEGIN
    m_serverPcb = tcp_new();
    if (!m_serverPcb) {
        TCP_GUARD_END
        return PDI_ERR_NO_MEM;
    }

    err_t err = tcp_bind(m_serverPcb, IP_ADDR_ANY, port);
    if (err != ERR_OK) {
        tcp_close(m_serverPcb);
        m_serverPcb = nullptr;
        TCP_GUARD_END
        return PDI_ERR_FROM_LWIP(err);
    }

    tcp_setprio(m_serverPcb, TCP_PRIO_MIN);
    m_serverPcb = tcp_listen_with_backlog(m_serverPcb, m_pending.limit());
    if (!m_serverPcb) {
        TCP_GUARD_END
        return PDI_ERR_NO_MEM;
    }

    tcp_arg(m_serverPcb, this);
    tcp_accept(m_serverPcb, &TcpServerInterface::onAccept);
    TCP_GUARD_END
    return 0;
}

/**
 * @brief Closes the server and all connected clients.
 */
void TcpServerInterface::close() {
    TCP_GUARD_BEGIN
    m_pending.clear();
    if (m_serverPcb) {
        tcp_arg(m_serverPcb, nullptr);
        tcp_accept(m_serverPcb, nullptr);
        tcp_close(m_serverPcb);
        m_serverPcb = nullptr;
    }
    TCP_GUARD_END
}

/**
 * @brief Set callback event for when a new client connection is accepted.
 */
void TcpServerInterface::setOnAcceptClientEventCallback(CallBackVoidPointerArgFn callbk, void* arg) {
    m_onAcceptCallbk = callbk;
    m_onAcceptCallbkArg = arg;
}

/**
 * @brief Check if there is a client connected.
 * @return true if a client is connected, false otherwise.
 */
bool TcpServerInterface::hasClient() const {
    TCP_GUARD_BEGIN
    bool v = m_pending.waiting();
    TCP_GUARD_END
    return v;
}

/**
 * @brief Accepts a new client connection.
 * @return Pointer to the accepted client interface, or nullptr if no client is connected.
 */
iClientInterface* TcpServerInterface::accept() {
    TcpClientInterface* client = nullptr;
    TCP_GUARD_BEGIN
    struct tcp_pcb* pcb = m_pending.take();
    if (nullptr != pcb) {
        client = pdiutil::safe_new<TcpClientInterface>(pcb);
        if (nullptr == client) {
            tcp_abort(pcb);
        }
    }
    TCP_GUARD_END
    return client;
}

/**
 * @brief Set the timeout for client connections.
 * @param timeout_ms The timeout value in milliseconds.
 */
void TcpServerInterface::setTimeout(uint32_t timeout_ms) {
    m_pending.setTimeout(timeout_ms);
}

/**
 * @brief How many connections may wait to be accepted at once.
 */
void TcpServerInterface::setWaitingLimit(uint8_t limit) {
    m_pending.setLimit(limit);
}

/**
 * @brief Callback for when a new client connection is accepted.
 * @param arg User-defined argument (this instance).
 * @param newpcb Pointer to the new TCP protocol control block.
 * @param err Error code.
 * @return Error code.
 */
err_t TcpServerInterface::onAccept(void* arg, struct tcp_pcb* newpcb, err_t err) {
    TcpServerInterface* server = static_cast<TcpServerInterface*>(arg);
    if (!server || !newpcb) return ERR_VAL;
    tcp_setprio(newpcb, TCP_PRIO_MAX);

    if (!server->m_pending.hold(newpcb)) {
        tcp_abort(newpcb);
        return ERR_ABRT;
    }

    if( server->m_onAcceptCallbk ){
        server->m_onAcceptCallbk(server->m_onAcceptCallbkArg);
    }

    return ERR_OK;
}

