/************************** TLS Client Interface Impl **************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 12th Dec 2026
******************************************************************************/

#ifndef _TLS_CLIENT_INTERFACE_IMPL_H_
#define _TLS_CLIENT_INTERFACE_IMPL_H_

#include <config/Config.h>

#if defined(ENABLE_NETWORK_SERVICE)

#include <interface/pdi/middlewares/iClientInterface.h>
#include <interface/pdi/middlewares/iSecureChannel.h>

/**
 * @class TlsClientInterfaceImpl
 * @brief A TLS connection made of a TCP connection and a secure channel over it: the
 *        connection carries the records, the channel encrypts and decrypts them.
 */
class TlsClientInterfaceImpl : public iTlsClientInterface
{

public:

  /**
   * Takes both parts and frees them with itself; either may be null, and then the
   * connection never comes up.
   */
  TlsClientInterfaceImpl(iTcpClientInterface *stream, iSecureChannel *channel);

  /**
   * Closes the connection and frees its parts.
   */
  ~TlsClientInterfaceImpl();

  /**
   * Connects the stream, then runs the client handshake, the whole within the
   * timeout; the peer name is the host unless one was set.
   */
  int16_t connect(const uint8_t *host, uint16_t port) override;

  /**
   * Serves a connection already up as the server side: the channel takes the
   * configuration and the handshake starts without waiting.
   */
  pdi_err_t beginServer(const secure_config_t &config);

  /**
   * Sends the close notice when the channel is up, then closes the stream.
   */
  int16_t disconnect() override;

  /**
   * The same as disconnect().
   */
  int16_t close() override;

  /**
   * Closes one side: the write side sends the close notice and ends the stream's
   * sending, the read side stops reading, both does the two.
   */
  pdi_err_t shutdown(io_shut_t how) override;

  /**
   * Whether the connection is usable: a client once its handshake is done, a server
   * side from the start; either while the stream is up or plain data is left.
   */
  int8_t connected() override;

  /**
   * What the connection is ready for now: readable with plain data or at its end,
   * writable while a write fits, hung up or failed as the stream or channel says.
   */
  io_ready_t poll(io_ready_t events) override;

  /**
   * Whether the peer has sent anything: before the handshake ends, what the stream
   * says; after it, data since, or still within TLS_REQUEST_WAIT_AFTER_HANDSHAKE_MS.
   */
  bool hasReceived() override;

  /**
   * Writes plain bytes, waiting for room up to TCP_WRITE_DRAIN_TIMEOUT_MS where the
   * caller may wait; the count written.
   */
  int32_t write(const uint8_t *c_str, uint32_t size) override;
  int32_t write(uint8_t c) override { return write(&c, 1); }
  int32_t write(const uint8_t *c_str) override
  {
    return (nullptr != c_str) ? write(c_str, (uint32_t)strlen((const char *)c_str)) : 0;
  }

  /**
   * Writes a read-only string, copied out a block at a time.
   */
  int32_t write_ro(const char *c_str) override;

  /**
   * Reads plain bytes that have arrived, up to size; 0 when none.
   */
  int32_t read(uint8_t *buffer, uint32_t size) override;
  uint8_t read() override
  {
    uint8_t byte = 0;
    read(&byte, 1);
    return byte;
  }

  /**
   * The plain bytes ready to read, decrypting what has arrived.
   */
  int32_t available() override;

  /**
   * Whether a write of size plain bytes fits the channel and the stream now.
   */
  bool availableforwrite(uint32_t size) override;

  /**
   * Pushes out what the stream holds to send; received data stays, since it is
   * part of the record stream.
   */
  void flush(int16_t flushtype = FLUSH_TX) override;

  /**
   * The local address of the stream.
   */
  ipaddress_t getLocalIp() const override;

  /**
   * The local port of the stream.
   */
  uint16_t getLocalPort() const override;

  /**
   * The remote address of the stream.
   */
  ipaddress_t getRemoteIp() const override;

  /**
   * The remote port of the stream.
   */
  uint16_t getRemotePort() const override;

  /**
   * Keep-alive on the stream.
   */
  bool setKeepAlive(uint16_t idleTime, uint16_t interval, uint16_t count) override;

  /**
   * No-delay on the stream.
   */
  void setNoDelay(bool noDelay) override;


  /**
   * How long connect() waits for the connection and its handshake, in milliseconds.
   */
  void setTimeout(uint32_t timeout) override;

  /**
   * The trust anchors the server is checked against.
   */
  bool setCertificateAuthorityPath(const char *path) override;

  /**
   * The certificate this client presents, for mutual TLS.
   */
  bool setClientCertificatePath(const char *path) override;

  /**
   * The private key of the client certificate.
   */
  bool setClientPrivateKeyPath(const char *path) override;

  /**
   * The name sent in the handshake and checked against the server certificate.
   */
  void setSNIHostname(const char *hostname) override;

  /**
   * Whether the server certificate is checked.
   */
  void setVerifyPeer(bool verify) override;


private:

  iTcpClientInterface *m_stream;
  iSecureChannel *m_channel;
  secure_config_t m_config;
  pdiutil::string m_sni;
  uint32_t m_timeout;
  uint32_t m_handshakeAt;
  pdi_err_t m_failed;
  bool m_started;
  bool m_ready;
  bool m_peerClosed;
  bool m_request;

  /**
   * Moves the handshake on when it is not done yet; whether the channel is ready
   * for data.
   */
  bool step();

  /**
   * Drops the session and its state, keeping the configuration.
   */
  void dropSession();
};

#endif

#endif
