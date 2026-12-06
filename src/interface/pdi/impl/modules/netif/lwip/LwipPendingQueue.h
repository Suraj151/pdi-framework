/****************************** lwIP Pending Queue ******************************
This file is part of the PDI Stack.

This is free software. You can redistribute it and/or modify it but without any
warranty.

The connections a listener has taken from lwIP and holds, in the order they
arrived, until the server accepts them. Shared by every server of a port whose
network runs on lwIP.

Author          : Suraj I.
Created Date    : 19th Nov 2026
******************************************************************************/

#ifndef _LWIP_PENDING_QUEUE_H_
#define _LWIP_PENDING_QUEUE_H_

#include <config/Config.h>

#if defined(ENABLE_NETWORK_SERVICE) && defined(PDI_NET_STACK_LWIP)

#include <utility/DataTypeDef.h>
extern "C" {
#include <lwip/tcp.h>
}

class LwipPendingQueue {

public:
  LwipPendingQueue();

  /**
   * Holds a connection lwIP has just accepted, behind the ones already waiting.
   * False when the queue is full; the caller then refuses the newcomer.
   */
  bool hold(struct tcp_pcb *pcb);

  /**
   * The connection that has waited longest, detached from the queue's
   * callbacks; nullptr when none waits.
   */
  struct tcp_pcb *take();

  /**
   * Whether a connection waits to be accepted.
   */
  bool waiting() const;

  /**
   * How long a connection may wait before it is reset; zero waits for ever.
   */
  void setTimeout(uint32_t timeout_ms);

  /**
   * How many connections may wait at once, from one up to TCP_SERVER_PENDING_MAX.
   * Each one held counts against the listen backlog until it is taken, so the
   * listener a server opens with this as its backlog leaves a connection
   * arriving past it unanswered, for the client to try again.
   */
  void setLimit(uint8_t limit);

  /**
   * How many connections may wait at once.
   */
  uint8_t limit() const;

  /**
   * Closes every connection still waiting.
   */
  void clear();

  /**
   * Gives a connection just taken the data refused while it waited, once its new
   * owner's callbacks are in place, so the owner has it now and not at a later retry.
   */
  static void handOver(struct tcp_pcb *pcb);

private:

  struct entry_t {
    LwipPendingQueue *m_queue;
    struct tcp_pcb *m_pcb;
    uint32_t m_since;
  };

  /**
   * Detaches a waiting connection from the queue's callbacks and frees its slot.
   */
  static void release(entry_t *entry);

  /**
   * lwIP freed a waiting connection, so its slot is free.
   */
  static void onError(void *arg, err_t err);

  /**
   * A waiting client that hung up is closed; data waits until the connection is
   * accepted.
   */
  static err_t onRecv(void *arg, struct tcp_pcb *pcb, struct pbuf *p, err_t err);

  /**
   * Resets a connection that has waited past the timeout.
   */
  static err_t onPoll(void *arg, struct tcp_pcb *pcb);

  entry_t m_entries[TCP_SERVER_PENDING_MAX];
  uint32_t m_timeout;
  uint8_t m_limit;
};

#endif // ENABLE_NETWORK_SERVICE && PDI_NET_STACK_LWIP

#endif
