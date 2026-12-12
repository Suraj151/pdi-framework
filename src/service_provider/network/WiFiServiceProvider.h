/***************************** WiFi service ***********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 1st June 2019
******************************************************************************/

#ifndef _WIFI_SERVICE_PROVIDER_H_
#define _WIFI_SERVICE_PROVIDER_H_

#include <service_provider/ServiceProvider.h>
#include <service_provider/database/DatabaseServiceProvider.h>

/**
 * WiFiServiceProvider class
 */
class WiFiServiceProvider : public ServiceProvider
{

public:
  /**
   * WiFiServiceProvider constructor.
   */
  WiFiServiceProvider();

  /**
   * WiFiServiceProvider destructor
   */
  ~WiFiServiceProvider();

  pdi_err_t initService(void *arg = nullptr) override;

  /**
   * Needs its stored credentials before it can come up.
   */
  uint8_t getServiceDependencies(service_t *_out, uint8_t _max) const override {
    uint8_t _n = 0;
    if( _max > _n ) _out[_n++] = SERVICE_DATABASE;
    return _n;
  }

  /**
   * Gives back the reset listener and drops the station and access point links,
   * so a stopped wifi service holds no connection.
   */
  pdi_err_t deinitService() override;

  /**
   * Clear the reconnect backoff and the ping window, so a restart attempts a
   * connection immediately rather than waiting out the last run's timers.
   */
  void resetServiceState() override;

  bool configure_wifi_access_point(wifi_config_table *_wifi_credentials);
  bool configure_wifi_station(wifi_config_table *_wifi_credentials, uint8_t *mac = nullptr);

  /**
   * Join station slot _slot on the next start instead of the first by priority.
   */
  void requestStation(int8_t _slot) { m_sta_request = _slot; }

  /**
   * The station slot the service joins or holds.
   */
  int8_t currentStation() const { return m_sta_slot; }

#ifndef IGNORE_FREE_RELAY_CONNECTIONS
  void scan_aps_and_configure_wifi_station_async(int _scanCount);
#endif

#ifdef ENABLE_DYNAMIC_SUBNETTING
  void reconfigure_wifi_access_point(void);
#endif

  uint32_t getStationSubnetIP(void);
  uint32_t getStationBroadcastIP(void);

  void handleInternetConnectivity(void);
  void handleWiFiConnectivity(void);

  /**
   * The station to join after a scan of _count networks: the first by priority
   * that is in range and not in _skip, -1 when none is.
   */
  int8_t pickVisibleStation(wifi_config_table *_table, int _count, uint8_t _skip);

  /**
   * Scan, then join the first station by priority that is in range and not in
   * _skip; with none in range, _fallback decides whether the next one by
   * priority is tried anyway.
   */
  void scanAndJoinStation(uint8_t _skip, bool _fallback);

  void printConfigToTerminal(iTerminalInterface *terminal) override;
  void printStatusToTerminal(iTerminalInterface *terminal) override;

  /**
   * @var	uint8_t  m_wifi_connection_timeout
   */
  uint8_t m_wifi_connection_timeout;
  /**
   * @var	uint8_t array temperory mac buffer
   */
  uint8_t m_temp_mac[6];

  // --- WiFi reconnect state machine ---
  // Timestamp of when the current disconnect window started (0 = connected).
  uint32_t m_disconnect_start_ms = 0;
  // Timestamp of the last recovery attempt (used for per-tier backoff).
  uint32_t m_last_reconnect_attempt_ms = 0;
  // Count of recovery attempts in the current disconnect window (for logging).
  uint16_t m_reconnect_attempt = 0;
  uint32_t m_ping_busy_since = 0;

  // Whether the station and the access point are allowed to come up at all.
  bool m_sta_enabled = true;
  bool m_ap_enabled = true;

  /**
   * @var int8_t m_sta_slot     station slot in use
   * @var int8_t m_sta_request  slot to join on the next start, -1 for none
   * @var uint8_t m_no_internet_mask  slots found without internet since it was last seen
   */
  int8_t m_sta_slot = 0;
  int8_t m_sta_request = -1;
  uint8_t m_no_internet_mask = 0;

  int16_t m_reset_listener = EVENT_LISTENER_ID_INVALID;

protected:
  /**
   * @var	iWiFiInterface*|&WiFi wifi
   */
  iWiFiInterface *m_wifi;
};

extern WiFiServiceProvider __wifi_service;

#endif
