/******************************* lwIP UDP **************************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 11th Dec 2026
******************************************************************************/

#ifndef _LWIP_UDP_INTERFACE_IMPL_H_
#define _LWIP_UDP_INTERFACE_IMPL_H_

#include <config/Config.h>

#if defined(ENABLE_NETWORK_SERVICE) && defined(PDI_NET_STACK_LWIP)

#include <interface/pdi/middlewares/iUdpInterface.h>
#include "LwipLock.h"

extern "C" {
  #include "lwip/udp.h"
  #include "lwip/igmp.h"
  #include "lwip/pbuf.h"
}

#ifndef UDP_RX_BUFFER_SIZE
/* bytes of one received datagram handed on; a longer one is cut and reported */
#define UDP_RX_BUFFER_SIZE 768
#endif

/**
 * @class LwipUdpInterfaceImpl
 * @brief A UDP socket on lwIP's raw API: bind, send, multicast and close under the
 *        port's lwIP lock, each received datagram handed to deliver().
 */
class LwipUdpInterfaceImpl : public iUdpInterface {

  public:

    LwipUdpInterfaceImpl();
    ~LwipUdpInterfaceImpl();

    bool bind(const ipaddress_t &address, uint16_t port) override;
    bool joinMulticastGroup(const ipaddress_t &group) override;
    int32_t send(const uint8_t *data, uint16_t len, const ipaddress_t &dst, uint16_t dst_port) override;
    void close() override;

  protected:

    bool isBound() const override { return nullptr != m_pcb; }

    /**
     * @brief lwIP's receive callback: copies the datagram, as much as the buffer
     *        holds, and hands it on with its arrived length and sender.
     */
    static void lwipRecvCb(void *arg, struct udp_pcb *pcb, struct pbuf *p, const ip_addr_t *addr, u16_t port);

    struct udp_pcb *m_pcb;
    uint16_t        m_port;
    uint8_t         m_rxbuf[UDP_RX_BUFFER_SIZE];
};

#endif

#endif
