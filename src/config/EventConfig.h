/*************************** Event Config page ********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 1st June 2019
******************************************************************************/
#ifndef _EVENT_CONFIG_H_
#define _EVENT_CONFIG_H_

#include "Common.h"

/**
 * max event listener callbacks
 */
#define MAX_EVENT_LISTENERS	MAX_SCHEDULABLE_TASKS

/**
* available event names
*/
enum event_name : uint8_t {

  EVENT_WIFI_STA_CONNECTED = 0,
  EVENT_WIFI_STA_GOT_IP,
  EVENT_WIFI_STA_DISCONNECTED,
  EVENT_WIFI_AP_STACONNECTED,
  EVENT_WIFI_AP_STADISCONNECTED,
  EVENT_WIFI_INTERNET_UP,
  EVENT_WIFI_INTERNET_DOWN,
  EVENT_FACTORY_RESET,
  EVENT_SERIAL_AVAILABLE,

  EVENT_TIME_SYNC,
  EVENT_TIME_SECOND,
  EVENT_TIME_MINUTE,

  EVENT_DEVICE_ADDED,
  EVENT_DEVICE_REMOVED,

  EVENT_POWER_SUSPEND,
  EVENT_POWER_RESUME,

  EVENT_NAME_MAX,
};
typedef enum event_name event_name_t;

/**
* event listener struct type for event
*/
#define EVENT_LISTENER_ID_INVALID (-1)   /* no listener, and nothing to remove */

#ifndef MAX_EVENT_LISTENER_ID
#define MAX_EVENT_LISTENER_ID 32000      /* highest id handed out before they start again */
#endif

typedef struct event_listener {

  // Default Constructor
  event_listener(){
    clear();
  }

  // Clear members method
  void clear(){
    _event = EVENT_NAME_MAX;
    _event_handler = nullptr;
    _id = EVENT_LISTENER_ID_INVALID;
  }

  event_name_t _event;
  CallBackVoidPointerArgFn _event_handler;
  int16_t _id;
} event_listener_t;

#endif
