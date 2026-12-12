/***************************** Instance Interface *****************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 1st Jan 2024
******************************************************************************/

#include "InstanceInterface.h"
#ifdef ENABLE_CONTEXTUAL_EXECUTION
#include "threading/PreemptiveMutex.h"
#endif
#include "DeviceControlInterface.h"
#include "CryptoInterface.h"
#ifdef ENABLE_NETWORK_SERVICE
#include "TcpServerInterface.h"
#include "TcpClientInterface.h"
#include "UdpInterface.h"
#endif
#ifdef ENABLE_TLS_SERVICE
#include "TlsServerInterface.h"
#include "TlsClientInterface.h"
#endif
#include "FileSystemInterface.h"

/**
 * InstanceInterface constructor.
 */
InstanceInterface::InstanceInterface(){
}

/**
 * InstanceInterface destructor.
 */
InstanceInterface::~InstanceInterface(){
}

iUtilityInterface &InstanceInterface::getUtilityInstance()
{
    return __i_dvc_ctrl;
}

/**
 * The port's cipher engine, nullptr where the port has none and the framework's
 * own software does all the work.
 */
iCryptoInterface *InstanceInterface::getCryptoInstance()
{
    return &__i_crypto;
}

#ifdef ENABLE_NETWORK_SERVICE
iTcpServerInterface *InstanceInterface::getNewTcpServerInstance()
{
    return pdiutil::safe_new<TcpServerInterface>();
}

iTcpClientInterface *InstanceInterface::getNewTcpClientInstance()
{
    return pdiutil::safe_new<TcpClientInterface>();
}

iUdpInterface *InstanceInterface::getNewUdpInstance()
{
    return pdiutil::safe_new<UdpInterface>();
}
#endif

#ifdef ENABLE_TLS_SERVICE
iTlsServerInterface *InstanceInterface::getNewTlsServerInstance()
{
    return pdiutil::safe_new<TlsServerInterface>();
}

iTlsClientInterface *InstanceInterface::getNewTlsClientInstance()
{
    return pdiutil::safe_new<TlsClientInterface>();
}
#endif

#ifdef ENABLE_CONTEXTUAL_EXECUTION
iMutex *InstanceInterface::getNewPreemptiveMutexInstance()
{
    return pdiutil::safe_new<PreemptiveMutex>();
}

#endif

iFileSystemInterface &InstanceInterface::getFileSystemInstance()
{
    return __i_fs;
}

InstanceInterface __i_instance;
