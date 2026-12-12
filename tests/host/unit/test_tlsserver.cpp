/******************************** TLS Server Tests *****************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

The common TLS server over a TCP server that hands out memory streams, with
the host test channel: what it refuses, what it forwards, and that every
accepted connection is the server side of a working TLS connection.

Author          : Suraj I.
created Date    : 12th Dec 2026
******************************************************************************/

#include <pditest.h>
#include <MemoryStreams.h>
#include <TestSecureChannel.h>
#include <interface/pdi/impl/middlewares/TlsServerInterfaceImpl.h>
#include <interface/pdi.h>
#include <deque>
#include <string>

namespace
{
    int g_streamsAlive = 0;
    bool g_noChannel = false;
    pditest::TestSecureChannel *g_lastChannel = nullptr;

    /**
     * @brief A memory end that counts how many are alive, so a dropped connection
     *        can be seen freed.
     */
    class CountedEnd : public pditest::MemoryEnd
    {
    public:
        CountedEnd(pditest::MemoryPipe &in, pditest::MemoryPipe &out, bool &up) : pditest::MemoryEnd(in, out, up) { g_streamsAlive++; }
        ~CountedEnd() { g_streamsAlive--; }
    };

    /**
     * @brief A TCP server whose waiting connections the test puts in, recording what
     *        it was asked.
     */
    class QueueServer : public iTcpServerInterface
    {
    public:
        std::deque<iClientInterface *> m_waiting;
        bool m_listening = false;
        uint16_t m_port = 0;
        uint8_t m_backlog = 0;
        uint32_t m_timeout = 0;
        uint8_t m_limit = 0;
        void *m_arg = nullptr;

        ~QueueServer() { close(); }
        int32_t listen(const ipaddress_t &, uint16_t port, uint8_t backlog) override
        {
            m_listening = true;
            m_port = port;
            m_backlog = backlog;
            return PDI_OK;
        }
        bool hasClient() const override { return !m_waiting.empty(); }
        iClientInterface *accept() override
        {
            if (m_waiting.empty()) return nullptr;
            iClientInterface *c = m_waiting.front();
            m_waiting.pop_front();
            return c;
        }
        void setTimeout(uint32_t timeout_ms) override { m_timeout = timeout_ms; }
        void setWaitingLimit(uint8_t limit) override { m_limit = limit; }
        void close() override
        {
            m_listening = false;
            while (!m_waiting.empty())
            {
                pdiutil::safe_delete(m_waiting.front());
                m_waiting.pop_front();
            }
        }
        void setOnAcceptClientEventCallback(CallBackVoidPointerArgFn, void *arg) override { m_arg = arg; }
    };

    /**
     * @brief A TLS server as a port makes one: each accepted connection becomes a TLS
     *        client with a test channel, or none when the test says so.
     */
    class TestTlsServer : public TlsServerInterfaceImpl
    {
    public:
        explicit TestTlsServer(iTcpServerInterface *server) : TlsServerInterfaceImpl(server) {}

    protected:
        TlsClientInterfaceImpl *makeClient(iTcpClientInterface *stream) override
        {
            if (g_noChannel) return nullptr;
            g_lastChannel = pdiutil::safe_new<pditest::TestSecureChannel>();
            return pdiutil::safe_new<TlsClientInterfaceImpl>(stream, g_lastChannel);
        }
    };

    /**
     * @brief A TLS server with its certificate set, and the client side of one
     *        connection waiting on it.
     */
    struct ServerRig
    {
        pditest::MemoryStreamPair m_streams;
        QueueServer *m_tcp;
        TestTlsServer *m_server;
        pditest::MemoryEnd *m_clientEnd;
        TlsClientInterfaceImpl *m_client;
        TlsClientInterfaceImpl *m_accepted = nullptr;

        ServerRig()
        {
            g_noChannel = false;
            g_lastChannel = nullptr;
            m_tcp = pdiutil::safe_new<QueueServer>();
            m_server = pdiutil::safe_new<TestTlsServer>(m_tcp);
            m_server->setServerCertificatePath("/etc/http/server.crt");
            m_server->setServerPrivateKeyPath("/etc/http/server.key");
            m_clientEnd = pdiutil::safe_new<pditest::MemoryEnd>(m_streams.m_b_to_a, m_streams.m_a_to_b, m_streams.m_up);
            m_client = pdiutil::safe_new<TlsClientInterfaceImpl>(m_clientEnd, pdiutil::safe_new<pditest::TestSecureChannel>());
            m_clientEnd->m_onWrite = [this]() { if (m_accepted) m_accepted->available(); };
        }

        ~ServerRig()
        {
            pdiutil::safe_delete(m_client);
            pdiutil::safe_delete(m_accepted);
            pdiutil::safe_delete(m_server);
        }

        /**
         * @brief Puts the server end of the stream pair in the waiting queue.
         */
        void arrive()
        {
            m_tcp->m_waiting.push_back(pdiutil::safe_new<CountedEnd>(m_streams.m_a_to_b, m_streams.m_b_to_a, m_streams.m_up));
        }
    };
}

TEST(tlsserver, listening_needs_the_certificate_and_the_key)
{
    QueueServer *tcp = pdiutil::safe_new<QueueServer>();
    TestTlsServer server(tcp);
    ASSERT_EQ((int)server.listen(ipaddress_t(0, 0, 0, 0), 443, 0), (int)PDI_ERR_INVALID_ARG);
    ASSERT_TRUE(server.setServerCertificatePath("/etc/http/server.crt"));
    ASSERT_EQ((int)server.listen(ipaddress_t(0, 0, 0, 0), 443, 0), (int)PDI_ERR_INVALID_ARG);
    ASSERT_FALSE(server.setServerPrivateKeyPath(""));
    ASSERT_TRUE(server.setServerPrivateKeyPath("/etc/http/server.key"));
    ASSERT_EQ((int)server.begin(443), (int)PDI_OK);
    ASSERT_TRUE(tcp->m_listening);
    ASSERT_EQ((int)tcp->m_port, 443);
}

TEST(tlsserver, an_accepted_connection_is_the_server_side_of_a_working_tls_connection)
{
    ServerRig r;
    ASSERT_EQ((int)r.m_server->begin(443), (int)PDI_OK);
    ASSERT_FALSE(r.m_server->hasClient());
    ASSERT_TRUE(nullptr == r.m_server->accept());
    r.arrive();
    ASSERT_TRUE(r.m_server->hasClient());
    r.m_accepted = static_cast<TlsClientInterfaceImpl *>(r.m_server->accept());
    ASSERT_TRUE(nullptr != r.m_accepted);
    ASSERT_TRUE(r.m_accepted->isSecure());
    ASSERT_EQ((int)r.m_accepted->connected(), 1);
    ASSERT_TRUE(SECURE_ROLE_SERVER == g_lastChannel->config().m_role);
    ASSERT_EQ(std::string(g_lastChannel->config().m_cert_path.c_str()), std::string("/etc/http/server.crt"));
    ASSERT_FALSE(g_lastChannel->config().m_verify_peer);

    ASSERT_EQ((int)r.m_client->connect((const uint8_t *)"device.local", 443), 0);
    ASSERT_EQ((int)r.m_client->write((const uint8_t *)"GET /", 5), 5);
    uint8_t buf[8] = {0};
    ASSERT_EQ((int)r.m_accepted->read(buf, sizeof(buf)), 5);
    ASSERT_EQ(std::string((const char *)buf, 5), std::string("GET /"));
}

TEST(tlsserver, a_client_certificate_authority_makes_the_server_check_clients)
{
    ServerRig r;
    ASSERT_TRUE(r.m_server->setClientCertificateAuthorityPath("/etc/http/client-ca.crt"));
    ASSERT_EQ((int)r.m_server->begin(443), (int)PDI_OK);
    r.arrive();
    r.m_accepted = static_cast<TlsClientInterfaceImpl *>(r.m_server->accept());
    ASSERT_TRUE(nullptr != r.m_accepted);
    ASSERT_TRUE(g_lastChannel->config().m_verify_peer);
    ASSERT_EQ(std::string(g_lastChannel->config().m_ca_path.c_str()), std::string("/etc/http/client-ca.crt"));
    ASSERT_FALSE(r.m_server->setClientCertificateAuthorityPath(""));
}

TEST(tlsserver, a_connection_the_port_cannot_serve_is_dropped_and_freed)
{
    int before = g_streamsAlive;
    ServerRig r;
    ASSERT_EQ((int)r.m_server->begin(443), (int)PDI_OK);
    r.arrive();
    ASSERT_EQ(g_streamsAlive, before + 1);
    g_noChannel = true;
    ASSERT_TRUE(nullptr == r.m_server->accept());
    ASSERT_EQ(g_streamsAlive, before);
    ASSERT_FALSE(r.m_server->hasClient());
}

TEST(tlsserver, waiting_limits_timeouts_callbacks_and_close_reach_the_tcp_server)
{
    ServerRig r;
    ASSERT_EQ((int)r.m_server->begin(8443), (int)PDI_OK);
    r.m_server->setTimeout(1500);
    r.m_server->setWaitingLimit(2);
    int marker = 0;
    r.m_server->setOnAcceptClientEventCallback(nullptr, &marker);
    ASSERT_EQ((int)r.m_tcp->m_timeout, 1500);
    ASSERT_EQ((int)r.m_tcp->m_limit, 2);
    ASSERT_TRUE(&marker == r.m_tcp->m_arg);
    ASSERT_EQ((int)r.m_tcp->m_port, 8443);
    r.arrive();
    r.m_server->close();
    ASSERT_FALSE(r.m_tcp->m_listening);
    ASSERT_FALSE(r.m_server->hasClient());
}
