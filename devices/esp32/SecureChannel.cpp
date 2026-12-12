/***************************** Secure Channel **********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 12th Dec 2026
******************************************************************************/
#include "SecureChannel.h"
#include "DeviceControlInterface.h"
#include "MbedTLSCertLoader.h"
#include "mbedtls/ssl.h"
#include "mbedtls/x509_crt.h"
#include "mbedtls/pk.h"
#include "mbedtls/entropy.h"
#include "mbedtls/ctr_drbg.h"
#include "mbedtls/error.h"
#include "mbedtls/debug.h"
#include "mbedtls/net_sockets.h" // for MBEDTLS_ERR_NET_* codes

struct SecureChannel::MbedTLSState {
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
    bool peerClosed;

    uint8_t peekByte;
    bool    peekValid;

    MbedTLSState();
    ~MbedTLSState();
};

SecureChannel::MbedTLSState::MbedTLSState() :
    sslInitDone(false),
    confInitDone(false),
    caLoaded(false),
    ownCertLoaded(false),
    ownKeyLoaded(false),
    handshakeDone(false),
    engineFatal(false),
    peerClosed(false),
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

SecureChannel::MbedTLSState::~MbedTLSState() {
    if (sslInitDone)  mbedtls_ssl_free(&ssl);
    if (confInitDone) mbedtls_ssl_config_free(&conf);
    mbedtls_x509_crt_free(&caChain);
    mbedtls_x509_crt_free(&ownCert);
    mbedtls_pk_free(&ownKey);
    mbedtls_ctr_drbg_free(&rng);
    mbedtls_entropy_free(&entropy);
}


/**
 * @brief Starts with no session and no stream; nothing is allocated until configure().
 */
SecureChannel::SecureChannel() :
    m_stream(nullptr),
    m_tls(nullptr),
    m_role(SECURE_ROLE_CLIENT),
    m_started(false),
    m_workerHandle(nullptr),
    m_workerRunning(false)
{}

/**
 * @brief Stops the worker and drops the session.
 */
SecureChannel::~SecureChannel() {
    reset();
}

/**
 * @brief Drops the engine state and passes the error on.
 *
 * @param rc The error.
 * @return rc.
 */
pdi_err_t SecureChannel::tlsReset(pdi_err_t rc) {
    pdiutil::safe_delete(m_tls);
    return rc;
}

/**
 * @brief Takes the role and loads the certificate material, on the caller's context;
 *        nothing the channel does later reads a file.
 *
 * @param config The role, certificate files, peer name and verification.
 * @return PDI_OK, or why the setup failed.
 */
pdi_err_t SecureChannel::configure(const secure_config_t &config) {

    reset();
    m_role = config.m_role;

    if (SECURE_ROLE_CLIENT == m_role && config.m_verify_peer && config.m_ca_path.empty()) {
        SysLogE("TLS connect: verify-peer is on but no CA path set\n");
        return PDI_ERR_INVALID_ARG;
    }
    if (SECURE_ROLE_SERVER == m_role && (config.m_cert_path.empty() || config.m_key_path.empty())) {
        SysLogE("TLS beginServer: bad args\n");
        return PDI_ERR_INVALID_ARG;
    }

    m_tls = pdiutil::safe_new<MbedTLSState>();
    if (!m_tls) {
        SysLogE("TLS configure: OOM\n");
        return PDI_ERR_NO_MEM;
    }

    return (SECURE_ROLE_SERVER == m_role) ? setupServer(config) : setupClient(config);
}

/**
 * @brief Sets the engine up as a client: trust anchors, or no check when verification
 *        is off, an own certificate when one is given, and the peer name.
 *
 * @param config The configuration.
 * @return PDI_OK, or why the setup failed.
 */
pdi_err_t SecureChannel::setupClient(const secure_config_t &config) {

    int rc = mbedtls_ctr_drbg_seed(&m_tls->rng, mbedtls_entropy_func, &m_tls->entropy, nullptr, 0);
    if (rc != 0) {
        SysLogE("TLS connect: ctr_drbg_seed=%d\n", rc);
        return tlsReset(NET_ERROR_TLS_HANDSHAKE_FAILED);
    }

    if (config.m_verify_peer && !config.m_ca_path.empty()) {
        if (!TlsCryptoLoader::loadTrustAnchors(config.m_ca_path.c_str(), &m_tls->caChain)) {
            SysLogE("TLS connect: loadTrustAnchors failed: %s\n", config.m_ca_path.c_str());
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

    if (config.m_verify_peer) {
        mbedtls_ssl_conf_authmode(&m_tls->conf, MBEDTLS_SSL_VERIFY_REQUIRED);
        mbedtls_ssl_conf_verify(&m_tls->conf, &SecureChannel::verifyValidity, nullptr);
        if (m_tls->caLoaded) {
            mbedtls_ssl_conf_ca_chain(&m_tls->conf, &m_tls->caChain, nullptr);
        }
    } else {
        mbedtls_ssl_conf_authmode(&m_tls->conf, MBEDTLS_SSL_VERIFY_NONE);
    }

    if (!config.m_cert_path.empty() && !config.m_key_path.empty()) {
        if (!TlsCryptoLoader::loadCertChain(config.m_cert_path.c_str(), &m_tls->ownCert)) {
            SysLogE("TLS connect: loadCertChain failed: %s\n", config.m_cert_path.c_str());
            return tlsReset(NET_ERROR_TLS_HANDSHAKE_FAILED);
        }
        m_tls->ownCertLoaded = true;
        if (!TlsCryptoLoader::loadPrivateKey(config.m_key_path.c_str(), &m_tls->ownKey, &m_tls->rng)) {
            SysLogE("TLS connect: loadPrivateKey failed: %s\n", config.m_key_path.c_str());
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

    const char* sni = config.m_peer_name.c_str();
    rc = mbedtls_ssl_set_hostname(&m_tls->ssl, sni);
    if (rc != 0) {
        SysLogE("TLS connect: set_hostname=%d\n", rc);
        return tlsReset(NET_ERROR_TLS_HANDSHAKE_FAILED);
    }

    mbedtls_ssl_set_bio(&m_tls->ssl, this,
        &SecureChannel::bioSend,
        &SecureChannel::bioRecv,
        nullptr);

    return PDI_OK;
}

/**
 * @brief Sets the engine up as a server: its certificate chain and key, and the
 *        authority client certificates are checked against when one is given.
 *
 * @param config The configuration.
 * @return PDI_OK, or why the setup failed.
 */
pdi_err_t SecureChannel::setupServer(const secure_config_t &config) {

    int rc = mbedtls_ctr_drbg_seed(&m_tls->rng, mbedtls_entropy_func, &m_tls->entropy, nullptr, 0);
    if (rc != 0) {
        SysLogE("TLS beginServer: ctr_drbg_seed=%d\n", rc);
        return tlsReset(NET_ERROR_TLS_HANDSHAKE_FAILED);
    }

    if (!TlsCryptoLoader::loadCertChain(config.m_cert_path.c_str(), &m_tls->ownCert)) {
        SysLogE("TLS beginServer: loadCertChain failed: %s\n", config.m_cert_path.c_str());
        return tlsReset(NET_ERROR_TLS_HANDSHAKE_FAILED);
    }
    m_tls->ownCertLoaded = true;

    if (!TlsCryptoLoader::loadPrivateKey(config.m_key_path.c_str(), &m_tls->ownKey, &m_tls->rng)) {
        SysLogE("TLS beginServer: loadPrivateKey failed: %s\n", config.m_key_path.c_str());
        return tlsReset(NET_ERROR_TLS_HANDSHAKE_FAILED);
    }
    m_tls->ownKeyLoaded = true;

    rc = mbedtls_ssl_config_defaults(&m_tls->conf,
        MBEDTLS_SSL_IS_SERVER,
        MBEDTLS_SSL_TRANSPORT_STREAM,
        MBEDTLS_SSL_PRESET_DEFAULT);
    if (rc != 0) {
        SysLogE("TLS beginServer: config_defaults=%d\n", rc);
        return tlsReset(NET_ERROR_TLS_HANDSHAKE_FAILED);
    }

    mbedtls_ssl_conf_rng(&m_tls->conf, mbedtls_ctr_drbg_random, &m_tls->rng);

    if (!config.m_ca_path.empty()) {
        if (!TlsCryptoLoader::loadTrustAnchors(config.m_ca_path.c_str(), &m_tls->caChain)) {
            SysLogE("TLS beginServer: loadTrustAnchors failed: %s\n", config.m_ca_path.c_str());
            return tlsReset(NET_ERROR_TLS_HANDSHAKE_FAILED);
        }
        m_tls->caLoaded = true;
        mbedtls_ssl_conf_ca_chain(&m_tls->conf, &m_tls->caChain, nullptr);
        mbedtls_ssl_conf_authmode(&m_tls->conf, MBEDTLS_SSL_VERIFY_REQUIRED);
        mbedtls_ssl_conf_verify(&m_tls->conf, &SecureChannel::verifyValidity, nullptr);
    } else {
        mbedtls_ssl_conf_authmode(&m_tls->conf, MBEDTLS_SSL_VERIFY_NONE);
    }

    rc = mbedtls_ssl_conf_own_cert(&m_tls->conf, &m_tls->ownCert, &m_tls->ownKey);
    if (rc != 0) {
        SysLogE("TLS beginServer: conf_own_cert=%d\n", rc);
        return tlsReset(NET_ERROR_TLS_HANDSHAKE_FAILED);
    }

    rc = mbedtls_ssl_setup(&m_tls->ssl, &m_tls->conf);
    if (rc != 0) {
        SysLogE("TLS beginServer: ssl_setup=%d\n", rc);
        return tlsReset(NET_ERROR_TLS_HANDSHAKE_FAILED);
    }

    mbedtls_ssl_set_bio(&m_tls->ssl, this,
        &SecureChannel::bioSend,
        &SecureChannel::bioRecv,
        nullptr);

    return PDI_OK;
}

/**
 * @brief Sets the stream the channel reads records from and writes them to; it stays
 *        the caller's, and null detaches it.
 *
 * @param stream The stream.
 * @return PDI_OK.
 */
pdi_err_t SecureChannel::attach(iClientInterface *stream) {
    m_stream = stream;
    return PDI_OK;
}

/**
 * @brief Moves the handshake on without waiting: the first call starts the worker
 *        that runs it, then PDI_ERR_AGAIN while it runs, then PDI_OK, or the failure.
 *
 * @return PDI_OK, PDI_ERR_AGAIN or the failure.
 */
pdi_err_t SecureChannel::handshake() {

    if (!m_tls || !m_stream) return PDI_ERR_STATE;
    if (m_tls->engineFatal) return NET_ERROR_TLS_HANDSHAKE_FAILED;
    if (m_tls->handshakeDone) return PDI_OK;

    if (!m_started) {
        if (!startTlsWorker()) {
            SysLogE("TLS handshake: startTlsWorker failed\n");
            m_tls->engineFatal = true;
            return NET_ERROR_TLS_HANDSHAKE_FAILED;
        }
        m_started = true;
    }

    if (m_stream->connected() <= 0 && m_stream->available() <= 0) {
        m_tls->engineFatal = true;
        return NET_ERROR_TLS_HANDSHAKE_FAILED;
    }
    return PDI_ERR_AGAIN;
}

/**
 * @brief Takes plain bytes into the engine, which sends them as records; the count taken,
 * or PDI_ERR_AGAIN when nothing fits now.
 *
 * @param data The bytes.
 * @param len How many.
 * @return The count taken, or PDI_ERR_AGAIN when the engine has no room now.
 */
int32_t SecureChannel::write(const uint8_t *data, uint32_t len) {

    if (!m_tls || !m_tls->handshakeDone) return PDI_ERR_STATE;
    if (m_tls->engineFatal) return NET_ERROR_NOT_CONNECTED;
    if (!data || 0 == len) return 0;

    int rc = mbedtls_ssl_write(&m_tls->ssl, data, len);
    if (rc > 0) return (int32_t)rc;
    if (rc == MBEDTLS_ERR_SSL_WANT_READ || rc == MBEDTLS_ERR_SSL_WANT_WRITE) return PDI_ERR_AGAIN;

    SysLogE("TLS write: ssl_write=%d\n", rc);
    m_tls->engineFatal = true;
    return NET_ERROR_NOT_CONNECTED;
}

/**
 * @brief Gives the plain bytes the engine decrypts; the count, PDI_ERR_AGAIN when none have
 * arrived, 0 once the peer has closed the channel.
 *
 * @param data Where to put them.
 * @param len At most how many.
 * @return The count, PDI_ERR_AGAIN when none have arrived, 0 once the peer has
 *         closed the channel.
 */
int32_t SecureChannel::read(uint8_t *data, uint32_t len) {

    if (!m_tls || !m_tls->handshakeDone) return PDI_ERR_STATE;
    if (!data || 0 == len) return 0;
    if (m_tls->engineFatal && !m_tls->peekValid) return NET_ERROR_NOT_CONNECTED;

    uint32_t total = 0;
    if (m_tls->peekValid) {
        data[total++] = m_tls->peekByte;
        m_tls->peekValid = false;
    }
    if (total >= len) return (int32_t)total;
    if (m_tls->peerClosed) return (int32_t)total;

    int rc = mbedtls_ssl_read(&m_tls->ssl, data + total, len - total);
    if (rc > 0) return (int32_t)(total + rc);
    if (total > 0) return (int32_t)total;
    if (rc == MBEDTLS_ERR_SSL_WANT_READ || rc == MBEDTLS_ERR_SSL_WANT_WRITE) return PDI_ERR_AGAIN;
    if (rc == MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY) answerPeerClose();
    if (rc == 0 || rc == MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY) return 0;

    SysLogE("TLS read: ssl_read=%d\n", rc);
    m_tls->engineFatal = true;
    return NET_ERROR_NOT_CONNECTED;
}

/**
 * @brief The plain bytes ready to read, decrypting a record when none is held yet.
 *
 * @return The count.
 */
uint32_t SecureChannel::pending() {

    if (!m_tls || m_tls->engineFatal || !m_tls->handshakeDone) return 0;

    if (m_tls->peekValid) {
        return (uint32_t)(1 + mbedtls_ssl_get_bytes_avail(&m_tls->ssl));
    }

    size_t avail = mbedtls_ssl_get_bytes_avail(&m_tls->ssl);
    if (avail > 0) return (uint32_t)avail;

    if (m_tls->peerClosed || !m_stream || m_stream->available() <= 0) return 0;

    uint8_t p = 0;
    int rc = mbedtls_ssl_read(&m_tls->ssl, &p, 1);
    if (rc == 1) {
        m_tls->peekByte  = p;
        m_tls->peekValid = true;
        return (uint32_t)(1 + mbedtls_ssl_get_bytes_avail(&m_tls->ssl));
    }
    if (rc == MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY) answerPeerClose();
    if (rc == 0 || rc == MBEDTLS_ERR_SSL_WANT_READ || rc == MBEDTLS_ERR_SSL_WANT_WRITE ||
        rc == MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY) {
        return 0;
    }
    SysLogE("TLS available: ssl_read=%d\n", rc);
    m_tls->engineFatal = true;
    return 0;
}

/**
 * @brief Whether a write of len plain bytes fits the stream now.
 *
 * @param len The plain bytes.
 * @return True when it fits.
 */
bool SecureChannel::writable(uint32_t len) {

    if (!m_tls || m_tls->engineFatal || !m_tls->handshakeDone || !m_stream) return false;
    return m_stream->availableforwrite(len);
}

/**
 * @brief Tells the peer the channel is closing; the stream stays open.
 *
 * @return PDI_OK, or why it could not.
 */
pdi_err_t SecureChannel::closeNotify() {

    if (!m_tls || !m_tls->handshakeDone) return PDI_ERR_STATE;
    if (m_tls->engineFatal) return NET_ERROR_NOT_CONNECTED;
    if (!m_tls->peerClosed) mbedtls_ssl_close_notify(&m_tls->ssl);
    return PDI_OK;
}

/**
 * @brief Marks the channel closed by the peer and answers its close notify
 *        once with this side's own.
 */
void SecureChannel::answerPeerClose() {

    if (m_tls->peerClosed) return;
    m_tls->peerClosed = true;
    mbedtls_ssl_close_notify(&m_tls->ssl);
    if (m_stream) m_stream->flush(FLUSH_TX);
}

/**
 * @brief Stops the worker and drops the session with its configuration.
 */
void SecureChannel::reset() {
    stopTlsWorker();
    pdiutil::safe_delete(m_tls);
    m_started = false;
}

/**
 * @brief The engine's check of each certificate in the chain: marks one whose
 *        validity has not started or has ended by the device clock.
 */
int SecureChannel::verifyValidity(void* ctx, struct mbedtls_x509_crt* crt, int depth, uint32_t* flags) {

    (void)ctx;
    (void)depth;
    time_t now = time(nullptr);
    struct tm utc;
    gmtime_r(&now, &utc);
    auto key = [](int year, int mon, int day, int hour, int min, int sec) -> int64_t {
        return (((((int64_t)year * 13 + mon) * 32 + day) * 24 + hour) * 60 + min) * 60 + sec;
    };
    int64_t at = key(utc.tm_year + 1900, utc.tm_mon + 1, utc.tm_mday, utc.tm_hour, utc.tm_min, utc.tm_sec);
    const mbedtls_x509_time &from = crt->valid_from;
    const mbedtls_x509_time &to = crt->valid_to;
    if (at < key(from.year, from.mon, from.day, from.hour, from.min, from.sec)) *flags |= MBEDTLS_X509_BADCERT_FUTURE;
    if (at > key(to.year, to.mon, to.day, to.hour, to.min, to.sec)) *flags |= MBEDTLS_X509_BADCERT_EXPIRED;
    return 0;
}

/**
 * @brief The engine's send: as much of the record as the stream takes, or a request
 *        to try again when it takes nothing.
 */
int SecureChannel::bioSend(void* ctx, const unsigned char* buf, size_t len) {

    SecureChannel* self = static_cast<SecureChannel*>(ctx);
    if (!self || !self->m_stream) return MBEDTLS_ERR_SSL_CONN_EOF;

    int32_t sent = self->m_stream->write(buf, (uint32_t)len);
    if (sent > 0) return (int)sent;
    if (0 == sent) return MBEDTLS_ERR_SSL_WANT_WRITE;
    if (self->m_stream->connected() <= 0) return MBEDTLS_ERR_SSL_CONN_EOF;
    return MBEDTLS_ERR_NET_SEND_FAILED;
}

/**
 * @brief The engine's receive: what has arrived on the stream, up to len, or a request
 *        to try again when nothing has.
 */
int SecureChannel::bioRecv(void* ctx, unsigned char* buf, size_t len) {

    SecureChannel* self = static_cast<SecureChannel*>(ctx);
    if (!self || !self->m_stream) return MBEDTLS_ERR_SSL_CONN_EOF;

    int32_t got = (self->m_stream->available() > 0) ? self->m_stream->read(buf, (uint32_t)len) : 0;
    if (got <= 0) {
        if (self->m_stream->connected() <= 0 && self->m_stream->available() <= 0) return MBEDTLS_ERR_SSL_CONN_EOF;
        return MBEDTLS_ERR_SSL_WANT_READ;
    }

    if (got >= 7 && buf[0] == 0x15 && !(self->m_tls && self->m_tls->handshakeDone)) {
        LogE("TLS alert from peer: level=%u desc=%u\n", (unsigned)buf[5], (unsigned)buf[6]);
    }
    return (int)got;
}

void SecureChannel::workerThunk(void* arg) {

    SecureChannel* self = static_cast<SecureChannel*>(arg);
    while (self && self->m_workerRunning) {
        self->serviceTls();
        vTaskDelay(pdMS_TO_TICKS(TLS_TASK_POLL_MS));
    }
    if (self) {
        self->m_workerHandle = nullptr;
    }
    vTaskDelete(NULL);
}

/**
 * @brief Starts the task that runs the handshake beside the loop.
 *
 * @return True when the worker runs.
 */
bool SecureChannel::startTlsWorker() {

    if (m_workerRunning) return true;

    m_workerRunning = true;
    BaseType_t ok = xTaskCreatePinnedToCore(
        &SecureChannel::workerThunk,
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

/**
 * @brief Stops the worker, waiting for it to leave; a worker still inside is left to
 *        clear its own handle.
 */
void SecureChannel::stopTlsWorker() {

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

/**
 * @brief One handshake step on the worker, then whatever it queued is pushed out; a
 *        failure that is not a request to wait ends it.
 */
void SecureChannel::serviceTls() {

    if (!m_tls || m_tls->engineFatal || m_tls->handshakeDone) return;

    int rc = mbedtls_ssl_handshake(&m_tls->ssl);
    if (m_stream) {
        m_stream->flush(FLUSH_TX);
    }
    if (rc == 0) {
        m_tls->handshakeDone = true;
    } else if (rc != MBEDTLS_ERR_SSL_WANT_READ && rc != MBEDTLS_ERR_SSL_WANT_WRITE) {
        SysLogE("TLS serviceTls: handshake=%d\n", rc);
        m_tls->engineFatal = true;
    }
}
