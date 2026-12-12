/***************************** Secure Channel **********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 12th Dec 2026
******************************************************************************/
#ifndef _SECURE_CHANNEL_H_
#define _SECURE_CHANNEL_H_

#include "esp32.h"
#include <interface/pdi/middlewares/iSecureChannel.h>

/**
 * @class SecureChannel
 * @brief This port's secure channel: mbedTLS over a stream, its handshake run by a
 *        task of its own so it never holds the loop.
 */
class SecureChannel : public iSecureChannel {
public:
    /**
     * @brief Starts with no session and no stream; nothing is allocated until configure().
     */
    SecureChannel();

    /**
     * @brief Stops the worker and drops the session.
     */
    ~SecureChannel();

    /**
     * @brief Takes the role and loads the certificate material, on the caller's context;
     *        nothing the channel does later reads a file.
     *
     * @param config The role, certificate files, peer name and verification.
     * @return PDI_OK, or why the setup failed.
     */
    pdi_err_t configure(const secure_config_t &config) override;

    /**
     * @brief Sets the stream the channel reads records from and writes them to; it stays
     *        the caller's, and null detaches it.
     *
     * @param stream The stream.
     * @return PDI_OK.
     */
    pdi_err_t attach(iClientInterface *stream) override;

    /**
     * @brief Moves the handshake on without waiting: the first call starts the worker
     *        that runs it, then PDI_ERR_AGAIN while it runs, then PDI_OK, or the failure.
     *
     * @return PDI_OK, PDI_ERR_AGAIN or the failure.
     */
    pdi_err_t handshake() override;

    /**
     * @brief Takes plain bytes into the engine, which sends them as records; the count taken,
     * or PDI_ERR_AGAIN when nothing fits now.
     *
     * @param data The bytes.
     * @param len How many.
     * @return The count taken, or PDI_ERR_AGAIN when the engine has no room now.
     */
    int32_t write(const uint8_t *data, uint32_t len) override;

    /**
     * @brief Gives the plain bytes the engine decrypts; the count, PDI_ERR_AGAIN when none have
     * arrived, 0 once the peer has closed the channel.
     *
     * @param data Where to put them.
     * @param len At most how many.
     * @return The count, PDI_ERR_AGAIN when none have arrived, 0 once the peer has
     *         closed the channel.
     */
    int32_t read(uint8_t *data, uint32_t len) override;

    /**
     * @brief The plain bytes ready to read, decrypting a record when none is held yet.
     *
     * @return The count.
     */
    uint32_t pending() override;

    /**
     * @brief Whether a write of len plain bytes fits the stream now.
     *
     * @param len The plain bytes.
     * @return True when it fits.
     */
    bool writable(uint32_t len) override;

    /**
     * @brief Tells the peer the channel is closing; the stream stays open.
     *
     * @return PDI_OK, or why it could not.
     */
    pdi_err_t closeNotify() override;

    /**
     * @brief Stops the worker and drops the session with its configuration.
     */
    void reset() override;

private:
    struct MbedTLSState;

    iClientInterface *m_stream;
    MbedTLSState *m_tls;
    secure_role_t m_role;
    bool m_started;
    TaskHandle_t m_workerHandle;
    volatile bool m_workerRunning;

    /**
     * @brief Drops the engine state and passes the error on.
     *
     * @param rc The error.
     * @return rc.
     */
    pdi_err_t tlsReset(pdi_err_t rc);

    /**
     * @brief Sets the engine up as a client: trust anchors, or no check when verification
     *        is off, an own certificate when one is given, and the peer name.
     *
     * @param config The configuration.
     * @return PDI_OK, or why the setup failed.
     */
    pdi_err_t setupClient(const secure_config_t &config);

    /**
     * @brief Sets the engine up as a server: its certificate chain and key, and the
     *        authority client certificates are checked against when one is given.
     *
     * @param config The configuration.
     * @return PDI_OK, or why the setup failed.
     */
    pdi_err_t setupServer(const secure_config_t &config);

    /**
     * @brief The engine's send: as much of the record as the stream takes, or a request
     *        to try again when it takes nothing.
     */
    static int bioSend(void* ctx, const unsigned char* buf, size_t len);

    /**
     * @brief The engine's receive: what has arrived on the stream, up to len, or a request
     *        to try again when nothing has.
     */
    static int bioRecv(void* ctx, unsigned char* buf, size_t len);

    /**
     * @brief The engine's check of each certificate in the chain: marks one whose
     *        validity has not started or has ended by the device clock.
     */
    static int verifyValidity(void* ctx, struct mbedtls_x509_crt* crt, int depth, uint32_t* flags);

    /**
     * @brief The worker's body: moves the handshake on every TLS_TASK_POLL_MS until
     *        stopped, then clears its own handle and ends.
     */
    static void workerThunk(void* arg);

    /**
     * @brief Marks the channel closed by the peer and answers its close notify
     *        once with this side's own.
     */
    void answerPeerClose();

    /**
     * @brief Starts the task that runs the handshake beside the loop.
     *
     * @return True when the worker runs.
     */
    bool startTlsWorker();

    /**
     * @brief Stops the worker, waiting for it to leave; a worker still inside is left to
     *        clear its own handle.
     */
    void stopTlsWorker();

    /**
     * @brief One handshake step on the worker, then whatever it queued is pushed out; a
     *        failure that is not a request to wait ends it.
     */
    void serviceTls();
};

#endif // _SECURE_CHANNEL_H_
