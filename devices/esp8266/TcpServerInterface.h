/************************* TCP Server Interface *******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 1st May 2025
******************************************************************************/

#ifndef _TCP_SERVER_INTERFACE_H_
#define _TCP_SERVER_INTERFACE_H_

#include "esp8266.h"
#include "TcpClientInterface.h"
#include <interface/pdi/impl/middlewares/lwip/LwipTcpServerInterfaceImpl.h>

/**
 * @class TcpServerInterface
 * @brief This port's TCP server: the lwIP family server handing out this port's
 *        TCP clients.
 */
class TcpServerInterface : public LwipTcpServerInterfaceImpl {
protected:
    /**
     * @brief Builds this port's TCP client over a connection just taken.
     */
    iClientInterface *makeClient(struct tcp_pcb *pcb) override { return pdiutil::safe_new<TcpClientInterface>(pcb); }
};

#endif
