/******************************* UDP Interface *******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 11th Dec 2026
******************************************************************************/

#include <config/Config.h>

#if defined(ENABLE_NETWORK_SERVICE)

#include <interface/pdi/middlewares/iUdpInterface.h>

/**
 * Frees the receive queue.
 */
iUdpInterface::~iUdpInterface()
{
  pdiutil::safe_delete_array(m_queue);
}

/**
 * Copies bytes into the queue at an offset from its start, wrapping.
 */
void iUdpInterface::queuePut(uint16_t at, const uint8_t *data, uint16_t len)
{
  for (uint16_t i = 0; i < len; i++)
  {
    m_queue[(uint32_t)(at + i) % m_queuesize] = data[i];
  }
}

/**
 * Copies bytes out of the queue at an offset from its start, wrapping; a null
 * destination skips them.
 */
void iUdpInterface::queueGet(uint16_t at, uint8_t *data, uint16_t len) const
{
  for (uint16_t i = 0; nullptr != data && i < len; i++)
  {
    data[i] = m_queue[(uint32_t)(at + i) % m_queuesize];
  }
}

/**
 * Gives the socket a receive queue of a size, dropping what it held; 0 frees it.
 */
bool iUdpInterface::setReceiveQueue(uint16_t bytes)
{
  if (0 != bytes && bytes <= UDP_QUEUE_HEADER)
  {
    return false;
  }
  uint8_t *queue = nullptr;
  if (0 != bytes)
  {
    queue = pdiutil::safe_new_array<uint8_t>(bytes);
    if (nullptr == queue)
    {
      return false;
    }
  }
  uint8_t *old = nullptr;
  CRITICAL_SECTION_ENTER
  old = m_queue;
  m_queue = queue;
  m_queuesize = bytes;
  m_head = 0;
  m_used = 0;
  CRITICAL_SECTION_EXIT
  pdiutil::safe_delete_array(old);
  return true;
}

/**
 * Hands on a datagram that arrived: to the callback when one is set, else into
 * the receive queue whole, or counted dropped.
 */
void iUdpInterface::deliver(const uint8_t *data, uint16_t len, uint16_t arrived, const ipaddress_t &src, uint16_t src_port)
{
  if (m_on_packet)
  {
    udp_packet_t pkt;
    pkt.m_data = data;
    pkt.m_len = len;
    pkt.m_src_ip = src;
    pkt.m_src_port = src_port;
    m_on_packet((void *)&pkt);
    return;
  }
  uint32_t need = (uint32_t)UDP_QUEUE_HEADER + len;
  CRITICAL_SECTION_ENTER
  if (nullptr == m_queue || need > (uint32_t)(m_queuesize - m_used))
  {
    m_dropped++;
  }
  else
  {
    uint8_t head[UDP_QUEUE_HEADER];
    head[0] = (uint8_t)(len >> 8);
    head[1] = (uint8_t)len;
    head[2] = (uint8_t)(arrived >> 8);
    head[3] = (uint8_t)arrived;
    head[4] = (uint8_t)(src_port >> 8);
    head[5] = (uint8_t)src_port;
    memcpy(head + 6, src.ip4, 4);
    uint16_t tail = (uint16_t)(((uint32_t)m_head + m_used) % m_queuesize);
    queuePut(tail, head, UDP_QUEUE_HEADER);
    queuePut((uint16_t)(((uint32_t)tail + UDP_QUEUE_HEADER) % m_queuesize), data, len);
    m_used = (uint16_t)(m_used + need);
  }
  CRITICAL_SECTION_EXIT
}

/**
 * Takes the oldest queued datagram with its sender, never waiting.
 */
int32_t iUdpInterface::recvFrom(uint8_t *buf, uint16_t len, ipaddress_t *src, uint16_t *src_port, bool *cut)
{
  if (nullptr == buf && len > 0)
  {
    return PDI_ERR_INVALID_ARG;
  }
  uint8_t head[UDP_QUEUE_HEADER];
  bool found = false;
  uint16_t take = 0;
  uint16_t kept = 0;
  uint16_t arrived = 0;
  CRITICAL_SECTION_ENTER
  if (nullptr != m_queue && m_used >= UDP_QUEUE_HEADER)
  {
    found = true;
    queueGet(m_head, head, UDP_QUEUE_HEADER);
    kept = (uint16_t)((head[0] << 8) | head[1]);
    arrived = (uint16_t)((head[2] << 8) | head[3]);
    take = (len < kept) ? len : kept;
    queueGet((uint16_t)(((uint32_t)m_head + UDP_QUEUE_HEADER) % m_queuesize), buf, take);
    m_head = (uint16_t)(((uint32_t)m_head + UDP_QUEUE_HEADER + kept) % m_queuesize);
    m_used = (uint16_t)(m_used - UDP_QUEUE_HEADER - kept);
  }
  CRITICAL_SECTION_EXIT
  if (!found)
  {
    return PDI_ERR_AGAIN;
  }
  if (nullptr != src)
  {
    *src = ipaddress_t(head[6], head[7], head[8], head[9]);
  }
  if (nullptr != src_port)
  {
    *src_port = (uint16_t)((head[4] << 8) | head[5]);
  }
  if (nullptr != cut)
  {
    *cut = (take < arrived);
  }
  return take;
}

/**
 * What the socket is ready for now, without waiting.
 */
io_ready_t iUdpInterface::poll(io_ready_t events)
{
  io_ready_t ready = 0;
  bool waiting = false;
  CRITICAL_SECTION_ENTER
  waiting = (nullptr != m_queue && m_used >= UDP_QUEUE_HEADER);
  CRITICAL_SECTION_EXIT
  if ((events & IO_READY_READ) && waiting)
  {
    ready |= IO_READY_READ;
  }
  if ((events & IO_READY_WRITE) && isBound())
  {
    ready |= IO_READY_WRITE;
  }
  return ready;
}

#endif
