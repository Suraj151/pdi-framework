/******************************** Type Definitions ****************************
This file is part of the PDI stack.

This is free software. You can redistribute it and/or modify it but without any
warranty.

The DataTypeDef file provides type definitions, utility structures, and enums
used throughout the PDI stack. It includes definitions for connection statuses,
logging types, IP address handling, task management, and callback functions.

Author          : Suraj I.
Created Date    : 1st June 2019
******************************************************************************/

#ifndef _DATA_TYPE_DEFS_H_
#define _DATA_TYPE_DEFS_H_

#include "../../devices/DeviceConfig.h"
#include <stdint.h>
#include <stddef.h>
#include <stdarg.h>
#include <limits.h>
#include <new>
#include "pdi_types.h"
#include "SafeAlloc.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <utility/stl/functional>
#include <utility/stl/string>
#include <utility/stl/vector>
#if defined(ENABLE_PROGRAM_EXEC) || defined(ENABLE_POSIX_API)
#include <setjmp.h>
#endif

// Namespace for utility types and functions
namespace pdiutil {

    // String type alias
    using string = pdistd::string;

    // Vector type alias
    template <class T, class A = pdistd::allocator<T>> 
    using vector = pdistd::vector<T, A>;

    // Conversion to string
    using pdistd::to_string;

    // Function type alias
    template<typename _Signature>
    using function = pdistd::function<_Signature>;

} // namespace pdiutil

// Attribute for read-only data (can be redefined in derived interfaces)
#ifndef RODT_ATTR
#define RODT_ATTR(x) x
#endif

#ifndef PROG_RODT_ATTR
#define PROG_RODT_ATTR
#endif

#ifndef PROG_RODT_PTR
#define PROG_RODT_PTR
#endif

// Attribute to be redefined while entering critical section
#ifndef CRITICAL_SECTION_ENTER
#define CRITICAL_SECTION_ENTER
#endif

#ifndef CRITICAL_SECTION_EXIT
#define CRITICAL_SECTION_EXIT
#endif

// Attribute to be redefined while entering nestable critical section
#ifndef NESTED_CRITICAL_SECTION_ENTER
#define NESTED_CRITICAL_SECTION_ENTER
#endif

#ifndef NESTED_CRITICAL_SECTION_EXIT
#define NESTED_CRITICAL_SECTION_EXIT
#endif

// String operations api for read-write-modify string data (can be redefined in derived interfaces)
// _ro for each of api referes to read-only data region specific api
#ifndef strcat
#define strcat strcat
#endif

#ifndef strcat_ro
#define strcat_ro strcat
#endif

#ifndef strncat
#define strncat strncat
#endif

#ifndef strncat_ro
#define strncat_ro strncat
#endif

#ifndef strcpy
#define strcpy strcpy
#endif

#ifndef strcpy_ro
#define strcpy_ro strcpy
#endif

#ifndef strncpy
#define strncpy strncpy
#endif

#ifndef strncpy_ro
#define strncpy_ro strncpy
#endif

#ifndef strlen
#define strlen strlen
#endif

#ifndef strlen_ro
#define strlen_ro strlen
#endif

#ifndef strcmp
#define strcmp strcmp
#endif

#ifndef strcmp_ro
#define strcmp_ro strcmp
#endif

#ifndef strncmp
#define strncmp strncmp
#endif

#ifndef strncmp_ro
#define strncmp_ro strncmp
#endif

#ifndef memcpy
#define memcpy memcpy
#endif

#ifndef memcpy_ro
#define memcpy_ro memcpy
#endif

#define TERMINAL_NEW_LINE "\r\n"

#ifndef IO_READ_SPAN_MAX
#define IO_READ_SPAN_MAX 4096   /* bytes one delimited read takes when the caller names no limit */
#endif

#ifndef IO_READ_SPAN_TIMEOUT_MAX
#define IO_READ_SPAN_TIMEOUT_MAX 10000   /* ms a read or the loop draining one may occupy */
#endif


// define weak functions, so when the device doesn't define them,
// the linker just sets their address to 0
namespace rofn{

    // pdiutil::string get_string_ro(const void *rostr) __attribute__((weak));
    extern char* to_charptr(const void *rostr);

    struct ROPTR{

        ROPTR() : ptr(nullptr), autodelete(true) {}

        ROPTR(const void *p, bool auto_del = true) : ptr(nullptr), autodelete(auto_del) {
            ptr = rofn::to_charptr(p);
        }

        ROPTR(const ROPTR &obj) : ptr(nullptr), autodelete(obj.autodelete) {
            if( nullptr != obj.ptr ){
                ((ROPTR &)obj).setAutoDelete(false); // Prevent deletion of the original pointer
                ptr = obj.ptr;
            }
        }

        ROPTR(ROPTR &&obj) : ptr(obj.ptr), autodelete(obj.autodelete) {
            if( nullptr != obj.ptr ){
                obj.setAutoDelete(false); // Prevent deletion of the original pointer
            }
        }

        ROPTR& operator=(const ROPTR &obj) {
            if (this != &obj) {

                pdiutil::safe_delete_array(ptr);

                autodelete = obj.autodelete;
                if( nullptr != obj.ptr ){
                    ((ROPTR &)obj).setAutoDelete(false); // Prevent deletion of the original pointer
                    ptr = obj.ptr;
                }
            }
            return *this;
        }

        ~ROPTR() {
            if (autodelete) {
                pdiutil::safe_delete_array(ptr); // Free the memory allocated for the non read-only string
            }
            ptr = nullptr;
        }

        void setAutoDelete(bool auto_del=true) { autodelete = auto_del; } ///< Modify autodelete
        operator char*() const { return ptr; } ///< Implicit conversion to char*
        private :
        char *ptr = nullptr; ///< Pointer to the non read-only string
        bool autodelete = true; ///< Flag to indicate if the pointer should be deleted
    };    
} // namespace rofunctions
#define ROPTR_WRAP(x) rofn::ROPTR(RODT_ATTR(x))
#define CHARPTR_WRAP(x) (char*)rofn::ROPTR(RODT_ATTR(x))
#define CHARPTR_WRAP_RO(x) (char*)rofn::ROPTR(x)


// fallback no-op console log macros (LogMacros.h redefines when logging is enabled)
#define LogI(f, args...) // info log
#define LogE(f, args...) // error log
#define LogW(f, args...) // warning log
#define LogS(f, args...) // success log


/* Connection status enums */
enum conn_status : uint8_t {
    CONN_STATUS_IDLE = 0,
    CONN_STATUS_CONNECTED,
    CONN_STATUS_CONNECTION_FAILED,
    CONN_STATUS_CONNECTION_LOST,
    CONN_STATUS_CONFIG_ERROR,
    CONN_STATUS_NOT_AVAILABLE,
    CONN_STATUS_DISCONNECTED,
    CONN_STATUS_MAX
};
typedef enum conn_status conn_status_t;

// GPIO and WiFi-related typedefs
typedef uint8_t gpio_id_t;
typedef int64_t gpio_val_t;
typedef uint8_t pdi_wifi_mode_t;
typedef uint8_t sleep_mode_t;
#define WIFI_RADIO_SAVE_NONE 0              /* radio kept on */
#define WIFI_RADIO_SAVE_MIN 1               /* radio sleeps between the beacons it must hear */
#define WIFI_RADIO_SAVE_MAX 2               /* radio sleeps for the whole listen interval */
typedef conn_status_t wifi_status_t;
typedef uint8_t follow_redirects_t;

/**
 * Callback function typedefs
 */
typedef pdiutil::function<void(int)> CallBackIntArgFn;
typedef pdiutil::function<void(bool)> CallBackBoolArgFn;
typedef pdiutil::function<void(void)> CallBackVoidArgFn;
typedef pdiutil::function<void(void *)> CallBackVoidPointerArgFn;
typedef pdiutil::function<void *(void *)> CallBackVoidPointerArgVoidPointerRetFn;
typedef pdiutil::function<bool(const uint8_t *, uint64_t)> CallBackBytesArgBoolRetFn;
typedef pdiutil::function<bool(void)> CallBackVoidArgBoolRetFn;
typedef void *(*system_enter_fn_t)(void);   /* run before a service's own task; answers what the leave hook gets back */
typedef void (*system_leave_fn_t)(void *);  /* run after it, given what the enter hook answered */
#ifdef ENABLE_CONTEXTUAL_EXECUTION
typedef void (*identity_fill_fn_t)(struct task_identity_t *);
#endif

/**
 * Logging types
 */
enum logger_type : uint8_t {
    INFO_LOG,
    ERROR_LOG,
    WARNING_LOG,
    SUCCESS_LOG
};
typedef enum logger_type logger_type_t;

/**
 * Flush directions. Names which side of an i/o buffer a flush acts on, so a
 * caller that only wants pending output written cannot also discard input that
 * has arrived and not been read yet.
 */
enum flush_type : int16_t {
    FLUSH_TX,   /** write out pending output, leave input alone */
    FLUSH_RX,   /** discard unread input, leave output alone */
    FLUSH_ALL,  /** both */
    FLUSH_MAX
};
typedef enum flush_type flush_type_t;

/**
 * Which sides a requested flush covers. Implementations ask these rather than
 * comparing against the enum, so a value added later changes behaviour only
 * here and never silently widens what an existing flush does.
 */
inline bool IsFlushTx(int16_t flushtype) {
    return FLUSH_TX == flushtype || FLUSH_ALL == flushtype;
}

/**
 * What a byte stream is ready for, as its poll() reports it, one bit each. Read
 * and write are asked for; error and hang-up are reported whether asked or not.
 */
enum io_ready : uint8_t {
    IO_READY_READ   = 0x01, /** bytes wait to be read, or the peer finished */
    IO_READY_WRITE  = 0x02, /** a write would take at least one byte now */
    IO_READY_ERROR  = 0x04, /** the stream failed */
    IO_READY_HANGUP = 0x08  /** the peer is gone, or the stream is not connected */
};
typedef uint8_t io_ready_t;

/**
 * Which side of a byte stream a shutdown() closes: stop reading, stop writing (the
 * peer then reads to its end), or both.
 */
enum io_shut : uint8_t {
    IO_SHUT_READ  = 0x01,
    IO_SHUT_WRITE = 0x02,
    IO_SHUT_BOTH  = 0x03
};
typedef uint8_t io_shut_t;

inline bool IsFlushRx(int16_t flushtype) {
    return FLUSH_RX == flushtype || FLUSH_ALL == flushtype;
}

/**
 * Protocol a caller speaks. The instance factory maps one of these onto
 * whichever client can carry it, so a caller never names a transport.
 */
enum protocol_scheme : uint8_t {
    PROTO_SCHEME_HTTP,          /** plain http */
    PROTO_SCHEME_HTTPS,         /** http over tls */
    PROTO_SCHEME_MQTT,          /** plain mqtt */
    PROTO_SCHEME_MQTTS,         /** mqtt over tls */
    PROTO_SCHEME_SMTP,          /** plain smtp */
    PROTO_SCHEME_SMTPS,         /** smtp over tls */
    PROTO_SCHEME_CAN,           /** plain can */
    PROTO_SCHEME_CAN_SECURE,    /** can with an authenticated payload */
    PROTO_SCHEME_I2C,           /** plain i2c */
    PROTO_SCHEME_I2C_SECURE,    /** i2c with an authenticated payload */
    PROTO_SCHEME_SPI,           /** plain spi */
    PROTO_SCHEME_SPI_SECURE,    /** spi with an authenticated payload */
    PROTO_SCHEME_MAX
};
typedef enum protocol_scheme protocol_scheme_t;

/**
 * Whether a scheme carries its payload protected, asked here so a scheme added
 * later is answered once rather than at every site that cares.
 */
inline bool IsSecureScheme(protocol_scheme_t scheme) {
    return PROTO_SCHEME_HTTPS == scheme || PROTO_SCHEME_MQTTS == scheme ||
           PROTO_SCHEME_SMTPS == scheme || PROTO_SCHEME_CAN_SECURE == scheme ||
           PROTO_SCHEME_I2C_SECURE == scheme || PROTO_SCHEME_SPI_SECURE == scheme;
}

/**
 * IP address types
 */
enum ip_addr_type : uint8_t {
    IP_ADDR_TYPE_V4 = 4,  /** IPv4 */
    IP_ADDR_TYPE_V6 = 6,  /** IPv6 */
    IP_ADDR_TYPE_ANY = 46 /** IPv4+IPv6 ("dual-stack") */
};

// IPv4 address constants and macros
/** 255.255.255.255 */
#define IP4_ADDRESS_NONE        ((uint32_t)0xffffffffUL)
/** 127.0.0.1 */
#define IP4_ADDRESS_LOOPBACK    ((uint32_t)0x7f000001UL)
/** 0.0.0.0 */
#define IP4_ADDRESS_ANY         ((uint32_t)0x00000000UL)
/** 255.255.255.255 */
#define IP4_ADDRESS_BROADCAST   ((uint32_t)0xffffffffUL)
/** get byte from 32bit ipaddr */
#define IP4_ADDRESS_BYTE(ipaddr, idx) (((const uint8_t *)(&ipaddr))[idx])

/** Check the byte order */
#define IS_BIG_ENDIAN() ({ uint32_t n = 0x11223344; uint8_t *p = (uint8_t *)&n; (*p == 0x11); })

/**
 * @struct ipaddress_t
 * @brief Represents an IP address.
 *
 * Provides constructors and operators for handling IPv4 addresses.
 */
struct ipaddress_t {
    uint8_t ip4[4]; ///< IPv4 address bytes
    ip_addr_type type; ///< IP address type (IPv4/IPv6)

    ipaddress_t() : type(IP_ADDR_TYPE_V4) {
        ip4[0] = 0;
        ip4[1] = 0;
        ip4[2] = 0;
        ip4[3] = 0;
    }

    ipaddress_t(uint32_t _ip4) : type(IP_ADDR_TYPE_V4) {
        ip4[0] = IP4_ADDRESS_BYTE(_ip4, 0);
        ip4[1] = IP4_ADDRESS_BYTE(_ip4, 1);
        ip4[2] = IP4_ADDRESS_BYTE(_ip4, 2);
        ip4[3] = IP4_ADDRESS_BYTE(_ip4, 3);
    }

    ipaddress_t(uint8_t first_octet, uint8_t second_octet, uint8_t third_octet, uint8_t fourth_octet) : type(IP_ADDR_TYPE_V4) {
        ip4[0] = first_octet;
        ip4[1] = second_octet;
        ip4[2] = third_octet;
        ip4[3] = fourth_octet;
    }

    explicit ipaddress_t(const char* str) : type(IP_ADDR_TYPE_V4) {
        ip4[0] = ip4[1] = ip4[2] = ip4[3] = 0;
        if (!str) return;

        uint8_t octets[4] = {0,0,0,0};
        uint8_t oct_i = 0;
        uint32_t cur = 0;
        bool seen_digit = false;
        bool valid = true;
        for (uint16_t k = 0; ; ++k) {
            char c = str[k];
            if (c == '.' || c == 0) {
                if (!seen_digit || cur > 255 || oct_i >= 4) { valid = false; break; }
                octets[oct_i++] = (uint8_t)cur;
                cur = 0;
                seen_digit = false;
                if (c == 0) break;
            } else if (c >= '0' && c <= '9') {
                cur = cur * 10 + (uint32_t)(c - '0');
                seen_digit = true;
            } else {
                valid = false;
                break;
            }
        }
        if (valid && oct_i == 4) {
            ip4[0] = octets[0];
            ip4[1] = octets[1];
            ip4[2] = octets[2];
            ip4[3] = octets[3];
        }
    }

    operator pdiutil::string() const {
        return (pdiutil::to_string(ip4[0]) + "." + pdiutil::to_string(ip4[1]) + "." + pdiutil::to_string(ip4[2]) + "." + pdiutil::to_string(ip4[3]));
    }

    operator uint32_t() const {
        if (IS_BIG_ENDIAN()) {
            return (((uint32_t)ip4[0] << 24) | ((uint32_t)ip4[1] << 16) | ((uint32_t)ip4[2] << 8) | ((uint32_t)ip4[3]));
        } else {
            return (((uint32_t)ip4[3] << 24) | ((uint32_t)ip4[2] << 16) | ((uint32_t)ip4[1] << 8) | ((uint32_t)ip4[0]));
        }
    }

    uint8_t operator[](uint8_t index) const {
        return index < 4 ? ip4[index] : 0;
    }

    bool isSet() const {
        return (((uint32_t)*this) != IP4_ADDRESS_NONE) && (((uint32_t)*this) != IP4_ADDRESS_ANY);
    }
};

/**
 * @struct wifi_station_info_t
 * @brief Represents WiFi station information.
 *
 * Contains the BSSID (MAC address) and IPv4 address of a connected station.
 */
struct wifi_station_info_t {
    uint8_t bssid[6]; ///< MAC address of the access point or connected station
    uint32_t ip4; ///< IPv4 address

    wifi_station_info_t(uint8_t *_bssid, uint32_t _ip4) {
        memcpy(bssid, _bssid, 6);
        ip4 = _ip4;
    }
};

/**
 * @struct device_info_t
 * @brief What a port can report about the hardware the stack is running on.
 */
struct device_info_t {
    pdiutil::string m_model; ///< board or chip the port identifies itself as
    pdiutil::string m_platform_version; ///< version of the platform layer beneath the stack
    pdiutil::string m_restart_reason; ///< why the device last came up
    uint32_t m_cpu_freq_mhz; ///< processor clock in MHz
    uint32_t m_flash_size; ///< program storage in bytes
    uint8_t m_cores; ///< processor cores available

    device_info_t() : m_cpu_freq_mhz(0), m_flash_size(0), m_cores(0) {}
};

enum power_capability : uint16_t {
    POWER_CAP_CPU_FREQ = 0x0001,
    POWER_CAP_STANDBY = 0x0002,
    POWER_CAP_OFF = 0x0004,
    POWER_CAP_OFF_NEEDS_WIRE = 0x0008,
    POWER_CAP_WAKE_TIMER = 0x0010,
    POWER_CAP_WAKE_PIN = 0x0020,
    POWER_CAP_SUPPLY = 0x0040,
    POWER_CAP_PIN_VOLTAGE = 0x0080,
    POWER_CAP_RETAIN = 0x0100
};
typedef enum power_capability power_capability_t;

enum crypto_capability : uint32_t {
    CRYPTO_CAP_AES_CTR = 0x0001
};
typedef enum crypto_capability crypto_capability_t;

enum power_wake_cause : uint8_t {
    POWER_WAKE_UNKNOWN = 0,
    POWER_WAKE_POWER_ON,
    POWER_WAKE_RESET_PIN,
    POWER_WAKE_SOFTWARE,
    POWER_WAKE_TIMER,
    POWER_WAKE_PIN,
    POWER_WAKE_WATCHDOG,
    POWER_WAKE_BROWNOUT,
    POWER_WAKE_EXCEPTION,
    POWER_WAKE_MAX
};
typedef enum power_wake_cause power_wake_cause_t;

#define POWER_WAKE_PIN_NONE 0xFF            /* no pin wakes the device */

struct power_wake_t {
    uint32_t m_timer_ms;
    gpio_id_t m_pin;
    uint8_t m_level;

    power_wake_t() : m_timer_ms(0), m_pin(POWER_WAKE_PIN_NONE), m_level(0) {}
};

/**
 * @struct ping_stats_t
 * @brief Summary of a ping run.
 */
struct ping_stats_t {
    uint16_t m_transmitted; ///< packets sent
    uint16_t m_received;    ///< replies received
    uint32_t m_min_ms;      ///< minimum round-trip time
    uint32_t m_max_ms;      ///< maximum round-trip time
    uint32_t m_avg_ms;      ///< average round-trip time
};

/**
 * @struct ping_pkt_t
 * @brief Per-packet ping result, delivered as each reply/timeout arrives.
 */
struct ping_pkt_t {
    uint16_t m_seqno;   ///< 1-based sequence number
    bool     m_replied; ///< true if a reply was received
    uint32_t m_rtt_ms;  ///< round-trip time (valid when m_replied)
};

/**
 * @struct udp_packet_t
 * @brief One received UDP datagram, handed to the on-packet callback.
 *        m_data points into the receive buffer and is valid only for the
 *        duration of the callback.
 */
struct udp_packet_t {
    const uint8_t *m_data;     ///< payload bytes
    uint16_t       m_len;      ///< payload length
    ipaddress_t    m_src_ip;   ///< sender IP address
    uint16_t       m_src_port; ///< sender UDP port
};

/**
 * @struct mdns_service_t
 * @brief One advertised DNS-SD service (e.g. type "_http", proto "_tcp", 80).
 */
struct mdns_service_t {
    const char *m_type;   ///< service type label, e.g. "_http"
    const char *m_proto;  ///< transport label, e.g. "_tcp"
    uint16_t    m_port;   ///< TCP/UDP port the service listens on
};

/**
 * Upgrade status enums
 */
enum upgrade_status : int8_t {
    UPGRADE_STATUS_FAILED = -1,
    UPGRADE_STATUS_SUCCESS,
    UPGRADE_STATUS_IGNORE, // No update available
    UPGRADE_STATUS_MAX
};
typedef enum upgrade_status upgrade_status_t;

/**
 * @struct task_t
 * @brief Represents a task for the scheduler.
 *
 * Contains task details such as ID, duration, priority, and callback function.
 */

#define MAX_TASK_PRIORITY 99
#define HIGH_TASK_PRIORITY ((MAX_TASK_PRIORITY * 3) / 4)
#define MEDIUM_TASK_PRIORITY (MAX_TASK_PRIORITY / 2)
#define LOW_TASK_PRIORITY 10
#define DEFAULT_TASK_PRIORITY LOW_TASK_PRIORITY

#ifdef ENABLE_CONTEXTUAL_EXECUTION
// forward declaration
class iExecutive;
#endif

enum TaskMode : uint8_t {
    TASK_MODE_INLINE = 0,
#ifdef ENABLE_CONTEXTUAL_EXECUTION
    TASK_MODE_COOPERATIVE,
    TASK_MODE_PREEMPTIVE,
#endif
    TASK_MODE_MAX
};
typedef enum TaskMode task_mode_t;

enum TaskPolicy : uint8_t {
    TASK_POLICY_FIFO = 0, ///< First-In-First-Out
    TASK_POLICY_ROUNDROBIN, ///< Equal time slices
    TASK_POLICY_DEADLINE, ///< Earliest deadline first
    TASK_POLICY_FAIRSHARE ///< Balance across tasks
};
typedef enum TaskPolicy task_policy_t;

enum TaskState : uint8_t {
    TASK_STATE_READY = 0,   ///< Registered, waiting for its next dispatch
    TASK_STATE_RUNNING,     ///< Currently executing on the scheduler
    TASK_STATE_SLEEPING,    ///< Waiting for its next due tick (default idle)
    TASK_STATE_STOPPED,     ///< Suspended (SIGSTOP analogue); skipped by scheduler
    TASK_STATE_ZOMBIE       ///< Callback done, awaiting reap by remove_expired_tasks
};
typedef enum TaskState task_state_t;

enum ServiceState : uint8_t {
    SERVICE_STATE_INACTIVE = 0, ///< Stopped and released whatever it held
    SERVICE_STATE_ACTIVE,       ///< Started and holding whatever it acquired
    SERVICE_STATE_FAILED,       ///< Its own start reported that it did not come up
    SERVICE_STATE_BOOT          ///< Constructed and never started even once
};
typedef enum ServiceState service_state_t;

/**
 * POSIX-style signal numbers delivered to tasks via TaskScheduler::sendSignal.
 * SIG_KILL / SIG_TERM reap the task. SIG_STOP / SIG_CONT suspend and resume it
 * (inline tasks are skipped by the scheduler; preemptive tasks are suspended and
 * resumed at the thread level). SIG_HUP reaps a task whose terminal's session ended.
 */
enum Signal : uint8_t {
    SIG_NONE = 0,
    SIG_HUP  = 1,   ///< hang-up: the session of the task's terminal ended
    SIG_KILL = 9,   ///< uncatchable; reap immediately
    SIG_TERM = 15,  ///< default `kill`; polite reap (invokes handler if set)
    SIG_CONT = 18,  ///< resume a stopped task
    SIG_STOP = 19   ///< suspend a running task
};
typedef enum Signal signal_t;

#ifdef ENABLE_CONTEXTUAL_EXECUTION
struct task_identity_t;
#endif

struct task_t {
    pdiutil::task_id_t m_task_id;               ///< Task ID (-1 = invalid, acts as PID)
    pdiutil::attempts_t m_max_attempts;         ///< Maximum number of attempts (-1 = unlimited, 0 = expired)
    pdiutil::millis_t m_duration;               ///< Task duration in milliseconds
    pdiutil::millis_t m_last_millis;            ///< Last execution timestamp
    CallBackVoidArgFn m_task;                   ///< Task callback function
    pdiutil::task_priority_t m_task_priority;   ///< Task priority (default is 0)
    uint32_t m_task_exec_us;                ///< Last execution duration in µs
    task_mode_t m_task_mode;                    ///< Task mode
    task_policy_t m_task_policy;                ///< Task policy
    const char* m_name;                         ///< Human-readable name (RO ptr; nullptr = anonymous)
    uint8_t m_owner;                            ///< Owning session id (0 = kernel)
    task_state_t m_state;                       ///< Current lifecycle state
    int8_t m_nice;                              ///< POSIX-style nice value (-20..19), folded into priority
    pdiutil::millis_t m_created_ms;             ///< Timestamp of registration
    uint32_t m_run_count;                       ///< Times the callback has fired
    uint64_t m_total_exec_us;                   ///< Cumulative execution time (µs) since registration
    uint64_t m_vruntime;                        ///< Service already taken, charged against the task's weight
    uint32_t m_weight;                          ///< What that charge is divided by, held rather than recomputed every run
    uint8_t m_pending_sig;                      ///< Pending signal number to consume on next tick (SIG_NONE = idle)
    bool m_stoppable;                           ///< false = ignore SIG_STOP / SIG_CONT (e.g. exec'd programs)
    bool m_system;                              ///< true = a service's own work, run with no session current
    CallBackVoidPointerArgFn m_finalizer;       ///< Teardown hook run once when the task is reaped (natural exit or kill), given the task itself
    #ifdef ENABLE_CONTEXTUAL_EXECUTION
    iExecutive* m_task_exec = nullptr;          ///< Task executive
    task_identity_t* m_identity = nullptr;
    #endif

    task_t() { clear(); }
    ~task_t() { clear(); }

    void clear() {
        m_task_id = -1;
        m_max_attempts = 0;
        m_duration = 0;
        m_last_millis = 0;
        m_task = nullptr;
        m_task_priority = 0;
        m_task_exec_us = 0;
        m_task_mode = TASK_MODE_INLINE;
        m_task_policy = TASK_POLICY_FIFO;
        m_name = nullptr;
        m_owner = 0;
        m_state = TASK_STATE_READY;
        m_nice = 0;
        m_created_ms = 0;
        m_run_count = 0;
        m_total_exec_us = 0;
        m_vruntime = 0;
        m_weight = 1;
        m_pending_sig = SIG_NONE;
        m_stoppable = true;
        m_system = false;
        m_finalizer = nullptr;
        // #ifdef ENABLE_CONTEXTUAL_EXECUTION
        // if(m_task_exec != nullptr){
        //     delete m_task_exec;
        // }
        // m_task_exec = nullptr;
        // #endif
    }

    // Copy Constructor
    task_t(const task_t &t) {
        m_task_id = t.m_task_id;
        m_max_attempts = t.m_max_attempts;
        m_duration = t.m_duration;
        m_last_millis = t.m_last_millis;
        m_task = t.m_task;
        m_task_priority = t.m_task_priority;
        m_task_exec_us = t.m_task_exec_us;
        m_task_mode = t.m_task_mode;
        m_task_policy = t.m_task_policy;
        m_name = t.m_name;
        m_owner = t.m_owner;
        m_state = t.m_state;
        m_nice = t.m_nice;
        m_created_ms = t.m_created_ms;
        m_run_count = t.m_run_count;
        m_total_exec_us = t.m_total_exec_us;
        m_vruntime = t.m_vruntime;
        m_weight = t.m_weight;
        m_pending_sig = t.m_pending_sig;
        m_stoppable = t.m_stoppable;
        m_system = t.m_system;
        m_finalizer = t.m_finalizer;
        #ifdef ENABLE_CONTEXTUAL_EXECUTION
        m_task_exec = t.m_task_exec;
        m_identity = t.m_identity;
        #endif
    }

    // Assignment Operator
    task_t& operator=(const task_t &t){

        if (this != &t) {

            m_task_id = t.m_task_id;
            m_max_attempts = t.m_max_attempts;
            m_duration = t.m_duration;
            m_last_millis = t.m_last_millis;
            m_task = t.m_task;
            m_task_priority = t.m_task_priority;
            m_task_exec_us = t.m_task_exec_us;
            m_task_mode = t.m_task_mode;
            m_task_policy = t.m_task_policy;
            m_name = t.m_name;
            m_owner = t.m_owner;
            m_state = t.m_state;
            m_nice = t.m_nice;
            m_created_ms = t.m_created_ms;
            m_run_count = t.m_run_count;
            m_total_exec_us = t.m_total_exec_us;
            m_vruntime = t.m_vruntime;
            m_weight = t.m_weight;
            m_pending_sig = t.m_pending_sig;
            m_stoppable = t.m_stoppable;
            m_system = t.m_system;
            m_finalizer = t.m_finalizer;
            #ifdef ENABLE_CONTEXTUAL_EXECUTION
            m_task_exec = t.m_task_exec;
            m_identity = t.m_identity;
            #endif
        }
        return *this;
    }
};

/**
 * Terminal types
 */
enum terminal_types : uint8_t {
    TERMINAL_TYPE_SERIAL = 0,
    TERMINAL_TYPE_TELNET,
    TERMINAL_TYPE_SSH,
    TERMINAL_TYPE_MAX
};
typedef enum terminal_types terminal_types_t;

/* 
 * enumeration for special terminal input sequences 
 */
enum cmd_term_inseq_t : uint8_t {
    CMD_TERM_INSEQ_NONE = 0,
    CMD_TERM_INSEQ_ENTER,
    CMD_TERM_INSEQ_BACKSPACE_CHAR,
    CMD_TERM_INSEQ_DELETE_CHAR,
    CMD_TERM_INSEQ_DELETE,
    CMD_TERM_INSEQ_CTRL_C,
    CMD_TERM_INSEQ_CTRL_Z,
    CMD_TERM_INSEQ_ESC,
    CMD_TERM_INSEQ_UP_ARROW,
    CMD_TERM_INSEQ_DOWN_ARROW,
    CMD_TERM_INSEQ_RIGHT_ARROW,
    CMD_TERM_INSEQ_LEFT_ARROW,
    CMD_TERM_INSEQ_HOME,
    CMD_TERM_INSEQ_END,
    CMD_TERM_INSEQ_PAGE_UP,
    CMD_TERM_INSEQ_PAGE_DOWN,
    CMD_TERM_INSEQ_TAB,
    CMD_TERM_INSEQ_MAX
};

/*
 * enumeration for what an argument of a command completes to
 */
enum cmd_complete_t : uint8_t {
    CMD_COMPLETE_PATH = 0,
    CMD_COMPLETE_SERVICE,
    CMD_COMPLETE_NONE
};

/* escape sequence start chars */
#define TERMINAL_ESCAPE_SEQ "\033["

/**
 * File info structure & definitions
 */
#define FILE_SEPARATOR "/"
#define FILE_NAME_MAX_SIZE 24

enum file_type_t : uint8_t {
    FILE_TYPE_REG = 0, ///< Regular file
    FILE_TYPE_DIR, ///< Directory
    FILE_TYPE_LINK, ///< Symbolic link
    FILE_TYPE_CHR, ///< Character device
    FILE_TYPE_BLK, ///< Block device
    FILE_TYPE_MAX
};

enum mimetype : uint8_t {
    MIME_TYPE_TEXT_PLAIN,
    MIME_TYPE_TEXT_HTML,
    MIME_TYPE_TEXT_CSS,
    MIME_TYPE_TEXT_JAVASCRIPT,
    MIME_TYPE_TEXT_CSV,
    MIME_TYPE_APPLICATION_JSON,
    MIME_TYPE_APPLICATION_XML,
    MIME_TYPE_APPLICATION_OCTET_STREAM,
    MIME_TYPE_APPLICATION_PDF,
    MIME_TYPE_APPLICATION_ZIP,
    MIME_TYPE_APPLICATION_GZIP,
    MIME_TYPE_APPLICATION_X_WWW_FORM_URLENCODED,
    MIME_TYPE_IMAGE_GIF,
    MIME_TYPE_IMAGE_JPEG,
    MIME_TYPE_IMAGE_PNG,
    MIME_TYPE_MAX
};
typedef enum mimetype mimetype_t;

// Reserved custom-attribute IDs for PDI file metadata. Values 0 and >=
// FILE_ATTR_USER_BASE are free for callers of setFileAttr to define their own.
enum file_attr_id_t : uint8_t {
    FILE_ATTR_CTIME = 1,     ///< uint32_t seconds since Unix epoch (created)
    FILE_ATTR_MTIME = 2,     ///< uint32_t seconds since Unix epoch (modified)
    FILE_ATTR_PERMS = 3,     ///< uint16_t POSIX-style permission bit mask
    FILE_ATTR_UID   = 4,     ///< uint16_t owning user id
    FILE_ATTR_GID   = 5,     ///< uint16_t owning group id
    FILE_ATTR_USER_BASE = 16 ///< first attribute id available to user code
};

// Default POSIX-style permission bits assigned to newly created entries.
#define FILE_PERM_DEFAULT_FILE  0644
#define FILE_PERM_DEFAULT_DIR   0755
#define FILE_PERM_PRIVATE_FILE  0600
#define FILE_OWNER_ROOT_UID     0
#define FILE_OWNER_ROOT_GID     0

// Default per-session umask (POSIX-style). Applied at file/dir creation as
// (default_perms & ~umask).
#define FILE_UMASK_DEFAULT      0022

// Handle returned by iFileSystemInterface::openFile. A value of 0 or above is
// an open file; anything negative is a pdi_err_t. The dispatcher packs the
// mount a handle belongs to into its top byte, leaving the rest for the
// backend's own handle.
typedef int32_t pdi_fhandle_t;

// Reference point for a seek on an open handle.
enum file_seek_t : uint8_t {
    FILE_SEEK_SET = 0, ///< from the start of the file
    FILE_SEEK_CUR,     ///< from the current position
    FILE_SEEK_END      ///< from the end of the file
};

// Access and creation flags accepted by openFile, combined with a bitwise or.
enum file_open_flag_t : uint8_t {
    FILE_OPEN_READ     = 0x01, ///< open for reading
    FILE_OPEN_WRITE    = 0x02, ///< open for writing
    FILE_OPEN_CREATE   = 0x04, ///< create the file when it does not exist
    FILE_OPEN_TRUNCATE = 0x08, ///< discard existing content on open
    FILE_OPEN_APPEND   = 0x10, ///< start at, and write at, the end of the file
    FILE_OPEN_EXCLUSIVE = 0x20 ///< with FILE_OPEN_CREATE, refuse when the path already exists
};

struct file_info_t {
    // Type of the file
    file_type_t m_type;

    // Size of the file, only valid for REG files.
    uint64_t m_size;

    // Name of the file stored as a null-terminated string. must be limited to
    // FILE_NAME_MAX_SIZE+1,
    char *m_name;

    // Seconds since Unix epoch when the entry was created. 0 means unknown
    // (time source was unavailable when the entry was made).
    uint32_t m_ctime;

    // Seconds since Unix epoch of the last content modification. 0 means unknown.
    uint32_t m_mtime;

    // POSIX-style permission bits.
    uint16_t m_perms;

    // Owning user id. 0 means root or unstamped (pre-perms-era file).
    uint16_t m_uid;

    // Owning group id. 0 means root or unstamped.
    uint16_t m_gid;
};

class iFileSystemInterface;

#ifndef VFS_MOUNT_PREFIX_MAX
#define VFS_MOUNT_PREFIX_MAX 15
#endif
#ifndef VFS_MOUNT_NAME_MAX
#define VFS_MOUNT_NAME_MAX 11
#endif

enum vfs_type_t : uint8_t {
    VFS_TYPE_UNKNOWN = 0,
    VFS_TYPE_LITTLEFS,
    VFS_TYPE_SPIFFS,
    VFS_TYPE_SD,
    VFS_TYPE_TMPFS,
    VFS_TYPE_PROCFS,
    VFS_TYPE_SYSFS,
    VFS_TYPE_DEVFS,
    VFS_TYPE_VFAT,
    VFS_TYPE_MAX
};

struct config_kv_t {
    pdiutil::string m_key;
    pdiutil::string m_value;
};

/**
 * One instant, broken down once so that everything reading the clock reads the
 * same one. m_epoch is UTC; every field below it is local time, which is what
 * the shell and the file listings already show.
 */
struct datetime_t {
    datetime_t() : m_valid(false), m_epoch(0), m_year(0), m_month(0), m_day(0),
                   m_hour(0), m_minute(0), m_second(0), m_weekday(0) {}

    bool m_valid;                   ///< whether the clock is trustworthy yet
    pdiutil::epoch_time_t m_epoch;  ///< seconds since the epoch, UTC
    uint16_t m_year;
    uint8_t m_month;                ///< 1-12
    uint8_t m_day;                  ///< 1-31
    uint8_t m_hour;                 ///< 0-23
    uint8_t m_minute;               ///< 0-59
    uint8_t m_second;               ///< 0-59
    uint8_t m_weekday;              ///< 0-6, Sunday 0
};

struct vfs_mount_t {
    vfs_mount_t() : m_backend(nullptr), m_type(VFS_TYPE_UNKNOWN), m_prefix_len(0), m_removable(false) {
        m_prefix[0] = '\0';
        m_name[0] = '\0';
    }

    char m_prefix[VFS_MOUNT_PREFIX_MAX + 1];
    char m_name[VFS_MOUNT_NAME_MAX + 1];
    iFileSystemInterface* m_backend;
    uint8_t m_prefix_len;
    vfs_type_t m_type;
    bool m_removable;
};

struct vfs_dir_t {
    vfs_dir_t() : m_backend(nullptr), m_dir(nullptr), m_next(0), m_listed(0), m_mount(0), m_ended(false) {}

    iFileSystemInterface* m_backend;
    void* m_dir;
    pdiutil::vector<file_info_t> m_items;
    pdiutil::string m_path;
    uint32_t m_next;
    uint32_t m_listed;
    uint8_t m_mount;
    bool m_ended;
};

/**
 * @enum netif_kind_t
 * @brief What sort of link a network interface carries.
 */
enum netif_kind_t : uint8_t {
    NETIF_KIND_UNKNOWN = 0,
    NETIF_KIND_WIFI_STA,
    NETIF_KIND_WIFI_AP,
    NETIF_KIND_ETHERNET,
    NETIF_KIND_PPP,
    NETIF_KIND_LOOPBACK,
    NETIF_KIND_MAX
};

/**
 * @struct netif_info_t
 * @brief What a network interface currently is, as any reader would ask it.
 */
struct netif_info_t {
    netif_info_t() : m_kind(NETIF_KIND_UNKNOWN), m_up(false), m_rssi(0) {
        m_mac[0] = '\0';
    }

    char m_mac[18];
    ipaddress_t m_ip;
    ipaddress_t m_netmask;
    ipaddress_t m_gateway;
    pdiutil::string m_ssid;
    netif_kind_t m_kind;
    bool m_up;
    int32_t m_rssi;
};

/**
 * @struct netif_counters_t
 * @brief Traffic a network interface has carried, when it can count it.
 */
struct netif_counters_t {
    netif_counters_t() : m_rx_bytes(0), m_tx_bytes(0),
                         m_rx_packets(0), m_tx_packets(0),
                         m_rx_errors(0), m_tx_errors(0) {}

    uint64_t m_rx_bytes;
    uint64_t m_tx_bytes;
    uint32_t m_rx_packets;
    uint32_t m_tx_packets;
    uint32_t m_rx_errors;
    uint32_t m_tx_errors;
};

/**
 * @enum net_sock_state_t
 * @brief The state a TCP endpoint is in, named as TCP itself names them.
 */
enum net_sock_state_t : uint8_t {
    NET_SOCK_CLOSED = 0,
    NET_SOCK_LISTEN,
    NET_SOCK_SYN_SENT,
    NET_SOCK_SYN_RCVD,
    NET_SOCK_ESTABLISHED,
    NET_SOCK_FIN_WAIT_1,
    NET_SOCK_FIN_WAIT_2,
    NET_SOCK_CLOSE_WAIT,
    NET_SOCK_CLOSING,
    NET_SOCK_LAST_ACK,
    NET_SOCK_TIME_WAIT,
    NET_SOCK_MAX
};

/**
 * @struct net_socket_t
 * @brief One TCP endpoint, as the stack currently holds it.
 */
struct net_socket_t {
    net_socket_t() : m_localport(0), m_remoteport(0), m_state(NET_SOCK_CLOSED) {}

    ipaddress_t m_localip;
    ipaddress_t m_remoteip;
    uint16_t m_localport;
    uint16_t m_remoteport;
    net_sock_state_t m_state;
};

#ifdef ENABLE_AUTH_SERVICE
struct user_record_t {
    user_record_t() : m_uid(0), m_gid(0) {}

    void clear() {
        m_uid = 0;
        m_gid = 0;
        m_username.clear();
        m_home.clear();
        m_shell.clear();
    }

    uint16_t m_uid;
    uint16_t m_gid;
    pdiutil::string m_username;
    pdiutil::string m_home;
    pdiutil::string m_shell;
};
#endif

class iTerminalInterface;

class SessionStdio;

/**
 * Slots 0, 1 and 2 are stdin, stdout and stderr; the rest are free for a
 * redirect or a pipe to claim.
 */
#ifndef PDI_MAX_FDS
#define PDI_MAX_FDS 6
#endif

#define PDI_FD_STDIN  0
#define PDI_FD_STDOUT 1
#define PDI_FD_STDERR 2

/**
 * A session with no redirect resolves every standard descriptor to its own
 * terminal, so the table is allocated only once something claims a slot and is
 * released again as soon as the last claim goes.
 */
#ifdef ENABLE_CMD_SERVICE
struct fd_table_t {

    fd_table_t() : m_stdio(nullptr), m_owned(0) {
        for (uint8_t i = 0; i < PDI_MAX_FDS; i++) {
            m_fds[i] = nullptr;
        }
    }

    bool isIdle() const {
        for (uint8_t i = 0; i < PDI_MAX_FDS; i++) {
            if (nullptr != m_fds[i]) return false;
        }
        return true;
    }

    iTerminalInterface *m_fds[PDI_MAX_FDS];
    SessionStdio *m_stdio;
    uint8_t m_owned;
};
#endif

/*
 * Common char indicaters
 */
#define LINE_COMMENT_CHAR '#'
#define WILDCARD_CHAR '*'
#define RANGE_SEPARATOR_CHAR '-'
#define STEP_SEPARATOR_CHAR '/'
#define LIST_SEPARATOR_CHAR ','
#define PATH_SEPARATOR_CHAR '/'
#define KEY_VALUE_SEPARATOR_CHAR '='


#ifdef ENABLE_SCRIPT_RUNNER
enum script_block_kind_t : uint8_t {
    SCRIPT_BLOCK_IF = 0,
    SCRIPT_BLOCK_WHILE,
    SCRIPT_BLOCK_FOR
};

struct script_block_t {
    script_block_t() : m_kind(SCRIPT_BLOCK_IF), m_taken(false), m_skipping(false), m_continue(false),
                       m_head(0), m_passes(0) {}

    script_block_kind_t m_kind;
    bool m_taken;
    bool m_skipping;
    bool m_continue;
    int32_t m_head;
    uint32_t m_passes;
};

struct script_frame_t {
    script_frame_t() : m_next(0), m_at(0), m_loop_passes(0) {}

    pdiutil::string m_path;
    int32_t m_next;
    int32_t m_at;
    uint32_t m_loop_passes;
    pdiutil::vector<script_block_t> m_blocks;
    pdiutil::vector<pdiutil::string> m_args;
};
#endif

enum session_state_t : uint8_t {
    SESSION_STATE_FREE = 0,
    SESSION_STATE_PRELOGIN,
    SESSION_STATE_LOGIN_WAIT,
    SESSION_STATE_INTERACTIVE,
    SESSION_STATE_DEAD
};

struct session_t {
    session_t() : m_sid(0), m_state(SESSION_STATE_FREE), m_terminal(nullptr), m_loginAt(0), m_lastActivityAt(0),
                  m_cursor(0), m_lastEol(0)
#ifdef ENABLE_TELNET_SERVICE
                  , m_telnetState(0), m_telnetCommand(0)
#endif
#ifdef ENABLE_STORAGE_SERVICE
                  , m_historyIdx(-1), m_prevHistorySize(0)
                  , m_umask(FILE_UMASK_DEFAULT)
#endif
#ifdef ENABLE_AUTH_SERVICE
                  , m_uid(0), m_gid(0)
#endif
#ifdef ENABLE_CMD_SERVICE
                  , m_fdtable(nullptr), m_lastExit(PDI_OK), m_interrupted(false), m_linecut(false), m_inputPolledAt(0)
#ifdef ENABLE_SCRIPT_RUNNER
                  , m_script_exitonprompt(true)
#endif
#endif
    {}

    virtual ~session_t() {}

    virtual void clear() {
        m_sid = 0;
        m_state = SESSION_STATE_FREE;
        m_terminal = nullptr;
        m_loginAt = 0;
        m_lastActivityAt = 0;
        m_linebuf.clear();
        m_cursor = 0;
        m_lastEol = 0;
#ifdef ENABLE_TELNET_SERVICE
        m_telnetState = 0;
        m_telnetCommand = 0;
#endif
#ifdef ENABLE_STORAGE_SERVICE
        m_historyIdx = -1;
        m_prevHistorySize = 0;
        m_origTypedPrefix.clear();
        m_cwd.clear();
        m_lastCwd.clear();
        m_umask = FILE_UMASK_DEFAULT;
#endif
#ifdef ENABLE_AUTH_SERVICE
        m_isAuthorized = false;
        m_username.clear();
        m_uid = 0;
        m_gid = 0;
#endif
#ifdef ENABLE_CMD_SERVICE
        m_fdtable = nullptr;
        m_lastExit = PDI_OK;
        m_env.clear();
        m_typeahead.clear();
        m_interrupted = false;
        m_linecut = false;
        m_inputPolledAt = 0;
#ifdef ENABLE_SCRIPT_RUNNER
        m_scripts.clear();
        m_script_exitonprompt = true;
#endif
#endif
    }

    uint8_t m_sid;
    session_state_t m_state;
    iTerminalInterface *m_terminal;
    uint32_t m_loginAt;
    uint32_t m_lastActivityAt;

    pdiutil::string m_linebuf;
    uint16_t m_cursor;
    char m_lastEol;
#ifdef ENABLE_TELNET_SERVICE
    uint8_t m_telnetState;
    uint8_t m_telnetCommand;
#endif
#ifdef ENABLE_STORAGE_SERVICE
    int16_t m_historyIdx;
    int16_t m_prevHistorySize;
    pdiutil::string m_origTypedPrefix;
    pdiutil::string m_cwd;
    pdiutil::string m_lastCwd;
    uint16_t m_umask;
#endif
#ifdef ENABLE_AUTH_SERVICE
    bool m_isAuthorized;
    pdiutil::string m_username;
    uint16_t m_uid;
    uint16_t m_gid;
#endif
#ifdef ENABLE_CMD_SERVICE
    fd_table_t *m_fdtable;

    // Result of the last command this session ran to completion, PDI_OK until
    // one has. A command still running leaves it alone.
    pdi_err_t m_lastExit;

    // Variables set in this session, which outrank the base environment file
    // and are gone when the session ends.
    pdiutil::vector<config_kv_t> m_env;

    /** keys read off the terminal while a command looked for ctrl+c, for the shell to read first */
    pdiutil::string m_typeahead;

    /** ctrl+c reached the terminal since the line being run began */
    bool m_interrupted;

    /** a key typed on this line was dropped because the line could not grow */
    bool m_linecut;

    /** when a command last looked at the terminal for ctrl+c */
    uint32_t m_inputPolledAt;

#ifdef ENABLE_SCRIPT_RUNNER
    // Scripts this session has open, innermost last, so one that stops for
    // input is picked up where it left off.
    pdiutil::vector<script_frame_t> m_scripts;
    bool m_script_exitonprompt;
#endif
#endif
};

#ifdef ENABLE_CONTEXTUAL_EXECUTION
struct task_identity_t {
    task_identity_t() : m_session(nullptr), m_terminal(nullptr), m_sid(0), m_loginAt(0), m_uid(0), m_gid(0), m_umask(FILE_UMASK_DEFAULT) {}

    session_t *m_session;
    iTerminalInterface *m_terminal;
    uint8_t m_sid;
    uint32_t m_loginAt;
    uint16_t m_uid;
    uint16_t m_gid;
    uint16_t m_umask;
    pdiutil::string m_cwd;
    pdiutil::string m_lastCwd;
};
#endif

#ifdef ENABLE_PROGRAM_EXEC
class iProgramLoaderInterface;

/**
 * A loaded program as its loader made it runnable.
 */
typedef void *program_t;

/**
 * Who started a program: a task, a login of a session, or the loop itself.
 */
enum program_maker : uint8_t {
    PROGRAM_MAKER_LOOP,
    PROGRAM_MAKER_TASK,
    PROGRAM_MAKER_SESSION
};
typedef enum program_maker program_maker_t;

/**
 * A running program as the process core keeps it: its pid, a copy of its
 * arguments, who started it, and its status once it ended.
 */
struct program_rec_t {
    program_rec_t *m_next;
    pdiutil::task_id_t m_pid;
    program_maker_t m_maker_kind;
    int32_t m_maker_id;
    uint32_t m_maker_key;
    iProgramLoaderInterface *m_loader;
    program_t m_program;
    int m_argc;
    char **m_argv;
    int32_t m_status;
    bool m_done;
    bool m_waited;
    bool m_started;
    jmp_buf m_jump;
};
#endif

#endif
