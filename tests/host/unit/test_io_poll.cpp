/****************************** Stream Readiness Tests *************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 11th Dec 2026
******************************************************************************/

#include <pditest.h>
#include <utility/iIOInterface.h>

namespace
{
    /**
     * @brief A byte stream that only reports what it holds, so the readiness built
     *        on available(), availableforwrite() and connected() can be checked.
     */
    class PlainStream : public iIOInterface
    {
    public:
        int32_t m_waiting = 0;
        bool m_room = true;
        bool m_up = true;

        int16_t disconnect() override { m_up = false; return 0; }
        int32_t write(uint8_t) override { return m_room ? 1 : 0; }
        int32_t write(const uint8_t *) override { return 0; }
        int32_t write(const uint8_t *, uint32_t size) override { return m_room ? (int32_t)size : 0; }
        uint8_t read() override { return 0; }
        int32_t read(uint8_t *, uint32_t) override { return 0; }
        int32_t available() override { return m_waiting; }
        bool availableforwrite(uint32_t) override { return m_room; }
        int8_t connected() override { return m_up ? 1 : 0; }
    };
}

TEST(iopoll, a_stream_with_bytes_waiting_is_readable_and_one_with_room_is_writable)
{
    PlainStream s;
    ASSERT_EQ((int)s.poll(IO_READY_READ | IO_READY_WRITE), (int)IO_READY_WRITE);
    s.m_waiting = 3;
    ASSERT_EQ((int)s.poll(IO_READY_READ | IO_READY_WRITE), (int)(IO_READY_READ | IO_READY_WRITE));
    ASSERT_EQ((int)s.poll(IO_READY_READ), (int)IO_READY_READ);
    s.m_room = false;
    ASSERT_EQ((int)s.poll(IO_READY_WRITE), 0);
}

TEST(iopoll, a_stream_whose_peer_is_gone_reports_hangup_and_reads_to_its_end)
{
    PlainStream s;
    s.m_up = false;
    ASSERT_EQ((int)s.poll(IO_READY_READ | IO_READY_WRITE), (int)(IO_READY_READ | IO_READY_HANGUP));
    ASSERT_EQ((int)s.poll(IO_READY_WRITE), (int)IO_READY_HANGUP);
}

TEST(iopoll, a_stream_with_no_half_close_says_so)
{
    PlainStream s;
    ASSERT_EQ((int)s.shutdown(IO_SHUT_WRITE), (int)PDI_ERR_NOT_SUPPORTED);
}

TEST(iopoll, a_stream_is_live_while_connected_or_while_its_ended_peer_left_input)
{
    PlainStream s;
    ASSERT_TRUE(s.live());
    ASSERT_FALSE(s.hungUp());
    s.m_up = false;
    s.m_waiting = 4;
    ASSERT_TRUE(s.hungUp());
    ASSERT_FALSE(s.live());
}

namespace
{
    /**
     * @brief A stream whose peer has ended its sending but which is not hung up,
     *        the way a transport with half close reports it.
     */
    class HalfClosedStream : public PlainStream
    {
    public:
        bool m_hungup = false;

        io_ready_t poll(io_ready_t events) override
        {
            io_ready_t ready = (io_ready_t)(events & IO_READY_READ);
            if (!m_hungup && m_room) ready |= (io_ready_t)(events & IO_READY_WRITE);
            if (m_hungup) ready |= IO_READY_HANGUP;
            return ready;
        }
    };
}

TEST(iopoll, a_peer_that_ended_with_input_unread_stays_live_until_it_is_read_or_hung_up)
{
    HalfClosedStream s;
    s.m_up = false;
    s.m_waiting = 4;
    ASSERT_TRUE(s.live());
    s.m_waiting = 0;
    ASSERT_FALSE(s.live());
    s.m_waiting = 4;
    s.m_hungup = true;
    ASSERT_FALSE(s.live());
    ASSERT_TRUE(s.hungUp());
}
