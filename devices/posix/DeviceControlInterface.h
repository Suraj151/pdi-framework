/*********************** Device Control Interface *****************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 1st Jan 2024
******************************************************************************/

#ifndef _PDI_POSIX_DEVICE_CONTROL_INTERFACE_H_
#define _PDI_POSIX_DEVICE_CONTROL_INTERFACE_H_

#include "posix.h"
#include <interface/pdi/middlewares/iDeviceControlInterface.h>

/**
 * Gpio's that should not be touched
 */
const uint8_t EXCEPTIONAL_GPIO_PINS[] = {3};

/**
 * Gpio's the I2S bus runs on when its line names none, in the order SCK, WS, SD; held only while a line uses the bus
 */
#if defined(ENABLE_DRIVER_CORE) && defined(ENABLE_I2S_BUS)
const uint8_t I2S_GPIO_PINS[] = {6, 7, 8};
#endif

/**
 * Gpio's the I2C bus runs on when no bus line names its own, in the order SDA, SCL; held only while a line uses the bus
 */
#if defined(ENABLE_DRIVER_CORE) && defined(ENABLE_I2C_BUS)
const uint8_t I2C_GPIO_PINS[] = {4, 5};
#endif

/**
 * Gpio's the SPI bus runs on when no bus line names its own, in the order SCK, MISO, MOSI; held only while a line uses the bus
 */
#if defined(ENABLE_DRIVER_CORE) && defined(ENABLE_SPI_BUS)
const uint8_t SPI_GPIO_PINS[] = {9, 10, 11};
#endif

/**
 * DeviceControlInterface class
 */
#ifndef MOCK_DEVICE_TEST
/**
 * Remembers the argument vector so a restart can re-exec with it. A host that
 * never calls this exits on restart instead of re-execing.
 */
void pdi_posix_save_argv(char **argv);

/**
 * The argument vector a previous call remembered, or null.
 */
char **pdi_posix_saved_argv();
#endif

class DeviceControlInterface : public iDeviceControlInterface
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
  void gpioMode(GPIO_MODE mode, gpio_id_t pin) override;
  void gpioWrite(GPIO_MODE mode, gpio_id_t pin, gpio_val_t value) override;
  gpio_val_t gpioRead(GPIO_MODE mode, gpio_id_t pin) override;
  gpio_id_t gpioFromPinMap(gpio_id_t pin, bool isAnalog = false) override;
  bool isExceptionalGpio(gpio_id_t pin) override;
  iGpioBlinkerInterface *createGpioBlinkerInstance(gpio_id_t pin, gpio_val_t duration) override;
  void releaseGpioBlinkerInstance(iGpioBlinkerInterface *instance) override;

  // device control methods
  void initDeviceSpecificFeatures() override;
  void resetDevice() override;
  void restartDevice() override;
  void handleEvents() override;

  // wdt methods
  void enableWdt(uint8_t mode_if_any = 0) override;
  void disableWdt() override;
  void feedWdt() override;

  // misc methods
  void eraseConfig() override;
  uint32_t getDeviceId() override;
  pdiutil::string getDeviceMac() override;
  bool isDeviceFactoryRequested() override;

  /**
   * Fills in what this port can report about the hardware it runs on, leaving
   * untouched whatever it has no answer for.
   */
  void getDeviceInfo(device_info_t &_out) override;
  iTerminalInterface *getTerminal(terminal_types_t terminal = TERMINAL_TYPE_SERIAL) override;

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
  uint32_t get_free_heap() override;
  uint32_t get_max_free_block() override;
  void log(logger_type_t log_type, const char *content) override;
  void yield() override;

  // upgrade api
#ifdef ENABLE_OTA_SERVICE
  upgrade_status_t Upgrade(const char *path, const char *version, void *client = nullptr) override;
#endif

  /**
   * @brief Detach the clock from the host monotonic source so a caller drives
   *        time explicitly. Time freezes at its current reading when enabled.
   */
  void useVirtualClock(bool enable);

  /**
   * @brief Move the virtual clock forward. Ignored while the clock is real.
   */
  void advanceVirtualClock(uint64_t microseconds);

  /**
   * @brief Seed the pseudo random source so a run reproduces exactly.
   */
  void seedRandom(uint32_t seed);

  /**
   * @brief Report at most bytes of free heap, so a test can drive the heap check; 0 reports the real figure.
   */
  void capFreeHeap(uint32_t bytes);

  /**
   * @brief Report at most bytes as the largest free block, as a fragmented heap does; 0 reports the free heap.
   */
  void capMaxFreeBlock(uint32_t bytes);

#ifdef MOCK_DEVICE_TEST
  /**
   * @brief Number of resetDevice() calls since the last counter clear.
   */
  uint32_t getResetCount() const;

  /**
   * @brief Number of restartDevice() calls since the last counter clear.
   */
  uint32_t getRestartCount() const;

  /**
   * @brief Clear the reset and restart counters.
   */
  void clearControlCounters();
#endif

  /**
   * @brief Drive the value an analog read reports for a pin.
   */
  void setAnalogGpioValue(gpio_id_t pin, gpio_val_t value);

  /**
   * @brief Read back the mode last applied to a pin.
   */
  GPIO_MODE getGpioMode(gpio_id_t pin) const;

  /**
   * @brief Takes input pin levels from a file of `D4 1` / `A0 512` lines, re-read on every input sample.
   */
  static void setGpioInputFile(const char *path);

  /**
   * @brief Takes heap limits from a file of `free N` / `block N` lines, re-read at most every 50 ms.
   */
  static void setHeapInputFile(const char *path);

private:
  static const char *s_gpio_input_file;
  static const char *s_heap_input_file;
  static uint32_t s_heap_file_free;
  static uint32_t s_heap_file_block;
  static uint64_t s_heap_file_read_at;

  /**
   * @brief Takes the heap limits the input file holds, once its re-read interval has passed.
   */
  static void readHeapInputFile();

  /**
   * @brief The level the input file gives a pin, or false when it names none.
   */
  static bool readGpioInputFile(char kind, gpio_id_t pin, gpio_val_t &value);

  uint64_t m_boot_micros;
  uint64_t m_virtual_micros;
  bool m_virtual_clock;
  uint32_t m_random_state;
  uint32_t m_free_heap_cap;
  uint32_t m_max_block_cap;
#ifdef MOCK_DEVICE_TEST
  uint32_t m_reset_count;
  uint32_t m_restart_count;
#endif
  gpio_val_t m_digital_value[MAX_DIGITAL_GPIO_PINS];
  gpio_val_t m_analog_value[MAX_ANALOG_GPIO_PINS];
  GPIO_MODE m_pin_mode[MAX_DIGITAL_GPIO_PINS];

  uint64_t host_micros() const;
};

/**
 * GpioBlinkerInterface class
 */
class GpioBlinkerInterface : public iGpioBlinkerInterface
{

private:
  gpio_id_t m_pin;
  gpio_val_t m_duration;
  bool m_running;

public:
  /**
   * GpioBlinkerInterface constructor.
   */
  GpioBlinkerInterface(gpio_id_t pin, gpio_val_t duration);

  /**
   * GpioBlinkerInterface destructor.
   */
  ~GpioBlinkerInterface();

  /**
   * blink configuration
   */
  void setConfig(gpio_id_t pin, gpio_val_t duration) override;

  /**
   * update configuration api
   */
  void updateConfig(gpio_id_t pin, gpio_val_t duration) override;

  /**
   * start blinker
   */
  void start() override;

  /**
   * stop blinker
   */
  void stop() override;

  /**
   * is blinker running
   */
  bool isRunning() override;
};

#endif // _PDI_POSIX_DEVICE_CONTROL_INTERFACE_H_
