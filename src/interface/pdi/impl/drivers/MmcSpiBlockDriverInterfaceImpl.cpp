/******************************* MMC SPI Driver *******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 20th Oct 2026
******************************************************************************/

#include "MmcSpiBlockDriverInterfaceImpl.h"

#ifdef ENABLE_SPI_BUS

#include <service_provider/transport/DeviceManager.h>
#include <utility/Checksum.h>
#include <interface/pdi.h>

namespace {

const uint8_t s_sd_idle = 0x01;
const uint8_t s_sd_illegal = 0x04;
const uint8_t s_sd_data_token = 0xFE;
const uint8_t s_sd_error_token_mask = 0xE0;
const uint8_t s_sd_multi_token = 0xFC;
const uint8_t s_sd_stop_token = 0xFD;
const uint8_t s_sd_accepted = 0x05;
const uint8_t s_sd_crc_rejected = 0x0B;
const uint8_t s_sd_answer_wait = 8;
const uint8_t s_sd_wake_bytes = 10;
const uint8_t s_sd_reset_tries = 5;
const uint8_t s_sd_alive_tries = 3;
const uint8_t s_sd_polls_per_yield = 32;
const uint32_t s_sd_v2_check = 0x1AA;
const uint32_t s_sd_high_capacity = 0x40000000UL;
const uint8_t s_sd_ocr_powered = 0x80;
const uint8_t s_sd_ocr_high_capacity = 0x40;

/**
 * Makes a driver for a device that was declared.
 */
iDriverInterface *createMmcSpi()
{
  return pdiutil::safe_new<MmcSpiBlockDriverInterfaceImpl>();
}

}

/**
 * MmcSpiBlockDriverInterfaceImpl constructor.
 */
MmcSpiBlockDriverInterfaceImpl::MmcSpiBlockDriverInterfaceImpl() : m_bus(nullptr), m_cs(-1), m_blocks(0), m_clock(SD_INIT_CLOCK_HZ),
                               m_highcapacity(false), m_busy(false), m_crc(false)
{
}

/**
 * Adds the driver to the ones the serial service binds with, rescanned so
 * a card taken out or put back is noticed.
 */
void MmcSpiBlockDriverInterfaceImpl::registerDriver()
{
  DeviceManager::registerDriver(driver_prop_t(RODT_ATTR(DRIVER_NAME_MMC_SPI), SERIAL_IFACE_SPI,
                                              nullptr, 0, nullptr, createMmcSpi, true));
}

/**
 * Wakes the card behind the declared chip select and reads its size.
 */
pdi_err_t MmcSpiBlockDriverInterfaceImpl::probe(driver_device_t &dev, iSerialInterface *bus)
{
  if( nullptr == bus || SERIAL_IFACE_SPI != serialFamily(bus->type()) || dev.m_target > 0x7F ){
    return PDI_ERR_NOT_SUPPORTED;
  }

  m_bus = static_cast<iSpiSerialInterface *>(bus);
  m_cs = (int16_t)dev.m_target;
  m_clock = SD_INIT_CLOCK_HZ;

  pdi_err_t started = start();
  if( PDI_OK != started ){
    m_bus = nullptr;
    return started;
  }

  m_clock = SD_CLOCK_HZ;
  return PDI_OK;
}

/**
 * Lets go of the bus.
 */
void MmcSpiBlockDriverInterfaceImpl::remove(driver_device_t &dev)
{
  m_bus = nullptr;
}

/**
 * Whether a read or write is under way.
 */
bool MmcSpiBlockDriverInterfaceImpl::busy() const
{
  return m_busy;
}

/**
 * Whether the card still answers a status command, asked a few times so one bus
 * glitch does not count as removal.
 */
bool MmcSpiBlockDriverInterfaceImpl::stillThere()
{
  if( nullptr == m_bus ){
    return false;
  }
  for( uint8_t i = 0; i < s_sd_alive_tries; i++ ){
    if( PDI_OK != m_bus->begin(m_cs, m_clock, 0) ){
      return true;
    }
    int16_t r1 = command(13, 0);
    if( r1 >= 0 ){
      uint8_t r2 = 0xFF;
      m_bus->exchange(nullptr, &r2, 1);
    }
    finish();
    if( -1 != r1 ){
      return true;
    }
  }
  return false;
}

/**
 * The disk's node under /dev.
 */
bool MmcSpiBlockDriverInterfaceImpl::nodeName(pdiutil::string &out) const
{
  out = CHARPTR_WRAP(DEVICE_NODE_MMC_BLOCK);
  return true;
}

/**
 * Blocks the card holds.
 */
uint32_t MmcSpiBlockDriverInterfaceImpl::blocks() const
{
  return m_blocks;
}

/**
 * Where a block is, the way the card counts.
 */
uint32_t MmcSpiBlockDriverInterfaceImpl::address(uint32_t block) const
{
  return m_highcapacity ? block : block * SD_BLOCK_SIZE;
}

/**
 * The code for an answer byte that was not the one wanted.
 */
pdi_err_t MmcSpiBlockDriverInterfaceImpl::answerError(int16_t r1) const
{
  if( -2 == r1 ){
    return PDI_ERR_TIMEOUT;
  }
  return (r1 < 0) ? PDI_ERR_NOT_FOUND : PDI_ERR_IO;
}

/**
 * Lets the chip select go and clocks once more so the card lets go of its
 * data line.
 */
void MmcSpiBlockDriverInterfaceImpl::finish()
{
  m_bus->end();
  if( PDI_OK == m_bus->begin(-1, m_clock, 0) ){
    m_bus->exchange(nullptr, nullptr, 1);
    m_bus->end();
  }
}

/**
 * Sends a command with its CRC and gives its first answer byte, -1 when nothing
 * answered, -2 when the card stayed busy.
 */
int16_t MmcSpiBlockDriverInterfaceImpl::command(uint8_t index, uint32_t arg)
{
  if( 0 != index && PDI_OK != waitStored() ){
    return -2;
  }

  uint8_t frame[6] = {
    (uint8_t)(0x40 | index),
    (uint8_t)(arg >> 24), (uint8_t)(arg >> 16), (uint8_t)(arg >> 8), (uint8_t)arg,
    0
  };
  frame[5] = (uint8_t)((crc7(frame, 5) << 1) | 0x01);
  m_bus->exchange(frame, nullptr, sizeof(frame));

  for( uint8_t i = 0; i < s_sd_answer_wait; i++ ){
    uint8_t r1 = 0xFF;
    m_bus->exchange(nullptr, &r1, 1);
    if( 0 == (r1 & 0x80) ){
      return r1;
    }
  }
  return -1;
}

/**
 * Wakes, resets and identifies the card and reads its size; PDI_ERR_NOT_FOUND when
 * nothing answers the reset as SD.
 */
pdi_err_t MmcSpiBlockDriverInterfaceImpl::start()
{
  pdi_err_t opened = m_bus->begin(-1, m_clock, 0);
  if( PDI_OK != opened ){
    return opened;
  }
  m_bus->exchange(nullptr, nullptr, s_sd_wake_bytes);
  m_bus->end();

  opened = m_bus->begin(m_cs, m_clock, 0);
  if( PDI_OK != opened ){
    return opened;
  }

  int16_t r1 = -1;
  for( uint8_t i = 0; i < s_sd_reset_tries && s_sd_idle != r1; i++ ){
    r1 = command(0, 0);
  }
  if( s_sd_idle != r1 ){
    finish();
    return PDI_ERR_NOT_FOUND;
  }

  bool v2 = false;
  r1 = command(8, s_sd_v2_check);
  if( r1 < 0 ){
    finish();
    return answerError(r1);
  }
  if( 0 == (r1 & s_sd_illegal) ){
    uint8_t r7[4] = {0, 0, 0, 0};
    m_bus->exchange(nullptr, r7, sizeof(r7));
    if( (s_sd_v2_check & 0xFF) != r7[3] ){
      finish();
      return PDI_ERR_IO;
    }
    if( ((s_sd_v2_check >> 8) & 0x0F) != (r7[2] & 0x0F) ){
      finish();
      return PDI_ERR_NOT_SUPPORTED;
    }
    v2 = true;
  }

  pdi_err_t crc = enableCrc();
  finish();
  if( PDI_OK != crc ){
    return crc;
  }

  pdi_err_t ready = waitReady(v2);
  if( PDI_OK != ready ){
    return ready;
  }

  opened = m_bus->begin(m_cs, m_clock, 0);
  if( PDI_OK != opened ){
    return opened;
  }

  m_highcapacity = false;
  if( v2 ){
    uint32_t began = __i_dvc_ctrl.millis_now();
    uint8_t ocr[4] = {0, 0, 0, 0};
    while( true ){
      r1 = command(58, 0);
      if( 0 != r1 ){
        finish();
        return answerError(r1);
      }
      m_bus->exchange(nullptr, ocr, sizeof(ocr));
      if( 0 != (ocr[0] & s_sd_ocr_powered) ){
        break;
      }
      if( (__i_dvc_ctrl.millis_now() - began) >= SD_READY_TIMEOUT_MS ){
        finish();
        return PDI_ERR_TIMEOUT;
      }
      __i_dvc_ctrl.yield();
    }
    m_highcapacity = (0 != (ocr[0] & s_sd_ocr_high_capacity));
  }

  if( !m_highcapacity ){
    r1 = command(16, SD_BLOCK_SIZE);
    if( 0 != r1 ){
      finish();
      return answerError(r1);
    }
  }

  r1 = command(9, 0);
  if( 0 != r1 ){
    finish();
    return answerError(r1);
  }
  uint8_t csd[16];
  pdi_err_t got = receive(csd, sizeof(csd));
  finish();
  if( PDI_OK != got ){
    return got;
  }

  uint8_t structure = csd[0] >> 6;
  if( structure > 1 ){
    return PDI_ERR_NOT_SUPPORTED;
  }
  if( v2 && (1 == structure) != m_highcapacity ){
    SysLogW("SD: card size register does not fit its capacity class, not bound\n");
    return PDI_ERR_IO;
  }
  if( 1 == structure ){
    uint32_t size = ((uint32_t)(csd[7] & 0x3F) << 16) | ((uint32_t)csd[8] << 8) | csd[9];
    m_blocks = (size + 1) * 1024;
  }else{
    uint32_t size = ((uint32_t)(csd[6] & 0x03) << 10) | ((uint32_t)csd[7] << 2) | (csd[8] >> 6);
    uint8_t mult = (uint8_t)(((csd[9] & 0x03) << 1) | (csd[10] >> 7));
    uint8_t blocklen = csd[5] & 0x0F;
    m_blocks = (uint32_t)(((uint64_t)(size + 1) << (mult + 2) << blocklen) / SD_BLOCK_SIZE);
  }

  return (0 == m_blocks) ? PDI_ERR_IO : PDI_OK;
}

/**
 * Asks the card to check CRCs and send real ones with its data, carrying
 * on without data CRC checks when it does not know how.
 */
pdi_err_t MmcSpiBlockDriverInterfaceImpl::enableCrc()
{
  m_crc = false;
  int16_t r1 = command(59, 1);
  if( r1 < 0 ){
    return answerError(r1);
  }
  if( 0 != (r1 & s_sd_illegal) ){
    SysLogW("SD: card does not check CRC, its data CRC is not checked either\n");
    return PDI_OK;
  }
  if( 0 != (r1 & ~s_sd_idle) ){
    return PDI_ERR_IO;
  }
  m_crc = true;
  return PDI_OK;
}

/**
 * Waits for the card to leave its idle state.
 */
pdi_err_t MmcSpiBlockDriverInterfaceImpl::waitReady(bool highcapacityasked)
{
  uint32_t began = __i_dvc_ctrl.millis_now();

  while( true ){

    pdi_err_t opened = m_bus->begin(m_cs, m_clock, 0);
    if( PDI_OK != opened ){
      return opened;
    }

    int16_t r1 = command(55, 0);
    if( r1 >= 0 && 0 == (r1 & s_sd_illegal) ){
      r1 = command(41, highcapacityasked ? s_sd_high_capacity : 0);
    }
    finish();

    if( r1 < 0 ){
      return answerError(r1);
    }
    if( 0 != (r1 & s_sd_illegal) ){
      return PDI_ERR_NOT_SUPPORTED;
    }
    if( 0 == r1 ){
      return PDI_OK;
    }
    if( (__i_dvc_ctrl.millis_now() - began) >= SD_READY_TIMEOUT_MS ){
      return PDI_ERR_TIMEOUT;
    }
    __i_dvc_ctrl.yield();
  }
}

/**
 * Takes a data block the card sends, checking its CRC.
 */
pdi_err_t MmcSpiBlockDriverInterfaceImpl::receive(uint8_t *buf, uint32_t len)
{
  uint32_t began = __i_dvc_ctrl.millis_now();
  uint8_t token = 0xFF;

  for( uint32_t polls = 1; ; polls++ ){
    m_bus->exchange(nullptr, &token, 1);
    if( 0xFF != token ){
      break;
    }
    if( (__i_dvc_ctrl.millis_now() - began) >= SD_READ_TIMEOUT_MS ){
      return PDI_ERR_TIMEOUT;
    }
    if( 0 == (polls % s_sd_polls_per_yield) ){
      __i_dvc_ctrl.yield();
    }
  }

  if( s_sd_data_token != token ){
    if( 0 != (token & s_sd_error_token_mask) ){
      SysLogW("SD: read start token %x came corrupted\n", (unsigned int)token);
      return PDI_ERR_CRC;
    }
    SysLogW("SD: card answered a read with error token %x\n", (unsigned int)token);
    return PDI_ERR_IO;
  }

  m_bus->exchange(nullptr, buf, len);
  uint8_t crc[2] = {0, 0};
  m_bus->exchange(nullptr, crc, sizeof(crc));

  if( !m_crc ){
    return PDI_OK;
  }

  uint16_t sent = BytesToUint16BE(crc);
  uint16_t computed = crc16CcittUpdate(0, buf, len);
  if( computed != sent ){
    SysLogW("SD: block CRC from card %x, computed %x\n", (unsigned int)sent, (unsigned int)computed);
    return PDI_ERR_CRC;
  }
  return PDI_OK;
}

/**
 * Waits for the card to finish storing a block.
 */
pdi_err_t MmcSpiBlockDriverInterfaceImpl::waitStored()
{
  uint32_t began = __i_dvc_ctrl.millis_now();
  uint8_t line = 0x00;

  for( uint32_t polls = 1; ; polls++ ){
    m_bus->exchange(nullptr, &line, 1);
    if( 0xFF == line ){
      return PDI_OK;
    }
    if( (__i_dvc_ctrl.millis_now() - began) >= SD_WRITE_TIMEOUT_MS ){
      return PDI_ERR_TIMEOUT;
    }
    if( 0 == (polls % s_sd_polls_per_yield) ){
      __i_dvc_ctrl.yield();
    }
  }
}

/**
 * Reads one block.
 */
pdi_err_t MmcSpiBlockDriverInterfaceImpl::readBlock(uint32_t block, uint8_t *buf)
{
  pdi_err_t opened = m_bus->begin(m_cs, m_clock, 0);
  if( PDI_OK != opened ){
    return opened;
  }

  int16_t r1 = command(17, address(block));
  if( 0 != r1 ){
    finish();
    return answerError(r1);
  }

  pdi_err_t got = receive(buf, SD_BLOCK_SIZE);
  finish();
  return got;
}

/**
 * Sends one block behind the token given and waits for the card to store it.
 */
pdi_err_t MmcSpiBlockDriverInterfaceImpl::sendBlock(uint8_t token, const uint8_t *buf)
{
  uint8_t lead[2] = {0xFF, token};
  m_bus->exchange(lead, nullptr, sizeof(lead));
  m_bus->exchange(buf, nullptr, SD_BLOCK_SIZE);
  uint16_t sum = crc16CcittUpdate(0, buf, SD_BLOCK_SIZE);
  uint8_t crc[2] = {(uint8_t)(sum >> 8), (uint8_t)(sum & 0xFF)};
  m_bus->exchange(crc, nullptr, sizeof(crc));

  uint8_t response = 0xFF;
  m_bus->exchange(nullptr, &response, 1);

  if( 0xFF == response ){
    return PDI_ERR_NOT_FOUND;
  }
  if( s_sd_crc_rejected == (response & 0x1F) ){
    return PDI_ERR_CRC;
  }
  if( s_sd_accepted != (response & 0x1F) ){
    SysLogW("SD: card refused a write with response %x\n", (unsigned int)response);
    return PDI_ERR_IO;
  }
  return waitStored();
}

/**
 * Stores one block.
 */
pdi_err_t MmcSpiBlockDriverInterfaceImpl::writeBlock(uint32_t block, const uint8_t *buf)
{
  pdi_err_t opened = m_bus->begin(m_cs, m_clock, 0);
  if( PDI_OK != opened ){
    return opened;
  }

  int16_t r1 = command(24, address(block));
  if( 0 != r1 ){
    finish();
    return answerError(r1);
  }

  pdi_err_t stored = sendBlock(s_sd_data_token, buf);
  finish();
  return stored;
}

/**
 * Ends a multiple block read: CMD12, the byte the card sends before its answer
 * skipped, then its busy wait, confirmed by the card's status; a stop the card
 * did not take is sent again, up to SD_READ_TRIES times.
 */
pdi_err_t MmcSpiBlockDriverInterfaceImpl::stopReading()
{
  uint8_t frame[6] = {(uint8_t)(0x40 | 12), 0, 0, 0, 0, 0};
  frame[5] = (uint8_t)((crc7(frame, 5) << 1) | 0x01);

  for( uint8_t tries = 0; tries < SD_READ_TRIES; tries++ ){
    m_bus->exchange(frame, nullptr, sizeof(frame));
    m_bus->exchange(nullptr, nullptr, 1);

    int16_t r1 = -1;
    for( uint8_t i = 0; i < s_sd_answer_wait; i++ ){
      uint8_t answer = 0xFF;
      m_bus->exchange(nullptr, &answer, 1);
      if( 0 == (answer & 0x80) ){
        r1 = answer;
        break;
      }
    }
    if( 0 == r1 && PDI_OK == waitStored() && statusClear() ){
      return PDI_OK;
    }
  }
  SysLogW("SD: card did not confirm the end of a multiple block read\n");
  return PDI_ERR_IO;
}

/**
 * Whether the card answers CMD13 with no error in either status byte, which a
 * card still sending blocks does not.
 */
bool MmcSpiBlockDriverInterfaceImpl::statusClear()
{
  int16_t r1 = command(13, 0);
  uint8_t status = 0xFF;
  m_bus->exchange(nullptr, &status, 1);
  return 0 == r1 && 0 == status;
}

/**
 * Reads the blocks given with one CMD18, each block's token and CRC checked, a
 * yield between blocks.
 */
pdi_err_t MmcSpiBlockDriverInterfaceImpl::readRun(uint32_t block, uint8_t *buf, uint32_t count)
{
  pdi_err_t opened = m_bus->begin(m_cs, m_clock, 0);
  if( PDI_OK != opened ){
    return opened;
  }

  int16_t r1 = command(18, address(block));
  if( 0 != r1 ){
    finish();
    return answerError(r1);
  }

  pdi_err_t got = PDI_OK;
  for( uint32_t i = 0; i < count && PDI_OK == got; i++ ){
    got = receive(buf + i * SD_BLOCK_SIZE, SD_BLOCK_SIZE);
    if( PDI_OK == got && i + 1 < count ){
      __i_dvc_ctrl.yield();
    }
  }

  pdi_err_t stopped = stopReading();
  finish();
  return (PDI_OK != got) ? got : stopped;
}

/**
 * Stores the blocks given with one CMD25, each block's response and busy wait
 * checked, ended by the stop token.
 */
pdi_err_t MmcSpiBlockDriverInterfaceImpl::writeRun(uint32_t block, const uint8_t *buf, uint32_t count)
{
  pdi_err_t opened = m_bus->begin(m_cs, m_clock, 0);
  if( PDI_OK != opened ){
    return opened;
  }

  int16_t r1 = command(25, address(block));
  if( 0 != r1 ){
    finish();
    return answerError(r1);
  }

  pdi_err_t stored = PDI_OK;
  for( uint32_t i = 0; i < count && PDI_OK == stored; i++ ){
    stored = sendBlock(s_sd_multi_token, buf + i * SD_BLOCK_SIZE);
    if( PDI_OK == stored && i + 1 < count ){
      __i_dvc_ctrl.yield();
    }
  }

  uint8_t stop[2] = {s_sd_stop_token, 0xFF};
  m_bus->exchange(stop, nullptr, sizeof(stop));
  pdi_err_t done = waitStored();
  finish();
  return (PDI_OK != stored) ? stored : done;
}

/**
 * Whole blocks read from the block given. A read whose data CRC fails, or whose
 * start token came corrupted, is made again, up to SD_READ_TRIES reads, before
 * it is refused.
 */
int32_t MmcSpiBlockDriverInterfaceImpl::readBlocks(uint32_t block, uint8_t *buf, uint32_t count)
{
  if( nullptr == buf ){
    return PDI_ERR_NULL_PTR;
  }
  if( nullptr == m_bus ){
    return PDI_ERR_NOT_INITIALIZED;
  }
  if( block >= m_blocks || count > m_blocks - block ){
    return PDI_ERR_NO_SPACE;
  }
  if( 0 == count ){
    return 0;
  }

  m_busy = true;
  pdi_err_t got = PDI_ERR_CRC;
  for( uint8_t tries = 0; PDI_ERR_CRC == got && tries < SD_READ_TRIES; tries++ ){
    got = (1 == count) ? readBlock(block, buf) : readRun(block, buf, count);
  }
  m_busy = false;
  return (PDI_OK == got) ? (int32_t)count : got;
}

/**
 * Whole blocks stored from the block given.
 */
int32_t MmcSpiBlockDriverInterfaceImpl::writeBlocks(uint32_t block, const uint8_t *buf, uint32_t count)
{
  if( nullptr == buf ){
    return PDI_ERR_NULL_PTR;
  }
  if( nullptr == m_bus ){
    return PDI_ERR_NOT_INITIALIZED;
  }
  if( block >= m_blocks || count > m_blocks - block ){
    return PDI_ERR_NO_SPACE;
  }
  if( 0 == count ){
    return 0;
  }

  m_busy = true;
  pdi_err_t stored = (1 == count) ? writeBlock(block, buf) : writeRun(block, buf, count);
  m_busy = false;
  return (PDI_OK == stored) ? (int32_t)count : stored;
}

#endif
