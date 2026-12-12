/******************************* lwIP TCP Client *******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 11th Dec 2026
******************************************************************************/

#ifndef _LWIP_TCP_CLIENT_INTERFACE_IMPL_H_
#define _LWIP_TCP_CLIENT_INTERFACE_IMPL_H_

#include <config/Config.h>

#if defined(ENABLE_NETWORK_SERVICE) && defined(PDI_NET_STACK_LWIP)

#include <interface/pdi/middlewares/iClientInterface.h>
#include "LwipLock.h"

extern "C" {
  #include "lwip/tcp.h"
  #include "lwip/dns.h"
  #include "lwip/pbuf.h"
  #include "lwip/ip_addr.h"
}

/**
 * @class LwipTcpClientInterfaceImpl
 * @brief A TCP connection on lwIP's raw API: connect, write in chunks the stack has
 *        room for, a receive chain read in place, half close, readiness, options and
 *        addresses. Raw calls run under the port's lwIP lock; the receive chain the
 *        stack's callback shares with the reader moves under LWIP_CHAIN_GUARD, and
 *        buffers are released after it.
 */
class LwipTcpClientInterfaceImpl : public iTcpClientInterface {

  public:

    /**
     * @brief Starts unconnected.
     */
    LwipTcpClientInterfaceImpl();

    /**
     * @brief Takes over a connection a listener accepted, its callbacks set and the
     *        data it was refused while it waited handed on.
     * @param pcb The accepted connection.
     */
    explicit LwipTcpClientInterfaceImpl(struct tcp_pcb *pcb);

    /**
     * @brief Closes the connection.
     */
    ~LwipTcpClientInterfaceImpl();

    int16_t connect(const uint8_t *host, uint16_t port) override;
    int16_t disconnect() override;
    pdi_err_t shutdown(io_shut_t how) override;
    int16_t close() override;
    int8_t connected() override;
    io_ready_t poll(io_ready_t events) override;
    bool hasReceived() override;

    int32_t write(const uint8_t *c_str, uint32_t size) override;
    int32_t write(uint8_t c) override { return write(&c, 1); }
    int32_t write(const uint8_t *c_str) override {
      return (nullptr != c_str) ? write(c_str, (uint32_t)strlen((const char *)c_str)) : 0;
    }
    int32_t write_ro(const char *c_str) override;

    int32_t read(uint8_t *buffer, uint32_t size) override;
    uint8_t read() override { uint8_t byte = 0; read(&byte, 1); return byte; }
    int32_t available() override;
    void readStringUntil(pdiutil::string &_outstr, char _delimiter, bool _keepdelimiterinstr = false, const CallBackVoidArgFn &_yield = nullptr, uint32_t _maxlen = 0) override;

    ipaddress_t getLocalIp() const override;
    uint16_t getLocalPort() const override;
    ipaddress_t getRemoteIp() const override;
    uint16_t getRemotePort() const override;

    bool setKeepAlive(uint16_t idleTime, uint16_t interval, uint16_t count) override;
    void setNoDelay(bool noDelay) override;
    void setTimeout(uint32_t timeout) override;
    bool availableforwrite(uint32_t size) override;
    void flush(int16_t flushtype = FLUSH_TX) override;

  protected:

    /**
     * @brief What the client keeps of a chain the stack delivered; the chain as it is
     *        unless the port needs the stack's buffers back at once. Runs in the
     *        stack's callback.
     * @param p The chain delivered.
     * @return The chain to keep.
     */
    virtual struct pbuf *keepReceived(struct pbuf *p) { return p; }

    /**
     * @brief Resolves a host name with the stack's asynchronous lookup, polled with yields; a
     * lookup still pending from an earlier call is waited out before a new one starts.
     *
     * @param host The name.
     * @param out Set to the address.
     * @param wait_ms How long to wait.
     * @return PDI_OK, or an error.
     */
    virtual pdi_err_t resolve(const char *host, ip_addr_t &out, uint32_t wait_ms);

    struct dnsFoundResult {
      ip_addr_t addr;
      bool in_flight;
      bool found;
    };

    struct tcp_pcb *m_pcb;
    bool m_isConnected;
    bool m_received;
    bool m_readShut;
    bool m_writeShut;
    bool m_peerEnded;
    bool m_failed;
    struct pbuf *m_rxBuf;
    uint32_t m_rxBufOffset;
    uint32_t m_timeout;
    uint32_t m_unacked;
    dnsFoundResult m_dns;

    /**
     * @brief Drops the leading bytes of the receive chain, releases each buffer as it empties
     * and opens the window by what was dropped; the caller holds the lwIP lock.
     *
     * @param size The number of bytes to drop.
     */
    void consumeRxBuffer(uint32_t size);

    /**
     * @brief Drops our reference inside the chain guard so a callback cannot reach the
     *        pcb once it is being released, then releases it; the caller holds the lwIP lock.
     */
    void releasePcb();

    /**
     * @brief Drops what was received and not read, opening the window by it, and pushes
     *        out what is queued to send; the caller holds the lwIP lock.
     *
     * @param flushtype FLUSH_RX, FLUSH_TX or both.
     */
    void flushHeld(int16_t flushtype);

    static err_t onConnected(void *arg, struct tcp_pcb *tpcb, err_t err);
    static err_t onReceive(void *arg, struct tcp_pcb *tpcb, struct pbuf *p, err_t err);
    static void onError(void *arg, err_t err);
    static err_t onSent(void *arg, struct tcp_pcb *tpcb, u16_t len);
    static void onDnsFound(const char *name, const ip_addr_t *ipaddr, void *arg);
};

#endif

#endif
