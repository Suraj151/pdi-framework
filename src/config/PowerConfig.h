/****************************** Power Config **********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 20th Nov 2026
******************************************************************************/

#ifndef _POWER_CONFIG_H_
#define _POWER_CONFIG_H_

#ifndef POWER_RETAIN_SLOTS
#define POWER_RETAIN_SLOTS 4                /* words a port keeps across a deep sleep */
#endif

#ifndef POWER_FREQ_MAX
#define POWER_FREQ_MAX 4                    /* processor clocks a port lists */
#endif

#define POWER_SLEEP_MAX_S 86400             /* longest sleep the power command asks for */
#define POWER_TX_DBM_MAX 21                 /* highest radio power the power command takes */

#define POWER_PROFILE_PERFORMANCE 0
#define POWER_PROFILE_BALANCED 1
#define POWER_PROFILE_SAVER 2

#define POWER_NAME_PERFORMANCE "performance"
#define POWER_NAME_BALANCED "balanced"
#define POWER_NAME_SAVER "power-saver"
#define POWER_NAME_RADIO_NONE "none"
#define POWER_NAME_RADIO_MIN "min"
#define POWER_NAME_RADIO_MAX "max"

#define POWER_KEY_PROFILE "profile"
#define POWER_KEY_CPU "cpu_mhz"
#define POWER_KEY_RADIO "radio"
#define POWER_KEY_TX "tx_dbm"
#define POWER_KEY_OFF_WIRED "off_wired"

#define POWER_VERB_PROFILE "profile"
#define POWER_VERB_CPU "cpu"
#define POWER_VERB_RADIO "radio"
#define POWER_VERB_TX "txpower"
#define POWER_VERB_HOLD "hold"
#define POWER_VERB_RELEASE "release"
#define POWER_VERB_STANDBY "standby"
#define POWER_VERB_OFF "off"
#define POWER_VERB_WAKE "wake"

#define POWER_WAKE_NAME_UNKNOWN "unknown"
#define POWER_WAKE_NAME_POWER_ON "power-on"
#define POWER_WAKE_NAME_RESET_PIN "reset pin"
#define POWER_WAKE_NAME_SOFTWARE "software"
#define POWER_WAKE_NAME_TIMER "timer"
#define POWER_WAKE_NAME_PIN "pin"
#define POWER_WAKE_NAME_WATCHDOG "watchdog"
#define POWER_WAKE_NAME_BROWNOUT "brown-out"
#define POWER_WAKE_NAME_EXCEPTION "exception"

#define POWER_STATE_STANDBY "standby"
#define POWER_STATE_OFF "off"

#endif
