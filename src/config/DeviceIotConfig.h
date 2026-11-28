/*************************** Device IOT Config page ***************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 1st June 2019
******************************************************************************/
#ifndef _DEVICE_IOT_CONFIG_H_
#define _DEVICE_IOT_CONFIG_H_

#include "Common.h"
#include <config/MqttConfig.h>


#define DEVICE_IOT_PACKET_VERSION      "1.0.0"

#define DEVICE_IOT_OTP_REQ_URL         "/api/fordevice/get-otp?mac_id=[mac]&duid=[duid]"
#define DEVICE_IOT_HOST_BUF_SIZE       50
#define DEVICE_IOT_OTP_KEY             "otp"
#define DEVICE_IOT_OTP_STATUS_KEY      "status"
#define DEVICE_IOT_OTP_LENGTH          10
#define DEVICE_IOT_OTP_API_RESP_LENGTH 100

#define SENSOR_DATA_PUBLISH_FREQ            300	// every 300 seconds
#define SENSOR_DATA_SAMPLING_PER_PUBLISH		10  // 10 samples for each publish to average and send feature
#define SENSOR_DATA_PUBLISH_FREQ_MIN_LIMIT	1
#define SENSOR_DATA_PUBLISH_FREQ_MAX_LIMIT	3600
#define SENSOR_DATA_SAMPLES_PER_PUBLISH_MAX_BUFF	100
#define SENSOR_DATA_SAMPLES_PER_PUBLISH_MAX_LIMIT	60

#define DEVICE_IOT_CONFIG_REQ_URL             "/api/fordevice/get-config?mac_id=[mac]&duid=[duid]"
// #define DEVICE_IOT_EVENTS_REQ_URL             "/api/fordevice/get-events?mac_id=[mac]&duid=[duid]"
#define DEVICE_IOT_CONFIG_RESP_MAX_SIZE       500
#define DEVICE_IOT_CONFIG_DEVICEID_KEY        "did"
#define DEVICE_IOT_CONFIG_CHANNEL_HOST_KEY    "channelhost"
#define DEVICE_IOT_CONFIG_CHANNEL_PORT_KEY    "channelport"
#define DEVICE_IOT_CONFIG_CHANNEL_SECURE_KEY  "channelsecure"
#define DEVICE_IOT_CONFIG_CHANNEL_READ_KEY    "channelread"
#define DEVICE_IOT_CONFIG_CHANNEL_WRITE_KEY   "channelwrite"
#define DEVICE_IOT_CONFIG_CHANNEL_MAX_BUFF_SIZE       DEVICE_IOT_HOST_BUF_SIZE
#define DEVICE_IOT_CONFIG_INTERFACE_READ_KEY  "ifaceread"
#define DEVICE_IOT_CONFIG_INTERFACE_WRITE_KEY "ifacewrite"
#define DEVICE_IOT_CONFIG_INTERFACE_EVENT_KEY "ifaceevent"
#define DEVICE_IOT_CONFIG_DATA_RATE_KEY       "datarate"
#define DEVICE_IOT_CONFIG_SAMPLING_RATE_KEY   "samplerate"
#define DEVICE_IOT_CONFIG_MQTT_KEEP_ALIVE_KEY "keepalive"
#define DEVICE_IOT_CONFIG_RECONFIGURE_KEY     "reconfig"
#define DEVICE_IOT_MQTT_KEEP_ALIVE_MIN        10
#define DEVICE_IOT_MQTT_KEEP_ALIVE_MAX        600

#define DEVICE_IOT_DEFAULT_CHANNEL_DATA_HOST  "192.168.0.100"
#define DEVICE_IOT_DEFAULT_CHANNEL_DATA_PORT  1883
#define DEVICE_IOT_MQTT_WILL_TOPIC            "disconnect"

#define DEVICE_IOT_DUID_MAX_LENGTH            100

#define DEVICE_IOT_KEY_BYTES                  32
#define DEVICE_IOT_KEY_BUF_SIZE               ((DEVICE_IOT_KEY_BYTES * 2) + 1)
#define DEVICE_IOT_AUTH_KEY_USER              "key"
#define DEVICE_IOT_AUTH_MAC_USER              "mac"

struct device_iot_configs {

  // Default Constructor
  device_iot_configs(){
    clear();
  }

  // Clear members method
  void clear(){
    memset((void *)this, 0, sizeof(*this));
    memset(device_iot_host, 0, DEVICE_IOT_HOST_BUF_SIZE);
    memset(device_iot_duid, 0, DEVICE_IOT_DUID_MAX_LENGTH);
    memset(device_iot_key, 0, DEVICE_IOT_KEY_BUF_SIZE);
  }

  char device_iot_host[DEVICE_IOT_HOST_BUF_SIZE];
  char device_iot_duid[DEVICE_IOT_DUID_MAX_LENGTH];
  char device_iot_key[DEVICE_IOT_KEY_BUF_SIZE];
};

// const device_iot_configs PROGMEM _device_iot_config_defaults = {
//   {0},{0},{0}
// };

const size_t device_iot_config_size = sizeof(device_iot_configs) + 5;

using device_iot_config_table = device_iot_configs;

#endif
