/*************************** Power Utility Interface ***************************
This file is part of the PDI stack.

This is free software. You can redistribute it and/or modify it but without any
warranty.

The raw power calls a port provides: processor clock, light and deep sleep with
their wake sources, the reason the device last came up, supply and pin voltage,
and words kept across a deep sleep. A port without a feature still implements
its call and answers that it is not supported.

Author          : Suraj I.
Created Date    : 20th Nov 2026
******************************************************************************/

#ifndef _I_POWER_UTIL_INTERFACE_H_
#define _I_POWER_UTIL_INTERFACE_H_

#include "DataTypeDef.h"

class iPowerUtilInterface
{

public:

  /**
   * Destructor.
   */
  virtual ~iPowerUtilInterface() {}

  /**
   * What this port can do about power, as POWER_CAP_* bits; a call whose bit is
   * clear answers PDI_ERR_NOT_SUPPORTED.
   */
  virtual uint16_t power_capabilities() = 0;

  /**
   * Fills mhz with the processor clocks the port can run at, fastest first, up to
   * max of them, and returns how many it filled.
   */
  virtual uint8_t cpu_frequencies(uint16_t *mhz, uint8_t max) = 0;

  /**
   * The processor clock the port runs at now, in MHz.
   */
  virtual uint16_t cpu_frequency() = 0;

  /**
   * Runs the processor at one of the clocks cpu_frequencies lists; any other is
   * refused as an invalid argument.
   */
  virtual pdi_err_t set_cpu_frequency(uint16_t mhz) = 0;

  /**
   * Stops the processor with memory kept until a wake source the request names
   * fires, then returns; a request that names none is refused.
   */
  virtual pdi_err_t light_sleep(const power_wake_t &wake) = 0;

  /**
   * Powers down until a wake source the request names fires, waking as a boot;
   * returns only when the sleep could not start.
   */
  virtual pdi_err_t deep_sleep(const power_wake_t &wake) = 0;

  /**
   * Why the device last came up, from power-on to a wake out of deep sleep.
   */
  virtual power_wake_cause_t wake_cause() = 0;

  /**
   * The voltage the device itself runs on in millivolts, 0 where the port cannot
   * measure it.
   */
  virtual uint32_t supply_millivolts() = 0;

  /**
   * The voltage on an analog pin in millivolts, 0 where the pin cannot be read.
   */
  virtual uint32_t pin_millivolts(gpio_id_t pin) = 0;

  /**
   * Reads one of POWER_RETAIN_SLOTS words kept across a deep sleep; false where
   * the slot is out of range or the port keeps none.
   */
  virtual bool retain_read(uint8_t slot, uint32_t &value) = 0;

  /**
   * Stores one of POWER_RETAIN_SLOTS words kept across a deep sleep; false where
   * the slot is out of range or the port keeps none.
   */
  virtual bool retain_write(uint8_t slot, uint32_t value) = 0;
};

#endif
