/****************************** OTA Config page *******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 1st June 2019
******************************************************************************/
#ifndef _OTA_CONFIG_H_
#define _OTA_CONFIG_H_

#include "Common.h"

#define OTA_HOST_BUF_SIZE           50
#define OTA_VERSION_KEY             "latest"
#define OTA_VERSION_LENGTH          15
#define OTA_VERSION_API_RESP_LENGTH OTA_HOST_BUF_SIZE
#define OTA_API_CHECK_DURATION      15000

#define OTA_VERSION_CHECK_URL       "/api/fordevice/ota-version?mac_id=[mac]&duid=[duid]"
#define OTA_BINARY_DOWNLOAD_URL     "/api/fordevice/ota-bin?mac_id=[mac]&duid=[duid]&version="

/**
 * enable/disable ota config modification here
 */
#define ALLOW_OTA_CONFIG_MODIFICATION

/**
 * enable/disable the ota /etc/ota/ota.conf settings file here. each entry it
 * needs costs a filesystem block, so it is left to the board whether there is
 * room for one.
 */
#ifdef ENABLE_STORAGE_SERVICE
// #define ENABLE_OTA_CONFIG_FILE
#endif

// leading byte every esp firmware image carries, checked before a local image
// is written so a wrong file cannot brick the device
#ifndef OTA_IMAGE_MAGIC_BYTE
#define OTA_IMAGE_MAGIC_BYTE        0xE9
#endif

#ifndef OTA_FILE_READ_CHUNK_SIZE
#define OTA_FILE_READ_CHUNK_SIZE    1024
#endif

#ifndef OTA_IMAGE_FILE_EXTENSION
#define OTA_IMAGE_FILE_EXTENSION    ".bin"
#endif

struct ota_configs {

  // Default Constructor
  ota_configs(){
    clear();
  }

  // Clear members method
  void clear(){
    memset((void *)this, 0, sizeof(*this));
    memset(ota_host, 0, OTA_HOST_BUF_SIZE);
  }

  char ota_host[OTA_HOST_BUF_SIZE];
};

// const ota_configs PROGMEM _ota_config_defaults = {
//   {0}, 80
// };

const size_t ota_config_size = sizeof(ota_configs) + 5;

using ota_config_table = ota_configs;

#endif
