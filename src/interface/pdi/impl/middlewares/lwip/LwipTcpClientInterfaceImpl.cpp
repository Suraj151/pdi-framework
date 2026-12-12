/******************************* lwIP TCP Client *******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 11th Dec 2026
******************************************************************************/

#include "LwipTcpClientInterfaceImpl.h"

#if defined(ENABLE_NETWORK_SERVICE) && defined(PDI_NET_STACK_LWIP)

#include <interface/pdi.h>
#include <interface/pdi/impl/modules/netif/lwip/LwipPendingQueue.h>

/**
 * @brief Starts unconnected.
 */
LwipTcpClientInterfaceImpl::LwipTcpClientInterfaceImpl() :
    m_pcb(nullptr),
    m_isConnected(false),
    m_received(false),
    m_readShut(false),
    m_writeShut(false),
    m_peerEnded(false),
    m_failed(false),
    m_rxBuf(nullptr),
    m_rxBufOffset(0),
    m_timeout(3000),
    m_unacked(0),
    m_dns{IP4_ADDRESS_NONE, false, false} {}

/**
 * @brief Takes over a connection a listener accepted, its callbacks set and the
 *        data it was refused while it waited handed on.
 * @param pcb The accepted connection.
 */
LwipTcpClientInterfaceImpl::LwipTcpClientInterfaceImpl(struct tcp_pcb *pcb) :
    m_pcb(pcb),
    m_isConnected(true),
    m_received(false),
    m_readShut(false),
    m_writeShut(false),
    m_peerEnded(false),
    m_failed(false),
    m_rxBuf(nullptr),
    m_rxBufOffset(0),
    m_timeout(3000),
    m_unacked(0),
    m_dns{IP4_ADDRESS_NONE, false, false} {

    if (m_pcb) {
        lwip_lock_t lock;
        pdi_lwip_lock(lock);
        tcp_arg(m_pcb, this);
        tcp_err(m_pcb, &LwipTcpClientInterfaceImpl::onError);
        tcp_recv(m_pcb, &LwipTcpClientInterfaceImpl::onReceive);
        tcp_sent(m_pcb, &LwipTcpClientInterfaceImpl::onSent);
        LwipPendingQueue::handOver(m_pcb);
        pdi_lwip_unlock(lock);

        setNoDelay(true);
    }
}

/**
 * @brief Closes the connection.
 */
LwipTcpClientInterfaceImpl::~LwipTcpClientInterfaceImpl() {
    close();
}

/**
 * The stack's lookup answered; a late answer lands in this client's own record.
 */
void LwipTcpClientInterfaceImpl::onDnsFound(const char *name, const ip_addr_t *ipaddr, void *arg) {
    LwipTcpClientInterfaceImpl *self = static_cast<LwipTcpClientInterfaceImpl *>(arg);
    if (nullptr == self) return;
    if (nullptr != ipaddr) {
        self->m_dns.addr = *ipaddr;
        self->m_dns.found = true;
    }
    self->m_dns.in_flight = false;
}

/**
 * @brief Resolves a host name with the stack's asynchronous lookup, polled with yields; a
 * lookup still pending from an earlier call is waited out before a new one starts.
 *
 * @param host The name.
 * @param out Set to the address.
 * @param wait_ms How long to wait.
 * @return PDI_OK, or an error.
 */
pdi_err_t LwipTcpClientInterfaceImpl::resolve(const char *host, ip_addr_t &out, uint32_t wait_ms) {

    if (m_dns.in_flight) {
        return PDI_ERR_STATE;
    }

    m_dns.in_flight = true;
    m_dns.found = false;

    lwip_lock_t lock;
    pdi_lwip_lock(lock);
    err_t err = dns_gethostbyname(host, &out, &LwipTcpClientInterfaceImpl::onDnsFound, this);
    pdi_lwip_unlock(lock);

    if (ERR_OK == err) {
        m_dns.in_flight = false;
        return PDI_OK;
    }
    if (ERR_INPROGRESS != err) {
        m_dns.in_flight = false;
        return PDI_ERR_FROM_LWIP(err);
    }

    uint32_t now = __i_dvc_ctrl.millis_now();
    while (m_dns.in_flight && (__i_dvc_ctrl.millis_now() - now) < wait_ms) {
        __i_dvc_ctrl.yield();
    }

    if (m_dns.in_flight || !m_dns.found) {
        return NET_ERROR_DNS_FAILED;
    }
    out = m_dns.addr;
    return PDI_OK;
}

/**
 * Connects to a remote server, waiting up to the timeout for it to answer. A
 * timeout of 0 waits only for the name lookup, up to TCP_CONNECT_LOOKUP_WAIT_MS,
 * then starts the connect and returns PDI_ERR_AGAIN while it is in progress;
 * connected() reports when it is up.
 */
int16_t LwipTcpClientInterfaceImpl::connect(const uint8_t *host, uint16_t port) {

    close();
    m_readShut = false;
    m_writeShut = false;
    m_peerEnded = false;
    m_failed = false;

    uint32_t now = __i_dvc_ctrl.millis_now();
    const char *hostname = reinterpret_cast<const char *>(host);
    ip_addr_t serverIp;

    if (!ipaddr_aton(hostname, &serverIp)) {
        uint32_t lookupwait = (0 == m_timeout) ? TCP_CONNECT_LOOKUP_WAIT_MS : m_timeout;
        pdi_err_t found = resolve(hostname, serverIp, lookupwait);
        if (PDI_OK != found) {
            return found;
        }
    }

    lwip_lock_t lock;
    pdi_lwip_lock(lock);

    m_pcb = tcp_new();
    if (!m_pcb) {
        pdi_lwip_unlock(lock);
        return PDI_ERR_NO_MEM;
    }

    tcp_arg(m_pcb, this);
    tcp_err(m_pcb, &LwipTcpClientInterfaceImpl::onError);
    tcp_sent(m_pcb, &LwipTcpClientInterfaceImpl::onSent);

    err_t err = tcp_connect(m_pcb, &serverIp, port, &LwipTcpClientInterfaceImpl::onConnected);
    pdi_lwip_unlock(lock);

    if (err != ERR_OK) {
        close();
        return PDI_ERR_FROM_LWIP(err);
    }
    setNoDelay(true);

    while (!connected() && (__i_dvc_ctrl.millis_now() - now) < m_timeout) {
        __i_dvc_ctrl.yield();
    }

    if (!connected()) {
        if (0 == m_timeout && nullptr != m_pcb) {
            return PDI_ERR_AGAIN;
        }
        close();
        return PDI_ERR_TIMEOUT;
    }

    return 0;
}

/**
 * Closes one side of the connection: the write side sends the end to the peer and
 * keeps reading, the read side stops handing data on, both closes it. Once the
 * peer has ended too, closing the write side releases the connection at once.
 */
pdi_err_t LwipTcpClientInterfaceImpl::shutdown(io_shut_t how) {

    if (IO_SHUT_READ != how && IO_SHUT_WRITE != how && IO_SHUT_BOTH != how) {
        return PDI_ERR_INVALID_ARG;
    }
    if ((!m_isConnected && !m_peerEnded) || !m_pcb) {
        return NET_ERROR_NOT_CONNECTED;
    }
    if (IO_SHUT_READ == how) {
        m_readShut = true;
        return PDI_OK;
    }
    if (IO_SHUT_BOTH == how || m_peerEnded) {
        m_writeShut = (IO_SHUT_WRITE == how);
        disconnect();
        return PDI_OK;
    }

    lwip_lock_t lock;
    pdi_lwip_lock(lock);
    err_t err = m_pcb ? tcp_shutdown(m_pcb, 0, 1) : ERR_CLSD;
    pdi_lwip_unlock(lock);
    if (ERR_OK != err) {
        return PDI_ERR_FROM_LWIP(err);
    }
    m_writeShut = true;
    return PDI_OK;
}

/**
 * Drops the connection under the lwIP lock.
 */
int16_t LwipTcpClientInterfaceImpl::disconnect() {

    lwip_lock_t lock;
    pdi_lwip_lock(lock);
    releasePcb();
    pdi_lwip_unlock(lock);
    return 0;
}

/**
 * @brief Drops our reference inside the chain guard so a callback cannot reach the
 *        pcb once it is being released, then releases it; the caller holds the lwIP lock.
 */
void LwipTcpClientInterfaceImpl::releasePcb() {

    struct tcp_pcb *pcb = nullptr;

    LWIP_CHAIN_GUARD_BEGIN
    pcb = m_pcb;
    m_pcb = nullptr;
    m_isConnected = false;
    LWIP_CHAIN_GUARD_END

    if (pcb) {
        tcp_arg(pcb, NULL);
        tcp_sent(pcb, NULL);
        tcp_recv(pcb, NULL);
        tcp_err(pcb, NULL);
        err_t err = tcp_close(pcb);
        if (err != ERR_OK) {
            tcp_abort(pcb);
        }
    }
}

/**
 * Drops the connection and everything it still held.
 */
int16_t LwipTcpClientInterfaceImpl::close() {
    int16_t res = disconnect();
    flush(FLUSH_ALL);
    return res;
}

/**
 * Whether the peer has sent anything since the connection began.
 */
bool LwipTcpClientInterfaceImpl::hasReceived() {
    lwip_lock_t lock;
    pdi_lwip_lock(lock);
    bool refused = (nullptr != m_pcb && nullptr != m_pcb->refused_data);
    pdi_lwip_unlock(lock);
    return m_received || refused;
}

/**
 * Whether the connection is up and the peer has not ended its sending.
 */
int8_t LwipTcpClientInterfaceImpl::connected() {
    return m_isConnected ? 1 : 0;
}

/**
 * What the connection is ready for now: readable with data or at the peer's end,
 * writable while the write side is open and has room, hung up only once both
 * directions are closed or reset.
 */
io_ready_t LwipTcpClientInterfaceImpl::poll(io_ready_t events) {

    bool alive = (nullptr != m_pcb);
    bool usable = alive && (m_isConnected || m_peerEnded);
    io_ready_t ready = 0;
    if ((events & IO_READY_READ) && (available() > 0 || m_peerEnded || m_readShut || !alive)) {
        ready |= IO_READY_READ;
    }
    if ((events & IO_READY_WRITE) && usable && !m_writeShut && availableforwrite(1)) {
        ready |= IO_READY_WRITE;
    }
    if (!alive) {
        ready |= IO_READY_HANGUP;
    }
    if (m_failed) {
        ready |= (IO_READY_HANGUP | IO_READY_ERROR);
    }
    return ready;
}

/**
 * Writes in chunks the stack has room for, waiting for room up to
 * TCP_WRITE_DRAIN_TIMEOUT_MS where the caller may wait; pushes at once when
 * nothing is unacknowledged or the write fills a segment.
 */
int32_t LwipTcpClientInterfaceImpl::write(const uint8_t *c_str, uint32_t size) {

    if (m_writeShut) {
        return NET_ERROR_NOT_CONNECTED;
    }

    if ((!m_isConnected && !m_peerEnded) || !m_pcb) {
        return PDI_ERR_STATE;
    }

    err_t err = ERR_OK;
    int32_t total_sent = 0;
    uint32_t waited = 0;
    bool push = (0 == m_unacked) || (size >= TCP_MSS);

    while (total_sent < (int32_t)size) {

        int32_t remaining = size - total_sent;
        uint16_t avail = 0;

        {
            lwip_lock_t lock;
            pdi_lwip_lock(lock);
            avail = m_pcb ? tcp_sndbuf(m_pcb) : 0;
            pdi_lwip_unlock(lock);
        }

        if (0 == avail || ERR_MEM == err) {

            if (!m_pcb || waited >= TCP_WRITE_DRAIN_TIMEOUT_MS || !__i_dvc_ctrl.canWait()) {
                break;
            }

            if (0 == waited) {
                lwip_lock_t lock;
                pdi_lwip_lock(lock);
                err = m_pcb ? tcp_output(m_pcb) : ERR_CLSD;
                pdi_lwip_unlock(lock);
            } else {
                err = ERR_OK;
            }

            __i_dvc_ctrl.wait(1);
            __i_dvc_ctrl.yield();
            waited++;
            continue;
        }

        int32_t chunk = pdistd::min(remaining, (int32_t)avail);
        uint8_t flags = TCP_WRITE_FLAG_COPY | ((chunk < remaining || !push) ? TCP_WRITE_FLAG_MORE : 0);

        {
            lwip_lock_t lock;
            pdi_lwip_lock(lock);
            err = m_pcb ? tcp_write(m_pcb, c_str + total_sent, chunk, flags) : ERR_CLSD;
            if (ERR_OK == err) {
                m_unacked += (uint32_t)chunk;
            }
            pdi_lwip_unlock(lock);
        }

        if (ERR_MEM == err) {
            continue;
        }

        if (err != ERR_OK) {
            return PDI_ERR_FROM_LWIP(err);
        }

        total_sent += chunk;
        waited = 0;
    }

    if (push) {
        lwip_lock_t lock;
        pdi_lwip_lock(lock);
        if (m_pcb) {
            tcp_output(m_pcb);
        }
        pdi_lwip_unlock(lock);
    }

    __i_dvc_ctrl.yield();

    return total_sent;
}

/**
 * Writes a read-only string, copied out a block at a time.
 */
int32_t LwipTcpClientInterfaceImpl::write_ro(const char *c_str) {

    uint8_t buff[128] __attribute__ ((aligned(4)));
    uint32_t len = strlen_ro(c_str);
    uint32_t n = 0;
    while (n < len) {
        uint32_t to_write = pdistd::min((uint32_t)sizeof(buff), len - n);
        memcpy_ro(buff, c_str + n, to_write);
        int32_t written = write(buff, to_write);
        if (written <= 0) {
            break;
        }
        n += (uint32_t)written;
    }
    return (int32_t)n;
}

/**
 * @brief Drops the leading bytes of the receive chain, releases each buffer as it empties
 * and opens the window by what was dropped; the caller holds the lwIP lock.
 *
 * @param size The number of bytes to drop.
 */
void LwipTcpClientInterfaceImpl::consumeRxBuffer(uint32_t size) {

    uint32_t consumed = 0;

    while (size > 0) {

        struct pbuf *released = nullptr;
        uint32_t taken = 0;

        LWIP_CHAIN_GUARD_BEGIN
        if (m_rxBuf != nullptr) {

            uint32_t headleft = m_rxBuf->len - m_rxBufOffset;
            taken = size < headleft ? size : headleft;

            if (taken < headleft) {

                m_rxBufOffset += taken;
            } else if (m_rxBuf->next == nullptr) {

                released = m_rxBuf;
                m_rxBuf = nullptr;
                m_rxBufOffset = 0;
            } else {

                released = m_rxBuf;
                m_rxBuf = m_rxBuf->next;
                m_rxBufOffset = 0;
                pbuf_ref(m_rxBuf);
            }
        }
        LWIP_CHAIN_GUARD_END

        if (released != nullptr) {
            pbuf_free(released);
        }

        if (taken == 0 && released == nullptr) {
            break;
        }

        size -= taken;
        consumed += taken;
    }

    if (m_pcb != nullptr && consumed > 0) {
        tcp_recved(m_pcb, consumed);
    }
}

/**
 * Reads what has arrived, up to size bytes; a read side that is shut drops what
 * arrives and reads nothing.
 */
int32_t LwipTcpClientInterfaceImpl::read(uint8_t *buffer, uint32_t size) {

    lwip_lock_t lock;
    pdi_lwip_lock(lock);

    if (m_readShut) {
        uint32_t held = 0;
        LWIP_CHAIN_GUARD_BEGIN
        held = (m_rxBuf != nullptr) ? (m_rxBuf->tot_len - m_rxBufOffset) : 0;
        LWIP_CHAIN_GUARD_END
        if (held > 0) {
            consumeRxBuffer(held);
        }
        pdi_lwip_unlock(lock);
        return 0;
    }

    if (m_rxBuf == nullptr || size == 0) {
        pdi_lwip_unlock(lock);
        return PDI_ERR_STATE;
    }

    memset(buffer, 0, size);

    uint32_t copied = 0;

    while (copied < size) {

        uint32_t headleft = 0;
        const uint8_t *head = nullptr;

        LWIP_CHAIN_GUARD_BEGIN
        if (m_rxBuf != nullptr) {
            headleft = m_rxBuf->len - m_rxBufOffset;
            head = (const uint8_t *)m_rxBuf->payload + m_rxBufOffset;
        }
        LWIP_CHAIN_GUARD_END

        if (headleft == 0) {
            break;
        }

        uint32_t toread = (size - copied) < headleft ? (size - copied) : headleft;
        memcpy(buffer + copied, head, toread);

        consumeRxBuffer(toread);
        copied += toread;
    }

    pdi_lwip_unlock(lock);
    return copied;
}

/**
 * Reads until the delimiter, up to _maxlen bytes, a block of the receive chain at
 * a time, yielding between blocks outside the lwIP lock.
 */
void LwipTcpClientInterfaceImpl::readStringUntil(pdiutil::string &_outstr, char _delimiter, bool _keepdelimiterinstr, const CallBackVoidArgFn &_yield, uint32_t _maxlen) {

    uint32_t len = 0;
    uint32_t cap = (_maxlen > 0) ? _maxlen : IO_READ_SPAN_MAX;

    if (_yield != nullptr) {
        _yield();
    }

    while (1) {

        bool delimiterfound = false;
        bool blockread = false;
        const uint8_t *head = nullptr;
        uint32_t blocklen = 0;

        lwip_lock_t lock;
        pdi_lwip_lock(lock);

        LWIP_CHAIN_GUARD_BEGIN
        if (m_rxBuf != nullptr) {
            head = (const uint8_t *)m_rxBuf->payload + m_rxBufOffset;
            blocklen = m_rxBuf->len - m_rxBufOffset;
        }
        LWIP_CHAIN_GUARD_END

        if (blocklen > 0) {

            if (blocklen > (cap - len)) {
                blocklen = cap - len;
            }

            if (_delimiter != 0) {
                const uint8_t *delimiterat = (const uint8_t *)memchr(head, _delimiter, blocklen);
                if (delimiterat != nullptr) {
                    blocklen = (uint32_t)(delimiterat - head);
                    delimiterfound = true;
                }
            }

            uint32_t before = _outstr.size();
            _outstr.append((const char *)head, blocklen);
            uint32_t stored = _outstr.size() - before;
            delimiterfound = delimiterfound && (stored == blocklen);
            if (delimiterfound && _keepdelimiterinstr) {
                _outstr += _delimiter;
                delimiterfound = (_outstr.size() == before + blocklen + 1);
            }
            consumeRxBuffer(stored + (delimiterfound ? 1 : 0));
            len += stored;
            blockread = (stored == blocklen);
        }

        pdi_lwip_unlock(lock);

        if (!blockread) {
            break;
        }

        if (delimiterfound) {
            break;
        }

        if (len >= cap) {
            break;
        }

        if (_yield != nullptr) {
            _yield();
        }
    }
}

/**
 * The bytes waiting to be read; none once the read side is shut.
 */
int32_t LwipTcpClientInterfaceImpl::available() {
    if (m_readShut) {
        return 0;
    }
    int32_t held = 0;
    LWIP_CHAIN_GUARD_BEGIN
    held = (m_rxBuf != nullptr) ? (int32_t)(m_rxBuf->tot_len - m_rxBufOffset) : 0;
    LWIP_CHAIN_GUARD_END
    return held;
}

/**
 * The connect finished: up, or released on a failure.
 */
err_t LwipTcpClientInterfaceImpl::onConnected(void *arg, struct tcp_pcb *tpcb, err_t err) {
    LwipTcpClientInterfaceImpl *client = static_cast<LwipTcpClientInterfaceImpl *>(arg);

    if (client) {
        if (err == ERR_OK) {
            LWIP_CHAIN_GUARD_BEGIN
            client->m_isConnected = true;
            LWIP_CHAIN_GUARD_END
            tcp_recv(tpcb, &LwipTcpClientInterfaceImpl::onReceive);
        } else {
            client->releasePcb();
            client->flushHeld(FLUSH_ALL);
        }
    }
    return err;
}

/**
 * Data arrived, kept as the port needs it and appended to the receive chain; the
 * window stays closed until the reader consumes it. No data is the peer's end of
 * sending, which releases the connection when our write side ended too.
 */
err_t LwipTcpClientInterfaceImpl::onReceive(void *arg, struct tcp_pcb *tpcb, struct pbuf *p, err_t err) {
    LwipTcpClientInterfaceImpl *client = static_cast<LwipTcpClientInterfaceImpl *>(arg);

    if (client && tpcb) {

        if (!p) {

            if (err == ERR_OK) {
                bool done = false;
                LWIP_CHAIN_GUARD_BEGIN
                client->m_peerEnded = true;
                client->m_isConnected = false;
                done = client->m_writeShut;
                LWIP_CHAIN_GUARD_END
                if (done) {
                    client->releasePcb();
                }
            }
            return err;
        }

        client->m_received = true;
        p = client->keepReceived(p);
        LWIP_CHAIN_GUARD_BEGIN
        if (client->m_rxBuf != nullptr) {

            pbuf_cat(client->m_rxBuf, p);
        } else {

            client->m_rxBuf = p;
            client->m_rxBufOffset = 0;
        }
        LWIP_CHAIN_GUARD_END
    }

    return ERR_OK;
}

/**
 * The connection failed or was reset: the stack has already freed the pcb, so only
 * our reference is dropped, never a tcp call on it.
 */
void LwipTcpClientInterfaceImpl::onError(void *arg, err_t err) {
    LwipTcpClientInterfaceImpl *client = static_cast<LwipTcpClientInterfaceImpl *>(arg);
    if (client) {

        bool haspcb = false;

        LWIP_CHAIN_GUARD_BEGIN
        haspcb = (nullptr != client->m_pcb);
        client->m_pcb = nullptr;
        client->m_isConnected = false;
        client->m_failed = true;
        LWIP_CHAIN_GUARD_END

        if (haspcb) {
            client->flushHeld(FLUSH_ALL);
        }
    }
}

/**
 * The peer acknowledged len bytes.
 */
err_t LwipTcpClientInterfaceImpl::onSent(void *arg, struct tcp_pcb *tpcb, u16_t len) {
    LwipTcpClientInterfaceImpl *client = static_cast<LwipTcpClientInterfaceImpl *>(arg);
    if (client) {
        client->m_unacked = (len >= client->m_unacked) ? 0 : client->m_unacked - len;
    }
    return ERR_OK;
}

/**
 * The local address, 0 when unconnected.
 */
ipaddress_t LwipTcpClientInterfaceImpl::getLocalIp() const {
    lwip_lock_t lock;
    pdi_lwip_lock(lock);
    ipaddress_t v = m_pcb ? ip_2_ip4(&m_pcb->local_ip)->addr : 0;
    pdi_lwip_unlock(lock);
    return v;
}

/**
 * The local port, 0 when unconnected.
 */
uint16_t LwipTcpClientInterfaceImpl::getLocalPort() const {
    lwip_lock_t lock;
    pdi_lwip_lock(lock);
    uint16_t v = m_pcb ? m_pcb->local_port : 0;
    pdi_lwip_unlock(lock);
    return v;
}

/**
 * The remote address, 0 when unconnected.
 */
ipaddress_t LwipTcpClientInterfaceImpl::getRemoteIp() const {
    lwip_lock_t lock;
    pdi_lwip_lock(lock);
    ipaddress_t v = m_pcb ? ip_2_ip4(&m_pcb->remote_ip)->addr : 0;
    pdi_lwip_unlock(lock);
    return v;
}

/**
 * The remote port, 0 when unconnected.
 */
uint16_t LwipTcpClientInterfaceImpl::getRemotePort() const {
    lwip_lock_t lock;
    pdi_lwip_lock(lock);
    uint16_t v = m_pcb ? m_pcb->remote_port : 0;
    pdi_lwip_unlock(lock);
    return v;
}

/**
 * Turns keep-alive on with its idle time, interval and probe count in seconds, or
 * off when any of them is 0.
 */
bool LwipTcpClientInterfaceImpl::setKeepAlive(uint16_t idleTime, uint16_t interval, uint16_t count) {
    lwip_lock_t lock;
    pdi_lwip_lock(lock);
    if (!m_pcb) {
        pdi_lwip_unlock(lock);
        return false;
    }

    if (0 == idleTime || 0 == interval || 0 == count) {
        m_pcb->so_options &= ~SOF_KEEPALIVE;
        pdi_lwip_unlock(lock);
        return true;
    }

    m_pcb->so_options |= SOF_KEEPALIVE;
    m_pcb->keep_idle = idleTime * 1000;
    m_pcb->keep_intvl = interval * 1000;
    m_pcb->keep_cnt = count;
    pdi_lwip_unlock(lock);

    return true;
}

/**
 * Turns Nagle's algorithm off (noDelay) or on.
 */
void LwipTcpClientInterfaceImpl::setNoDelay(bool noDelay) {
    lwip_lock_t lock;
    pdi_lwip_lock(lock);
    if (m_pcb) {
        if (noDelay) {
            tcp_nagle_disable(m_pcb);
        } else {
            tcp_nagle_enable(m_pcb);
        }
    }
    pdi_lwip_unlock(lock);
}

/**
 * How long connect() waits, in milliseconds.
 */
void LwipTcpClientInterfaceImpl::setTimeout(uint32_t timeout) {
    m_timeout = timeout;
}

/**
 * Whether the connection takes size more bytes now, within lwIP's room and
 * TCP_UNACKED_MAX unacknowledged bytes.
 */
bool LwipTcpClientInterfaceImpl::availableforwrite(uint32_t size) {

    err_t err = ERR_OK;

    lwip_lock_t lock;
    pdi_lwip_lock(lock);

    if (m_pcb &&
        (m_pcb->state != ESTABLISHED) &&
        (m_pcb->state != CLOSE_WAIT) &&
        (m_pcb->state != SYN_SENT) &&
        (m_pcb->state != SYN_RCVD)) {

        err = ERR_CONN;
    }

    if (m_pcb && err == ERR_OK) {

        if (nullptr != m_pcb->unsent && 0 == (m_pcb->flags & TF_RTO)) {
            tcp_output(m_pcb);
        }

        uint32_t availablebuff = tcp_sndbuf(m_pcb);
        uint32_t queuelen = tcp_sndqueuelen(m_pcb);

        if ((availablebuff < size) || (queuelen >= TCP_SND_QUEUELEN) || (queuelen > TCP_SNDQUEUELEN_OVERFLOW)) {
            err = ERR_MEM;
        }
    }

    bool open = (nullptr != m_pcb) && (m_isConnected || m_peerEnded) && !m_writeShut;
    bool fits = (0 == m_unacked) || ((m_unacked + size) <= (uint32_t)TCP_UNACKED_MAX);

    pdi_lwip_unlock(lock);

    __i_dvc_ctrl.yield();

    return open && fits && err == ERR_OK;
}

/**
 * Drops what was received and not read, opening the window by it, and pushes out
 * what is queued to send, under the lwIP lock.
 */
void LwipTcpClientInterfaceImpl::flush(int16_t flushtype) {

    lwip_lock_t lock;
    pdi_lwip_lock(lock);
    flushHeld(flushtype);
    pdi_lwip_unlock(lock);
}

/**
 * @brief Drops what was received and not read, opening the window by it, and pushes
 *        out what is queued to send; the caller holds the lwIP lock.
 *
 * @param flushtype FLUSH_RX, FLUSH_TX or both.
 */
void LwipTcpClientInterfaceImpl::flushHeld(int16_t flushtype) {

    struct pbuf *released = nullptr;
    uint32_t pending = 0;

    LWIP_CHAIN_GUARD_BEGIN
    if (IsFlushRx(flushtype) && m_rxBuf) {
        released = m_rxBuf;
        pending = m_rxBuf->tot_len - m_rxBufOffset;
        m_rxBuf = nullptr;
        m_rxBufOffset = 0;
    }
    LWIP_CHAIN_GUARD_END

    if (released != nullptr) {
        if (nullptr != m_pcb && pending > 0) {
            tcp_recved(m_pcb, pending);
        }
        pbuf_free(released);
    }

    if (IsFlushTx(flushtype) && nullptr != m_pcb) {
        tcp_output(m_pcb);
    }

    m_unacked = 0;
}

#endif
