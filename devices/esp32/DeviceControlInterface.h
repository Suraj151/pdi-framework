/*********************** Device Control Interface *****************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 1st Jan 2024
******************************************************************************/

#ifndef _DEVICE_CONTROL_INTERFACE_H_
#define _DEVICE_CONTROL_INTERFACE_H_

#include "esp32.h"
#include <interface/pdi/middlewares/iDeviceControlInterface.h>

/**
 * Gpio's that should not be touched (flash / PSRAM / USB-JTAG / strapping)
 */
#if defined(CONFIG_IDF_TARGET_ESP32C3)
// 11-17 = SPI flash, 18/19 = USB-JTAG, 20/21 = U0RXD/U0TXD
const uint8_t EXCEPTIONAL_GPIO_PINS[] = { 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21 };
#elif defined(CONFIG_IDF_TARGET_ESP32C6)
// 12/13 = USB, 24-30 = SPI flash (module dependent)
const uint8_t EXCEPTIONAL_GPIO_PINS[] = { 12, 13, 24, 25, 26, 27, 28, 29, 30 };
#elif defined(CONFIG_IDF_TARGET_ESP32H2)
// 15-25 = SPI flash worst case, 26/27 = USB-JTAG
const uint8_t EXCEPTIONAL_GPIO_PINS[] = { 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27 };
#elif defined(CONFIG_IDF_TARGET_ESP32S2)
// 19/20 = USB, 26-32 = SPI flash, 43/44 = U0TXD/U0RXD
const uint8_t EXCEPTIONAL_GPIO_PINS[] = { 19, 20, 26, 27, 28, 29, 30, 31, 32, 43, 44 };
#elif defined(CONFIG_IDF_TARGET_ESP32S3)
// 19/20 = USB-JTAG, 26-32 = SPI flash, 33-37 = octal PSRAM, 43/44 = U0TXD/U0RXD
const uint8_t EXCEPTIONAL_GPIO_PINS[] = { 19, 20, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 43, 44 };
#elif defined(CONFIG_IDF_TARGET_ESP32)
// 1/3 = U0TXD/U0RXD, 6-11 = SPI flash
const uint8_t EXCEPTIONAL_GPIO_PINS[] = { 1, 3, 6, 7, 8, 9, 10, 11 };
#else
const uint8_t EXCEPTIONAL_GPIO_PINS[] = {};
#endif

/**
 * Gpio's the I2S bus runs on when its line names none, in the order SCK, WS, SD; held only while a line uses the bus
 */
#if defined(ENABLE_DRIVER_CORE) && defined(ENABLE_I2S_BUS)
#if defined(CONFIG_IDF_TARGET_ESP32C3)
const uint8_t I2S_GPIO_PINS[] = { 3, 4, 5 };
#elif defined(CONFIG_IDF_TARGET_ESP32C6)
const uint8_t I2S_GPIO_PINS[] = { 22, 23, 14 };
#elif defined(CONFIG_IDF_TARGET_ESP32H2)
const uint8_t I2S_GPIO_PINS[] = { 5, 6, 7 };
#elif defined(CONFIG_IDF_TARGET_ESP32S2)
const uint8_t I2S_GPIO_PINS[] = { 5, 6, 7 };
#elif defined(CONFIG_IDF_TARGET_ESP32S3)
const uint8_t I2S_GPIO_PINS[] = { 17, 18, 21 };
#elif defined(CONFIG_IDF_TARGET_ESP32)
const uint8_t I2S_GPIO_PINS[] = { 26, 27, 39 };
#else
const uint8_t I2S_GPIO_PINS[] = {};
#endif
#endif

/**
 * Gpio's the I2C bus runs on when no bus line names its own, in the order SDA, SCL; held only while a line uses the bus
 */
#if defined(ENABLE_DRIVER_CORE) && defined(ENABLE_I2C_BUS)
#if defined(CONFIG_IDF_TARGET_ESP32C3)
const uint8_t I2C_GPIO_PINS[] = { 8, 9 };
#elif defined(CONFIG_IDF_TARGET_ESP32C6)
const uint8_t I2C_GPIO_PINS[] = { 6, 7 };
#elif defined(CONFIG_IDF_TARGET_ESP32H2)
const uint8_t I2C_GPIO_PINS[] = { 12, 13 };
#elif defined(CONFIG_IDF_TARGET_ESP32S2)
const uint8_t I2C_GPIO_PINS[] = { 8, 9 };
#elif defined(CONFIG_IDF_TARGET_ESP32S3)
const uint8_t I2C_GPIO_PINS[] = { 8, 9 };
#elif defined(CONFIG_IDF_TARGET_ESP32)
const uint8_t I2C_GPIO_PINS[] = { 21, 22 };
#else
const uint8_t I2C_GPIO_PINS[] = {};
#endif
#endif

/**
 * Gpio's the SPI bus runs on when no bus line names its own, in the order SCK, MISO, MOSI; held only while a line uses the bus
 */
#if defined(ENABLE_DRIVER_CORE) && defined(ENABLE_SPI_BUS)
#if defined(CONFIG_IDF_TARGET_ESP32C3)
const uint8_t SPI_GPIO_PINS[] = { 6, 1, 7 };
#elif defined(CONFIG_IDF_TARGET_ESP32C6)
const uint8_t SPI_GPIO_PINS[] = { 21, 20, 19 };
#elif defined(CONFIG_IDF_TARGET_ESP32H2)
const uint8_t SPI_GPIO_PINS[] = { 10, 11, 4 };
#elif defined(CONFIG_IDF_TARGET_ESP32S2)
const uint8_t SPI_GPIO_PINS[] = { 36, 37, 35 };
#elif defined(CONFIG_IDF_TARGET_ESP32S3)
const uint8_t SPI_GPIO_PINS[] = { 12, 13, 11 };
#elif defined(CONFIG_IDF_TARGET_ESP32)
const uint8_t SPI_GPIO_PINS[] = { 18, 19, 23 };
#else
const uint8_t SPI_GPIO_PINS[] = {};
#endif
#endif

/**
 * DeviceControlInterface class
 */
class DeviceControlInterface: public iDeviceControlInterface
{

public:
  /**
   * DeviceControlInterface constructor.
   */
  DeviceControlInterface();

  /**
   * DeviceControlInterface destructor.
   */
  ~DeviceControlInterface();

  // GPIO methods
  void gpioMode( GPIO_MODE mode, gpio_id_t pin ) override;
  void gpioWrite( GPIO_MODE mode, gpio_id_t pin, gpio_val_t value ) override;
  gpio_val_t gpioRead( GPIO_MODE mode, gpio_id_t pin ) override;
  gpio_id_t gpioFromPinMap( gpio_id_t pin, bool isAnalog=false ) override;
  bool isExceptionalGpio( gpio_id_t pin ) override;
  iGpioBlinkerInterface *createGpioBlinkerInstance(gpio_id_t pin, gpio_val_t duration) override;
  void releaseGpioBlinkerInstance(iGpioBlinkerInterface *instance) override;

  // device control methods
  void initDeviceSpecificFeatures() override;
  void resetDevice() override;
  void restartDevice() override;
  void handleEvents() override;

  // wdt methods
  void enableWdt(uint8_t mode_if_any=0) override;
  void disableWdt() override;
  void feedWdt() override;

  // misc methods
  void eraseConfig() override;
  uint32_t getDeviceId() override;
  pdiutil::string getDeviceMac() override;
  bool isDeviceFactoryRequested() override;
  iTerminalInterface* getTerminal(terminal_types_t terminal=TERMINAL_TYPE_SERIAL) override;

  /**
   * Fills in what this port can report about the hardware it runs on, leaving
   * untouched whatever it has no answer for.
   */
  void getDeviceInfo(device_info_t &_out) override;

  uint16_t power_capabilities() override;
  uint8_t cpu_frequencies(uint16_t *mhz, uint8_t max) override;
  uint16_t cpu_frequency() override;
  pdi_err_t set_cpu_frequency(uint16_t mhz) override;
  pdi_err_t light_sleep(const power_wake_t &wake) override;
  pdi_err_t deep_sleep(const power_wake_t &wake) override;
  power_wake_cause_t wake_cause() override;
  uint32_t supply_millivolts() override;
  uint32_t pin_millivolts(gpio_id_t pin) override;
  bool retain_read(uint8_t slot, uint32_t &value) override;
  bool retain_write(uint8_t slot, uint32_t value) override;

  // util methods
  void wait(double timeoutms) override;
  uint32_t millis_now() override;
  uint64_t micros_now() override;
  uint32_t random_now() override;
  bool random_is_hardware() override;
  uint32_t get_free_heap() override;
  uint32_t get_max_free_block() override;
  void log(logger_type_t log_type, const char *content) override;
  void yield() override;

  /**
   * Whether the caller may wait: true on the loop and in the framework's tasks, false
   * in any other task, where a wait would run the cooperative tasks off the loop.
   */
  bool canWait() const override;

  // upgrade api
#ifdef ENABLE_OTA_SERVICE
  upgrade_status_t Upgrade(const char *path, const char *version, void *client = nullptr) override;
#ifdef ENABLE_STORAGE_SERVICE
  upgrade_status_t UpgradeFromFile(const char *path) override;
#endif
#endif
};

/**
 * GpioBlinkerInterface class
 */
class GpioBlinkerInterface : public iGpioBlinkerInterface
{

private:

  gpio_id_t m_pin;
  gpio_val_t m_duration;
  pdiutil::task_id_t m_ticker_id;

public:
  /**
   * GpioBlinkerInterface constructor.
   */
  GpioBlinkerInterface(gpio_id_t pin, gpio_val_t duration) : m_pin(pin),
                                                             m_duration(duration),
                                                             m_ticker_id(-1)
  {
    __i_dvc_ctrl.gpioMode(DIGITAL_BLINK, this->m_pin);
    this->start();
  }

  /**
   * GpioBlinkerInterface destructor.
   */
  ~GpioBlinkerInterface()
  {
    this->stop();
  };

  /**
   * blink callback function
   */
  void blink()
  {
    __i_dvc_ctrl.gpioWrite(DIGITAL_BLINK, this->m_pin, 0);
  }

  /**
   * blink configuration
   */
  void setConfig(gpio_id_t pin, gpio_val_t duration)
  {
    this->m_pin = pin;
    this->m_duration = duration;
  }

  /**
   * update configuration api
   */
  void updateConfig(gpio_id_t pin, gpio_val_t duration)
  {
    if (this->m_pin != pin || this->m_duration != duration)
    {
      this->setConfig(pin, duration);

      if (this->isRunning())
      {
        this->stop();
        this->start();
      }
    }
  }

  /**
   * start blinker
   */
  void start()
  {
    if (!this->isRunning() && GPIO_DIGITAL_BLINK_MIN_DURATION_MS <= this->m_duration)
    {
      this->m_ticker_id = __task_scheduler.updateInterval( this->m_ticker_id, [&]() {
        this->blink();
        }, this->m_duration, DEFAULT_TASK_PRIORITY, __i_dvc_ctrl.millis_now()
      );
    }
  }

  /**
   * stop blinker
   */
  void stop()
  {
    __task_scheduler.clearInterval(this->m_ticker_id);
    this->m_ticker_id = -1;
  }

  /**
   * is blinker running
   */
  bool isRunning()
  {
    return ( this->m_ticker_id != -1 );
  }
};

#endif
