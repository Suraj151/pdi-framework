/**************************** Client Helper Tests *******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Covers how sendPacket waits for room on a connection: a connection that goes
while the send waits ends the wait at once, one that stays but has no room is
given its whole timeout, and one that finds room takes every byte.

Author          : Suraj I.
created Date    : 20th Nov 2026
******************************************************************************/

#include <MountedStack.h>
#include <pditest.h>
#include <helpers/ClientHelper.h>
#include <interface/pdi/impl/log/LoggerInterfaceImpl.h>
#include <string>
#include <vector>

namespace {

/**
 * A connection whose room for writing and whose life the test decides: no room
 * until roomAfter asks, and gone after goneAfter asks when that is set.
 */
class WaitingConnection : public iTcpClientInterface
{
public:
    WaitingConnection(int32_t roomAfter, int32_t goneAfter)
        : m_roomAfter(roomAfter), m_goneAfter(goneAfter), m_asks(0), m_connected(true), m_closes(0) {}

    int16_t connect(const uint8_t *host, uint16_t port) override { return 1; }
    int16_t disconnect() override { return close(); }
    int16_t close() override
    {
        m_closes++;
        m_connected = false;
        return 0;
    }
    int8_t connected() override { return m_connected ? 1 : 0; }
    void setTimeout(uint32_t timeout) override {}
    int32_t write(uint8_t c) override { return write(&c, 1); }
    int32_t write(const uint8_t *c_str) override { return write(c_str, (uint32_t)strlen((const char *)c_str)); }
    int32_t write(const uint8_t *c_str, uint32_t size) override
    {
        if (!m_connected) return -1;
        m_wire.insert(m_wire.end(), c_str, c_str + size);
        return (int32_t)size;
    }
    bool availableforwrite(uint32_t size) override
    {
        m_asks++;
        if (m_goneAfter >= 0 && m_asks > m_goneAfter)
        {
            m_connected = false;
        }
        return m_connected && m_roomAfter >= 0 && m_asks > m_roomAfter;
    }
    int32_t available() override { return 0; }
    uint8_t read() override { return 0; }
    int32_t read(uint8_t *buf, uint32_t size) override { return 0; }
    ipaddress_t getLocalIp() const override { return ipaddress_t(); }
    uint16_t getLocalPort() const override { return 80; }
    ipaddress_t getRemoteIp() const override { return ipaddress_t(); }
    uint16_t getRemotePort() const override { return 4000; }
    bool setKeepAlive(uint16_t idleTime, uint16_t interval, uint16_t count) override { return true; }
    void setNoDelay(bool noDelay) override {}

    std::vector<uint8_t> m_wire;
    int32_t m_roomAfter;
    int32_t m_goneAfter;
    int32_t m_asks;
    bool m_connected;
    int32_t m_closes;
};

uint8_t s_page[1200];

uint16_t s_send_lines = 0;

/** Counts the syslog lines a send reports. */
void countSendLines(logger_type_t, const char *line, uint16_t len)
{
    pdiutil::string text(line, len);
    if (pdiutil::string::npos != text.find("send packet")) s_send_lines++;
}

} // namespace

TEST(clienthelper, a_send_to_a_connection_that_goes_while_it_waits_ends_at_once)
{
    WaitingConnection conn(-1, 3);
    uint32_t began = __i_dvc_ctrl.millis_now();
    ASSERT_FALSE(sendPacket(&conn, s_page, sizeof(s_page), 400, 3000));
    uint32_t took = __i_dvc_ctrl.millis_now() - began;
    ASSERT_TRUE(took < 500);
    ASSERT_EQ(conn.m_wire.size(), (size_t)0);
    ASSERT_EQ(conn.m_closes, 1);
}

TEST(clienthelper, a_send_to_a_connection_that_goes_after_a_first_write_ends_at_once)
{
    WaitingConnection conn(0, 1);
    uint32_t began = __i_dvc_ctrl.millis_now();
    ASSERT_FALSE(sendPacket(&conn, s_page, sizeof(s_page), 400, 3000));
    uint32_t took = __i_dvc_ctrl.millis_now() - began;
    ASSERT_TRUE(took < 500);
    ASSERT_EQ(conn.m_wire.size(), (size_t)400);
}

TEST(clienthelper, a_send_to_a_connection_already_gone_does_not_wait)
{
    WaitingConnection conn(0, -1);
    conn.m_connected = false;
    uint32_t began = __i_dvc_ctrl.millis_now();
    ASSERT_FALSE(sendPacket(&conn, s_page, sizeof(s_page), 400, 3000));
    ASSERT_TRUE(__i_dvc_ctrl.millis_now() - began < 500);
    ASSERT_EQ(conn.m_asks, 0);
}

TEST(clienthelper, a_send_to_a_connection_that_stays_without_room_waits_out_its_timeout)
{
    WaitingConnection conn(-1, -1);
    uint32_t began = __i_dvc_ctrl.millis_now();
    ASSERT_FALSE(sendPacket(&conn, s_page, sizeof(s_page), 400, 300));
    uint32_t took = __i_dvc_ctrl.millis_now() - began;
    ASSERT_TRUE(took >= 300);
    ASSERT_TRUE(took < 2000);
    ASSERT_EQ(conn.m_wire.size(), (size_t)0);
    ASSERT_EQ(conn.m_closes, 1);
}

TEST(clienthelper, a_send_that_finds_room_after_waiting_sends_every_byte)
{
    WaitingConnection conn(5, -1);
    for (uint32_t i = 0; i < sizeof(s_page); i++)
    {
        s_page[i] = (uint8_t)(i * 7);
    }
    ASSERT_TRUE(sendPacket(&conn, s_page, sizeof(s_page), 400, 3000));
    ASSERT_EQ(conn.m_wire.size(), sizeof(s_page));
    ASSERT_EQ(0, memcmp(conn.m_wire.data(), s_page, sizeof(s_page)));
    ASSERT_EQ(conn.m_closes, 0);
}

TEST(clienthelper, a_send_to_a_connection_already_gone_logs_nothing)
{
    WaitingConnection conn(0, -1);
    conn.m_connected = false;
    s_send_lines = 0;
    __log_manager.setSyslogSink(&countSendLines);
    for (int i = 0; i < 5; i++)
    {
        ASSERT_FALSE(sendPacket(&conn, s_page, sizeof(s_page), 400, 3000));
    }
    __log_manager.setSyslogSink(nullptr);
    ASSERT_EQ((int)s_send_lines, 0);
}

TEST(clienthelper, a_send_with_no_buffer_is_logged)
{
    WaitingConnection conn(0, -1);
    s_send_lines = 0;
    __log_manager.setSyslogSink(&countSendLines);
    ASSERT_FALSE(sendPacket(&conn, nullptr, 10, 400, 3000));
    __log_manager.setSyslogSink(nullptr);
    ASSERT_EQ((int)s_send_lines, 1);
}

TEST(clienthelper, a_send_that_times_out_without_room_is_logged_once)
{
    WaitingConnection conn(-1, -1);
    s_send_lines = 0;
    __log_manager.setSyslogSink(&countSendLines);
    ASSERT_FALSE(sendPacket(&conn, s_page, sizeof(s_page), 400, 200));
    __log_manager.setSyslogSink(nullptr);
    ASSERT_EQ((int)s_send_lines, 1);
}

TEST(clienthelper, a_send_to_a_connection_that_goes_while_it_waits_is_not_logged_as_a_timeout)
{
    WaitingConnection conn(-1, 3);
    s_send_lines = 0;
    __log_manager.setSyslogSink(&countSendLines);
    ASSERT_FALSE(sendPacket(&conn, s_page, sizeof(s_page), 400, 3000));
    __log_manager.setSyslogSink(nullptr);
    ASSERT_EQ((int)s_send_lines, 0);
}

namespace {

/**
 * A connection holding bytes to read, counting the calls that take them.
 */
class ReadingConnection : public WaitingConnection
{
public:
    explicit ReadingConnection(const std::string &held) : WaitingConnection(0, -1), m_held(held), m_at(0),
                                                          m_byteReads(0), m_bulkReads(0) {}

    int32_t available() override { return (int32_t)(m_held.size() - m_at); }
    uint8_t read() override
    {
        m_byteReads++;
        return (m_at < m_held.size()) ? (uint8_t)m_held[m_at++] : 0;
    }
    int32_t read(uint8_t *buf, uint32_t size) override
    {
        m_bulkReads++;
        uint32_t n = (uint32_t)(m_held.size() - m_at);
        n = (n < size) ? n : size;
        memcpy(buf, m_held.data() + m_at, n);
        m_at += n;
        return (int32_t)n;
    }

    std::string m_held;
    size_t m_at;
    uint32_t m_byteReads;
    uint32_t m_bulkReads;
};

} // namespace

/**
 * Bytes already waiting are taken in one read rather than one call per byte:
 * on a board each call takes the network stack's lock, which held a download
 * to a tenth of what the link carries.
 */
TEST(clienthelper, a_read_takes_the_bytes_waiting_in_one_call_not_one_per_byte)
{
    std::string body(3000, 'q');
    body[1023] = 'z';
    ReadingConnection conn(body);
    uint8_t buf[1024];

    ASSERT_EQ((int)readPacket(&conn, buf, sizeof(buf), 50, 0), 1024);
    ASSERT_EQ((int)buf[1023], (int)'z');
    ASSERT_EQ((int)buf[0], (int)'q');
    ASSERT_LE(conn.m_bulkReads + conn.m_byteReads, 2u);
    ASSERT_EQ((int)conn.m_at, 1024);
}

/**
 * A read that stops at a character still stops there, the bytes after it left
 * for the next read.
 */
TEST(clienthelper, a_read_to_a_character_stops_at_it)
{
    ReadingConnection conn("HTTP/1.1 200 OK\r\nrest");
    uint8_t buf[64];

    ASSERT_EQ((int)readPacket(&conn, buf, sizeof(buf), 50, '\n'), 17);
    ASSERT_EQ((int)buf[16], (int)'\n');
    ASSERT_EQ((int)conn.m_at, 17);
}
