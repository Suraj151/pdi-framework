/******************************* POSIX exports ********************************
GENERATED FILE, DO NOT EDIT: run python3 scripts/gen_program_exports.py instead.

This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

The POSIX layer's calls by name, for a loaded program to call: the table the
port's loader looks a program's names up in, sorted by name, with the version
of the calls it offers. Written by scripts/gen_program_exports.py from the
pdi_*.h headers; run it again after changing them, which CI checks.

Author          : Suraj I.
created Date    : 12th Dec 2026
******************************************************************************/

#include "pdi_posix.h"

#if defined(ENABLE_POSIX_API) && defined(ENABLE_PROGRAM_EXEC)

#include "PosixDataTypes.h"
#include <interface/pdi/impl/modules/exec/ProgramProcess.h>

#define PDI_ABI_TEXT(v) #v   /* a number as text */
#define PDI_ABI_NAME(v) "pdi_abi_major_" PDI_ABI_TEXT(v)   /* the name a program built for major v asks for */

const uint32_t pdi_abi_version = ((uint32_t)PDI_ABI_MAJOR << 16) | PDI_ABI_MINOR;

static const posix_export_t s_exports[] = {
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_NETWORK_SERVICE))
    {"pdi_accept", (void *)&pdi_accept},
#endif
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_STORAGE_SERVICE))
    {"pdi_access", (void *)&pdi_access},
#endif
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_NETWORK_SERVICE))
    {"pdi_bind", (void *)&pdi_bind},
#endif
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_STORAGE_SERVICE))
    {"pdi_chdir", (void *)&pdi_chdir},
#endif
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_STORAGE_SERVICE))
    {"pdi_chmod", (void *)&pdi_chmod},
#endif
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_STORAGE_SERVICE))
    {"pdi_clearerr", (void *)&pdi_clearerr},
#endif
    {"pdi_clock_gettime", (void *)&pdi_clock_gettime},
    {"pdi_close", (void *)&pdi_close},
#if defined(ENABLE_STORAGE_SERVICE)
    {"pdi_closedir", (void *)&pdi_closedir},
#endif
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_SYSLOG_SERVICE))
    {"pdi_closelog", (void *)&pdi_closelog},
#endif
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_NETWORK_SERVICE))
    {"pdi_connect", (void *)&pdi_connect},
#endif
    {"pdi_dup", (void *)&pdi_dup},
    {"pdi_dup2", (void *)&pdi_dup2},
    {"pdi_err_to_errno", (void *)&pdi_err_to_errno},
    {"pdi_errno_location", (void *)&pdi_errno_location},
    {"pdi_exit", (void *)&pdi_exit},
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_STORAGE_SERVICE))
    {"pdi_fclose", (void *)&pdi_fclose},
#endif
    {"pdi_fcntl", (void *)&pdi_fcntl},
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_STORAGE_SERVICE))
    {"pdi_fdopen", (void *)&pdi_fdopen},
#endif
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_STORAGE_SERVICE))
    {"pdi_feof", (void *)&pdi_feof},
#endif
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_STORAGE_SERVICE))
    {"pdi_ferror", (void *)&pdi_ferror},
#endif
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_STORAGE_SERVICE))
    {"pdi_fflush", (void *)&pdi_fflush},
#endif
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_STORAGE_SERVICE))
    {"pdi_fgetc", (void *)&pdi_fgetc},
#endif
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_STORAGE_SERVICE))
    {"pdi_fgets", (void *)&pdi_fgets},
#endif
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_STORAGE_SERVICE))
    {"pdi_fileno", (void *)&pdi_fileno},
#endif
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_STORAGE_SERVICE))
    {"pdi_fopen", (void *)&pdi_fopen},
#endif
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_STORAGE_SERVICE))
    {"pdi_fprintf", (void *)&pdi_fprintf},
#endif
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_STORAGE_SERVICE))
    {"pdi_fputc", (void *)&pdi_fputc},
#endif
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_STORAGE_SERVICE))
    {"pdi_fputs", (void *)&pdi_fputs},
#endif
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_STORAGE_SERVICE))
    {"pdi_fread", (void *)&pdi_fread},
#endif
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_NETWORK_SERVICE))
    {"pdi_freeaddrinfo", (void *)&pdi_freeaddrinfo},
#endif
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_STORAGE_SERVICE))
    {"pdi_fseek", (void *)&pdi_fseek},
#endif
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_STORAGE_SERVICE))
    {"pdi_fstat", (void *)&pdi_fstat},
#endif
    {"pdi_fsync", (void *)&pdi_fsync},
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_STORAGE_SERVICE))
    {"pdi_ftell", (void *)&pdi_ftell},
#endif
    {"pdi_ftruncate", (void *)&pdi_ftruncate},
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_STORAGE_SERVICE))
    {"pdi_fwrite", (void *)&pdi_fwrite},
#endif
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_NETWORK_SERVICE))
    {"pdi_gai_strerror", (void *)&pdi_gai_strerror},
#endif
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_NETWORK_SERVICE))
    {"pdi_getaddrinfo", (void *)&pdi_getaddrinfo},
#endif
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_STORAGE_SERVICE))
    {"pdi_getcwd", (void *)&pdi_getcwd},
#endif
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_CMD_SERVICE))
    {"pdi_getenv", (void *)&pdi_getenv},
#endif
    {"pdi_getgid", (void *)&pdi_getgid},
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_NETWORK_SERVICE))
    {"pdi_getpeername", (void *)&pdi_getpeername},
#endif
    {"pdi_getpid", (void *)&pdi_getpid},
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_NETWORK_SERVICE))
    {"pdi_getsockname", (void *)&pdi_getsockname},
#endif
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_NETWORK_SERVICE))
    {"pdi_getsockopt", (void *)&pdi_getsockopt},
#endif
    {"pdi_getuid", (void *)&pdi_getuid},
    {"pdi_gmtime_r", (void *)&pdi_gmtime_r},
    {"pdi_htonl", (void *)&pdi_htonl},
    {"pdi_htons", (void *)&pdi_htons},
#if defined(ENABLE_NETWORK_SERVICE)
    {"pdi_inet_ntop", (void *)&pdi_inet_ntop},
#endif
#if defined(ENABLE_NETWORK_SERVICE)
    {"pdi_inet_pton", (void *)&pdi_inet_pton},
#endif
    {"pdi_isatty", (void *)&pdi_isatty},
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_NETWORK_SERVICE))
    {"pdi_listen", (void *)&pdi_listen},
#endif
    {"pdi_lseek", (void *)&pdi_lseek},
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_STORAGE_SERVICE))
    {"pdi_mkdir", (void *)&pdi_mkdir},
#endif
    {"pdi_mq_close", (void *)&pdi_mq_close},
    {"pdi_mq_getattr", (void *)&pdi_mq_getattr},
    {"pdi_mq_open", (void *)&pdi_mq_open},
    {"pdi_mq_receive", (void *)&pdi_mq_receive},
    {"pdi_mq_send", (void *)&pdi_mq_send},
    {"pdi_mq_unlink", (void *)&pdi_mq_unlink},
    {"pdi_nanosleep", (void *)&pdi_nanosleep},
    {"pdi_ntohl", (void *)&pdi_ntohl},
    {"pdi_ntohs", (void *)&pdi_ntohs},
#if defined(ENABLE_STORAGE_SERVICE)
    {"pdi_open", (void *)&pdi_open},
#endif
#if defined(ENABLE_STORAGE_SERVICE)
    {"pdi_opendir", (void *)&pdi_opendir},
#endif
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_SYSLOG_SERVICE))
    {"pdi_openlog", (void *)&pdi_openlog},
#endif
    {"pdi_poll", (void *)&pdi_poll},
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_STORAGE_SERVICE))
    {"pdi_printf", (void *)&pdi_printf},
#endif
    {"pdi_pthread_attr_destroy", (void *)&pdi_pthread_attr_destroy},
    {"pdi_pthread_attr_getdetachstate", (void *)&pdi_pthread_attr_getdetachstate},
    {"pdi_pthread_attr_getstacksize", (void *)&pdi_pthread_attr_getstacksize},
    {"pdi_pthread_attr_init", (void *)&pdi_pthread_attr_init},
    {"pdi_pthread_attr_setdetachstate", (void *)&pdi_pthread_attr_setdetachstate},
    {"pdi_pthread_attr_setstacksize", (void *)&pdi_pthread_attr_setstacksize},
    {"pdi_pthread_cond_broadcast", (void *)&pdi_pthread_cond_broadcast},
    {"pdi_pthread_cond_destroy", (void *)&pdi_pthread_cond_destroy},
    {"pdi_pthread_cond_init", (void *)&pdi_pthread_cond_init},
    {"pdi_pthread_cond_signal", (void *)&pdi_pthread_cond_signal},
    {"pdi_pthread_cond_timedwait", (void *)&pdi_pthread_cond_timedwait},
    {"pdi_pthread_cond_wait", (void *)&pdi_pthread_cond_wait},
    {"pdi_pthread_create", (void *)&pdi_pthread_create},
    {"pdi_pthread_detach", (void *)&pdi_pthread_detach},
    {"pdi_pthread_equal", (void *)&pdi_pthread_equal},
    {"pdi_pthread_exit", (void *)&pdi_pthread_exit},
    {"pdi_pthread_getspecific", (void *)&pdi_pthread_getspecific},
    {"pdi_pthread_join", (void *)&pdi_pthread_join},
    {"pdi_pthread_key_create", (void *)&pdi_pthread_key_create},
    {"pdi_pthread_key_delete", (void *)&pdi_pthread_key_delete},
    {"pdi_pthread_mutex_destroy", (void *)&pdi_pthread_mutex_destroy},
    {"pdi_pthread_mutex_init", (void *)&pdi_pthread_mutex_init},
    {"pdi_pthread_mutex_lock", (void *)&pdi_pthread_mutex_lock},
    {"pdi_pthread_mutex_trylock", (void *)&pdi_pthread_mutex_trylock},
    {"pdi_pthread_mutex_unlock", (void *)&pdi_pthread_mutex_unlock},
    {"pdi_pthread_mutexattr_destroy", (void *)&pdi_pthread_mutexattr_destroy},
    {"pdi_pthread_mutexattr_gettype", (void *)&pdi_pthread_mutexattr_gettype},
    {"pdi_pthread_mutexattr_init", (void *)&pdi_pthread_mutexattr_init},
    {"pdi_pthread_mutexattr_settype", (void *)&pdi_pthread_mutexattr_settype},
    {"pdi_pthread_once", (void *)&pdi_pthread_once},
    {"pdi_pthread_self", (void *)&pdi_pthread_self},
    {"pdi_pthread_setspecific", (void *)&pdi_pthread_setspecific},
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_STORAGE_SERVICE))
    {"pdi_puts", (void *)&pdi_puts},
#endif
    {"pdi_read", (void *)&pdi_read},
#if defined(ENABLE_STORAGE_SERVICE)
    {"pdi_readdir", (void *)&pdi_readdir},
#endif
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_NETWORK_SERVICE))
    {"pdi_recv", (void *)&pdi_recv},
#endif
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_NETWORK_SERVICE))
    {"pdi_recvfrom", (void *)&pdi_recvfrom},
#endif
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_STORAGE_SERVICE))
    {"pdi_rename", (void *)&pdi_rename},
#endif
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_STORAGE_SERVICE))
    {"pdi_rewind", (void *)&pdi_rewind},
#endif
#if defined(ENABLE_STORAGE_SERVICE)
    {"pdi_rewinddir", (void *)&pdi_rewinddir},
#endif
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_STORAGE_SERVICE))
    {"pdi_rmdir", (void *)&pdi_rmdir},
#endif
    {"pdi_sched_yield", (void *)&pdi_sched_yield},
    {"pdi_select", (void *)&pdi_select},
    {"pdi_sem_destroy", (void *)&pdi_sem_destroy},
    {"pdi_sem_getvalue", (void *)&pdi_sem_getvalue},
    {"pdi_sem_init", (void *)&pdi_sem_init},
    {"pdi_sem_post", (void *)&pdi_sem_post},
    {"pdi_sem_timedwait", (void *)&pdi_sem_timedwait},
    {"pdi_sem_trywait", (void *)&pdi_sem_trywait},
    {"pdi_sem_wait", (void *)&pdi_sem_wait},
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_NETWORK_SERVICE))
    {"pdi_send", (void *)&pdi_send},
#endif
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_NETWORK_SERVICE))
    {"pdi_sendto", (void *)&pdi_sendto},
#endif
    {"pdi_set_error", (void *)&pdi_set_error},
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_CMD_SERVICE))
    {"pdi_setenv", (void *)&pdi_setenv},
#endif
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_NETWORK_SERVICE))
    {"pdi_setsockopt", (void *)&pdi_setsockopt},
#endif
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_NETWORK_SERVICE))
    {"pdi_shutdown", (void *)&pdi_shutdown},
#endif
    {"pdi_sleep", (void *)&pdi_sleep},
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_NETWORK_SERVICE))
    {"pdi_socket", (void *)&pdi_socket},
#endif
    {"pdi_spawn", (void *)&pdi_spawn},
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_STORAGE_SERVICE))
    {"pdi_stat", (void *)&pdi_stat},
#endif
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_STORAGE_SERVICE))
    {"pdi_stdio_stream", (void *)&pdi_stdio_stream},
#endif
    {"pdi_strerror", (void *)&pdi_strerror},
    {"pdi_strerror_r", (void *)&pdi_strerror_r},
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_SYSLOG_SERVICE))
    {"pdi_syslog", (void *)&pdi_syslog},
#endif
    {"pdi_time", (void *)&pdi_time},
    {"pdi_timegm", (void *)&pdi_timegm},
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_STORAGE_SERVICE))
    {"pdi_umask", (void *)&pdi_umask},
#endif
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_STORAGE_SERVICE))
    {"pdi_unlink", (void *)&pdi_unlink},
#endif
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_CMD_SERVICE))
    {"pdi_unsetenv", (void *)&pdi_unsetenv},
#endif
    {"pdi_usleep", (void *)&pdi_usleep},
#if (defined(ENABLE_POSIX_API) && defined(ENABLE_STORAGE_SERVICE))
    {"pdi_vfprintf", (void *)&pdi_vfprintf},
#endif
    {"pdi_waitpid", (void *)&pdi_waitpid},
    {"pdi_write", (void *)&pdi_write},
};

/**
 * The address of a call a loaded program asks for by name, nullptr when the
 * device has none by that name. A program built for another major version of
 * the calls asks for a version name the device does not have and is refused.
 */
void *programExportedSymbol(const char *_name) {
    if (nullptr == _name) {
        return nullptr;
    }
    if (0 == strcmp(_name, "pdi_abi_version") || 0 == strcmp(_name, PDI_ABI_NAME(PDI_ABI_MAJOR))) {
        return (void *)&pdi_abi_version;
    }
    size_t lo = 0;
    size_t hi = sizeof(s_exports) / sizeof(s_exports[0]);
    while (lo < hi) {
        size_t mid = (lo + hi) / 2;
        int cmp = strcmp(_name, s_exports[mid].m_name);
        if (0 == cmp) {
            return s_exports[mid].m_addr;
        }
        if (cmp < 0) {
            hi = mid;
        } else {
            lo = mid + 1;
        }
    }
    return nullptr;
}

#endif
