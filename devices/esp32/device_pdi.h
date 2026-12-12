/********************* ESP32 Portable Device Interface ************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 1st Jan 2024
******************************************************************************/

#ifndef _ESP32_PORTABLE_DEVICE_INTERFACE_H_
#define _ESP32_PORTABLE_DEVICE_INTERFACE_H_

#include "DatabaseInterface.h"
#include "DeviceControlInterface.h"
#ifdef ENABLE_WIFI_SERVICE
#include "WiFiInterface.h"
#include "HttpServerInterface.h"
#endif
#ifdef DEVICE_SUPPORTS_NTP
#include "NtpInterface.h"
#endif
#ifdef ENABLE_NETWORK_SERVICE
#include "PingInterface.h"
#include "TcpClientInterface.h"
#include "TcpServerInterface.h"
#include "UdpInterface.h"
#endif
#ifdef ENABLE_TLS_SERVICE
#include "SecureChannel.h"
#include "TlsClientInterface.h"
#include "TlsServerInterface.h"
#endif
#ifdef ENABLE_TLS_CERT_GENERATION
#include "TlsCertProvisioner.h"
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

#endif  // _ESP32_PORTABLE_DEVICE_INTERFACE_H_
