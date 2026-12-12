/************************** TLS Server Interface Impl **************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 12th Dec 2026
******************************************************************************/

#include "TlsServerInterfaceImpl.h"

#if defined(ENABLE_NETWORK_SERVICE)

#include <interface/pdi.h>

/**
 * Takes the TCP server and frees it with itself.
 */
TlsServerInterfaceImpl::TlsServerInterfaceImpl(iTcpServerInterface *server) :
  m_server(server)
{
  m_config.m_role = SECURE_ROLE_SERVER;
  m_config.m_verify_peer = false;
}

/**
 * Closes the server and frees the TCP server.
 */
TlsServerInterfaceImpl::~TlsServerInterfaceImpl()
{
  close();
  pdiutil::safe_delete(m_server);
}

/**
 * Starts taking connections once a certificate and key are set.
 */
int32_t TlsServerInterfaceImpl::listen(const ipaddress_t &address, uint16_t port, uint8_t backlog)
{
  close();
  if (nullptr == m_server)
  {
    return PDI_ERR_STATE;
  }
  if (m_config.m_cert_path.empty() || m_config.m_key_path.empty())
  {
    return PDI_ERR_INVALID_ARG;
  }
  return m_server->listen(address, port, backlog);
}

/**
 * Whether a connection waits to be accepted.
 */
bool TlsServerInterfaceImpl::hasClient() const
{
  return (nullptr != m_server) && m_server->hasClient();
}

/**
 * Takes the oldest waiting connection as a TLS client with its server side
 * handshake started; null when none waits or it could not be served.
 */
iClientInterface *TlsServerInterfaceImpl::accept()
{
  if (nullptr == m_server)
  {
    return nullptr;
  }
  iClientInterface *taken = m_server->accept();
  if (nullptr == taken)
  {
    return nullptr;
  }
  iTcpClientInterface *stream = static_cast<iTcpClientInterface *>(taken);
  TlsClientInterfaceImpl *client = makeClient(stream);
  if (nullptr == client)
  {
    SysLogE("TLS accept: no memory for the connection\n");
    pdiutil::safe_delete(stream);
    return nullptr;
  }
  pdi_err_t rc = client->beginServer(m_config);
  if (PDI_OK != rc && PDI_ERR_AGAIN != rc)
  {
    SysLogE("TLS accept: server side did not start: %d\n", (int)rc);
    pdiutil::safe_delete(client);
    return nullptr;
  }
  return client;
}

/**
 * How long a connection may wait to be accepted.
 */
void TlsServerInterfaceImpl::setTimeout(uint32_t timeout_ms)
{
  if (nullptr != m_server)
  {
    m_server->setTimeout(timeout_ms);
  }
}

/**
 * How many connections may wait to be accepted at once.
 */
void TlsServerInterfaceImpl::setWaitingLimit(uint8_t limit)
{
  if (nullptr != m_server)
  {
    m_server->setWaitingLimit(limit);
  }
}

/**
 * Stops listening and drops the connections still waiting.
 */
void TlsServerInterfaceImpl::close()
{
  if (nullptr != m_server)
  {
    m_server->close();
  }
}

/**
 * The callback run when a connection arrives.
 */
void TlsServerInterfaceImpl::setOnAcceptClientEventCallback(CallBackVoidPointerArgFn callbk, void *arg)
{
  if (nullptr != m_server)
  {
    m_server->setOnAcceptClientEventCallback(callbk, arg);
  }
}

/**
 * The server certificate file.
 */
bool TlsServerInterfaceImpl::setServerCertificatePath(const char *path)
{
  m_config.m_cert_path = (nullptr != path) ? path : "";
  return !m_config.m_cert_path.empty();
}

/**
 * The server private key file.
 */
bool TlsServerInterfaceImpl::setServerPrivateKeyPath(const char *path)
{
  m_config.m_key_path = (nullptr != path) ? path : "";
  return !m_config.m_key_path.empty();
}

/**
 * The authority client certificates are checked against.
 */
bool TlsServerInterfaceImpl::setClientCertificateAuthorityPath(const char *path)
{
  m_config.m_ca_path = (nullptr != path) ? path : "";
  m_config.m_verify_peer = !m_config.m_ca_path.empty();
  return m_config.m_verify_peer;
}

#endif
