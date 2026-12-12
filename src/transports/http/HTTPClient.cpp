/******************************** HTTP Client *********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 1st Jan 2024
******************************************************************************/

#include <config/Config.h>

#if defined(ENABLE_HTTP_CLIENT)

#include "HTTPClient.h"

/**
 * Reads the size a chunk's size line names, false where the line is not whole,
 * names no size or names one wider than 64 bits.
 */
static bool chunkSizeOf(const char *line, int len, uint64_t &size)
{
    if (len < 1 || '\n' != line[len - 1]) return false;

    uint8_t digits = 0;
    uint64_t value = StringToHex64(line, (uint8_t)len, &digits);

    if (0 == digits || digits > 16) return false;

    size = value;
    return true;
}


/**
 * http request structure
 */
// Constructor
http_req_t::http_req_t() : host(nullptr),
                           port(HTTP_DEFAULT_PORT),
                           reuse(false),
                           timeout(HTTP_HOST_CONNECT_TIMEOUT),
                           uri(nullptr),
                           isHttps(false),
                           http_version(HTTP_VERSION_1_1)
{
    headers.clear();
}

// Destructor
http_req_t::~http_req_t()
{
    clear();
}

// clear request resources and set to defaults
void http_req_t::clear(bool keep_headers)
{
    pdiutil::safe_delete_array(host);
    pdiutil::safe_delete_array(uri);
    port = HTTP_DEFAULT_PORT;
    reuse = false;
    timeout = HTTP_HOST_CONNECT_TIMEOUT;
    isHttps = false;
    http_version = HTTP_VERSION_1_1;
    if (!keep_headers)
    {
        headers.clear();
    }
}

// init the http request
bool http_req_t::init(const char *url)
{
    bool bStatus = false;
    char *_url = (char *)url;

    pdiutil::safe_delete_array(host);
    pdiutil::safe_delete_array(uri);
    port = HTTP_DEFAULT_PORT;
    isHttps = false;

    if (nullptr != _url)
    {
        while (' ' == *_url || '\t' == *_url)
        {
            _url++;
        }

        // check for :// (http:// or https://)
        int16_t index = __strstr(_url, "://");
        bStatus = (-1 != index);

        if (bStatus)
        {
            // check for correct protocol (http or https)
            pdiutil::string proto_https = CHARPTR_WRAP("https");
            pdiutil::string proto_http = CHARPTR_WRAP("http");
            if (0 == __strstr(_url, proto_https.c_str()))
            {
                port = 443;
                isHttps = true;
            }
            else if (0 == __strstr(_url, proto_http.c_str()))
            {
                port = 80;
            }
            else
            {
                bStatus = false;
            }

            int16_t _url_len = strlen(_url);
            int16_t host_index = index + 3;                       // remove "://" part from http://url....
            int16_t uri_index = __strstr(_url + host_index, "/"); // find uri start index i.e. /
            uri_index += (uri_index != -1) ? host_index : 0;

            if (bStatus && _url_len)
            {
                uint16_t _host_len = ((uri_index != -1) ? uri_index : _url_len) - host_index;
                host = pdiutil::safe_new_array<char>(_host_len + 1);
                bStatus = (nullptr != host);
                if (bStatus)
                {
                    memset(host, 0, _host_len + 1);
                    strncpy(host, _url + host_index, _host_len);

                    // todo add host validation logic

                    index = __strstr(host, ":");
                    if (-1 != index && index < _host_len)
                    {
                        host[index++] = 0; // remove the ":" and increase index to port
                        port = StringToUint16(host + index, _host_len - index);
                        memset(host + index, 0, _host_len - index); // remove the port info from host string
                        if (port == 443)
                        {
                            isHttps = true;
                        }
                        // todo add port validation logic
                    }
                }
            }

            if (bStatus && host_index < uri_index)
            {
                int _uri_len = strlen(_url) - uri_index;
                uri = pdiutil::safe_new_array<char>(_uri_len + 1);
                bStatus = (nullptr != uri);
                if (bStatus)
                {
                    memset(uri, 0, _uri_len + 1);
                    strncpy(uri, _url + uri_index, _uri_len);
                }
            }
        }
    }

    return bStatus;
}

// set http version
void http_req_t::setHttpVersion(http_version_t ver)
{
    http_version = ver;
}

/**
 * http response structure
 */
// Constructor
http_resp_t::http_resp_t() : response(nullptr),
                             status_code(HTTP_RESP_MAX),
                             resp_length(0),
                             max_resp_length(HTTP_CLIENT_BUF_SIZE),
                             follow_redirects(true),
                             redirect_limit(10)
{
    headers.clear();
}

// Destructor
http_resp_t::~http_resp_t()
{
    clear();
}

// clear request resources and set to defaults
void http_resp_t::clear()
{
    pdiutil::safe_delete_array(response);
    status_code = HTTP_RESP_MAX;
    resp_length = 0;
    max_resp_length = HTTP_CLIENT_BUF_SIZE;
    follow_redirects = true;
    redirect_limit = 10;
    headers.clear();
}

/**
 * Constructor
 */
Http_Client::Http_Client() :
    m_client(nullptr),
    m_stream_writer(nullptr),
    m_stream_bytes_written(0),
    m_async_method(HTTP_METHOD_GET),
    m_async_state(HTTP_ASYNC_IDLE),
    m_async_callback(nullptr),
    m_async_watch_task_id(-1),
    m_async_lock(nullptr),
    m_async_buf(nullptr),
    m_async_buf_len(0),
    m_async_hint(0),
    m_async_hinted(false),
    m_async_cancel(false),
    m_async_result(0)
{
}

/**
 * Destructor
 */
Http_Client::~Http_Client()
{
    End();
    if (nullptr != m_client)
    {
        m_client = nullptr;
    }
    pdiutil::safe_delete_array(m_async_buf);
    pdiutil::safe_delete(m_async_lock);
}

/**
 * Begin Http client, refused while an async request or its undelivered response still holds it
 */
bool Http_Client::Begin()
{
    if (HTTP_ASYNC_IDLE != m_async_state)
    {
        return false;
    }

    End(true);
    SetKeepAlive(false);
    return true;
}

/**
 * End everything
 */
void Http_Client::End(bool preserve_client)
{
    if (Connected())
    {
        while (m_client->available() > 0)
        {
            m_client->read();
        }

        m_client->disconnect();
        if (!preserve_client)
        {
            m_client = nullptr;
        }
    }
    else
    {
        if (!preserve_client && m_client) // Also destroy m_client if not connected()
        {
            m_client = nullptr;
        }
    }

    ClearAll();
    m_async_state = HTTP_ASYNC_IDLE;
}

/**
 * return the connection status
 */
void Http_Client::ClearAll()
{
    m_request.clear();
    m_response.clear();
}

/**
 * return the connection status
 */
bool Http_Client::Connected()
{
    bool bStatus = false;

    if (nullptr != m_client)
    {
        bStatus = (m_client->connected() || (m_client->available() > 0));
    }

    return bStatus;
}

/**
 * set client interface to use, refused while an async request or its
 * undelivered response still holds the current one
 */
bool Http_Client::SetClient(iClientInterface *client)
{
    if (HTTP_ASYNC_IDLE != m_async_state)
    {
        return false;
    }

    m_client = client;
    return true;
}

/**
 * set whether to keep the connection alive ?
 */
void Http_Client::SetKeepAlive(bool keep_alive)
{
    pdiutil::string connection_key = CHARPTR_WRAP(HTTP_HEADER_KEY_CONNECTION);
    pdiutil::string conn_keepalive = CHARPTR_WRAP("keep-alive");
    pdiutil::string conn_close = CHARPTR_WRAP("close");
    m_request.reuse = keep_alive;
    AddReqHeader(connection_key.c_str(), keep_alive ? conn_keepalive.c_str() : conn_close.c_str(), true);
}

/**
 * set timeout
 */
void Http_Client::SetTimeout(uint32_t timeout)
{
    if (nullptr != m_client)
    {
        m_client->setTimeout(timeout);
    }
}

/**
 * set whether to follow redirects
 */
void Http_Client::SetFollowRedirects(bool follow)
{
    m_response.follow_redirects = follow;
}

/**
 * set count of redirects can be followed
 */
void Http_Client::SetRedirectLimit(uint8_t limit)
{
    m_response.redirect_limit = limit;
}

/**
 * set the url
 */
bool Http_Client::SetUrl(const char *url)
{
    return m_request.init(url);
}

/**
 * set the http version
 */
void Http_Client::SetHttpVersion(http_version_t ver)
{
    m_request.setHttpVersion(ver);
}

/**
 * set the max response buffer size
 */
void Http_Client::SetMaxRespBufferSize(uint32_t size)
{
    m_response.max_resp_length = size;
}

/**
 * set to use default headers
 */
void Http_Client::SetDefaultHeaders(bool set_default)
{
    if( set_default )
    {
        pdiutil::string user_agent_key = CHARPTR_WRAP(HTTP_HEADER_KEY_USER_AGENT);
        pdiutil::string accept_encoding_key = CHARPTR_WRAP(HTTP_HEADER_KEY_ACCEPT_ENCODING);
        AddReqHeader(user_agent_key.c_str(), RODT_ATTR("ew_client"));
        AddReqHeader(accept_encoding_key.c_str(), RODT_ATTR("identity;q=1,chunked;q=0.1,*;q=0"));
    }
    else
    {
        m_request.headers.clear();
    }
}

/**
 * add the header to the request. return false if already exist
 */
bool Http_Client::SetUserAgent(const char *agent)
{
    pdiutil::string user_agent_key = CHARPTR_WRAP(HTTP_HEADER_KEY_USER_AGENT);
    return AddReqHeader(user_agent_key.c_str(), agent);
}

bool Http_Client::SetBasicAuthorization(const char *user, const char *pass)
{
    bool bStatus = false;

    if (nullptr != user && nullptr != pass)
    {
        char *base64_encoded_auth = pdiutil::safe_new_array<char>(300);
        if(nullptr != base64_encoded_auth)
        {
            Http_Client::BuildBasicAuthorization(user, pass, base64_encoded_auth, 300);
            pdiutil::string authorization_key = CHARPTR_WRAP(HTTP_HEADER_KEY_AUTHORIZATION);
            bStatus = AddReqHeader(authorization_key.c_str(), base64_encoded_auth);
            pdiutil::safe_delete_array(base64_encoded_auth);
        }
    }

    return bStatus;
}

void Http_Client::BuildBasicAuthorization(const char *user, const char *pass, char*auth_value, int max_size)
{
    if (nullptr != user && nullptr != pass)
    {
        uint16_t _len = strlen(user) + strlen(pass) + 3;
        char *auth = pdiutil::safe_new_array<char>(_len);
        if (nullptr != auth)
        {
            memset(auth, 0, _len);
            strcpy(auth, user);
            strcat(auth, ":");
            strcat(auth, pass);

            memset(auth_value, 0, max_size);
            strcpy(auth_value, RODT_ATTR("device@"));
            base64Encode(auth, strlen(auth), auth_value + 7);

            pdiutil::safe_delete_array(auth);
        }
    }
}

/**
 * add the header to the request. return false if already exist
 */
bool Http_Client::AddReqHeader(const char *name, const char *value, bool overwrite_if_exist)
{
    bool bStatus = true;
    uint16_t headerIndex = 0;

    for (; headerIndex < m_request.headers.size(); headerIndex++)
    {
        if (nullptr != m_request.headers[headerIndex].key && __are_str_equals(m_request.headers[headerIndex].key, name))
        {
            // avoid adding similar header if already exist in list
            bStatus = false;
            break;
        }
    }

    // check whether to overwrite exist header
    if( overwrite_if_exist && !bStatus )
    {
        m_request.headers.erase(m_request.headers.begin() + headerIndex);
        bStatus = true;
    }

    if( bStatus )
    {
        AddHeader(name, value);
    }

    return bStatus;
}

/**
 * check whether response header present and return result
 */
bool Http_Client::GetRespHeader(const char *name, char *&value)
{
    return GetHeader( name, value, false );
}

/**
 * Get method
 */
int16_t Http_Client::Get(const char *url)
{
    pdiutil::string method_get = CHARPTR_WRAP("GET");
    return SendRequest(method_get.c_str(), url);
}

/**
 * Get method without blocking the caller
 */
int16_t Http_Client::GetAsync(const char *url, CallBackVoidPointerArgFn on_complete)
{
    return startAsync(HTTP_METHOD_GET, url, nullptr, on_complete);
}

/**
 * Post method without blocking the caller. The payload is copied, so the
 * caller may free its own as soon as this returns
 */
int16_t Http_Client::PostAsync(const char *url, const char *payload, CallBackVoidPointerArgFn on_complete)
{
    if (nullptr == payload)
    {
        return PDI_ERR_INVALID_ARG;
    }
    return startAsync(HTTP_METHOD_POST, url, payload, on_complete);
}

/**
 * Carries one GET or POST on a background task where available, inline otherwise;
 * on_complete is called from the loop once the response is in.
 */
int16_t Http_Client::startAsync(http_method_t method, const char *url, const char *payload, CallBackVoidPointerArgFn on_complete)
{
    if (nullptr == url)
    {
        return PDI_ERR_INVALID_ARG;
    }

    if (HTTP_ASYNC_RUNNING == m_async_state)
    {
        return PDI_ERR_BUSY;
    }

    m_async_callback = on_complete;

    int16_t status = 0;
    bool scheduled = false;
    bool watched = true;

    // the watcher runs inline so the callback always lands in the loop context.
    // it is placed first, a request handed to a task without it finishes unseen
    if (nullptr != m_async_callback)
    {
        // drop any watcher left behind so only one is ever live
        __task_scheduler.remove_task(m_async_watch_task_id);

        m_async_watch_task_id = __task_scheduler.setInterval([this]() {
            this->watchAsyncRequest();
        }, 1, __i_dvc_ctrl.millis_now());

        watched = (m_async_watch_task_id >= 0);

        if (!watched)
        {
            SysLogE("Http_Client: async watcher unavailable\n");
        }
    }

#ifdef ENABLE_HTTP_CLIENT_ASYNC_REQUEST

    if (watched)
    {
        m_async_method = method;
        m_async_url = url;
        m_async_payload = (nullptr != payload) ? payload : "";
        m_async_state = HTTP_ASYNC_RUNNING;

        pdiutil::task_id_t task_id = __task_scheduler.register_task([this]() {
            this->runRequest(this->m_async_method, this->m_async_url.c_str(), this->m_async_payload.c_str());
            pdiutil::string().swap(this->m_async_url);
            pdiutil::string().swap(this->m_async_payload);
            this->m_async_state = HTTP_ASYNC_DONE;
        });

        if (task_id >= 0)
        {
            __task_scheduler.setTaskSystem(task_id);
            scheduled = (__task_scheduler.scheduleUnderExecSched(&__i_preemptive_scheduler, task_id, TASK_MODE_PREEMPTIVE, HTTP_ASYNC_TASK_STACK_SIZE) >= 0);

            if (!scheduled)
            {
                __task_scheduler.remove_task(task_id);
            }
        }
    }

    if (!scheduled)
    {
        SysLogE("Http_Client: async schedule failed, running inline\n");
    }

#endif

    // could not hand it to a task, fall back to a blocking request
    if (!scheduled)
    {
        pdiutil::string().swap(m_async_url);
        pdiutil::string().swap(m_async_payload);
        status = runRequest(method, url, payload);
        m_async_state = HTTP_ASYNC_DONE;
    }

    // nothing is watching, so the completion is handed over here instead of
    // leaving the state parked with nothing left to bring it back to idle
    if (!watched)
    {
        watchAsyncRequest();
    }

    return status;
}

/**
 * The blocking request an async GET or POST carries
 */
int16_t Http_Client::runRequest(http_method_t method, const char *url, const char *payload)
{
    if (HTTP_METHOD_POST == method)
    {
        return Post(url, nullptr != payload ? payload : "");
    }
    return Get(url);
}

/**
 * Hand the finished async response to the registered callback
 */
void Http_Client::watchAsyncRequest()
{
    if (HTTP_ASYNC_DONE != m_async_state)
    {
        return;
    }

    __task_scheduler.remove_task(m_async_watch_task_id);
    m_async_watch_task_id = -1;

    // detach before the call so the callback is free to start a new request
    CallBackVoidPointerArgFn callback = m_async_callback;
    m_async_callback = nullptr;
    m_async_state = HTTP_ASYNC_IDLE;

    if (nullptr != callback)
    {
        callback(this);
    }
}

/**
 * Post method
 */
int16_t Http_Client::Post(const char *url, const char *payload)
{
    pdiutil::string content_type_key = CHARPTR_WRAP(HTTP_HEADER_KEY_CONTENT_TYPE);
    pdiutil::string content_length_key = CHARPTR_WRAP(HTTP_HEADER_KEY_CONTENT_LENGTH);
    char *value;
    if( !GetHeader(content_type_key.c_str(), value) )
    {
        AddHeader(content_type_key.c_str(), RODT_ATTR("text/plain"));
    }
    AddReqHeader(content_length_key.c_str(), pdiutil::to_string(strlen(payload)).c_str());

    pdiutil::string method_post = CHARPTR_WRAP("POST");
    return SendRequest(method_post.c_str(), url, payload, strlen(payload));
}

/**
 * return the response status and get response body
 */
int16_t Http_Client::GetResponse(char *&resp_body, int16_t &resp_len)
{
    resp_body = m_response.response;
    resp_len = m_response.resp_length;
    
    return m_response.status_code;
}

/**
 * get the static instance of http client
 */
Http_Client *Http_Client::GetStaticInstance()
{
    static Http_Client _client;
    return &_client;
}

/**
 * send the request to server
 */
int16_t Http_Client::SendRequest(const char *type, const char *url, const char *payload, uint16_t size)
{
    bool bStatus = false;
    int16_t respStatus = HTTP_RESP_MAX;
    char *_url = (char *)url;
    uint8_t redirect_count = 0;

    do
    {
        bStatus = SetUrl(_url);

        m_request.print();

        if (bStatus && (nullptr == m_client || m_client->isSecure() != m_request.isHttps))
        {
            iClientInterface *scheme_client = __i_instance.getSharedClientForScheme(
                m_request.isHttps ? PROTO_SCHEME_HTTPS : PROTO_SCHEME_HTTP);

            if (nullptr == scheme_client)
            {
                SysLogE("Http_Client: this build carries no client for the url scheme\n");
                respStatus = HTTP_RESP_MAX;
                bStatus = false;
            }
            else if (scheme_client != m_client)
            {
                if (nullptr != m_client)
                {
                    m_client->flush(FLUSH_ALL);
                    m_client->disconnect();
                }

                m_client = scheme_client;
                m_request.reuse = false;
            }
        }

        if (bStatus)
        {
            if (m_request.reuse && m_client->connected())
            {
            }
            else
            {
                m_client->flush(FLUSH_ALL);
                m_client->disconnect();
                // __i_dvc_ctrl.wait(100);
                // m_client->setTimeout(m_request.timeout);
                bStatus = connectToServer(m_client, m_request.host, m_request.port, m_request.timeout);
                if (!bStatus)
                {
                    SysLogE("Http_Client: could not connect to %s:%u\n", nullptr != m_request.host ? m_request.host : "", (unsigned)m_request.port);
                }
            }
        }

        // Send headers
        if (bStatus)
        {
            bStatus = SendHeaders(type);
        }

        // Send payload
        if (bStatus && nullptr != payload && size)
        {
            bStatus = sendPacket(m_client, (uint8_t *)payload, size);
        }

        // handle and parse the response
        if (bStatus)
        {
            respStatus = handleResponse();
            m_response.print();

            if (HTTP_RESP_OK == respStatus)
            {
                bStatus = false;
            }
            else if (HTTP_RESP_TEMPORARY_REDIRECT == respStatus || HTTP_RESP_MOVED_PERMANENTLY == respStatus)
            {
                if (m_response.follow_redirects && redirect_count < m_response.redirect_limit)
                {
                    char *redirect_location = nullptr;
                    pdiutil::string location_key = CHARPTR_WRAP(HTTP_HEADER_KEY_LOCATION);
                    bStatus = GetRespHeader(location_key.c_str(), redirect_location);
                    uint16_t req_was_https = m_request.isHttps;
                    bool can_keep_alive = m_request.reuse;

                    if (nullptr != redirect_location)
                    {
                        _url = redirect_location; // set the redirection url to start with
                        // m_client->disconnect();
                        m_request.clear(true); // clear request object but keep the last headers
                        redirect_count++;
                        // if port are different in prev and redirect location then cant keep alive same connection
                        pdiutil::string proto_https = CHARPTR_WRAP("https");
                        can_keep_alive = (req_was_https == (-1 != __strstr(redirect_location, proto_https.c_str())));
                    }
                    else
                    {
                        can_keep_alive = false;
                        bStatus = false;
                    }

                    // check whether we can reuse the connection
                    char *connection = nullptr;
                    pdiutil::string connection_key = CHARPTR_WRAP(HTTP_HEADER_KEY_CONNECTION);
                    GetRespHeader(connection_key.c_str(), connection);
                    if (nullptr != connection && can_keep_alive)
                    {
                        pdiutil::string conn_alive = CHARPTR_WRAP("aliv");
                        m_request.reuse = (-1 != __strstr(connection, conn_alive.c_str()));
                    }
                }
                else
                {
                    bStatus = false;
                }
            }
            else
            {
                bStatus = false;
            }
        }

    } while (bStatus);

    if (!m_request.reuse && nullptr != m_client && m_client->connected()) {
        m_client->disconnect();
    }

    return respStatus;
}

/**
 * send the request headers
 */
bool Http_Client::SendHeaders(const char *type)
{
    bool bStatus = false;

    if (Connected() && nullptr != m_request.host)
    {
        uint8_t space = ' ';
        uint8_t slash = PATH_SEPARATOR_CHAR;
        uint8_t colon = ':';
        uint8_t host_key[] = "Host";
        uint8_t http_txt[] = "HTTP";
        uint8_t http_v_1_0[] = "1.0";
        uint8_t http_v_1_1[] = "1.1";
        uint8_t http_v_2 = '2';
        uint8_t http_v_3 = '3';
        uint8_t crlf[] = "\r\n";

        // the whole header block is built first and handed to sendPacket, so the
        // send waits for room in the lwip buffer and a short write is reported
        pdiutil::string headers;

        // Send the http request method type
        headers += (const char *)type;
        headers += (char)space;

        // Send the uri
        if (nullptr != m_request.uri && strlen(m_request.uri))
        {
            headers += (const char *)m_request.uri;
        }
        else
        {
            headers += (char)slash;
        }

        // Send the http version
        headers += (char)space;
        headers += (const char *)http_txt;
        headers += (char)slash;
        switch (m_request.http_version)
        {
        case HTTP_VERSION_1_0:
            headers += (const char *)http_v_1_0;
            break;
        case HTTP_VERSION_2:
            headers += (char)http_v_2;
            break;
        case HTTP_VERSION_3:
            headers += (char)http_v_3;
            break;
        case HTTP_VERSION_1_1:
        default:
            headers += (const char *)http_v_1_1;
            break;
        }
        headers += (const char *)crlf;

        // Send the host
        headers += (const char *)host_key;
        headers += (char)colon;
        headers += (char)space;
        headers += (const char *)m_request.host;
        if (m_request.port != 80 && m_request.port != 443)
        {
            headers += (char)colon;
            headers += pdiutil::to_string(m_request.port);
        }
        headers += (const char *)crlf;

        // Send the rest headers
        for (size_t i = 0; i < m_request.headers.size(); i++)
        {
            if (nullptr != m_request.headers[i].key && nullptr != m_request.headers[i].value)
            {
                headers += (const char *)m_request.headers[i].key;
                headers += (char)colon;
                headers += (char)space;
                headers += (const char *)m_request.headers[i].value;
                headers += (const char *)crlf;
            }
        }
        headers += (const char *)crlf;

        bStatus = sendPacket(m_client, (uint8_t *)headers.c_str(), (uint16_t)headers.size());

        if (!bStatus)
        {
            SysLogE("Http_Client: header send failed\n");
        }
    }

    return bStatus;
}

/**
 * Add header in request or reaponse bag
 */
void Http_Client::AddHeader(const char *name, const char *value, bool inReqHeader)
{
    if (nullptr != name && nullptr != value)
    {
        http_header_t header(name, value);

        if (inReqHeader)
        {
            m_request.headers.push_back(header);
        }
        else
        {
            m_response.headers.push_back(header);
        }
    }
}

/**
 * return the result of header key value presence
 */
bool Http_Client::GetHeader(const char *name, char *&value, bool fromReqHeader)
{
    bool bStatus = false;
    uint16_t headers_size = fromReqHeader ? m_request.headers.size() : m_response.headers.size();

    for (uint16_t i = 0; i < headers_size; i++)
    {
        char *_key = fromReqHeader ? m_request.headers[i].key : m_response.headers[i].key;
        char *_value = fromReqHeader ? m_request.headers[i].value : m_response.headers[i].value;

        if (nullptr != _key && __are_str_equals(_key, name))
        {
            bStatus = true;
            value = _value;
            break;
        }
    }

    return bStatus;
}

/**
 * handle the response
 */
int16_t Http_Client::handleResponse()
{
    uint8_t space = ' ';

    int32_t max_timeout = HTTP_CLIENT_MAX_READ_MS;
    uint32_t start = __i_dvc_ctrl.millis_now();
    uint32_t now = start;
    bool header_ends = false;

    // Have a response buffer if not already
    if (nullptr == m_response.response)
    {
        m_response.response = pdiutil::safe_new_array<char>(m_response.max_resp_length + 1);
    }

    // clear the previous response headers and status code
    m_response.headers.clear();
    m_response.status_code = HTTP_RESP_MAX;

    char* buf = m_response.response;
    uint16_t body_cap = m_response.max_resp_length;

    while (m_client && Connected() && nullptr != buf && max_timeout > 0)
    {
        // yield & record now time
        __i_dvc_ctrl.yield();
        now = __i_dvc_ctrl.millis_now();

        // clear the buffer before reading
        memset(buf, 0, m_response.max_resp_length + 1);
        // read until the next line (lf) char
        m_response.resp_length = readPacket(m_client,
                                            (uint8_t*)buf,
                                            header_ends ? body_cap : m_response.max_resp_length,
                                            max_timeout,
                                            header_ends ? 0 : '\n');

        // Process the response
        if (m_response.resp_length)
        {
            max_timeout = HTTP_CLIENT_MAX_READ_MS;
            // LogI("ReadResponse (%d) : %s\r\n", m_response.resp_length, m_response.response);
            // trim response
            char* line = __strtrim(buf);
            line = __strtrim_val(line, '\n');
            line = __strtrim_val(line, '\r');
            if (nullptr == line)
            {
                buf[0] = 0;
                line = buf;
            }
            uint16_t line_len = strlen(line);

            // break once header end and response collected
            if (header_ends)
            {
                break;
            }

            // check for status code in initial resp
            int index = __strstr(line, "HTTP/");
            if (0 == index)
            {
                index += 5; // ignore version for now - HTTP/
                while (index < line_len && line[index] != space) {
                    index++;
                }
                if (index < line_len) {
                    m_response.status_code = StringToUint16(&line[index]);
                }            
            }

            // check for header
            int headerSeperatorIndex = __strstr(line, ":");
            if (-1 != headerSeperatorIndex)
            {
                line[headerSeperatorIndex] = 0;
                char *header_name = __strtrim(line);
                char *header_value = __strtrim(line + headerSeperatorIndex + 1);
                AddHeader(header_name, header_value, false);
            }

            // check for all headers end
            if (-1 == headerSeperatorIndex && line_len == 0)
            {
                header_ends = true;

                if (m_stream_writer && HTTP_RESP_OK == m_response.status_code)
                {
                    if (!streamBodyTo(max_timeout)) m_stream_writer = nullptr;
                    break;
                }

                char *transferencoding = nullptr;
                pdiutil::string transfer_encoding_key = CHARPTR_WRAP(HTTP_HEADER_KEY_TRANSFER_ENCODING);
                if(GetHeader(transfer_encoding_key.c_str(), transferencoding, false)){

                    pdiutil::string encoding_chunked = CHARPTR_WRAP("chunked");
                    if( __are_arrays_equal(transferencoding,encoding_chunked.c_str(), strlen(transferencoding)) ){

                        pdiutil::string body; 
                        
                        while (true && body.size() < m_response.max_resp_length) { 
                            
                            __i_dvc_ctrl.yield();

                            // read chunk size line 
                            char sizeLine[32]; 
                            int len = readPacket(m_client, (uint8_t*)sizeLine, sizeof(sizeLine)-1, max_timeout, '\n'); 
                            sizeLine[len] = '\0'; 
                            uint64_t chunkSize = 0;
                            if (!chunkSizeOf(sizeLine, len, chunkSize) || chunkSize == 0) break; 
                            
                            // read chunk data 
                            uint32_t room = (uint32_t)(m_response.max_resp_length - body.size());
                            m_client->readStringUntil(body, 0, false, nullptr, chunkSize < (uint64_t)room ? (uint32_t)chunkSize : room);
                            if (chunkSize > room) {
                                SysLogW("Http_Client: reply cut at %u bytes\n", (unsigned)m_response.max_resp_length);
                                break;
                            }
                            
                            // consume trailing CRLF 
                            pdiutil::string crlf;
                            m_client->readLine(crlf, nullptr, 2);
                        }

                        memset(m_response.response, 0, m_response.max_resp_length + 1);
                        uint16_t copyLen = (body.size() > (size_t)m_response.max_resp_length) ? m_response.max_resp_length : (uint16_t)body.size();
                        strncpy(m_response.response, body.c_str(), copyLen);
                        m_response.resp_length = copyLen;
                        break;
                    }
                }

                char *contentlength = nullptr;
                pdiutil::string content_length_key = CHARPTR_WRAP(HTTP_HEADER_KEY_CONTENT_LENGTH);
                if (GetHeader(content_length_key.c_str(), contentlength, false) && nullptr != contentlength)
                {
                    uint64_t length = StringToUint64(contentlength);
                    if (0 == length)
                    {
                        memset(buf, 0, m_response.max_resp_length + 1);
                        m_response.resp_length = 0;
                        break;
                    }
                    if (length < body_cap)
                    {
                        body_cap = (uint16_t)length;
                    }
                    else if (length > body_cap)
                    {
                        char declared[24];
                        Uint64ToString(length, declared, sizeof(declared));
                        SysLogW("Http_Client: reply cut at %u of %s bytes\n", (unsigned)body_cap, declared);
                    }
                }
            }
        }

        // Update the remaining time
        max_timeout -= (int32_t)(__i_dvc_ctrl.millis_now() - now);
    }

    if (HTTP_RESP_MAX == m_response.status_code)
    {
        SysLogE("Http_Client: no status line came back from %s\n", nullptr != m_request.host ? m_request.host : "");
    }

    return m_response.status_code;
}

int64_t Http_Client::DownloadStream(const char *url, CallBackBytesArgBoolRetFn writer)
{
    if (nullptr == url || !writer) return PDI_ERR_INVALID_ARG;
    if (m_stream_writer || HTTP_ASYNC_IDLE != m_async_state) return PDI_ERR_BUSY;

    return streamRequest(url, writer);
}

/**
 * The GET a stream carries, handing the body to the writer
 */
int64_t Http_Client::streamRequest(const char *url, CallBackBytesArgBoolRetFn writer)
{
    m_stream_writer        = writer;
    m_stream_bytes_written = 0;

    pdiutil::string method_get = CHARPTR_WRAP("GET");
    int16_t status = SendRequest(method_get.c_str(), url);

    bool whole = (bool)m_stream_writer;
    m_stream_writer = nullptr;

    if (HTTP_RESP_OK == status) return whole ? m_stream_bytes_written : (int64_t)HTTP_ERROR_BODY_INCOMPLETE;
    if (HTTP_RESP_MAX == status) return HTTP_ERROR_CONNECTION_FAILED;
    return HTTP_ERROR_UNEXPECTED_STATUS;
}

/**
 * Streams the body of a GET on a background task, never inline; PDI_ERR_NOT_SUPPORTED
 * where no task can carry it, and nothing is started.
 */
int16_t Http_Client::DownloadStreamAsync(const char *url)
{
    if (nullptr == url) return PDI_ERR_INVALID_ARG;
    if (m_stream_writer || HTTP_ASYNC_IDLE != m_async_state) return PDI_ERR_BUSY;

#ifdef ENABLE_HTTP_CLIENT_ASYNC_REQUEST

    if (nullptr == m_async_lock)
    {
        m_async_lock = __i_instance.getNewPreemptiveMutexInstance();
    }
    if (nullptr == m_async_buf)
    {
        m_async_buf = pdiutil::safe_new_array<uint8_t>(HTTP_ASYNC_STREAM_BUF_SIZE);
    }
    if (nullptr == m_async_lock || nullptr == m_async_buf)
    {
        pdiutil::safe_delete_array(m_async_buf);
        SysLogE("Http_Client: no memory to stream in the background\n");
        return PDI_ERR_NOT_SUPPORTED;
    }

    m_async_url = url;
    m_async_buf_len = 0;
    m_async_hint = 0;
    m_async_hinted = false;
    m_async_cancel = false;
    m_async_result = 0;
    m_async_callback = nullptr;
    m_async_state = HTTP_ASYNC_RUNNING;

    pdiutil::task_id_t task_id = __task_scheduler.register_task([this]() {
        int64_t result = this->streamRequest(this->m_async_url.c_str(), [this](const uint8_t *buf, uint64_t size) -> bool {
            return this->takeAsyncChunk(buf, size);
        });
        pdiutil::string().swap(this->m_async_url);
        this->endAsyncStream(result);
    });

    bool scheduled = false;
    if (task_id >= 0)
    {
        __task_scheduler.setTaskSystem(task_id);
        scheduled = (__task_scheduler.scheduleUnderExecSched(&__i_preemptive_scheduler, task_id, TASK_MODE_PREEMPTIVE, HTTP_ASYNC_TASK_STACK_SIZE) >= 0);

        if (!scheduled)
        {
            __task_scheduler.remove_task(task_id);
        }
    }

    if (!scheduled)
    {
        m_async_state = HTTP_ASYNC_IDLE;
        pdiutil::string().swap(m_async_url);
        pdiutil::safe_delete_array(m_async_buf);
        SysLogE("Http_Client: async schedule failed, stream not started\n");
        return PDI_ERR_NOT_SUPPORTED;
    }

    return PDI_OK;

#else

    return PDI_ERR_NOT_SUPPORTED;

#endif
}

/**
 * Whether the stream has given its size, which is 0 when the server gave none
 */
bool Http_Client::AsyncStreamHinted(uint64_t &length)
{
    iScopedLock guard(m_async_lock);
    length = m_async_hint;
    return m_async_hinted;
}

/**
 * Takes up to size body bytes the stream holds, returning how many were taken
 */
int32_t Http_Client::ReadAsyncStream(uint8_t *buf, uint32_t size)
{
    if (nullptr == buf || 0 == size) return 0;

    iScopedLock guard(m_async_lock);

    if (nullptr == m_async_buf || 0 == m_async_buf_len) return 0;

    uint32_t take = (m_async_buf_len < size) ? m_async_buf_len : size;
    memcpy(buf, m_async_buf, take);
    memmove(m_async_buf, m_async_buf + take, m_async_buf_len - take);
    m_async_buf_len -= take;

    return (int32_t)take;
}

/**
 * Whether the stream has finished and every byte it held has been taken
 */
bool Http_Client::AsyncStreamEnded()
{
    iScopedLock guard(m_async_lock);
    return HTTP_ASYNC_DONE == m_async_state && 0 == m_async_buf_len;
}

/**
 * What the finished stream amounts to, as DownloadStream returns it, and the
 * client free for the next request
 */
int64_t Http_Client::FinishAsyncStream()
{
    iScopedLock guard(m_async_lock);

    if (HTTP_ASYNC_DONE != m_async_state) return PDI_ERR_BUSY;

    int64_t result = m_async_result;
    pdiutil::safe_delete_array(m_async_buf);
    m_async_buf_len = 0;
    m_async_state = HTTP_ASYNC_IDLE;

    return result;
}

/**
 * Abandons the stream: the task stops at its next chunk and the client frees
 * itself once the task has ended
 */
void Http_Client::CancelAsyncStream()
{
    iScopedLock guard(m_async_lock);

    m_async_cancel = true;

    if (HTTP_ASYNC_DONE == m_async_state)
    {
        pdiutil::safe_delete_array(m_async_buf);
        m_async_buf_len = 0;
        m_async_state = HTTP_ASYNC_IDLE;
    }
}

/**
 * Writer of an async stream on its task: copies body bytes in as the loop makes room,
 * giving up when cancelled or left untaken for HTTP_ASYNC_STREAM_STALL_MS.
 */
bool Http_Client::takeAsyncChunk(const uint8_t *buf, uint64_t size)
{
    if (nullptr == buf)
    {
        iScopedLock guard(m_async_lock);
        m_async_hint = size;
        m_async_hinted = true;
        return !m_async_cancel;
    }

    uint32_t idle_since = __i_dvc_ctrl.millis_now();

    while (size > 0)
    {
        uint32_t took = 0;
        {
            iScopedLock guard(m_async_lock);

            if (m_async_cancel || nullptr == m_async_buf)
            {
                return false;
            }

            uint32_t room = HTTP_ASYNC_STREAM_BUF_SIZE - m_async_buf_len;
            took = ((uint64_t)room < size) ? room : (uint32_t)size;
            memcpy(m_async_buf + m_async_buf_len, buf, took);
            m_async_buf_len += took;
        }

        buf += took;
        size -= took;

        if (took > 0)
        {
            idle_since = __i_dvc_ctrl.millis_now();
        }
        else if ((__i_dvc_ctrl.millis_now() - idle_since) >= HTTP_ASYNC_STREAM_STALL_MS)
        {
            SysLogE("Http_Client: stream not taken for %u ms\n", (unsigned)HTTP_ASYNC_STREAM_STALL_MS);
            return false;
        }
        else
        {
            __i_dvc_ctrl.wait(HTTP_CLIENT_READINTERVAL_MS);
        }
    }

    return true;
}

/**
 * Ends an async stream on its task: the result waits for the loop, or the
 * client frees itself straight away when the stream was cancelled
 */
void Http_Client::endAsyncStream(int64_t result)
{
    iScopedLock guard(m_async_lock);

    m_async_result = result;

    if (m_async_cancel)
    {
        pdiutil::safe_delete_array(m_async_buf);
        m_async_buf_len = 0;
        m_async_state = HTTP_ASYNC_IDLE;
        return;
    }

    m_async_state = HTTP_ASYNC_DONE;
}

bool Http_Client::streamBodyTo(int32_t &max_timeout)
{
    const uint16_t scratch_size = 1024;
    uint8_t *scratch = pdiutil::safe_new_array<uint8_t>(scratch_size);
    if (nullptr == scratch || !m_stream_writer) return false;

    char *content_length_hdr = nullptr;
    int64_t content_length = -1;
    pdiutil::string content_length_key = CHARPTR_WRAP(HTTP_HEADER_KEY_CONTENT_LENGTH);
    if (GetHeader(content_length_key.c_str(), content_length_hdr, false) && nullptr != content_length_hdr) {
        content_length = (int64_t)StringToUint64(content_length_hdr);
    }

    char *transferencoding = nullptr;
    bool is_chunked = false;
    pdiutil::string transfer_encoding_key = CHARPTR_WRAP(HTTP_HEADER_KEY_TRANSFER_ENCODING);
    if (GetHeader(transfer_encoding_key.c_str(), transferencoding, false) && nullptr != transferencoding) {
        pdiutil::string encoding_chunked = CHARPTR_WRAP("chunked");
        is_chunked = __are_arrays_equal(transferencoding, encoding_chunked.c_str(), strlen(transferencoding));
    }

    uint64_t size_hint = (content_length > 0) ? (uint64_t)content_length : 0;
    if (!m_stream_writer(nullptr, size_hint)) {
        pdiutil::safe_delete_array(scratch);
        return false;
    }

    bool ok = true;
    int last_logged_pct = 0;

    if (is_chunked) {

        bool finished = false;

        while (ok && m_client && Connected() && max_timeout > 0) {

            __i_dvc_ctrl.yield();

            char sizeLine[32];
            int slen = readPacket(m_client, (uint8_t*)sizeLine, sizeof(sizeLine) - 1, max_timeout, '\n');
            if (slen <= 0) { ok = false; break; }
            max_timeout = HTTP_CLIENT_MAX_READ_MS;
            sizeLine[slen] = '\0';
            uint64_t chunk_size = 0;
            if (!chunkSizeOf(sizeLine, slen, chunk_size)) {
                SysLogE("Http_Client: bad chunk size line\n");
                ok = false;
                break;
            }
            if (chunk_size == 0) { finished = true; break; }

            uint64_t remaining = chunk_size;
            while (remaining > 0 && ok) {
                __i_dvc_ctrl.yield();
                uint16_t want = remaining > scratch_size ? scratch_size : (uint16_t)remaining;
                uint16_t got  = readPacket(m_client, scratch, want, max_timeout, 0);
                if (got == 0) { ok = false; break; }
                max_timeout = HTTP_CLIENT_MAX_READ_MS;
                if (!m_stream_writer(scratch, got)) {
                    SysLogE("Http_Client: writer rejected %u bytes\n", (unsigned)got);
                    ok = false;
                    break;
                }
                m_stream_bytes_written += got;
                remaining -= got;

                if (content_length > 0) {
                    int pct = (int)((m_stream_bytes_written * 100) / content_length);
                    if (pct >= last_logged_pct + 1) {
                        LogI("Http_Client: download %u%\n", (unsigned)pct);
                        last_logged_pct = pct;
                    }
                }
            }

            uint8_t crlf[2];
            if (ok && (2 != readPacket(m_client, crlf, 2, max_timeout, 0) || '\r' != crlf[0] || '\n' != crlf[1])) {
                SysLogE("Http_Client: chunk not ended by CRLF\n");
                ok = false;
            }
        }

        if (ok && !finished) {
            SysLogE("Http_Client: chunked body ended before its last chunk\n");
            ok = false;
        }

    } else {

        int64_t remaining = (content_length >= 0) ? content_length : INT64_MAX;

        while (ok && remaining > 0 && m_client && max_timeout > 0) {

            __i_dvc_ctrl.yield();
            uint32_t iter_start = __i_dvc_ctrl.millis_now();

            uint16_t want = (uint64_t)remaining > scratch_size ? scratch_size : (uint16_t)remaining;
            uint16_t got  = readPacket(m_client, scratch, want, max_timeout, 0);

            if (got == 0) {
                if (content_length < 0) break;
                if (!Connected()) break;
                max_timeout -= (int32_t)(__i_dvc_ctrl.millis_now() - iter_start);
                continue;
            }
            max_timeout = HTTP_CLIENT_MAX_READ_MS;

            if (!m_stream_writer(scratch, got)) {
                SysLogE("Http_Client: writer rejected %u bytes\n", (unsigned)got);
                ok = false;
                break;
            }
            m_stream_bytes_written += got;
            if (content_length >= 0) remaining -= got;

            if (content_length > 0) {
                int pct = (int)((m_stream_bytes_written * 100) / content_length);
                if (pct >= last_logged_pct + 1) {
                    LogI("Http_Client: download %u%\n", (unsigned)pct);
                    last_logged_pct = pct;
                }
            }
        }
    }

    pdiutil::safe_delete_array(scratch);

    if (ok && content_length >= 0 && m_stream_bytes_written < content_length) ok = false;

    return ok;
}

#ifdef ENABLE_STORAGE_SERVICE

int64_t Http_Client::DownloadFile(const char *url, const char *dest_path)
{
    if (nullptr == url || nullptr == dest_path) return PDI_ERR_INVALID_ARG;

    pdiutil::string path = dest_path;

    // stream call will make first call of size hint. so avoid that while downloading file
    bool hint_called = false;
    return DownloadStream(url, [path, &hint_called](const uint8_t *buf, uint64_t sz) -> bool {
        if(!hint_called){
            hint_called = true;
            return true;
        }
        int written = __i_fs.writeFile(path.c_str(), (const char*)buf, (uint32_t)sz, true);
        if (written != (int)sz) {
            SysLogE("Http_Client: writeFile failed (%d/%u)\n", written, (unsigned)sz);
            return false;
        }
        return true;
    });
}

#endif

#endif