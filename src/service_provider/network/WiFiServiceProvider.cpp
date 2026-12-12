/******************************* WiFi service *********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 1st June 2019
******************************************************************************/
#include <config/Config.h>

#if defined(ENABLE_WIFI_SERVICE)

#include "WiFiServiceProvider.h"
#include <interface/pdi/impl/modules/netif/WiFiNetif.h>
#include <interface/pdi/impl/modules/netif/NetifRegistry.h>
#ifdef ENABLE_STORAGE_SERVICE
#include <helpers/FeatureConfigFiles.h>
#endif

/**
 * only the ports that can actually offer nat define this, and esp8266 defines it
 * just when lwip reports IP_NAPT, so the delay falls back to the value those
 * ports use and the call below stays compilable everywhere.
 */
#ifndef NAPT_INIT_DURATION_AFTER_WIFI_CONNECT
#define NAPT_INIT_DURATION_AFTER_WIFI_CONNECT MILLISECOND_DURATION_5000
#endif

__status_wifi_t __status_wifi = {
  false, false, false, 0, {0}
};

/**
 * WiFiServiceProvider constructor.
 */
WiFiServiceProvider::WiFiServiceProvider():
  m_wifi_connection_timeout(WIFI_STATION_CONNECT_ATTEMPT_TIMEOUT),
  m_wifi(nullptr),
  ServiceProvider(SERVICE_WIFI, RODT_ATTR("WiFi"))
{
  memset(m_temp_mac, 0, 6);
}

/**
 * WiFiServiceProvider destructor
 */
WiFiServiceProvider::~WiFiServiceProvider(){
  this->m_wifi = nullptr;
}

/**
 * Init wifi functionality
 */
pdi_err_t WiFiServiceProvider::initService( void *arg ){

  this->m_wifi = reinterpret_cast<iWiFiInterface*>(arg);

  if ( nullptr == this->m_wifi ) {
    this->m_wifi = &__i_wifi;
  }
#ifdef ENABLE_WIFI_CONFIG_FILE
  syncWifiConfigFile();
#endif

  wifi_config_table _wifi_credentials;
  __database_service.get_wifi_config_table( &_wifi_credentials );

  this->m_sta_enabled = _wifi_credentials.sta_enable;
  this->m_ap_enabled = _wifi_credentials.ap_enable;

  _wifi_credentials.normalizeStations();
  this->m_no_internet_mask = 0;
  if( this->m_sta_request >= 0 && this->m_sta_request < WIFI_STA_MAX &&
      _wifi_credentials.hasStation((uint8_t)this->m_sta_request) ){
    this->m_sta_slot = this->m_sta_request;
  }else{
    int8_t _first = _wifi_credentials.stationByRank(0);
    this->m_sta_slot = _first >= 0 ? _first : 0;
  }
  this->m_sta_request = -1;

  this->m_wifi->init();
  this->m_wifi->setAutoReconnect(false);

  if( this->m_sta_enabled ){
    this->configure_wifi_station( &_wifi_credentials );
  }else{
    this->m_wifi->enableSTA(false);
  }

  if( this->m_ap_enabled ){
    this->configure_wifi_access_point( &_wifi_credentials );
  }else{
    this->m_wifi->enableAP(false);
  }

  // the interfaces go into the registry once in the service's life, so a
  // restart does not attempt them again
  if( SERVICE_STATE_BOOT == getServiceState() ){
    registerWiFiNetifs();
  }

  iTerminalInterface *line = serviceBootLine();
  if( nullptr != line ){
    if( this->m_sta_enabled ){
      line->write_ro(RODT_ATTR("station "));
      line->write(_wifi_credentials.stationSsid((uint8_t)this->m_sta_slot));
    }else{
      line->write_ro(RODT_ATTR("station off"));
    }
    if( this->m_ap_enabled ){
      line->write_ro(RODT_ATTR(", access point "));
      line->write(_wifi_credentials.ap_ssid);
      line->write_ro(RODT_ATTR(" at "));
      line->write(((pdiutil::string)this->m_wifi->softAPIP()).c_str());
    }else{
      line->write_ro(RODT_ATTR(", access point off"));
    }
    line->writeln();

    line = serviceBootLine();
    if( nullptr != line ){
      line->write_ro(RODT_ATTR("interfaces"));
      for( uint8_t i = 0; i < __netif_registry.count(); i++ ){
        iNetifInterface *netif = __netif_registry.at(i);
        if( nullptr == netif || nullptr == netif->name() ) continue;
        line->write_ro(RODT_ATTR(" "));
        line->write(netif->name());
      }
      line->writeln();
    }
  }

  // routine to check wifi and internet connectivity
  m_service_routine_task_id = this->serviceUpdateInterval( m_service_routine_task_id, [&]() {
    this->handleWiFiConnectivity();
    #ifdef ENABLE_DYNAMIC_SUBNETTING
    this->reconfigure_wifi_access_point();
    #endif
    this->handleInternetConnectivity();
  }, WIFI_CONNECTIVITY_CHECK_DURATION, DEFAULT_TASK_PRIORITY, __i_dvc_ctrl.millis_now() );

  // __task_scheduler.setInterval( [&]() {
  //   this->handleInternetConnectivity();
  // }, INTERNET_CONNECTIVITY_CHECK_DURATION, __i_dvc_ctrl.millis_now() );
  _ClearObject(&_wifi_credentials);

  // disconnect on factory reset event
  m_reset_listener = __utl_event.add_event_listener(EVENT_FACTORY_RESET, [&](void *e){
    this->m_wifi->disconnect(true);
  });

  // set AP MAC address which can be customized and recognizable easily
  uint8_t sta_mac[6];
	this->m_wifi->macAddress(sta_mac);
  sta_mac[0] +=2;
  this->m_wifi->setSoftAPmacAddress(sta_mac);

  return ServiceProvider::initService(arg);
}

/**
 * Clear the reconnect backoff and the ping window, so a restart attempts a
 * connection immediately rather than waiting out the last run's timers.
 */
void WiFiServiceProvider::resetServiceState(){

  this->m_disconnect_start_ms = 0;
  this->m_last_reconnect_attempt_ms = 0;
  this->m_reconnect_attempt = 0;
  this->m_ping_busy_since = 0;
  this->m_sta_enabled = true;
  this->m_ap_enabled = true;
}

/**
 * Gives back the reset listener and drops the station and access point links,
 * so a stopped wifi service holds no connection.
 */
pdi_err_t WiFiServiceProvider::deinitService(){
  __utl_event.remove_event_listener(m_reset_listener);
  m_reset_listener = EVENT_LISTENER_ID_INVALID;
  if( nullptr != this->m_wifi ){
    this->m_wifi->disconnect(true);
    this->m_wifi->softAPdisconnect(true);
  }
  return PDI_OK;
}

/**
 * handle internet availability by ping function
 */
void WiFiServiceProvider::handleInternetConnectivity(){

  if ( nullptr == this->m_wifi ) {
    return;
  }

  if( !this->m_wifi->localIP().isSet() || !this->m_wifi->isConnected() ){

    __status_wifi.internet_available = false;
    memset(__status_wifi.ignore_bssid, 0, 6);
  }else{

    if( __i_ping.isPingBusy() ){

      if( 0 == m_ping_busy_since ){
        m_ping_busy_since = __i_dvc_ctrl.millis_now();
      }

      if( (__i_dvc_ctrl.millis_now() - m_ping_busy_since) < INTERNET_CHECK_MAX_PING_BUSY_WAIT ){
        return;
      }
    }
    m_ping_busy_since = 0;

    ipaddress_t ping_target(DEFAULT_DNS_IP[0], DEFAULT_DNS_IP[1], DEFAULT_DNS_IP[2], DEFAULT_DNS_IP[3]);
    bool ping_ret = __i_ping.ping(ping_target, 1);
    bool ping_resp = __i_ping.isHostRespondingToPing();
    bool ping_success = ping_ret && ping_resp;

    if( ping_success ){

      __status_wifi.last_internet_millis = __i_dvc_ctrl.millis_now();
      this->m_no_internet_mask = 0;

      if( !__status_wifi.internet_available ){

        __utl_event.execute_event(EVENT_WIFI_INTERNET_UP);
        LogI("WiFi Internet Up\n");
        this->serviceSetTimeout( [&]() { this->m_wifi->enableNAPT(true); }, NAPT_INIT_DURATION_AFTER_WIFI_CONNECT, __i_dvc_ctrl.millis_now() );
      }  
    }else{

      if( __status_wifi.internet_available ){

        __utl_event.execute_event(EVENT_WIFI_INTERNET_DOWN);
        LogI("WiFi Internet Down\n");
        this->serviceSetTimeout( [&]() { this->m_wifi->enableNAPT(false); }, MILLISECOND_DURATION_1000, __i_dvc_ctrl.millis_now() );
      }
    }

    __status_wifi.internet_available = ping_success;

    #ifdef ENABLE_INTERNET_BASED_CONNECTIONS
    if( !__status_wifi.internet_available && (__i_dvc_ctrl.millis_now()-__status_wifi.last_internet_millis) >= SWITCHING_DURATION_FOR_NO_INTERNET_CONNECTION ){

      __status_wifi.last_internet_millis = __i_dvc_ctrl.millis_now();

      #ifndef IGNORE_FREE_RELAY_CONNECTIONS
      this->m_wifi->disconnect(true);
      memcpy( __status_wifi.ignore_bssid, this->m_wifi->BSSID(), 6 );
      this->serviceSetTimeout( [&]() {
        this->m_wifi->scanNetworksAsync( [&](int _scanCount) {
          this->scan_aps_and_configure_wifi_station_async(_scanCount);
        }, false);
      }, 500, __i_dvc_ctrl.millis_now() );
      #else
      if( this->m_sta_slot >= 0 && this->m_sta_slot < WIFI_STA_MAX ){
        this->m_no_internet_mask |= (uint8_t)(1u << this->m_sta_slot);
      }
      wifi_config_table _wifi_credentials;
      __database_service.get_wifi_config_table(&_wifi_credentials);
      if( _wifi_credentials.stationCount() > 1 ){
        this->scanAndJoinStation(this->m_no_internet_mask, false);
      }
      _ClearObject(&_wifi_credentials);
      #endif

      // Commenting here since wifi connection task will take care of reconnect cycle
      // __task_scheduler.setTimeout( [&]() {
      //   LogI("\nHandle station reconnecting...\n");
      //   memset( __status_wifi.ignore_bssid, 0, 6 );
      //   if( !this->m_wifi->localIP().isSet() || !this->m_wifi->isConnected() ){
      //     wifi_config_table _wifi_credentials;
      //     __database_service.get_wifi_config_table( &_wifi_credentials );
      //     this->configure_wifi_station( &_wifi_credentials );
      //     _ClearObject(&_wifi_credentials);
      //   }
      // }, 2*INTERNET_CONNECTIVITY_CHECK_DURATION, __i_dvc_ctrl.millis_now() );
    }
    #endif
  }

  LogI("\nHandeling internet connectivity : %d : %d\n", (int)__status_wifi.internet_available, 
  (__i_dvc_ctrl.millis_now()-__status_wifi.last_internet_millis) );
}

/**
 * return station subnet ip address
 *
 * @return  uint32_t
 */
uint32_t WiFiServiceProvider::getStationSubnetIP(void){

  uint32_t _subnet_ip4 = 0;
  if( nullptr != this->m_wifi && this->m_wifi->isConnected() && this->m_wifi->localIP().isSet() ){

    _subnet_ip4 = (uint32_t)this->m_wifi->subnetMask()&(uint32_t)this->m_wifi->localIP();
  }
  return _subnet_ip4;
}

/**
 * return station broadcast ip address
 *
 * @return  uint32_t
 */
uint32_t WiFiServiceProvider::getStationBroadcastIP(void){

  uint32_t _broadcast_ip4 = this->getStationSubnetIP();
  if( _broadcast_ip4 && nullptr != this->m_wifi ){

    uint32_t _no_of_ips = ~(uint32_t)this->m_wifi->subnetMask();
    _broadcast_ip4 += (_no_of_ips - 1);
  }
  return _broadcast_ip4;
}

/**
 * configure and start wifi station functionality, only while the station is turned on
 *
 * @param   wifi_config_table* _wifi_credentials
 * @return  bool
 */
bool WiFiServiceProvider::configure_wifi_station( wifi_config_table* _wifi_credentials, uint8_t* mac ){

  if( nullptr == this->m_wifi || nullptr == _wifi_credentials || !this->m_sta_enabled ){
    return false;
  }

  _wifi_credentials->normalizeStations();
  if( this->m_sta_slot < 0 || this->m_sta_slot >= WIFI_STA_MAX || !_wifi_credentials->hasStation((uint8_t)this->m_sta_slot) ){
    int8_t _first = _wifi_credentials->stationByRank(0);
    if( _first < 0 ){
      return false;
    }
    this->m_sta_slot = _first;
  }
  char *_ssid = _wifi_credentials->stationSsid((uint8_t)this->m_sta_slot);
  char *_password = _wifi_credentials->stationPassword((uint8_t)this->m_sta_slot);

  LogI("\nWiFi Connecing To %s", _ssid);

  if (nullptr != mac)
  {
    LogI(" : %x%x%x%x%x%x",
            mac[0], mac[1], mac[2],
            mac[3], mac[4], mac[5]);
  }

  ipaddress_t local_IP(
    _wifi_credentials->sta_local_ip[0],_wifi_credentials->sta_local_ip[1],_wifi_credentials->sta_local_ip[2],_wifi_credentials->sta_local_ip[3]
  );
  ipaddress_t gateway(
    _wifi_credentials->sta_gateway[0],_wifi_credentials->sta_gateway[1],_wifi_credentials->sta_gateway[2],_wifi_credentials->sta_gateway[3]
  );
  ipaddress_t subnet(
    _wifi_credentials->sta_subnet[0],_wifi_credentials->sta_subnet[1],_wifi_credentials->sta_subnet[2],_wifi_credentials->sta_subnet[3]
  );

  this->m_wifi->enableSTA(true);
  this->m_wifi->config( local_IP, gateway, subnet );
  this->m_wifi->begin(_ssid, _password, 0, mac);

  uint8_t _wait = 1;
  while ( ! this->m_wifi->isConnected() ) {

    __i_dvc_ctrl.wait(999);
    if( _wait%7 == 0 ){
      LogI("\ntrying reconnect");
      this->m_wifi->reconnect();
    }
    if( _wait++ > this->m_wifi_connection_timeout ){
      break;
    }
    LogI(".");
  }

  LogI("\n");

  wifi_status_t stat = this->m_wifi->status();
  if( CONN_STATUS_CONNECTED == stat ){
    LogI("WiFi Connected to %s\n", _ssid);
    LogI("IP address: %s\n", ((pdiutil::string)this->m_wifi->localIP()).c_str());
    // this->m_wifi->setAutoConnect(true);
    // this->m_wifi->setAutoReconnect(true);
    return true;
  }else if( CONN_STATUS_NOT_AVAILABLE == stat ){
    LogW("%s Not Found/reachable. Make sure it's availability.\n", _ssid);
  }else if( CONN_STATUS_CONNECTION_FAILED == stat || CONN_STATUS_CONFIG_ERROR == stat ){
    LogW("%s is available but not connecting. Please check password.\n", _ssid);
  }else{
    LogW("WiFi Not Connecting. Will try later soon..\n");
  }
  return false;
}

#ifdef ENABLE_DYNAMIC_SUBNETTING
/**
 * reconfigure and start wifi access point functionality
 *
 */
void WiFiServiceProvider::reconfigure_wifi_access_point( void ){

  if( nullptr == this->m_wifi || !this->m_ap_enabled ){
    return;
  }

  LogI("Handeling reconfigure WiFi AP.\n");

  wifi_config_table _wifi_credentials;
  __database_service.get_wifi_config_table( &_wifi_credentials );
  bool _ap_change = false;

  if( !this->m_wifi->localIP().isSet() || !this->m_wifi->isConnected() ){

    // if( __are_arrays_equal( (char*)_wifi_credentials.ap_local_ip, (char*)DEFAULT_AP_LOCAL_IP, 4 ) ){
    if(
      _wifi_credentials.ap_local_ip[0] != DEFAULT_AP_LOCAL_IP[0] ||
      _wifi_credentials.ap_local_ip[1] != DEFAULT_AP_LOCAL_IP[1] ||
      _wifi_credentials.ap_local_ip[2] != DEFAULT_AP_LOCAL_IP[2] ||
      _wifi_credentials.ap_local_ip[3] != DEFAULT_AP_LOCAL_IP[3]
    ){

      memcpy( _wifi_credentials.ap_local_ip, DEFAULT_AP_LOCAL_IP, 4);
      memcpy( _wifi_credentials.ap_gateway, DEFAULT_AP_GATEWAY, 4);

      __database_service.set_wifi_config_table(&_wifi_credentials);
      _ap_change = true;
    }
  }else{

    ipaddress_t gateway_IP = this->m_wifi->gatewayIP();
    ipaddress_t sta_subnet_ip = ipaddress_t(this->getStationSubnetIP());

    if(
      (( gateway_IP[3] - sta_subnet_ip[3] ) == 1 &&
      ( sta_subnet_ip[0] == DEFAULT_AP_GATEWAY[0] ) &&
      ( sta_subnet_ip[1] == DEFAULT_AP_GATEWAY[1] )) &&
      (( _wifi_credentials.ap_gateway[2] - sta_subnet_ip[2] ) != 1 ||
      ( _wifi_credentials.ap_gateway[3] != sta_subnet_ip[3]+1 ))
    ){

      _wifi_credentials.ap_local_ip[0] = sta_subnet_ip[0];
      _wifi_credentials.ap_local_ip[1] = sta_subnet_ip[1];
      _wifi_credentials.ap_local_ip[2] = (sta_subnet_ip[2]+1) < 255 ? (sta_subnet_ip[2]+1) : DEFAULT_AP_LOCAL_IP[2];
      _wifi_credentials.ap_local_ip[3] = sta_subnet_ip[3]+1;

      memcpy( _wifi_credentials.ap_gateway, _wifi_credentials.ap_local_ip, 4 );

      __database_service.set_wifi_config_table(&_wifi_credentials);
      _ap_change = true;
    }
  }

  if( _ap_change ){
    LogI("reconfiguring....\n");

    this->m_wifi->softAPdisconnect(false);
    // this->m_wifi->enableAP(false);

    this->serviceSetTimeout( [&](){
      wifi_config_table __wifi_credentials;
      __database_service.get_wifi_config_table(&__wifi_credentials);
      this->configure_wifi_access_point(&__wifi_credentials);
      _ClearObject(&__wifi_credentials);
    }, 1, __i_dvc_ctrl.millis_now());
  }
  _ClearObject(&_wifi_credentials);
}
#endif

/**
 * configure and start wifi access point functionality, only while the access point is turned on
 *
 * @param   wifi_config_table* _wifi_credentials
 * @return  bool
 */
bool WiFiServiceProvider::configure_wifi_access_point( wifi_config_table* _wifi_credentials ){

  if( nullptr == this->m_wifi || nullptr == _wifi_credentials || !this->m_ap_enabled ){
    return false;
  }

  LogI("Configuring WiFi access point %s..\n", _wifi_credentials->ap_ssid);

  ipaddress_t local_IP(
    _wifi_credentials->ap_local_ip[0],_wifi_credentials->ap_local_ip[1],_wifi_credentials->ap_local_ip[2],_wifi_credentials->ap_local_ip[3]
  );
  ipaddress_t gateway(
    _wifi_credentials->ap_gateway[0],_wifi_credentials->ap_gateway[1],_wifi_credentials->ap_gateway[2],_wifi_credentials->ap_gateway[3]
  );
  ipaddress_t subnet(
    _wifi_credentials->ap_subnet[0],_wifi_credentials->ap_subnet[1],_wifi_credentials->ap_subnet[2],_wifi_credentials->ap_subnet[3]
  );

  this->m_wifi->enableAP(true);

  if( this->m_wifi->softAPConfig( local_IP, gateway, subnet ) &&
    this->m_wifi->softAP( _wifi_credentials->ap_ssid, _wifi_credentials->ap_password, 1, 0, 8 )
  ){
    LogI("AP IP address: %s\n", ((pdiutil::string)this->m_wifi->softAPIP()).c_str());
    return true;
  }else{
    SysLogE("Configuring WiFi access point failed!\n");
    return false;
  }
}

#ifndef IGNORE_FREE_RELAY_CONNECTIONS
/**
 * scan connected stations then configure and start wifi station functionality
 *
 * @param   int _scanCount
 */
void WiFiServiceProvider::scan_aps_and_configure_wifi_station_async( int _scanCount ){

  LogI("Scanning AP's and configuring stations. stations count is %d\n", _scanCount);

  wifi_config_table _wifi_credentials;
  __database_service.get_wifi_config_table(&_wifi_credentials);
  if( this->m_wifi->get_bssid_within_scanned_nw_ignoring_connected_stations( _wifi_credentials.stationSsid((uint8_t)this->m_sta_slot), this->m_temp_mac, __status_wifi.ignore_bssid, _scanCount ) ) {
    this->serviceSetTimeout([&](){
      wifi_config_table __wifi_credentials;
      __database_service.get_wifi_config_table(&__wifi_credentials);
      this->configure_wifi_station( &__wifi_credentials, this->m_temp_mac );
      _ClearObject(&__wifi_credentials);
    }, 1, __i_dvc_ctrl.millis_now());
  }
  _ClearObject(&_wifi_credentials);
}
#endif

/**
 * the station to join after a scan: the first by priority that is in range and
 * not in _skip.
 *
 * @param   wifi_config_table* _table
 * @param   int     _count  networks the scan found
 * @param   uint8_t _skip   slots to pass over, one bit each
 * @return  int8_t  the slot, -1 when none is in range
 */
int8_t WiFiServiceProvider::pickVisibleStation( wifi_config_table *_table, int _count, uint8_t _skip ){

  if( nullptr == this->m_wifi || nullptr == _table ){
    return -1;
  }

  for( uint8_t _rank = 0; _rank < WIFI_STA_MAX; _rank++ ){

    int8_t _slot = _table->stationByRank(_rank);
    if( _slot < 0 ){
      break;
    }
    if( 0 != (_skip & (uint8_t)(1u << _slot)) ){
      continue;
    }
    for( int _k = 0; _k < _count; _k++ ){
      if( 0 == strcmp(this->m_wifi->SSID((uint8_t)_k).c_str(), _table->stationSsid((uint8_t)_slot)) ){
        return _slot;
      }
    }
  }
  return -1;
}

/**
 * scan, then join the first station by priority that is in range and not in
 * _skip. the station held now is left alone when it is the one picked and its
 * link is up.
 *
 * @param   uint8_t _skip      slots to pass over, one bit each
 * @param   bool    _fallback  with none in range, try the next station by priority anyway
 */
void WiFiServiceProvider::scanAndJoinStation( uint8_t _skip, bool _fallback ){

  if( nullptr == this->m_wifi ){
    return;
  }

  this->m_wifi->scanNetworksAsync( [this, _skip, _fallback](int _scanCount) {

    this->serviceSetTimeout( [this, _skip, _fallback, _scanCount]() {

      wifi_config_table _table;
      __database_service.get_wifi_config_table(&_table);
      _table.normalizeStations();

      int8_t _slot = this->pickVisibleStation(&_table, _scanCount, _skip);
      uint8_t _count = _table.stationCount();
      if( _slot < 0 && _fallback && _count > 0 ){
        uint8_t _next = (this->m_sta_slot >= 0 && this->m_sta_slot < WIFI_STA_MAX && _table.hasStation((uint8_t)this->m_sta_slot))
                        ? _table.stationPrio((uint8_t)this->m_sta_slot) : 0;
        _slot = _table.stationByRank((uint8_t)(_next % _count));
      }

      if( _slot >= 0 && ( _slot != this->m_sta_slot || !this->m_wifi->isConnected() ) ){
        this->m_sta_slot = _slot;
        this->m_wifi->disconnect(false);
        this->configure_wifi_station(&_table);
      }
      _ClearObject(&_table);
    }, 1, __i_dvc_ctrl.millis_now() );
  }, false );
}

/**
 * check wifi connectivity after each wifi activity cycle. try to reconnect if failed
 *
 * Uses a tiered escalation strategy driven by how long we've been disconnected:
 *   Tier 1: simple reconnect()                       (short outages)
 *   Tier 2: disconnect(false) + begin()              (medium outages)
 *   Tier 3: disconnect(false) + scan + begin(BSSID)  (long outages)
 *   Tier 4: disconnect(true)  + re-init + begin()    (very long outages, radio reset)
 *
 * Within each tier a per-tier backoff (WIFI_RECONNECT_TIERn_GAP) prevents hammering
 * the radio every connectivity-check tick during a prolonged outage.
 */
void WiFiServiceProvider::handleWiFiConnectivity(){

  if( nullptr == this->m_wifi || !this->m_sta_enabled ){
    return;
  }

  LogI("\nHandeling WiFi Connectivity\n");
  LogI("FreeHeap: %u\n", (unsigned)__i_dvc_ctrl.get_free_heap());

  uint32_t now = __i_dvc_ctrl.millis_now();

  // ---------- Connected branch ----------
  if( this->m_wifi->localIP().isSet() && this->m_wifi->isConnected() ){

    // Edge: reconnected after being down — clear state machine
    if( !__status_wifi.wifi_connected || 0 != this->m_disconnect_start_ms ){
      LogI("WiFi recovered after %u ms (attempts=%u)\n",
        (unsigned)(this->m_disconnect_start_ms ? (now - this->m_disconnect_start_ms) : 0),
        (unsigned)this->m_reconnect_attempt);
      if( 0 != this->m_disconnect_start_ms && __status_wifi.wifi_joined_since_boot ){
        SysLogS("WiFi: station back after %u s, %u attempts\n",
          (unsigned)((now - this->m_disconnect_start_ms) / 1000),
          (unsigned)this->m_reconnect_attempt);
      }
      this->m_disconnect_start_ms = 0;
      this->m_last_reconnect_attempt_ms = 0;
      this->m_reconnect_attempt = 0;
    }
    __status_wifi.wifi_connected = true;
    __status_wifi.wifi_joined_since_boot = true;

    LogI("IP address: gateway(%s) : local(%s) : softap(%s)\n",
      ((pdiutil::string)this->m_wifi->gatewayIP()).c_str(),
      ((pdiutil::string)this->m_wifi->localIP()).c_str(),
      ((pdiutil::string)this->m_wifi->softAPIP()).c_str());
    return;
  }

  // ---------- Disconnected branch ----------
  // Edge: just became disconnected — start the timer
  if( __status_wifi.wifi_connected || 0 == this->m_disconnect_start_ms ){
    if( __status_wifi.wifi_connected ){
      SysLogW("WiFi: station lost its network, reconnecting\n");
    }
    this->m_disconnect_start_ms = now;
    this->m_last_reconnect_attempt_ms = 0;
    this->m_reconnect_attempt = 0;
    this->m_no_internet_mask = 0;
  }
  __status_wifi.wifi_connected = false;

  uint32_t down_ms = now - this->m_disconnect_start_ms;

  // Pick tier and gap based on outage duration
  uint8_t  tier;
  uint32_t attempt_gap_ms;
  if( down_ms < WIFI_RECONNECT_TIER1_DURATION ){
    tier = 1; attempt_gap_ms = WIFI_RECONNECT_TIER1_GAP;
  } else if( down_ms < WIFI_RECONNECT_TIER2_DURATION ){
    tier = 2; attempt_gap_ms = WIFI_RECONNECT_TIER2_GAP;
  } else if( down_ms < WIFI_RECONNECT_TIER3_DURATION ){
    tier = 3; attempt_gap_ms = WIFI_RECONNECT_TIER3_GAP;
#ifdef ALLOW_DEVICE_RESET_ON_WIFI_CONNECT_FAILURES    
  } else if( down_ms < WIFI_RECONNECT_TIER4_DURATION || !__status_wifi.wifi_joined_since_boot ){
    tier = 4; attempt_gap_ms = WIFI_RECONNECT_TIER4_GAP;
  } else {
    tier = 5;
  }
#else
  } else {
    tier = 4; attempt_gap_ms = WIFI_RECONNECT_TIER4_GAP;
  }
#endif

  // Per-tier backoff: skip if last attempt was too recent
  if( tier != 5 && 0 != this->m_last_reconnect_attempt_ms &&
      (now - this->m_last_reconnect_attempt_ms) < attempt_gap_ms ){
    LogI("WiFi down %u ms, tier %u backoff (%u/%u)\n",
      (unsigned)down_ms, (unsigned)tier,
      (unsigned)(now - this->m_last_reconnect_attempt_ms),
      (unsigned)attempt_gap_ms);
    return;
  }

  this->m_last_reconnect_attempt_ms = now;
  this->m_reconnect_attempt++;

  LogI("WiFi down %u ms, tier %u, attempt %u\n",
    (unsigned)down_ms, (unsigned)tier, (unsigned)this->m_reconnect_attempt);

  switch( tier ){

    case 1: {
      // Cheap: ask SDK to reconnect using last session state.
    this->m_wifi->reconnect();
      break;
    }

    case 2: {
      // Medium: drop association (keep radio), then full begin() from credentials.
      this->m_wifi->disconnect(false);
      wifi_config_table _wifi_credentials;
      __database_service.get_wifi_config_table(&_wifi_credentials);
      if( _wifi_credentials.stationCount() > 1 ){
        this->scanAndJoinStation(0, true);
      }else{
        this->configure_wifi_station(&_wifi_credentials);
      }
      _ClearObject(&_wifi_credentials);
      break;
    }

    case 3: {
      // Heavy: drop, async-scan for the SSID, then begin() with the best BSSID.
      #ifndef IGNORE_FREE_RELAY_CONNECTIONS
      this->m_wifi->disconnect(false);
      this->m_wifi->scanNetworksAsync( [&](int _scanCount) {
        this->scan_aps_and_configure_wifi_station_async(_scanCount);
      }, false);
      #else
      // No scan path available — fall back to medium behavior.
      this->m_wifi->disconnect(false);
      wifi_config_table _wifi_credentials;
      __database_service.get_wifi_config_table(&_wifi_credentials);
      if( _wifi_credentials.stationCount() > 1 ){
        this->scanAndJoinStation(0, true);
      }else{
        this->configure_wifi_station(&_wifi_credentials);
      }
      _ClearObject(&_wifi_credentials);
      #endif
      break;
    }

    case 4:
    default: {
      // Radio reset: turn off, re-init, re-bring up STA and AP.
      // Briefly disrupts the soft-AP — accepted at this severity tier.
      LogI("WiFi tier 4: radio reset\n");
      this->m_wifi->disconnect(true);
      this->m_wifi->enableSTA(false);
      this->m_wifi->enableAP(false);
      this->serviceSetTimeout( [&]() {
        wifi_config_table _wifi_credentials;
        __database_service.get_wifi_config_table(&_wifi_credentials);
        this->m_wifi->init();
        this->m_wifi->setAutoReconnect(false);
        this->configure_wifi_station(&_wifi_credentials);
        this->configure_wifi_access_point(&_wifi_credentials);
        _ClearObject(&_wifi_credentials);
      }, 500, __i_dvc_ctrl.millis_now() );
      break;
    }

#ifdef ALLOW_DEVICE_RESET_ON_WIFI_CONNECT_FAILURES
    case 5: {

      LogI("WiFi tier 5: device reset\n");
      SysLogE("WiFi: no network for %u s, restarting the device\n", (unsigned)(down_ms / 1000));
      __i_dvc_ctrl.resetDevice();
      break;
    }
#endif
  }
}

/**
 * print wifi configs to terminal
 */
void WiFiServiceProvider::printConfigToTerminal(iTerminalInterface *terminal)
{
  if( nullptr != terminal ){

    wifi_config_table _table;
    __database_service.get_wifi_config_table(&_table);
    char _ip[20];

    terminal->writeln();
    terminal->writeln_ro(RODT_ATTR("Station Configs :"));
    _table.normalizeStations();
    for( uint8_t _rank = 0; _rank < WIFI_STA_MAX; _rank++ ){
      int8_t _slot = _table.stationByRank(_rank);
      if( _slot < 0 ){
        break;
      }
      terminal->write_pad(pdiutil::to_string((uint32_t)(_rank + 1)).c_str(), 3);
      terminal->write_pad(_table.stationSsid((uint8_t)_slot), WIFI_SSID_BUF_SIZE);
      terminal->writeln_ro(0 != _table.stationPassword((uint8_t)_slot)[0] ? RODT_ATTR("********") : RODT_ATTR("-"));
    }

    __int_ip_to_str( _ip, _table.sta_local_ip, 20 ); terminal->write(_ip); terminal->write_ro(RODT_ATTR("\t"));
    __int_ip_to_str( _ip, _table.sta_gateway, 20 ); terminal->write(_ip); terminal->write_ro(RODT_ATTR("\t"));
    __int_ip_to_str( _ip, _table.sta_subnet, 20 ); terminal->write(_ip); terminal->write_ro(RODT_ATTR("\t")); terminal->putln();

    terminal->writeln();
    terminal->writeln_ro(RODT_ATTR("Access Configs :"));
    terminal->write(_table.ap_ssid); terminal->write_ro(RODT_ATTR("\t"));
    terminal->write_ro(0 != _table.ap_password[0] ? RODT_ATTR("********") : RODT_ATTR("-")); terminal->write_ro(RODT_ATTR("\t"));

    __int_ip_to_str( _ip, _table.ap_local_ip, 20 ); terminal->write(_ip); terminal->write_ro(RODT_ATTR("\t"));
    __int_ip_to_str( _ip, _table.ap_gateway, 20 ); terminal->write(_ip); terminal->write_ro(RODT_ATTR("\t"));
    __int_ip_to_str( _ip, _table.ap_subnet, 20 ); terminal->writeln(_ip);

    terminal->writeln();
    terminal->write_ro(RODT_ATTR("STA MAC :"));
    terminal->writeln(this->m_wifi->macAddress().c_str());

    terminal->writeln();
    terminal->write_ro(RODT_ATTR("AP MAC :"));
    terminal->writeln(this->m_wifi->softAPmacAddress().c_str());
  }
}

#define WIFI_STATUS_KEY_WIDTH 10

/**
 * Write one indented status key, padded so the values line up under each other.
 */
static void writeStatusKey(iTerminalInterface *terminal, const char *_key, uint32_t _len){
  terminal->write_ro(RODT_ATTR("         "));
  terminal->write_pad_ro(_key, _len, WIFI_STATUS_KEY_WIDTH);
  terminal->write_ro(RODT_ATTR("- "));
}

/**
 * print service status to terminal
 */
void WiFiServiceProvider::printStatusToTerminal(iTerminalInterface *terminal){

  // every line below reads the radio, which is only attached once the service
  // has been handed one at init
  if( nullptr != terminal && nullptr != this->m_wifi ){

    pdiutil::string stname = NOT_APPLICABLE;
    pdiutil::string apname = NOT_APPLICABLE;

    terminal->writeln();

    wifi_config_table _table;
    __database_service.get_wifi_config_table(&_table);
    apname = _table.ap_ssid;
    stname = (this->m_sta_slot >= 0 && this->m_sta_slot < WIFI_STA_MAX) ? _table.stationSsid((uint8_t)this->m_sta_slot) : "";

    if( !_table.sta_enable ){

      terminal->writeln_ro((RODT_ATTR("station : off")));

    }else if( __status_wifi.wifi_connected ){
      
      stname = this->m_wifi->SSID();

      terminal->writeln_ro((RODT_ATTR("station : ")));

      writeStatusKey(terminal, RODT_ATTR("ssid"), 4);
      terminal->writeln(stname.c_str());

      writeStatusKey(terminal, RODT_ATTR("ip"), 2);
      terminal->writeln(((pdiutil::string)this->m_wifi->localIP()).c_str());

      writeStatusKey(terminal, RODT_ATTR("gateway"), 7);
      terminal->writeln(((pdiutil::string)this->m_wifi->gatewayIP()).c_str());

      writeStatusKey(terminal, RODT_ATTR("bssid"), 5);
      uint8_t *bssid = this->m_wifi->BSSID();
      if(nullptr != bssid){
        char macstr[36] = {0};
        pdiutil::string _mac_fmt_ro = CHARPTR_WRAP("%02X:%02X:%02X:%02X:%02X:%02X");
        __snprintf(macstr, sizeof(macstr), _mac_fmt_ro.c_str(), bssid[0], bssid[1], bssid[2], bssid[3], bssid[4], bssid[5]);
        terminal->writeln(macstr);
      }else{
        terminal->putln();
      }

      writeStatusKey(terminal, RODT_ATTR("rssi"), 4);
  		terminal->writeln((int32_t)this->m_wifi->RSSI());

      writeStatusKey(terminal, RODT_ATTR("netstatus"), 9);
  		terminal->writeln((int32_t)__status_wifi.internet_available);

    }else{

      terminal->write_ro((RODT_ATTR("station : failing to connect \"")));
      terminal->write(stname.c_str());
      terminal->writeln_ro((RODT_ATTR("\", will retry soon. make sure it's availability OR reconfigure.")));
    }

    terminal->putln();

    if( !_table.ap_enable ){
      terminal->writeln_ro((RODT_ATTR("access point : off")));
      return;
    }

    terminal->writeln_ro((RODT_ATTR("access point : ")));
    
    writeStatusKey(terminal, RODT_ATTR("ssid"), 4);
    terminal->writeln(apname.c_str());
    
    writeStatusKey(terminal, RODT_ATTR("ip"), 2);
    terminal->writeln(((pdiutil::string)this->m_wifi->softAPIP()).c_str());

    writeStatusKey(terminal, RODT_ATTR("bssid"), 5);
    terminal->writeln(this->m_wifi->softAPmacAddress().c_str());
  }
}


WiFiServiceProvider __wifi_service;

#endif