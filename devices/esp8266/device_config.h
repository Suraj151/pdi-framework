/**************************** ESP8266 device Config ***************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 1st Jan 2026
******************************************************************************/

#ifndef _ESP8266_DEVICE_CONFIG_H_
#define _ESP8266_DEVICE_CONFIG_H_

/* the port names itself so the framework can test for it without a selection chain */
#define DEVICE_ESP8266

#include <Arduino.h>


#define RODT_ATTR(v) (const char*)F(v)
#define PROG_RODT_ATTR PROGMEM
#define PROG_RODT_PTR PGM_P

#define CRITICAL_SECTION_ENTER noInterrupts();
#define CRITICAL_SECTION_EXIT interrupts();

#define NESTED_CRITICAL_SECTION_ENTER cli();
#define NESTED_CRITICAL_SECTION_EXIT sei();

#define strcat_ro strcat_P
#define strncat_ro strncat_P
#define strcpy_ro strcpy_P
#define strncpy_ro strncpy_P
#define strlen_ro strlen_P
#define strcmp_ro strcmp_P
#define strncmp_ro strncmp_P
#define memcpy_ro memcpy_P

#define TCP_WRITE_DRAIN_TIMEOUT_MS    (MILLISECOND_DURATION_1000/2)
#define TCP_WRITE_CHUNK_MAX           536
#define TCP_UNACKED_MAX               TCP_SND_BUF

#define SERIAL_BOOT_RX_QUIET_MS       (MILLISECOND_DURATION_1000/20)

#define WIFI_STA_PHY_DEFAULT          PHY_MODE_11G  /* radio standard the station joins with first */
#define WIFI_PHY_FALLBACK_FAILS       3   /* failed joins before the other radio standard is tried */
#define WIFI_DISCONNECT_LOGS_MAX      4   /* disconnect reasons logged between two joins */
#define WIFI_RADIO_SAVE_MAX_LISTEN    3   /* beacons the station sleeps through at the highest radio saving */

#define PDI_NET_STACK_LWIP

#define CMD_SIZE_MAX                  16  /* longest command name plus its terminator */
#define CMD_OPTION_MAX                6   ///< Maximum number of options for a command.

/**
 * session table and the transport pools that draw from it
 */
#define PDI_MAX_SESSIONS              5
#define SSH_MAX_SESSIONS              2
#define SSH_MAX_TRANSFERS             1   /* sftp sessions that may run at once; one more is refused */
#define SSH_RX_PACKET_MAX             4096
#define SSH_TX_QUEUE_MAX              4096
#define TELNET_MAX_SESSIONS           2

/**
 * gpio pin counts
 */
#define MAX_DIGITAL_GPIO_PINS         9
#define MAX_ANALOG_GPIO_PINS          1

/**
 * define max number of tables in database
 */
#define MAX_DB_TABLES 15

/**
 * Bytes a pipe carries between two stages.
 */
#define PDI_PIPE_CAPACITY 2.5*1024

/**
 * device can spare the ram the record ciphers need
 */
#ifndef PDI_NO_DB_SEALING
#define DEVICE_SUPPORTS_DB_SEALING
#endif

/**
 * enable/disable storage service
 */
#ifndef PDI_NO_STORAGE_SERVICE
#define ENABLE_STORAGE_SERVICE
#endif

/**
 * enable/disable network service here
 */
#ifndef PDI_NO_NETWORK_SERVICE
#define ENABLE_NETWORK_SERVICE
#endif

/**
 * enable/disable auth service here
 */
#ifndef PDI_NO_AUTH_SERVICE
#define ENABLE_AUTH_SERVICE
#endif

/**
 * enable/disable cmd service here
 */
#ifndef PDI_NO_CMD_SERVICE
#define ENABLE_CMD_SERVICE
#endif

/**
 * device capabilities (read by common config to gate optional features)
 */
#define DEVICE_SUPPORTS_TLS
#define DEVICE_SUPPORTS_CONTEXTUAL_EXECUTION
// keep the preemptive scheduler off the sdk stack, which carries lwIP and other
// non reentrant callbacks. needed only when a task touches the network layer
#define DEVICE_AVOID_SDK_STACK_CONTEXT_SWITCH

/**
 * enable/disable ota upgrade strategies
 */
#define MAKE_STREAM_DIRECT_OTA_UPGRADE
// #ifdef ENABLE_STORAGE_SERVICE
// #define MAKE_STORAGE_DEPENDENT_OTA_UPGRADE
// #endif

#define DEVICE_SUPPORTS_OFFLOOP_NETWORK_TASK

#define DEVICE_SUPPORTS_NTP

#define DEVICE_SUPPORTS_DRIVER_CORE
#define DEVICE_SUPPORTS_I2C
#define DEVICE_SUPPORTS_SPI

#endif // _ESP8266_DEVICE_CONFIG_H_
