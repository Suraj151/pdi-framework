/*********************** Device Control Interface *****************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 1st Jan 2024
******************************************************************************/

#include "DeviceControlInterface.h"

extern "C"
{
#include "gpio.h"
}
#include <coredecls.h>
#include "ExceptionsNotifier.h"
#include "core/Espnow.h"
#include "PingInterface.h"
#include "SerialInterface.h"

#if defined(ENABLE_NETWORK_SERVICE) && defined(PDI_NET_STACK_LWIP)
#include <interface/pdi/impl/modules/netif/NetifRegistry.h>
#include <interface/pdi/impl/modules/netif/lwip/LwipNetStackInterfaceImpl.h>
#endif
#ifdef ENABLE_CONTEXTUAL_EXECUTION
#include "threading/Preemptive.h"
#endif

#ifdef ENABLE_HTTP_CLIENT
#include <transports/http/HTTPClient.h>
#endif

#ifdef ENABLE_DRIVER_CORE
#include <interface/pdi/impl/drivers/BuiltInDrivers.h>
#endif

/**
 * DeviceControlInterface constructor.
 */
DeviceControlInterface::DeviceControlInterface()
{
}

/**
 * DeviceControlInterface destructor.
 */
DeviceControlInterface::~DeviceControlInterface()
{
}

/**
 * set the gpio mode
 */
void DeviceControlInterface::gpioMode(GPIO_MODE mode, gpio_id_t pin)
{
    // get the hw pin from map
    gpio_id_t hwpin = gpioFromPinMap(pin, (ANALOG_READ==mode));

    #ifdef ENABLE_CONTEXTUAL_EXECUTION
    m_mutex.lock();
    #endif

    switch (mode)
    {
    case DIGITAL_WRITE:
    case DIGITAL_BLINK:
    case ANALOG_WRITE:
        pinMode(hwpin, OUTPUT);
        break;
    case DIGITAL_READ:
    case OFF:
        pinMode(hwpin, INPUT);
        break;
    default:
        break;
    }

    #ifdef ENABLE_CONTEXTUAL_EXECUTION
    m_mutex.unlock();
    #endif
}

/**
 * write digital/analog to gpio
 */
void DeviceControlInterface::gpioWrite(GPIO_MODE mode, gpio_id_t pin, gpio_val_t value)
{
    // get the hw pin from map
    gpio_id_t hwpin = gpioFromPinMap(pin, (ANALOG_READ==mode));

    #ifdef ENABLE_CONTEXTUAL_EXECUTION
    m_mutex.lock();
    #endif

    switch (mode)
    {
    case DIGITAL_WRITE:
        digitalWrite(hwpin, value);
        break;
    case DIGITAL_BLINK:
        digitalWrite(hwpin, !gpioRead(DIGITAL_READ, pin));
        break;
    case ANALOG_WRITE:
        analogWrite(hwpin, value);
        break;
    default:
        break;
    }

    #ifdef ENABLE_CONTEXTUAL_EXECUTION
    m_mutex.unlock();
    #endif
}

/**
 * write digital/analog from gpio
 */
gpio_val_t DeviceControlInterface::gpioRead(GPIO_MODE mode, gpio_id_t pin)
{
    // get the hw pin from map
    gpio_id_t hwpin = gpioFromPinMap(pin, (ANALOG_READ==mode));
    gpio_val_t value = -1;

    #ifdef ENABLE_CONTEXTUAL_EXECUTION
    m_mutex.lock();
    #endif

    switch (mode)
    {
    case DIGITAL_READ:
        value = digitalRead(hwpin);
        break;
    case ANALOG_READ:
        value = analogRead(hwpin);
        break;
    default:
        break;
    }

    #ifdef ENABLE_CONTEXTUAL_EXECUTION
    m_mutex.unlock();
    #endif

    return value;
}

/**
 * return HW gpio pin number from its digital gpio number
 */
gpio_id_t DeviceControlInterface::gpioFromPinMap(gpio_id_t pin, bool isAnalog)
{
  gpio_id_t mapped_pin;

  // Map
  switch ( pin ) {

    case 0:
      mapped_pin = isAnalog ? 17 : 16;
      break;
    case 1:
      mapped_pin = 5;
      break;
    case 2:
      mapped_pin = 4;
      break;
    case 3:
      mapped_pin = 0;
      break;
    case 4:
      mapped_pin = 2;
      break;
    case 5:
      mapped_pin = 14;
      break;
    case 6:
      mapped_pin = 12;
      break;
    case 7:
      mapped_pin = 13;
      break;
    case 8:
      mapped_pin = 15;
      break;
    case 9:
      mapped_pin = 17; // A0 (ADC pseudo pin) - reached when _pin == MAX_DIGITAL_GPIO_PINS
      break;
    default:
      mapped_pin = INVALID_GPIO_NUMBER; // out-of-range user pin
  }

  return mapped_pin;
}

/**
 * return whether gpio is exceptional
 */
bool DeviceControlInterface::isExceptionalGpio(gpio_id_t pin)
{
  gpio_id_t hw = gpioFromPinMap(pin);
  for (uint8_t j = 0; j < sizeof(EXCEPTIONAL_GPIO_PINS); j++) {

    if( EXCEPTIONAL_GPIO_PINS[j] == hw )return true;
  }
#ifdef ENABLE_DRIVER_CORE
  if( isDriverGpio(hw) )return true;
#endif
  return false;
}

/**
 * Get new GpioBlinkerInterface instance.
 */
iGpioBlinkerInterface *DeviceControlInterface::createGpioBlinkerInstance(gpio_id_t pin, gpio_val_t duration)
{
    #ifdef ENABLE_CONTEXTUAL_EXECUTION
    m_mutex.lock();
    #endif

    iGpioBlinkerInterface * p = pdiutil::safe_new<GpioBlinkerInterface>(pin, duration);

    #ifdef ENABLE_CONTEXTUAL_EXECUTION
    m_mutex.unlock();
    #endif
    
    return p;
}

/**
 * Delete GpioBlinkerInterface instance.
 */
void DeviceControlInterface::releaseGpioBlinkerInstance(iGpioBlinkerInterface *instance)
{
    #ifdef ENABLE_CONTEXTUAL_EXECUTION
    m_mutex.lock();
    #endif

    pdiutil::safe_delete(instance);

    #ifdef ENABLE_CONTEXTUAL_EXECUTION
    m_mutex.unlock();
    #endif
}

/**
 * Init device specific features here
 */
void DeviceControlInterface::initDeviceSpecificFeatures()
{
    #ifdef ENABLE_ESP_NOW
    __espnow.begin( &__i_wifi );
    #endif

    #ifdef ENABLE_NETWORK_SERVICE
    __i_ping.init_ping( &__i_wifi );
    #endif

    #if defined(ENABLE_NETWORK_SERVICE) && defined(PDI_NET_STACK_LWIP)
    __netif_registry.registerStack( &__lwip_net_stack );
    #endif

    #ifdef ENABLE_DRIVER_CORE
    registerBuiltInDrivers();
    #endif

    #ifdef ENABLE_EXCEPTION_NOTIFIER
    beginCrashHandler();
    #endif

    // Open default serial terminal
    if( nullptr != getTerminal(TERMINAL_TYPE_SERIAL) ){
        getTerminal(TERMINAL_TYPE_SERIAL)->open();
    }
}

/**
 * reset the device
 */
void DeviceControlInterface::resetDevice()
{
    ESP.reset();
}

/**
 * restart the device
 */
void DeviceControlInterface::restartDevice()
{
    ESP.restart();
}

/**
 * device watchdog feed
 */
void DeviceControlInterface::feedWdt()
{
    ESP.wdtFeed();
}

/**
 * device watchdog enable
 */
void DeviceControlInterface::enableWdt(uint8_t mode_if_any)
{
    ESP.wdtEnable((uint32_t)0);
}

/**
 * device watchdog disable
 */
void DeviceControlInterface::disableWdt()
{
    ESP.wdtDisable();
}

/**
 * erase device config if any
 */
void DeviceControlInterface::eraseConfig()
{
    ESP.eraseConfig();
}

/**
 * get device id if any
 */
uint32_t DeviceControlInterface::getDeviceId()
{
    return ESP.getChipId();
}

/**
 * get device mac id if any
 */
pdiutil::string DeviceControlInterface::getDeviceMac()
{
    return pdiutil::string( WiFi.macAddress().c_str() );
}

/**
 * Fills in what this port can report about the hardware it runs on, leaving
 * untouched whatever it has no answer for.
 */
void DeviceControlInterface::getDeviceInfo(device_info_t &_out)
{
    _out.m_model = CHARPTR_WRAP("ESP8266EX");
    _out.m_platform_version = pdiutil::string( ESP.getSdkVersion() );
    _out.m_restart_reason = pdiutil::string( ESP.getResetReason().c_str() );
    _out.m_cpu_freq_mhz = (uint32_t)ESP.getCpuFreqMHz();
    _out.m_flash_size = ESP.getFlashChipSize();
    _out.m_cores = 1;
}

static const uint32_t s_retain_block = 64;
static const uint32_t s_light_sleep_max_ms = 268435;
static volatile bool s_light_sleep_woke = false;

/**
 * Notes that a forced light sleep has ended.
 */
static void power_light_sleep_woke()
{
    s_light_sleep_woke = true;
}

/**
 * What this port can do about power, as POWER_CAP_* bits; a call whose bit is
 * clear answers PDI_ERR_NOT_SUPPORTED.
 */
uint16_t DeviceControlInterface::power_capabilities()
{
    return POWER_CAP_STANDBY | POWER_CAP_OFF | POWER_CAP_OFF_NEEDS_WIRE |
           POWER_CAP_WAKE_TIMER | POWER_CAP_WAKE_PIN | POWER_CAP_PIN_VOLTAGE | POWER_CAP_RETAIN;
}

/**
 * Fills mhz with the one clock the board was built for; the core times its
 * delays and waveforms from that clock, so it is not changed while running.
 */
uint8_t DeviceControlInterface::cpu_frequencies(uint16_t *mhz, uint8_t max)
{
    if (nullptr == mhz || 0 == max)
    {
        return 0;
    }
    mhz[0] = cpu_frequency();
    return 1;
}

/**
 * The processor clock the port runs at now, in MHz.
 */
uint16_t DeviceControlInterface::cpu_frequency()
{
    return (uint16_t)system_get_cpu_freq();
}

/**
 * Accepts only the clock the board was built for.
 */
pdi_err_t DeviceControlInterface::set_cpu_frequency(uint16_t mhz)
{
    return (mhz == cpu_frequency()) ? PDI_OK : PDI_ERR_INVALID_ARG;
}

/**
 * Stops the processor with memory kept until a wake source the request names
 * fires, then returns; a request that names none is refused.
 */
pdi_err_t DeviceControlInterface::light_sleep(const power_wake_t &wake)
{
    bool pin = (POWER_WAKE_PIN_NONE != wake.m_pin);

    if ((!pin && 0 == wake.m_timer_ms) || wake.m_timer_ms > s_light_sleep_max_ms || (pin && wake.m_pin > 15))
    {
        return PDI_ERR_INVALID_ARG;
    }

    uint8_t mode = wifi_get_opmode();
    wifi_station_disconnect();
    wifi_set_opmode_current(NULL_MODE);
    wifi_fpm_set_sleep_type(LIGHT_SLEEP_T);
    wifi_fpm_open();
    if (pin)
    {
        gpio_pin_wakeup_enable(GPIO_ID_PIN(wake.m_pin), wake.m_level ? GPIO_PIN_INTR_HILEVEL : GPIO_PIN_INTR_LOLEVEL);
    }
    s_light_sleep_woke = false;
    wifi_fpm_set_wakeup_cb(power_light_sleep_woke);

    pdi_err_t result = PDI_OK;
    if (0 != wifi_fpm_do_sleep(wake.m_timer_ms > 0 ? wake.m_timer_ms * 1000 : 0xFFFFFFF))
    {
        result = PDI_ERR_IO;
    }
    else
    {
        uint32_t began = millis();
        while (!s_light_sleep_woke && (0 == wake.m_timer_ms || (millis() - began) <= wake.m_timer_ms + 100))
        {
            delay(10);
        }
    }

    if (pin)
    {
        gpio_pin_wakeup_disable();
    }
    wifi_fpm_close();
    wifi_set_opmode_current(mode);
    if (mode & STATION_MODE)
    {
        wifi_station_connect();
    }
    return result;
}

/**
 * Powers down until a wake source the request names fires, waking as a boot;
 * returns only when the sleep could not start.
 */
pdi_err_t DeviceControlInterface::deep_sleep(const power_wake_t &wake)
{
    uint64_t us = (uint64_t)wake.m_timer_ms * 1000ULL;

    if (POWER_WAKE_PIN_NONE != wake.m_pin || 0 == us || us > ESP.deepSleepMax())
    {
        return PDI_ERR_INVALID_ARG;
    }

    Serial.flush();
    ESP.deepSleep(us, RF_DEFAULT);
    return PDI_ERR_IO;
}

/**
 * Why the device last came up, from power-on to a wake out of deep sleep.
 */
power_wake_cause_t DeviceControlInterface::wake_cause()
{
    struct rst_info *info = ESP.getResetInfoPtr();
    switch (nullptr != info ? info->reason : REASON_DEFAULT_RST)
    {
        case REASON_DEFAULT_RST:      return POWER_WAKE_POWER_ON;
        case REASON_WDT_RST:
        case REASON_SOFT_WDT_RST:     return POWER_WAKE_WATCHDOG;
        case REASON_EXCEPTION_RST:    return POWER_WAKE_EXCEPTION;
        case REASON_SOFT_RESTART:     return POWER_WAKE_SOFTWARE;
        case REASON_DEEP_SLEEP_AWAKE: return POWER_WAKE_TIMER;
        case REASON_EXT_SYS_RST:      return POWER_WAKE_RESET_PIN;
        default:                      return POWER_WAKE_UNKNOWN;
    }
}

/**
 * The voltage the device itself runs on in millivolts, 0 where the port cannot
 * measure it.
 */
uint32_t DeviceControlInterface::supply_millivolts()
{
    return 0;
}

/**
 * The voltage on an analog pin in millivolts, 0 where the pin cannot be read.
 */
uint32_t DeviceControlInterface::pin_millivolts(gpio_id_t pin)
{
    if (A0 != pin)
    {
        return 0;
    }
    return ((uint32_t)analogRead(A0) * 1000UL) / 1023UL;
}

/**
 * Reads one of POWER_RETAIN_SLOTS words kept across a deep sleep; false where
 * the slot is out of range or the port keeps none.
 */
bool DeviceControlInterface::retain_read(uint8_t slot, uint32_t &value)
{
    if (slot >= POWER_RETAIN_SLOTS)
    {
        return false;
    }
    return ESP.rtcUserMemoryRead(s_retain_block + slot, &value, sizeof(value));
}

/**
 * Stores one of POWER_RETAIN_SLOTS words kept across a deep sleep; false where
 * the slot is out of range or the port keeps none.
 */
bool DeviceControlInterface::retain_write(uint8_t slot, uint32_t value)
{
    if (slot >= POWER_RETAIN_SLOTS)
    {
        return false;
    }
    return ESP.rtcUserMemoryWrite(s_retain_block + slot, &value, sizeof(value));
}

/**
 * check whether device factory reset is requested
 */
bool DeviceControlInterface::isDeviceFactoryRequested()
{
    static uint8_t m_flash_key_pressed = 0;

    if (__i_dvc_ctrl.gpioRead(DIGITAL_READ, FLASH_KEY_PIN) == LOW)
    {
        m_flash_key_pressed++;
        LogI("Flash Key pressed : %d\n", m_flash_key_pressed);
    }
    else
    {
        m_flash_key_pressed = 0;
    }

    return (m_flash_key_pressed > FLASH_KEY_PRESS_COUNT_THR);
}

/**
 * get terminal interface to interact
 */
iTerminalInterface * DeviceControlInterface::getTerminal(terminal_types_t terminal)
{
    #ifdef ENABLE_SERIAL_SERVICE
    if( TERMINAL_TYPE_MAX > terminal ){
      return &__serial_uart;
    } 
    #endif
    return nullptr; 
}

/**
 * keep hold on current execution
 */
void DeviceControlInterface::wait(double timeoutms)
{
    uint32_t _timeoutms = (uint32_t)timeoutms;
    uint32_t _remainingtimeoutus = (uint32_t)((timeoutms - _timeoutms) * 1000.0); // convert to microseconds

    // Using delay to run other contexual tasks if any
    // We can sleep from preemptive sched as well in case if we dont have cooperative tasks.
    // But if we have cooperative tasks then utilize this sleep for cooperative tasks 
    // Since preemptive tasks will get the scheduled slots soon if scheduled
    #ifdef ENABLE_CONTEXTUAL_EXECUTION
    // a preemptive task owns neither the loop nor the cooperative base context,
    // so it sleeps on its own scheduler and leaves both of those untouched
    if (__i_preemptive_scheduler.is_task_context()) {

        if(_timeoutms > 0){
            __i_preemptive_scheduler.sleep(_timeoutms);
        }

        if( _remainingtimeoutus > 0 )
            delayMicroseconds(_remainingtimeoutus);

        return;
    }

    if(_timeoutms > 0){
        if (__i_cooperative_scheduler.can_sleep_from_othersched()) {
            __i_cooperative_scheduler.sleep_from_othersched(_timeoutms);
        } else {
            __i_cooperative_scheduler.sleep(_timeoutms);
        }
    }
    delay(0);
    #else
    delay(_timeoutms); // delay in milliseconds
    #endif
    if( _remainingtimeoutus > 0 )
        delayMicroseconds(_remainingtimeoutus); // delay in microseconds
}

/**
 * return current time in milli second
 */
uint32_t DeviceControlInterface::millis_now()
{
    return millis();
}

/**
 * return current time in micro second (64-bit, monotonic across the 32-bit
 * micros() wrap at ~71 min — Arduino core supplies micros64() natively)
 */
uint64_t DeviceControlInterface::micros_now()
{
    return micros64();
}

/**
 * return a 32-bit hardware random value (os_random reads the SDK RNG, already
 * declared by the esp8266 core headers).
 */
uint32_t DeviceControlInterface::random_now()
{
    return (uint32_t)os_random();
}

/**
 * random_now() reads the SDK RNG, so random_fill() takes its bytes from it.
 */
bool DeviceControlInterface::random_is_hardware()
{
    return true;
}

/**
 * return currently free heap size in bytes
 */
uint32_t DeviceControlInterface::get_free_heap()
{
    return ESP.getFreeHeap();
}

/**
 * return the largest block still allocatable in one piece
 */
uint32_t DeviceControlInterface::get_max_free_block()
{
    return ESP.getMaxFreeBlockSize();
}

/**
 * log helper for utility
 */
void DeviceControlInterface::log(logger_type_t log_type, const char *content)
{
    #if ( defined(ENABLE_CONSOLE_LOG_ALL) || defined(ENABLE_CONSOLE_LOG_INFO) || defined(ENABLE_CONSOLE_LOG_ERROR) || defined(ENABLE_CONSOLE_LOG_WARNING) || defined(ENABLE_CONSOLE_LOG_SUCCESS) )
    __log_manager.log(log_type, RODT_ATTR("%s"), content);
    #endif
}

/**
 * handle device specific events
 * Polled from PdiStack loop instead of relying on Arduino serialEvent()
 * which is not reliably invoked across esp8266 core versions.
 */
void DeviceControlInterface::handleEvents()
{
    if (__serial_uart.available()) {
        serial_event_t e(SERIAL_IFACE_UART, SERIAL_IFACE_CMD, &__serial_uart);
        __utl_event.execute_event(EVENT_SERIAL_AVAILABLE, &e);
    }
}

/**
 * Whether the caller may wait: true on the loop and in a preemptive task,
 * false in the system context callbacks run in.
 */
bool DeviceControlInterface::canWait() const
{
    #ifdef ENABLE_CONTEXTUAL_EXECUTION
    if (__i_preemptive_scheduler.is_task_context()) {
        return true;
    }
    #endif
    return can_yield();
}

/**
 * yield
 * Currently allowing device yield with toggling preemptive scheduler. This avoids disturbing
 * device yield by preemptive scheduler ticks
 */
void DeviceControlInterface::yield()
{
    #ifdef ENABLE_CONTEXTUAL_EXECUTION
    // esp_yield and friends drive the cont (loop) task, which a preemptive task
    // does not own. Hand control to the scheduler instead, it returns to the
    // loop where the real device yield happens.
    if (__i_preemptive_scheduler.is_task_context()) {
        // the sdk feeds the soft watchdog when the loop reaches it, which this
        // context never does, so feed it for the span the task holds the cpu
        feedWdt();
        __i_preemptive_scheduler.sleep(1);
        return;
    }
    #endif

    // #ifdef ENABLE_CONTEXTUAL_EXECUTION
    // __i_preemptive_scheduler.disable_sched();
    // #endif

    // run_scheduled_functions();
    // run_scheduled_recurrent_functions();
    // esp_schedule();
    esp_yield();

    // #ifdef ENABLE_CONTEXTUAL_EXECUTION
    // __i_preemptive_scheduler.enable_sched();
    // __i_preemptive_scheduler.disable_sched();
    // #endif

    optimistic_yield(1000);

    // #ifdef ENABLE_CONTEXTUAL_EXECUTION
    // __i_preemptive_scheduler.enable_sched();
    // __i_preemptive_scheduler.disable_sched();
    // #endif

    delay(0);

    // #ifdef ENABLE_CONTEXTUAL_EXECUTION
    // __i_preemptive_scheduler.enable_sched();
    // #endif
}

#ifdef ENABLE_OTA_SERVICE
/**
 * Upgrade device with provided binary path and new version
 */
upgrade_status_t DeviceControlInterface::Upgrade(const char *path, const char *version, void *client)
{
    (void)version;

    if (nullptr == path) {
        return UPGRADE_STATUS_FAILED;
    }

#if defined(MAKE_STREAM_DIRECT_OTA_UPGRADE)

    Http_Client *http = (Http_Client *)client;
    if (nullptr == http) {
        SysLogE("DEVICE_UPGRADE_NO_CLIENT\n");
        return UPGRADE_STATUS_FAILED;
    }

    bool begin_called = false;
    int64_t got = http->DownloadStream(path, [&begin_called](const uint8_t *buf, uint64_t sz) -> bool {
        if (!begin_called) {
            begin_called = true;
            if (sz > 0xFFFFFFFFULL) {
                SysLogE("DEVICE_UPGRADE_TOO_LARGE\n");
                return false;
            }
            LogI("OTA Size  : %u\n", (unsigned)sz);
            size_t begin_size = (nullptr == buf && sz > 0) ? (size_t)sz : (size_t)ESP.getFreeSketchSpace();
            if (!Update.begin(begin_size, U_FLASH)) {
                SysLogE("DEVICE_UPGRADE_BEGIN_FAILED : %d\n", (int)Update.getError());
                return false;
            }
            if (nullptr == buf) return true;
        }
        __i_dvc_ctrl.yield();
        size_t written = Update.write((uint8_t*)buf, (size_t)sz);
        if ((uint64_t)written != sz) {
            SysLogE("DEVICE_UPGRADE_WRITE_SHORT : %u/%u err=%d\n",
                    (unsigned)written, (unsigned)sz, (int)Update.getError());
            return false;
        }
        return true;
    });

    if (got <= 0 || !Update.end(false)) {
        SysLogE("DEVICE_UPGRADE_END_FAILED : got=%d err=%d\n", (int)got, (int)Update.getError());
        return UPGRADE_STATUS_FAILED;
    }

    LogS("DEVICE_UPGRADE_OK size=%d\n", (int)got);
    return UPGRADE_STATUS_SUCCESS;

#elif defined(MAKE_STORAGE_DEPENDENT_OTA_UPGRADE)

    Http_Client *http = (Http_Client *)client;
    if (nullptr == http) {
        SysLogE("DEVICE_UPGRADE_NO_CLIENT\n");
        return UPGRADE_STATUS_FAILED;
    }

    pdiutil::string tmp_path = __i_fs.getTempDirectory();
    if (tmp_path.size() == 0 || tmp_path[tmp_path.size()-1] != '/') tmp_path += '/';
    tmp_path += "fw.bin";

    __i_fs.deleteFile(tmp_path.c_str());

    int64_t got = http->DownloadFile(path, tmp_path.c_str());
    if (got <= 0) {
        SysLogE("DEVICE_UPGRADE_DOWNLOAD_FAILED : %d\n", (int)got);
        __i_fs.deleteFile(tmp_path.c_str());
        return UPGRADE_STATUS_FAILED;
    }

    // the downloaded image is flashed through the same local path the portal
    // uses, so both routes share one updater implementation
    upgrade_status_t status = UpgradeFromFile(tmp_path.c_str());
    __i_fs.deleteFile(tmp_path.c_str());

    return status;

#endif
}

#ifdef ENABLE_STORAGE_SERVICE
/**
 * Flash a firmware image already stored on the filesystem
 */
upgrade_status_t DeviceControlInterface::UpgradeFromFile(const char *path)
{
    if (nullptr == path || 0 == path[0] || !__i_fs.isFileExist(path)) {
        SysLogE("DEVICE_UPGRADE_NO_IMAGE\n");
        return UPGRADE_STATUS_FAILED;
    }

    int64_t imagesize = __i_fs.getFileSize(path);
    if (imagesize <= 0) {
        SysLogE("DEVICE_UPGRADE_EMPTY_IMAGE\n");
        return UPGRADE_STATUS_FAILED;
    }

    if (!Update.begin((size_t)imagesize, U_FLASH)) {
        SysLogE("DEVICE_UPGRADE_BEGIN_FAILED : %d\n", (int)Update.getError());
        return UPGRADE_STATUS_FAILED;
    }

    bool write_ok = true;
    bool magic_checked = false;
    int64_t bytes_read = __i_fs.readFile(path, OTA_FILE_READ_CHUNK_SIZE, [&](char *data, uint32_t sz) -> bool {
        // an image that does not carry the firmware magic byte would brick the
        // device, so reject it before the first block reaches flash.
        if (!magic_checked) {
            magic_checked = true;
            if (sz > 0 && (uint8_t)data[0] != OTA_IMAGE_MAGIC_BYTE) {
                write_ok = false;
                return false;
            }
        }
        __i_dvc_ctrl.yield();
        size_t written = Update.write((uint8_t*)data, sz);
        if (written != sz) { write_ok = false; return false; }
        return true;
    });

    if (!write_ok) {
        SysLogE("DEVICE_UPGRADE_IMAGE_REJECTED\n");
        Update.end(false);
        return UPGRADE_STATUS_FAILED;
    }

    if (bytes_read != imagesize) {
        SysLogE("DEVICE_UPGRADE_READ_SHORT : %d/%d\n", (int)bytes_read, (int)imagesize);
        Update.end(false);
        return UPGRADE_STATUS_FAILED;
    }

    if (!Update.end(false)) {
        SysLogE("DEVICE_UPGRADE_END_FAILED : %d\n", (int)Update.getError());
        return UPGRADE_STATUS_FAILED;
    }

    LogS("DEVICE_UPGRADE_OK size=%d\n", (int)imagesize);
    return UPGRADE_STATUS_SUCCESS;
}
#endif
#endif

DeviceControlInterface __i_dvc_ctrl;
