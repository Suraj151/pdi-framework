/*********************** Device Control Interface *****************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 1st Jan 2024
******************************************************************************/

#include "DeviceControlInterface.h"

extern TaskHandle_t loopTaskHandle;
#include "ExceptionsNotifier.h"
#include "PingInterface.h"
#include "SerialInterface.h"

#if defined(ENABLE_NETWORK_SERVICE) && defined(PDI_NET_STACK_LWIP)
#include <interface/pdi/impl/modules/netif/NetifRegistry.h>
#include <interface/pdi/impl/modules/netif/lwip/LwipNetStackInterfaceImpl.h>
#endif
#ifdef ENABLE_HTTP_CLIENT
#include <transports/http/HTTPClient.h>
#endif

#include <Update.h>
#include <esp_timer.h>
#include <esp_mac.h>

#ifdef ENABLE_PROGRAM_EXEC
#include "ProgramLoaderInterface.h"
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
}

/**
 * write digital/analog to gpio
 */
void DeviceControlInterface::gpioWrite(GPIO_MODE mode, gpio_id_t pin, gpio_val_t value)
{
    // get the hw pin from map
    gpio_id_t hwpin = gpioFromPinMap(pin, (ANALOG_READ==mode));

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
}

/**
 * write digital/analog from gpio
 */
gpio_val_t DeviceControlInterface::gpioRead(GPIO_MODE mode, gpio_id_t pin)
{
    // get the hw pin from map
    gpio_id_t hwpin = gpioFromPinMap(pin, (ANALOG_READ==mode));

    gpio_val_t value = -1;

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

    return value;
}

/**
 * return HW gpio pin number from its digital gpio number
 */
gpio_id_t DeviceControlInterface::gpioFromPinMap(gpio_id_t pin, bool isAnalog)
{
  gpio_id_t mapped_pin;

#if defined(CONFIG_IDF_TARGET_ESP32C3)
  // ESP32-C3: 22 GPIOs. 11-17=flash, 18-19=USB-JTAG, 20-21=UART0.
  // 8 digital + 4 analog = 12 user pins. Some boot-strap pins (2/8/9) included
  // because C3 doesn't have enough fully-safe pins to reach 8 digital otherwise.
  switch ( pin ) {
    case 0:
      mapped_pin = isAnalog ? 0 : 5;    // D0 or A0 (ADC1_CH0)
      break;
    case 1:
      mapped_pin = isAnalog ? 1 : 6;    // D1 or A1 (ADC1_CH1)
      break;
    case 2:
      mapped_pin = isAnalog ? 3 : 7;    // D2 or A2 (ADC1_CH3)
      break;
    case 3:
      mapped_pin = isAnalog ? 4 : 10;   // D3 or A3 (ADC1_CH4)
      break;
    case 4:
      mapped_pin = 8;                    // D4 (boot-strap)
      break;
    case 5:
      mapped_pin = 9;                    // D5 (boot-strap)
      break;
    case 6:
      mapped_pin = 2;                    // D6 (boot-strap)
      break;
    case 7:
      mapped_pin = 1;                    // D7
      break;
    case 8:
      mapped_pin = 0;                    // A0 via total-index (ADC1_CH0)
      break;
    case 9:
      mapped_pin = 1;                    // A1 via total-index (ADC1_CH1)
      break;
    case 10:
      mapped_pin = 3;                    // A2 via total-index (ADC1_CH3)
      break;
    case 11:
      mapped_pin = 4;                    // A3 via total-index (ADC1_CH4)
      break;
    default:
      mapped_pin = INVALID_GPIO_NUMBER;
  }
#elif defined(CONFIG_IDF_TARGET_ESP32S2)
  // ESP32-S2: 43 GPIOs. 26-32=flash, 19-20=USB, boot-strap 0/45/46.
  // ADC1 = GPIO 1-10. 12 digital + 4 analog = 16 user pins.
  switch ( pin ) {
    case 0:
      mapped_pin = isAnalog ? 1 : 17;   // D0 or A0 (ADC1_CH0)
      break;
    case 1:
      mapped_pin = isAnalog ? 2 : 18;   // D1 or A1 (ADC1_CH1)
      break;
    case 2:
      mapped_pin = isAnalog ? 3 : 21;   // D2 or A2 (ADC1_CH2)
      break;
    case 3:
      mapped_pin = isAnalog ? 4 : 33;   // D3 or A3 (ADC1_CH3)
      break;
    case 4:
      mapped_pin = 34;                   // D4
      break;
    case 5:
      mapped_pin = 35;                   // D5
      break;
    case 6:
      mapped_pin = 36;                   // D6
      break;
    case 7:
      mapped_pin = 37;                   // D7
      break;
    case 8:
      mapped_pin = 38;                   // D8
      break;
    case 9:
      mapped_pin = 39;                   // D9
      break;
    case 10:
      mapped_pin = 40;                   // D10
      break;
    case 11:
      mapped_pin = 41;                   // D11
      break;
    case 12:
      mapped_pin = 1;                    // A0 via total-index (ADC1_CH0)
      break;
    case 13:
      mapped_pin = 2;                    // A1 via total-index (ADC1_CH1)
      break;
    case 14:
      mapped_pin = 3;                    // A2 via total-index (ADC1_CH2)
      break;
    case 15:
      mapped_pin = 4;                    // A3 via total-index (ADC1_CH3)
      break;
    default:
      mapped_pin = INVALID_GPIO_NUMBER;
  }
#elif defined(CONFIG_IDF_TARGET_ESP32S3)
  // ESP32-S3: 45 GPIOs. 26-32=flash, 33-37=octal PSRAM, 19-20=USB-JTAG,
  // boot-strap 0/45/46. ADC1 = GPIO 1-10. 12 digital + 4 analog = 16 user pins.
  switch ( pin ) {
    case 0:
      mapped_pin = isAnalog ? 1 : 4;    // D0 or A0 (ADC1_CH0)
      break;
    case 1:
      mapped_pin = isAnalog ? 2 : 5;    // D1 or A1 (ADC1_CH1)
      break;
    case 2:
      mapped_pin = isAnalog ? 3 : 6;    // D2 or A2 (ADC1_CH2)
      break;
    case 3:
      mapped_pin = isAnalog ? 7 : 8;    // D3 or A3 (ADC1_CH6)
      break;
    case 4:
      mapped_pin = 9;                    // D4
      break;
    case 5:
      mapped_pin = 10;                   // D5
      break;
    case 6:
      mapped_pin = 11;                   // D6
      break;
    case 7:
      mapped_pin = 12;                   // D7
      break;
    case 8:
      mapped_pin = 13;                   // D8
      break;
    case 9:
      mapped_pin = 14;                   // D9
      break;
    case 10:
      mapped_pin = 15;                   // D10
      break;
    case 11:
      mapped_pin = 16;                   // D11
      break;
    case 12:
      mapped_pin = 1;                    // A0 via total-index
      break;
    case 13:
      mapped_pin = 2;                    // A1 via total-index
      break;
    case 14:
      mapped_pin = 3;                    // A2 via total-index
      break;
    case 15:
      mapped_pin = 7;                    // A3 via total-index (ADC1_CH6)
      break;
    default:
      mapped_pin = INVALID_GPIO_NUMBER;
  }
#elif defined(CONFIG_IDF_TARGET_ESP32C6)
  // ESP32-C6: 31 GPIOs. Flash pins (module dependent), 12-13=USB, boot-strap 8/9/15.
  // ADC1 = GPIO 0-6. 12 digital + 4 analog = 16 user pins.
  switch ( pin ) {
    case 0:
      mapped_pin = isAnalog ? 0 : 4;    // D0 or A0 (ADC1_CH0)
      break;
    case 1:
      mapped_pin = isAnalog ? 1 : 5;    // D1 or A1 (ADC1_CH1)
      break;
    case 2:
      mapped_pin = isAnalog ? 2 : 6;    // D2 or A2 (ADC1_CH2)
      break;
    case 3:
      mapped_pin = isAnalog ? 3 : 7;    // D3 or A3 (ADC1_CH3)
      break;
    case 4:
      mapped_pin = 10;                   // D4
      break;
    case 5:
      mapped_pin = 11;                   // D5
      break;
    case 6:
      mapped_pin = 16;                   // D6
      break;
    case 7:
      mapped_pin = 17;                   // D7
      break;
    case 8:
      mapped_pin = 18;                   // D8
      break;
    case 9:
      mapped_pin = 19;                   // D9
      break;
    case 10:
      mapped_pin = 20;                   // D10
      break;
    case 11:
      mapped_pin = 21;                   // D11
      break;
    case 12:
      mapped_pin = 0;                    // A0 via total-index
      break;
    case 13:
      mapped_pin = 1;                    // A1 via total-index
      break;
    case 14:
      mapped_pin = 2;                    // A2 via total-index
      break;
    case 15:
      mapped_pin = 3;                    // A3 via total-index
      break;
    default:
      mapped_pin = INVALID_GPIO_NUMBER;
  }
#elif defined(CONFIG_IDF_TARGET_ESP32H2)
  // ESP32-H2: ~19 GPIOs. Flash pins module-dependent, 26-27=USB-JTAG.
  // ADC1 = GPIO 1-5. 8 digital + 4 analog = 12 user pins.
  switch ( pin ) {
    case 0:
      mapped_pin = isAnalog ? 1 : 10;   // D0 or A0 (ADC1_CH0)
      break;
    case 1:
      mapped_pin = isAnalog ? 2 : 11;   // D1 or A1 (ADC1_CH1)
      break;
    case 2:
      mapped_pin = isAnalog ? 3 : 12;   // D2 or A2 (ADC1_CH2)
      break;
    case 3:
      mapped_pin = isAnalog ? 4 : 13;   // D3 or A3 (ADC1_CH3)
      break;
    case 4:
      mapped_pin = 14;                   // D4
      break;
    case 5:
      mapped_pin = 0;                    // D5 (boot-strap)
      break;
    case 6:
      mapped_pin = 8;                    // D6 (boot-strap)
      break;
    case 7:
      mapped_pin = 9;                    // D7 (boot-strap)
      break;
    case 8:
      mapped_pin = 1;                    // A0 via total-index
      break;
    case 9:
      mapped_pin = 2;                    // A1 via total-index
      break;
    case 10:
      mapped_pin = 3;                    // A2 via total-index
      break;
    case 11:
      mapped_pin = 4;                    // A3 via total-index
      break;
    default:
      mapped_pin = INVALID_GPIO_NUMBER;
  }
#else
  // ESP32 WROOM base variant. 12 digital + 4 analog user pins.
  // Cases 0-3 keep isAnalog conditional so the framework's re-indexed analog
  // access (pin = total_index - MAX_DIGITAL_GPIO_PINS) resolves to ADC hw pins.
  switch ( pin ) {

    case 0:
      mapped_pin = isAnalog ? 32 : 4;   // D0 or A0 (ADC1_CH4)
      break;
    case 1:
      mapped_pin = isAnalog ? 33 : 5;   // D1 or A1 (ADC1_CH5)
      break;
    case 2:
      mapped_pin = isAnalog ? 34 : 13;  // D2 or A2 (ADC1_CH6, input-only)
      break;
    case 3:
      mapped_pin = isAnalog ? 35 : 14;  // D3 or A3 (ADC1_CH7, input-only)
      break;
    case 4:
      mapped_pin = 16;                  // D4
      break;
    case 5:
      mapped_pin = 17;                  // D5
      break;
    case 6:
      mapped_pin = 18;                  // D6 (VSPI CLK default)
      break;
    case 7:
      mapped_pin = 19;                  // D7 (VSPI MISO default)
      break;
    case 8:
      mapped_pin = 21;                  // D8 (I2C SDA default)
      break;
    case 9:
      mapped_pin = 22;                  // D9 (I2C SCL default)
      break;
    case 10:
      mapped_pin = 23;                  // D10 (VSPI MOSI default)
      break;
    case 11:
      mapped_pin = 25;                  // D11 (DAC1)
      break;
    case 12:
      mapped_pin = 32;                  // A0 via total-index (ADC1_CH4)
      break;
    case 13:
      mapped_pin = 33;                  // A1 via total-index (ADC1_CH5)
      break;
    case 14:
      mapped_pin = 34;                  // A2 via total-index (ADC1_CH6, input-only)
      break;
    case 15:
      mapped_pin = 35;                  // A3 via total-index (ADC1_CH7, input-only)
      break;
    default:
      mapped_pin = INVALID_GPIO_NUMBER; // out-of-range user pin
  }
#endif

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
    return pdiutil::safe_new<GpioBlinkerInterface>(pin, duration);
}

/**
 * Delete GpioBlinkerInterface instance.
 */
void DeviceControlInterface::releaseGpioBlinkerInstance(iGpioBlinkerInterface *instance)
{
    pdiutil::safe_delete(instance);
}

/**
 * Init device specific features here
 */
void DeviceControlInterface::initDeviceSpecificFeatures()
{
    __i_ping.init_ping( &__i_wifi );

    #if defined(ENABLE_NETWORK_SERVICE) && defined(PDI_NET_STACK_LWIP)
    __netif_registry.registerStack( &__lwip_net_stack );
    #endif

    #ifdef ENABLE_PROGRAM_EXEC
    registerProgramLoader( &__i_program_loader );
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
    ESP.restart(); // currently using restart api only
}

/**
 * restart the device
 */
void DeviceControlInterface::restartDevice()
{
    ESP.restart();
}

/**
 * handle device specific events
 */
void DeviceControlInterface::handleEvents()
{
    if (__serial_uart.available()) {
        serial_event_t e(SERIAL_IFACE_UART, SERIAL_IFACE_CMD, &__serial_uart);
        __utl_event.execute_event(EVENT_SERIAL_AVAILABLE, &e);
    }
}

/**
 * device watchdog enable
 */
void DeviceControlInterface::enableWdt(uint8_t mode_if_any)
{
    // ESP.wdtEnable((uint32_t)0);
}

/**
 * device watchdog disable
 */
void DeviceControlInterface::disableWdt()
{
    // ESP.wdtDisable();
}

/**
 * device watchdog feed
 */
void DeviceControlInterface::feedWdt()
{
    // ESP.wdtFeed();
}

/**
 * erase device config if any
 */
void DeviceControlInterface::eraseConfig()
{
    esp_wifi_restore();
}

/**
 * get device id if any
 */
uint32_t DeviceControlInterface::getDeviceId()
{
    return g_rom_flashchip.device_id;
}

/**
 * get device mac id if any
 */
pdiutil::string DeviceControlInterface::getDeviceMac()
{
    uint8_t mac[6];
    memset(mac, 0, sizeof(mac));

    if (ESP_OK != esp_read_mac(mac, ESP_MAC_WIFI_STA)) {
        return pdiutil::string( WiFi.macAddress().c_str() );
    }

    return BytesToMacString(mac, sizeof(mac));
}

/**
 * Fills in what this port can report about the hardware it runs on, leaving
 * untouched whatever it has no answer for.
 */
void DeviceControlInterface::getDeviceInfo(device_info_t &_out)
{
    _out.m_model = pdiutil::string( ESP.getChipModel() );
    _out.m_platform_version = pdiutil::string( ESP.getSdkVersion() );
    _out.m_cpu_freq_mhz = ESP.getCpuFreqMHz();
    _out.m_flash_size = ESP.getFlashChipSize();
    _out.m_cores = ESP.getChipCores();

    switch (esp_reset_reason()) {
        case ESP_RST_POWERON:   _out.m_restart_reason = CHARPTR_WRAP("power-on"); break;
        case ESP_RST_EXT:       _out.m_restart_reason = CHARPTR_WRAP("external pin"); break;
        case ESP_RST_SW:        _out.m_restart_reason = CHARPTR_WRAP("software restart"); break;
        case ESP_RST_PANIC:     _out.m_restart_reason = CHARPTR_WRAP("exception or panic"); break;
        case ESP_RST_INT_WDT:   _out.m_restart_reason = CHARPTR_WRAP("interrupt watchdog"); break;
        case ESP_RST_TASK_WDT:  _out.m_restart_reason = CHARPTR_WRAP("task watchdog"); break;
        case ESP_RST_WDT:       _out.m_restart_reason = CHARPTR_WRAP("watchdog"); break;
        case ESP_RST_DEEPSLEEP: _out.m_restart_reason = CHARPTR_WRAP("deep sleep exit"); break;
        case ESP_RST_BROWNOUT:  _out.m_restart_reason = CHARPTR_WRAP("brownout"); break;
        case ESP_RST_SDIO:      _out.m_restart_reason = CHARPTR_WRAP("sdio"); break;
        case ESP_RST_USB:       _out.m_restart_reason = CHARPTR_WRAP("usb peripheral"); break;
        case ESP_RST_JTAG:      _out.m_restart_reason = CHARPTR_WRAP("jtag"); break;
        default:                _out.m_restart_reason = CHARPTR_WRAP("unknown"); break;
    }
}

static RTC_DATA_ATTR uint32_t s_power_retained[POWER_RETAIN_SLOTS];
static const uint16_t s_cpu_mhz[] = {240, 160, 80};

/**
 * Whether the processor can move to mhz on the PLL it runs from now; a clock on
 * another PLL frequency means reprogramming the PLL the radio shares.
 */
static bool cpu_clock_on_running_pll(uint16_t mhz)
{
    rtc_cpu_freq_config_t now;
    rtc_cpu_freq_config_t want;
    rtc_clk_cpu_freq_get_config(&now);
    if (!rtc_clk_cpu_freq_mhz_to_config(mhz, &want))
    {
        return false;
    }
    return want.source == now.source && want.source_freq_mhz == now.source_freq_mhz;
}

/**
 * What this port can do about power, as POWER_CAP_* bits; a call whose bit is
 * clear answers PDI_ERR_NOT_SUPPORTED.
 */
uint16_t DeviceControlInterface::power_capabilities()
{
    uint16_t mhz[sizeof(s_cpu_mhz) / sizeof(s_cpu_mhz[0])];
    uint16_t caps = POWER_CAP_STANDBY | POWER_CAP_OFF | POWER_CAP_WAKE_TIMER |
                    POWER_CAP_WAKE_PIN | POWER_CAP_PIN_VOLTAGE | POWER_CAP_RETAIN;
    if (cpu_frequencies(mhz, sizeof(mhz) / sizeof(mhz[0])) > 1)
    {
        caps |= POWER_CAP_CPU_FREQ;
    }
    return caps;
}

/**
 * Fills mhz with the processor clocks the port can move to while the radio runs,
 * fastest first, up to max of them, and returns how many it filled.
 */
uint8_t DeviceControlInterface::cpu_frequencies(uint16_t *mhz, uint8_t max)
{
    uint8_t n = 0;
    for (uint8_t i = 0; nullptr != mhz && i < sizeof(s_cpu_mhz) / sizeof(s_cpu_mhz[0]) && n < max; i++)
    {
        if (cpu_clock_on_running_pll(s_cpu_mhz[i]))
        {
            mhz[n++] = s_cpu_mhz[i];
        }
    }
    return n;
}

/**
 * The processor clock the port runs at now, in MHz.
 */
uint16_t DeviceControlInterface::cpu_frequency()
{
    return (uint16_t)getCpuFrequencyMhz();
}

/**
 * Runs the processor at one of the clocks cpu_frequencies lists; any other is
 * refused as an invalid argument.
 */
pdi_err_t DeviceControlInterface::set_cpu_frequency(uint16_t mhz)
{
    for (uint8_t i = 0; i < sizeof(s_cpu_mhz) / sizeof(s_cpu_mhz[0]); i++)
    {
        if (s_cpu_mhz[i] == mhz && cpu_clock_on_running_pll(mhz))
        {
            return setCpuFrequencyMhz(mhz) ? PDI_OK : PDI_ERR_IO;
        }
    }
    return PDI_ERR_INVALID_ARG;
}

/**
 * Stops the processor with memory kept until a wake source the request names
 * fires, then returns; a request that names none is refused.
 */
pdi_err_t DeviceControlInterface::light_sleep(const power_wake_t &wake)
{
    bool armed = false;

    if (POWER_WAKE_PIN_NONE != wake.m_pin)
    {
        if (!GPIO_IS_VALID_GPIO(wake.m_pin))
        {
            return PDI_ERR_INVALID_ARG;
        }
        gpio_wakeup_enable((gpio_num_t)wake.m_pin, wake.m_level ? GPIO_INTR_HIGH_LEVEL : GPIO_INTR_LOW_LEVEL);
        esp_sleep_enable_gpio_wakeup();
        armed = true;
    }
    if (wake.m_timer_ms > 0)
    {
        esp_sleep_enable_timer_wakeup((uint64_t)wake.m_timer_ms * 1000ULL);
        armed = true;
    }
    if (!armed)
    {
        return PDI_ERR_INVALID_ARG;
    }

    Serial.flush();
    esp_err_t slept = esp_light_sleep_start();

    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
    if (POWER_WAKE_PIN_NONE != wake.m_pin)
    {
        gpio_wakeup_disable((gpio_num_t)wake.m_pin);
    }
    return (ESP_OK == slept) ? PDI_OK : PDI_ERR_IO;
}

/**
 * Powers down until a wake source the request names fires, waking as a boot;
 * returns only when the sleep could not start.
 */
pdi_err_t DeviceControlInterface::deep_sleep(const power_wake_t &wake)
{
    bool armed = false;

    if (POWER_WAKE_PIN_NONE != wake.m_pin)
    {
        if (!esp_sleep_is_valid_wakeup_gpio((gpio_num_t)wake.m_pin))
        {
            return PDI_ERR_INVALID_ARG;
        }
        esp_sleep_enable_ext0_wakeup((gpio_num_t)wake.m_pin, wake.m_level ? 1 : 0);
        armed = true;
    }
    if (wake.m_timer_ms > 0)
    {
        esp_sleep_enable_timer_wakeup((uint64_t)wake.m_timer_ms * 1000ULL);
        armed = true;
    }
    if (!armed)
    {
        return PDI_ERR_INVALID_ARG;
    }

    Serial.flush();
    esp_deep_sleep_start();
    return PDI_ERR_IO;
}

/**
 * Why the device last came up, from power-on to a wake out of deep sleep.
 */
power_wake_cause_t DeviceControlInterface::wake_cause()
{
    switch (esp_reset_reason())
    {
        case ESP_RST_POWERON:  return POWER_WAKE_POWER_ON;
        case ESP_RST_EXT:      return POWER_WAKE_RESET_PIN;
        case ESP_RST_SW:       return POWER_WAKE_SOFTWARE;
        case ESP_RST_PANIC:    return POWER_WAKE_EXCEPTION;
        case ESP_RST_INT_WDT:
        case ESP_RST_TASK_WDT:
        case ESP_RST_WDT:      return POWER_WAKE_WATCHDOG;
        case ESP_RST_BROWNOUT: return POWER_WAKE_BROWNOUT;
        case ESP_RST_DEEPSLEEP:
            switch (esp_sleep_get_wakeup_cause())
            {
                case ESP_SLEEP_WAKEUP_TIMER: return POWER_WAKE_TIMER;
                case ESP_SLEEP_WAKEUP_EXT0:
                case ESP_SLEEP_WAKEUP_EXT1:
                case ESP_SLEEP_WAKEUP_GPIO:  return POWER_WAKE_PIN;
                default:                     return POWER_WAKE_UNKNOWN;
            }
        default:               return POWER_WAKE_UNKNOWN;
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
    if (digitalPinToAnalogChannel(pin) < 0)
    {
        return 0;
    }
    return analogReadMilliVolts(pin);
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
    value = s_power_retained[slot];
    return true;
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
    s_power_retained[slot] = value;
    return true;
}

/**
 * check whether device factory reset is requested
 */
bool DeviceControlInterface::isDeviceFactoryRequested()
{
    static uint8_t m_flash_key_pressed = 0;

    if (FLASH_KEY_PIN >= 0 && __i_dvc_ctrl.gpioRead(DIGITAL_READ, FLASH_KEY_PIN) == LOW)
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

    #ifdef ENABLE_CONTEXTUAL_EXECUTION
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
 * return current time in micro second (64-bit, monotonic since boot —
 * esp_timer_get_time() is the ESP-IDF high-resolution monotonic timer)
 */
uint64_t DeviceControlInterface::micros_now()
{
    return (uint64_t)esp_timer_get_time();
}

/**
 * return a 32-bit hardware random value (esp_random reads the RNG peripheral).
 * Forward-declared to stay independent of ESP-IDF header layout across cores.
 */
extern "C" uint32_t esp_random(void);
uint32_t DeviceControlInterface::random_now()
{
    return esp_random();
}

/**
 * random_now() reads the RNG peripheral, so random_fill() takes its bytes from it.
 */
bool DeviceControlInterface::random_is_hardware()
{
    return true;
}

/**
 * return the free bytes of the heap malloc and new draw from
 */
uint32_t DeviceControlInterface::get_free_heap()
{
    // ESP.getFreeHeap() reads MALLOC_CAP_INTERNAL, which also counts 32-bit-only IRAM
    // that malloc and new never hand out, so the heap check trusted bytes it could not get
    // return ESP.getFreeHeap();
    return heap_caps_get_free_size(MALLOC_CAP_DEFAULT);
}

/**
 * return the largest block malloc and new can still take in one piece
 */
uint32_t DeviceControlInterface::get_max_free_block()
{
    // ESP.getMaxAllocHeap() reads MALLOC_CAP_INTERNAL, so it can name an IRAM block
    // malloc and new cannot use; MALLOC_CAP_DEFAULT is the pool they draw from
    // return ESP.getMaxAllocHeap();
    return heap_caps_get_largest_free_block(MALLOC_CAP_DEFAULT);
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
 * yield
 */
/**
 * Whether the caller may wait: true on the loop and in the framework's tasks, false
 * in any other task, where a wait would run the cooperative tasks off the loop.
 */
bool DeviceControlInterface::canWait() const
{
    #ifdef ENABLE_CONTEXTUAL_EXECUTION
    return (xTaskGetCurrentTaskHandle() == loopTaskHandle) || (nullptr != pdi_running_executive());
    #else
    return true;
    #endif
}

void DeviceControlInterface::yield()
{
    // run_scheduled_functions();
    // run_scheduled_recurrent_functions();
    // esp_schedule();
    vPortYield();
    optimistic_yield(1000);
    delay(0);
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
            // uint32_t maxSketchSpace = (ESP.getFreeSketchSpace() - 0x1000) & 0xFFFFF000;
            size_t begin_size = (nullptr == buf && sz > 0) ? (size_t)sz : (size_t)UPDATE_SIZE_UNKNOWN;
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
