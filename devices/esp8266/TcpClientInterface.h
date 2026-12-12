/************************* TCP Client Interface *******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 1st May 2025
******************************************************************************/
#ifndef _TCP_CLIENT_INTERFACE_H_
#define _TCP_CLIENT_INTERFACE_H_

#include "esp8266.h"
#include <interface/pdi/impl/middlewares/lwip/LwipTcpClientInterfaceImpl.h>

/**
 * @class TcpClientInterface
 * @brief This port's TCP connection: the lwIP family client, keeping the received
 *        chain as the stack delivers it and resolving names with its asynchronous lookup.
 */
class TcpClientInterface : public LwipTcpClientInterfaceImpl {
public:
    /**
     * @brief Starts unconnected.
     */
    TcpClientInterface() {}

    /**
     * @brief Takes over a connection a listener accepted.
     * @param pcb The accepted connection.
     */
    explicit TcpClientInterface(struct tcp_pcb *pcb) : LwipTcpClientInterfaceImpl(pcb) {}
};

#endif // _TCP_CLIENT_INTERFACE_H_
