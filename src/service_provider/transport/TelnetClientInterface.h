/************************* Telnet Client interface ***************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 9th Oct 2026
******************************************************************************/

#ifndef _TELNET_CLIENT_INTERFACE_H
#define _TELNET_CLIENT_INTERFACE_H

#include <service_provider/ServiceProvider.h>

#ifdef ENABLE_TELNET_SERVICE

/**
 * A telnet session's connection: everything goes to the tcp client underneath,
 * except that a data byte 0xFF is sent doubled, as telnet requires.
 */
class TelnetClientInterface : public iTcpClientInterface {
public:
    /**
     * Wraps an accepted tcp client, taking ownership of it.
     */
    TelnetClientInterface(iTcpClientInterface *client);

    /**
     * Closes and frees the tcp client underneath.
     */
    ~TelnetClientInterface();

    int16_t connect(const uint8_t *host, uint16_t port) override;
    int16_t disconnect() override;
    int16_t close() override;
    int8_t connected() override;

    /**
     * @brief Ends one side of the underlying connection.
     *
     * @param how IO_SHUT_READ, IO_SHUT_WRITE or IO_SHUT_BOTH.
     * @return What the underlying connection returns.
     */
    pdi_err_t shutdown(io_shut_t how) override;

    /**
     * @brief What the underlying connection is ready for now.
     *
     * @param events IO_READY_READ and/or IO_READY_WRITE asked for.
     * @return The underlying connection's ready bits.
     */
    io_ready_t poll(io_ready_t events) override;

    /**
     * Sends the bytes with every 0xFF doubled, reporting how many of the caller's
     * bytes went out; a send the connection took only in part ends it there.
     */
    int32_t write(const uint8_t *c_str, uint32_t size) override;

    /**
     * Sends one byte, doubled when it is 0xFF.
     */
    int32_t write(uint8_t c) override;

    /**
     * Sends a nul terminated string with every 0xFF doubled.
     */
    int32_t write(const uint8_t *c_str) override;

    int32_t write_ro(const char *c_str) override;
    int32_t read(uint8_t *buffer, uint32_t size) override;
    uint8_t read() override;
    int32_t available() override;
    bool availableforwrite(uint32_t size) override;
    void flush(int16_t flushtype = FLUSH_TX) override;
    int32_t commit() override;

    ipaddress_t getLocalIp() const override;
    uint16_t getLocalPort() const override;
    ipaddress_t getRemoteIp() const override;
    uint16_t getRemotePort() const override;
    bool setKeepAlive(uint16_t idleTime, uint16_t interval, uint16_t count) override;
    void setNoDelay(bool noDelay) override;
    void setTimeout(uint32_t timeout) override;

private:

    /**
     * The caller's bytes that went out when a send stopped part way: the error
     * itself when nothing did.
     */
    int32_t sentSoFar(uint32_t start, int32_t sent);

    iTcpClientInterface *m_tcpClient;
};

#endif

#endif
