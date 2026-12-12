/********************************* POSIX layer ********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

The one header an application or library written to the POSIX API includes.
The layer is built only when the port or the build defines ENABLE_POSIX_API; it
reaches the framework only through the framework's own APIs.

Author          : Suraj I.
created Date    : 7th Dec 2026
******************************************************************************/

#ifndef _PDI_POSIX_H_
#define _PDI_POSIX_H_

#include "pdi_errno.h"
#include "pdi_stat.h"
#include "pdi_dirent.h"
#include "pdi_time.h"
#include "pdi_stdlib.h"
#include "pdi_syslog.h"
#include "pdi_stdio.h"
#include "pdi_socket.h"
#include "pdi_inet.h"
#include "pdi_netdb.h"
#include "pdi_poll.h"
#include "pdi_pthread.h"
#include "pdi_semaphore.h"
#include "pdi_mqueue.h"
#include "pdi_wait.h"

#ifdef ENABLE_POSIX_API

#define PDI_ABI_MAJOR 1   /* the calls' major version: a program built for another is refused at load */
#define PDI_ABI_MINOR 0   /* the calls' minor version: a higher one only adds calls */

/**
 * @brief The version of the calls the device offers a loaded program, the major
 *        in the upper 16 bits and the minor in the lower.
 */
extern const uint32_t pdi_abi_version;

#endif

#endif
