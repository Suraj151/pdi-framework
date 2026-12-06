/************************* WiFi Table Migration *********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 30th Nov 2026
******************************************************************************/

#include "WiFiTableMigration.h"

#ifdef ENABLE_WIFI_SERVICE

#include <utility/StringOperations.h>
#include <utility/Utility.h>

bool WiFiTableMigration::fromV1(wifi_configs *_table, uint16_t _stored_len)
{
  if( nullptr == _table ){
    return false;
  }

  wifi_configs_v1 _old;
  memset(&_old, 0, sizeof(_old));
  memcpy(&_old, _table, _stored_len < sizeof(_old) ? _stored_len : sizeof(_old));
  _table->clear();

  auto _held = [&](size_t _offset, size_t _size) -> bool {
    return _offset + _size <= _stored_len;
  };
  auto _text = [&](char *_to, uint32_t _tosize, const char *_from, size_t _offset){
    if( _held(_offset, WIFI_V1_BUF_SIZE) ){
      __copy_to_buffer(_to, _tosize, _from, (uint32_t)strnlen(_from, WIFI_V1_BUF_SIZE));
    }
  };

  _text(_table->sta_ssid, WIFI_SSID_BUF_SIZE, _old.sta_ssid, offsetof(wifi_configs_v1, sta_ssid));
  _text(_table->sta_password, WIFI_PASSWORD_BUF_SIZE, _old.sta_password, offsetof(wifi_configs_v1, sta_password));
  _text(_table->ap_ssid, WIFI_SSID_BUF_SIZE, _old.ap_ssid, offsetof(wifi_configs_v1, ap_ssid));
  _text(_table->ap_password, WIFI_PASSWORD_BUF_SIZE, _old.ap_password, offsetof(wifi_configs_v1, ap_password));

  if( _held(offsetof(wifi_configs_v1, sta_local_ip), 6 * 4) ){
    memcpy(_table->sta_local_ip, _old.sta_local_ip, 4);
    memcpy(_table->sta_gateway, _old.sta_gateway, 4);
    memcpy(_table->sta_subnet, _old.sta_subnet, 4);
    memcpy(_table->ap_local_ip, _old.ap_local_ip, 4);
    memcpy(_table->ap_gateway, _old.ap_gateway, 4);
    memcpy(_table->ap_subnet, _old.ap_subnet, 4);
  }
  if( _held(offsetof(wifi_configs_v1, sta_enable), sizeof(_old.sta_enable)) ){
    _table->sta_enable = _old.sta_enable;
  }
  if( _held(offsetof(wifi_configs_v1, ap_enable), sizeof(_old.ap_enable)) ){
    _table->ap_enable = _old.ap_enable;
  }
  if( _held(offsetof(wifi_configs_v1, sta_prio), sizeof(_old.sta_prio)) ){
    _table->sta_prio = _old.sta_prio;
  }
#if WIFI_STA_MAX > 1
  for( uint8_t i = 0; i < WIFI_STA_MAX - 1; i++ ){
    size_t _at = offsetof(wifi_configs_v1, sta_more) + i * sizeof(wifi_station_v1_t);
    if( !_held(_at, sizeof(wifi_station_v1_t)) ){
      break;
    }
    _text(_table->sta_more[i].ssid, WIFI_SSID_BUF_SIZE, _old.sta_more[i].ssid, _at);
    _text(_table->sta_more[i].password, WIFI_PASSWORD_BUF_SIZE, _old.sta_more[i].password, _at + WIFI_V1_BUF_SIZE);
    _table->sta_more[i].prio = _old.sta_more[i].prio;
  }
#endif

  _ClearObject(&_old);
  return true;
}

#endif
