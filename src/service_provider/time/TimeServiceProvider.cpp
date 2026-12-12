/**************************** Time Service ************************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 6th Sep 2026
******************************************************************************/
#include "TimeServiceProvider.h"
#include <utility/DataTypeConversions.h>
#include <utility/EventUtil.h>
#include <helpers/ConfigHelper.h>

#ifdef DEVICE_SUPPORTS_NTP
#include <interface/pdi/middlewares/iNtpInterface.h>
#endif

/**
 * TimeServiceProvider constructor
 */
TimeServiceProvider::TimeServiceProvider() : ServiceProvider(SERVICE_TIME, RODT_ATTR("Time")),
  m_uptime_seconds(0), m_last_millis(0), m_millis_carry(0),
  m_last_second(-1), m_last_minute(-1), m_announced_valid(false),
  m_tz_offset((int32_t)TZ_SEC)
{
}

/**
 * TimeServiceProvider destructor
 */
TimeServiceProvider::~TimeServiceProvider()
{
}

/**
 * initialize the service
 */
pdi_err_t TimeServiceProvider::initService(void *arg)
{
  m_last_millis = __i_dvc_ctrl.millis_now();
  loadTimeZone();

  this->serviceSetInterval([&](){
    this->tick();
  }, TIME_SERVICE_TICK_MS, __i_dvc_ctrl.millis_now(), MEDIUM_TASK_PRIORITY);

  return ServiceProvider::initService(arg);
}

/**
 * return the service to the state it started from, so a restart begins cold
 */
void TimeServiceProvider::resetServiceState()
{
  m_now = datetime_t();
  m_uptime_seconds = 0;
  m_last_millis = __i_dvc_ctrl.millis_now();
  m_millis_carry = 0;
  m_last_second = -1;
  m_last_minute = -1;
  m_announced_valid = false;
  m_tz_offset = (int32_t)TZ_SEC;
  pdiutil::string().swap(m_tz);
}

/**
 * An instant in UTC as local time, never earlier than the epoch.
 */
uint32_t TimeServiceProvider::localTime(uint32_t utc) const
{
  int64_t local = (int64_t)utc + (int64_t)m_tz_offset;
  return (local < 0) ? 0 : (uint32_t)local;
}

/**
 * Takes a fixed-offset POSIX TZ string as the zone and keeps it in /etc/TZ;
 * CMD_ERROR_INVAL for a string it cannot use, the write's code when that fails.
 */
pdi_err_t TimeServiceProvider::setTimeZone(const char *tz, uint16_t len)
{
  int32_t offset = 0;
  if( len > TIME_ZONE_MAX_LEN || !ParsePosixTz(tz, len, offset) ){
    return CMD_ERROR_INVAL;
  }

  pdiutil::string zone(tz, len);
  if( zone.size() != len ){
    return PDI_ERR_NO_MEM;
  }

#ifdef ENABLE_STORAGE_SERVICE
  pdiutil::string path = CHARPTR_WRAP(TIME_ZONE_FILE);
  pdiutil::string temppath = path + CONFIG_TEMP_SUFFIX;
  __i_fs.deleteFile(temppath.c_str());

  int written = __i_fs.writeFile(temppath.c_str(), zone.c_str(), zone.size(), false);
  if( written != (int)zone.size() ||
      __i_fs.writeFile(temppath.c_str(), TERMINAL_NEW_LINE, strlen(TERMINAL_NEW_LINE), true) != (int)strlen(TERMINAL_NEW_LINE) ){
    __i_fs.deleteFile(temppath.c_str());
    return (written < 0) ? (pdi_err_t)written : PDI_ERR_NO_SPACE;
  }

  pdi_err_t err = __i_fs.replaceFile(temppath.c_str(), path.c_str());
  if( PDI_OK != err ){
    __i_fs.deleteFile(temppath.c_str());
    return err;
  }
#endif

  m_tz.swap(zone);
  m_tz_offset = offset;
  return PDI_OK;
}

/**
 * Reads the zone from /etc/TZ, falling back to the build default when the file
 * is absent or holds no fixed-offset zone.
 */
void TimeServiceProvider::loadTimeZone()
{
  m_tz_offset = (int32_t)TZ_SEC;
  pdiutil::string().swap(m_tz);

#ifdef ENABLE_STORAGE_SERVICE
  pdiutil::string path = CHARPTR_WRAP(TIME_ZONE_FILE);
  if( !__i_fs.isFileExist(path.c_str()) ){
    return;
  }

  pdiutil::string text;
  bool toolong = false;
  __i_fs.readFile(path.c_str(), TIME_ZONE_MAX_LEN + 2, [&](char *data, uint32_t size) -> bool {
    text += pdiutil::string(data, size);
    toolong = (text.size() > TIME_ZONE_MAX_LEN + 2);
    return !toolong;
  });

  pdiutil::string::size_type end = text.size();
  while( end > 0 && ('\r' == text[end - 1] || '\n' == text[end - 1] || ' ' == text[end - 1] || '\t' == text[end - 1]) ){
    end--;
  }

  int32_t offset = 0;
  if( toolong || 0 == end || !ParsePosixTz(text.c_str(), (uint16_t)end, offset) ){
    SysLogW("time: %s holds no fixed-offset zone, keeping the build default\n", path.c_str());
    return;
  }

  m_tz = text.substr(0, end);
  m_tz_offset = offset;
#endif
}

/**
 * Reads the clock and announces the boundaries it has crossed, which is the
 * whole of what this service does.
 */
void TimeServiceProvider::tick()
{
  uint32_t nowmillis = __i_dvc_ctrl.millis_now();
  uint32_t elapsed = nowmillis - m_last_millis;
  m_last_millis = nowmillis;

  m_millis_carry += elapsed;
  if( m_millis_carry >= MILLISECOND_DURATION_1000 ){
    m_uptime_seconds += (pdiutil::epoch_time_t)(m_millis_carry / MILLISECOND_DURATION_1000);
    m_millis_carry = m_millis_carry % MILLISECOND_DURATION_1000;
  }

  bool valid = false;
  pdiutil::epoch_time_t utc = m_uptime_seconds;

#ifdef DEVICE_SUPPORTS_NTP
  if( __i_ntp.is_valid_ntptime() ){
    valid = true;
    utc = __i_ntp.get_ntp_time();
  }
#endif

  EpochToDateTime(localTime((uint32_t)utc), m_now);
  m_now.m_epoch = utc;
  m_now.m_valid = valid;

  if( valid != m_announced_valid ){
    m_announced_valid = valid;

    m_last_second = -1;
    m_last_minute = -1;

    __utl_event.execute_event(EVENT_TIME_SYNC, (void*)&m_now);
  }

  pdiutil::epoch_time_t second = utc;
  pdiutil::epoch_time_t minute = utc / 60;

  if( second != m_last_second ){
    m_last_second = second;
    __utl_event.execute_event(EVENT_TIME_SECOND, (void*)&m_now);
  }

  if( minute != m_last_minute ){
    m_last_minute = minute;
    __utl_event.execute_event(EVENT_TIME_MINUTE, (void*)&m_now);
  }
}

/**
 * print the service configuration to the terminal
 */
void TimeServiceProvider::printConfigToTerminal(iTerminalInterface *terminal)
{
  if( nullptr == terminal ){
    return;
  }

  char stamp[24];
  EpochToDateTimeString(localTime((uint32_t)m_now.m_epoch), stamp, sizeof(stamp));

  terminal->write_ro(RODT_ATTR("\nsource: "));
#ifdef DEVICE_SUPPORTS_NTP
  terminal->write_ro(m_now.m_valid ? RODT_ATTR("ntp") : RODT_ATTR("uptime, ntp not synced"));
#else
  terminal->write_ro(RODT_ATTR("uptime, this port has no ntp"));
#endif

  terminal->write_ro(RODT_ATTR("\nlocal : "));
  terminal->writeln(m_now.m_valid ? stamp : NOT_APPLICABLE);

  terminal->write_ro(RODT_ATTR("uptime: "));
  terminal->write((uint32_t)m_uptime_seconds);
  terminal->writeln_ro(RODT_ATTR("s"));
}

/**
 * Global instance of the time service.
 */
TimeServiceProvider __time_service;
