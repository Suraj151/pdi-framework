/***************************** Power Service **********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 20th Nov 2026
******************************************************************************/

#include "PowerServiceProvider.h"

#ifdef ENABLE_POWER_SERVICE

#include <interface/pdi.h>
#include <helpers/ConfigHelper.h>
#include <utility/EventUtil.h>

/**
 * Constructor.
 */
PowerServiceProvider::PowerServiceProvider() : ServiceProvider(SERVICE_POWER, RODT_ATTR("POWER")),
                                               m_boot_mhz(0),
                                               m_profile(POWER_PROFILE_BALANCED),
                                               m_holds(0)
{
}

/**
 * Destructor.
 */
PowerServiceProvider::~PowerServiceProvider()
{
}

/**
 * Takes the clock the device was built for and applies the profile and the
 * settings the config file holds.
 */
pdi_err_t PowerServiceProvider::initService(void *arg)
{
  if (0 == m_boot_mhz)
  {
    m_boot_mhz = __i_dvc_ctrl.cpu_frequency();
  }
#ifdef ENABLE_STORAGE_SERVICE
  pdiutil::string path;
  getServiceConfigPath(path);
  ensureFile(path);
#endif
  applyConfig();
  return ServiceProvider::initService(arg);
}

/**
 * Puts the device back on the clock it was built for with the radio always on,
 * before the service stops.
 */
pdi_err_t PowerServiceProvider::deinitService()
{
  if (0 != m_boot_mhz && m_boot_mhz != __i_dvc_ctrl.cpu_frequency())
  {
    __i_dvc_ctrl.set_cpu_frequency(m_boot_mhz);
  }
#ifdef ENABLE_WIFI_SERVICE
  if (WIFI_RADIO_SAVE_NONE != __i_wifi.getSleepMode())
  {
    __i_wifi.setSleepMode(WIFI_RADIO_SAVE_NONE);
  }
#endif
  return PDI_OK;
}

/**
 * Returns the members to the values the constructor gave them.
 */
void PowerServiceProvider::resetServiceState()
{
  m_boot_mhz = 0;
  m_profile = POWER_PROFILE_BALANCED;
  m_holds = 0;
}

/**
 * The profile in use, one of POWER_PROFILE_*.
 */
uint8_t PowerServiceProvider::profile() const
{
  return m_profile;
}

/**
 * Applies a profile's clock and radio saving, and writes it to the config file
 * when keep is set so it holds across a restart.
 */
pdi_err_t PowerServiceProvider::setProfile(uint8_t profile, bool keep)
{
  if (profile > POWER_PROFILE_SAVER)
  {
    return PDI_ERR_INVALID_ARG;
  }

  if (0 != (__i_dvc_ctrl.power_capabilities() & POWER_CAP_CPU_FREQ))
  {
    uint16_t clocks[POWER_FREQ_MAX];
    uint8_t count = __i_dvc_ctrl.cpu_frequencies(clocks, POWER_FREQ_MAX);
    uint16_t want = m_boot_mhz;
    if (count > 0 && POWER_PROFILE_PERFORMANCE == profile)
    {
      want = clocks[0];
    }
    else if (count > 0 && POWER_PROFILE_SAVER == profile)
    {
      want = clocks[count - 1];
    }
    if (0 != want && want != __i_dvc_ctrl.cpu_frequency())
    {
      pdi_err_t set = __i_dvc_ctrl.set_cpu_frequency(want);
      if (PDI_OK != set)
      {
        return set;
      }
    }
  }

#ifdef ENABLE_WIFI_SERVICE
  uint8_t level = (POWER_PROFILE_SAVER == profile) ? WIFI_RADIO_SAVE_MIN : WIFI_RADIO_SAVE_NONE;
  if (level != __i_wifi.getSleepMode() && !__i_wifi.setSleepMode(level))
  {
    return PDI_ERR_IO;
  }
#endif

  m_profile = profile;
  if (keep)
  {
    keepProfile(profile);
  }
  return PDI_OK;
}

/**
 * Runs the processor at a clock the port lists, written to the config file
 * when keep is set.
 */
pdi_err_t PowerServiceProvider::setCpu(uint16_t mhz, bool keep)
{
  pdi_err_t set = __i_dvc_ctrl.set_cpu_frequency(mhz);
  if (PDI_OK == set && keep)
  {
    char text[8];
    Uint32ToString(mhz, text, sizeof(text));
    keepSetting(RODT_ATTR(POWER_KEY_CPU), text);
  }
  return set;
}

/**
 * Sets the radio's power saving to one of WIFI_RADIO_SAVE_*, written to the
 * config file when keep is set.
 */
pdi_err_t PowerServiceProvider::setRadio(uint8_t level, bool keep)
{
#ifdef ENABLE_WIFI_SERVICE
  if (level > WIFI_RADIO_SAVE_MAX)
  {
    return PDI_ERR_INVALID_ARG;
  }
  if (!__i_wifi.setSleepMode(level))
  {
    return PDI_ERR_NOT_SUPPORTED;
  }
  if (keep)
  {
    pdiutil::string name;
    radioName(level, name);
    keepSetting(RODT_ATTR(POWER_KEY_RADIO), name.c_str());
  }
  return PDI_OK;
#else
  return PDI_ERR_NOT_SUPPORTED;
#endif
}

/**
 * The radio's power saving in use, one of WIFI_RADIO_SAVE_*.
 */
uint8_t PowerServiceProvider::radio()
{
#ifdef ENABLE_WIFI_SERVICE
  return __i_wifi.getSleepMode();
#else
  return WIFI_RADIO_SAVE_NONE;
#endif
}

/**
 * Sets the radio's transmit power in dBm, written to the config file when keep
 * is set.
 */
pdi_err_t PowerServiceProvider::setTxPower(uint32_t dbm, bool keep)
{
#ifdef ENABLE_WIFI_SERVICE
  if (dbm > POWER_TX_DBM_MAX)
  {
    return PDI_ERR_INVALID_ARG;
  }
  __i_wifi.setOutputPower((float)dbm);
  if (keep)
  {
    char text[8];
    Uint32ToString(dbm, text, sizeof(text));
    keepSetting(RODT_ATTR(POWER_KEY_TX), text);
  }
  return PDI_OK;
#else
  return PDI_ERR_NOT_SUPPORTED;
#endif
}

/**
 * Adds one hold, which keeps the device from being put to sleep without force.
 */
void PowerServiceProvider::hold()
{
  if (m_holds < 0xFF)
  {
    m_holds++;
  }
}

/**
 * Takes one hold away, false when none is held.
 */
bool PowerServiceProvider::release()
{
  if (0 == m_holds)
  {
    return false;
  }
  m_holds--;
  return true;
}

/**
 * How many holds are kept.
 */
uint8_t PowerServiceProvider::holds() const
{
  return m_holds;
}

/**
 * Stops the processor with memory kept for the seconds given, telling every
 * listener before it sleeps and after it wakes.
 */
pdi_err_t PowerServiceProvider::standby(uint32_t seconds)
{
  if (0 == (__i_dvc_ctrl.power_capabilities() & POWER_CAP_STANDBY))
  {
    return PDI_ERR_NOT_SUPPORTED;
  }
  if (0 == seconds || seconds > POWER_SLEEP_MAX_S)
  {
    return PDI_ERR_INVALID_ARG;
  }
  power_wake_t wake;
  wake.m_timer_ms = seconds * 1000;
  __utl_event.execute_event(EVENT_POWER_SUSPEND);
  pdi_err_t slept = __i_dvc_ctrl.light_sleep(wake);
  __utl_event.execute_event(EVENT_POWER_RESUME);
  return slept;
}

/**
 * Whether the device can be powered down now: PDI_ERR_NOT_SUPPORTED where the
 * port has no off, PDI_ERR_STATE where its wake needs a wire the config file
 * does not say is there.
 */
pdi_err_t PowerServiceProvider::offReady()
{
  uint16_t caps = __i_dvc_ctrl.power_capabilities();
  if (0 == (caps & POWER_CAP_OFF))
  {
    return PDI_ERR_NOT_SUPPORTED;
  }
  if (0 != (caps & POWER_CAP_OFF_NEEDS_WIRE) && !offWired())
  {
    return PDI_ERR_STATE;
  }
  return PDI_OK;
}

/**
 * Powers the device down for the seconds given, waking as a boot; refused on a
 * board whose wake needs a wire the config file does not say is there.
 */
pdi_err_t PowerServiceProvider::off(uint32_t seconds)
{
  pdi_err_t ready = offReady();
  if (PDI_OK != ready)
  {
    return ready;
  }
  if (0 == seconds || seconds > POWER_SLEEP_MAX_S)
  {
    return PDI_ERR_INVALID_ARG;
  }
  power_wake_t wake;
  wake.m_timer_ms = seconds * 1000;
  __utl_event.execute_event(EVENT_POWER_SUSPEND);
  pdi_err_t slept = __i_dvc_ctrl.deep_sleep(wake);
  __utl_event.execute_event(EVENT_POWER_RESUME);
  return slept;
}

/**
 * Puts a profile's name into out.
 */
void PowerServiceProvider::profileName(uint8_t profile, pdiutil::string &out)
{
  if (POWER_PROFILE_PERFORMANCE == profile)
  {
    out = CHARPTR_WRAP(POWER_NAME_PERFORMANCE);
  }
  else if (POWER_PROFILE_SAVER == profile)
  {
    out = CHARPTR_WRAP(POWER_NAME_SAVER);
  }
  else
  {
    out = CHARPTR_WRAP(POWER_NAME_BALANCED);
  }
}

/**
 * Reads a profile's name into one of POWER_PROFILE_*, false for a name that is
 * not a profile.
 */
bool PowerServiceProvider::profileFromName(const char *name, uint8_t &out)
{
  if (nullptr == name)
  {
    return false;
  }
  for (uint8_t profile = POWER_PROFILE_PERFORMANCE; profile <= POWER_PROFILE_SAVER; profile++)
  {
    pdiutil::string known;
    profileName(profile, known);
    if (known == name)
    {
      out = profile;
      return true;
    }
  }
  return false;
}

/**
 * Puts the name of a radio power saving level into out.
 */
void PowerServiceProvider::radioName(uint8_t level, pdiutil::string &out)
{
  if (WIFI_RADIO_SAVE_MIN == level)
  {
    out = CHARPTR_WRAP(POWER_NAME_RADIO_MIN);
  }
  else if (WIFI_RADIO_SAVE_MAX == level)
  {
    out = CHARPTR_WRAP(POWER_NAME_RADIO_MAX);
  }
  else
  {
    out = CHARPTR_WRAP(POWER_NAME_RADIO_NONE);
  }
}

/**
 * Reads a radio power saving level's name into one of WIFI_RADIO_SAVE_*, false
 * for a name that is not one.
 */
bool PowerServiceProvider::radioFromName(const char *name, uint8_t &out)
{
  if (nullptr == name)
  {
    return false;
  }
  for (uint8_t level = WIFI_RADIO_SAVE_NONE; level <= WIFI_RADIO_SAVE_MAX; level++)
  {
    pdiutil::string known;
    radioName(level, known);
    if (known == name)
    {
      out = level;
      return true;
    }
  }
  return false;
}

/**
 * Puts the name of the reason the device came up into out.
 */
void PowerServiceProvider::wakeName(power_wake_cause_t cause, pdiutil::string &out)
{
  switch (cause)
  {
    case POWER_WAKE_POWER_ON:  out = CHARPTR_WRAP(POWER_WAKE_NAME_POWER_ON); break;
    case POWER_WAKE_RESET_PIN: out = CHARPTR_WRAP(POWER_WAKE_NAME_RESET_PIN); break;
    case POWER_WAKE_SOFTWARE:  out = CHARPTR_WRAP(POWER_WAKE_NAME_SOFTWARE); break;
    case POWER_WAKE_TIMER:     out = CHARPTR_WRAP(POWER_WAKE_NAME_TIMER); break;
    case POWER_WAKE_PIN:       out = CHARPTR_WRAP(POWER_WAKE_NAME_PIN); break;
    case POWER_WAKE_WATCHDOG:  out = CHARPTR_WRAP(POWER_WAKE_NAME_WATCHDOG); break;
    case POWER_WAKE_BROWNOUT:  out = CHARPTR_WRAP(POWER_WAKE_NAME_BROWNOUT); break;
    case POWER_WAKE_EXCEPTION: out = CHARPTR_WRAP(POWER_WAKE_NAME_EXCEPTION); break;
    default:                   out = CHARPTR_WRAP(POWER_WAKE_NAME_UNKNOWN); break;
  }
}

/**
 * Applies the profile the config file names, then each setting it overrides.
 */
void PowerServiceProvider::applyConfig()
{
  uint8_t profile = POWER_PROFILE_BALANCED;
#ifdef ENABLE_STORAGE_SERVICE
  pdiutil::string path;
  getServiceConfigPath(path);
  pdiutil::string key = CHARPTR_WRAP(POWER_KEY_PROFILE);
  pdiutil::string value;
  if (getConfigValue(path.c_str(), key.c_str(), value) && !profileFromName(value.c_str(), profile))
  {
    SysLogW("Power: profile %s is not one, running balanced\n", value.c_str());
  }
#endif

  setProfile(profile, false);

#ifdef ENABLE_STORAGE_SERVICE
  uint32_t number = 0;
  key = CHARPTR_WRAP(POWER_KEY_CPU);
  if (getConfigValue(path.c_str(), key.c_str(), value) &&
      (!ParseUint32(value.c_str(), (uint16_t)value.size(), number) || number > 0xFFFF ||
       PDI_OK != setCpu((uint16_t)number, false)))
  {
    SysLogW("Power: cpu_mhz %s is not a clock this board runs at\n", value.c_str());
  }

  key = CHARPTR_WRAP(POWER_KEY_RADIO);
  uint8_t level = WIFI_RADIO_SAVE_NONE;
  if (getConfigValue(path.c_str(), key.c_str(), value) &&
      (!radioFromName(value.c_str(), level) || PDI_OK != setRadio(level, false)))
  {
    SysLogW("Power: radio %s is not none, min or max\n", value.c_str());
  }

  key = CHARPTR_WRAP(POWER_KEY_TX);
  if (getConfigValue(path.c_str(), key.c_str(), value) &&
      (!ParseUint32(value.c_str(), (uint16_t)value.size(), number) || PDI_OK != setTxPower(number, false)))
  {
    SysLogW("Power: tx_dbm %s is not 0 to 21\n", value.c_str());
  }
#endif
}

/**
 * Writes one setting, named by a read only key, to the config file, logging
 * when it cannot be kept.
 */
void PowerServiceProvider::keepSetting(const char *key, const char *value)
{
#ifdef ENABLE_STORAGE_SERVICE
  pdiutil::string path;
  getServiceConfigPath(path);
  pdiutil::string name = CHARPTR_WRAP_RO(key);
  if (!ensureFile(path) || !setConfigValue(path.c_str(), name.c_str(), value))
  {
    SysLogW("Power: %s could not be kept in %s\n", name.c_str(), path.c_str());
  }
#endif
}

/**
 * Writes the profile to the config file in place of the clock and radio settings
 * that would override it, keeping every other setting.
 */
void PowerServiceProvider::keepProfile(uint8_t profile)
{
#ifdef ENABLE_STORAGE_SERVICE
  pdiutil::string path;
  getServiceConfigPath(path);
  pdiutil::string profilekey = CHARPTR_WRAP(POWER_KEY_PROFILE);
  pdiutil::string cpukey = CHARPTR_WRAP(POWER_KEY_CPU);
  pdiutil::string radiokey = CHARPTR_WRAP(POWER_KEY_RADIO);
  pdiutil::vector<config_kv_t> kvs;
  pdiutil::vector<config_kv_t> kept;
  ensureFile(path);
  loadConfigFile(path.c_str(), kvs);
  for (uint16_t i = 0; i < kvs.size(); i++)
  {
    if (kvs[i].m_key != profilekey && kvs[i].m_key != cpukey && kvs[i].m_key != radiokey)
    {
      kept.push_back(kvs[i]);
    }
  }
  pdiutil::string name;
  profileName(profile, name);
  appendConfigValue(kept, profilekey, name);
  if (!saveConfigFile(path.c_str(), kept))
  {
    SysLogW("Power: profile could not be kept in %s\n", path.c_str());
  }
#endif
}

/**
 * Makes the config file, with the balanced profile in it, where there is none.
 */
bool PowerServiceProvider::ensureFile(const pdiutil::string &path)
{
#ifdef ENABLE_STORAGE_SERVICE
  pdiutil::vector<config_kv_t> defaults;
  pdiutil::string key = CHARPTR_WRAP(POWER_KEY_PROFILE);
  pdiutil::string value = CHARPTR_WRAP(POWER_NAME_BALANCED);
  appendConfigValue(defaults, key, value);
  return ensureConfigFile(path.c_str(), defaults);
#else
  return false;
#endif
}

/**
 * Whether the config file says the wire a deep sleep wakes through is fitted.
 */
bool PowerServiceProvider::offWired()
{
#ifdef ENABLE_STORAGE_SERVICE
  pdiutil::string path;
  getServiceConfigPath(path);
  pdiutil::string key = CHARPTR_WRAP(POWER_KEY_OFF_WIRED);
  pdiutil::string value;
  return getConfigValue(path.c_str(), key.c_str(), value) && configValueAsBool(value, false);
#else
  return false;
#endif
}

PowerServiceProvider __power_service;

#endif
