/************************* TCP Client Interface *******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 1st May 2025
******************************************************************************/
#ifndef _TCP_CLIENT_INTERFACE_H_
#define _TCP_CLIENT_INTERFACE_H_

#include "esp32.h"
#include <interface/pdi/impl/middlewares/lwip/LwipTcpClientInterfaceImpl.h>

/**
 * @class TcpClientInterface
 * @brief This port's TCP connection: the lwIP family client, holding received data
 *        in its own heap copy and resolving names with the stack's blocking lookup.
 */
class TcpClientInterface : public LwipTcpClientInterfaceImpl {
public:
    /**
     * @brief Starts unconnected.
     */
    TcpClientInterface() {}

    /**
     * @brief Takes over a connection a listener accepted.
     * @param pcb The accepted connection.
     */
    explicit TcpClientInterface(struct tcp_pcb *pcb) : LwipTcpClientInterfaceImpl(pcb) {}

protected:
    /**
     * @brief Moves a delivered chain into one heap buffer so the network driver's
     *        receive buffers are free at once; the chain as it was when the heap cannot take it.
     * @param p The chain delivered.
     * @return The chain to keep.
     */
    struct pbuf *keepReceived(struct pbuf *p) override;

    /**
     * @brief Resolves a host name with the stack's blocking lookup, which runs on its
     *        own thread; IPv4 only.
     * @param host The name.
     * @param out Set to the address.
     * @param wait_ms Not used, the lookup has its own limit.
     * @return PDI_OK, or NET_ERROR_DNS_FAILED when the name does not resolve.
     */
    pdi_err_t resolve(const char *host, ip_addr_t &out, uint32_t wait_ms) override;
};

#endif // _TCP_CLIENT_INTERFACE_H_
