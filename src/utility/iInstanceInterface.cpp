/****************************** Instance Interface *****************************
This file is part of the PDI stack.

This is free software. You can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
Created Date    : 31st Aug 2026
******************************************************************************/

#include "iInstanceInterface.h"
#include <interface/pdi/middlewares/iClientInterface.h>
#include <interface/pdi/impl/threading/CooperativeConditionVarImpl.h>

#ifdef ENABLE_NETWORK_SERVICE

#include "DataTypeDef.h"
#include <config/Config.h>
#include <interface/pdi/modules/storage/iFileSystemInterface.h>

/**
 * The one outbound client the services share, built on first call and kept, so
 * a service can source it instead of being handed it.
 */
iTcpClientInterface* iInstanceInterface::getSharedTcpClientInstance()
{
#ifdef ENABLE_CONTEXTUAL_EXECUTION
  iTcpClientInterface *made = __atomic_load_n(&m_shared_tcp_client, __ATOMIC_ACQUIRE);
  if (nullptr == made) {
    iTcpClientInterface *fresh = getNewTcpClientInstance();
    CRITICAL_SECTION_ENTER
    made = __atomic_load_n(&m_shared_tcp_client, __ATOMIC_ACQUIRE);
    if (nullptr == made) {
      __atomic_store_n(&m_shared_tcp_client, fresh, __ATOMIC_RELEASE);
      made = fresh;
      fresh = nullptr;
    }
    CRITICAL_SECTION_EXIT
    pdiutil::safe_delete(fresh);
  }
  return made;
#else
  if (nullptr == m_shared_tcp_client) {
    m_shared_tcp_client = getNewTcpClientInstance();
  }

  return m_shared_tcp_client;
#endif
}

/**
 * Releases the shared client, for the stack shutting down; a service that stops
 * leaves it for the services still running.
 */
void iInstanceInterface::releaseSharedTcpClientInstance()
{
  pdiutil::safe_delete(m_shared_tcp_client);
}

#ifdef ENABLE_TLS_SERVICE

/**
 * The one outbound TLS client the services share, built on first call and kept;
 * it verifies the server whenever a CA bundle is installed, and only then.
 */
iTlsClientInterface* iInstanceInterface::getSharedTlsClientInstance()
{
#ifdef ENABLE_CONTEXTUAL_EXECUTION
  if (nullptr == __atomic_load_n(&m_shared_tls_client, __ATOMIC_ACQUIRE)) {
    iTlsClientInterface *fresh = getNewTlsClientInstance();
    CRITICAL_SECTION_ENTER
    if (nullptr == __atomic_load_n(&m_shared_tls_client, __ATOMIC_ACQUIRE)) {
      __atomic_store_n(&m_shared_tls_client, fresh, __ATOMIC_RELEASE);
      fresh = nullptr;
    }
    CRITICAL_SECTION_EXIT
    pdiutil::safe_delete(fresh);
  }
#else
  if (nullptr == m_shared_tls_client) {
    m_shared_tls_client = getNewTlsClientInstance();
  }
#endif

  if (nullptr != m_shared_tls_client && m_shared_tls_client->isSecure()) {
    bool trusted = false;
#ifdef ENABLE_STORAGE_SERVICE
    pdiutil::string cabundle = CHARPTR_WRAP(TLS_DEFAULT_OUTBOUND_CA_BUNDLE_PATH);
    trusted = getFileSystemInstance().isFileExist(cabundle.c_str()) &&
              m_shared_tls_client->setCertificateAuthorityPath(cabundle.c_str());
#endif
    m_shared_tls_client->setVerifyPeer(trusted);
  }

  return m_shared_tls_client;
}

/**
 * Releases the shared TLS client, for the stack shutting down; a service that
 * stops leaves it for the services still running.
 */
void iInstanceInterface::releaseSharedTlsClientInstance()
{
  pdiutil::safe_delete(m_shared_tls_client);
}

#endif

#endif

/**
 * The shared client that carries the named protocol, null where this build
 * has none of that kind.
 */
iClientInterface* iInstanceInterface::getSharedClientForScheme(protocol_scheme_t scheme)
{
  switch (scheme) {

#ifdef ENABLE_NETWORK_SERVICE
    case PROTO_SCHEME_HTTP:
    case PROTO_SCHEME_MQTT:
    case PROTO_SCHEME_SMTP:
      return getSharedTcpClientInstance();
#endif

#ifdef ENABLE_TLS_SERVICE
    case PROTO_SCHEME_HTTPS:
    case PROTO_SCHEME_MQTTS:
    case PROTO_SCHEME_SMTPS:
      return getSharedTlsClientInstance();
#endif

    default:
      break;
  }

  return nullptr;
}

#ifdef ENABLE_CONTEXTUAL_EXECUTION
/**
 * A condition variable for cooperative tasks: the framework's own, which a
 * port may replace with one its kernel provides.
 */
iConditionVar* iInstanceInterface::getNewCooperativeConditionVarInstance()
{
  return pdiutil::safe_new<CooperativeConditionVarImpl>();
}
#endif
