/************************** TLS Server Interface Impl **************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 12th Dec 2026
******************************************************************************/

#ifndef _TLS_SERVER_INTERFACE_IMPL_H_
#define _TLS_SERVER_INTERFACE_IMPL_H_

#include <config/Config.h>

#if defined(ENABLE_NETWORK_SERVICE)

#include <interface/pdi/middlewares/iServerInterface.h>
#include "TlsClientInterfaceImpl.h"

/**
 * @class TlsServerInterfaceImpl
 * @brief A TLS server made of a TCP server: each connection it accepts is served as
 *        the server side of the TLS client the port's class makes for it.
 */
class TlsServerInterfaceImpl : public iTlsServerInterface
{

public:

  /**
   * Takes the TCP server and frees it with itself.
   */
  explicit TlsServerInterfaceImpl(iTcpServerInterface *server);

  /**
   * Closes the server and frees the TCP server.
   */
  ~TlsServerInterfaceImpl();

  /**
   * Starts taking connections once a certificate and key are set.
   */
  int32_t listen(const ipaddress_t &address, uint16_t port, uint8_t backlog) override;

  /**
   * Whether a connection waits to be accepted.
   */
  bool hasClient() const override;

  /**
   * Takes the oldest waiting connection as a TLS client with its server side
   * handshake started; null when none waits or it could not be served.
   */
  iClientInterface *accept() override;

  /**
   * How long a connection may wait to be accepted.
   */
  void setTimeout(uint32_t timeout_ms) override;

  /**
   * How many connections may wait to be accepted at once.
   */
  void setWaitingLimit(uint8_t limit) override;

  /**
   * Stops listening and drops the connections still waiting.
   */
  void close() override;

  /**
   * The callback run when a connection arrives.
   */
  void setOnAcceptClientEventCallback(CallBackVoidPointerArgFn callbk, void *arg = nullptr) override;

  /**
   * The server certificate file.
   */
  bool setServerCertificatePath(const char *path) override;

  /**
   * The server private key file.
   */
  bool setServerPrivateKeyPath(const char *path) override;

  /**
   * The authority client certificates are checked against.
   */
  bool setClientCertificateAuthorityPath(const char *path) override;

protected:

  /**
   * The TLS client that serves one accepted connection, taking the connection over;
   * null when it cannot be made, and the connection is then dropped.
   */
  virtual TlsClientInterfaceImpl *makeClient(iTcpClientInterface *stream) = 0;

private:

  iTcpServerInterface *m_server;
  secure_config_t m_config;
};

#endif

#endif
