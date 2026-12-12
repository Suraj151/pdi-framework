/************************** TLS Client Interface Impl **************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 12th Dec 2026
******************************************************************************/

#include "TlsClientInterfaceImpl.h"

#if defined(ENABLE_NETWORK_SERVICE)

#include <interface/pdi.h>

/**
 * Takes both parts and frees them with itself; either may be null, and then the
 * connection never comes up.
 */
TlsClientInterfaceImpl::TlsClientInterfaceImpl(iTcpClientInterface *stream, iSecureChannel *channel) :
  m_stream(stream),
  m_channel(channel),
  m_timeout(3000),
  m_handshakeAt(0),
  m_failed(PDI_OK),
  m_started(false),
  m_ready(false),
  m_peerClosed(false),
  m_request(false)
{
}

/**
 * Closes the connection and frees its parts.
 */
TlsClientInterfaceImpl::~TlsClientInterfaceImpl()
{
  close();
  pdiutil::safe_delete(m_channel);
  pdiutil::safe_delete(m_stream);
}

/**
 * Drops the session and its state, keeping the configuration.
 */
void TlsClientInterfaceImpl::dropSession()
{
  if (nullptr != m_channel)
  {
    m_channel->reset();
    m_channel->attach(nullptr);
  }
  m_started = false;
  m_ready = false;
  m_peerClosed = false;
  m_request = false;
  m_failed = PDI_OK;
}

/**
 * Moves the handshake on when it is not done yet; whether the channel is ready
 * for data.
 */
bool TlsClientInterfaceImpl::step()
{
  if (m_ready)
  {
    return true;
  }
  if (!m_started || PDI_OK != m_failed || nullptr == m_channel)
  {
    return false;
  }
  pdi_err_t rc = m_channel->handshake();
  if (PDI_OK == rc)
  {
    m_ready = true;
    m_handshakeAt = __i_dvc_ctrl.millis_now();
  }
  else if (PDI_ERR_AGAIN != rc)
  {
    m_failed = rc;
  }
  return m_ready;
}

/**
 * Connects the stream, then runs the client handshake, the whole within the
 * timeout; the peer name is the host unless one was set.
 */
int16_t TlsClientInterfaceImpl::connect(const uint8_t *host, uint16_t port)
{
  close();
  if (nullptr == m_stream || nullptr == m_channel || nullptr == host)
  {
    return PDI_ERR_STATE;
  }

  m_config.m_role = SECURE_ROLE_CLIENT;
  m_config.m_peer_name = m_sni.empty() ? pdiutil::string((const char *)host) : m_sni;
  pdi_err_t err = m_channel->configure(m_config);
  if (PDI_OK != err)
  {
    close();
    return err;
  }

  uint32_t start = __i_dvc_ctrl.millis_now();
  m_stream->setTimeout(m_timeout);
  int16_t rc = m_stream->connect(host, port);
  while (PDI_ERR_AGAIN == rc && m_stream->connected() <= 0 && (__i_dvc_ctrl.millis_now() - start) < m_timeout)
  {
    __i_dvc_ctrl.wait(1);
  }
  if (m_stream->connected() <= 0)
  {
    close();
    return (rc < 0 && PDI_ERR_AGAIN != rc) ? rc : PDI_ERR_TIMEOUT;
  }

  err = m_channel->attach(m_stream);
  if (PDI_OK != err)
  {
    close();
    return err;
  }

  m_started = true;
  while (!step() && PDI_OK == m_failed && (__i_dvc_ctrl.millis_now() - start) < m_timeout)
  {
    __i_dvc_ctrl.wait(1);
  }
  if (m_ready)
  {
    return 0;
  }
  err = (PDI_OK != m_failed) ? m_failed : PDI_ERR_TIMEOUT;
  close();
  return err;
}

/**
 * Serves a connection already up as the server side: the channel takes the
 * configuration and the handshake starts without waiting.
 */
pdi_err_t TlsClientInterfaceImpl::beginServer(const secure_config_t &config)
{
  if (nullptr == m_stream || nullptr == m_channel)
  {
    return PDI_ERR_STATE;
  }
  dropSession();
  m_config = config;
  m_config.m_role = SECURE_ROLE_SERVER;
  pdi_err_t err = m_channel->configure(m_config);
  if (PDI_OK == err)
  {
    err = m_channel->attach(m_stream);
  }
  if (PDI_OK != err)
  {
    return err;
  }
  m_started = true;
  step();
  return m_failed;
}

/**
 * Sends the close notice when the channel is up, then closes the stream.
 */
int16_t TlsClientInterfaceImpl::disconnect()
{
  if (m_ready && PDI_OK == m_failed && nullptr != m_channel)
  {
    m_channel->closeNotify();
  }
  dropSession();
  if (nullptr != m_stream)
  {
    m_stream->close();
  }
  return 0;
}

/**
 * The same as disconnect().
 */
int16_t TlsClientInterfaceImpl::close()
{
  return disconnect();
}

/**
 * Closes one side: the write side sends the close notice and ends the stream's
 * sending, the read side stops reading, both does the two.
 */
pdi_err_t TlsClientInterfaceImpl::shutdown(io_shut_t how)
{
  if (IO_SHUT_READ != how && IO_SHUT_WRITE != how && IO_SHUT_BOTH != how)
  {
    return PDI_ERR_INVALID_ARG;
  }
  if (nullptr == m_stream)
  {
    return NET_ERROR_NOT_CONNECTED;
  }
  if (IO_SHUT_READ != how && m_ready && PDI_OK == m_failed)
  {
    m_channel->closeNotify();
  }
  return m_stream->shutdown(how);
}

/**
 * Whether the connection is usable: a client once its handshake is done, a server
 * side from the start; either while the stream is up or plain data is left.
 */
int8_t TlsClientInterfaceImpl::connected()
{
  if (nullptr == m_stream || !m_started || PDI_OK != m_failed)
  {
    return 0;
  }
  bool ready = step();
  if (SECURE_ROLE_CLIENT == m_config.m_role && !ready)
  {
    return 0;
  }
  int32_t waiting = available();
  bool up = !m_peerClosed && m_stream->connected() > 0;
  return (up || waiting > 0) ? 1 : 0;
}

/**
 * What the connection is ready for now: readable with plain data or at its end,
 * writable while a write fits, hung up or failed as the stream or channel says.
 */
io_ready_t TlsClientInterfaceImpl::poll(io_ready_t events)
{
  io_ready_t ready = 0;
  if (nullptr == m_stream)
  {
    return IO_READY_HANGUP;
  }
  io_ready_t below = m_stream->poll(IO_READY_READ);
  bool ended = m_peerClosed || ((below & IO_READY_READ) && m_stream->available() <= 0);
  if ((events & IO_READY_READ) && (available() > 0 || ended || PDI_OK != m_failed))
  {
    ready |= IO_READY_READ;
  }
  if ((events & IO_READY_WRITE) && availableforwrite(1))
  {
    ready |= IO_READY_WRITE;
  }
  ready |= (below & (IO_READY_HANGUP | IO_READY_ERROR));
  if (PDI_OK != m_failed)
  {
    ready |= (IO_READY_HANGUP | IO_READY_ERROR);
  }
  return ready;
}

/**
 * Whether the peer has sent anything: before the handshake ends, what the stream
 * says; after it, data since, or still within TLS_REQUEST_WAIT_AFTER_HANDSHAKE_MS.
 */
bool TlsClientInterfaceImpl::hasReceived()
{
  if (nullptr == m_stream)
  {
    return false;
  }
  if (!step())
  {
    return m_stream->hasReceived();
  }
  return m_request || m_stream->available() > 0 || m_channel->pending() > 0 ||
         (__i_dvc_ctrl.millis_now() - m_handshakeAt) <= TLS_REQUEST_WAIT_AFTER_HANDSHAKE_MS;
}

/**
 * Writes plain bytes, waiting for room up to TCP_WRITE_DRAIN_TIMEOUT_MS where the
 * caller may wait; the count written.
 */
int32_t TlsClientInterfaceImpl::write(const uint8_t *c_str, uint32_t size)
{
  if (nullptr == c_str || 0 == size || !step() || PDI_OK != m_failed)
  {
    return 0;
  }
  uint32_t written = 0;
  uint32_t waited = 0;
  while (written < size)
  {
    int32_t rc = m_channel->write(c_str + written, size - written);
    if (rc > 0)
    {
      written += (uint32_t)rc;
      waited = 0;
      continue;
    }
    if (PDI_ERR_AGAIN == rc)
    {
      if (waited >= TCP_WRITE_DRAIN_TIMEOUT_MS || !__i_dvc_ctrl.canWait() || m_stream->connected() <= 0)
      {
        break;
      }
      __i_dvc_ctrl.wait(1);
      waited++;
      continue;
    }
    m_failed = (rc < 0) ? (pdi_err_t)rc : NET_ERROR_NOT_CONNECTED;
    break;
  }
  return (int32_t)written;
}

/**
 * Writes a read-only string, copied out a block at a time.
 */
int32_t TlsClientInterfaceImpl::write_ro(const char *c_str)
{
  if (nullptr == c_str)
  {
    return 0;
  }
  uint8_t buff[128] __attribute__ ((aligned(4)));
  uint32_t len = strlen_ro(c_str);
  uint32_t n = 0;
  while (n < len)
  {
    uint32_t to_write = pdistd::min((uint32_t)sizeof(buff), len - n);
    memcpy_ro(buff, c_str + n, to_write);
    int32_t written = write(buff, to_write);
    if (written <= 0)
    {
      break;
    }
    n += (uint32_t)written;
  }
  return (int32_t)n;
}

/**
 * Reads plain bytes that have arrived, up to size; 0 when none.
 */
int32_t TlsClientInterfaceImpl::read(uint8_t *buffer, uint32_t size)
{
  if (nullptr == buffer || 0 == size || !step() || PDI_OK != m_failed)
  {
    return 0;
  }
  int32_t rc = m_channel->read(buffer, size);
  if (rc > 0)
  {
    m_request = true;
    return rc;
  }
  if (0 == rc)
  {
    m_peerClosed = true;
  }
  else if (PDI_ERR_AGAIN != rc)
  {
    m_failed = (pdi_err_t)rc;
  }
  return 0;
}

/**
 * The plain bytes ready to read, decrypting what has arrived.
 */
int32_t TlsClientInterfaceImpl::available()
{
  if (!step() || PDI_OK != m_failed)
  {
    return 0;
  }
  uint32_t ready = m_channel->pending();
  if (ready > 0)
  {
    m_request = true;
  }
  return (int32_t)ready;
}

/**
 * Whether a write of size plain bytes fits the channel and the stream now.
 */
bool TlsClientInterfaceImpl::availableforwrite(uint32_t size)
{
  return step() && PDI_OK == m_failed && m_channel->writable(size);
}

/**
 * Pushes out what the stream holds to send; received data stays, since it is
 * part of the record stream.
 */
void TlsClientInterfaceImpl::flush(int16_t flushtype)
{
  if (nullptr != m_stream && IsFlushTx(flushtype))
  {
    m_stream->flush(FLUSH_TX);
  }
}

/**
 * The local address of the stream.
 */
ipaddress_t TlsClientInterfaceImpl::getLocalIp() const
{
  return (nullptr != m_stream) ? m_stream->getLocalIp() : ipaddress_t(0, 0, 0, 0);
}

/**
 * The local port of the stream.
 */
uint16_t TlsClientInterfaceImpl::getLocalPort() const
{
  return (nullptr != m_stream) ? m_stream->getLocalPort() : 0;
}

/**
 * The remote address of the stream.
 */
ipaddress_t TlsClientInterfaceImpl::getRemoteIp() const
{
  return (nullptr != m_stream) ? m_stream->getRemoteIp() : ipaddress_t(0, 0, 0, 0);
}

/**
 * The remote port of the stream.
 */
uint16_t TlsClientInterfaceImpl::getRemotePort() const
{
  return (nullptr != m_stream) ? m_stream->getRemotePort() : 0;
}

/**
 * Keep-alive on the stream.
 */
bool TlsClientInterfaceImpl::setKeepAlive(uint16_t idleTime, uint16_t interval, uint16_t count)
{
  return (nullptr != m_stream) && m_stream->setKeepAlive(idleTime, interval, count);
}

/**
 * No-delay on the stream.
 */
void TlsClientInterfaceImpl::setNoDelay(bool noDelay)
{
  if (nullptr != m_stream)
  {
    m_stream->setNoDelay(noDelay);
  }
}

/**
 * How long connect() waits for the connection and its handshake, in milliseconds.
 */
void TlsClientInterfaceImpl::setTimeout(uint32_t timeout)
{
  m_timeout = timeout;
}

/**
 * The trust anchors the server is checked against.
 */
bool TlsClientInterfaceImpl::setCertificateAuthorityPath(const char *path)
{
  m_config.m_ca_path = (nullptr != path) ? path : "";
  return !m_config.m_ca_path.empty();
}

/**
 * The certificate this client presents, for mutual TLS.
 */
bool TlsClientInterfaceImpl::setClientCertificatePath(const char *path)
{
  m_config.m_cert_path = (nullptr != path) ? path : "";
  return !m_config.m_cert_path.empty();
}

/**
 * The private key of the client certificate.
 */
bool TlsClientInterfaceImpl::setClientPrivateKeyPath(const char *path)
{
  m_config.m_key_path = (nullptr != path) ? path : "";
  return !m_config.m_key_path.empty();
}

/**
 * The name sent in the handshake and checked against the server certificate.
 */
void TlsClientInterfaceImpl::setSNIHostname(const char *hostname)
{
  m_sni = (nullptr != hostname) ? hostname : "";
}

/**
 * Whether the server certificate is checked.
 */
void TlsClientInterfaceImpl::setVerifyPeer(bool verify)
{
  m_config.m_verify_peer = verify;
}

#endif
