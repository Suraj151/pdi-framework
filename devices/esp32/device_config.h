/************************ ESP32 device Config *********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 1st Jan 2026
******************************************************************************/

#ifndef _ESP32_DEVICE_CONFIG_H_
#define _ESP32_DEVICE_CONFIG_H_

/* the port names itself so the framework can test for it without a selection chain */
#define DEVICE_ESP32

#include <Arduino.h>

#define RODT_ATTR(v) (const char*)F(v)
#define PROG_RODT_ATTR PROGMEM
#define PROG_RODT_PTR PGM_P

#define strcat_ro strcat_P
#define strncat_ro strncat_P
#define strcpy_ro strcpy_P
#define strncpy_ro strncpy_P
#define strlen_ro strlen_P
#define strcmp_ro strcmp_P
#define strncmp_ro strncmp_P
#define memcpy_ro memcpy_P

extern portMUX_TYPE __pdi_critical_mux;
#define CRITICAL_SECTION_ENTER portENTER_CRITICAL_SAFE(&__pdi_critical_mux);   /* one spinlock across both cores, from a task or an interrupt */
#define CRITICAL_SECTION_EXIT  portEXIT_CRITICAL_SAFE(&__pdi_critical_mux);
#define NESTED_CRITICAL_SECTION_ENTER portENTER_CRITICAL_SAFE(&__pdi_critical_mux);
#define NESTED_CRITICAL_SECTION_EXIT  portEXIT_CRITICAL_SAFE(&__pdi_critical_mux);

#define CMD_SIZE_MAX                16  ///< Maximum size of a command.
#define CMD_OPTION_MAX              6   ///< Maximum number of options for a command.
#define CMD_OPTION_SIZE_MAX         3   ///< Maximum size of an option.

#define PDI_MAX_SESSIONS            7
#define SSH_MAX_SESSIONS            4
#define TELNET_MAX_SESSIONS         2
#define MAX_SERVICE_TASKS           12
#define SCRIPT_MAX_DEPTH            4
#define TCP_WRITE_DRAIN_TIMEOUT_MS  (MILLISECOND_DURATION_1000/2)
#define WIFI_TX_POWER_QUARTER_DBM_MIN 8     /* lowest radio power the driver takes, 2 dBm in quarter-dBm steps */
#define WIFI_TX_POWER_QUARTER_DBM_MAX 84    /* highest radio power the driver takes, 21 dBm in quarter-dBm steps */
#define SSH_SFTP_READ_MAX           16384
#define SSH_RX_PACKET_MAX           16384
#define SSH_TX_QUEUE_MAX            32768
#define MQTT_PACKET_MAX             8192
#define MQTT_SEND_QUEUE_MAX         16384
#define MQTT_INFLIGHT_MAX           8
#define TCP_WRITE_CHUNK_MAX         1436
#define TCP_UNACKED_MAX             TCP_SND_BUF

#define PDI_NET_STACK_LWIP
#define LWIP_CHAIN_GUARD_BEGIN { lwip_lock_t _pdi_chain; pdi_lwip_lock(_pdi_chain);   /* the receive chain is shared with the tcpip thread under its core lock */
#define LWIP_CHAIN_GUARD_END pdi_lwip_unlock(_pdi_chain); }

/**
 * gpio pin counts - per esp32 variant
 * C3 and H2 have fewer GPIOs available after excluding flash/USB/UART/boot-strap,
 * so their user-pin count is trimmed accordingly.
 */
#if defined(CONFIG_IDF_TARGET_ESP32C3) || defined(CONFIG_IDF_TARGET_ESP32H2)
#define MAX_DIGITAL_GPIO_PINS         8
#define MAX_ANALOG_GPIO_PINS          4
#else /* ESP32 WROOM, S2, S3, C6 */
#define MAX_DIGITAL_GPIO_PINS         12
#define MAX_ANALOG_GPIO_PINS          4
#endif
#define ANALOG_GPIO_RESOLUTION        4096

/**
 * define max number of tables in database
 */
#define MAX_DB_TABLES 15

/**
 * Bytes a pipe carries between two stages.
 */
#define PDI_PIPE_CAPACITY 6*1024

#define SD_CLOCK_HZ 4000000 /* sd card transfer clock in Hz */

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
#define DEVICE_SUPPORTS_TLS_CERT_GENERATION

#define DEVICE_SUPPORTS_NTP
#define DEVICE_SUPPORTS_PROGRAM_EXEC
#define DEVICE_SUPPORTS_DRIVER_CORE
#define DEVICE_SUPPORTS_I2S
#define DEVICE_SUPPORTS_I2C
#define DEVICE_SUPPORTS_SPI
/* the core already links FatFs, so the vendored copy stays out of the build */
#define DEVICE_PROVIDES_FATFS
// device yield is valid from any task, so blocking network calls may run off the main loop
#define DEVICE_SUPPORTS_OFFLOOP_NETWORK_TASK

#define PROGRAM_EXEC_STACK_SIZE     (8 * 1024)
#define PDI_POSIX_MAX_SOCKETS       4           /* sockets the POSIX layer's callers may hold together */

/**
 * enable/disable ota upgrade strategies
 */
#define MAKE_STREAM_DIRECT_OTA_UPGRADE
// #ifdef ENABLE_STORAGE_SERVICE
// #define MAKE_STORAGE_DEPENDENT_OTA_UPGRADE
// #endif

/**
 * enable by default https for esp32 here.
 */
#if defined(DEVICE_SUPPORTS_TLS) && defined(DEVICE_SUPPORTS_CONTEXTUAL_EXECUTION)
#define ENABLE_HTTPS_SERVER
#endif


#endif // _ESP32_DEVICE_CONFIG_H_
