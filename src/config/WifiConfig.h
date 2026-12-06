/***************************** WiFi Config page *******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 1st June 2019
******************************************************************************/
#ifndef _WIFI_CONFIG_H_
#define _WIFI_CONFIG_H_

#include "Common.h"

/* bytes an ssid takes with its terminator, the 32 the standard allows */
#define WIFI_SSID_BUF_SIZE 33
/* bytes a password takes with its terminator: a 63 character passphrase or a 64 digit hex key */
#define WIFI_PASSWORD_BUF_SIZE 65
/* bytes a typed address may take on the wifi page, with its terminator */
#define WIFI_CONFIGS_IP_BUF_SIZE 20

#define DEFAULT_USERNAME     USER
#define DEFAULT_PASSWORD     PASSPHRASE

#define DEFAULT_SSID         USER
#define DEFAULT_PASSPHRASE   PASSPHRASE

const uint8_t DEFAULT_DNS_IP   [] = {8, 8, 8, 8};

const uint8_t DEFAULT_STA_LOCAL_IP [] = {0, 0, 0, 0};
const uint8_t DEFAULT_STA_GATEWAY  [] = {0, 0, 0, 0};
const uint8_t DEFAULT_STA_SUBNET   [] = {0, 0, 0, 0};

const uint8_t DEFAULT_AP_LOCAL_IP  [] = {192, 168, 0, 1};
const uint8_t DEFAULT_AP_GATEWAY   [] = {192, 168, 0, 1};
const uint8_t DEFAULT_AP_SUBNET    [] = {255, 255, 255, 0};

/**
 * enable/disable wifi config modification here
 */
#define ALLOW_WIFI_CONFIG_MODIFICATION
#define ALLOW_WIFI_SSID_PASSKEY_CONFIG_MODIFICATION_ONLY

/**
 * global wifi status
 */
typedef struct {
  bool wifi_connected;
  bool wifi_joined_since_boot;
  bool internet_available;
  uint32_t last_internet_millis;
  uint8_t ignore_bssid[6];
} __status_wifi_t;

extern __status_wifi_t __status_wifi;

/**
 * enable/disable the wifi /etc/wifi/wifi.conf settings file here. each entry it
 * needs costs a filesystem block, so it is left to the board whether there is
 * room for one.
 */
#ifdef ENABLE_STORAGE_SERVICE
// #define ENABLE_WIFI_CONFIG_FILE
#endif

#ifndef WIFI_STA_MAX
#define WIFI_STA_MAX 3 /* stations the device keeps and picks from by priority */
#endif

#define WIFI_PAGE_FIELD_STA_OPEN "sta_open" /* wifi page field: the station is saved without a password */
#define WIFI_PAGE_CHECKED "enable" /* the value a ticked wifi page box posts */

/**
 * one station the device can join. prio 1 is tried first; a slot with prio 0
 * holds no station.
 */
struct wifi_station_t {
  char ssid[WIFI_SSID_BUF_SIZE];
  char password[WIFI_PASSWORD_BUF_SIZE];
  uint8_t prio;
};

struct wifi_configs {

  // Default Constructor
  wifi_configs(){
    clear();
  }

  // Clear members method
  void clear(){
    memset((void *)this, 0, sizeof(*this));
    memset(sta_ssid, 0, WIFI_SSID_BUF_SIZE);
    memset(sta_password, 0, WIFI_PASSWORD_BUF_SIZE);
    memset(ap_ssid, 0, WIFI_SSID_BUF_SIZE);
    memset(ap_password, 0, WIFI_PASSWORD_BUF_SIZE);

    memcpy(sta_ssid, DEFAULT_SSID, sizeof(DEFAULT_SSID));
    memcpy(sta_password, DEFAULT_PASSPHRASE, sizeof(DEFAULT_PASSPHRASE));
    memcpy(ap_ssid, DEFAULT_USERNAME, sizeof(DEFAULT_USERNAME));
    memcpy(ap_password, DEFAULT_PASSWORD, sizeof(DEFAULT_PASSWORD));

    memcpy(sta_local_ip, DEFAULT_STA_LOCAL_IP, 4);
    memcpy(sta_gateway, DEFAULT_STA_GATEWAY, 4);
    memcpy(sta_subnet, DEFAULT_STA_SUBNET, 4);

    memcpy(ap_local_ip, DEFAULT_AP_LOCAL_IP, 4);
    memcpy(ap_gateway, DEFAULT_AP_GATEWAY, 4);
    memcpy(ap_subnet, DEFAULT_AP_SUBNET, 4);

    sta_enable = true;
    ap_enable = false;

    sta_prio = 1;
#if WIFI_STA_MAX > 1
    memset(sta_more, 0, sizeof(sta_more));
#endif
  }

  /**
   * the ssid, password and priority of station slot i. slot 0 is the first
   * station the record has always carried, the rest follow it.
   */
  char *stationSsid(uint8_t i){
#if WIFI_STA_MAX > 1
    if( 0 != i ) return sta_more[i - 1].ssid;
#endif
    return sta_ssid;
  }

  char *stationPassword(uint8_t i){
#if WIFI_STA_MAX > 1
    if( 0 != i ) return sta_more[i - 1].password;
#endif
    return sta_password;
  }

  uint8_t &stationPrio(uint8_t i){
#if WIFI_STA_MAX > 1
    if( 0 != i ) return sta_more[i - 1].prio;
#endif
    return sta_prio;
  }

  /**
   * whether slot i holds a station.
   */
  bool hasStation(uint8_t i){
    return i < WIFI_STA_MAX && 0 != stationPrio(i) && 0 != stationSsid(i)[0];
  }

  /**
   * how many stations are kept.
   */
  uint8_t stationCount(){
    uint8_t count = 0;
    for( uint8_t i = 0; i < WIFI_STA_MAX; i++ ){
      if( hasStation(i) ) count++;
    }
    return count;
  }

  /**
   * the slot holding the station named ssid, -1 when none does.
   */
  int8_t findStation(const char *ssid, uint16_t len){
    for( uint8_t i = 0; i < WIFI_STA_MAX; i++ ){
      if( hasStation(i) && strlen(stationSsid(i)) == len && 0 == strncmp(stationSsid(i), ssid, len) ){
        return (int8_t)i;
      }
    }
    return -1;
  }

  /**
   * the slot of the station tried in the given place, 0 for the first; -1 past
   * the last station.
   */
  int8_t stationByRank(uint8_t rank){
    for( uint8_t i = 0; i < WIFI_STA_MAX; i++ ){
      if( hasStation(i) && stationPrio(i) == rank + 1 ){
        return (int8_t)i;
      }
    }
    return -1;
  }

  /**
   * put a station in slot i with the given priority.
   */
  void putStation(uint8_t i, const char *ssid, uint16_t ssidlen, const char *password, uint16_t passlen, uint8_t prio){
    memset(stationSsid(i), 0, WIFI_SSID_BUF_SIZE);
    memset(stationPassword(i), 0, WIFI_PASSWORD_BUF_SIZE);
    memcpy(stationSsid(i), ssid, ssidlen < WIFI_SSID_BUF_SIZE ? ssidlen : WIFI_SSID_BUF_SIZE - 1);
    if( nullptr != password ){
      memcpy(stationPassword(i), password, passlen < WIFI_PASSWORD_BUF_SIZE ? passlen : WIFI_PASSWORD_BUF_SIZE - 1);
    }
    stationPrio(i) = prio;
  }

  /**
   * keep a station: a known ssid takes the new password and keeps its place, a
   * new one goes into a free slot after the others. -1 when it is new and no
   * slot is free.
   */
  int8_t keepStation(const char *ssid, uint16_t ssidlen, const char *password, uint16_t passlen){
    int8_t at = findStation(ssid, ssidlen);
    if( at >= 0 ){
      putStation((uint8_t)at, ssid, ssidlen, password, passlen, stationPrio((uint8_t)at));
      return at;
    }
    for( uint8_t i = 0; i < WIFI_STA_MAX; i++ ){
      if( !hasStation(i) ){
        putStation(i, ssid, ssidlen, password, passlen, (uint8_t)(stationCount() + 1));
        return (int8_t)i;
      }
    }
    return -1;
  }

  /**
   * number the stations 1 to n in the order they are tried. a slot with an
   * ssid but no place, as the portal or the config file leaves one, goes after
   * the rest; one with a place but no ssid is emptied.
   */
  void normalizeStations(){
    uint8_t order[WIFI_STA_MAX];
    uint8_t count = 0;
    for( uint8_t i = 0; i < WIFI_STA_MAX; i++ ){
      if( 0 == stationSsid(i)[0] ){
        stationPrio(i) = 0;
        continue;
      }
      if( 0 == stationPrio(i) ){
        stationPrio(i) = 0xFF;
      }
      uint8_t at = count++;
      while( at > 0 && stationPrio(order[at - 1]) > stationPrio(i) ){
        order[at] = order[at - 1];
        at--;
      }
      order[at] = i;
    }
    for( uint8_t r = 0; r < count; r++ ){
      stationPrio(order[r]) = (uint8_t)(r + 1);
    }
  }

  /**
   * drop the station in slot i; the ones tried after it move up a place.
   */
  void removeStation(uint8_t i){
    if( !hasStation(i) ) return;
    uint8_t gone = stationPrio(i);
    putStation(i, "", 0, nullptr, 0, 0);
    for( uint8_t j = 0; j < WIFI_STA_MAX; j++ ){
      if( hasStation(j) && stationPrio(j) > gone ){
        stationPrio(j)--;
      }
    }
  }

  char sta_ssid[WIFI_SSID_BUF_SIZE];
  char sta_password[WIFI_PASSWORD_BUF_SIZE];
  char ap_ssid[WIFI_SSID_BUF_SIZE];
  char ap_password[WIFI_PASSWORD_BUF_SIZE];

  uint8_t sta_local_ip[4];
  uint8_t sta_gateway[4];
  uint8_t sta_subnet[4];

  uint8_t ap_local_ip[4];
  uint8_t ap_gateway[4];
  uint8_t ap_subnet[4];

  bool sta_enable;
  bool ap_enable;

  uint8_t sta_prio;
#if WIFI_STA_MAX > 1
  wifi_station_t sta_more[WIFI_STA_MAX - 1];
#endif
};

// const wifi_configs PROGMEM _wifi_config_defaults = {
//   DEFAULT_SSID, DEFAULT_PASSPHRASE, DEFAULT_USERNAME, DEFAULT_PASSWORD,
//   DEFAULT_STA_LOCAL_IP, DEFAULT_STA_GATEWAY, DEFAULT_STA_SUBNET,
//   DEFAULT_AP_LOCAL_IP, DEFAULT_AP_GATEWAY, DEFAULT_AP_SUBNET
// };

const size_t wifi_config_size = sizeof(wifi_configs) + 5;

using wifi_config_table = wifi_configs;

#endif
