/************************* TCP Client Interface *******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 1st May 2025
******************************************************************************/
#include "TcpClientInterface.h"

/**
 * @brief Moves a delivered chain into one heap buffer so the network driver's
 *        receive buffers are free at once; the chain as it was when the heap cannot take it.
 * @param p The chain delivered.
 * @return The chain to keep.
 */
struct pbuf *TcpClientInterface::keepReceived(struct pbuf *p) {
    return pdiOwnReceived(p);
}

/**
 * @brief Resolves a host name with the stack's blocking lookup, which runs on its
 *        own thread; IPv4 only.
 * @param host The name.
 * @param out Set to the address.
 * @param wait_ms Not used, the lookup has its own limit.
 * @return PDI_OK, or NET_ERROR_DNS_FAILED when the name does not resolve.
 */
pdi_err_t TcpClientInterface::resolve(const char *host, ip_addr_t &out, uint32_t wait_ms) {

    struct addrinfo *res = nullptr;
    struct addrinfo hints;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;

    err_t err = lwip_getaddrinfo(host, "0", &hints, &res);

    if (err != ERR_OK || nullptr == res || res->ai_family != AF_INET) {
        if (nullptr != res) lwip_freeaddrinfo(res);
        return NET_ERROR_DNS_FAILED;
    }

    out.type = IPADDR_TYPE_V4;
    out.u_addr.ip4.addr = ((struct sockaddr_in *)res->ai_addr)->sin_addr.s_addr;
    lwip_freeaddrinfo(res);
    return PDI_OK;
}
