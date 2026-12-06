/******************************** NVS Eeprom **********************************
This file is part of the PDI stack.

This is free software. You can redistribute it and/or modify it but without any
warranty.

The byte-addressed config store the database uses, kept as one blob in the
device's NVS: read and written in RAM, saved on commit. It keeps the layout
earlier builds stored, namespace and key "eeprom", so a stored database reads
back after an update.

Author          : Suraj I.
Created Date    : 29th Nov 2026
******************************************************************************/

#ifndef _ESP32_NVS_EEPROM_H_
#define _ESP32_NVS_EEPROM_H_

#include "../esp32.h"

class NvsEeprom
{
public:
  NvsEeprom();
  ~NvsEeprom();

  /**
   * Opens the store at size bytes: what is stored comes back, a byte never stored reads
   * 0xFF, and a stored blob of another size is cut or padded to size in one write.
   *
   * @return  bool  true once the bytes are held in RAM
   */
  bool begin(uint32_t size);

  /**
   * Saves anything changed and releases the RAM copy.
   */
  void end();

  /**
   * The byte at address; 0 past the end or before begin.
   */
  uint8_t read(uint32_t address) const;

  /**
   * Sets the byte at address in RAM; commit saves it. Ignored past the end or before begin.
   */
  void write(uint32_t address, uint8_t value);

  /**
   * Saves the bytes to NVS when any changed since the last save.
   *
   * @return  bool  true once NVS holds what RAM holds
   */
  bool commit();

private:
  uint32_t m_handle;
  uint8_t *m_data;
  uint32_t m_size;
  bool m_dirty;
};

#endif // _ESP32_NVS_EEPROM_H_
