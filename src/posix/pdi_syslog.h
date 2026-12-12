/******************************** POSIX syslog ********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Lines to the system log, at the eight standard priorities. A line goes where
the logger command sends one, cut to what a log line holds.

Author          : Suraj I.
created Date    : 7th Dec 2026
******************************************************************************/

#ifndef _PDI_SYSLOG_H_
#define _PDI_SYSLOG_H_

#include "pdi_errno.h"

#if defined(ENABLE_POSIX_API) && defined(ENABLE_SYSLOG_SERVICE)

#define PDI_LOG_EMERG 0         /* the system is unusable */
#define PDI_LOG_ALERT 1         /* action must be taken at once */
#define PDI_LOG_CRIT 2          /* a critical condition */
#define PDI_LOG_ERR 3           /* an error */
#define PDI_LOG_WARNING 4       /* a warning */
#define PDI_LOG_NOTICE 5        /* normal but worth noting */
#define PDI_LOG_INFO 6          /* information */
#define PDI_LOG_DEBUG 7         /* debugging */

/**
 * @brief Names the caller's log lines.
 * @param ident The name each line starts with; nullptr for the default.
 * @param option Accepted and not used.
 * @param facility Accepted and not used.
 */
void pdi_openlog(const char *ident, int option, int facility);

/**
 * @brief Writes a line to the system log.
 * @param priority PDI_LOG_EMERG to PDI_LOG_DEBUG, a facility bit or'd in is
 *        ignored.
 * @param format A printf format, then its values.
 */
void pdi_syslog(int priority, const char *format, ...);

/**
 * @brief Lets go of the name openlog gave the caller's lines.
 */
void pdi_closelog();

#endif

#endif
