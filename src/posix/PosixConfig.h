/******************************** Posix Config ********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Limits and names of the POSIX layer. The layer is built only when the port or
the build defines ENABLE_POSIX_API; every value here can be raised by a port.

Author          : Suraj I.
created Date    : 7th Dec 2026
******************************************************************************/

#ifndef _POSIX_CONFIG_H_
#define _POSIX_CONFIG_H_

#include <utility/DataTypeDef.h>

#ifdef ENABLE_POSIX_API

#if defined(__GNUC__) && !defined(__clang__)
#define POSIX_FLASH_SWITCH __attribute__((optimize("no-tree-switch-conversion")))  /* keeps a switch as code, never a table in RAM */
#else
#define POSIX_FLASH_SWITCH
#endif

#define POSIX_OWNER_NONE 0      /* a caller with no session and no task */
#define POSIX_OWNER_SESSION 1   /* a shell session, keyed by its id and login time */
#define POSIX_OWNER_TASK 2      /* a task, keyed by its id */
#define POSIX_OWNER_THREAD 3    /* a thread made by the layer, keyed by its task id */

#ifndef PDI_POSIX_MAX_FDS
#define PDI_POSIX_MAX_FDS 8     /* descriptors from 3 up a caller can hold at once */
#endif

#define POSIX_STDIO_FDS 3       /* descriptors 0 to 2 follow the session's standard streams */
#define POSIX_EPOCH_LAST_YEAR 2106  /* the year the framework's 32 bit clock runs out in */
#define POSIX_SYSLOG_IDENT "app"    /* the name a log line carries before openlog names one */

#ifndef PDI_FILE_BUFFER
#define PDI_FILE_BUFFER 64      /* bytes a stream on a file gathers before it reads or writes */
#endif

#ifndef PDI_POSIX_MAX_SOCKETS
#define PDI_POSIX_MAX_SOCKETS 2         /* sockets every caller together may hold, so the shell, ssh and the portal keep theirs */
#endif

#ifndef PDI_POSIX_UDP_QUEUE
#define PDI_POSIX_UDP_QUEUE 512         /* bytes a datagram socket holds of what arrived and was not read yet */
#endif

#ifndef PDI_POSIX_CONNECT_MS
#define PDI_POSIX_CONNECT_MS 3000       /* how long a connect may take before it counts as failed */
#endif

#define POSIX_IP_TEXT_FORMAT "%u.%u.%u.%u"   /* an IPv4 address as dotted decimal */
#define POSIX_UDP_MAX 65507             /* the longest datagram IPv4 carries */
#define POSIX_KEEPALIVE_IDLE_S 60       /* seconds a connection idles before it is probed */
#define POSIX_KEEPALIVE_INTERVAL_S 10   /* seconds between probes */
#define POSIX_KEEPALIVE_COUNT 3         /* probes unanswered before the connection counts as gone */

#define POSIX_SOCK_NEW 0        /* made, not yet bound or connected */
#define POSIX_SOCK_BOUND 1      /* given a local port */
#define POSIX_SOCK_LISTENING 2  /* a listener */
#define POSIX_SOCK_CONNECTING 3 /* a connect under way */
#define POSIX_SOCK_CONNECTED 4  /* connected */

#ifndef PDI_POSIX_THREAD_STACK
#define PDI_POSIX_THREAD_STACK 4096     /* bytes of stack a thread gets when its attributes name none */
#endif

#ifndef PDI_POSIX_THREAD_STACK_MIN
#define PDI_POSIX_THREAD_STACK_MIN 1024 /* the least stack a thread may be given */
#endif

#ifndef PDI_POSIX_KEYS_MAX
#define PDI_POSIX_KEYS_MAX 8            /* thread specific data keys made at once */
#endif

#ifndef PDI_POSIX_MQ_MAXMSG
#define PDI_POSIX_MQ_MAXMSG 8           /* messages a queue holds when its attributes name none */
#endif

#ifndef PDI_POSIX_MQ_MSGSIZE
#define PDI_POSIX_MQ_MSGSIZE 64         /* bytes a message may take when its attributes name none */
#endif

#ifndef PDI_POSIX_MQ_NAME_MAX
#define PDI_POSIX_MQ_NAME_MAX 15        /* characters a queue name may have after its leading slash */
#endif

#define POSIX_SEM_MAGIC 0x53454D31u     /* marks a semaphore readied by pdi_sem_init */
#define POSIX_MQ_SLOT_HEADER 8          /* bytes ahead of each queued message: in use, priority, length, order sent */

#ifndef PDI_NAME_MAX
#define PDI_NAME_MAX 255        /* longest entry name a directory read hands back */
#endif

#define POSIX_OFD_FILE 0        /* an open file of the framework's file system */
#define POSIX_OFD_STDIO 1       /* one of the session's standard streams */
#define POSIX_OFD_SOCKET 2      /* a socket */
#define POSIX_OFD_PATH 3        /* a file of a mount that opens no handle, read by its path at a position */

#define POSIX_UNKNOWN_ERROR_TEXT "Unknown error"
#define POSIX_TEXT_EAGAIN "Resource temporarily unavailable"
#define POSIX_TEXT_EINTR "Interrupted"
#define POSIX_TEXT_EBADF "Bad file descriptor"
#define POSIX_TEXT_ENOTTY "Not a terminal"
#define POSIX_TEXT_ENOSYS "Function not implemented"
#define POSIX_TEXT_EOVERFLOW "Value too large"
#define POSIX_TEXT_ECONNRESET "Connection reset"
#define POSIX_TEXT_ECONNREFUSED "Connection refused"
#define POSIX_TEXT_ECANCELED "Canceled"
#define POSIX_TEXT_EPIPE "Broken pipe"
#define POSIX_TEXT_EOPNOTSUPP "Operation not supported on socket"
#define POSIX_TEXT_ENOBUFS "No buffer space available"
#define POSIX_TEXT_EAFNOSUPPORT "Address family not supported"
#define POSIX_TEXT_EPROTOTYPE "Wrong protocol type for socket"
#define POSIX_TEXT_ENOTSOCK "Not a socket"
#define POSIX_TEXT_ENOPROTOOPT "Protocol not available"
#define POSIX_TEXT_EADDRINUSE "Address in use"
#define POSIX_TEXT_ECONNABORTED "Connection aborted"
#define POSIX_TEXT_ENETUNREACH "Network unreachable"
#define POSIX_TEXT_EHOSTUNREACH "Host unreachable"
#define POSIX_TEXT_EINPROGRESS "Operation in progress"
#define POSIX_TEXT_EALREADY "Operation already in progress"
#define POSIX_TEXT_EDESTADDRREQ "Destination address required"
#define POSIX_TEXT_EMSGSIZE "Message too long"
#define POSIX_TEXT_EPROTONOSUPPORT "Protocol not supported"
#define POSIX_TEXT_EISCONN "Already connected"
#define POSIX_TEXT_ENOTCONN "Not connected"
#define POSIX_TEXT_ESRCH "No such thread"
#define POSIX_TEXT_EDEADLK "Deadlock avoided"
#define POSIX_TEXT_ECHILD "No child processes"
#define POSIX_TEXT_ENOEXEC "Exec format error"
#define POSIX_TEXT_EAI_OK "Success"
#define POSIX_TEXT_EAI_BADFLAGS "Bad flags"
#define POSIX_TEXT_EAI_NONAME "Name or service not known"
#define POSIX_TEXT_EAI_FAIL "Name lookup failed"
#define POSIX_TEXT_EAI_FAMILY "Address family not supported"
#define POSIX_TEXT_EAI_SOCKTYPE "Socket type not supported"
#define POSIX_TEXT_EAI_SERVICE "Service not a port number"
#define POSIX_TEXT_EAI_MEMORY "Out of memory"

#endif

#endif
