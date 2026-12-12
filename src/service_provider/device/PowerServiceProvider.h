/***************************** Power Service **********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Runs the device on the power profile its config names and lets a user change
the processor clock, the radio's power saving and its transmit power, or put
the device to sleep for a time. Every setting is read from the service's config
file, and the balanced profile it starts from leaves the device as it would run
without the service.

Author          : Suraj I.
created Date    : 20th Nov 2026
******************************************************************************/

#ifndef _POWER_SERVICE_PROVIDER_H_
#define _POWER_SERVICE_PROVIDER_H_

#include <service_provider/ServiceProvider.h>

#ifdef ENABLE_POWER_SERVICE

class PowerServiceProvider : public ServiceProvider
{

public:

  /**
   * Constructor.
   */
  PowerServiceProvider();

  /**
   * Destructor.
   */
  ~PowerServiceProvider();

  /**
   * Takes the clock the device was built for and applies the profile and the
   * settings the config file holds.
   */
  pdi_err_t initService(void *arg = nullptr) override;

  /**
   * Puts the device back on the clock it was built for with the radio always on,
   * before the service stops.
   */
  pdi_err_t deinitService() override;

  /**
   * Returns the members to the values the constructor gave them.
   */
  void resetServiceState() override;

  /**
   * The profile in use, one of POWER_PROFILE_*.
   */
  uint8_t profile() const;

  /**
   * Applies a profile's clock and radio saving, and writes it to the config file
   * when keep is set so it holds across a restart.
   */
  pdi_err_t setProfile(uint8_t profile, bool keep);

  /**
   * Runs the processor at a clock the port lists, written to the config file
   * when keep is set.
   */
  pdi_err_t setCpu(uint16_t mhz, bool keep);

  /**
   * Sets the radio's power saving to one of WIFI_RADIO_SAVE_*, written to the
   * config file when keep is set.
   */
  pdi_err_t setRadio(uint8_t level, bool keep);

  /**
   * The radio's power saving in use, one of WIFI_RADIO_SAVE_*.
   */
  uint8_t radio();

  /**
   * Sets the radio's transmit power in dBm, written to the config file when keep
   * is set.
   */
  pdi_err_t setTxPower(uint32_t dbm, bool keep);

  /**
   * Adds one hold, which keeps the device from being put to sleep without force.
   */
  void hold();

  /**
   * Takes one hold away, false when none is held.
   */
  bool release();

  /**
   * How many holds are kept.
   */
  uint8_t holds() const;

  /**
   * Stops the processor with memory kept for the seconds given, telling every
   * listener before it sleeps and after it wakes.
   */
  pdi_err_t standby(uint32_t seconds);

  /**
   * Whether the device can be powered down now: PDI_ERR_NOT_SUPPORTED where the
   * port has no off, PDI_ERR_STATE where its wake needs a wire the config file
   * does not say is there.
   */
  pdi_err_t offReady();

  /**
   * Powers the device down for the seconds given, waking as a boot; refused on a
   * board whose wake needs a wire the config file does not say is there.
   */
  pdi_err_t off(uint32_t seconds);

  /**
   * Puts a profile's name into out.
   */
  static void profileName(uint8_t profile, pdiutil::string &out);

  /**
   * Reads a profile's name into one of POWER_PROFILE_*, false for a name that is
   * not a profile.
   */
  static bool profileFromName(const char *name, uint8_t &out);

  /**
   * Puts the name of a radio power saving level into out.
   */
  static void radioName(uint8_t level, pdiutil::string &out);

  /**
   * Reads a radio power saving level's name into one of WIFI_RADIO_SAVE_*, false
   * for a name that is not one.
   */
  static bool radioFromName(const char *name, uint8_t &out);

  /**
   * Puts the name of the reason the device came up into out.
   */
  static void wakeName(power_wake_cause_t cause, pdiutil::string &out);

private:

  /**
   * Applies the profile the config file names, then each setting it overrides.
   */
  void applyConfig();

  /**
   * Writes one setting, named by a read only key, to the config file, logging
   * when it cannot be kept.
   */
  void keepSetting(const char *key, const char *value);

  /**
   * Writes the profile to the config file in place of the clock and radio settings
   * that would override it, keeping every other setting.
   */
  void keepProfile(uint8_t profile);

  /**
   * Makes the config file, with the balanced profile in it, where there is none.
   */
  bool ensureFile(const pdiutil::string &path);

  /**
   * Whether the config file says the wire a deep sleep wakes through is fitted.
   */
  bool offWired();

  uint16_t m_boot_mhz;
  uint8_t m_profile;
  uint8_t m_holds;
};

extern PowerServiceProvider __power_service;

#endif

#endif
