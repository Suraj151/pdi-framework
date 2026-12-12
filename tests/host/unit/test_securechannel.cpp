/****************************** Secure Channel Tests ***************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

The secure channel contract, driven through the host test channel over two
connected memory streams: the handshake never waits, data crosses whole, the
boundaries of room are exact, a refused handshake stays refused until reset.

Author          : Suraj I.
created Date    : 12th Dec 2026
******************************************************************************/

#include <pditest.h>
#include <MemoryStreams.h>
#include <TestSecureChannel.h>

namespace
{
    /**
     * @brief A client and a server channel over one stream pair, configured.
     */
    struct ChannelPair
    {
        pditest::MemoryStreamPair m_streams;
        pditest::TestSecureChannel m_client;
        pditest::TestSecureChannel m_server;

        ChannelPair()
        {
            secure_config_t c;
            c.m_role = SECURE_ROLE_CLIENT;
            c.m_peer_name = "device.local";
            m_client.configure(c);
            secure_config_t s;
            s.m_role = SECURE_ROLE_SERVER;
            s.m_cert_path = "/etc/http/server.crt";
            s.m_key_path = "/etc/http/server.key";
            m_server.configure(s);
            m_client.attach(&m_streams.m_a);
            m_server.attach(&m_streams.m_b);
        }

        /**
         * @brief Moves both handshakes on, a step each, until both end or the steps run out.
         */
        bool shake(uint32_t steps = 20)
        {
            for (uint32_t i = 0; i < steps; i++)
            {
                pdi_err_t c = m_client.handshake();
                pdi_err_t s = m_server.handshake();
                if (PDI_OK == c && PDI_OK == s) return true;
                if (PDI_ERR_AGAIN != c && PDI_OK != c) return false;
                if (PDI_ERR_AGAIN != s && PDI_OK != s) return false;
            }
            return false;
        }

        /**
         * @brief Reads everything the side has, as many calls as it takes.
         */
        std::vector<uint8_t> drain(pditest::TestSecureChannel &side)
        {
            std::vector<uint8_t> got;
            uint8_t buf[50];
            int32_t n = 0;
            while ((n = side.read(buf, sizeof(buf))) > 0) got.insert(got.end(), buf, buf + n);
            return got;
        }
    };
}

TEST(securechannel, the_first_handshake_call_returns_at_once_and_both_sides_finish_by_stepping)
{
    ChannelPair p;
    ASSERT_EQ((int)p.m_client.handshake(), (int)PDI_ERR_AGAIN);
    ASSERT_TRUE(p.shake());
    ASSERT_EQ((int)p.m_client.handshake(), (int)PDI_OK);
    ASSERT_EQ((int)p.m_server.handshake(), (int)PDI_OK);
}

TEST(securechannel, nothing_moves_before_the_handshake_ends)
{
    ChannelPair p;
    uint8_t b[4] = {1, 2, 3, 4};
    ASSERT_EQ((int)p.m_client.write(b, 4), (int)PDI_ERR_STATE);
    ASSERT_EQ((int)p.m_client.read(b, 4), (int)PDI_ERR_STATE);
    ASSERT_FALSE(p.m_client.writable(1));
    ASSERT_EQ((int)p.m_client.closeNotify(), (int)PDI_ERR_STATE);
}

TEST(securechannel, a_channel_with_no_stream_or_no_configuration_cannot_start)
{
    pditest::TestSecureChannel unconfigured;
    pditest::MemoryStreamPair streams;
    unconfigured.attach(&streams.m_a);
    ASSERT_EQ((int)unconfigured.handshake(), (int)PDI_ERR_STATE);

    pditest::TestSecureChannel detached;
    secure_config_t c;
    detached.configure(c);
    ASSERT_EQ((int)detached.handshake(), (int)PDI_ERR_STATE);
}

TEST(securechannel, a_server_without_its_certificate_and_key_is_refused_at_configure)
{
    pditest::TestSecureChannel server;
    secure_config_t s;
    s.m_role = SECURE_ROLE_SERVER;
    ASSERT_EQ((int)server.configure(s), (int)PDI_ERR_INVALID_ARG);
    s.m_cert_path = "/etc/http/server.crt";
    ASSERT_EQ((int)server.configure(s), (int)PDI_ERR_INVALID_ARG);
    s.m_key_path = "/etc/http/server.key";
    ASSERT_EQ((int)server.configure(s), (int)PDI_OK);
}

TEST(securechannel, data_of_every_size_crosses_whole_in_both_directions)
{
    ChannelPair p;
    ASSERT_TRUE(p.shake());
    const uint32_t sizes[] = {1, pditest::TestSecureChannel::RECORD_MAX - 1, pditest::TestSecureChannel::RECORD_MAX,
                              pditest::TestSecureChannel::RECORD_MAX + 1, 1000};
    for (uint32_t size : sizes)
    {
        std::vector<uint8_t> sent(size);
        for (uint32_t i = 0; i < size; i++) sent[i] = (uint8_t)(i * 7 + size);
        ASSERT_EQ((int)p.m_client.write(sent.data(), size), (int)size);
        ASSERT_TRUE(p.drain(p.m_server) == sent);
        ASSERT_EQ((int)p.m_server.write(sent.data(), size), (int)size);
        ASSERT_TRUE(p.drain(p.m_client) == sent);
    }
}

TEST(securechannel, a_write_of_nothing_takes_nothing)
{
    ChannelPair p;
    ASSERT_TRUE(p.shake());
    uint8_t b = 0;
    ASSERT_EQ((int)p.m_client.write(&b, 0), 0);
    ASSERT_EQ((int)p.m_server.read(&b, 1), (int)PDI_ERR_AGAIN);
}

TEST(securechannel, a_read_before_anything_arrives_says_again_and_pending_counts_what_arrived_and_what_is_left)
{
    ChannelPair p;
    ASSERT_TRUE(p.shake());
    uint8_t buf[10];
    ASSERT_EQ((int)p.m_server.read(buf, sizeof(buf)), (int)PDI_ERR_AGAIN);
    ASSERT_EQ((int)p.m_server.pending(), 0);

    uint8_t sent[30];
    for (uint32_t i = 0; i < sizeof(sent); i++) sent[i] = (uint8_t)i;
    ASSERT_EQ((int)p.m_client.write(sent, sizeof(sent)), (int)sizeof(sent));
    ASSERT_EQ((int)p.m_server.pending(), 30);
    ASSERT_EQ((int)p.m_server.read(buf, 10), 10);
    ASSERT_EQ((int)p.m_server.pending(), 20);
    ASSERT_EQ((int)p.m_server.read(buf, 10), 10);
    ASSERT_EQ((int)buf[0], 10);
    ASSERT_EQ((int)p.m_server.pending(), 10);
}

TEST(securechannel, writable_is_exact_at_the_streams_room_and_a_write_that_cannot_fit_says_again)
{
    ChannelPair p;
    ASSERT_TRUE(p.shake());
    const uint32_t head = pditest::TestSecureChannel::RECORD_HEAD;
    p.m_streams.m_a_to_b.m_capacity = (uint32_t)p.m_streams.m_a_to_b.m_bytes.size() + 10 + head;
    ASSERT_TRUE(p.m_client.writable(10));
    ASSERT_FALSE(p.m_client.writable(11));

    uint8_t b[11] = {0};
    p.m_streams.m_a_to_b.m_capacity = (uint32_t)p.m_streams.m_a_to_b.m_bytes.size() + head;
    ASSERT_EQ((int)p.m_client.write(b, 11), (int)PDI_ERR_AGAIN);
    ASSERT_FALSE(p.m_client.writable(1));
    ASSERT_TRUE(p.m_client.writable(0));
}

TEST(securechannel, after_the_peers_close_notify_a_read_returns_end_once_its_data_is_read)
{
    ChannelPair p;
    ASSERT_TRUE(p.shake());
    uint8_t sent[5] = {9, 8, 7, 6, 5};
    ASSERT_EQ((int)p.m_client.write(sent, 5), 5);
    ASSERT_EQ((int)p.m_client.closeNotify(), (int)PDI_OK);
    uint8_t buf[5];
    ASSERT_EQ((int)p.m_server.read(buf, 5), 5);
    ASSERT_EQ((int)buf[4], 5);
    ASSERT_EQ((int)p.m_server.read(buf, 5), 0);
    ASSERT_EQ((int)p.m_server.read(buf, 5), 0);
    ASSERT_EQ((int)p.m_server.pending(), 0);
    ASSERT_TRUE(p.m_streams.m_a.connected() > 0);
}

TEST(securechannel, a_stream_that_drops_without_close_notify_is_not_an_end)
{
    ChannelPair p;
    ASSERT_TRUE(p.shake());
    p.m_streams.m_a.disconnect();
    uint8_t buf[4];
    ASSERT_EQ((int)p.m_server.read(buf, 4), (int)NET_ERROR_NOT_CONNECTED);
}

TEST(securechannel, a_refused_handshake_stays_refused_until_reset_and_a_fresh_configuration_succeeds)
{
    ChannelPair p;
    p.m_server.m_refuse = true;
    ASSERT_FALSE(p.shake());
    ASSERT_EQ((int)p.m_client.handshake(), (int)NET_ERROR_TLS_HANDSHAKE_FAILED);
    ASSERT_EQ((int)p.m_server.handshake(), (int)NET_ERROR_TLS_HANDSHAKE_FAILED);
    ASSERT_EQ((int)p.m_client.handshake(), (int)NET_ERROR_TLS_HANDSHAKE_FAILED);

    p.m_server.m_refuse = false;
    p.m_client.reset();
    p.m_server.reset();
    ASSERT_EQ((int)p.m_client.handshake(), (int)PDI_ERR_STATE);
    secure_config_t c;
    secure_config_t s;
    s.m_role = SECURE_ROLE_SERVER;
    s.m_cert_path = "/etc/http/server.crt";
    s.m_key_path = "/etc/http/server.key";
    ASSERT_EQ((int)p.m_client.configure(c), (int)PDI_OK);
    ASSERT_EQ((int)p.m_server.configure(s), (int)PDI_OK);
    ASSERT_EQ((int)p.m_client.m_configures, 2);
    ASSERT_TRUE(p.shake());
    uint8_t b[3] = {1, 2, 3};
    ASSERT_EQ((int)p.m_client.write(b, 3), 3);
    ASSERT_TRUE(p.drain(p.m_server) == std::vector<uint8_t>({1, 2, 3}));
}

TEST(securechannel, data_sent_right_after_the_last_hello_is_not_lost_by_the_handshake)
{
    ChannelPair p;
    for (int i = 0; i < 20 && PDI_OK != p.m_server.handshake(); i++) p.m_client.handshake();
    uint8_t b[2] = {42, 43};
    ASSERT_EQ((int)p.m_server.write(b, 2), 2);
    ASSERT_TRUE(p.shake());
    ASSERT_TRUE(p.drain(p.m_client) == std::vector<uint8_t>({42, 43}));
}
