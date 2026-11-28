/************************* TLS Server Interface *******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 2nd June 2026
******************************************************************************/
#include "TlsServerInterface.h"
#include "DeviceControlInterface.h"


TlsServerInterface::TlsServerInterface() :
    m_serverPcb(nullptr),
    m_onAcceptCallbk(nullptr),
    m_onAcceptCallbkArg(nullptr) {
    m_pending.setTimeout(30000);
}

TlsServerInterface::~TlsServerInterface() {
    close();
}

int32_t TlsServerInterface::begin(uint16_t port) {
    close();

    if (m_serverCertPath.empty() || m_serverKeyPath.empty()) {
        return PDI_ERR_INVALID_ARG;
    }

    m_serverPcb = tcp_new();
    if (!m_serverPcb) return PDI_ERR_NO_MEM;

    err_t err = tcp_bind(m_serverPcb, IP_ADDR_ANY, port);
    if (err != ERR_OK) {
        tcp_close(m_serverPcb);
        m_serverPcb = nullptr;
        return PDI_ERR_FROM_LWIP(err);
    }

    // m_serverPcb = tcp_listen(m_serverPcb);
    tcp_setprio(m_serverPcb, TCP_PRIO_MIN);
    m_serverPcb = tcp_listen_with_backlog(m_serverPcb, m_pending.limit());
    if (!m_serverPcb) return PDI_ERR_NO_MEM;

    tcp_arg(m_serverPcb, this);
    tcp_accept(m_serverPcb, &TlsServerInterface::onAccept);
    return 0;
}

void TlsServerInterface::close() {
    m_pending.clear();
    if (m_serverPcb) {
        tcp_arg(m_serverPcb, nullptr);
        tcp_accept(m_serverPcb, nullptr);
        tcp_close(m_serverPcb);
        m_serverPcb = nullptr;
    }
}

void TlsServerInterface::setOnAcceptClientEventCallback(CallBackVoidPointerArgFn callbk, void* arg) {
    m_onAcceptCallbk = callbk;
    m_onAcceptCallbkArg = arg;
}

bool TlsServerInterface::hasClient() const {
    return m_pending.waiting();
}

iClientInterface* TlsServerInterface::accept() {
    struct tcp_pcb* acceptedPcb = m_pending.take();
    if (nullptr == acceptedPcb) return nullptr;

    TlsClientInterface* client = pdiutil::safe_new<TlsClientInterface>(acceptedPcb);
    if (!client) {
        SysLogE("TLS accept: OOM TlsClientInterface\n");
        tcp_abort(acceptedPcb);
        return nullptr;
    }

    const char* clientCa = m_clientCaPath.empty() ? nullptr : m_clientCaPath.c_str();
    if (!client->beginServer(m_serverCertPath.c_str(), m_serverKeyPath.c_str(), clientCa)) {
        pdiutil::safe_delete(client);
        return nullptr;
    }

    return client;
}

void TlsServerInterface::setTimeout(uint32_t timeout_ms) {
    m_pending.setTimeout(timeout_ms);
}

/**
 * @brief How many connections may wait to be accepted at once.
 */
void TlsServerInterface::setWaitingLimit(uint8_t limit) {
    m_pending.setLimit(limit);
}

bool TlsServerInterface::setServerCertificatePath(const char* path) {
    m_serverCertPath = path ? path : "";
    return !m_serverCertPath.empty();
}

bool TlsServerInterface::setServerPrivateKeyPath(const char* path) {
    m_serverKeyPath = path ? path : "";
    return !m_serverKeyPath.empty();
}

bool TlsServerInterface::setClientCertificateAuthorityPath(const char* path) {
    m_clientCaPath = path ? path : "";
    return !m_clientCaPath.empty();
}

err_t TlsServerInterface::onAccept(void* arg, struct tcp_pcb* newpcb, err_t err) {
    TlsServerInterface* server = static_cast<TlsServerInterface*>(arg);
    if (!server || !newpcb) return ERR_VAL;
    tcp_setprio(newpcb, TCP_PRIO_MAX);

    if (!server->m_pending.hold(newpcb)) {
        tcp_abort(newpcb);
        return ERR_ABRT;
    }

    if (server->m_onAcceptCallbk) {
        server->m_onAcceptCallbk(server->m_onAcceptCallbkArg);
    }

    return ERR_OK;
}
