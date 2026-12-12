/***************************** Secure Channel **********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 12th Dec 2026
******************************************************************************/
#include "SecureChannel.h"
#include "DeviceControlInterface.h"
#include "BearSSLCertLoader.h"
#include <bearssl/bearssl.h>

#ifndef ENABLE_CONTEXTUAL_EXECUTION
#error "ENABLE_CONTEXTUAL_EXECUTION is required for TLS on ESP8266: BearSSL handshake cannot fit in the default cont_t stack. Define ENABLE_CONTEXTUAL_EXECUTION in your sketch / build flags."
#endif

#define TLS_ENG ((SECURE_ROLE_SERVER == m_role) ? &m_bear->sc.eng : &m_bear->cc.eng)

static void tls_client_engine_base_init(br_ssl_client_context* cc,
                                        const uint16_t* suites,
                                        size_t suiteCount) {
    br_ssl_client_zero(cc);
    br_ssl_engine_add_flags(&cc->eng, BR_OPT_NO_RENEGOTIATION);
    br_ssl_engine_set_versions(&cc->eng, BR_TLS12, BR_TLS12);
    br_ssl_engine_set_suites(&cc->eng, suites, suiteCount);
    br_ssl_client_set_default_rsapub(cc);
    br_ssl_engine_set_default_rsavrfy(&cc->eng);
    br_ssl_engine_set_default_ecdsa(&cc->eng);
    br_ssl_engine_set_default_ec(&cc->eng);
    br_ssl_engine_set_hash(&cc->eng, br_md5_ID, &br_md5_vtable);
    br_ssl_engine_set_hash(&cc->eng, br_sha1_ID, &br_sha1_vtable);
    br_ssl_engine_set_hash(&cc->eng, br_sha224_ID, &br_sha224_vtable);
    br_ssl_engine_set_hash(&cc->eng, br_sha256_ID, &br_sha256_vtable);
    br_ssl_engine_set_hash(&cc->eng, br_sha384_ID, &br_sha384_vtable);
    br_ssl_engine_set_hash(&cc->eng, br_sha512_ID, &br_sha512_vtable);
    br_ssl_engine_set_prf_sha256(&cc->eng, &br_tls12_sha256_prf);
    br_ssl_engine_set_default_aes_gcm(&cc->eng);
}

static void tls_x509_minimal_install(br_x509_minimal_context* xc,
                                     const br_x509_trust_anchor* anchors,
                                     size_t anchorCount) {
    br_x509_minimal_init(xc, &br_sha256_vtable, anchors, anchorCount);
    br_x509_minimal_set_hash(xc, br_md5_ID, &br_md5_vtable);
    br_x509_minimal_set_hash(xc, br_sha1_ID, &br_sha1_vtable);
    br_x509_minimal_set_hash(xc, br_sha224_ID, &br_sha224_vtable);
    br_x509_minimal_set_hash(xc, br_sha256_ID, &br_sha256_vtable);
    br_x509_minimal_set_hash(xc, br_sha384_ID, &br_sha384_vtable);
    br_x509_minimal_set_hash(xc, br_sha512_ID, &br_sha512_vtable);
    br_x509_minimal_set_rsa(xc, br_rsa_pkcs1_vrfy_get_default());
    br_x509_minimal_set_ecdsa(xc, br_ec_get_default(), br_ecdsa_vrfy_asn1_get_default());
    time_t now = time(nullptr);
    br_x509_minimal_set_time(xc, (uint32_t)now / 86400 + 719528, (uint32_t)now % 86400);
}

struct NoopX509State {
    const br_x509_class*       vtable;
    br_x509_decoder_context    decoder;
    bool                       is_leaf;
    bool                       have_pkey;
};

static void noop_x509_start_chain(const br_x509_class** ctx, const char* server_name) {
    NoopX509State* s = reinterpret_cast<NoopX509State*>(ctx);
    s->is_leaf = true;
    s->have_pkey = false;
    (void)server_name;
}

static void noop_x509_start_cert(const br_x509_class** ctx, uint32_t length) {
    NoopX509State* s = reinterpret_cast<NoopX509State*>(ctx);
    (void)length;
    if (s->is_leaf) {
        br_x509_decoder_init(&s->decoder, nullptr, nullptr, nullptr, nullptr);
    }
}

static void noop_x509_append(const br_x509_class** ctx, const unsigned char* buf, size_t len) {
    NoopX509State* s = reinterpret_cast<NoopX509State*>(ctx);
    if (s->is_leaf) {
        br_x509_decoder_push(&s->decoder, buf, len);
    }
}

static void noop_x509_end_cert(const br_x509_class** ctx) {
    NoopX509State* s = reinterpret_cast<NoopX509State*>(ctx);
    if (s->is_leaf) {
        if (br_x509_decoder_last_error(&s->decoder) == 0) {
            s->have_pkey = true;
        }
        s->is_leaf = false;
    }
}

static unsigned noop_x509_end_chain(const br_x509_class** ctx) {
    NoopX509State* s = reinterpret_cast<NoopX509State*>(ctx);
    return s->have_pkey ? 0u : (unsigned)BR_ERR_X509_NOT_TRUSTED;
}

static const br_x509_pkey* noop_x509_get_pkey(const br_x509_class* const* ctx, unsigned* usages) {
    const NoopX509State* s = reinterpret_cast<const NoopX509State*>(ctx);
    if (usages) {
        *usages = BR_KEYTYPE_KEYX | BR_KEYTYPE_SIGN;
    }
    return s->have_pkey ? br_x509_decoder_get_pkey(const_cast<br_x509_decoder_context*>(&s->decoder)) : nullptr;
}

static const br_x509_class noop_x509_vtable = {
    sizeof(NoopX509State),
    noop_x509_start_chain,
    noop_x509_start_cert,
    noop_x509_append,
    noop_x509_end_cert,
    noop_x509_end_chain,
    noop_x509_get_pkey,
};

static void tls_server_engine_base_init(br_ssl_server_context* sc,
                                        const uint16_t* suites,
                                        size_t suiteCount) {
    br_ssl_server_zero(sc);
    br_ssl_engine_add_flags(&sc->eng, BR_OPT_NO_RENEGOTIATION);
    br_ssl_engine_set_versions(&sc->eng, BR_TLS12, BR_TLS12);
    br_ssl_engine_set_suites(&sc->eng, suites, suiteCount);
    br_ssl_engine_set_default_ec(&sc->eng);
    br_ssl_engine_set_hash(&sc->eng, br_md5_ID, &br_md5_vtable);
    br_ssl_engine_set_hash(&sc->eng, br_sha1_ID, &br_sha1_vtable);
    br_ssl_engine_set_hash(&sc->eng, br_sha224_ID, &br_sha224_vtable);
    br_ssl_engine_set_hash(&sc->eng, br_sha256_ID, &br_sha256_vtable);
    br_ssl_engine_set_hash(&sc->eng, br_sha384_ID, &br_sha384_vtable);
    br_ssl_engine_set_hash(&sc->eng, br_sha512_ID, &br_sha512_vtable);
    br_ssl_engine_set_prf_sha256(&sc->eng, &br_tls12_sha256_prf);
    br_ssl_engine_set_default_aes_gcm(&sc->eng);
}


struct SecureChannel::BearSSLState {
    union {
        br_ssl_server_context sc;
        br_ssl_client_context cc;
    };
    br_x509_minimal_context xc;

    br_x509_certificate* certChain;
    size_t               certChainCount;
    uint8_t*             certBacking;
    br_skey_decoder_context skey;

    br_x509_trust_anchor* trustAnchors;
    size_t                trustAnchorsCount;

    uint8_t* ibuf;
    size_t   ibufLen;
    uint8_t* obuf;
    size_t   obufLen;

    NoopX509State* noopX509;

    bool handshakeDone;
    bool engineFatal;

    BearSSLState();
    ~BearSSLState();

    bool allocIoBuffers(size_t ibufSize, size_t obufSize);
};

SecureChannel::BearSSLState::BearSSLState() :
    certChain(nullptr),
    certChainCount(0),
    certBacking(nullptr),
    trustAnchors(nullptr),
    trustAnchorsCount(0),
    ibuf(nullptr),
    ibufLen(0),
    obuf(nullptr),
    obufLen(0),
    noopX509(nullptr),
    handshakeDone(false),
    engineFatal(false)
{
    memset(&sc, 0, sizeof(sc));
    memset(&cc, 0, sizeof(cc));
    memset(&xc, 0, sizeof(xc));
    memset(&skey, 0, sizeof(skey));
}

SecureChannel::BearSSLState::~BearSSLState() {
    TlsCryptoLoader::freeCertChain(certChain, certChainCount, certBacking);
    TlsCryptoLoader::freeTrustAnchors(trustAnchors, trustAnchorsCount);
    pdiutil::safe_delete_array(ibuf);
    pdiutil::safe_delete_array(obuf);
    pdiutil::safe_delete(noopX509);
}

bool SecureChannel::BearSSLState::allocIoBuffers(size_t ibufSize, size_t obufSize) {
    ibuf = pdiutil::safe_new_array<uint8_t>(ibufSize);
    obuf = pdiutil::safe_new_array<uint8_t>(obufSize);
    if (!ibuf || !obuf) {
        pdiutil::safe_delete_array(ibuf);
        pdiutil::safe_delete_array(obuf);
        return false;
    }
    ibufLen = ibufSize;
    obufLen = obufSize;
    return true;
}


/**
 * @brief Starts with no session and no stream; nothing is allocated until configure().
 */
SecureChannel::SecureChannel() :
    m_stream(nullptr),
    m_bear(nullptr),
    m_role(SECURE_ROLE_CLIENT),
    m_started(false),
    m_inPump(false),
    m_taskId(-1),
    m_taskRunning(false),
    m_taskExited(true)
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
pdi_err_t SecureChannel::bearReset(pdi_err_t rc) {
    pdiutil::safe_delete(m_bear);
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

    m_bear = pdiutil::safe_new<BearSSLState>();
    if (!m_bear) {
        SysLogE("TLS configure: OOM BearSSLState\n");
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

    if (config.m_verify_peer && !config.m_ca_path.empty()) {
        if (!TlsCryptoLoader::loadTrustAnchors(config.m_ca_path.c_str(),
                m_bear->trustAnchors, m_bear->trustAnchorsCount)) {
            return bearReset(NET_ERROR_TLS_HANDSHAKE_FAILED);
        }
    }

    static const uint16_t suites[] = {
        BR_TLS_ECDHE_ECDSA_WITH_AES_128_GCM_SHA256,
        BR_TLS_ECDHE_RSA_WITH_AES_128_GCM_SHA256,
        BR_TLS_RSA_WITH_AES_128_GCM_SHA256,
    };
    tls_client_engine_base_init(&m_bear->cc, suites,
        sizeof(suites) / sizeof(suites[0]));

    if (config.m_verify_peer) {
        tls_x509_minimal_install(&m_bear->xc,
            m_bear->trustAnchors, m_bear->trustAnchorsCount);
        br_ssl_engine_set_x509(&m_bear->cc.eng, &m_bear->xc.vtable);
    } else {
        m_bear->noopX509 = pdiutil::safe_new<NoopX509State>();
        if (!m_bear->noopX509) {
            SysLogE("TLS connect: OOM NoopX509State\n");
            return bearReset(PDI_ERR_NO_MEM);
        }
        m_bear->noopX509->vtable = &noop_x509_vtable;
        m_bear->noopX509->is_leaf = false;
        m_bear->noopX509->have_pkey = false;
        br_ssl_engine_set_x509(&m_bear->cc.eng, &m_bear->noopX509->vtable);
    }

    if (!m_bear->allocIoBuffers(TLS_IBUF_SIZE, TLS_OBUF_SIZE)) {
        return bearReset(PDI_ERR_NO_MEM);
    }
    br_ssl_engine_set_buffers_bidi(&m_bear->cc.eng,
        m_bear->ibuf, m_bear->ibufLen,
        m_bear->obuf, m_bear->obufLen);

    if (!config.m_cert_path.empty() && !config.m_key_path.empty()) {
        if (!TlsCryptoLoader::loadCertChain(config.m_cert_path.c_str(),
                m_bear->certChain, m_bear->certChainCount, m_bear->certBacking)) {
            return bearReset(NET_ERROR_TLS_HANDSHAKE_FAILED);
        }
        if (!TlsCryptoLoader::loadPrivateKey(config.m_key_path.c_str(), m_bear->skey)) {
            return bearReset(NET_ERROR_TLS_HANDSHAKE_FAILED);
        }
        int kt = br_skey_decoder_key_type(&m_bear->skey);
        if (kt == BR_KEYTYPE_RSA) {
            const br_rsa_private_key* rsa = br_skey_decoder_get_rsa(&m_bear->skey);
            br_ssl_client_set_single_rsa(&m_bear->cc,
                m_bear->certChain, m_bear->certChainCount,
                rsa, br_rsa_pkcs1_sign_get_default());
        } else if (kt == BR_KEYTYPE_EC) {
            const br_ec_private_key* ec = br_skey_decoder_get_ec(&m_bear->skey);
            br_ssl_client_set_single_ec(&m_bear->cc,
                m_bear->certChain, m_bear->certChainCount,
                ec, BR_KEYTYPE_KEYX | BR_KEYTYPE_SIGN,
                BR_KEYTYPE_EC,
                br_ec_get_default(), br_ecdsa_i15_sign_asn1);
        } else {
            return bearReset(NET_ERROR_TLS_HANDSHAKE_FAILED);
        }
    }

    const char* sni = config.m_peer_name.c_str();
    if (!br_ssl_client_reset(&m_bear->cc, sni, 0)) {
        return bearReset(NET_ERROR_TLS_HANDSHAKE_FAILED);
    }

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

    if (!TlsCryptoLoader::loadCertChain(config.m_cert_path.c_str(), m_bear->certChain, m_bear->certChainCount, m_bear->certBacking)) {
        SysLogE("TLS beginServer: loadCertChain failed: %s\n", config.m_cert_path.c_str());
        return bearReset(NET_ERROR_TLS_HANDSHAKE_FAILED);
    }

    if (!TlsCryptoLoader::loadPrivateKey(config.m_key_path.c_str(), m_bear->skey)) {
        SysLogE("TLS beginServer: loadPrivateKey failed: %s\n", config.m_key_path.c_str());
        return bearReset(NET_ERROR_TLS_HANDSHAKE_FAILED);
    }

    static const uint16_t suites_rsa[] = {
        BR_TLS_ECDHE_RSA_WITH_AES_128_GCM_SHA256,
        BR_TLS_RSA_WITH_AES_128_GCM_SHA256,
    };
    static const uint16_t suites_ec[] = {
        BR_TLS_ECDHE_ECDSA_WITH_AES_128_GCM_SHA256,
    };

    int keyType = br_skey_decoder_key_type(&m_bear->skey);
    if (keyType == BR_KEYTYPE_RSA) {
        const br_rsa_private_key* rsa = br_skey_decoder_get_rsa(&m_bear->skey);
        if (!rsa) {
            SysLogE("TLS beginServer: get_rsa returned null\n");
            return bearReset(NET_ERROR_TLS_HANDSHAKE_FAILED);
        }
        tls_server_engine_base_init(&m_bear->sc, suites_rsa,
            sizeof(suites_rsa) / sizeof(suites_rsa[0]));
        br_ssl_server_set_single_rsa(&m_bear->sc,
            m_bear->certChain, m_bear->certChainCount,
            rsa, BR_KEYTYPE_KEYX | BR_KEYTYPE_SIGN,
            br_rsa_private_get_default(),
            br_rsa_pkcs1_sign_get_default());
    } else if (keyType == BR_KEYTYPE_EC) {
        const br_ec_private_key* ec = br_skey_decoder_get_ec(&m_bear->skey);
        if (!ec) {
            SysLogE("TLS beginServer: get_ec returned null\n");
            return bearReset(NET_ERROR_TLS_HANDSHAKE_FAILED);
        }
        tls_server_engine_base_init(&m_bear->sc, suites_ec,
            sizeof(suites_ec) / sizeof(suites_ec[0]));
        br_ssl_server_set_single_ec(&m_bear->sc,
            m_bear->certChain, m_bear->certChainCount,
            ec, BR_KEYTYPE_KEYX | BR_KEYTYPE_SIGN,
            BR_KEYTYPE_EC,
            br_ssl_engine_get_ec(&m_bear->sc.eng),
            br_ecdsa_i15_sign_asn1);
    } else {
        SysLogE("TLS beginServer: unsupported key type %d\n", keyType);
        return bearReset(NET_ERROR_TLS_HANDSHAKE_FAILED);
    }

    if (!m_bear->allocIoBuffers(TLS_IBUF_SIZE, TLS_OBUF_SIZE)) {
        SysLogE("TLS beginServer: alloc IO buffers failed\n");
        return bearReset(PDI_ERR_NO_MEM);
    }

    br_ssl_engine_set_buffers_bidi(&m_bear->sc.eng,
        m_bear->ibuf, m_bear->ibufLen,
        m_bear->obuf, m_bear->obufLen);

    if (!config.m_ca_path.empty()) {
        if (!TlsCryptoLoader::loadTrustAnchors(config.m_ca_path.c_str(),
                m_bear->trustAnchors, m_bear->trustAnchorsCount)) {
            SysLogE("TLS beginServer: loadTrustAnchors failed: %s\n", config.m_ca_path.c_str());
            return bearReset(NET_ERROR_TLS_HANDSHAKE_FAILED);
        }
        tls_x509_minimal_install(&m_bear->xc,
            m_bear->trustAnchors, m_bear->trustAnchorsCount);
        br_ssl_engine_set_x509(&m_bear->sc.eng, &m_bear->xc.vtable);
        br_ssl_server_set_trust_anchor_names_alt(&m_bear->sc,
            m_bear->trustAnchors, m_bear->trustAnchorsCount);
    }

    if (!br_ssl_server_reset(&m_bear->sc)) {
        SysLogE("TLS beginServer: br_ssl_server_reset failed\n");
        return bearReset(NET_ERROR_TLS_HANDSHAKE_FAILED);
    }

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

    if (!m_bear || !m_stream) return PDI_ERR_STATE;
    if (m_bear->engineFatal) return NET_ERROR_TLS_HANDSHAKE_FAILED;
    if (m_bear->handshakeDone) return PDI_OK;

    if (!m_started) {
        if (!startTlsWorker()) {
            SysLogE("TLS handshake: startTlsWorker failed (OOM stack)\n");
            m_bear->engineFatal = true;
            return NET_ERROR_TLS_HANDSHAKE_FAILED;
        }
        m_started = true;
    }

    if (m_stream->connected() <= 0 && m_stream->available() <= 0) {
        m_bear->engineFatal = true;
        return NET_ERROR_TLS_HANDSHAKE_FAILED;
    }
    return PDI_ERR_AGAIN;
}

/**
 * @brief Takes plain bytes into the engine and sends what it makes of them; the count
 * taken, or PDI_ERR_AGAIN when the engine has no room now.
 *
 * @param data The bytes.
 * @param len How many.
 * @return The count taken, or PDI_ERR_AGAIN when the engine has no room now.
 */
int32_t SecureChannel::write(const uint8_t *data, uint32_t len) {

    if (!m_bear || !m_bear->handshakeDone) return PDI_ERR_STATE;
    if (m_bear->engineFatal) return NET_ERROR_NOT_CONNECTED;
    if (!data || 0 == len) return 0;

    br_ssl_engine_context* eng = TLS_ENG;

    uint32_t written = 0;
    while (written < len) {
        unsigned state = br_ssl_engine_current_state(eng);
        if (state & BR_SSL_CLOSED) break;

        size_t bufLen = 0;
        unsigned char* appBuf = (state & BR_SSL_SENDAPP) ? br_ssl_engine_sendapp_buf(eng, &bufLen) : nullptr;
        if (!appBuf || bufLen == 0) break;

        uint32_t toCopy = len - written;
        if (toCopy > bufLen) toCopy = bufLen;
        memcpy(appBuf, data + written, toCopy);
        br_ssl_engine_sendapp_ack(eng, toCopy);
        written += toCopy;

        br_ssl_engine_flush(eng, 0);
        pumpEngine();
    }

    if (written > 0) return (int32_t)written;

    br_ssl_engine_flush(eng, 0);
    pumpEngine();
    if (m_bear->engineFatal || (br_ssl_engine_current_state(eng) & BR_SSL_CLOSED)) return NET_ERROR_NOT_CONNECTED;
    return PDI_ERR_AGAIN;
}

/**
 * @brief Gives the plain bytes the engine has decrypted; the count, PDI_ERR_AGAIN when none
 * have arrived, 0 once the peer has closed the channel.
 *
 * @param data Where to put them.
 * @param len At most how many.
 * @return The count, PDI_ERR_AGAIN when none have arrived, 0 once the peer has
 *         closed the channel.
 */
int32_t SecureChannel::read(uint8_t *data, uint32_t len) {

    if (!m_bear || !m_bear->handshakeDone) return PDI_ERR_STATE;
    if (!data || 0 == len) return 0;

    br_ssl_engine_context* eng = TLS_ENG;

    uint32_t total = 0;
    while (total < len) {
        unsigned state = br_ssl_engine_current_state(eng);
        if (!(state & BR_SSL_RECVAPP)) break;

        size_t bufLen = 0;
        unsigned char* appBuf = br_ssl_engine_recvapp_buf(eng, &bufLen);
        if (!appBuf || bufLen == 0) break;

        uint32_t toCopy = len - total;
        if (toCopy > bufLen) toCopy = bufLen;
        memcpy(data + total, appBuf, toCopy);
        br_ssl_engine_recvapp_ack(eng, toCopy);
        total += toCopy;
    }

    if (total > 0) return (int32_t)total;

    if (br_ssl_engine_current_state(eng) & BR_SSL_CLOSED) {
        return (BR_ERR_OK == br_ssl_engine_last_error(eng)) ? 0 : NET_ERROR_NOT_CONNECTED;
    }
    if (m_bear->engineFatal) return NET_ERROR_NOT_CONNECTED;
    if (m_stream && m_stream->connected() <= 0 && m_stream->available() <= 0) return NET_ERROR_NOT_CONNECTED;
    return PDI_ERR_AGAIN;
}

/**
 * @brief The plain bytes ready to read; the worker takes what arrives off the stream.
 *
 * @return The count.
 */
uint32_t SecureChannel::pending() {

    if (!m_bear || m_bear->engineFatal || !m_bear->handshakeDone) return 0;

    br_ssl_engine_context* eng = TLS_ENG;
    unsigned state = br_ssl_engine_current_state(eng);
    if (!(state & BR_SSL_RECVAPP)) return 0;

    size_t bufLen = 0;
    br_ssl_engine_recvapp_buf(eng, &bufLen);
    return (uint32_t)bufLen;
}

/**
 * @brief Whether a write of len plain bytes fits both the engine and the stream now.
 *
 * @param len The plain bytes.
 * @return True when it fits.
 */
bool SecureChannel::writable(uint32_t len) {

    if (!m_bear || m_bear->engineFatal || !m_bear->handshakeDone || !m_stream) return false;
    if (!m_stream->availableforwrite(len)) return false;

    br_ssl_engine_context* eng = TLS_ENG;
    unsigned state = br_ssl_engine_current_state(eng);
    if (!(state & BR_SSL_SENDAPP)) return false;

    size_t bufLen = 0;
    br_ssl_engine_sendapp_buf(eng, &bufLen);
    if (bufLen < len) {
        pumpEngine();
        return false;
    }
    return true;
}

/**
 * @brief Tells the peer the channel is closing; the stream stays open.
 *
 * @return PDI_OK, or why it could not.
 */
pdi_err_t SecureChannel::closeNotify() {

    if (!m_bear || !m_bear->handshakeDone) return PDI_ERR_STATE;
    if (m_bear->engineFatal) return NET_ERROR_NOT_CONNECTED;
    br_ssl_engine_close(TLS_ENG);
    pumpEngine();
    return PDI_OK;
}

/**
 * @brief Stops the worker and drops the session with its configuration.
 */
void SecureChannel::reset() {
    stopTlsWorker();
    pdiutil::safe_delete(m_bear);
    m_started = false;
}

/**
 * @brief Starts the cooperative task that takes records off the stream and moves the
 *        engine on, every TLS_TASK_POLL_MS.
 *
 * @return True when the worker runs.
 */
bool SecureChannel::startTlsWorker() {
    if (m_taskId > 0 || m_taskRunning) return true;

    m_taskExited = false;
    m_taskId = __task_scheduler.register_task([this](){
        while (m_taskRunning) {
            serviceRx();
            __i_cooperative_scheduler.sleep(TLS_TASK_POLL_MS);
        }
        m_taskExited = true;
    });

    if (m_taskId < 0) {
        m_taskRunning = false;
    }else{
        m_taskRunning = true;
        int status = __task_scheduler.scheduleUnderExecSched(
            &__i_cooperative_scheduler, m_taskId,
            TASK_MODE_COOPERATIVE, TLS_TASK_STACK_SIZE);

        LogI("TLS startTlsWorker : %d\n", status);
        if(status < 0){
            m_taskRunning = false;
            m_taskExited = true;
            __task_scheduler.remove_task(m_taskId);
            m_taskId = -1;
        }
    }

    return m_taskRunning;
}

/**
 * @brief Stops the worker, waiting for it to leave its loop; a worker still inside is
 *        left for the scheduler to reap.
 */
void SecureChannel::stopTlsWorker() {
    if (m_taskId < 0) return;

    m_taskRunning = false;
    pdiutil::task_id_t taskid = m_taskId;
    m_taskId = -1;

    LogI("TLS stopTlsWorker : %d\n", taskid);

    uint32_t waited = 0;
    while (!m_taskExited && waited < 800) {
        __i_dvc_ctrl.wait(5);
        waited += 5;
    }

    task_t* t = __task_scheduler.get_task(taskid);
    if (t && t->m_task_exec) {

        // a context that has not left its loop still owns whatever it holds, so
        // it is left for the scheduler to reap once it finishes
        if (m_taskExited) {
            __i_cooperative_scheduler.destroy_cooperative(
                static_cast<Cooperative*>(t->m_task_exec));
        } else {
            SysLogW("TLS stopTlsWorker: worker %d still running after %u ms\n", (int)taskid, waited);
        }
    }
    __task_scheduler.remove_task(taskid);
}
/**
 * @brief Takes the records that have arrived off the stream into the engine, moving it
 *        on after each; frees what the handshake no longer needs once it is done.
 */
void SecureChannel::serviceRx() {
    if (!m_bear || m_bear->engineFatal || !m_stream) return;

    br_ssl_engine_context* eng = TLS_ENG;

    while (m_stream->available() > 0) {

        unsigned state = br_ssl_engine_current_state(eng);
        if ((state & BR_SSL_CLOSED) || !(state & BR_SSL_RECVREC)) {
            break;
        }

        size_t bufLen = 0;
        unsigned char* recvBuf = br_ssl_engine_recvrec_buf(eng, &bufLen);
        if (!recvBuf || bufLen == 0) {
            break;
        }

        __i_dvc_ctrl.yield();

        int32_t got = m_stream->read(recvBuf, (uint32_t)bufLen);
        if (got <= 0) {
            break;
        }
        br_ssl_engine_recvrec_ack(eng, (size_t)got);
        pumpEngine();
        __i_dvc_ctrl.yield();
    }

    unsigned state = br_ssl_engine_current_state(eng);
    if ((state & BR_SSL_SENDAPP) && !m_bear->handshakeDone) {
        m_bear->handshakeDone = true;

        if (m_bear->trustAnchors) {
            if (SECURE_ROLE_SERVER == m_role) {
                m_bear->sc.tas = nullptr;
                m_bear->sc.num_tas = 0;
            }
            m_bear->xc.trust_anchors = nullptr;
            m_bear->xc.trust_anchors_num = 0;
            TlsCryptoLoader::freeTrustAnchors(m_bear->trustAnchors, m_bear->trustAnchorsCount);
        }

        if (SECURE_ROLE_SERVER == m_role && m_bear->certChain) {
            m_bear->sc.eng.chain = nullptr;
            m_bear->sc.eng.chain_len = 0;
            m_bear->sc.eng.cert_cur = nullptr;
            m_bear->sc.eng.cert_len = 0;
            m_bear->sc.chain_handler.single_rsa.chain = nullptr;
            m_bear->sc.chain_handler.single_rsa.chain_len = 0;
            TlsCryptoLoader::freeCertChain(m_bear->certChain, m_bear->certChainCount, m_bear->certBacking);
        }
    }

    if (state & BR_SSL_CLOSED) {
        int err = br_ssl_engine_last_error(eng);
        if (err != BR_ERR_OK) {
            SysLogE("TLS serviceRx: engine closed with err=%d\n", err);
            m_bear->engineFatal = true;
        }
    }

    pumpEngine();
    __i_dvc_ctrl.yield();
}

/**
 * @brief Sends the records the engine has ready on the stream, as much as the stream takes.
 */
void SecureChannel::pumpEngine() {
    if (m_inPump) return;
    if (!m_bear || m_bear->engineFatal || !m_stream) return;

    m_inPump = true;

    while (true) {
        if (!m_bear || m_bear->engineFatal) break;

        br_ssl_engine_context* eng = TLS_ENG;

        unsigned state = br_ssl_engine_current_state(eng);

        if (state & BR_SSL_CLOSED) {
            int err = br_ssl_engine_last_error(eng);
            if (err != BR_ERR_OK) {
                SysLogE("TLS pumpEngine: engine closed with err=%d\n", err);
                m_bear->engineFatal = true;
            }
            break;
        }

        if (!(state & BR_SSL_SENDREC)) break;

        size_t len = 0;
        unsigned char* buf = br_ssl_engine_sendrec_buf(eng, &len);
        if (!buf || len == 0) break;

        int32_t wrote = m_stream->write(buf, (uint32_t)len);
        if (wrote > 0) {
            br_ssl_engine_sendrec_ack(eng, (size_t)wrote);
        }

        __i_dvc_ctrl.yield();

        if (wrote <= 0) {
            if (wrote < 0) {
                SysLogE("TLS pumpEngine: write err=%d\n", (int)wrote);
                m_bear->engineFatal = true;
            }
            break;
        }
    }

    m_inPump = false;
}

#undef TLS_ENG
