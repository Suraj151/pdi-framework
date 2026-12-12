/********************** Mock Portable Device Interface ************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 1st Jan 2024
******************************************************************************/

#ifndef _PDI_HOST_PORTABLE_DEVICE_INTERFACE_H_
#define _PDI_HOST_PORTABLE_DEVICE_INTERFACE_H_

#include "DatabaseInterface.h"
#include "DeviceControlInterface.h"
#ifdef ENABLE_WIFI_SERVICE
#include "WiFiInterface.h"
#include "HttpServerInterface.h"
#endif
// the storage layer stamps file times through the ntp interface and the clock
// reads it, so it comes along wherever the port has one at all
#ifdef DEVICE_SUPPORTS_NTP
#include "NtpInterface.h"
#endif
#ifdef ENABLE_NETWORK_SERVICE
#include "PingInterface.h"
#include "TcpClientInterface.h"
#include "TcpServerInterface.h"
#include "UdpInterface.h"
#endif
#ifdef ENABLE_SERIAL_SERVICE
#include "SerialInterface.h"
#endif
#ifdef ENABLE_STORAGE_SERVICE
#include "StorageInterface.h"
#include "FileSystemInterface.h"
#endif
#include "InstanceInterface.h"
#ifdef ENABLE_CONTEXTUAL_EXECUTION
#include "threading/Cooperative.h"
#include "threading/Preemptive.h"
#include "threading/PreemptiveMutex.h"
#endif

#endif  // _PDI_HOST_PORTABLE_DEVICE_INTERFACE_H_
