/************************* TLS Server Interface *******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 2nd June 2026
******************************************************************************/
#ifndef _TLS_SERVER_INTERFACE_H_
#define _TLS_SERVER_INTERFACE_H_

#include "esp8266.h"
#include "TcpServerInterface.h"
#include "TlsClientInterface.h"
#include <interface/pdi/impl/middlewares/TlsServerInterfaceImpl.h>

/**
 * @class TlsServerInterface
 * @brief This port's TLS server: the common TLS server over this port's TCP server,
 *        serving each connection as this port's TLS client.
 */
class TlsServerInterface : public TlsServerInterfaceImpl {
public:
    /**
     * @brief Starts closed, with a TCP server of its own.
     */
    TlsServerInterface() : TlsServerInterfaceImpl(pdiutil::safe_new<TcpServerInterface>()) {}

protected:
    /**
     * @brief This port's TLS client for one accepted connection, taking it over.
     * @param stream The accepted connection.
     * @return The client, or null when it cannot be made.
     */
    TlsClientInterfaceImpl *makeClient(iTcpClientInterface *stream) override {
        return pdiutil::safe_new<TlsClientInterface>(stream);
    }
};

#endif // _TLS_SERVER_INTERFACE_H_
