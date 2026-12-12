/****************************** Socket Tests **********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Real loopback sockets, driven through the interfaces the framework consumes.

Author          : Suraj I.
created Date    : 16th Aug 2026
******************************************************************************/

#include <interface/pdi.h>
#include <pditest.h>
#include <unistd.h>

static const ipaddress_t LOOPBACK(127, 0, 0, 1);

/**
 * connect() takes a NUL terminated host string, not four address bytes, so a
 * name resolves the same way here as it does on a board.
 */
static const uint8_t *LOOPBACK_HOST = (const uint8_t *)"127.0.0.1";

/**
 * Let the peer's data cross the loopback before it is read back.
 */
static void settle()
{
    usleep(20000);
}

/**
 * Stand up a listener on an ephemeral port and connect a client to it,
 * returning the server side of the pair through accepted.
 */
static bool connectedPair(TcpServerInterface &server, TcpClientInterface &client,
                          iClientInterface **accepted)
{
    if (0 != server.begin(0))
    {
        return false;
    }

    if (0 != client.connect(LOOPBACK_HOST, server.getBoundPort()))
    {
        return false;
    }

    for (int attempt = 0; attempt < 50; attempt++)
    {
        *accepted = server.accept();
        if (nullptr != *accepted)
        {
            return true;
        }
        usleep(2000);
    }

    return false;
}

TEST(tcp, a_server_binds_an_ephemeral_port)
{
    TcpServerInterface server;
    ASSERT_EQ(server.begin(0), 0);
    ASSERT_GT(server.getBoundPort(), (uint16_t)0);
    server.close();
}

TEST(tcp, a_fresh_server_has_no_client)
{
    TcpServerInterface server;
    server.begin(0);
    ASSERT_FALSE(server.hasClient());
    ASSERT_NULL(server.accept());
    server.close();
}

TEST(tcp, a_client_connects_and_is_accepted)
{
    TcpServerInterface server;
    TcpClientInterface client;
    iClientInterface *accepted = nullptr;

    ASSERT_TRUE(connectedPair(server, client, &accepted));
    ASSERT_NOT_NULL(accepted);
    ASSERT_EQ(client.connected(), (int8_t)1);

    pdiutil::safe_delete(accepted);
    server.close();
}

TEST(tcp, a_connection_to_a_closed_port_fails)
{
    TcpServerInterface server;
    server.begin(0);
    uint16_t port = server.getBoundPort();
    server.close();

    TcpClientInterface client;
    ASSERT_LT(client.connect(LOOPBACK_HOST, port), (int16_t)0);
}

TEST(tcp, a_client_connects_by_name)
{
    TcpServerInterface server;
    ASSERT_EQ(server.begin(0), 0);

    TcpClientInterface client;
    ASSERT_EQ(client.connect((const uint8_t *)"localhost", server.getBoundPort()), (int16_t)0);

    iClientInterface *accepted = nullptr;
    for (int attempt = 0; attempt < 50 && nullptr == accepted; attempt++)
    {
        accepted = server.accept();
        usleep(2000);
    }

    ASSERT_NOT_NULL(accepted);

    pdiutil::safe_delete(accepted);
    server.close();
}

TEST(tcp, an_unresolvable_host_fails)
{
    TcpClientInterface client;
    ASSERT_LT(client.connect((const uint8_t *)"no.such.host.invalid", (uint16_t)80), (int16_t)0);
}

TEST(tcp, data_travels_from_client_to_server)
{
    TcpServerInterface server;
    TcpClientInterface client;
    iClientInterface *accepted = nullptr;
    ASSERT_TRUE(connectedPair(server, client, &accepted));

    const char *message = "hello over tcp";
    ASSERT_EQ(client.write(message), (int32_t)strlen(message));
    settle();

    uint8_t buf[64];
    memset(buf, 0, sizeof(buf));
    ASSERT_EQ(accepted->read(buf, (uint32_t)strlen(message)), (int32_t)strlen(message));
    ASSERT_STREQ((const char *)buf, message);

    pdiutil::safe_delete(accepted);
    server.close();
}

TEST(tcp, a_client_that_stops_sending_still_reads_the_reply)
{
    TcpServerInterface server;
    TcpClientInterface client;
    iClientInterface *accepted = nullptr;
    ASSERT_TRUE(connectedPair(server, client, &accepted));

    const char *request = "request";
    ASSERT_EQ(client.write(request), (int32_t)strlen(request));
    ASSERT_EQ((int)client.shutdown(IO_SHUT_WRITE), (int)PDI_OK);
    settle();

    uint8_t buf[64];
    memset(buf, 0, sizeof(buf));
    ASSERT_EQ(accepted->read(buf, (uint32_t)strlen(request)), (int32_t)strlen(request));
    ASSERT_STREQ((const char *)buf, request);

    const char *reply = "reply";
    ASSERT_EQ(accepted->write(reply), (int32_t)strlen(reply));
    settle();

    memset(buf, 0, sizeof(buf));
    ASSERT_EQ(client.read(buf, (uint32_t)strlen(reply)), (int32_t)strlen(reply));
    ASSERT_STREQ((const char *)buf, reply);

    pdiutil::safe_delete(accepted);
    server.close();
}

TEST(tcp, after_the_write_side_is_shut_a_write_is_refused)
{
    TcpServerInterface server;
    TcpClientInterface client;
    iClientInterface *accepted = nullptr;
    ASSERT_TRUE(connectedPair(server, client, &accepted));

    ASSERT_EQ((int)client.shutdown(IO_SHUT_WRITE), (int)PDI_OK);
    ASSERT_TRUE(client.write("late") <= 0);

    pdiutil::safe_delete(accepted);
    server.close();
}

TEST(tcp, a_peer_that_ended_reads_as_the_end_not_a_hangup_and_still_takes_a_reply)
{
    TcpServerInterface server;
    TcpClientInterface client;
    iClientInterface *accepted = nullptr;
    ASSERT_TRUE(connectedPair(server, client, &accepted));

    ASSERT_EQ((int)client.shutdown(IO_SHUT_WRITE), (int)PDI_OK);
    settle();

    io_ready_t ready = accepted->poll(IO_READY_READ | IO_READY_WRITE);
    ASSERT_EQ((int)(ready & IO_READY_READ), (int)IO_READY_READ);
    ASSERT_EQ((int)(ready & IO_READY_WRITE), (int)IO_READY_WRITE);
    ASSERT_EQ((int)(ready & (IO_READY_HANGUP | IO_READY_ERROR)), 0);
    ASSERT_EQ((int)accepted->available(), 0);

    ASSERT_EQ(accepted->write("late reply"), 10);
    settle();
    ASSERT_EQ((int)(client.poll(IO_READY_READ | IO_READY_WRITE)), (int)IO_READY_READ);

    uint8_t buf[16];
    memset(buf, 0, sizeof(buf));
    ASSERT_EQ(client.read(buf, 10), 10);
    ASSERT_STREQ((const char *)buf, "late reply");

    pdiutil::safe_delete(accepted);
    server.close();
}

TEST(tcp, once_both_sides_have_ended_the_connection_reads_as_hung_up)
{
    TcpServerInterface server;
    TcpClientInterface client;
    iClientInterface *accepted = nullptr;
    ASSERT_TRUE(connectedPair(server, client, &accepted));

    ASSERT_EQ((int)client.shutdown(IO_SHUT_WRITE), (int)PDI_OK);
    settle();
    ASSERT_EQ((int)accepted->shutdown(IO_SHUT_WRITE), (int)PDI_OK);
    settle();

    ASSERT_EQ((int)(client.poll(IO_READY_READ | IO_READY_WRITE) & (IO_READY_READ | IO_READY_HANGUP | IO_READY_WRITE)), (int)(IO_READY_READ | IO_READY_HANGUP));
    ASSERT_EQ((int)(accepted->poll(IO_READY_WRITE) & (IO_READY_HANGUP | IO_READY_WRITE)), (int)IO_READY_HANGUP);

    pdiutil::safe_delete(accepted);
    server.close();
}

TEST(tcp, data_travels_from_server_to_client)
{
    TcpServerInterface server;
    TcpClientInterface client;
    iClientInterface *accepted = nullptr;
    ASSERT_TRUE(connectedPair(server, client, &accepted));

    const char *message = "hello back";
    accepted->write(message);
    settle();

    uint8_t buf[64];
    memset(buf, 0, sizeof(buf));
    ASSERT_EQ(client.read(buf, (uint32_t)strlen(message)), (int32_t)strlen(message));
    ASSERT_STREQ((const char *)buf, message);

    pdiutil::safe_delete(accepted);
    server.close();
}

TEST(tcp, available_reports_pending_bytes)
{
    TcpServerInterface server;
    TcpClientInterface client;
    iClientInterface *accepted = nullptr;
    ASSERT_TRUE(connectedPair(server, client, &accepted));

    ASSERT_EQ(accepted->available(), 0);
    client.write("1234");
    settle();
    ASSERT_EQ(accepted->available(), 4);

    pdiutil::safe_delete(accepted);
    server.close();
}

TEST(tcp, byte_reads_keep_their_order)
{
    TcpServerInterface server;
    TcpClientInterface client;
    iClientInterface *accepted = nullptr;
    ASSERT_TRUE(connectedPair(server, client, &accepted));

    client.write("abc");
    settle();

    ASSERT_EQ(accepted->read(), (uint8_t)'a');
    ASSERT_EQ(accepted->read(), (uint8_t)'b');
    ASSERT_EQ(accepted->read(), (uint8_t)'c');

    pdiutil::safe_delete(accepted);
    server.close();
}

TEST(tcp, binary_payloads_survive_the_round_trip)
{
    TcpServerInterface server;
    TcpClientInterface client;
    iClientInterface *accepted = nullptr;
    ASSERT_TRUE(connectedPair(server, client, &accepted));

    const uint8_t payload[] = {0x00, 0xFF, 0x0D, 0x0A, 0x1A, 0x7F, 0x80};
    client.write(payload, sizeof(payload));
    settle();

    uint8_t buf[16];
    memset(buf, 0, sizeof(buf));
    ASSERT_EQ(accepted->read(buf, sizeof(payload)), (int32_t)sizeof(payload));
    ASSERT_MEMEQ(buf, payload, sizeof(payload));

    pdiutil::safe_delete(accepted);
    server.close();
}

TEST(tcp, read_string_until_works_across_the_link)
{
    TcpServerInterface server;
    TcpClientInterface client;
    iClientInterface *accepted = nullptr;
    ASSERT_TRUE(connectedPair(server, client, &accepted));

    client.write("GET /index.html HTTP/1.1\r\n");
    settle();

    pdiutil::string line;
    accepted->readLine(line);
    ASSERT_STREQ(line.c_str(), "GET /index.html HTTP/1.1");

    pdiutil::safe_delete(accepted);
    server.close();
}

TEST(tcp, a_closed_peer_shows_as_disconnected)
{
    TcpServerInterface server;
    TcpClientInterface client;
    iClientInterface *accepted = nullptr;
    ASSERT_TRUE(connectedPair(server, client, &accepted));

    client.close();
    settle();

    ASSERT_EQ(accepted->connected(), (int8_t)0);

    pdiutil::safe_delete(accepted);
    server.close();
}

TEST(tcp, the_accept_callback_fires)
{
    static int accepts = 0;
    accepts = 0;

    TcpServerInterface server;
    server.setOnAcceptClientEventCallback([](void *arg) { accepts++; });
    TcpClientInterface client;
    iClientInterface *accepted = nullptr;

    ASSERT_TRUE(connectedPair(server, client, &accepted));
    ASSERT_EQ(accepts, 1);

    pdiutil::safe_delete(accepted);
    server.close();
}

TEST(tcp, endpoints_report_their_addresses)
{
    TcpServerInterface server;
    TcpClientInterface client;
    iClientInterface *accepted = nullptr;
    ASSERT_TRUE(connectedPair(server, client, &accepted));

    ASSERT_EQ(client.getRemotePort(), server.getBoundPort());
    ASSERT_EQ(client.getRemoteIp().ip4[0], (uint8_t)127);
    ASSERT_GT(client.getLocalPort(), (uint16_t)0);

    pdiutil::safe_delete(accepted);
    server.close();
}

TEST(tcp, socket_options_are_accepted)
{
    TcpServerInterface server;
    TcpClientInterface client;
    iClientInterface *accepted = nullptr;
    ASSERT_TRUE(connectedPair(server, client, &accepted));

    ASSERT_TRUE(client.setKeepAlive(10, 5, 3));
    client.setNoDelay(true);
    ASSERT_TRUE(client.availableforwrite(1));

    pdiutil::safe_delete(accepted);
    server.close();
}

TEST(tcp, the_instance_factory_hands_out_sockets)
{
    iTcpServerInterface *server = __i_instance.getNewTcpServerInstance();
    iTcpClientInterface *clientside = __i_instance.getNewTcpClientInstance();

    ASSERT_NOT_NULL(server);
    ASSERT_NOT_NULL(clientside);

    pdiutil::safe_delete(server);
    pdiutil::safe_delete(clientside);
}

static int s_udp_packets = 0;
static uint8_t s_udp_payload[64];
static uint16_t s_udp_len = 0;

static void onUdpPacket(void *arg)
{
    udp_packet_t *packet = (udp_packet_t *)arg;
    s_udp_packets++;
    s_udp_len = packet->m_len;
    if (s_udp_len <= sizeof(s_udp_payload))
    {
        memcpy(s_udp_payload, packet->m_data, s_udp_len);
    }
}

TEST(udp, binds_an_ephemeral_port)
{
    UdpInterface udp;
    ASSERT_TRUE(udp.begin(0));
    ASSERT_GT(udp.getBoundPort(), (uint16_t)0);
    udp.close();
}

TEST(udp, a_datagram_reaches_the_callback)
{
    UdpInterface receiver;
    UdpInterface sender;

    s_udp_packets = 0;
    s_udp_len = 0;

    ASSERT_TRUE(receiver.begin(0));
    receiver.setOnPacketCallback(onUdpPacket);
    ASSERT_TRUE(sender.begin(0));

    const char *message = "udp payload";
    ASSERT_GT(sender.send((const uint8_t *)message, (uint16_t)strlen(message), LOOPBACK,
                          receiver.getBoundPort()),
              0);
    settle();

    ASSERT_EQ(receiver.service(), (uint16_t)1);
    ASSERT_EQ(s_udp_packets, 1);
    ASSERT_EQ(s_udp_len, (uint16_t)strlen(message));
    ASSERT_MEMEQ(s_udp_payload, message, s_udp_len);

    receiver.close();
    sender.close();
}

TEST(udp, the_sender_address_is_reported)
{
    static ipaddress_t seen;
    static uint16_t seenport = 0;
    seenport = 0;

    UdpInterface receiver;
    UdpInterface sender;

    ASSERT_TRUE(receiver.begin(0));
    receiver.setOnPacketCallback([](void *arg) {
        udp_packet_t *packet = (udp_packet_t *)arg;
        seen = packet->m_src_ip;
        seenport = packet->m_src_port;
    });
    ASSERT_TRUE(sender.begin(0));

    sender.send((const uint8_t *)"x", 1, LOOPBACK, receiver.getBoundPort());
    settle();
    receiver.service();

    ASSERT_EQ(seen.ip4[0], (uint8_t)127);
    ASSERT_EQ(seenport, sender.getBoundPort());

    receiver.close();
    sender.close();
}

TEST(udp, several_datagrams_are_all_delivered)
{
    UdpInterface receiver;
    UdpInterface sender;

    s_udp_packets = 0;

    ASSERT_TRUE(receiver.begin(0));
    receiver.setOnPacketCallback(onUdpPacket);
    ASSERT_TRUE(sender.begin(0));

    for (int i = 0; i < 3; i++)
    {
        sender.send((const uint8_t *)"pkt", 3, LOOPBACK, receiver.getBoundPort());
    }
    settle();

    ASSERT_EQ(receiver.service(), (uint16_t)3);
    ASSERT_EQ(s_udp_packets, 3);

    receiver.close();
    sender.close();
}

TEST(udp, service_on_an_idle_socket_delivers_nothing)
{
    UdpInterface receiver;
    ASSERT_TRUE(receiver.begin(0));
    receiver.setOnPacketCallback(onUdpPacket);

    ASSERT_EQ(receiver.service(), (uint16_t)0);
    receiver.close();
}

TEST(udp, sending_before_bind_is_refused)
{
    UdpInterface udp;
    ASSERT_LT(udp.send((const uint8_t *)"x", 1, LOOPBACK, 9999), 0);
}

TEST(udp, the_serve_loop_pump_drains_open_sockets)
{
    UdpInterface receiver;
    UdpInterface sender;

    s_udp_packets = 0;

    ASSERT_TRUE(receiver.begin(0));
    receiver.setOnPacketCallback(onUdpPacket);
    ASSERT_TRUE(sender.begin(0));

    sender.send((const uint8_t *)"pumped", 6, LOOPBACK, receiver.getBoundPort());
    settle();

    // this is what the device control interface calls out of handleEvents
    __i_dvc_ctrl.handleEvents();
    ASSERT_EQ(s_udp_packets, 1);

    receiver.close();
    sender.close();
}

TEST(udp, the_instance_factory_hands_out_sockets)
{
    iUdpInterface *udp = __i_instance.getNewUdpInstance();
    ASSERT_NOT_NULL(udp);
    pdiutil::safe_delete(udp);
}

TEST(tcp, a_connect_asked_not_to_wait_returns_at_once_and_comes_up)
{
    TcpServerInterface server;
    ASSERT_EQ(server.begin(0), 0);

    TcpClientInterface client;
    client.setTimeout(0);
    int16_t started = client.connect(LOOPBACK_HOST, server.getBoundPort());
    ASSERT_TRUE(0 == started || PDI_ERR_AGAIN == started);

    bool up = false;
    for (int attempt = 0; attempt < 100 && !up; attempt++)
    {
        up = 1 == client.connected();
        if (!up)
        {
            usleep(2000);
        }
    }
    ASSERT_TRUE(up);

    iClientInterface *accepted = nullptr;
    for (int attempt = 0; attempt < 50 && nullptr == accepted; attempt++)
    {
        accepted = server.accept();
        if (nullptr == accepted)
        {
            usleep(2000);
        }
    }
    ASSERT_TRUE(nullptr != accepted);
    ASSERT_EQ(client.write((const uint8_t *)"hi", 2), 2);
    pdiutil::safe_delete(accepted);
}

TEST(tcp, a_connect_asked_not_to_wait_to_a_closed_port_never_reports_up)
{
    TcpServerInterface server;
    server.begin(0);
    uint16_t port = server.getBoundPort();
    server.close();

    TcpClientInterface client;
    client.setTimeout(0);
    int16_t started = client.connect(LOOPBACK_HOST, port);
    for (int attempt = 0; attempt < 20; attempt++)
    {
        ASSERT_EQ((int)client.connected(), 0);
        usleep(2000);
    }
    ASSERT_TRUE(started < 0);
}

TEST(udp, a_queued_datagram_is_taken_whole_with_its_sender_then_nothing_waits)
{
    UdpInterface receiver;
    UdpInterface sender;
    ASSERT_TRUE(receiver.begin(0));
    ASSERT_TRUE(receiver.setReceiveQueue(256));
    ASSERT_TRUE(sender.begin(0));
    ASSERT_EQ((int)receiver.poll(IO_READY_READ | IO_READY_WRITE), (int)IO_READY_WRITE);

    ASSERT_EQ(sender.send((const uint8_t *)"first", 5, LOOPBACK, receiver.getBoundPort()), 5);
    ASSERT_EQ(sender.send((const uint8_t *)"second", 6, LOOPBACK, receiver.getBoundPort()), 6);
    settle();
    ASSERT_EQ(receiver.service(), (uint16_t)2);
    ASSERT_EQ((int)(receiver.poll(IO_READY_READ) & IO_READY_READ), (int)IO_READY_READ);

    uint8_t buf[32];
    ipaddress_t from;
    uint16_t fromport = 0;
    bool cut = true;
    ASSERT_EQ(receiver.recvFrom(buf, sizeof(buf), &from, &fromport, &cut), 5);
    ASSERT_MEMEQ(buf, "first", 5);
    ASSERT_FALSE(cut);
    ASSERT_TRUE(from == LOOPBACK);
    ASSERT_EQ(fromport, sender.getBoundPort());
    ASSERT_EQ(receiver.recvFrom(buf, sizeof(buf)), 6);
    ASSERT_MEMEQ(buf, "second", 6);
    ASSERT_EQ(receiver.recvFrom(buf, sizeof(buf)), (int32_t)PDI_ERR_AGAIN);
    ASSERT_EQ((int)(receiver.poll(IO_READY_READ) & IO_READY_READ), 0);

    receiver.close();
    sender.close();
}

TEST(udp, a_datagram_longer_than_the_buffer_is_cut_and_said_so)
{
    UdpInterface receiver;
    UdpInterface sender;
    ASSERT_TRUE(receiver.begin(0));
    ASSERT_TRUE(receiver.setReceiveQueue(256));
    ASSERT_TRUE(sender.begin(0));

    uint8_t big[100];
    for (uint16_t i = 0; i < sizeof(big); i++) big[i] = (uint8_t)i;
    ASSERT_EQ(sender.send(big, sizeof(big), LOOPBACK, receiver.getBoundPort()), (int32_t)sizeof(big));
    ASSERT_EQ(sender.send((const uint8_t *)"next", 4, LOOPBACK, receiver.getBoundPort()), 4);
    settle();
    receiver.service();

    uint8_t buf[10];
    bool cut = false;
    ASSERT_EQ(receiver.recvFrom(buf, sizeof(buf), nullptr, nullptr, &cut), 10);
    ASSERT_TRUE(cut);
    ASSERT_MEMEQ(buf, big, 10);
    ASSERT_EQ(receiver.recvFrom(buf, sizeof(buf), nullptr, nullptr, &cut), 4);
    ASSERT_FALSE(cut);
    ASSERT_MEMEQ(buf, "next", 4);

    receiver.close();
    sender.close();
}

TEST(udp, a_full_queue_drops_whole_datagrams_and_counts_them)
{
    UdpInterface receiver;
    UdpInterface sender;
    ASSERT_TRUE(receiver.begin(0));
    ASSERT_FALSE(receiver.setReceiveQueue(UDP_QUEUE_HEADER));
    ASSERT_TRUE(receiver.setReceiveQueue(UDP_QUEUE_HEADER + 8));
    ASSERT_EQ((int)receiver.receiveQueueSize(), UDP_QUEUE_HEADER + 8);
    ASSERT_TRUE(sender.begin(0));

    ASSERT_EQ(sender.send((const uint8_t *)"12345678", 8, LOOPBACK, receiver.getBoundPort()), 8);
    ASSERT_EQ(sender.send((const uint8_t *)"x", 1, LOOPBACK, receiver.getBoundPort()), 1);
    ASSERT_EQ(sender.send((const uint8_t *)"123456789", 9, LOOPBACK, receiver.getBoundPort()), 9);
    settle();
    receiver.service();
    ASSERT_EQ(receiver.droppedCount(), (uint32_t)2);

    uint8_t buf[16];
    ASSERT_EQ(receiver.recvFrom(buf, sizeof(buf)), 8);
    ASSERT_MEMEQ(buf, "12345678", 8);
    ASSERT_EQ(receiver.recvFrom(buf, sizeof(buf)), (int32_t)PDI_ERR_AGAIN);

    receiver.close();
    sender.close();
}

TEST(udp, a_socket_with_a_callback_queues_nothing_and_one_without_either_drops)
{
    UdpInterface receiver;
    UdpInterface sender;
    s_udp_packets = 0;
    ASSERT_TRUE(receiver.begin(0));
    ASSERT_TRUE(receiver.setReceiveQueue(256));
    receiver.setOnPacketCallback(onUdpPacket);
    ASSERT_TRUE(sender.begin(0));

    ASSERT_EQ(sender.send((const uint8_t *)"cb", 2, LOOPBACK, receiver.getBoundPort()), 2);
    settle();
    receiver.service();
    ASSERT_EQ(s_udp_packets, 1);
    uint8_t buf[8];
    ASSERT_EQ(receiver.recvFrom(buf, sizeof(buf)), (int32_t)PDI_ERR_AGAIN);

    receiver.setOnPacketCallback(nullptr);
    ASSERT_TRUE(receiver.setReceiveQueue(0));
    ASSERT_EQ(sender.send((const uint8_t *)"lost", 4, LOOPBACK, receiver.getBoundPort()), 4);
    settle();
    receiver.service();
    ASSERT_EQ(receiver.droppedCount(), (uint32_t)1);
    ASSERT_EQ(receiver.recvFrom(buf, sizeof(buf)), (int32_t)PDI_ERR_AGAIN);

    receiver.close();
    sender.close();
}

TEST(udp, binds_to_a_given_local_address_and_refuses_one_it_does_not_hold)
{
    UdpInterface udp;
    ASSERT_TRUE(udp.bind(LOOPBACK, 0));
    ASSERT_GT(udp.getBoundPort(), (uint16_t)0);
    udp.close();
    ASSERT_FALSE(udp.bind(ipaddress_t(192, 0, 2, 1), 0));
    ASSERT_EQ((int)udp.poll(IO_READY_WRITE), 0);
}

TEST(tcp, a_listener_on_a_given_address_reports_a_waiting_connection_through_poll)
{
    TcpServerInterface server;
    ASSERT_EQ(server.listen(LOOPBACK, 0, 2), 0);
    ASSERT_GT(server.getBoundPort(), (uint16_t)0);
    ASSERT_EQ((int)server.poll(IO_READY_READ), 0);

    TcpClientInterface client;
    ASSERT_EQ(client.connect(LOOPBACK_HOST, server.getBoundPort()), 0);
    int ready = 0;
    for (int attempt = 0; attempt < 50 && 0 == ready; attempt++)
    {
        ready = (int)server.poll(IO_READY_READ);
        usleep(2000);
    }
    ASSERT_EQ(ready, (int)IO_READY_READ);
    iClientInterface *accepted = server.accept();
    ASSERT_TRUE(nullptr != accepted);
    ASSERT_EQ((int)server.poll(IO_READY_READ), 0);

    pdiutil::safe_delete(accepted);
    server.close();
}

TEST(tcp, a_listener_refuses_an_address_this_machine_does_not_hold)
{
    TcpServerInterface server;
    ASSERT_TRUE(server.listen(ipaddress_t(192, 0, 2, 1), 0, 1) < 0);
    ASSERT_EQ((int)server.poll(IO_READY_READ), 0);
}
