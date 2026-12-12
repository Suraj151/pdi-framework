/***************************** Secure Channel **********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 12th Dec 2026
******************************************************************************/
#ifndef _SECURE_CHANNEL_H_
#define _SECURE_CHANNEL_H_

#include "esp8266.h"
#include <interface/pdi/middlewares/iSecureChannel.h>

/**
 * @class SecureChannel
 * @brief This port's secure channel: BearSSL over a stream, its records taken off
 *        the stream by a cooperative worker so the handshake never holds the loop.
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
     * @brief Takes plain bytes into the engine and sends what it makes of them; the count
     * taken, or PDI_ERR_AGAIN when the engine has no room now.
     *
     * @param data The bytes.
     * @param len How many.
     * @return The count taken, or PDI_ERR_AGAIN when the engine has no room now.
     */
    int32_t write(const uint8_t *data, uint32_t len) override;

    /**
     * @brief Gives the plain bytes the engine has decrypted; the count, PDI_ERR_AGAIN when none
     * have arrived, 0 once the peer has closed the channel.
     *
     * @param data Where to put them.
     * @param len At most how many.
     * @return The count, PDI_ERR_AGAIN when none have arrived, 0 once the peer has
     *         closed the channel.
     */
    int32_t read(uint8_t *data, uint32_t len) override;

    /**
     * @brief The plain bytes ready to read; the worker takes what arrives off the stream.
     *
     * @return The count.
     */
    uint32_t pending() override;

    /**
     * @brief Whether a write of len plain bytes fits both the engine and the stream now.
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
    struct BearSSLState;

    iClientInterface *m_stream;
    BearSSLState *m_bear;
    secure_role_t m_role;
    bool m_started;
    volatile bool m_inPump;
    pdiutil::task_id_t m_taskId;
    volatile bool m_taskRunning;
    volatile bool m_taskExited;

    /**
     * @brief Drops the engine state and passes the error on.
     *
     * @param rc The error.
     * @return rc.
     */
    pdi_err_t bearReset(pdi_err_t rc);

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
     * @brief Starts the cooperative task that takes records off the stream and moves the
     *        engine on, every TLS_TASK_POLL_MS.
     *
     * @return True when the worker runs.
     */
    bool startTlsWorker();

    /**
     * @brief Stops the worker, waiting for it to leave its loop; a worker still inside is
     *        left for the scheduler to reap.
     */
    void stopTlsWorker();

    /**
     * @brief Takes the records that have arrived off the stream into the engine, moving it
     *        on after each; frees what the handshake no longer needs once it is done.
     */
    void serviceRx();

    /**
     * @brief Sends the records the engine has ready on the stream, as much as the stream takes.
     */
    void pumpEngine();
};

#endif // _SECURE_CHANNEL_H_
