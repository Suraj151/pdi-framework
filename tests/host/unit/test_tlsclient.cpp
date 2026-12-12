/******************************** TLS Client Tests *****************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

The common TLS client over two connected memory streams and the host test
channel: a client and a server side, the handshake driven by the client's
writes, every part of the TLS client contract the services use.

Author          : Suraj I.
created Date    : 12th Dec 2026
******************************************************************************/

#include <pditest.h>
#include <MemoryStreams.h>
#include <TestSecureChannel.h>
#include <interface/pdi/impl/middlewares/TlsClientInterfaceImpl.h>
#include <interface/pdi.h>
#include <string>

namespace
{
    /**
     * @brief A TLS client and the server side it talks to; the server moves its
     *        handshake on whenever the client writes, unless told to stay silent.
     */
    struct TlsPair
    {
        pditest::MemoryStreamPair m_streams;
        pditest::MemoryEnd *m_clientEnd;
        pditest::TestSecureChannel *m_clientChannel;
        pditest::TestSecureChannel *m_serverChannel;
        TlsClientInterfaceImpl *m_client;
        TlsClientInterfaceImpl *m_server;
        bool m_silent = false;

        TlsPair()
        {
            m_clientEnd = pdiutil::safe_new<pditest::MemoryEnd>(m_streams.m_b_to_a, m_streams.m_a_to_b, m_streams.m_up);
            m_clientChannel = pdiutil::safe_new<pditest::TestSecureChannel>();
            m_client = pdiutil::safe_new<TlsClientInterfaceImpl>(m_clientEnd, m_clientChannel);
            pditest::MemoryEnd *serverEnd = pdiutil::safe_new<pditest::MemoryEnd>(m_streams.m_a_to_b, m_streams.m_b_to_a, m_streams.m_up);
            m_serverChannel = pdiutil::safe_new<pditest::TestSecureChannel>();
            m_server = pdiutil::safe_new<TlsClientInterfaceImpl>(serverEnd, m_serverChannel);
            m_clientEnd->m_onWrite = [this]() { if (!m_silent) m_server->available(); };
        }

        ~TlsPair()
        {
            pdiutil::safe_delete(m_client);
            pdiutil::safe_delete(m_server);
        }

        /**
         * @brief Starts the server side with its certificate and key.
         */
        pdi_err_t serve()
        {
            secure_config_t s;
            s.m_cert_path = "/etc/http/server.crt";
            s.m_key_path = "/etc/http/server.key";
            return m_server->beginServer(s);
        }

        /**
         * @brief Starts the server side and connects the client.
         */
        int16_t up()
        {
            if (PDI_OK != serve()) return -1;
            return m_client->connect((const uint8_t *)"device.local", 443);
        }

        /**
         * @brief Everything the side can read now.
         */
        std::string drain(TlsClientInterfaceImpl *side)
        {
            std::string got;
            uint8_t buf[40];
            int32_t n = 0;
            while ((n = side->read(buf, sizeof(buf))) > 0) got.append((const char *)buf, n);
            return got;
        }
    };
}

TEST(tlsclient, connect_runs_the_handshake_and_data_crosses_both_ways)
{
    TlsPair p;
    ASSERT_EQ((int)p.up(), 0);
    ASSERT_EQ((int)p.m_client->connected(), 1);
    ASSERT_EQ((int)p.m_client->write((const uint8_t *)"GET /", 5), 5);
    ASSERT_EQ((int)p.m_server->available(), 5);
    ASSERT_EQ(p.drain(p.m_server), std::string("GET /"));
    ASSERT_EQ((int)p.m_server->write((const uint8_t *)"200 OK", 6), 6);
    ASSERT_EQ(p.drain(p.m_client), std::string("200 OK"));
    ASSERT_TRUE(p.m_client->isSecure());
}

TEST(tlsclient, the_peer_name_is_the_host_unless_a_name_was_set)
{
    TlsPair p;
    ASSERT_EQ((int)p.up(), 0);
    ASSERT_EQ(std::string(p.m_clientChannel->config().m_peer_name.c_str()), std::string("device.local"));
    ASSERT_TRUE(SECURE_ROLE_CLIENT == p.m_clientChannel->config().m_role);

    TlsPair q;
    q.m_client->setSNIHostname("broker.example");
    ASSERT_EQ((int)q.up(), 0);
    ASSERT_EQ(std::string(q.m_clientChannel->config().m_peer_name.c_str()), std::string("broker.example"));
}

TEST(tlsclient, the_setters_reach_the_channel_and_an_empty_path_is_refused)
{
    TlsPair p;
    ASSERT_TRUE(p.m_client->setCertificateAuthorityPath("/etc/ssl/ca-bundle.crt"));
    ASSERT_TRUE(p.m_client->setClientCertificatePath("/etc/ssl/me.crt"));
    ASSERT_TRUE(p.m_client->setClientPrivateKeyPath("/etc/ssl/me.key"));
    p.m_client->setVerifyPeer(false);
    ASSERT_EQ((int)p.up(), 0);
    const secure_config_t &c = p.m_clientChannel->config();
    ASSERT_EQ(std::string(c.m_ca_path.c_str()), std::string("/etc/ssl/ca-bundle.crt"));
    ASSERT_EQ(std::string(c.m_cert_path.c_str()), std::string("/etc/ssl/me.crt"));
    ASSERT_EQ(std::string(c.m_key_path.c_str()), std::string("/etc/ssl/me.key"));
    ASSERT_FALSE(c.m_verify_peer);

    ASSERT_FALSE(p.m_client->setCertificateAuthorityPath(""));
    ASSERT_FALSE(p.m_client->setCertificateAuthorityPath(nullptr));
}

TEST(tlsclient, a_refused_handshake_fails_connect_with_the_handshake_error)
{
    TlsPair p;
    p.m_serverChannel->m_refuse = true;
    ASSERT_EQ((int)p.up(), (int)NET_ERROR_TLS_HANDSHAKE_FAILED);
    ASSERT_EQ((int)p.m_client->connected(), 0);
    ASSERT_EQ((int)p.m_client->write((const uint8_t *)"x", 1), 0);
}

TEST(tlsclient, a_handshake_nobody_answers_ends_at_the_timeout)
{
    TlsPair p;
    p.m_silent = true;
    p.m_client->setTimeout(40);
    ASSERT_EQ((int)p.serve(), (int)PDI_OK);
    ASSERT_EQ((int)p.m_client->connect((const uint8_t *)"device.local", 443), (int)PDI_ERR_TIMEOUT);
    ASSERT_EQ((int)p.m_client->connected(), 0);
}

TEST(tlsclient, a_client_missing_its_stream_or_channel_never_comes_up)
{
    TlsClientInterfaceImpl nostream(nullptr, pdiutil::safe_new<pditest::TestSecureChannel>());
    ASSERT_EQ((int)nostream.connect((const uint8_t *)"h", 1), (int)PDI_ERR_STATE);
    ASSERT_EQ((int)nostream.connected(), 0);
    ASSERT_EQ((int)nostream.available(), 0);

    pditest::MemoryStreamPair s;
    TlsClientInterfaceImpl nochannel(pdiutil::safe_new<pditest::MemoryEnd>(s.m_b_to_a, s.m_a_to_b, s.m_up), nullptr);
    ASSERT_EQ((int)nochannel.connect((const uint8_t *)"h", 1), (int)PDI_ERR_STATE);
    ASSERT_EQ((int)nochannel.beginServer(secure_config_t()), (int)PDI_ERR_STATE);
}

TEST(tlsclient, a_server_side_counts_as_connected_while_its_handshake_runs)
{
    TlsPair p;
    ASSERT_EQ((int)p.serve(), (int)PDI_OK);
    ASSERT_EQ((int)p.m_server->connected(), 1);
    ASSERT_EQ((int)p.m_server->available(), 0);
    uint8_t b[4];
    ASSERT_EQ((int)p.m_server->read(b, 4), 0);
}

TEST(tlsclient, a_server_without_its_certificate_is_refused_at_begin)
{
    TlsPair p;
    ASSERT_EQ((int)p.m_server->beginServer(secure_config_t()), (int)PDI_ERR_INVALID_ARG);
    ASSERT_EQ((int)p.m_server->connected(), 0);
}

TEST(tlsclient, after_the_peer_closes_its_last_data_is_read_then_the_connection_ends)
{
    TlsPair p;
    ASSERT_EQ((int)p.up(), 0);
    ASSERT_EQ((int)p.m_client->write((const uint8_t *)"bye", 3), 3);
    p.m_client->close();
    ASSERT_EQ((int)p.m_server->connected(), 1);
    ASSERT_TRUE(0 != (p.m_server->poll(IO_READY_READ) & IO_READY_READ));
    ASSERT_EQ(p.drain(p.m_server), std::string("bye"));
    ASSERT_EQ((int)p.m_server->connected(), 0);
    ASSERT_TRUE(0 != (p.m_server->poll(IO_READY_READ) & IO_READY_READ));
}

TEST(tlsclient, asking_whether_connected_takes_in_what_arrived_even_when_nobody_reads)
{
    TlsPair p;
    ASSERT_EQ((int)p.up(), 0);
    p.m_silent = true;
    ASSERT_EQ((int)p.m_client->write((const uint8_t *)"bye", 3), 3);
    p.m_client->shutdown(IO_SHUT_WRITE);
    ASSERT_FALSE(p.m_streams.m_a_to_b.m_bytes.empty());
    ASSERT_EQ((int)p.m_server->connected(), 1);
    ASSERT_TRUE(p.m_streams.m_a_to_b.m_bytes.empty());
}

TEST(tlsclient, closing_the_write_side_tells_the_peer_and_the_reply_still_arrives)
{
    TlsPair p;
    ASSERT_EQ((int)p.up(), 0);
    ASSERT_EQ((int)p.m_client->write((const uint8_t *)"Q", 1), 1);
    p.m_client->shutdown(IO_SHUT_WRITE);
    ASSERT_EQ(p.drain(p.m_server), std::string("Q"));
    ASSERT_EQ((int)p.m_server->write((const uint8_t *)"A", 1), 1);
    ASSERT_EQ(p.drain(p.m_client), std::string("A"));
}

TEST(tlsclient, a_write_with_no_room_on_the_stream_gives_up_after_the_drain_wait)
{
    TlsPair p;
    ASSERT_EQ((int)p.up(), 0);
    p.m_streams.m_a_to_b.m_capacity = (uint32_t)p.m_streams.m_a_to_b.m_bytes.size();
    ASSERT_FALSE(p.m_client->availableforwrite(1));
    uint32_t start = __i_dvc_ctrl.millis_now();
    ASSERT_EQ((int)p.m_client->write((const uint8_t *)"abc", 3), 0);
    ASSERT_TRUE(__i_dvc_ctrl.millis_now() - start >= TCP_WRITE_DRAIN_TIMEOUT_MS);
    ASSERT_EQ((int)p.m_client->connected(), 1);
}

TEST(tlsclient, writable_is_exact_at_the_room_a_record_needs)
{
    TlsPair p;
    ASSERT_EQ((int)p.up(), 0);
    const uint32_t head = pditest::TestSecureChannel::RECORD_HEAD;
    p.m_streams.m_a_to_b.m_capacity = (uint32_t)p.m_streams.m_a_to_b.m_bytes.size() + 8 + head;
    ASSERT_TRUE(p.m_client->availableforwrite(8));
    ASSERT_FALSE(p.m_client->availableforwrite(9));
    ASSERT_TRUE(0 != (p.m_client->poll(IO_READY_WRITE) & IO_READY_WRITE));
}

TEST(tlsclient, the_connection_waits_to_be_read_and_reports_received_data)
{
    TlsPair p;
    ASSERT_EQ((int)p.up(), 0);
    ASSERT_EQ((int)(p.m_server->poll(IO_READY_READ) & IO_READY_READ), 0);
    ASSERT_TRUE(p.m_server->hasReceived());
    ASSERT_EQ((int)p.m_client->write((const uint8_t *)"data", 4), 4);
    ASSERT_TRUE(0 != (p.m_server->poll(IO_READY_READ) & IO_READY_READ));
    ASSERT_TRUE(p.m_server->hasReceived());
}

TEST(tlsclient, a_read_only_string_is_written_whole)
{
    TlsPair p;
    ASSERT_EQ((int)p.up(), 0);
    std::string big(300, 'r');
    ASSERT_EQ((int)p.m_client->write_ro(big.c_str()), 300);
    ASSERT_EQ(p.drain(p.m_server), big);
}

TEST(tlsclient, addresses_and_options_come_from_the_stream)
{
    TlsPair p;
    ASSERT_EQ((int)p.up(), 0);
    ASSERT_EQ((int)p.m_client->getLocalPort(), 443);
    ASSERT_EQ((int)p.m_client->getRemotePort(), 50000);
    ASSERT_TRUE(p.m_client->getRemoteIp() == ipaddress_t(127, 0, 0, 2));
    ASSERT_TRUE(p.m_client->setKeepAlive(10, 5, 3));
}

TEST(tlsclient, a_second_connect_starts_a_fresh_session)
{
    TlsPair p;
    ASSERT_EQ((int)p.up(), 0);
    p.m_client->close();
    p.m_streams.m_up = true;
    p.m_streams.m_a_to_b.m_bytes.clear();
    p.m_streams.m_b_to_a.m_bytes.clear();
    ASSERT_EQ((int)p.up(), 0);
    ASSERT_EQ((int)p.m_clientChannel->m_configures, 2);
    ASSERT_EQ((int)p.m_client->write((const uint8_t *)"again", 5), 5);
    ASSERT_EQ(p.drain(p.m_server), std::string("again"));
}

TEST(tlsclient, a_configuration_the_channel_refuses_fails_connect_before_any_connection_is_made)
{
    TlsPair p;
    p.m_clientChannel->m_refuseConfigure = true;
    ASSERT_EQ((int)p.serve(), (int)PDI_OK);
    ASSERT_EQ((int)p.m_client->connect((const uint8_t *)"device.local", 443), (int)NET_ERROR_TLS_HANDSHAKE_FAILED);
    ASSERT_EQ((int)p.m_clientEnd->m_connects, 0);
    ASSERT_EQ((int)p.m_client->connected(), 0);
}
