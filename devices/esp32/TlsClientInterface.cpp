/************************* TLS Client Interface *******************************
This file is part of the pdi stack.

This is free software. You can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 7th June 2026
******************************************************************************/
#include "TlsClientInterface.h"
#include "DeviceControlInterface.h"
#include <interface/pdi/impl/modules/netif/lwip/LwipPendingQueue.h>
#include "MbedTLSCertLoader.h"
#include "mbedtls/ssl.h"
#include "mbedtls/x509_crt.h"
#include "mbedtls/pk.h"
#include "mbedtls/entropy.h"
#include "mbedtls/ctr_drbg.h"
#include "mbedtls/error.h"
#include "mbedtls/debug.h"
#include "mbedtls/net_sockets.h" // for MBEDTLS_ERR_NET_* codes
#include "lwip/dns.h"
#include "lwip/netdb.h"
#include <stdlib.h>
#include <string.h>

#define TCP_GUARD_BEGIN \
    bool _pdi_need_lock = !sys_thread_tcpip(LWIP_CORE_LOCK_QUERY_HOLDER); \
    if (_pdi_need_lock) { LOCK_LWIP_TCPIP_CORE; }
#define TCP_GUARD_END \
    if (_pdi_need_lock) { UNLOCK_LWIP_TCPIP_CORE; }
// #define TCP_GUARD_BEGIN
// #define TCP_GUARD_END


struct TlsClientInterface::MbedTLSState {
    mbedtls_ssl_context       ssl;
    mbedtls_ssl_config        conf;
    mbedtls_x509_crt          caChain;
    mbedtls_x509_crt          ownCert;
    mbedtls_pk_context        ownKey;
    mbedtls_entropy_context   entropy;
    mbedtls_ctr_drbg_context  rng;

    bool sslInitDone;
    bool confInitDone;
    bool caLoaded;
    bool ownCertLoaded;
    bool ownKeyLoaded;
    bool handshakeDone;
    bool engineFatal;

    uint8_t peekByte;
    bool    peekValid;

    MbedTLSState();
    ~MbedTLSState();
};

TlsClientInterface::MbedTLSState::MbedTLSState() :
    sslInitDone(false),
    confInitDone(false),
    caLoaded(false),
    ownCertLoaded(false),
    ownKeyLoaded(false),
    handshakeDone(false),
    engineFatal(false),
    peekByte(0),
    peekValid(false)
{
    mbedtls_ssl_init(&ssl);
    mbedtls_ssl_config_init(&conf);
    mbedtls_x509_crt_init(&caChain);
    mbedtls_x509_crt_init(&ownCert);
    mbedtls_pk_init(&ownKey);
    mbedtls_entropy_init(&entropy);
    mbedtls_ctr_drbg_init(&rng);
    sslInitDone = true;
    confInitDone = true;
}

TlsClientInterface::MbedTLSState::~MbedTLSState() {
    if (sslInitDone)  mbedtls_ssl_free(&ssl);
    if (confInitDone) mbedtls_ssl_config_free(&conf);
    mbedtls_x509_crt_free(&caChain);
    mbedtls_x509_crt_free(&ownCert);
    mbedtls_pk_free(&ownKey);
    mbedtls_ctr_drbg_free(&rng);
    mbedtls_entropy_free(&entropy);
}


TlsClientInterface::TlsClientInterface() :
    m_role(ROLE_CLIENT),
    m_pcb(nullptr),
    m_isConnected(false),
    m_received(false),
    m_request(false),
    m_peerClosed(false),
    m_handshakeAt(0),
    m_timeout(3000),
    m_unacked(0),
    m_tls(nullptr),
    m_rxBuf(nullptr),
    m_rxBufOffset(0),
    m_workerHandle(nullptr),
    m_workerRunning(false),
    m_verifyPeer(true),
    m_dns{IPADDR4_INIT(0), false, false}
{}

TlsClientInterface::TlsClientInterface(struct tcp_pcb* pcb) :
    m_role(ROLE_SERVER),
    m_pcb(pcb),
    m_isConnected(true),
    m_received(false),
    m_request(false),
    m_peerClosed(false),
    m_handshakeAt(0),
    m_timeout(3000),
    m_unacked(0),
    m_tls(nullptr),
    m_rxBuf(nullptr),
    m_rxBufOffset(0),
    m_workerHandle(nullptr),
    m_workerRunning(false),
    m_verifyPeer(true),
    m_dns{IPADDR4_INIT(0), false, false}
{
    if (m_pcb) {
        TCP_GUARD_BEGIN
        tcp_arg(m_pcb, this);
        tcp_err(m_pcb, &TlsClientInterface::onError);
        tcp_recv(m_pcb, &TlsClientInterface::onReceive);
        tcp_sent(m_pcb, &TlsClientInterface::onSent);
        LwipPendingQueue::handOver(m_pcb);
        TCP_GUARD_END
        setNoDelay(true);
    }
}

int16_t TlsClientInterface::tlsReset(int16_t rc) {
    pdiutil::safe_delete(m_tls);
    return rc;
}

TlsClientInterface::~TlsClientInterface() {
    close();
    pdiutil::safe_delete(m_tls);
    if (m_rxBuf != nullptr) {
        pbuf_free(m_rxBuf);
        m_rxBuf = nullptr;
        m_rxBufOffset = 0;
    }
}

uint32_t TlsClientInterface::rxAvailable() const {
    return m_rxBuf != nullptr ? (uint32_t)(m_rxBuf->tot_len - m_rxBufOffset) : 0;
}

void TlsClientInterface::consumeRxQueue(uint32_t size) {

    while (size > 0 && m_rxBuf != nullptr) {

        uint32_t headleft = m_rxBuf->len - m_rxBufOffset;
        uint32_t taken = size < headleft ? size : headleft;

        if (taken < headleft) {

            m_rxBufOffset += taken;
        } else {

            struct pbuf *released = m_rxBuf;
            m_rxBuf = m_rxBuf->next;
            m_rxBufOffset = 0;
            if (m_rxBuf != nullptr) {
                pbuf_ref(m_rxBuf);
            }
            pbuf_free(released);
        }

        size -= taken;
    }
}


bool TlsClientInterface::beginServer(const char* certPath, const char* keyPath, const char* clientCaPath) {
    if (m_role != ROLE_SERVER || !certPath || !keyPath) {
        SysLogE("TLS beginServer: bad args\n");
        return false;
    }

    pdiutil::safe_delete(m_tls);
    m_tls = pdiutil::safe_new<MbedTLSState>();
    if (!m_tls) {
        SysLogE("TLS beginServer: OOM\n");
        return false;
    }

    int rc = mbedtls_ctr_drbg_seed(&m_tls->rng, mbedtls_entropy_func, &m_tls->entropy, nullptr, 0);
    if (rc != 0) {
        SysLogE("TLS beginServer: ctr_drbg_seed=%d\n", rc);
        tlsReset(0);
        return false;
    }

    if (!TlsCryptoLoader::loadCertChain(certPath, &m_tls->ownCert)) {
        SysLogE("TLS beginServer: loadCertChain failed: %s\n", certPath);
        tlsReset(0);
        return false;
    }
    m_tls->ownCertLoaded = true;

    if (!TlsCryptoLoader::loadPrivateKey(keyPath, &m_tls->ownKey, &m_tls->rng)) {
        SysLogE("TLS beginServer: loadPrivateKey failed: %s\n", keyPath);
        tlsReset(0);
        return false;
    }
    m_tls->ownKeyLoaded = true;

    rc = mbedtls_ssl_config_defaults(&m_tls->conf,
        MBEDTLS_SSL_IS_SERVER,
        MBEDTLS_SSL_TRANSPORT_STREAM,
        MBEDTLS_SSL_PRESET_DEFAULT);
    if (rc != 0) {
        SysLogE("TLS beginServer: config_defaults=%d\n", rc);
        tlsReset(0);
        return false;
    }

    mbedtls_ssl_conf_rng(&m_tls->conf, mbedtls_ctr_drbg_random, &m_tls->rng);

    if (clientCaPath && clientCaPath[0]) {
        if (!TlsCryptoLoader::loadTrustAnchors(clientCaPath, &m_tls->caChain)) {
            SysLogE("TLS beginServer: loadTrustAnchors failed: %s\n", clientCaPath);
            tlsReset(0);
            return false;
        }
        m_tls->caLoaded = true;
        mbedtls_ssl_conf_ca_chain(&m_tls->conf, &m_tls->caChain, nullptr);
        mbedtls_ssl_conf_authmode(&m_tls->conf, MBEDTLS_SSL_VERIFY_REQUIRED);
    } else {
        mbedtls_ssl_conf_authmode(&m_tls->conf, MBEDTLS_SSL_VERIFY_NONE);
    }

    rc = mbedtls_ssl_conf_own_cert(&m_tls->conf, &m_tls->ownCert, &m_tls->ownKey);
    if (rc != 0) {
        SysLogE("TLS beginServer: conf_own_cert=%d\n", rc);
        tlsReset(0);
        return false;
    }

    rc = mbedtls_ssl_setup(&m_tls->ssl, &m_tls->conf);
    if (rc != 0) {
        SysLogE("TLS beginServer: ssl_setup=%d\n", rc);
        tlsReset(0);
        return false;
    }

    mbedtls_ssl_set_bio(&m_tls->ssl, this,
        &TlsClientInterface::bioSend,
        &TlsClientInterface::bioRecv,
        nullptr);

    if (!startTlsWorker()) {
        SysLogE("TLS beginServer: startTlsWorker failed\n");
        tlsReset(0);
        return false;
    }

    LogI("TLS beginServer: ready\n");
    return true;
}


void TlsClientInterface::workerThunk(void* arg) {

    TlsClientInterface* self = static_cast<TlsClientInterface*>(arg);
    while (self && self->m_workerRunning) {
        self->serviceTls();
        vTaskDelay(pdMS_TO_TICKS(TLS_TASK_POLL_MS));
    }
    if (self) {
        self->m_workerHandle = nullptr;
    }
    vTaskDelete(NULL);
}

bool TlsClientInterface::startTlsWorker() {

    if (m_workerRunning) return true;

    m_workerRunning = true;
    BaseType_t ok = xTaskCreatePinnedToCore(
        &TlsClientInterface::workerThunk,
        "pdi_tls",
        TLS_TASK_STACK_SIZE / sizeof(StackType_t),
        this,
        tskIDLE_PRIORITY + 1,
        &m_workerHandle,
        tskNO_AFFINITY);

    if (ok != pdPASS) {
        m_workerRunning = false;
        m_workerHandle = nullptr;
        return false;
    }
    return true;
}

void TlsClientInterface::stopTlsWorker() {

    if (!m_workerRunning) return;
    m_workerRunning = false;

    uint32_t waited = 0;

    while (m_workerHandle != nullptr && waited < 800) {
        vTaskDelay(pdMS_TO_TICKS(5));
        waited += 5;
    }

    if (m_workerHandle != nullptr) {
        // cutting the worker short here abandons any lock it holds for a storage
        // write, so it is left to clear its own handle as it leaves
        // vTaskDelete(m_workerHandle);
        SysLogW("TLS stopTlsWorker: worker still running after %u ms\n", waited);
    }
}


bool TlsClientInterface::setCertificateAuthorityPath(const char* path) {
    m_caPath = path ? path : "";
    return !m_caPath.empty();
}

bool TlsClientInterface::setClientCertificatePath(const char* path) {
    m_certPath = path ? path : "";
    return !m_certPath.empty();
}

bool TlsClientInterface::setClientPrivateKeyPath(const char* path) {
    m_keyPath = path ? path : "";
    return !m_keyPath.empty();
}

void TlsClientInterface::setSNIHostname(const char* hostname) {
    m_sniHostname = hostname ? hostname : "";
}

void TlsClientInterface::setVerifyPeer(bool verify) {
    m_verifyPeer = verify;
}

void TlsClientInterface::setTimeout(uint32_t timeout) {
    m_timeout = timeout;
}


int16_t TlsClientInterface::connect(const uint8_t* host, uint16_t port) {
    if (m_role != ROLE_CLIENT || !host) return PDI_ERR_INVALID_ARG;
    if (m_verifyPeer && m_caPath.empty()) {
        SysLogE("TLS connect: verify-peer is on but no CA path set\n");
        return PDI_ERR_INVALID_ARG;
    }

    close();

    uint32_t start = __i_dvc_ctrl.millis_now();
    const char* hostname = reinterpret_cast<const char*>(host);
    ip_addr_t serverIp;

    if (!ipaddr_aton(hostname, &serverIp)) {
        struct addrinfo *res = nullptr;
        struct addrinfo hints;
        memset(&hints, 0, sizeof(hints));
        hints.ai_family = AF_INET;

        int gerr = lwip_getaddrinfo(hostname, "0", &hints, &res);
        if (gerr == 0 && res) {
            if (res->ai_family == AF_INET6) {
                lwip_freeaddrinfo(res);
                return NET_ERROR_DNS_FAILED;
            }
            serverIp.type = IPADDR_TYPE_V4;
            serverIp.u_addr.ip4.addr = ((struct sockaddr_in*)res->ai_addr)->sin_addr.s_addr;
            lwip_freeaddrinfo(res);
        } else {
            if (res) lwip_freeaddrinfo(res);
            SysLogE("TLS connect: DNS resolution failed for %s\n", hostname);
            return NET_ERROR_DNS_FAILED;
        }
    }

    pdiutil::safe_delete(m_tls);
    m_tls = pdiutil::safe_new<MbedTLSState>();
    if (!m_tls) {
        SysLogE("TLS connect: OOM\n");
        return PDI_ERR_NO_MEM;
    }

    int rc = mbedtls_ctr_drbg_seed(&m_tls->rng, mbedtls_entropy_func, &m_tls->entropy, nullptr, 0);
    if (rc != 0) {
        SysLogE("TLS connect: ctr_drbg_seed=%d\n", rc);
        return tlsReset(NET_ERROR_TLS_HANDSHAKE_FAILED);
    }

    if (m_verifyPeer && !m_caPath.empty()) {
        if (!TlsCryptoLoader::loadTrustAnchors(m_caPath.c_str(), &m_tls->caChain)) {
            SysLogE("TLS connect: loadTrustAnchors failed: %s\n", m_caPath.c_str());
            return tlsReset(NET_ERROR_TLS_HANDSHAKE_FAILED);
        }
        m_tls->caLoaded = true;
    }

    rc = mbedtls_ssl_config_defaults(&m_tls->conf,
        MBEDTLS_SSL_IS_CLIENT,
        MBEDTLS_SSL_TRANSPORT_STREAM,
        MBEDTLS_SSL_PRESET_DEFAULT);
    if (rc != 0) {
        SysLogE("TLS connect: config_defaults=%d\n", rc);
        return tlsReset(NET_ERROR_TLS_HANDSHAKE_FAILED);
    }

    mbedtls_ssl_conf_rng(&m_tls->conf, mbedtls_ctr_drbg_random, &m_tls->rng);

    if (m_verifyPeer) {
        mbedtls_ssl_conf_authmode(&m_tls->conf, MBEDTLS_SSL_VERIFY_REQUIRED);
        if (m_tls->caLoaded) {
            mbedtls_ssl_conf_ca_chain(&m_tls->conf, &m_tls->caChain, nullptr);
        }
    } else {
        mbedtls_ssl_conf_authmode(&m_tls->conf, MBEDTLS_SSL_VERIFY_NONE);
    }

    if (!m_certPath.empty() && !m_keyPath.empty()) {
        if (!TlsCryptoLoader::loadCertChain(m_certPath.c_str(), &m_tls->ownCert)) {
            SysLogE("TLS connect: loadCertChain failed: %s\n", m_certPath.c_str());
            return tlsReset(NET_ERROR_TLS_HANDSHAKE_FAILED);
        }
        m_tls->ownCertLoaded = true;
        if (!TlsCryptoLoader::loadPrivateKey(m_keyPath.c_str(), &m_tls->ownKey, &m_tls->rng)) {
            SysLogE("TLS connect: loadPrivateKey failed: %s\n", m_keyPath.c_str());
            return tlsReset(NET_ERROR_TLS_HANDSHAKE_FAILED);
        }
        m_tls->ownKeyLoaded = true;
        rc = mbedtls_ssl_conf_own_cert(&m_tls->conf, &m_tls->ownCert, &m_tls->ownKey);
        if (rc != 0) {
            SysLogE("TLS connect: conf_own_cert=%d\n", rc);
            return tlsReset(NET_ERROR_TLS_HANDSHAKE_FAILED);
        }
    }

    rc = mbedtls_ssl_setup(&m_tls->ssl, &m_tls->conf);
    if (rc != 0) {
        SysLogE("TLS connect: ssl_setup=%d\n", rc);
        return tlsReset(NET_ERROR_TLS_HANDSHAKE_FAILED);
    }

    const char* sni = m_sniHostname.empty() ? hostname : m_sniHostname.c_str();
    rc = mbedtls_ssl_set_hostname(&m_tls->ssl, sni);
    if (rc != 0) {
        SysLogE("TLS connect: set_hostname=%d\n", rc);
        return tlsReset(NET_ERROR_TLS_HANDSHAKE_FAILED);
    }

    mbedtls_ssl_set_bio(&m_tls->ssl, this,
        &TlsClientInterface::bioSend,
        &TlsClientInterface::bioRecv,
        nullptr);

    TCP_GUARD_BEGIN
    m_pcb = tcp_new();
    if (!m_pcb) {
        TCP_GUARD_END
        return tlsReset(PDI_ERR_NO_MEM);
    }
    tcp_arg(m_pcb, this);
    tcp_err(m_pcb, &TlsClientInterface::onError);
    tcp_recv(m_pcb, &TlsClientInterface::onReceive);
    tcp_sent(m_pcb, &TlsClientInterface::onSent);
    err_t terr = tcp_connect(m_pcb, &serverIp, port, &TlsClientInterface::onConnected);
    TCP_GUARD_END
    if (terr != ERR_OK) {
        close();
        return PDI_ERR_FROM_LWIP(terr);
    }
    setNoDelay(true);

    if (!startTlsWorker()) {
        close();
        return NET_ERROR_TLS_HANDSHAKE_FAILED;
    }

    while (!connected() && (__i_dvc_ctrl.millis_now() - start) < m_timeout) {
        __i_dvc_ctrl.wait(1);
    }

    if (!connected()) {
        uint32_t elapsed = __i_dvc_ctrl.millis_now() - start;
        SysLogE("TLS connect: timeout after %u ms (tcp.connected=%d rxQ=%u)\n",
            (unsigned)elapsed, (int)m_isConnected, (unsigned)rxAvailable());
        close();
        return PDI_ERR_TIMEOUT;
    }

    return 0;
}

int16_t TlsClientInterface::disconnect() {
    return close();
}

int16_t TlsClientInterface::close() {

    stopTlsWorker();

    if (m_tls && m_tls->handshakeDone && !m_tls->engineFatal) {
        mbedtls_ssl_close_notify(&m_tls->ssl);
    }

    // the close notify has to reach the peer while the pcb is still alive, so
    // the buffers are released first and the pcb only after
    TCP_GUARD_BEGIN
    if (m_rxBuf != nullptr) {

        uint32_t pending = m_rxBuf->tot_len - m_rxBufOffset;
        if (m_pcb && pending > 0) {
            tcp_recved(m_pcb, pending);
        }

        pbuf_free(m_rxBuf);
        m_rxBuf = nullptr;
        m_rxBufOffset = 0;
    }

    struct tcp_pcb* _p = m_pcb;
    m_pcb = nullptr;
    if (_p) {
        tcp_arg(_p, nullptr);
        tcp_err(_p, nullptr);
        tcp_recv(_p, nullptr);
        tcp_sent(_p, nullptr);
        tcp_close(_p);
    }
    TCP_GUARD_END

    m_isConnected = false;

    pdiutil::safe_delete(m_tls);
    return 0;
}

/**
 * @brief Whether the peer has sent anything since the connection began.
 */
bool TlsClientInterface::hasReceived() {
    bool refused = false;
    TCP_GUARD_BEGIN
    refused = (nullptr != m_pcb && nullptr != m_pcb->refused_data);
    TCP_GUARD_END
    if (m_tls && m_tls->handshakeDone) {
        return m_request || refused ||
               (__i_dvc_ctrl.millis_now() - m_handshakeAt) <= TLS_REQUEST_WAIT_AFTER_HANDSHAKE_MS;
    }
    return m_received || refused;
}

int8_t TlsClientInterface::connected() {
    if (!m_isConnected || !m_tls || m_tls->engineFatal) return 0;
    if (m_role == ROLE_SERVER) return (m_peerClosed && available() <= 0) ? 0 : 1;
    return m_tls->handshakeDone ? 1 : 0;
}


int TlsClientInterface::bioSend(void* ctx, const unsigned char* buf, size_t len) {

    TlsClientInterface* self = static_cast<TlsClientInterface*>(ctx);
    if (!self) return MBEDTLS_ERR_SSL_CONN_EOF;

    TCP_GUARD_BEGIN
    if (!self->m_pcb || !self->m_isConnected) {
        TCP_GUARD_END
        return MBEDTLS_ERR_SSL_CONN_EOF;
    }
    uint16_t sndbuf = tcp_sndbuf(self->m_pcb);
    if (sndbuf == 0) {
        TCP_GUARD_END
        return MBEDTLS_ERR_SSL_WANT_WRITE;
    }

    uint16_t toSend = (len < sndbuf) ? (uint16_t)len : sndbuf;
    bool push = (0 == self->m_unacked) || (toSend >= TCP_MSS);
    err_t err = tcp_write(self->m_pcb, buf, toSend, TCP_WRITE_FLAG_COPY | (push ? 0 : TCP_WRITE_FLAG_MORE));
    if (err == ERR_OK) {
        self->m_unacked += toSend;
        if (push) tcp_output(self->m_pcb);
        TCP_GUARD_END
        return (int)toSend;
    }
    TCP_GUARD_END

    if (err == ERR_MEM) return MBEDTLS_ERR_SSL_WANT_WRITE;
    return MBEDTLS_ERR_NET_SEND_FAILED;
}

int TlsClientInterface::bioRecv(void* ctx, unsigned char* buf, size_t len) {

    TlsClientInterface* self = static_cast<TlsClientInterface*>(ctx);
    if (!self) return MBEDTLS_ERR_SSL_CONN_EOF;

    TCP_GUARD_BEGIN
    uint32_t headleft = self->m_rxBuf != nullptr ? (self->m_rxBuf->len - self->m_rxBufOffset) : 0;

    if (headleft == 0) {
        TCP_GUARD_END
        if (!self->m_isConnected) return MBEDTLS_ERR_SSL_CONN_EOF;
        return MBEDTLS_ERR_SSL_WANT_READ;
    }

    const uint8_t *head = (const uint8_t*)self->m_rxBuf->payload + self->m_rxBufOffset;

    // a handshake stage alert is not encrypted, so the level and description
    // can be read straight off the record and named in the log
    if (headleft >= 7 && head[0] == 0x15) {
        LogE("TLS alert from peer: level=%u desc=%u\n",
            (unsigned)head[5], (unsigned)head[6]);
    }

    // one buffer of the chain is handed over per call, mbedtls asks again until
    // it has the whole record
    uint32_t chunk = (headleft < len) ? headleft : (uint32_t)len;
    memcpy(buf, head, chunk);

    self->consumeRxQueue(chunk);

    if (self->m_pcb) {
        tcp_recved(self->m_pcb, chunk);
    }
    TCP_GUARD_END
    return (int)chunk;
}


int32_t TlsClientInterface::write(const uint8_t* data, uint32_t size) {

    if (!data || size == 0) return 0;
    if (!m_tls || !m_pcb || m_tls->engineFatal) return 0;
    if (!m_tls->handshakeDone) return 0;

    uint32_t written = 0;
    uint32_t waited = 0;
    while (written < size) {
        int rc = mbedtls_ssl_write(&m_tls->ssl, data + written, size - written);
        if (rc > 0) {
            written += rc;
            waited = 0;
            continue;
        }
        if (rc == MBEDTLS_ERR_SSL_WANT_READ || rc == MBEDTLS_ERR_SSL_WANT_WRITE) {
            if (!m_pcb || !m_isConnected || waited >= TCP_WRITE_DRAIN_TIMEOUT_MS) {
                break;
            }
            __i_dvc_ctrl.wait(1);
            waited++;
            continue;
        }
        SysLogE("TLS write: ssl_write=%d\n", rc);
        m_tls->engineFatal = true;
        break;
    }
    return (int32_t)written;
}

int32_t TlsClientInterface::write_ro(const char* c_str) {
    return c_str ? write(reinterpret_cast<const uint8_t*>(c_str), strlen(c_str)) : 0;
}

int32_t TlsClientInterface::read(uint8_t* buffer, uint32_t size) {

    if (!buffer || size == 0) return 0;
    if (!m_tls || m_tls->engineFatal) return 0;
    if (!m_tls->handshakeDone) return 0;

    uint32_t total = 0;
    if (m_tls->peekValid) {
        buffer[total++] = m_tls->peekByte;
        m_tls->peekValid = false;
    }
    if (total >= size) return (int32_t)total;

    int rc = mbedtls_ssl_read(&m_tls->ssl, buffer + total, size - total);
    if (rc > 0) return (int32_t)(total + rc);
    if (rc == 0) return (int32_t)total;
    if (rc == MBEDTLS_ERR_SSL_WANT_READ || rc == MBEDTLS_ERR_SSL_WANT_WRITE) return (int32_t)total;
    if (rc == MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY) {
        m_isConnected = false;
        return (int32_t)total;
    }
    SysLogE("TLS read: ssl_read=%d\n", rc);
    m_tls->engineFatal = true;
    m_isConnected = false;
    return (int32_t)total;
}

int32_t TlsClientInterface::available() {

    if (!m_tls || m_tls->engineFatal || !m_tls->handshakeDone) return 0;

    if (m_tls->peekValid) {
        return (int32_t)(1 + mbedtls_ssl_get_bytes_avail(&m_tls->ssl));
    }

    size_t avail = mbedtls_ssl_get_bytes_avail(&m_tls->ssl);
    if (avail > 0) return (int32_t)avail;

    if (rxAvailable() == 0) return 0;

    uint8_t p = 0;
    int rc = mbedtls_ssl_read(&m_tls->ssl, &p, 1);
    if (rc == 1) {
        m_tls->peekByte  = p;
        m_tls->peekValid = true;
        return (int32_t)(1 + mbedtls_ssl_get_bytes_avail(&m_tls->ssl));
    }
    if (rc == 0 || rc == MBEDTLS_ERR_SSL_WANT_READ || rc == MBEDTLS_ERR_SSL_WANT_WRITE) {
        return 0;
    }
    if (rc == MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY) {
        m_isConnected = false;
        return 0;
    }
    SysLogE("TLS available: ssl_read=%d\n", rc);
    m_tls->engineFatal = true;
    m_isConnected = false;
    return 0;
}

ipaddress_t TlsClientInterface::getLocalIp() const {
    TCP_GUARD_BEGIN
    ipaddress_t v = m_pcb ? m_pcb->local_ip.u_addr.ip4.addr : 0;
    TCP_GUARD_END
    return v;
}
uint16_t TlsClientInterface::getLocalPort() const {
    TCP_GUARD_BEGIN
    uint16_t v = m_pcb ? m_pcb->local_port : 0;
    TCP_GUARD_END
    return v;
}
ipaddress_t TlsClientInterface::getRemoteIp() const {
    TCP_GUARD_BEGIN
    ipaddress_t v = m_pcb ? m_pcb->remote_ip.u_addr.ip4.addr : 0;
    TCP_GUARD_END
    return v;
}
uint16_t TlsClientInterface::getRemotePort() const {
    TCP_GUARD_BEGIN
    uint16_t v = m_pcb ? m_pcb->remote_port : 0;
    TCP_GUARD_END
    return v;
}

bool TlsClientInterface::setKeepAlive(uint16_t, uint16_t, uint16_t) {
    return false;
}

void TlsClientInterface::setNoDelay(bool noDelay) {
    TCP_GUARD_BEGIN
    if (m_pcb) {
        if (noDelay) tcp_nagle_disable(m_pcb);
        else         tcp_nagle_enable(m_pcb);
    }
    TCP_GUARD_END
}

bool TlsClientInterface::availableforwrite(uint32_t size) {

    __i_dvc_ctrl.yield();

    TCP_GUARD_BEGIN
    if (!m_pcb || !m_isConnected) {
        TCP_GUARD_END
        return false;
    }

    if (m_pcb->state != ESTABLISHED &&
        m_pcb->state != CLOSE_WAIT &&
        m_pcb->state != SYN_SENT &&
        m_pcb->state != SYN_RCVD) {
        TCP_GUARD_END
        return false;
    }
    if (nullptr != m_pcb->unsent && 0 == (m_pcb->flags & TF_RTO)) {
        tcp_output(m_pcb);
    }

    uint32_t availablebuff = tcp_sndbuf(m_pcb);
    uint32_t queuelen = tcp_sndqueuelen(m_pcb);
    bool fits = (0 == m_unacked) || ((m_unacked + size) <= (uint32_t)TCP_UNACKED_MAX);
    TCP_GUARD_END

    if ((availablebuff < size) ||
        (queuelen >= TCP_SND_QUEUELEN) ||
        (queuelen > TCP_SNDQUEUELEN_OVERFLOW)) {
        __i_dvc_ctrl.yield();
        return false;
    }
    __i_dvc_ctrl.yield();
    return fits;
}

void TlsClientInterface::flush(int16_t flushtype) {
    TCP_GUARD_BEGIN
    if (IsFlushTx(flushtype) && m_pcb) tcp_output(m_pcb);
    m_unacked = 0;
    TCP_GUARD_END
}


err_t TlsClientInterface::onConnected(void* arg, struct tcp_pcb*, err_t err) {
    TlsClientInterface* self = static_cast<TlsClientInterface*>(arg);
    if (!self) return ERR_VAL;
    if (err != ERR_OK) {
        if (self->m_tls) self->m_tls->engineFatal = true;
        return err;
    }
    self->m_isConnected = true;
    return ERR_OK;
}

err_t TlsClientInterface::onReceive(void* arg, struct tcp_pcb*, struct pbuf* p, err_t err) {
    TlsClientInterface* self = static_cast<TlsClientInterface*>(arg);
    if (!self) {
        if (p) pbuf_free(p);
        return ERR_VAL;
    }
    if (err != ERR_OK || !p) {
        if (p) pbuf_free(p);
        if (err != ERR_OK && self->m_tls) self->m_tls->engineFatal = true;
        if (ERR_OK == err && !p) self->m_peerClosed = true;
        return ERR_OK;
    }

    // The data is held in a heap copy so the driver's receive buffer is free at
    // once; the tcp window stays closed until the engine consumes it.
    if (self->m_tls && self->m_tls->handshakeDone) {
        self->m_request = true;
    } else {
        self->m_received = true;
    }
    p = pdiOwnReceived(p);
    TCP_GUARD_BEGIN
    if (self->m_rxBuf != nullptr) {

        pbuf_cat(self->m_rxBuf, p);
    } else {

        self->m_rxBuf = p;
        self->m_rxBufOffset = 0;
    }
    TCP_GUARD_END

    return ERR_OK;
}

void TlsClientInterface::onError(void* arg, err_t /*err*/) {
    TlsClientInterface* self = static_cast<TlsClientInterface*>(arg);
    if (!self) return;
    self->m_pcb = nullptr;
    self->m_isConnected = false;
    if (self->m_tls) self->m_tls->engineFatal = true;
}

err_t TlsClientInterface::onSent(void* arg, struct tcp_pcb*, u16_t len) {
    TlsClientInterface* self = static_cast<TlsClientInterface*>(arg);
    if (!self) return ERR_VAL;
    self->m_unacked = (len >= self->m_unacked) ? 0 : self->m_unacked - len;
    return ERR_OK;
}

void TlsClientInterface::onDnsFound(const char*, const ip_addr_t* ipaddr, void* arg) {
    TlsClientInterface* self = static_cast<TlsClientInterface*>(arg);
    if (!self) return;
    if (ipaddr) {
        self->m_dns.addr = *ipaddr;
        self->m_dns.found = true;
    } else {
        self->m_dns.found = false;
    }
    self->m_dns.in_flight = false;
}


void TlsClientInterface::serviceTls() {

    if (!m_tls || m_tls->engineFatal) return;
    if (!m_pcb || !m_isConnected) return;

    if (!m_tls->handshakeDone) {
        int rc = mbedtls_ssl_handshake(&m_tls->ssl);
        TCP_GUARD_BEGIN
        if (m_pcb && nullptr != m_pcb->unsent) {
            tcp_output(m_pcb);
        }
        TCP_GUARD_END
        if (rc == 0) {
            m_handshakeAt = __i_dvc_ctrl.millis_now();
            m_tls->handshakeDone = true;
        } else if (rc != MBEDTLS_ERR_SSL_WANT_READ && rc != MBEDTLS_ERR_SSL_WANT_WRITE) {
            SysLogE("TLS serviceTls: handshake=%d\n", rc);
            m_tls->engineFatal = true;
        }
    }
}
