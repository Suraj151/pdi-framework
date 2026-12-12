/*************************** Network Config page *******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 1st June 2019
******************************************************************************/
#ifndef _NETWORK_CONFIG_H_
#define _NETWORK_CONFIG_H_

#include "Common.h"

/**
 * network configurations for device communication
 */

#ifndef HOSTS_FILE_PATH
#define HOSTS_FILE_PATH "/etc/hosts"
#endif

#ifndef HOSTNAME_FILE_PATH
#define HOSTNAME_FILE_PATH "/etc/hostname"
#endif

#ifndef HOSTS_FILE_SEED
#define HOSTS_FILE_SEED "127.0.0.1 localhost\n"
#endif

#ifndef DNS_RESOLVE_TIMEOUT_MS
#define DNS_RESOLVE_TIMEOUT_MS 5000
#endif

// Every link a port can bring up takes a slot in the netif registry. WiFi
// accounts for two of them, station and soft ap.
#ifndef NETIF_MAX_REGISTERED
#define NETIF_MAX_REGISTERED 4
#endif

#ifndef NETIF_NAME_MAX
#define NETIF_NAME_MAX 8
#endif

/* most bytes sendPacket hands a connection in one write */
#ifndef TCP_WRITE_CHUNK_MAX
#define TCP_WRITE_CHUNK_MAX 250
#endif

/* time a connect that does not wait for its handshake still gives its name lookup */
#ifndef TCP_WRITE_DRAIN_TIMEOUT_MS
#define TCP_WRITE_DRAIN_TIMEOUT_MS (MILLISECOND_DURATION_1000/2)   /* longest a write waits for room to send, in milliseconds */
#endif

#ifndef TCP_CONNECT_LOOKUP_WAIT_MS
#define TCP_CONNECT_LOOKUP_WAIT_MS 3000
#endif

/* connections one listener holds until accept() takes them */
#ifndef TCP_SERVER_PENDING_MAX
#define TCP_SERVER_PENDING_MAX 3
#endif

/* bytes kept ahead of each queued datagram: its kept length, its arrived length, the sender's port and address */
#define UDP_QUEUE_HEADER 10

#endif
