/******************************* UDP Interface *******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 25th July 2026
******************************************************************************/

#ifndef _ESP8266_UDP_INTERFACE_H_
#define _ESP8266_UDP_INTERFACE_H_

#include "esp8266.h"
#include <interface/pdi/impl/middlewares/lwip/LwipUdpInterfaceImpl.h>

/**
 * @class UdpInterface
 * @brief This port's UDP socket: the lwIP family socket under this port's lwIP lock.
 */
class UdpInterface : public LwipUdpInterfaceImpl {
};

#endif
