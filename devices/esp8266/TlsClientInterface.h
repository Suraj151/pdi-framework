/************************* TLS Client Interface *******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 2nd June 2026
******************************************************************************/
#ifndef _TLS_CLIENT_INTERFACE_H_
#define _TLS_CLIENT_INTERFACE_H_

#include "esp8266.h"
#include "TcpClientInterface.h"
#include "SecureChannel.h"
#include <interface/pdi/impl/middlewares/TlsClientInterfaceImpl.h>

/**
 * @class TlsClientInterface
 * @brief This port's TLS client: the common TLS client over this port's TCP client and
 *        its secure channel.
 */
class TlsClientInterface : public TlsClientInterfaceImpl {
public:
    /**
     * @brief Starts unconnected, with a TCP client and a secure channel of its own.
     */
    TlsClientInterface() :
        TlsClientInterfaceImpl(pdiutil::safe_new<TcpClientInterface>(), pdiutil::safe_new<SecureChannel>()) {}

    /**
     * @brief Serves a connection a server accepted, with a secure channel of its own.
     * @param stream The accepted connection, taken over.
     */
    explicit TlsClientInterface(iTcpClientInterface *stream) :
        TlsClientInterfaceImpl(stream, pdiutil::safe_new<SecureChannel>()) {}
};

#endif // _TLS_CLIENT_INTERFACE_H_
