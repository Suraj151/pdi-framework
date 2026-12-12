/******************************** POSIX syslog ********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Lines to the system log, at the eight standard priorities. A line goes where
the logger command sends one, cut to what a log line holds.

Author          : Suraj I.
created Date    : 7th Dec 2026
******************************************************************************/

#include "pdi_syslog.h"

#if defined(ENABLE_POSIX_API) && defined(ENABLE_SYSLOG_SERVICE)

#include "PosixContext.h"
#include <interface/pdi/impl/log/LoggerInterfaceImpl.h>
#include <config/SyslogConfig.h>

/**
 * @brief Names the caller's log lines.
 * @param ident The name each line starts with; nullptr for the default.
 * @param option Accepted and not used.
 * @param facility Accepted and not used.
 */
void pdi_openlog(const char *ident, int option, int facility)
{
    posix_ctx_t *ctx = posixContext();
    if (nullptr != ctx)
    {
        posixKeepText(ctx->m_ident, ident, (nullptr != ident) ? strlen(ident) : 0);
    }
}

/**
 * @brief Writes a line to the system log.
 * @param priority PDI_LOG_EMERG to PDI_LOG_DEBUG, a facility bit or'd in is
 *        ignored.
 * @param format A printf format, then its values.
 */
void pdi_syslog(int priority, const char *format, ...)
{
    if (nullptr == format)
    {
        return;
    }
    char *line = pdiutil::safe_new_array<char>(SYSLOG_LINE_MAX + 1);
    if (nullptr == line)
    {
        return;
    }
    va_list args;
    va_start(args, format);
    vsnprintf(line, SYSLOG_LINE_MAX + 1, format, args);
    va_end(args);

    int level = priority & 0x07;
    logger_type_t type = (level <= PDI_LOG_ERR) ? ERROR_LOG :
                         (PDI_LOG_WARNING == level) ? WARNING_LOG :
                         (PDI_LOG_NOTICE == level) ? SUCCESS_LOG : INFO_LOG;

    posix_ctx_t *ctx = posixContext();
    pdiutil::string ident = (nullptr != ctx && nullptr != ctx->m_ident) ? pdiutil::string(ctx->m_ident)
                                                                       : pdiutil::string(CHARPTR_WRAP(POSIX_SYSLOG_IDENT));
    size_t room = SYSLOG_LINE_MAX - 4;
    room = (ident.size() < room) ? room - ident.size() : 0;
    if (strlen(line) > room)
    {
        line[room] = '\0';
    }
    __log_manager.syslog(type, RODT_ATTR("%s: %s\n"), ident.c_str(), line);
    pdiutil::safe_delete_array(line);
}

/**
 * @brief Lets go of the name openlog gave the caller's lines.
 */
void pdi_closelog()
{
    posix_ctx_t *ctx = posixContext();
    if (nullptr != ctx)
    {
        posixKeepText(ctx->m_ident, nullptr, 0);
    }
}

#endif
