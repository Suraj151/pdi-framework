/***************************** POSIX socket tests *****************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Covers the POSIX layer's sockets over the host port's real network: a stream
connection made, used both ways, polled and closed, a non-blocking connect, a
datagram exchange with its queue full and a datagram cut to the reader, name
lookup and address text, poll and select over every descriptor kind, the cap on
sockets, every refusal naming the error a POSIX caller expects, and a caller
whose owner is gone having its sockets closed.

Author          : Suraj I.
created Date    : 8th Dec 2026
******************************************************************************/

#include <interface/pdi.h>
#include <MountedStack.h>
#include <StringTerminal.h>
#include <pditest.h>

#include <posix/pdi_posix.h>
#include <posix/PosixContext.h>
#include <service_provider/session/SessionManager.h>
#include <service_provider/network/NameResolver.h>

#include <string.h>
#include <string>
#include <unistd.h>

#if defined(ENABLE_POSIX_API) && defined(ENABLE_NETWORK_SERVICE) && defined(ENABLE_CMD_SERVICE) && defined(ENABLE_STORAGE_SERVICE)

using pditest::mountedVfs;

namespace
{
    /**
     * @brief Closes every descriptor a test left and detaches every terminal.
     */
    struct Scope
    {
        Scope() { reset(); }
        ~Scope() { reset(); }

        static void reset()
        {
            SessionManager::setCurrent(nullptr);
            for (int fd = POSIX_STDIO_FDS; fd < POSIX_STDIO_FDS + PDI_POSIX_MAX_FDS; fd++)
            {
                pdi_close(fd);
            }
            for (uint8_t i = 0; i < SessionManager::maxSessions(); i++)
            {
                session_t *s = SessionManager::getByIndex(i);
                if (nullptr != s && SESSION_STATE_FREE != s->m_state)
                {
                    SessionManager::detach(s->m_terminal);
                }
            }
            SessionManager::setCurrent(nullptr);
        }
    };

    /**
     * @brief A port this test process alone uses, offset by which.
     */
    uint16_t testPort(uint16_t which)
    {
        return (uint16_t)(40000 + ((getpid() % 2000) * 10) + which);
    }

    /**
     * @brief A loopback address on a port.
     */
    struct pdi_sockaddr_in loopback(uint16_t port)
    {
        struct pdi_sockaddr_in in;
        memset(&in, 0, sizeof(in));
        in.sin_family = PDI_AF_INET;
        in.sin_port = pdi_htons(port);
        in.sin_addr.s_addr = pdi_htonl(PDI_INADDR_LOOPBACK);
        return in;
    }

    /**
     * @brief Calls fn until it answers something other than -1 with EAGAIN,
     *        letting the host port deliver datagrams between tries.
     */
    template <typename Fn>
    int retry(Fn fn, uint32_t ms = 2000)
    {
        uint32_t start = __i_dvc_ctrl.millis_now();
        int got = -1;
        while ((__i_dvc_ctrl.millis_now() - start) < ms)
        {
            got = fn();
            if (!(got < 0 && EAGAIN == pdi_errno))
            {
                return got;
            }
            __i_dvc_ctrl.handleEvents();
            usleep(1000);
        }
        return got;
    }

    /**
     * @brief A listener on a port and a client connected to it, with the
     *        server end accepted.
     */
    bool connectedPair(uint16_t port, int &listener, int &client, int &server)
    {
        listener = pdi_socket(PDI_AF_INET, PDI_SOCK_STREAM, 0);
        struct pdi_sockaddr_in at = loopback(port);
        if (listener < 0 || 0 != pdi_bind(listener, (struct pdi_sockaddr *)&at, sizeof(at)) || 0 != pdi_listen(listener, 2))
        {
            return false;
        }
        client = pdi_socket(PDI_AF_INET, PDI_SOCK_STREAM, 0);
        if (client < 0 || 0 != pdi_connect(client, (struct pdi_sockaddr *)&at, sizeof(at)))
        {
            return false;
        }
        server = retry([&]() { return pdi_accept(listener, nullptr, nullptr); });
        return server >= 0;
    }
}

TEST(posix_socket, a_stream_connection_carries_bytes_both_ways_and_reports_its_close)
{
    mountedVfs();
    Scope scope;
    int listener = -1, client = -1, server = -1;
    ASSERT_TRUE(connectedPair(testPort(1), listener, client, server));
    ASSERT_EQ(pdi_close(listener), 0);

    ASSERT_EQ(pdi_send(client, "ping", 4, 0), 4);
    char buf[16];
    memset(buf, 0, sizeof(buf));
    ASSERT_EQ(retry([&]() { return (int)pdi_recv(server, buf, sizeof(buf), 0); }), 4);
    ASSERT_EQ(0, memcmp(buf, "ping", 4));
    ASSERT_EQ(pdi_write(server, "pong!", 5), 5);
    ASSERT_EQ(retry([&]() { return (int)pdi_read(client, buf, sizeof(buf)); }), 5);
    ASSERT_EQ(0, memcmp(buf, "pong!", 5));

    ASSERT_EQ(pdi_recv(client, buf, sizeof(buf), 0), -1);
    ASSERT_EQ(pdi_errno, EAGAIN);

    struct pdi_sockaddr_in peer;
    pdi_socklen_t len = sizeof(peer);
    ASSERT_EQ(pdi_getpeername(client, (struct pdi_sockaddr *)&peer, &len), 0);
    ASSERT_EQ(pdi_ntohs(peer.sin_port), testPort(1));
    ASSERT_EQ(pdi_ntohl(peer.sin_addr.s_addr), PDI_INADDR_LOOPBACK);
    struct pdi_sockaddr_in mine;
    len = sizeof(mine);
    ASSERT_EQ(pdi_getsockname(client, (struct pdi_sockaddr *)&mine, &len), 0);
    ASSERT_TRUE(pdi_ntohs(mine.sin_port) > 0);

    struct pdi_pollfd watch[2];
    watch[0].fd = client;
    watch[0].events = PDI_POLLIN | PDI_POLLOUT;
    watch[1].fd = server;
    watch[1].events = PDI_POLLIN;
    ASSERT_EQ(pdi_poll(watch, 2, 100), 1);
    ASSERT_EQ(watch[0].revents, PDI_POLLOUT);
    ASSERT_EQ(watch[1].revents, 0);

    struct pdi_stat st;
    ASSERT_EQ(pdi_fstat(client, &st), 0);
    ASSERT_EQ(st.st_mode & PDI_S_IFMT, (uint32_t)PDI_S_IFSOCK);
    ASSERT_EQ(pdi_lseek(client, 0, SEEK_SET), (pdi_off_t)-1);
    ASSERT_EQ(pdi_errno, ESPIPE);

    ASSERT_EQ(pdi_close(client), 0);
    uint32_t start = __i_dvc_ctrl.millis_now();
    int closed = -1;
    while ((__i_dvc_ctrl.millis_now() - start) < 2000 && closed != 0)
    {
        closed = (int)pdi_recv(server, buf, sizeof(buf), 0);
        usleep(1000);
    }
    ASSERT_EQ(closed, 0);
    watch[0].fd = server;
    watch[0].events = PDI_POLLIN;
    ASSERT_EQ(pdi_poll(watch, 1, 0), 1);
    ASSERT_TRUE(0 != (watch[0].revents & PDI_POLLIN));
    start = __i_dvc_ctrl.millis_now();
    int sent = 0;
    while ((__i_dvc_ctrl.millis_now() - start) < 2000 && (sent >= 0 || EAGAIN == pdi_errno))
    {
        sent = (int)pdi_send(server, "x", 1, PDI_MSG_DONTWAIT);
        usleep(1000);
    }
    ASSERT_EQ(sent, -1);
    ASSERT_EQ(pdi_errno, EPIPE);
    ASSERT_EQ(pdi_poll(watch, 1, 0), 1);
    ASSERT_TRUE(0 != (watch[0].revents & PDI_POLLHUP));
    ASSERT_EQ(pdi_close(server), 0);
}

TEST(posix_socket, a_client_that_shuts_its_write_side_still_reads_the_reply)
{
    mountedVfs();
    Scope scope;
    int listener = -1, client = -1, server = -1;
    ASSERT_TRUE(connectedPair(testPort(9), listener, client, server));
    ASSERT_EQ(pdi_close(listener), 0);

    ASSERT_EQ(pdi_send(client, "req", 3, 0), 3);
    ASSERT_EQ(pdi_shutdown(client, PDI_SHUT_WR), 0);

    char buf[16];
    memset(buf, 0, sizeof(buf));
    ASSERT_EQ(retry([&]() { return (int)pdi_recv(server, buf, sizeof(buf), 0); }), 3);
    ASSERT_EQ(0, memcmp(buf, "req", 3));
    uint32_t start = __i_dvc_ctrl.millis_now();
    int ended = -1;
    while ((__i_dvc_ctrl.millis_now() - start) < 2000 && ended != 0)
    {
        ended = (int)pdi_recv(server, buf, sizeof(buf), 0);
        usleep(1000);
    }
    ASSERT_EQ(ended, 0);

    ASSERT_EQ(pdi_write(server, "ans", 3), 3);
    memset(buf, 0, sizeof(buf));
    ASSERT_EQ(retry([&]() { return (int)pdi_read(client, buf, sizeof(buf)); }), 3);
    ASSERT_EQ(0, memcmp(buf, "ans", 3));

    ASSERT_EQ(pdi_close(client), 0);
    ASSERT_EQ(pdi_close(server), 0);
}

TEST(posix_socket, a_send_after_the_write_side_is_shut_is_a_broken_pipe)
{
    mountedVfs();
    Scope scope;
    int listener = -1, client = -1, server = -1;
    ASSERT_TRUE(connectedPair(testPort(9), listener, client, server));
    ASSERT_EQ(pdi_close(listener), 0);

    ASSERT_EQ(pdi_shutdown(client, PDI_SHUT_WR), 0);
    ASSERT_EQ((int)pdi_send(client, "late", 4, PDI_MSG_DONTWAIT), -1);
    ASSERT_EQ(pdi_errno, EPIPE);

    struct pdi_pollfd pfd;
    pfd.fd = server;
    pfd.events = PDI_POLLIN | PDI_POLLOUT;
    pfd.revents = 0;
    ASSERT_EQ(retry([&]() { int n = pdi_poll(&pfd, 1, 0); return (1 == n && (pfd.revents & PDI_POLLIN)) ? 1 : (pdi_errno = EAGAIN, -1); }), 1);
    ASSERT_EQ((int)(pfd.revents & PDI_POLLHUP), 0);
    ASSERT_EQ((int)(pfd.revents & PDI_POLLOUT), (int)PDI_POLLOUT);

    ASSERT_EQ(pdi_close(client), 0);
    ASSERT_EQ(pdi_close(server), 0);
}

TEST(posix_socket, a_non_blocking_connect_is_in_progress_then_connected_and_a_refused_one_fails)
{
    mountedVfs();
    Scope scope;
    int listener = pdi_socket(PDI_AF_INET, PDI_SOCK_STREAM, 0);
    struct pdi_sockaddr_in at = loopback(testPort(2));
    ASSERT_EQ(pdi_bind(listener, (struct pdi_sockaddr *)&at, sizeof(at)), 0);
    ASSERT_EQ(pdi_listen(listener, 1), 0);

    int client = pdi_socket(PDI_AF_INET, PDI_SOCK_STREAM, 0);
    ASSERT_EQ(pdi_fcntl(client, F_SETFL, O_NONBLOCK), 0);
    ASSERT_TRUE(0 != (pdi_fcntl(client, F_GETFL) & O_NONBLOCK));
    int rc = pdi_connect(client, (struct pdi_sockaddr *)&at, sizeof(at));
    ASSERT_TRUE(0 == rc || (-1 == rc && EINPROGRESS == pdi_errno));
    struct pdi_pollfd w;
    w.fd = client;
    w.events = PDI_POLLOUT;
    uint32_t start = __i_dvc_ctrl.millis_now();
    while ((__i_dvc_ctrl.millis_now() - start) < 2000 && 0 == pdi_poll(&w, 1, 0))
    {
        usleep(1000);
    }
    ASSERT_EQ(w.revents, PDI_POLLOUT);
    int err = -1;
    pdi_socklen_t len = sizeof(err);
    ASSERT_EQ(pdi_getsockopt(client, PDI_SOL_SOCKET, PDI_SO_ERROR, &err, &len), 0);
    ASSERT_EQ(err, 0);
    ASSERT_EQ(pdi_connect(client, (struct pdi_sockaddr *)&at, sizeof(at)), -1);
    ASSERT_EQ(pdi_errno, EISCONN);
    ASSERT_EQ(pdi_close(client), 0);
    ASSERT_EQ(pdi_close(listener), 0);

    int refused = pdi_socket(PDI_AF_INET, PDI_SOCK_STREAM, 0);
    struct pdi_sockaddr_in nobody = loopback(testPort(3));
    ASSERT_EQ(pdi_connect(refused, (struct pdi_sockaddr *)&nobody, sizeof(nobody)), -1);
    ASSERT_EQ(pdi_errno, ECONNREFUSED);
    ASSERT_EQ(pdi_close(refused), 0);
}

TEST(posix_socket, datagrams_are_exchanged_cut_to_the_reader_and_counted_when_the_queue_is_full)
{
    mountedVfs();
    Scope scope;
    int a = pdi_socket(PDI_AF_INET, PDI_SOCK_DGRAM, 0);
    int b = pdi_socket(PDI_AF_INET, PDI_SOCK_DGRAM, PDI_IPPROTO_UDP);
    struct pdi_sockaddr_in ata = loopback(testPort(4));
    struct pdi_sockaddr_in atb = loopback(testPort(5));
    ASSERT_EQ(pdi_bind(a, (struct pdi_sockaddr *)&ata, sizeof(ata)), 0);
    ASSERT_EQ(pdi_bind(b, (struct pdi_sockaddr *)&atb, sizeof(atb)), 0);

    char buf[32];
    ASSERT_EQ(pdi_recvfrom(a, buf, sizeof(buf), 0, nullptr, nullptr), -1);
    ASSERT_EQ(pdi_errno, EAGAIN);
    ASSERT_EQ(pdi_sendto(b, "hello", 5, 0, (struct pdi_sockaddr *)&ata, sizeof(ata)), 5);
    struct pdi_sockaddr_in from;
    pdi_socklen_t fromlen = sizeof(from);
    memset(buf, 0, sizeof(buf));
    ASSERT_EQ(retry([&]() { return (int)pdi_recvfrom(a, buf, sizeof(buf), 0, (struct pdi_sockaddr *)&from, &fromlen); }), 5);
    ASSERT_EQ(0, memcmp(buf, "hello", 5));
    ASSERT_EQ(pdi_ntohs(from.sin_port), testPort(5));

    ASSERT_EQ(pdi_sendto(b, "0123456789", 10, 0, (struct pdi_sockaddr *)&ata, sizeof(ata)), 10);
    ASSERT_EQ(retry([&]() { return (int)pdi_recv(a, buf, 4, 0); }), 4);
    ASSERT_EQ(0, memcmp(buf, "0123", 4));
    ASSERT_EQ(pdi_recv(a, buf, sizeof(buf), 0), -1);
    ASSERT_EQ(pdi_errno, EAGAIN);

    ASSERT_EQ(pdi_send(b, "x", 1, 0), -1);
    ASSERT_EQ(pdi_errno, EDESTADDRREQ);
    ASSERT_EQ(pdi_connect(b, (struct pdi_sockaddr *)&ata, sizeof(ata)), 0);
    ASSERT_EQ(pdi_send(b, "peer", 4, 0), 4);
    ASSERT_EQ(retry([&]() { return (int)pdi_recv(a, buf, sizeof(buf), 0); }), 4);

    int small = 64;
    ASSERT_EQ(pdi_setsockopt(a, PDI_SOL_SOCKET, PDI_SO_RCVBUF, &small, sizeof(small)), 0);
    for (int i = 0; i < 6; i++)
    {
        ASSERT_EQ(pdi_send(b, "twenty bytes of data", 20, 0), 20);
    }
    uint32_t start = __i_dvc_ctrl.millis_now();
    while ((__i_dvc_ctrl.millis_now() - start) < 300)
    {
        __i_dvc_ctrl.handleEvents();
        usleep(1000);
    }
    int kept = 0;
    while (pdi_recv(a, buf, sizeof(buf), 0) > 0)
    {
        kept++;
    }
    posix_ofd_t *ofd = nullptr;
    posix_sock_t *sock = posixSocketOf(a, ofd);
    ASSERT_EQ(kept, 2);
    ASSERT_EQ(sock->m_udp->droppedCount(), (uint32_t)4);
    int got = 0;
    pdi_socklen_t optlen = sizeof(got);
    ASSERT_EQ(pdi_getsockopt(a, PDI_SOL_SOCKET, PDI_SO_RCVBUF, &got, &optlen), 0);
    ASSERT_EQ(got, 64);

    struct pdi_pollfd w;
    w.fd = a;
    w.events = PDI_POLLIN | PDI_POLLOUT;
    ASSERT_EQ(pdi_poll(&w, 1, 0), 1);
    ASSERT_EQ(w.revents, PDI_POLLOUT);
    ASSERT_EQ(pdi_close(a), 0);
    ASSERT_EQ(pdi_close(b), 0);
}

TEST(posix_socket, every_refusal_names_the_error_a_posix_caller_expects)
{
    mountedVfs();
    Scope scope;
    char buf[4];
    ASSERT_EQ(pdi_socket(99, PDI_SOCK_STREAM, 0), -1);
    ASSERT_EQ(pdi_errno, EAFNOSUPPORT);
    ASSERT_EQ(pdi_socket(PDI_AF_INET, 9, 0), -1);
    ASSERT_EQ(pdi_errno, EPROTOTYPE);
    ASSERT_EQ(pdi_socket(PDI_AF_INET, PDI_SOCK_STREAM, PDI_IPPROTO_UDP), -1);
    ASSERT_EQ(pdi_errno, EPROTONOSUPPORT);

    int s = pdi_socket(PDI_AF_INET, PDI_SOCK_STREAM, 0);
    ASSERT_EQ(pdi_send(s, "x", 1, 0), -1);
    ASSERT_EQ(pdi_errno, ENOTCONN);
    ASSERT_EQ(pdi_recv(s, buf, sizeof(buf), 0), -1);
    ASSERT_EQ(pdi_errno, ENOTCONN);
    ASSERT_EQ(pdi_listen(s, 1), -1);
    ASSERT_EQ(pdi_errno, EINVAL);
    ASSERT_EQ(pdi_accept(s, nullptr, nullptr), -1);
    ASSERT_EQ(pdi_errno, EINVAL);
    ASSERT_EQ(pdi_shutdown(s, PDI_SHUT_RDWR), -1);
    ASSERT_EQ(pdi_errno, ENOTCONN);
    ASSERT_EQ(pdi_send(s, "x", 1, 0x1), -1);
    ASSERT_EQ(pdi_errno, EOPNOTSUPP);
    int one = 1;
    ASSERT_EQ(pdi_setsockopt(s, PDI_SOL_SOCKET, 0x7777, &one, sizeof(one)), -1);
    ASSERT_EQ(pdi_errno, ENOPROTOOPT);
    ASSERT_EQ(pdi_setsockopt(s, PDI_SOL_SOCKET, PDI_SO_KEEPALIVE, &one, 1), -1);
    ASSERT_EQ(pdi_errno, EINVAL);
    ASSERT_EQ(pdi_setsockopt(s, PDI_IPPROTO_TCP, PDI_TCP_NODELAY, &one, sizeof(one)), 0);
    struct pdi_sockaddr_in at = loopback(testPort(6));
    ASSERT_EQ(pdi_bind(s, (struct pdi_sockaddr *)&at, 4), -1);
    ASSERT_EQ(pdi_errno, EINVAL);
    struct pdi_sockaddr_in other = at;
    other.sin_family = 10;
    ASSERT_EQ(pdi_bind(s, (struct pdi_sockaddr *)&other, sizeof(other)), -1);
    ASSERT_EQ(pdi_errno, EAFNOSUPPORT);
    ASSERT_EQ(pdi_bind(s, (struct pdi_sockaddr *)&at, sizeof(at)), 0);
    ASSERT_EQ(pdi_bind(s, (struct pdi_sockaddr *)&at, sizeof(at)), -1);
    ASSERT_EQ(pdi_errno, EINVAL);
    ASSERT_EQ(pdi_listen(s, 1), 0);
    ASSERT_EQ(pdi_accept(s, nullptr, nullptr), -1);
    ASSERT_EQ(pdi_errno, EAGAIN);

    int taken = pdi_socket(PDI_AF_INET, PDI_SOCK_STREAM, 0);
    ASSERT_EQ(pdi_bind(taken, (struct pdi_sockaddr *)&at, sizeof(at)), 0);
    ASSERT_EQ(pdi_listen(taken, 1), -1);
    ASSERT_EQ(pdi_errno, EADDRINUSE);

    int extra[PDI_POSIX_MAX_SOCKETS];
    int made = 0;
    while (made < PDI_POSIX_MAX_SOCKETS && (extra[made] = pdi_socket(PDI_AF_INET, PDI_SOCK_DGRAM, 0)) >= 0)
    {
        made++;
    }
    ASSERT_EQ(pdi_errno, ENFILE);
    ASSERT_EQ(made, PDI_POSIX_MAX_SOCKETS - 2);
    for (int i = 0; i < made; i++)
    {
        pdi_close(extra[i]);
    }
    pdi_close(taken);

    int d = pdi_socket(PDI_AF_INET, PDI_SOCK_DGRAM, 0);
    ASSERT_EQ(pdi_listen(d, 1), -1);
    ASSERT_EQ(pdi_errno, EOPNOTSUPP);
    std::string big(POSIX_UDP_MAX + 1, 'b');
    ASSERT_EQ(pdi_sendto(d, big.data(), big.size(), 0, (struct pdi_sockaddr *)&at, sizeof(at)), -1);
    ASSERT_EQ(pdi_errno, EMSGSIZE);
    pdi_close(d);
    pdi_close(s);

    int f = pdi_open("/px_sock_file.txt", O_CREAT | O_RDWR);
    ASSERT_EQ(pdi_send(f, "x", 1, 0), -1);
    ASSERT_EQ(pdi_errno, ENOTSOCK);
    ASSERT_EQ(pdi_listen(1, 1), -1);
    ASSERT_EQ(pdi_errno, ENOTSOCK);
    ASSERT_EQ(pdi_recv(42, buf, sizeof(buf), 0), -1);
    ASSERT_EQ(pdi_errno, EBADF);
    pdi_close(f);
    pdi_unlink("/px_sock_file.txt");
}

TEST(posix_socket, a_host_and_port_become_socket_addresses_and_addresses_read_and_write_as_text)
{
    mountedVfs();
    Scope scope;
    struct pdi_addrinfo *res = nullptr;
    ASSERT_EQ(pdi_getaddrinfo("127.0.0.1", "8080", nullptr, &res), 0);
    ASSERT_TRUE(nullptr != res && nullptr != res->ai_next && nullptr == res->ai_next->ai_next);
    ASSERT_EQ(res->ai_socktype, PDI_SOCK_STREAM);
    ASSERT_EQ(res->ai_next->ai_socktype, PDI_SOCK_DGRAM);
    struct pdi_sockaddr_in *in = (struct pdi_sockaddr_in *)res->ai_addr;
    ASSERT_EQ(pdi_ntohs(in->sin_port), 8080);
    ASSERT_EQ(pdi_ntohl(in->sin_addr.s_addr), PDI_INADDR_LOOPBACK);
    pdi_freeaddrinfo(res);

    struct pdi_addrinfo hints;
    memset(&hints, 0, sizeof(hints));
    hints.ai_socktype = PDI_SOCK_STREAM;
    hints.ai_flags = PDI_AI_PASSIVE | PDI_AI_CANONNAME;
    ASSERT_EQ(pdi_getaddrinfo(nullptr, "80", &hints, &res), 0);
    ASSERT_EQ(((struct pdi_sockaddr_in *)res->ai_addr)->sin_addr.s_addr, PDI_INADDR_ANY);
    ASSERT_TRUE(nullptr == res->ai_next);
    pdi_freeaddrinfo(res);
    hints.ai_flags = PDI_AI_CANONNAME;
    ASSERT_EQ(pdi_getaddrinfo("10.1.2.3", nullptr, &hints, &res), 0);
    ASSERT_STREQ(res->ai_canonname, "10.1.2.3");
    pdi_freeaddrinfo(res);

    NameResolver::ensureHostsFile();
    hints.ai_flags = 0;
    ASSERT_EQ(pdi_getaddrinfo("localhost", "1", &hints, &res), 0);
    ASSERT_EQ(pdi_ntohl(((struct pdi_sockaddr_in *)res->ai_addr)->sin_addr.s_addr), PDI_INADDR_LOOPBACK);
    pdi_freeaddrinfo(res);

    hints.ai_flags = PDI_AI_NUMERICHOST;
    ASSERT_EQ(pdi_getaddrinfo("localhost", "1", &hints, &res), PDI_EAI_NONAME);
    ASSERT_TRUE(nullptr == res);
    ASSERT_EQ(pdi_getaddrinfo("127.0.0.1", "http", nullptr, &res), PDI_EAI_SERVICE);
    ASSERT_EQ(pdi_getaddrinfo("127.0.0.1", "70000", nullptr, &res), PDI_EAI_SERVICE);
    ASSERT_EQ(pdi_getaddrinfo(nullptr, nullptr, nullptr, &res), PDI_EAI_NONAME);
    hints.ai_flags = 0;
    hints.ai_family = 10;
    ASSERT_EQ(pdi_getaddrinfo("127.0.0.1", "1", &hints, &res), PDI_EAI_FAMILY);
    hints.ai_family = 0;
    hints.ai_socktype = 5;
    ASSERT_EQ(pdi_getaddrinfo("127.0.0.1", "1", &hints, &res), PDI_EAI_SOCKTYPE);
    hints.ai_socktype = 0;
    hints.ai_flags = 0x8000;
    ASSERT_EQ(pdi_getaddrinfo("127.0.0.1", "1", &hints, &res), PDI_EAI_BADFLAGS);
    ASSERT_STREQ(pdi_gai_strerror(PDI_EAI_SERVICE), POSIX_TEXT_EAI_SERVICE);
    ASSERT_STREQ(pdi_gai_strerror(0), POSIX_TEXT_EAI_OK);

    uint8_t ip[4];
    ASSERT_EQ(pdi_inet_pton(PDI_AF_INET, "192.168.1.200", ip), 1);
    ASSERT_TRUE(192 == ip[0] && 168 == ip[1] && 1 == ip[2] && 200 == ip[3]);
    ASSERT_EQ(pdi_inet_pton(PDI_AF_INET, "0.0.0.0", ip), 1);
    ASSERT_EQ(pdi_inet_pton(PDI_AF_INET, "255.255.255.255", ip), 1);
    ASSERT_EQ(ip[3], 255);
    const char *bad[] = { "1.2.3", "256.1.1.1", "1.2.3.4.5", "a.b.c.d", "", "1.2.3.4 ", "1..2.3", "0001.2.3.4", "1.2.3.4294967297" };
    for (uint32_t i = 0; i < sizeof(bad) / sizeof(bad[0]); i++)
    {
        ASSERT_EQ(pdi_inet_pton(PDI_AF_INET, bad[i], ip), 0);
    }
    ASSERT_EQ(pdi_inet_pton(10, "1.2.3.4", ip), -1);
    ASSERT_EQ(pdi_errno, EAFNOSUPPORT);

    uint8_t addr[4] = { 10, 0, 255, 7 };
    char text[PDI_INET_ADDRSTRLEN];
    ASSERT_STREQ(pdi_inet_ntop(PDI_AF_INET, addr, text, sizeof(text)), "10.0.255.7");
    char tiny[10];
    ASSERT_TRUE(nullptr == pdi_inet_ntop(PDI_AF_INET, addr, tiny, sizeof(tiny)));
    ASSERT_EQ(pdi_errno, ENOSPC);
    ASSERT_EQ(pdi_htons(0x1234), (uint16_t)0x3412);
    ASSERT_EQ(pdi_htonl(0x11223344u), 0x44332211u);
    ASSERT_EQ(pdi_ntohl(pdi_htonl(0xA0B0C0D0u)), 0xA0B0C0D0u);
}

TEST(posix_socket, poll_and_select_mark_every_descriptor_kind_for_what_it_is_ready)
{
    mountedVfs();
    Scope scope;
    int f = pdi_open("/px_poll.txt", O_CREAT | O_RDWR);
    struct pdi_pollfd w[4];
    w[0].fd = f;
    w[0].events = PDI_POLLIN | PDI_POLLOUT;
    w[1].fd = 1;
    w[1].events = PDI_POLLOUT;
    w[2].fd = 55;
    w[2].events = PDI_POLLIN;
    w[3].fd = -1;
    w[3].events = PDI_POLLIN;
    ASSERT_EQ(pdi_poll(w, 4, 50), 3);
    ASSERT_EQ(w[0].revents, PDI_POLLIN | PDI_POLLOUT);
    ASSERT_EQ(w[1].revents, PDI_POLLNVAL);
    ASSERT_EQ(w[2].revents, PDI_POLLNVAL);
    ASSERT_EQ(w[3].revents, 0);
    ASSERT_EQ(pdi_poll(nullptr, 1, 0), -1);
    ASSERT_EQ(pdi_errno, EINVAL);
    ASSERT_EQ(pdi_poll(nullptr, 0, 0), 0);

    pditest::StringTerminal term;
    session_t *s = SessionManager::attach(&term);
    s->m_loginAt = 7070;
    SessionManager::setCurrent(s);
    w[0].fd = 0;
    w[0].events = PDI_POLLIN;
    w[1].fd = 1;
    w[1].events = PDI_POLLOUT;
    ASSERT_EQ(pdi_poll(w, 2, 0), 1);
    ASSERT_EQ(w[0].revents, 0);
    term.feed("k");
    ASSERT_EQ(pdi_poll(w, 2, 0), 2);
    ASSERT_EQ(w[0].revents, PDI_POLLIN);

    struct pdi_fd_set rd, wr;
    PDI_FD_ZERO(&rd);
    PDI_FD_ZERO(&wr);
    PDI_FD_SET(0, &rd);
    PDI_FD_SET(1, &wr);
    ASSERT_EQ(pdi_select(2, &rd, &wr, nullptr, nullptr), 2);
    ASSERT_TRUE(PDI_FD_ISSET(0, &rd) && PDI_FD_ISSET(1, &wr));
    SessionManager::setCurrent(nullptr);

    PDI_FD_ZERO(&rd);
    PDI_FD_SET(f, &rd);
    ASSERT_EQ(pdi_select(f + 1, &rd, nullptr, nullptr, nullptr), 1);
    PDI_FD_SET(f + 1, &rd);
    ASSERT_EQ(pdi_select(f + 2, &rd, nullptr, nullptr, nullptr), -1);
    ASSERT_EQ(pdi_errno, EBADF);
    ASSERT_EQ(pdi_select(PDI_FD_SETSIZE + 1, &rd, nullptr, nullptr, nullptr), -1);
    ASSERT_EQ(pdi_errno, EINVAL);

    int listener = -1, client = -1, server = -1;
    pdi_close(f);
    ASSERT_TRUE(connectedPair(testPort(7), listener, client, server));
    ASSERT_EQ(pdi_close(server), 0);
    ASSERT_EQ(pdi_connect(client, nullptr, 0), -1);
    struct pdi_sockaddr_in at = loopback(testPort(7));
    ASSERT_EQ(pdi_connect(client, (struct pdi_sockaddr *)&at, sizeof(at)), -1);
    ASSERT_EQ(pdi_errno, EISCONN);
    w[0].fd = listener;
    w[0].events = PDI_POLLIN;
    ASSERT_EQ(pdi_poll(w, 1, 0), 0);
    pdi_unlink("/px_poll.txt");
}

TEST(posix_socket, a_connection_arriving_past_the_cap_is_refused_and_closed_not_left_waiting)
{
    mountedVfs();
    Scope scope;
    int listener = -1, client = -1, server = -1;
    ASSERT_TRUE(connectedPair(testPort(9), listener, client, server));
    int extra[PDI_POSIX_MAX_SOCKETS];
    int made = 0;
    while (made < PDI_POSIX_MAX_SOCKETS && (extra[made] = pdi_socket(PDI_AF_INET, PDI_SOCK_DGRAM, 0)) >= 0)
    {
        made++;
    }
    pdi_close(extra[--made]);
    int late = pdi_socket(PDI_AF_INET, PDI_SOCK_STREAM, 0);
    struct pdi_sockaddr_in at = loopback(testPort(9));
    ASSERT_EQ(pdi_connect(late, (struct pdi_sockaddr *)&at, sizeof(at)), 0);

    int got = retry([&]() { return pdi_accept(listener, nullptr, nullptr); });
    ASSERT_EQ(got, -1);
    ASSERT_EQ(pdi_errno, ENFILE);
    char buf[4];
    int closed = -1;
    uint32_t start = __i_dvc_ctrl.millis_now();
    while ((__i_dvc_ctrl.millis_now() - start) < 2000 && 0 != closed)
    {
        closed = (int)pdi_recv(late, buf, sizeof(buf), 0);
        usleep(1000);
    }
    ASSERT_EQ(closed, 0);
}

TEST(posix_socket, a_session_that_ends_has_its_sockets_closed_and_its_port_free_again)
{
    mountedVfs();
    Scope scope;
    pditest::StringTerminal term;
    session_t *s = SessionManager::attach(&term);
    s->m_loginAt = 8080;
    SessionManager::setCurrent(s);
    int listener = pdi_socket(PDI_AF_INET, PDI_SOCK_STREAM, 0);
    struct pdi_sockaddr_in at = loopback(testPort(8));
    ASSERT_EQ(pdi_bind(listener, (struct pdi_sockaddr *)&at, sizeof(at)), 0);
    ASSERT_EQ(pdi_listen(listener, 1), 0);
    ASSERT_TRUE(pdi_socket(PDI_AF_INET, PDI_SOCK_DGRAM, 0) >= 0);
    ASSERT_EQ(posixSocketCount(), (uint16_t)2);

    SessionManager::detach(&term);
    pditest::StringTerminal other;
    session_t *o = SessionManager::attach(&other);
    o->m_loginAt = 8181;
    SessionManager::setCurrent(o);

    int again = pdi_socket(PDI_AF_INET, PDI_SOCK_STREAM, 0);
    ASSERT_TRUE(again >= 0);
    ASSERT_EQ(pdi_bind(again, (struct pdi_sockaddr *)&at, sizeof(at)), 0);
    ASSERT_EQ(pdi_listen(again, 1), 0);
    ASSERT_EQ(posixSocketCount(), (uint16_t)1);
    SessionManager::setCurrent(nullptr);
}

TEST(posix_socket, a_socket_the_heap_cannot_hold_is_refused_and_holds_nothing)
{
    mountedVfs();
    Scope scope;
    pdi_errno = 0;
    pdiutil::enable_heap_check();
    __i_dvc_ctrl.capMaxFreeBlock(16);
    int d = pdi_socket(PDI_AF_INET, PDI_SOCK_DGRAM, 0);
    int err = pdi_errno;
    __i_dvc_ctrl.capMaxFreeBlock(0);
    ASSERT_EQ(d, -1);
    ASSERT_EQ(err, ENOMEM);
    ASSERT_EQ(posixSocketCount(), (uint16_t)0);
}

#endif

TEST(posix_socket, a_socket_bound_to_an_address_this_machine_does_not_hold_neither_listens_nor_receives)
{
    mountedVfs();
    Scope scope;
    struct pdi_sockaddr_in away = loopback(testPort(8));
    away.sin_addr.s_addr = pdi_htonl(0xC0000201);

    int s = pdi_socket(PDI_AF_INET, PDI_SOCK_STREAM, 0);
    ASSERT_TRUE(s >= 0);
    ASSERT_EQ(pdi_bind(s, (struct pdi_sockaddr *)&away, sizeof(away)), 0);
    ASSERT_EQ(pdi_listen(s, 1), -1);
    ASSERT_EQ(pdi_close(s), 0);

    int u = pdi_socket(PDI_AF_INET, PDI_SOCK_DGRAM, 0);
    ASSERT_TRUE(u >= 0);
    ASSERT_EQ(pdi_bind(u, (struct pdi_sockaddr *)&away, sizeof(away)), -1);
    ASSERT_EQ(pdi_close(u), 0);

    struct pdi_sockaddr_in here = loopback(testPort(8));
    int l = pdi_socket(PDI_AF_INET, PDI_SOCK_STREAM, 0);
    ASSERT_EQ(pdi_bind(l, (struct pdi_sockaddr *)&here, sizeof(here)), 0);
    ASSERT_EQ(pdi_listen(l, 1), 0);
    ASSERT_EQ(pdi_close(l), 0);
}
