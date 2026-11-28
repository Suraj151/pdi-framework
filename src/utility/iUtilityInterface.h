/****************************** Utility Interface *****************************
This file is part of the PDI stack.

This is free software. You can redistribute it and/or modify it but without any
warranty.

The iUtilityInterface class defines an abstract interface for utility functions
that must be implemented by the target device. It provides a standardized API
for operations such as logging, timing, task management, and yielding control.

Author          : Suraj I.
Created Date    : 1st Jan 2024
******************************************************************************/

#ifndef _I_DEVICE_UTILITY_INTERFACE_H_
#define _I_DEVICE_UTILITY_INTERFACE_H_

#include "DataTypeDef.h"
#include "iIOInterface.h"

/**
 * @class iUtilityInterface
 * @brief Abstract interface for utility functions in the PDI stack.
 *
 * The iUtilityInterface class provides a set of pure virtual methods that must
 * be implemented by the target device to satisfy the requirements of the PDI stack.
 * These methods include logging, timing, task management, and yielding control.
 *
 * Features:
 * - Provides a standardized API for utility operations.
 * - Abstracts device-specific implementations of utility functions.
 * - Supports logging, timing
 *
 */
class iUtilityInterface
{

public:
  /**
   * @brief Destructor for the iUtilityInterface class.
   *
   * Ensures proper cleanup of resources when the interface is destroyed.
   */
  virtual ~iUtilityInterface() {}

  /**
   * @brief Waits for a specified timeout in milliseconds.
   * @param timeoutms The timeout duration in milliseconds.
   */
  virtual void wait(double timeoutms) = 0;

  /**
   * @brief Gets the current time in milliseconds since the system started.
   * @return The current time in milliseconds.
   */
  virtual uint32_t millis_now() = 0;

  /**
   * @brief Gets the current time in microseconds since the system started.
   *        Returned as 64-bit so long-running deltas never wrap. On ports whose
   *        native counter is 32-bit (e.g. Arduino `micros()` on AVR), the impl
   *        is responsible for either supplying a 64-bit source or tracking
   *        overflows to keep monotonicity.
   * @return The current time in microseconds.
   */
  virtual uint64_t micros_now() = 0;

  /**
   * @brief Logs a message with a specified log type.
   * @param log_type The type of log (e.g., INFO, ERROR, DEBUG).
   * @param content The message content to log.
   */
  virtual void log(logger_type_t log_type, const char *content) = 0;

  /**
   * @brief Yields control to allow other tasks or processes to execute.
   */
  virtual void yield() = 0;

  /**
   * @brief Returns a 32-bit random value. Default is a portable xorshift PRNG
   *        seeded from micros_now() — adequate for non-cryptographic use on
   *        ports without a hardware RNG (Arduino Mega 2560, mock). Ports with a
   *        hardware entropy source override this.
   * @return A pseudo-random 32-bit value.
   */
  virtual uint32_t random_now(){
    static uint32_t s = 0;
    if( s == 0 ){ s = (uint32_t)micros_now(); if( s == 0 ) s = 0xA5A5A5A5u; }
    s ^= s << 13; s ^= s >> 17; s ^= s << 5;
    return s;
  }

  /**
   * @brief True when random_now() reads a hardware entropy source.
   * @return false unless the port overrides it.
   */
  virtual bool random_is_hardware(){ return false; }

  /**
   * @brief Fills a buffer with random bytes: from the hardware source where the
   *        port has one, otherwise from the C library's rand(), seeded once.
   * @param buf The buffer to fill.
   * @param len The number of bytes to write.
   */
  void random_fill(uint8_t *buf, uint32_t len){
    if( nullptr == buf ){
      return;
    }
    if( random_is_hardware() ){
      uint32_t i = 0;
      while( i < len ){
        uint32_t r = random_now();
        for( uint8_t b = 0; b < 4 && i < len; b++, i++ ){
          buf[i] = (uint8_t)(r >> (8 * b));
        }
      }
      return;
    }
    static bool s_seeded = false;
    if( !s_seeded ){
      srand((unsigned)micros_now());
      s_seeded = true;
    }
    for( uint32_t i = 0; i < len; i++ ){
      buf[i] = (uint8_t)(rand() & 0xFF);
    }
  }

  /**
   * @brief Returns currently free heap size in bytes, or 0 if not supported.
   */
  virtual uint32_t get_free_heap(){ return 0; }

  /**
   * @brief Returns the largest block that can still be allocated in one piece.
   *
   * Free heap counts every gap, so on a fragmented heap it stays comfortable
   * while an allocation of a fraction of that size already fails. Ports that
   * can report the largest contiguous block override this; the default falls
   * back to the total, which is the best a port without the query can offer.
   */
  virtual uint32_t get_max_free_block(){ return get_free_heap(); }

  /**
   * @brief Check and start if possible of measure stack in use for next functions
   */
  virtual bool can_measure_stack(){ return false; }

  /**
   * @brief Get used stack size of last function. Must call can_measure_stack once 
   * before using this function
   */
  virtual int64_t measure_lastfn_stack(){ return -1; }
};

#endif
