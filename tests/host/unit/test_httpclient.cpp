/**************************** HTTP Client Tests *******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Covers how a response is read back: which line the status is taken from, and
that a header carrying a version string of its own cannot stand in for it.

Author          : Suraj I.
created Date    : 10th Sep 2026
******************************************************************************/

#include <MountedStack.h>
#include <ShellHarness.h>
#include <pditest.h>

#include <transports/http/HTTPClient.h>

#if defined(__SANITIZE_ADDRESS__)
extern "C" size_t __sanitizer_get_current_allocated_bytes();
#else
#include <malloc.h>
#endif

#ifdef ENABLE_HTTP_CLIENT

namespace {

/**
 * A client that answers from a scripted response instead of a socket, so a
 * reply can be shaped byte for byte and no listener is needed.
 */
class ReplayClient : public iClientInterface
{

public:

    ReplayClient(const char *response, bool closes_when_drained = false)
        : m_at(0), m_connected(1), m_closes_when_drained(closes_when_drained)
    {
        m_response = response;
        m_size = (uint32_t)strlen(response);
    }

    int16_t connect(const uint8_t *host, uint16_t port) override { m_connected = 1; return 1; }
    int16_t disconnect() override { m_connected = 0; return 1; }
    int8_t connected() override { return (m_closes_when_drained && m_at >= m_size) ? 0 : m_connected; }
    void setTimeout(uint32_t timeout) override {}

    int32_t write(uint8_t c) override { return 1; }
    int32_t write(const uint8_t *c_str) override { return (int32_t)strlen((const char *)c_str); }
    int32_t write(const uint8_t *c_str, uint32_t size) override { return (int32_t)size; }

    int32_t available() override { return (int32_t)(m_size - m_at); }

    uint8_t read() override
    {
        if (m_at >= m_size) return 0;
        return (uint8_t)m_response[m_at++];
    }

    int32_t read(uint8_t *buf, uint32_t size) override
    {
        uint32_t taken = 0;
        while (taken < size && m_at < m_size) {
            buf[taken++] = (uint8_t)m_response[m_at++];
        }
        return (int32_t)taken;
    }

private:

    const char *m_response;
    uint32_t m_size;
    uint32_t m_at;
    int8_t m_connected;
    bool m_closes_when_drained;
};

/**
 * Sends one GET through a scripted reply and reports how long the client held
 * on to it and what body it kept.
 */
static uint32_t getThrough(ReplayClient &client, int16_t &status, pdiutil::string &body)
{
    Http_Client http;
    http.Begin();
    http.SetClient(&client);

    uint32_t began = __i_dvc_ctrl.millis_now();
    status = http.Get("http://127.0.0.1:8080/v");
    uint32_t took = __i_dvc_ctrl.millis_now() - began;

    char *resp = nullptr;
    int16_t len = 0;
    http.GetResponse(resp, len);
    body.clear();
    if (nullptr != resp && len > 0) body.assign(resp, (pdiutil::string::size_type)len);

    http.End();
    return took;
}

/**
 * Runs one scripted response through a download and reports what the body
 * collector received, so a status misread shows up as a refused transfer.
 */
static int64_t downloadThrough(const char *response, pdiutil::string &body,
                               const char *from = nullptr)
{
    ReplayClient client(response);
    Http_Client http;

    http.Begin();
    http.SetClient(&client);

    body.clear();

    pdiutil::string url = CHARPTR_WRAP("http://127.0.0.1:8080/f.txt");
    if (nullptr != from)
    {
        url = from;
    }
    int64_t got = http.DownloadStream(url.c_str(), [&body](const uint8_t *buf, uint64_t sz) -> bool {
        if (nullptr != buf) {
            body.append((const char *)buf, (pdiutil::string::size_type)sz);
        }
        return true;
    });

    http.End();

    return got;
}

}

TEST(httpclient, a_plain_response_streams_its_body)
{
    pdiutil::string body;
    int64_t got = downloadThrough(
        "HTTP/1.1 200 OK\r\nContent-Length: 5\r\n\r\nhello", body);

    ASSERT_EQ((int)got, 5);
    ASSERT_STREQ(body.c_str(), "hello");
}

TEST(httpclient, a_server_header_naming_a_version_does_not_become_the_status)
{
    pdiutil::string body;
    int64_t got = downloadThrough(
        "HTTP/1.1 200 OK\r\n"
        "Server: SimpleHTTP/0.6 Python/3.12.3\r\n"
        "Content-Length: 5\r\n\r\nhello", body);

    ASSERT_EQ((int)got, 5);
    ASSERT_STREQ(body.c_str(), "hello");
}

TEST(httpclient, a_header_carrying_a_whole_status_line_does_not_replace_it)
{
    pdiutil::string body;
    int64_t got = downloadThrough(
        "HTTP/1.1 200 OK\r\n"
        "X-Note: HTTP/9.9 404 nope\r\n"
        "Content-Length: 5\r\n\r\nhello", body);

    ASSERT_EQ((int)got, 5);
    ASSERT_STREQ(body.c_str(), "hello");
}

TEST(httpclient, a_status_that_is_not_ok_refuses_the_transfer)
{
    pdiutil::string body;
    int64_t got = downloadThrough(
        "HTTP/1.1 404 Not Found\r\nContent-Length: 3\r\n\r\nno!", body);

    ASSERT_LT((int)got, 0);
    ASSERT_TRUE(body.empty());
}

TEST(httpclient, a_status_on_the_first_line_is_read_whatever_the_version)
{
    pdiutil::string body;
    int64_t got = downloadThrough(
        "HTTP/1.0 200 OK\r\nContent-Length: 5\r\n\r\nhello", body);

    ASSERT_EQ((int)got, 5);
    ASSERT_STREQ(body.c_str(), "hello");
}

TEST(httpclient, a_reply_whose_lines_end_in_a_bare_feed_is_read)
{
    pdiutil::string body;
    int64_t got = downloadThrough(
        "HTTP/1.1 200 OK\nContent-Length: 5\n\nhello", body);

    ASSERT_EQ((int)got, 5);
    ASSERT_STREQ(body.c_str(), "hello");
}

TEST(httpclient, a_reply_whose_header_block_is_empty_is_read)
{
    pdiutil::string body;
    int64_t got = downloadThrough("HTTP/1.1 200 OK\n\nhello", body);

    ASSERT_EQ((int)got, 5);
    ASSERT_STREQ(body.c_str(), "hello");
}

TEST(httpclient, a_url_carrying_a_colon_without_a_host_is_refused)
{
    pdiutil::string body;
    const char *reply = "HTTP/1.1 200 OK\r\nContent-Length: 5\r\n\r\nhello";

    ASSERT_TRUE(downloadThrough(reply, body, "http:") < 0);
    ASSERT_TRUE(downloadThrough(reply, body, "https:") < 0);
    ASSERT_TRUE(downloadThrough(reply, body, "http:/") < 0);
    ASSERT_TRUE(downloadThrough(reply, body, "nohost:x") < 0);
}

TEST(httpclient, a_url_padded_with_leading_space_is_still_read)
{
    pdiutil::string body;
    int64_t got = downloadThrough(
        "HTTP/1.1 200 OK\r\nContent-Length: 5\r\n\r\nhello", body,
        "   http://127.0.0.1:8080/f.txt");

    ASSERT_EQ((int)got, 5);
    ASSERT_STREQ(body.c_str(), "hello");
}

TEST(httpclient, a_path_naming_https_does_not_make_a_plain_url_secure)
{
    pdiutil::string body;
    int64_t got = downloadThrough(
        "HTTP/1.1 200 OK\r\nContent-Length: 5\r\n\r\nhello", body,
        "http://127.0.0.1:8080/redirect?to=https");

    ASSERT_EQ((int)got, 5);
    ASSERT_STREQ(body.c_str(), "hello");
}

namespace {

/**
 * Bytes the process holds on its heap right now.
 */
static size_t liveHeapBytes()
{
#if defined(__SANITIZE_ADDRESS__)
    return __sanitizer_get_current_allocated_bytes();
#else
    return mallinfo2().uordblks;
#endif
}

} // namespace

TEST(httpclient, a_url_set_again_without_ending_the_request_holds_no_more_heap)
{
    Http_Client client;
    const char *url = "http://127.0.0.1:8080/files/one.bin";

    ASSERT_TRUE(client.SetUrl(url));
    size_t settled = liveHeapBytes();

    for (int i = 0; i < 64; i++) {
        ASSERT_TRUE(client.SetUrl(url));
    }

    ASSERT_EQ((long)liveHeapBytes(), (long)settled);
}

TEST(httpclient, a_plain_url_after_a_secure_one_is_not_secure)
{
    http_req_t request;

    ASSERT_TRUE(request.init("https://127.0.0.1/a"));
    ASSERT_TRUE(request.isHttps);
    ASSERT_EQ((int)request.port, 443);

    ASSERT_TRUE(request.init("http://127.0.0.1/b"));
    ASSERT_FALSE(request.isHttps);
    ASSERT_EQ((int)request.port, 80);
    ASSERT_STREQ(request.host, "127.0.0.1");
    ASSERT_STREQ(request.uri, "/b");

    ASSERT_TRUE(request.init("http://127.0.0.1:8080"));
    ASSERT_FALSE(request.isHttps);
    ASSERT_EQ((int)request.port, 8080);
    ASSERT_TRUE(nullptr == request.uri);
}

TEST(httpclient, a_reply_whose_length_has_arrived_is_not_waited_on)
{
    ReplayClient client("HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\nok");
    int16_t status = 0;
    pdiutil::string body;

    uint32_t took = getThrough(client, status, body);

    ASSERT_EQ((int)status, (int)HTTP_RESP_OK);
    ASSERT_STREQ(body.c_str(), "ok");
    ASSERT_LT(took, (uint32_t)(HTTP_CLIENT_MAX_READ_MS / 3));
}

TEST(httpclient, an_empty_reply_with_a_length_of_zero_is_not_waited_on)
{
    ReplayClient client("HTTP/1.1 200 OK\r\nContent-Length: 0\r\n\r\n");
    int16_t status = 0;
    pdiutil::string body;

    uint32_t took = getThrough(client, status, body);

    ASSERT_EQ((int)status, (int)HTTP_RESP_OK);
    ASSERT_STREQ(body.c_str(), "");
    ASSERT_LT(took, (uint32_t)(HTTP_CLIENT_MAX_READ_MS / 3));
}

TEST(httpclient, a_reply_the_server_closes_after_is_not_waited_on)
{
    ReplayClient client("HTTP/1.1 200 OK\r\nConnection: close\r\n\r\nok", true);
    int16_t status = 0;
    pdiutil::string body;

    uint32_t took = getThrough(client, status, body);

    ASSERT_EQ((int)status, (int)HTTP_RESP_OK);
    ASSERT_STREQ(body.c_str(), "ok");
    ASSERT_LT(took, (uint32_t)(HTTP_CLIENT_MAX_READ_MS / 3));
}

TEST(httpclient, a_reply_longer_than_its_length_keeps_only_the_length)
{
    ReplayClient client("HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\nokEXTRA");
    int16_t status = 0;
    pdiutil::string body;

    getThrough(client, status, body);

    ASSERT_EQ((int)status, (int)HTTP_RESP_OK);
    ASSERT_STREQ(body.c_str(), "ok");
}

TEST(httpclient, a_reply_with_no_length_on_an_open_connection_still_gets_its_wait)
{
    ReplayClient client("HTTP/1.1 200 OK\r\n\r\nok");
    int16_t status = 0;
    pdiutil::string body;

    uint32_t took = getThrough(client, status, body);

    ASSERT_EQ((int)status, (int)HTTP_RESP_OK);
    ASSERT_STREQ(body.c_str(), "ok");
    ASSERT_GE(took, (uint32_t)(HTTP_CLIENT_MAX_READ_MS - 100));
}

namespace {

/**
 * Runs the scheduler until the flag is raised or the time is up, the way the
 * loop would carry an async response to its callback.
 */
static bool tickUntil(const bool &raised, uint32_t milliseconds)
{
    pditest::readyScheduler();
    uint32_t began = __i_dvc_ctrl.millis_now();
    while (!raised && (__i_dvc_ctrl.millis_now() - began) < milliseconds)
    {
        __i_dvc_ctrl.wait(1);
        __task_scheduler.handle_tasks();
    }
    return raised;
}

/**
 * Hands a response still waiting over to its callback before the client
 * leaves scope, so a test that stops early leaves no watcher behind.
 */
struct Drained
{
    Http_Client &m_http;

    ~Drained()
    {
        uint32_t began = __i_dvc_ctrl.millis_now();
        while (HTTP_ASYNC_IDLE != m_http.GetAsyncState() && (__i_dvc_ctrl.millis_now() - began) < 200)
        {
            __i_dvc_ctrl.wait(1);
            __task_scheduler.handle_tasks();
        }
    }
};

}

TEST(httpclient, a_response_waiting_for_its_callback_refuses_every_other_request)
{
    pditest::readyScheduler();
    ReplayClient client("HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\nok");
    Http_Client http;

    ASSERT_TRUE(http.Begin());
    http.SetClient(&client);

    bool delivered = false;
    Drained drained{http};
    http.GetAsync("http://127.0.0.1:8080/v", [&delivered](void *) { delivered = true; });

    ASSERT_FALSE(delivered);
    ASSERT_TRUE(HTTP_ASYNC_IDLE != http.GetAsyncState());
    ASSERT_FALSE(http.Begin());
    ASSERT_EQ((int)http.DownloadStream("http://127.0.0.1:8080/f", [](const uint8_t *, uint64_t) -> bool { return true; }),
              (int)PDI_ERR_BUSY);

    ASSERT_TRUE(tickUntil(delivered, 200));
    http.End();
}

TEST(httpclient, a_callback_reads_its_response_whole_and_finds_the_client_free)
{
    ReplayClient client("HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\nok");
    Http_Client http;

    ASSERT_TRUE(http.Begin());
    http.SetClient(&client);

    bool delivered = false;
    int status = 0;
    pdiutil::string body;
    bool idle = false;
    Drained drained{http};
    http.GetAsync("http://127.0.0.1:8080/v", [&](void *arg) {
        Http_Client *c = reinterpret_cast<Http_Client *>(arg);
        char *resp = nullptr;
        int16_t len = 0;
        status = c->GetResponse(resp, len);
        if (nullptr != resp) body.assign(resp, (pdiutil::string::size_type)len);
        idle = (HTTP_ASYNC_IDLE == c->GetAsyncState());
        delivered = true;
    });

    ASSERT_TRUE(tickUntil(delivered, 200));
    ASSERT_EQ(status, (int)HTTP_RESP_OK);
    ASSERT_STREQ(body.c_str(), "ok");
    ASSERT_TRUE(idle);
    ASSERT_TRUE(http.Begin());
    http.End();
}

TEST(httpclient, another_user_beginning_cannot_wipe_a_waiting_response)
{
    ReplayClient client("HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\nok");
    Http_Client http;

    ASSERT_TRUE(http.Begin());
    http.SetClient(&client);

    bool delivered = false;
    pdiutil::string body;
    Drained drained{http};
    http.GetAsync("http://127.0.0.1:8080/v", [&](void *arg) {
        char *resp = nullptr;
        int16_t len = 0;
        reinterpret_cast<Http_Client *>(arg)->GetResponse(resp, len);
        if (nullptr != resp) body.assign(resp, (pdiutil::string::size_type)len);
        delivered = true;
    });

    http.Begin();
    http.SetUserAgent("someone-else");

    ASSERT_TRUE(tickUntil(delivered, 200));
    ASSERT_STREQ(body.c_str(), "ok");
    http.End();
}

namespace {

/**
 * A server that never answers the connect: the attempt lasts as long as the
 * client was told to wait, the way a port's connect does.
 */
class DeadServer : public iClientInterface
{

public:

    DeadServer() : m_timeout(0), m_attempts(0) {}

    int16_t connect(const uint8_t *host, uint16_t port) override
    {
        m_attempts++;
        uint32_t began = __i_dvc_ctrl.millis_now();
        while ((__i_dvc_ctrl.millis_now() - began) < m_timeout)
        {
            __i_dvc_ctrl.wait(1);
        }
        return PDI_ERR_TIMEOUT;
    }
    int16_t disconnect() override { return 1; }
    int8_t connected() override { return 0; }
    void setTimeout(uint32_t timeout) override { m_timeout = timeout; }

    int32_t write(uint8_t c) override { return 0; }
    int32_t write(const uint8_t *c_str) override { return 0; }
    int32_t write(const uint8_t *c_str, uint32_t size) override { return 0; }
    int32_t available() override { return 0; }
    uint8_t read() override { return 0; }
    int32_t read(uint8_t *buf, uint32_t size) override { return 0; }

    uint32_t m_timeout;
    uint32_t m_attempts;
};

/**
 * A scripted reply that also keeps every byte the client sent.
 */
class RecordingClient : public ReplayClient
{

public:

    RecordingClient(const char *response) : ReplayClient(response) {}

    int32_t write(uint8_t c) override { m_sent.append(1, (char)c); return 1; }
    int32_t write(const uint8_t *c_str) override
    {
        m_sent.append((const char *)c_str);
        return (int32_t)strlen((const char *)c_str);
    }
    int32_t write(const uint8_t *c_str, uint32_t size) override
    {
        m_sent.append((const char *)c_str, (pdiutil::string::size_type)size);
        return (int32_t)size;
    }

    pdiutil::string m_sent;
};

/**
 * Reaches the hand-over an async stream makes between its task and the loop,
 * so the hand-over can be driven from one thread.
 */
struct StreamProbe : public Http_Client
{
    void open()
    {
        m_async_buf = pdiutil::safe_new_array<uint8_t>(HTTP_ASYNC_STREAM_BUF_SIZE);
        m_async_buf_len = 0;
        m_async_hint = 0;
        m_async_hinted = false;
        m_async_cancel = false;
        m_async_result = 0;
        m_async_state = HTTP_ASYNC_RUNNING;
    }

    bool take(const uint8_t *buf, uint64_t size) { return takeAsyncChunk(buf, size); }
    void end(int64_t result) { endAsyncStream(result); }
    bool holdsBuffer() const { return nullptr != m_async_buf; }
    iClientInterface *client() const { return m_client; }
};

}

TEST(httpclient, a_server_that_never_answers_holds_the_caller_at_most_two_seconds)
{
    DeadServer server;
    Http_Client http;

    ASSERT_TRUE(http.Begin());
    http.SetClient(&server);

    uint32_t began = __i_dvc_ctrl.millis_now();
    int16_t status = http.Get("http://127.0.0.1:8080/v");
    uint32_t took = __i_dvc_ctrl.millis_now() - began;

    ASSERT_EQ((int)status, (int)HTTP_RESP_MAX);
    ASSERT_EQ(server.m_attempts, (uint32_t)1);
    ASSERT_LE(took, (uint32_t)2100);
    ASSERT_GE(took, (uint32_t)1900);
    http.End();
}

TEST(httpclient, a_post_started_without_waiting_hands_its_reply_to_the_callback)
{
    RecordingClient client("HTTP/1.1 201 Created\r\nContent-Length: 4\r\n\r\ndone");
    Http_Client http;

    ASSERT_TRUE(http.Begin());
    http.SetClient(&client);

    bool delivered = false;
    int status = 0;
    pdiutil::string body;
    bool idle = false;
    Drained drained{http};
    char payload[] = "{\"pin\":4}";
    ASSERT_GE((int)http.PostAsync("http://127.0.0.1:8080/p", payload, [&](void *arg) {
        Http_Client *c = reinterpret_cast<Http_Client *>(arg);
        char *resp = nullptr;
        int16_t len = 0;
        status = c->GetResponse(resp, len);
        if (nullptr != resp) body.assign(resp, (pdiutil::string::size_type)len);
        idle = (HTTP_ASYNC_IDLE == c->GetAsyncState());
        delivered = true;
    }), 0);
    memset(payload, 'x', sizeof(payload) - 1);

    ASSERT_TRUE(tickUntil(delivered, 200));
    ASSERT_EQ(status, 201);
    ASSERT_STREQ(body.c_str(), "done");
    ASSERT_TRUE(idle);
    ASSERT_TRUE(client.m_sent.find("POST /p ") == 0);
    ASSERT_TRUE(client.m_sent.find("Content-Length: 9") != pdiutil::string::npos);
    ASSERT_TRUE(client.m_sent.find("{\"pin\":4}") != pdiutil::string::npos);
    http.End();
}

TEST(httpclient, a_post_without_a_payload_is_refused_and_leaves_the_client_free)
{
    Http_Client http;
    ASSERT_TRUE(http.Begin());

    ASSERT_EQ((int)http.PostAsync("http://127.0.0.1:8080/p", nullptr), (int)PDI_ERR_INVALID_ARG);
    ASSERT_EQ((int)http.PostAsync(nullptr, "{}"), (int)PDI_ERR_INVALID_ARG);
    ASSERT_EQ((int)http.GetAsyncState(), (int)HTTP_ASYNC_IDLE);
    ASSERT_TRUE(http.Begin());
    http.End();
}

#ifndef ENABLE_HTTP_CLIENT_ASYNC_REQUEST
TEST(httpclient, a_stream_is_never_started_where_no_task_can_carry_it)
{
    ReplayClient client("HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\nok");
    Http_Client http;

    ASSERT_TRUE(http.Begin());
    http.SetClient(&client);

    ASSERT_EQ((int)http.DownloadStreamAsync("http://127.0.0.1:8080/f"), (int)PDI_ERR_NOT_SUPPORTED);
    ASSERT_EQ((int)http.GetAsyncState(), (int)HTTP_ASYNC_IDLE);

    pdiutil::string got;
    int64_t size = http.DownloadStream("http://127.0.0.1:8080/f", [&got](const uint8_t *buf, uint64_t sz) -> bool {
        if (nullptr != buf) got.append((const char *)buf, (pdiutil::string::size_type)sz);
        return true;
    });
    ASSERT_EQ((int)size, 2);
    ASSERT_STREQ(got.c_str(), "ok");
    http.End();
}
#endif

TEST(httpclient, a_busy_client_refuses_a_background_stream)
{
    pditest::readyScheduler();
    ReplayClient client("HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\nok");
    Http_Client http;

    ASSERT_TRUE(http.Begin());
    http.SetClient(&client);

    bool delivered = false;
    Drained drained{http};
    http.GetAsync("http://127.0.0.1:8080/v", [&delivered](void *) { delivered = true; });

    ASSERT_EQ((int)http.DownloadStreamAsync("http://127.0.0.1:8080/f"), (int)PDI_ERR_BUSY);
    ASSERT_TRUE(tickUntil(delivered, 200));
    http.End();
}

TEST(httpclient, a_stream_hands_over_its_size_then_its_bytes_in_order)
{
    StreamProbe probe;
    probe.open();

    uint64_t length = 7;
    ASSERT_FALSE(probe.AsyncStreamHinted(length));
    ASSERT_TRUE(probe.take(nullptr, 10));
    ASSERT_TRUE(probe.AsyncStreamHinted(length));
    ASSERT_EQ(length, (uint64_t)10);

    ASSERT_TRUE(probe.take((const uint8_t *)"abcdef", 6));
    ASSERT_TRUE(probe.take((const uint8_t *)"ghij", 4));

    uint8_t out[8];
    ASSERT_EQ((int)probe.ReadAsyncStream(out, 4), 4);
    ASSERT_EQ(memcmp(out, "abcd", 4), 0);
    ASSERT_FALSE(probe.AsyncStreamEnded());

    probe.end(10);
    ASSERT_FALSE(probe.AsyncStreamEnded());
    ASSERT_EQ((int)probe.ReadAsyncStream(out, sizeof(out)), 6);
    ASSERT_EQ(memcmp(out, "efghij", 6), 0);
    ASSERT_EQ((int)probe.ReadAsyncStream(out, sizeof(out)), 0);

    ASSERT_TRUE(probe.AsyncStreamEnded());
    ASSERT_EQ((int)probe.FinishAsyncStream(), 10);
    ASSERT_EQ((int)probe.GetAsyncState(), (int)HTTP_ASYNC_IDLE);
    ASSERT_FALSE(probe.holdsBuffer());
    ASSERT_TRUE(probe.Begin());
}

TEST(httpclient, a_stream_result_is_not_given_before_the_stream_ends)
{
    StreamProbe probe;
    probe.open();

    ASSERT_EQ((int)probe.FinishAsyncStream(), (int)PDI_ERR_BUSY);
    ASSERT_EQ((int)probe.GetAsyncState(), (int)HTTP_ASYNC_RUNNING);
    ASSERT_FALSE(probe.Begin());

    probe.end(HTTP_ERROR_CONNECTION_FAILED);
    ASSERT_TRUE(probe.AsyncStreamEnded());
    ASSERT_EQ((int)probe.FinishAsyncStream(), (int)HTTP_ERROR_CONNECTION_FAILED);
    ASSERT_TRUE(probe.Begin());
}

TEST(httpclient, a_stream_the_loop_stops_taking_gives_up_after_its_stall_limit)
{
    StreamProbe probe;
    probe.open();

    pdiutil::string fill(HTTP_ASYNC_STREAM_BUF_SIZE, 'f');
    ASSERT_TRUE(probe.take((const uint8_t *)fill.c_str(), HTTP_ASYNC_STREAM_BUF_SIZE));

    uint32_t began = __i_dvc_ctrl.millis_now();
    ASSERT_FALSE(probe.take((const uint8_t *)"x", 1));
    uint32_t took = __i_dvc_ctrl.millis_now() - began;
    ASSERT_GE(took, (uint32_t)HTTP_ASYNC_STREAM_STALL_MS);
    ASSERT_LE(took, (uint32_t)(HTTP_ASYNC_STREAM_STALL_MS + 200));

    probe.end(HTTP_ERROR_BODY_INCOMPLETE);
    uint8_t out[64];
    while (probe.ReadAsyncStream(out, sizeof(out)) > 0) {}
    ASSERT_EQ((int)probe.FinishAsyncStream(), (int)HTTP_ERROR_BODY_INCOMPLETE);
}

TEST(httpclient, a_request_in_flight_keeps_its_client_when_another_user_sets_one)
{
    ReplayClient first("HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\nok");
    ReplayClient second("HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\nok");
    StreamProbe probe;

    ASSERT_TRUE(probe.SetClient(&first));
    probe.open();

    ASSERT_FALSE(probe.SetClient(&second));
    ASSERT_FALSE(probe.SetClient(nullptr));
    ASSERT_EQ(probe.client(), (iClientInterface *)&first);

    probe.end(2);
    uint8_t out[8];
    while (probe.ReadAsyncStream(out, sizeof(out)) > 0) {}
    ASSERT_EQ((int)probe.FinishAsyncStream(), 2);

    ASSERT_TRUE(probe.SetClient(&second));
    ASSERT_EQ(probe.client(), (iClientInterface *)&second);
}

TEST(httpclient, a_cancelled_stream_frees_the_client_once_its_task_ends)
{
    StreamProbe probe;
    probe.open();

    ASSERT_TRUE(probe.take((const uint8_t *)"abc", 3));
    probe.CancelAsyncStream();
    ASSERT_EQ((int)probe.GetAsyncState(), (int)HTTP_ASYNC_RUNNING);
    ASSERT_FALSE(probe.take((const uint8_t *)"def", 3));
    ASSERT_FALSE(probe.take(nullptr, 9));

    probe.end(HTTP_ERROR_BODY_INCOMPLETE);
    ASSERT_EQ((int)probe.GetAsyncState(), (int)HTTP_ASYNC_IDLE);
    ASSERT_FALSE(probe.holdsBuffer());
    ASSERT_TRUE(probe.Begin());
}

TEST(httpclient, a_stream_cancelled_after_it_ended_frees_the_client_at_once)
{
    StreamProbe probe;
    probe.open();

    ASSERT_TRUE(probe.take((const uint8_t *)"abc", 3));
    probe.end(3);
    ASSERT_EQ((int)probe.GetAsyncState(), (int)HTTP_ASYNC_DONE);

    probe.CancelAsyncStream();
    ASSERT_EQ((int)probe.GetAsyncState(), (int)HTTP_ASYNC_IDLE);
    ASSERT_FALSE(probe.holdsBuffer());
    ASSERT_TRUE(probe.Begin());
}

TEST(httpclient, a_body_declared_past_four_gib_hands_its_whole_length_to_the_writer)
{
    ReplayClient client("HTTP/1.1 200 OK\r\nContent-Length: 5368709120\r\n\r\nabc", true);
    Http_Client http;

    ASSERT_TRUE(http.Begin());
    http.SetClient(&client);

    uint64_t hint = 0;
    bool hinted = false;
    pdiutil::string got;
    int64_t result = http.DownloadStream("http://127.0.0.1:8080/big", [&](const uint8_t *buf, uint64_t sz) -> bool {
        if (nullptr == buf) { hinted = true; hint = sz; return true; }
        got.append((const char *)buf, (pdiutil::string::size_type)sz);
        return true;
    });

    ASSERT_TRUE(hinted);
    ASSERT_EQ(hint, (uint64_t)5368709120ULL);
    ASSERT_STREQ(got.c_str(), "abc");
    ASSERT_EQ((int)result, (int)HTTP_ERROR_BODY_INCOMPLETE);
    http.End();
}

TEST(httpclient, a_reply_declared_past_four_gib_keeps_every_byte_that_fits_in_memory)
{
    ReplayClient client("HTTP/1.1 200 OK\r\nContent-Length: 4294967298\r\n\r\nabcdef", true);
    int16_t status = 0;
    pdiutil::string body;

    getThrough(client, status, body);

    ASSERT_EQ((int)status, (int)HTTP_RESP_OK);
    ASSERT_STREQ(body.c_str(), "abcdef");
}

TEST(httpclient, a_chunk_size_wider_than_32_bits_is_read)
{
    ReplayClient client("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n100000000\r\nabc", true);
    Http_Client http;

    ASSERT_TRUE(http.Begin());
    http.SetClient(&client);

    pdiutil::string got;
    int64_t result = http.DownloadStream("http://127.0.0.1:8080/big", [&](const uint8_t *buf, uint64_t sz) -> bool {
        if (nullptr != buf) got.append((const char *)buf, (pdiutil::string::size_type)sz);
        return true;
    });

    ASSERT_STREQ(got.c_str(), "abc");
    ASSERT_EQ((int)result, (int)HTTP_ERROR_BODY_INCOMPLETE);
    http.End();
}

TEST(httpclient, a_stream_hands_over_a_size_past_four_gib_whole)
{
    StreamProbe probe;
    probe.open();

    ASSERT_TRUE(probe.take(nullptr, 6442450944ULL));
    uint64_t length = 0;
    ASSERT_TRUE(probe.AsyncStreamHinted(length));
    ASSERT_EQ(length, (uint64_t)6442450944ULL);

    probe.end(HTTP_ERROR_BODY_INCOMPLETE);
    ASSERT_EQ((int)probe.FinishAsyncStream(), (int)HTTP_ERROR_BODY_INCOMPLETE);
}

#endif
