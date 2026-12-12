/********************** lwIP TCP Server Interface Impl **************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 11th Dec 2026
******************************************************************************/

#ifndef _LWIP_TCP_SERVER_INTERFACE_IMPL_H_
#define _LWIP_TCP_SERVER_INTERFACE_IMPL_H_

#include <config/Config.h>

#if defined(ENABLE_NETWORK_SERVICE) && defined(PDI_NET_STACK_LWIP)

#include <interface/pdi/middlewares/iServerInterface.h>
#include <interface/pdi/impl/modules/netif/lwip/LwipPendingQueue.h>
#include "LwipLock.h"

/**
 * @class LwipTcpServerInterfaceImpl
 * @brief The TCP server on lwIP's raw API that every lwIP port shares: listen, the
 *        connections waiting to be accepted, the accept callback and close, each
 *        under the port's lwIP lock. The port builds the client of each connection.
 */
class LwipTcpServerInterfaceImpl : public iTcpServerInterface {

  public:

    LwipTcpServerInterfaceImpl();
    virtual ~LwipTcpServerInterfaceImpl();

    /**
     * @brief Binds to a local address and port and starts taking connections; a backlog of 0
     * keeps the waiting limit already set.
     *
     * @param address The local address, 0.0.0.0 for any.
     * @param port The local port.
     * @param backlog How many may wait; 0 keeps the waiting limit already set.
     * @return 0, or a negative error code.
     */
    int32_t listen(const ipaddress_t &address, uint16_t port, uint8_t backlog) override;

    /**
     * @brief Whether a connection waits to be accepted.
     */
    bool hasClient() const override;

    /**
     * @brief Take the oldest waiting connection and build its client; the
     *        connection is aborted when no client could be built.
     *
     * @return The client, or nullptr when none waits or none could be built.
     */
    iClientInterface *accept() override;

    /**
     * @brief How long a connection may wait to be accepted.
     */
    void setTimeout(uint32_t timeout_ms) override;

    /**
     * @brief How many connections may wait at once, taken at the next listen().
     */
    void setWaitingLimit(uint8_t limit) override;

    /**
     * @brief The callback run when a connection arrives.
     */
    void setOnAcceptClientEventCallback(CallBackVoidPointerArgFn callbk, void *arg = nullptr) override;

    /**
     * @brief Stops listening and drops the connections still waiting.
     */
    void close() override;

  protected:

    /**
     * @brief Builds the port's client for a connection just taken; called under the
     *        lwIP lock so the client's callbacks are in place before the stack runs again.
     */
    virtual iClientInterface *makeClient(struct tcp_pcb *pcb) = 0;

  private:

    /**
     * @brief lwIP's accept callback: holds the connection for accept() and tells
     *        the owner, or aborts it when no more may wait.
     */
    static err_t onAccept(void *arg, struct tcp_pcb *newpcb, err_t err);

    struct tcp_pcb *m_serverPcb;
    LwipPendingQueue m_pending;
    CallBackVoidPointerArgFn m_onAcceptCallbk;
    void *m_onAcceptCallbkArg;
};

#endif

#endif
