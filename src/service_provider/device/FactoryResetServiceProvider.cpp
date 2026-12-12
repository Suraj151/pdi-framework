/****************************** Reset Factory ********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 1st June 2019
******************************************************************************/
#include "FactoryResetServiceProvider.h"

/**
 * DeviceFactoryReset constructor
 */
DeviceFactoryReset::DeviceFactoryReset() : m_flash_key_pressed(0), ServiceProvider(SERVICE_FACTORY, RODT_ATTR("FactoryReset"))
{
}

/**
 * DeviceFactoryReset destructor
 */
DeviceFactoryReset::~DeviceFactoryReset()
{
}

/**
 * initialize the service
 */
pdi_err_t DeviceFactoryReset::initService(void *arg)
{
  this->serviceSetInterval([&](){
    this->check_device_factory_request();
  }, MILLISECOND_DURATION_1000, __i_dvc_ctrl.millis_now());

  return ServiceProvider::initService(arg);
}

/**
 * this function perform the factory reset operation.
 * it also performs the essential functionality registered as to be done
 * before device reset
 */
void DeviceFactoryReset::factory_reset()
{
  this->clear_device_state();
  __i_dvc_ctrl.resetDevice();
}

/**
 * Returns the device to what a first flash leaves: services told, the radio's
 * stored settings erased, the root filesystem made empty.
 */
void DeviceFactoryReset::clear_device_state()
{
  __utl_event.execute_event(EVENT_FACTORY_RESET);
  __i_dvc_ctrl.wait(200);
  __i_dvc_ctrl.eraseConfig();
  #ifdef ENABLE_STORAGE_SERVICE
  pdi_err_t wiped = __i_fs.wipe();
  if (PDI_OK != wiped) {
    LogE("factory reset could not empty the filesystem: %d\n", (int)wiped);
  }
  #endif
}

/**
 * reset device to default configs on device factory requested
 */
void DeviceFactoryReset::check_device_factory_request()
{
  if( __i_dvc_ctrl.isDeviceFactoryRequested() )
  {
      LogI("requested factory reset !\n");
      this->factory_reset();
  }
}

DeviceFactoryReset __factory_reset;
