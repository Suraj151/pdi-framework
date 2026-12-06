/******************************** NVS Eeprom **********************************
This file is part of the PDI stack.

This is free software. You can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
Created Date    : 29th Nov 2026
******************************************************************************/

#include "NvsEeprom.h"
#include <nvs.h>

static const char s_nvs_name[] = "eeprom";

NvsEeprom::NvsEeprom() : m_handle(0), m_data(nullptr), m_size(0), m_dirty(false) {}

NvsEeprom::~NvsEeprom()
{
  end();
}

/**
 * Opens the store at size bytes: what is stored comes back, a byte never stored reads
 * 0xFF, and a stored blob of another size is cut or padded to size in one write.
 *
 * @return  bool  true once the bytes are held in RAM
 */
bool NvsEeprom::begin(uint32_t size)
{
  if (0 == size)
  {
    return false;
  }
  end();

  nvs_handle_t handle = 0;
  if (ESP_OK != nvs_open(s_nvs_name, NVS_READWRITE, &handle))
  {
    return false;
  }

  uint8_t *data = pdiutil::safe_new_array<uint8_t>(size);
  if (nullptr == data)
  {
    nvs_close(handle);
    return false;
  }
  memset(data, 0xFF, size);

  size_t stored = 0;
  esp_err_t found = nvs_get_blob(handle, s_nvs_name, nullptr, &stored);
  if (ESP_OK == found && stored > 0)
  {
    uint8_t *old = pdiutil::safe_new_array<uint8_t>(stored);
    if (nullptr == old)
    {
      pdiutil::safe_delete_array(data);
      nvs_close(handle);
      return false;
    }
    if (ESP_OK != nvs_get_blob(handle, s_nvs_name, old, &stored))
    {
      pdiutil::safe_delete_array(old);
      pdiutil::safe_delete_array(data);
      nvs_close(handle);
      return false;
    }
    memcpy(data, old, (stored < size) ? stored : size);
    pdiutil::safe_delete_array(old);
  }
  else if (ESP_OK != found && ESP_ERR_NVS_NOT_FOUND != found)
  {
    pdiutil::safe_delete_array(data);
    nvs_close(handle);
    return false;
  }

  if (stored != size)
  {
    if (ESP_OK != nvs_set_blob(handle, s_nvs_name, data, size) || ESP_OK != nvs_commit(handle))
    {
      pdiutil::safe_delete_array(data);
      nvs_close(handle);
      return false;
    }
  }

  m_handle = (uint32_t)handle;
  m_data = data;
  m_size = size;
  m_dirty = false;
  return true;
}

/**
 * Saves anything changed and releases the RAM copy.
 */
void NvsEeprom::end()
{
  if (nullptr == m_data)
  {
    return;
  }
  commit();
  pdiutil::safe_delete_array(m_data);
  m_size = 0;
  m_dirty = false;
  nvs_close((nvs_handle_t)m_handle);
  m_handle = 0;
}

/**
 * The byte at address; 0 past the end or before begin.
 */
uint8_t NvsEeprom::read(uint32_t address) const
{
  if (nullptr == m_data || address >= m_size)
  {
    return 0;
  }
  return m_data[address];
}

/**
 * Sets the byte at address in RAM; commit saves it. Ignored past the end or before begin.
 */
void NvsEeprom::write(uint32_t address, uint8_t value)
{
  if (nullptr == m_data || address >= m_size)
  {
    return;
  }
  if (m_data[address] != value)
  {
    m_data[address] = value;
    m_dirty = true;
  }
}

/**
 * Saves the bytes to NVS when any changed since the last save.
 *
 * @return  bool  true once NVS holds what RAM holds
 */
bool NvsEeprom::commit()
{
  if (nullptr == m_data)
  {
    return false;
  }
  if (!m_dirty)
  {
    return true;
  }
  if (ESP_OK != nvs_set_blob((nvs_handle_t)m_handle, s_nvs_name, m_data, m_size) ||
      ESP_OK != nvs_commit((nvs_handle_t)m_handle))
  {
    return false;
  }
  m_dirty = false;
  return true;
}
