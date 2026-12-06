/****************************** lwIP Pending Queue ******************************
This file is part of the PDI Stack.

This is free software. You can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
Created Date    : 19th Nov 2026
******************************************************************************/

#include "LwipPendingQueue.h"

#if defined(ENABLE_NETWORK_SERVICE) && defined(PDI_NET_STACK_LWIP)

#include <interface/pdi.h>
extern "C" {
#include <lwip/priv/tcp_priv.h>
}

LwipPendingQueue::LwipPendingQueue() : m_timeout(0), m_limit(TCP_SERVER_PENDING_MAX) {
  for (uint8_t i = 0; i < TCP_SERVER_PENDING_MAX; i++) {
    m_entries[i].m_queue = this;
    m_entries[i].m_pcb = nullptr;
    m_entries[i].m_since = 0;
  }
}

/**
 * Holds a connection lwIP has just accepted, behind the ones already waiting.
 * False when the queue is full; the caller then refuses the newcomer.
 */
bool LwipPendingQueue::hold(struct tcp_pcb *pcb) {
  if (nullptr == pcb) {
    return false;
  }
  uint8_t held = 0;
  for (uint8_t i = 0; i < TCP_SERVER_PENDING_MAX; i++) {
    if (nullptr != m_entries[i].m_pcb) {
      held++;
    }
  }
  if (held >= m_limit) {
    return false;
  }
  for (uint8_t i = 0; i < TCP_SERVER_PENDING_MAX; i++) {
    entry_t *entry = &m_entries[i];
    if (nullptr == entry->m_pcb) {
      entry->m_pcb = pcb;
      entry->m_since = (uint32_t)__i_dvc_ctrl.millis_now();
      tcp_arg(pcb, entry);
      tcp_err(pcb, &LwipPendingQueue::onError);
      tcp_recv(pcb, &LwipPendingQueue::onRecv);
      tcp_poll(pcb, &LwipPendingQueue::onPoll, 4);
      tcp_backlog_delayed(pcb);
      return true;
    }
  }
  return false;
}

/**
 * The connection that has waited longest, detached from the queue's
 * callbacks; nullptr when none waits.
 */
struct tcp_pcb *LwipPendingQueue::take() {
  uint32_t now = (uint32_t)__i_dvc_ctrl.millis_now();
  entry_t *oldest = nullptr;
  for (uint8_t i = 0; i < TCP_SERVER_PENDING_MAX; i++) {
    entry_t *entry = &m_entries[i];
    if (nullptr != entry->m_pcb &&
        (nullptr == oldest || (now - entry->m_since) > (now - oldest->m_since))) {
      oldest = entry;
    }
  }
  if (nullptr == oldest) {
    return nullptr;
  }
  struct tcp_pcb *pcb = oldest->m_pcb;
  release(oldest);
  return pcb;
}

/**
 * Whether a connection waits to be accepted.
 */
bool LwipPendingQueue::waiting() const {
  for (uint8_t i = 0; i < TCP_SERVER_PENDING_MAX; i++) {
    if (nullptr != m_entries[i].m_pcb) {
      return true;
    }
  }
  return false;
}

/**
 * How long a connection may wait before it is reset; zero waits for ever.
 */
void LwipPendingQueue::setTimeout(uint32_t timeout_ms) {
  m_timeout = timeout_ms;
}

/**
 * How many connections may wait at once, from one up to TCP_SERVER_PENDING_MAX.
 * Each one held counts against the listen backlog until it is taken.
 */
void LwipPendingQueue::setLimit(uint8_t limit) {
  m_limit = (0 == limit) ? 1 : ((limit > TCP_SERVER_PENDING_MAX) ? TCP_SERVER_PENDING_MAX : limit);
}

/**
 * How many connections may wait at once.
 */
uint8_t LwipPendingQueue::limit() const {
  return m_limit;
}

/**
 * Closes every connection still waiting.
 */
void LwipPendingQueue::clear() {
  for (uint8_t i = 0; i < TCP_SERVER_PENDING_MAX; i++) {
    entry_t *entry = &m_entries[i];
    struct tcp_pcb *pcb = entry->m_pcb;
    if (nullptr != pcb) {
      release(entry);
      tcp_sent(pcb, nullptr);
      if (ERR_OK != tcp_close(pcb)) {
        tcp_abort(pcb);
      }
    }
  }
}

/**
 * Gives a connection just taken the data refused while it waited, once its new
 * owner's callbacks are in place, so the owner has it now and not at a later retry.
 */
void LwipPendingQueue::handOver(struct tcp_pcb *pcb) {
  if (nullptr != pcb && nullptr != pcb->refused_data) {
    tcp_process_refused_data(pcb);
  }
}

/**
 * Detaches a waiting connection from the queue's callbacks and frees its slot.
 */
void LwipPendingQueue::release(entry_t *entry) {
  struct tcp_pcb *pcb = entry->m_pcb;
  entry->m_pcb = nullptr;
  entry->m_since = 0;
  if (nullptr != pcb) {
    tcp_backlog_accepted(pcb);
    tcp_arg(pcb, nullptr);
    tcp_recv(pcb, nullptr);
    tcp_err(pcb, nullptr);
    tcp_poll(pcb, nullptr, 0);
  }
}

/**
 * lwIP freed a waiting connection, so its slot is free.
 */
void LwipPendingQueue::onError(void *arg, err_t /*err*/) {
  entry_t *entry = static_cast<entry_t *>(arg);
  if (nullptr == entry) {
    return;
  }
  entry->m_pcb = nullptr;
  entry->m_since = 0;
}

/**
 * A waiting client that hung up is closed; data waits until the connection is
 * accepted.
 */
err_t LwipPendingQueue::onRecv(void *arg, struct tcp_pcb *pcb, struct pbuf *p, err_t /*err*/) {
  entry_t *entry = static_cast<entry_t *>(arg);
  if (nullptr == entry || nullptr == pcb) {
    return ERR_ARG;
  }
  if (nullptr == p) {
    if (entry->m_pcb == pcb) {
      release(entry);
    } else {
      tcp_arg(pcb, nullptr);
      tcp_recv(pcb, nullptr);
      tcp_err(pcb, nullptr);
      tcp_poll(pcb, nullptr, 0);
    }
    tcp_close(pcb);
    return ERR_OK;
  }
  return ERR_MEM;
}

/**
 * Resets a connection that has waited past the timeout.
 */
err_t LwipPendingQueue::onPoll(void *arg, struct tcp_pcb *pcb) {
  entry_t *entry = static_cast<entry_t *>(arg);
  if (nullptr == entry || nullptr == pcb) {
    return ERR_ABRT;
  }
  LwipPendingQueue *queue = entry->m_queue;
  if (entry->m_pcb == pcb && queue->m_timeout > 0 &&
      ((uint32_t)__i_dvc_ctrl.millis_now() - entry->m_since) > queue->m_timeout) {
    release(entry);
    tcp_abort(pcb);
    return ERR_ABRT;
  }
  return ERR_OK;
}

#endif // ENABLE_NETWORK_SERVICE && PDI_NET_STACK_LWIP
