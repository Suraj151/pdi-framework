/******************************* lwIP UDP **************************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 11th Dec 2026
******************************************************************************/

#include "LwipUdpInterfaceImpl.h"

#if defined(ENABLE_NETWORK_SERVICE) && defined(PDI_NET_STACK_LWIP)

/**
 * Starts unbound.
 */
LwipUdpInterfaceImpl::LwipUdpInterfaceImpl() :
  m_pcb(nullptr),
  m_port(0)
{
}

/**
 * Closes the socket.
 */
LwipUdpInterfaceImpl::~LwipUdpInterfaceImpl() {
  close();
}

/**
 * Binds a new pcb to the local address and port and starts receiving.
 */
bool LwipUdpInterfaceImpl::bind(const ipaddress_t &address, uint16_t local_port) {

  close();

  lwip_lock_t lock;
  pdi_lwip_lock(lock);

  m_pcb = udp_new();
  if (nullptr == m_pcb) {
    pdi_lwip_unlock(lock);
    return false;
  }

  m_port = local_port;

  m_pcb->ttl = 255;
#if LWIP_MULTICAST_TX_OPTIONS
  udp_set_multicast_ttl(m_pcb, 255);
#endif

  ipaddress_t a = address;
  ip_addr_t local;
  IP_ADDR4(&local, a[0], a[1], a[2], a[3]);
  if (ERR_OK != udp_bind(m_pcb, &local, local_port)) {
    udp_remove(m_pcb);
    m_pcb = nullptr;
    pdi_lwip_unlock(lock);
    return false;
  }

  udp_recv(m_pcb, &LwipUdpInterfaceImpl::lwipRecvCb, this);
  pdi_lwip_unlock(lock);
  return true;
}

/**
 * Joins an IPv4 multicast group on every interface.
 */
bool LwipUdpInterfaceImpl::joinMulticastGroup(const ipaddress_t &group) {

  ipaddress_t g = group;
  ip4_addr_t grp;
  IP4_ADDR(&grp, g[0], g[1], g[2], g[3]);

  lwip_lock_t lock;
  pdi_lwip_lock(lock);
  err_t err = igmp_joingroup(IP4_ADDR_ANY4, &grp);
  pdi_lwip_unlock(lock);
  return (ERR_OK == err);
}

/**
 * Sends one datagram whole, or returns the error.
 */
int32_t LwipUdpInterfaceImpl::send(const uint8_t *data, uint16_t len, const ipaddress_t &dst, uint16_t dst_port) {

  if (nullptr == m_pcb || nullptr == data || 0 == len) return PDI_ERR_INVALID_ARG;

  struct pbuf *p = pbuf_alloc(PBUF_TRANSPORT, len, PBUF_RAM);
  if (nullptr == p) return PDI_ERR_NO_MEM;

  err_t pe = pbuf_take(p, data, len);
  if (ERR_OK != pe) {
    pbuf_free(p);
    return PDI_ERR_FROM_LWIP(pe);
  }

  ipaddress_t d = dst;
  ip_addr_t dstaddr;
  IP_ADDR4(&dstaddr, d[0], d[1], d[2], d[3]);

  lwip_lock_t lock;
  pdi_lwip_lock(lock);
  err_t e = (nullptr != m_pcb) ? udp_sendto(m_pcb, p, &dstaddr, dst_port) : ERR_CLSD;
  pdi_lwip_unlock(lock);
  pbuf_free(p);

  return (ERR_OK == e) ? (int32_t)len : PDI_ERR_FROM_LWIP(e);
}

/**
 * Stops receiving and frees the pcb.
 */
void LwipUdpInterfaceImpl::close() {
  if (nullptr != m_pcb) {
    lwip_lock_t lock;
    pdi_lwip_lock(lock);
    udp_recv(m_pcb, nullptr, nullptr);
    udp_remove(m_pcb);
    m_pcb = nullptr;
    pdi_lwip_unlock(lock);
  }
}

/**
 * @brief lwIP's receive callback: copies the datagram, as much as the buffer
 *        holds, and hands it on with its arrived length and sender.
 */
void LwipUdpInterfaceImpl::lwipRecvCb(void *arg, struct udp_pcb *pcb, struct pbuf *p, const ip_addr_t *addr, u16_t port) {

  LwipUdpInterfaceImpl *self = (LwipUdpInterfaceImpl *)arg;
  if (nullptr == p) return;

  if (nullptr != self && nullptr != addr) {

    uint16_t len = p->tot_len;
    if (len > UDP_RX_BUFFER_SIZE) len = UDP_RX_BUFFER_SIZE;
    pbuf_copy_partial(p, self->m_rxbuf, len, 0);

    const ip4_addr_t *a4 = ip_2_ip4(addr);
    self->deliver(self->m_rxbuf, len, p->tot_len,
                  ipaddress_t(ip4_addr1(a4), ip4_addr2(a4), ip4_addr3(a4), ip4_addr4(a4)), port);
  }

  pbuf_free(p);
}

#endif
