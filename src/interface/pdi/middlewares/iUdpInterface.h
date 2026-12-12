/******************************* UDP Interface *******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 25th July 2026
******************************************************************************/

#ifndef _I_UDP_INTERFACE_H_
#define _I_UDP_INTERFACE_H_

#include <interface/interface_includes.h>

// forward declaration of derived class for this interface
class UdpInterface;

/**
 * iUdpInterface class
 *
 * A UDP socket. A port binds it, sends and joins groups; what arrives is handed
 * to deliver(), which gives it to the on-packet callback when one is set, else
 * keeps it whole in a receive queue its owner sized, for recvFrom() and poll().
 */
class iUdpInterface
{

public:
  /**
   * iUdpInterface constructor.
   */
  iUdpInterface() : m_on_packet(nullptr), m_queue(nullptr), m_queuesize(0), m_head(0), m_used(0), m_dropped(0) {}
  /**
   * iUdpInterface destructor.
   */
  virtual ~iUdpInterface();

  /**
   * @brief Bind the socket to a local address and port.
   * @param address The local address, 0.0.0.0 for any.
   * @param port The local port, 0 for any.
   * @return true on success.
   */
  virtual bool bind(const ipaddress_t &address, uint16_t port) = 0;

  /**
   * @brief Bind the socket to a local port on any address.
   * @param local_port The local port, 0 for any.
   * @return true on success.
   */
  bool begin(uint16_t local_port) { return bind(ipaddress_t(0, 0, 0, 0), local_port); }

  /**
   * @brief Join an IPv4 multicast group so datagrams sent to it are received.
   * @return true on success.
   */
  virtual bool joinMulticastGroup(const ipaddress_t &group) = 0;

  /**
   * @brief Send a datagram to a destination address/port.
   * @return bytes queued, or a negative error code.
   */
  virtual int32_t send(const uint8_t *data, uint16_t len, const ipaddress_t &dst, uint16_t dst_port) = 0;

  /**
   * @brief Register the callback invoked per received datagram (udp_packet_t*);
   *        while one is set nothing is queued.
   * @param callbk The callback, or nullptr to queue again.
   */
  void setOnPacketCallback(CallBackVoidPointerArgFn callbk) { m_on_packet = callbk; }

  /**
   * @brief Give the socket a receive queue of a size, dropping what it held.
   * @param bytes Bytes the queue holds, headers included; 0 frees it.
   * @return false when the heap cannot hold it or the size is below one header.
   */
  bool setReceiveQueue(uint16_t bytes);

  /**
   * @brief The receive queue's size in bytes, 0 when there is none.
   */
  uint16_t receiveQueueSize() const { return m_queuesize; }

  /**
   * @brief How many datagrams arrived that the queue could not hold whole.
   */
  uint32_t droppedCount() const { return m_dropped; }

  /**
   * @brief Take the oldest queued datagram with its sender, never waiting.
   * @param buf Destination.
   * @param len Capacity of buf; a longer datagram is cut to it.
   * @param src Set to the sender's address when not null.
   * @param src_port Set to the sender's port when not null.
   * @param cut Set when not null: whether the datagram was longer than what buf got.
   * @return The bytes copied, or PDI_ERR_AGAIN when none waits.
   */
  int32_t recvFrom(uint8_t *buf, uint16_t len, ipaddress_t *src = nullptr, uint16_t *src_port = nullptr, bool *cut = nullptr);

  /**
   * @brief What the socket is ready for now, without waiting.
   * @param events IO_READY_READ and/or IO_READY_WRITE asked for.
   * @return IO_READY_READ when a datagram waits, IO_READY_WRITE when bound.
   */
  io_ready_t poll(io_ready_t events);

  /**
   * @brief Close the socket and release resources.
   */
  virtual void close() = 0;

protected:
  /**
   * @brief Whether the socket is bound and can send.
   */
  virtual bool isBound() const = 0;

  /**
   * @brief Hand on a datagram that arrived: to the callback when one is set, else
   *        into the receive queue whole, or counted dropped. Called from the
   *        network stack, so it only copies.
   * @param data The bytes kept.
   * @param len How many were kept.
   * @param arrived How many the datagram carried.
   * @param src The sender's address.
   * @param src_port The sender's port.
   */
  void deliver(const uint8_t *data, uint16_t len, uint16_t arrived, const ipaddress_t &src, uint16_t src_port);

private:
  CallBackVoidPointerArgFn m_on_packet;
  uint8_t *m_queue;
  uint16_t m_queuesize;
  uint16_t m_head;
  uint16_t m_used;
  uint32_t m_dropped;

  /**
   * @brief Copy bytes into the queue at an offset from its start, wrapping.
   */
  void queuePut(uint16_t at, const uint8_t *data, uint16_t len);

  /**
   * @brief Copy bytes out of the queue at an offset from its start, wrapping.
   */
  void queueGet(uint16_t at, uint8_t *data, uint16_t len) const;
};

#endif
