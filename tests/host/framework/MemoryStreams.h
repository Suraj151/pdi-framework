/****************************** Memory Streams *********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Two connected client ends over memory: what one writes the other reads, each
direction holding at most a set number of bytes, and either end can hang up.

Author          : Suraj I.
created Date    : 12th Dec 2026
******************************************************************************/

#ifndef _PDITEST_MEMORY_STREAMS_H_
#define _PDITEST_MEMORY_STREAMS_H_

#include <interface/pdi/middlewares/iClientInterface.h>
#include <cstring>
#include <deque>
#include <functional>

namespace pditest
{

/**
 * @brief One direction of a stream pair: the bytes in flight and how many it holds.
 */
struct MemoryPipe
{
    std::deque<uint8_t> m_bytes;
    uint32_t m_capacity = 4096;

    uint32_t room() const { return m_bytes.size() >= m_capacity ? 0 : (uint32_t)(m_capacity - m_bytes.size()); }
};

/**
 * @brief One end of a stream pair; writes take what the pipe has room for, and a
 *        hook set by the test runs after each write that moved bytes.
 */
class MemoryEnd : public iTcpClientInterface
{

public:

    MemoryEnd(MemoryPipe &in, MemoryPipe &out, bool &up) : m_in(in), m_out(out), m_up(up) {}

    int16_t connect(const uint8_t *, uint16_t) override { m_connects++; m_up = true; return 0; }
    int16_t disconnect() override { m_up = false; return 0; }
    int8_t connected() override { return m_up ? 1 : 0; }
    void setTimeout(uint32_t) override {}

    int32_t write(uint8_t c) override { return write(&c, 1); }
    int32_t write(const uint8_t *c_str) override { return write(c_str, (uint32_t)strlen((const char *)c_str)); }
    int32_t write(const uint8_t *c_str, uint32_t size) override
    {
        if (!m_up) return NET_ERROR_NOT_CONNECTED;
        uint32_t n = size < m_out.room() ? size : m_out.room();
        m_out.m_bytes.insert(m_out.m_bytes.end(), c_str, c_str + n);
        if (n > 0 && m_onWrite) m_onWrite();
        return (int32_t)n;
    }
    bool availableforwrite(uint32_t size) override { return m_up && m_out.room() >= size; }

    int32_t available() override { return (int32_t)m_in.m_bytes.size(); }
    uint8_t read() override
    {
        uint8_t c = 0;
        read(&c, 1);
        return c;
    }
    int32_t read(uint8_t *buf, uint32_t size) override
    {
        uint32_t n = 0;
        while (n < size && !m_in.m_bytes.empty())
        {
            buf[n++] = m_in.m_bytes.front();
            m_in.m_bytes.pop_front();
        }
        return (int32_t)n;
    }

    ipaddress_t getLocalIp() const override { return ipaddress_t(127, 0, 0, 1); }
    uint16_t getLocalPort() const override { return 443; }
    ipaddress_t getRemoteIp() const override { return ipaddress_t(127, 0, 0, 2); }
    uint16_t getRemotePort() const override { return 50000; }
    bool setKeepAlive(uint16_t, uint16_t, uint16_t) override { return true; }
    void setNoDelay(bool) override {}

    std::function<void()> m_onWrite;
    uint32_t m_connects = 0;

private:

    MemoryPipe &m_in;
    MemoryPipe &m_out;
    bool &m_up;
};

/**
 * @brief Two connected ends: a writes what b reads and the other way round.
 */
struct MemoryStreamPair
{
    MemoryPipe m_a_to_b;
    MemoryPipe m_b_to_a;
    bool m_up = true;
    MemoryEnd m_a{m_b_to_a, m_a_to_b, m_up};
    MemoryEnd m_b{m_a_to_b, m_b_to_a, m_up};
};

}

#endif
