/***************************** Secure Channel **********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 12th Dec 2026
******************************************************************************/

#ifndef _I_SECURE_CHANNEL_H_
#define _I_SECURE_CHANNEL_H_

#include <config/Config.h>

#if defined(ENABLE_NETWORK_SERVICE)

#include "iClientInterface.h"

/**
 * iSecureChannel class
 *
 * An encryption engine over a byte stream it does not own: it sets itself up from
 * certificate files, runs the handshake, then turns plain bytes into records on the
 * stream and records from the stream back into plain bytes. No call blocks.
 */
class iSecureChannel
{

public:

  /**
   * iSecureChannel destructor.
   */
  virtual ~iSecureChannel() {}

  /**
   * Takes the role and loads the certificate material, on the caller's context; nothing
   * the channel does later reads a file.
   */
  virtual pdi_err_t configure(const secure_config_t &config) = 0;

  /**
   * Sets the stream the channel reads records from and writes them to; it stays the
   * caller's, and null detaches it.
   */
  virtual pdi_err_t attach(iClientInterface *stream) = 0;

  /**
   * Moves the handshake on without waiting: PDI_ERR_AGAIN while it runs, then PDI_OK,
   * or the failure, which every later call repeats until reset().
   */
  virtual pdi_err_t handshake() = 0;

  /**
   * Takes plain bytes and writes them to the stream as records; the count taken, or
   * PDI_ERR_AGAIN when nothing fits now.
   */
  virtual int32_t write(const uint8_t *data, uint32_t len) = 0;

  /**
   * Reads records from the stream and gives their plain bytes; the count, PDI_ERR_AGAIN
   * when none have arrived, 0 once the peer has closed the channel.
   */
  virtual int32_t read(uint8_t *data, uint32_t len) = 0;

  /**
   * The plain bytes ready to read, taking what has arrived off the stream first;
   * never waits.
   */
  virtual uint32_t pending() = 0;

  /**
   * Whether a write of len plain bytes fits both the channel and the stream now.
   */
  virtual bool writable(uint32_t len) = 0;

  /**
   * Tells the peer the channel is closing; the stream stays open.
   */
  virtual pdi_err_t closeNotify() = 0;

  /**
   * Stops any handshake work and drops the session with its configuration; configure()
   * comes again before the next handshake.
   */
  virtual void reset() = 0;
};

#endif

#endif
