/****************************** POSIX data types ******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

The layer's own records, kept apart from the framework's types: each caller's
record with its open files, directories, streams and sockets, and the threads,
keys and message queues the layer keeps. Only the layer's own sources use them.

Author          : Suraj I.
created Date    : 12th Dec 2026
******************************************************************************/

#ifndef _POSIX_DATA_TYPES_H_
#define _POSIX_DATA_TYPES_H_

#include "PosixConfig.h"
#include "pdi_dirent.h"
#include "pdi_netdb.h"

#ifdef ENABLE_POSIX_API

struct posix_export_t {
    const char *m_name;
    void *m_addr;
};

class iTerminalInterface;
class iTcpClientInterface;
class iTcpServerInterface;
class iUdpInterface;

struct posix_sock_t {
    posix_sock_t() : m_type(0), m_state(POSIX_SOCK_NEW), m_rdshut(false), m_wrshut(false), m_nodelay(false), m_keepalive(false),
                     m_haspeer(false), m_logged(false), m_error(0), m_port(0), m_peerport(0), m_since(0),
                     m_client(nullptr), m_server(nullptr), m_udp(nullptr) {}

    uint8_t m_type;
    uint8_t m_state;
    bool m_rdshut;
    bool m_wrshut;
    bool m_nodelay;
    bool m_keepalive;
    bool m_haspeer;
    bool m_logged;
    int m_error;
    uint16_t m_port;
    uint16_t m_peerport;
    ipaddress_t m_peer;
    ipaddress_t m_local;
    uint32_t m_since;
    iTcpClientInterface *m_client;
    iTcpServerInterface *m_server;
    iUdpInterface *m_udp;
};

struct posix_ofd_t {
    posix_ofd_t() : m_kind(POSIX_OFD_FILE), m_stdio(0), m_flags(0), m_refs(1), m_handle(-1), m_pos(0), m_sock(nullptr) {}

    uint8_t m_kind;
    uint8_t m_stdio;
    int m_flags;
    uint16_t m_refs;
    pdi_fhandle_t m_handle;
    int64_t m_pos;
    pdiutil::string m_path;
    posix_sock_t *m_sock;
};

struct posix_dir_t {
    posix_dir_t() : m_next(nullptr), m_dir(nullptr) { m_entry.d_type = 0; m_entry.d_name[0] = '\0'; }

    posix_dir_t *m_next;
    void *m_dir;
    pdiutil::string m_path;
    struct pdi_dirent m_entry;
};

struct posix_file_t {
    posix_file_t() : m_next(nullptr), m_fd(-1), m_flags(0), m_eof(false), m_err(false), m_writing(false), m_buf(nullptr), m_len(0), m_pos(0) {}

    posix_file_t *m_next;
    int m_fd;
    int m_flags;
    bool m_eof;
    bool m_err;
    bool m_writing;
    char *m_buf;
    uint16_t m_len;
    uint16_t m_pos;
};

struct posix_ctx_t {
    posix_ctx_t() : m_next(nullptr), m_kind(POSIX_OWNER_NONE), m_sid(0), m_key(0), m_errno(0), m_err(0), m_text(nullptr), m_fds(nullptr), m_dirs(nullptr), m_value(nullptr), m_ident(nullptr), m_files(nullptr), m_process(nullptr), m_keys(nullptr) {}

    posix_ctx_t *m_next;
    uint8_t m_kind;
    uint8_t m_sid;
    uint32_t m_key;
    int m_errno;
    int32_t m_err;
    char *m_text;
    posix_ofd_t **m_fds;
    posix_dir_t *m_dirs;
    char *m_value;
    char *m_ident;
    posix_file_t *m_files;
    posix_ctx_t *m_process;
    void **m_keys;
};

#ifdef ENABLE_CONTEXTUAL_EXECUTION
struct posix_thread_t {
    posix_thread_t() : m_next(nullptr), m_task(-1), m_fn(nullptr), m_arg(nullptr), m_ret(nullptr), m_reaped(false),
                       m_detached(false), m_hassession(false) {}

    posix_thread_t *m_next;
    pdiutil::task_id_t m_task;
    void *(*m_fn)(void *);
    void *m_arg;
    void *m_ret;
    bool m_reaped;
    bool m_detached;
    bool m_hassession;
    jmp_buf m_jump;
};
#endif

struct posix_keys_t {
    void (*m_dtor[PDI_POSIX_KEYS_MAX])(void *);
    bool m_used[PDI_POSIX_KEYS_MAX];
};

#ifdef ENABLE_NETWORK_SERVICE
struct posix_addrinfo_t {
    struct pdi_addrinfo m_info;
    struct pdi_sockaddr_in m_addr;
};
#endif

struct posix_mq_t {
    posix_mq_t() : m_next(nullptr), m_maxmsg(0), m_msgsize(0), m_count(0), m_opens(0), m_unlinked(false), m_seq(0), m_slots(nullptr) { m_name[0] = '\0'; }

    posix_mq_t *m_next;
    char m_name[PDI_POSIX_MQ_NAME_MAX + 2];
    uint16_t m_maxmsg;
    uint16_t m_msgsize;
    uint16_t m_count;
    uint16_t m_opens;
    bool m_unlinked;
    uint32_t m_seq;
    uint8_t *m_slots;
};

struct posix_mqd_t {
    posix_mqd_t() : m_next(nullptr), m_queue(nullptr), m_flags(0), m_owner(nullptr) {}

    posix_mqd_t *m_next;
    posix_mq_t *m_queue;
    int m_flags;
    posix_ctx_t *m_owner;
};

#endif

#endif
