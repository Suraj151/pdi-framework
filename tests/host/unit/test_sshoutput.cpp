/**************************** SSH Output Queue Tests **************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

The encrypted output a session queues while its connection takes the bytes a
little at a time. The queue holds only what is still unsent, so its memory
stays within SSH_TX_QUEUE_MAX however slowly the connection drains, and the
bytes reach the wire whole and in order.

Author          : Suraj I.
created Date    : 23rd Nov 2026
******************************************************************************/

#include <pditest.h>
#include <config/Config.h>

#ifdef ENABLE_SSH_SERVICE

#include <service_provider/shell/ssh/SSHServiceUtil.h>
#include <utility/SafeAlloc.h>

#include <thread>

using namespace LWSSH;

namespace
{
    /**
     * @brief A connection that takes at most the bytes it was granted, and keeps them.
     */
    class TrickleClient : public iTcpClientInterface
    {
    public:
        TrickleClient(pdiutil::vector<uint8_t> *wire, uint32_t grant) : m_wire(wire), m_grant(grant) {}

        void allow(uint32_t bytes) { m_grant += bytes; }

        int16_t connect(const uint8_t *host, uint16_t port) override { return 1; }
        int16_t disconnect() override { return 1; }
        int8_t connected() override { return 1; }
        void setTimeout(uint32_t timeout) override {}

        bool availableforwrite(uint32_t size) override { return size <= m_grant; }

        int32_t write(uint8_t c) override { return write(&c, 1); }
        int32_t write(const uint8_t *c_str) override { return write(c_str, (uint32_t)strlen((const char *)c_str)); }
        int32_t write(const uint8_t *c_str, uint32_t size) override
        {
            uint32_t take = (size < m_grant) ? size : m_grant;
            m_wire->insert(m_wire->end(), c_str, c_str + take);
            m_grant -= take;
            return (int32_t)take;
        }

        int32_t available() override { return 0; }
        uint8_t read() override { return 0; }
        int32_t read(uint8_t *buf, uint32_t size) override { return 0; }

        ipaddress_t getLocalIp() const override { return ipaddress_t(); }
        uint16_t getLocalPort() const override { return 0; }
        ipaddress_t getRemoteIp() const override { return ipaddress_t(); }
        uint16_t getRemotePort() const override { return 0; }
        bool setKeepAlive(uint16_t idleTime, uint16_t interval, uint16_t count) override { return true; }
        void setNoDelay(bool noDelay) override {}

    private:
        pdiutil::vector<uint8_t> *m_wire;
        uint32_t m_grant;
    };

    /**
     * @brief A session past the key exchange, encrypting with fixed keys.
     */
    LWSSHSession *establishedSession(TrickleClient *client)
    {
        LWSSHSession *session = pdiutil::safe_new<LWSSHSession>(static_cast<iClientInterface *>(client));
        memset(session->derived_enc_key_stoc, 0x11, sizeof(session->derived_enc_key_stoc));
        memset(session->derived_iv_stoc, 0x22, sizeof(session->derived_iv_stoc));
        memset(session->derived_mac_key_stoc, 0x33, sizeof(session->derived_mac_key_stoc));
        aesCtrInitWith(session->aes_ctx_stoc, session->derived_enc_key_stoc, session->derived_iv_stoc, nullptr);
        session->m_state = LWSSHSession::SESSION_STATE_SESSION_ESTABLISHED;
        return session;
    }

    pdiutil::vector<uint8_t> payloadOf(uint32_t size, uint8_t seed)
    {
        pdiutil::vector<uint8_t> payload;
        for (uint32_t i = 0; i < size; i++)
        {
            payload.push_back((uint8_t)(seed + i));
        }
        return payload;
    }

    const uint32_t PACKETS = 24;
    const uint32_t PAYLOAD = 1000;
    const uint32_t GRANT = 1000;
}

TEST(sshoutput, a_slowly_drained_queue_never_holds_more_than_its_limit_and_the_wire_gets_every_byte_in_order)
{
    pdiutil::vector<uint8_t> expected;
    srand(7);
    TrickleClient *open = pdiutil::safe_new<TrickleClient>(&expected, 0xFFFFFFFF);
    LWSSHSession *reference = establishedSession(open);
    for (uint32_t i = 0; i < PACKETS; i++)
    {
        pdiutil::vector<uint8_t> payload = payloadOf(PAYLOAD, (uint8_t)i);
        ASSERT_TRUE(send_server_ssh_packet(reference, payload, true));
    }
    ASSERT_TRUE(reference->m_txpending.empty());

    pdiutil::vector<uint8_t> wire;
    srand(7);
    TrickleClient *slow = pdiutil::safe_new<TrickleClient>(&wire, 0);
    LWSSHSession *session = establishedSession(slow);
    uint32_t most = 0;
    for (uint32_t i = 0; i < PACKETS; i++)
    {
        slow->allow(GRANT);
        pdiutil::vector<uint8_t> payload = payloadOf(PAYLOAD, (uint8_t)i);
        ASSERT_TRUE(send_server_ssh_packet(session, payload, true));
        if (session->m_txpending.capacity() > most)
        {
            most = (uint32_t)session->m_txpending.capacity();
        }
    }
    slow->allow(0xFFFFFF);
    ASSERT_TRUE(drain_ssh_output(session));

    ASSERT_LE(most, (uint32_t)SSH_TX_QUEUE_MAX);
    ASSERT_EQ((uint32_t)wire.size(), (uint32_t)expected.size());
    ASSERT_TRUE(0 == memcmp(wire.data(), expected.data(), expected.size()));

    pdiutil::safe_delete(reference);
    pdiutil::safe_delete(session);
}

TEST(sshoutput, the_queue_holds_only_unsent_bytes_after_a_packet_joins_a_partly_sent_one)
{
    pdiutil::vector<uint8_t> wire;
    srand(9);
    TrickleClient *slow = pdiutil::safe_new<TrickleClient>(&wire, 600);
    LWSSHSession *session = establishedSession(slow);

    pdiutil::vector<uint8_t> first = payloadOf(PAYLOAD, 1);
    ASSERT_TRUE(send_server_ssh_packet(session, first, true));
    uint32_t queued = (uint32_t)session->m_txpending.size();
    uint32_t sent = session->m_txsent;
    ASSERT_GT(sent, (uint32_t)0);
    ASSERT_LT(sent, queued);

    pdiutil::vector<uint8_t> second = payloadOf(PAYLOAD, 2);
    ASSERT_TRUE(send_server_ssh_packet(session, second, true));

    ASSERT_EQ(session->m_txsent, (uint32_t)0);
    ASSERT_EQ((uint32_t)session->m_txpending.size(), (queued - sent) + (uint32_t)second.size());
    ASSERT_EQ((uint32_t)wire.size(), sent);

    pdiutil::safe_delete(session);
}

namespace
{
    const uint32_t RACE_ROUNDS = 200;
    const uint32_t RACE_SERVICE = 300;
    const uint32_t RACE_TERMINAL = 800;

    struct race_seen_t
    {
        uint32_t m_service;
        uint32_t m_channel;
        bool m_broken;
    };

    /**
     * @brief Decrypts the wire packet by packet with the fixed keys and counts the
     *        service packets and the terminal's channel data found whole.
     */
    race_seen_t decodeRace(const pdiutil::vector<uint8_t> &wire, uint8_t maclen)
    {
        uint8_t key[32];
        uint8_t iv[16];
        memset(key, 0x11, sizeof(key));
        memset(iv, 0x22, sizeof(iv));
        aes_ctr_t ctx;
        aesCtrInitWith(ctx, key, iv, nullptr);
        race_seen_t seen = {0, 0, false};
        size_t at = 0;
        while (at < wire.size())
        {
            if (wire.size() - at < 16)
            {
                seen.m_broken = true;
                break;
            }
            pdiutil::vector<uint8_t> plain(wire.begin() + at, wire.begin() + at + 16);
            aesCtrXcrypt(ctx, plain.data(), 16);
            uint32_t len = ((uint32_t)plain[0] << 24) | ((uint32_t)plain[1] << 16) | ((uint32_t)plain[2] << 8) | plain[3];
            if (len < 12 || len > 4096 || 0 != (len + 4) % 16 || wire.size() - at < len + 4 + maclen)
            {
                seen.m_broken = true;
                break;
            }
            plain.insert(plain.end(), wire.begin() + at + 16, wire.begin() + at + len + 4);
            aesCtrXcrypt(ctx, plain.data() + 16, len + 4 - 16);
            uint32_t size = len - plain[4] - 1;
            const uint8_t *body = plain.data() + 5;
            bool service = (RACE_SERVICE == size);
            for (uint32_t i = 0; service && i < size; i++)
            {
                service = (0xA5 == body[i]);
            }
            bool channel = (RACE_TERMINAL + 9 == size && SSH2_MSG_CHANNEL_DATA == body[0]);
            for (uint32_t i = 9; channel && i < size; i++)
            {
                channel = ('T' == body[i]);
            }
            if (service)
            {
                seen.m_service++;
            }
            else if (channel)
            {
                seen.m_channel++;
            }
            else
            {
                seen.m_broken = true;
                break;
            }
            at += len + 4 + maclen;
        }
        aesCtrRelease(ctx);
        return seen;
    }
}

TEST(sshoutput, a_task_writing_the_terminal_while_the_service_sends_leaves_every_packet_whole_and_in_order)
{
    pdiutil::vector<uint8_t> wire;
    TrickleClient *open = pdiutil::safe_new<TrickleClient>(&wire, 0xFFFFFFFF);
    LWSSHSession *session = establishedSession(open);
    session->current_channel.ischannelreqsuccess = 2;
    session->current_channel.window_size = 0x7FFFFFFF;
    session->current_channel.max_packet_size = 32768;
    SSHClientInterface *terminal = session->m_sshclient;

    std::thread service([session]() {
        for (uint32_t i = 0; i < RACE_ROUNDS; i++)
        {
            pdiutil::vector<uint8_t> payload(RACE_SERVICE, 0xA5);
            send_server_ssh_packet(session, payload, true);
        }
    });
    std::thread task([terminal]() {
        uint8_t text[RACE_TERMINAL];
        memset(text, 'T', sizeof(text));
        for (uint32_t i = 0; i < RACE_ROUNDS; i++)
        {
            terminal->write(text, sizeof(text));
        }
    });
    service.join();
    task.join();
    ASSERT_TRUE(drain_ssh_output(session));

    race_seen_t seen = decodeRace(wire, session->mac_len);
    ASSERT_FALSE(seen.m_broken);
    ASSERT_EQ(seen.m_service, RACE_ROUNDS);
    ASSERT_EQ(seen.m_channel, RACE_ROUNDS);
    ASSERT_EQ(session->packets_seq_num_stoc, 2 * RACE_ROUNDS);
    pdiutil::safe_delete(session);
}

#endif
