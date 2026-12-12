/***************************** Instance Interface *****************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 1st Jan 2024
******************************************************************************/

#ifndef _ESP32_INSTANCE_INTERFACE_H_
#define _ESP32_INSTANCE_INTERFACE_H_

#include "esp32.h"
#include <interface/interface_includes.h>
/**
 * InstanceInterface class
 */
class InstanceInterface: public iInstanceInterface
{

public:
  /**
   * InstanceInterface constructor.
   */
  InstanceInterface();

  /**
   * InstanceInterface destructor.
   */
  ~InstanceInterface();

  iUtilityInterface& getUtilityInstance() override;
  /**
   * The port's cipher engine, nullptr where the port has none and the framework's
   * own software does all the work.
   */
  iCryptoInterface* getCryptoInstance() override;
  #ifdef ENABLE_NETWORK_SERVICE
  iTcpServerInterface* getNewTcpServerInstance() override;
  iTcpClientInterface* getNewTcpClientInstance() override;
  iUdpInterface* getNewUdpInstance() override;
  #endif
  #ifdef ENABLE_TLS_SERVICE
  iTlsServerInterface* getNewTlsServerInstance() override;
  iTlsClientInterface* getNewTlsClientInstance() override;
  #endif
  #ifdef ENABLE_CONTEXTUAL_EXECUTION
  iMutex* getNewPreemptiveMutexInstance() override;
  #endif
  iFileSystemInterface& getFileSystemInstance() override;
};

#endif
