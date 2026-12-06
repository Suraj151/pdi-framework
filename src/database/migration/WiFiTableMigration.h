/************************* WiFi Table Migration *********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

The layouts the wifi table kept before its current one, and the steps that carry
a record written in one of them into the current layout. A step stays here as
history once DatabaseMigration no longer calls it.

Author          : Suraj I.
created Date    : 30th Nov 2026
******************************************************************************/

#ifndef _WIFI_TABLE_MIGRATION_H_
#define _WIFI_TABLE_MIGRATION_H_

#include <config/Config.h>

#ifdef ENABLE_WIFI_SERVICE

/* bytes each name and password took in version 1 of the wifi record */
#define WIFI_V1_BUF_SIZE 30

/**
 * one station as version 1 of the wifi record kept it.
 */
struct wifi_station_v1_t {
  char ssid[WIFI_V1_BUF_SIZE];
  char password[WIFI_V1_BUF_SIZE];
  uint8_t prio;
};

/**
 * the wifi record as version 1 of the table kept it, with every name and
 * password in WIFI_V1_BUF_SIZE bytes.
 */
struct wifi_configs_v1 {
  char sta_ssid[WIFI_V1_BUF_SIZE];
  char sta_password[WIFI_V1_BUF_SIZE];
  char ap_ssid[WIFI_V1_BUF_SIZE];
  char ap_password[WIFI_V1_BUF_SIZE];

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
  wifi_station_v1_t sta_more[WIFI_STA_MAX - 1];
#endif
};

/**
 * WiFiTableMigration
 *
 * Each step takes a record written by one earlier version of the wifi table,
 * whose stored bytes sit at the start of _table, into the current layout.
 */
struct WiFiTableMigration {

  /**
   * carry a version 1 record: the stored bytes are lifted out, the record is
   * reset to its defaults, and every field the stored bytes held whole is
   * copied back into its wider place; a field past the end of a short record
   * keeps its default.
   *
   * @param   wifi_configs*  _table
   * @param   uint16_t       _stored_len
   * @return  bool           true when the record is usable
   */
  static bool fromV1(wifi_configs *_table, uint16_t _stored_len);
};

#endif

#endif
