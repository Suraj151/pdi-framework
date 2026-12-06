/***************************** HTTP Config page *******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 1st June 2019
******************************************************************************/
#ifndef _HTTP_CONFIG_H_
#define _HTTP_CONFIG_H_

#include "Common.h"

/* Http defs */
enum http_resp_code : uint16_t {
    HTTP_RESP_OK = 200,
    HTTP_RESP_MULTIPLE_CHOICES = 300,
    HTTP_RESP_MOVED_PERMANENTLY = 301,
    HTTP_RESP_FOUND = 302,
    HTTP_RESP_SEE_OTHER = 303,
    HTTP_RESP_NOT_MODIFIED = 304,
    HTTP_RESP_USE_PROXY = 305,
    HTTP_RESP_TEMPORARY_REDIRECT = 307,
    HTTP_RESP_PERMANENT_REDIRECT = 308,
    HTTP_RESP_BAD_REQUEST = 400,
    HTTP_RESP_UNAUTHORIZED = 401,
    HTTP_RESP_PAYMENT_REQUIRED = 402,
    HTTP_RESP_FORBIDDEN = 403,
    HTTP_RESP_NOT_FOUND = 404,
    HTTP_RESP_METHOD_NOT_ALLOWED = 405,
    HTTP_RESP_REQUEST_TIMEOUT = 408,
    HTTP_RESP_PAYLOAD_TOO_LARGE = 413,
    HTTP_RESP_URI_TOO_LONG = 414,
    HTTP_RESP_INTERNAL_SERVER_ERROR = 500,
    HTTP_RESP_NOT_IMPLEMENTED = 501,
    HTTP_RESP_BAD_GATEWAY = 502,
    HTTP_RESP_SERVICE_UNAVAILABLE = 503,
    HTTP_RESP_GATEWAY_TIMEOUT = 504,
    HTTP_RESP_HTTP_VERSION_NOT_SUPPORTED = 505,
    HTTP_RESP_VARIANT_ALSO_NEGOTIATES = 506,
    HTTP_RESP_MAX = 999
};
typedef enum http_resp_code http_resp_code_t;

enum http_version : uint8_t {
    HTTP_VERSION_1_0,
    HTTP_VERSION_1_1,
    HTTP_VERSION_2,
    HTTP_VERSION_3,
    HTTP_VERSION_MAX
};
typedef enum http_version http_version_t;

enum http_async_state : uint8_t {
    HTTP_ASYNC_IDLE,
    HTTP_ASYNC_RUNNING,
    HTTP_ASYNC_DONE,
};
typedef enum http_async_state http_async_state_t;

enum http_method : uint8_t {
    HTTP_METHOD_GET,
    HTTP_METHOD_POST,
    HTTP_METHOD_HEAD,
    HTTP_METHOD_PUT,
    HTTP_METHOD_PATCH,
    HTTP_METHOD_DELETE,
    HTTP_METHOD_OPTIONS,
    HTTP_METHOD_MAX,
};
typedef enum http_method http_method_t;


#ifndef HTTP_HOST_CONNECT_TIMEOUT
#define HTTP_HOST_CONNECT_TIMEOUT 2000
#endif

#ifndef HTTP_DEFAULT_PORT
#define HTTP_DEFAULT_PORT 80
#endif

#ifndef HTTPS_DEFAULT_PORT
#define HTTPS_DEFAULT_PORT 443
#endif

#ifndef HTTP_DEFAULT_VERSION
#define HTTP_DEFAULT_VERSION HTTP_VERSION_1_1
#endif

#ifndef HTTP_DEFAULT_KEEP_ALIVE_MS
#define HTTP_DEFAULT_KEEP_ALIVE_MS 30000
#endif

/* how long a new connection keeps its turn for its first request while another waits */
#ifndef HTTP_FIRST_REQUEST_GRACE_MS
#define HTTP_FIRST_REQUEST_GRACE_MS 5000
#endif

/* the version the portal answers with when a request did not give one */
#define HTTP_SERVER_VERSION "HTTP/1.1"

/* a request read whole, one whose line is too long, and one that did not arrive whole in time */
#define HTTP_REQUEST_ACCEPTED 0
#define HTTP_REQUEST_LINE_TOO_LONG 1
#define HTTP_REQUEST_INCOMPLETE 2
#define HTTP_REQUEST_TOO_LARGE 3 /* a body past HTTP_MAX_BODY_SIZE, answered 413 */

/* how long a new connection that has sent nothing keeps its turn while another waits */
#ifndef HTTP_SILENT_GRACE_MS
#define HTTP_SILENT_GRACE_MS 500
#endif

/* connections the portal lets wait while it serves one */
#ifndef HTTP_SERVER_PENDING_MAX
#define HTTP_SERVER_PENDING_MAX 1
#endif

// Client specific defines
#define HTTP_CLIENT_BUF_SIZE 640
#define HTTP_CLIENT_READINTERVAL_MS 10
#define HTTP_CLIENT_MAX_READ_MS 1500

// Stack given to the task carrying an async request. A tls request needs more,
// compare TLS_TASK_STACK_SIZE which carries a whole bearssl session.
#ifndef HTTP_ASYNC_TASK_STACK_SIZE
#define HTTP_ASYNC_TASK_STACK_SIZE (6*1024)
#endif

#ifndef HTTP_ASYNC_STREAM_BUF_SIZE
#define HTTP_ASYNC_STREAM_BUF_SIZE 2048 /* body bytes an async stream holds for the loop to take */
#endif

#ifndef HTTP_ASYNC_STREAM_STALL_MS
#define HTTP_ASYNC_STREAM_STALL_MS 5000 /* longest an async stream waits for the loop to take its bytes */
#endif

// Bytes read in one pass while receiving a multipart body. Also drives the file
// write granularity as a chunk is flushed every second pass.
/**
 * How long a multipart body may make no progress before the transfer is
 * abandoned. Reached when the peer stops sending mid-upload, or when memory is
 * too low to keep buffering, either of which would otherwise spin the read loop.
 */
#ifndef HTTP_UPLOAD_STALL_TIMEOUT_MS
#define HTTP_UPLOAD_STALL_TIMEOUT_MS 10000
#endif

#ifndef HTTP_HEADER_LINE_MAX
#define HTTP_HEADER_LINE_MAX 512 /* bytes of one request header line kept; the rest of a longer line is dropped */
#endif

#ifndef HTTP_REQUEST_LINE_MAX
#define HTTP_REQUEST_LINE_MAX 1024 /* bytes a request line may take; a longer one is answered 414 and the connection closed */
#endif

/**
 * How often the multipart reader reports its progress, counted in read blocks.
 * Raise it to keep the log quieter on a fast link.
 */
#ifndef HTTP_UPLOAD_LOG_EVERY_N_BLOCKS
#define HTTP_UPLOAD_LOG_EVERY_N_BLOCKS 64
#endif

#define HTTP_UPLOAD_DIR_ARG "dir"           /* form field naming the directory an upload is bound for */

#define HTTP_UPLOAD_UNNAMED_FILE "upload"   /* name an upload is staged under when it came with none */

#ifndef HTTP_UPLOAD_READ_BLOCK_SIZE
#define HTTP_UPLOAD_READ_BLOCK_SIZE 2048
#endif

#ifndef HTTP_UPLOAD_WRITE_BLOCK_SIZE
#define HTTP_UPLOAD_WRITE_BLOCK_SIZE 2048  /* upload bytes gathered before one write to the staging file */
#endif

#ifndef HTTP_UPLOAD_WRITE_BLOCK_MIN
#define HTTP_UPLOAD_WRITE_BLOCK_MIN 256    /* smallest gathering buffer an upload takes when the heap is short */
#endif

#ifndef HTTP_MAX_BODY_SIZE
#define HTTP_MAX_BODY_SIZE 4096
#endif

#define HTTP_HEADER_KEY_HOST            "Host"
#define HTTP_HEADER_KEY_USER_AGENT      "User-Agent"
#define HTTP_HEADER_KEY_ACCEPT_ENCODING "Accept-Encoding"
#define HTTP_HEADER_KEY_TRANSFER_ENCODING "Transfer-Encoding"
#define HTTP_HEADER_KEY_CONNECTION      "Connection"
#define HTTP_HEADER_KEY_LOCATION        "Location"
#define HTTP_HEADER_KEY_AUTHORIZATION   "Authorization"
#define HTTP_HEADER_KEY_CONTENT_TYPE    "Content-Type"
#define HTTP_HEADER_KEY_CONTENT_LENGTH  "Content-Length"
#define HTTP_HEADER_KEY_KEEP_ALIVE      "Keep-Alive"
#define HTTP_HEADER_KEY_ACCESS_CONTROL_ALLOW_ORIGIN "Access-Control-Allow-Origin"
#define HTTP_HEADER_KEY_CONTENT_DISPOSITION "Content-Disposition"
#define HTTP_HEADER_KEY_STRICT_TRANSPORT_SECURITY "Strict-Transport-Security"
#define HTTP_HEADER_KEY_ALLOW           "Allow"

#ifndef HTTPS_HSTS_MAX_AGE_SECONDS
// HSTS pins the origin to HTTPS-only for the configured age; with a
// self-signed cert it disables the browser click-through and hard-fails.
// Set non-zero (e.g. 31536000) only when a trusted CA-signed cert is used.
#define HTTPS_HSTS_MAX_AGE_SECONDS 0
// #define HTTPS_HSTS_MAX_AGE_SECONDS 31536000
#endif

// #define HTTP_VERSION_1_0_STR            "HTTP/1.0"
// #define HTTP_VERSION_1_1_STR            "HTTP/1.1"
// #define HTTP_VERSION_2_STR              "HTTP/2.0"
// #define HTTP_VERSION_3_STR              "HTTP/3.0"

// #define HTTP_METHOD_GET_STR             "GET"
// #define HTTP_METHOD_POST_STR            "POST"
// #define HTTP_METHOD_HEAD_STR            "HEAD"
// #define HTTP_METHOD_PUT_STR             "PUT"
// #define HTTP_METHOD_PATCH_STR           "PATCH"
// #define HTTP_METHOD_DELETE_STR          "DELETE"
// #define HTTP_METHOD_OPTIONS_STR         "OPTIONS"


/**
 * http parameter structure
 */
struct http_param_t{

    char *key = nullptr;
    char *value = nullptr;

    // Constructor
    http_param_t() : 
        key(nullptr),
        value(nullptr)
    {
    }

    // Parameterised Constructor
    http_param_t(const char *_key, const char *_value) : 
        key(nullptr),
        value(nullptr)
    {
        fill(_key, _value);
    }

    // Copy Constructor
    http_param_t(const http_param_t &obj):
        key(nullptr),
        value(nullptr)
    {
        fill(obj.key, obj.value);
    }

    // Assignment Operator
    http_param_t& operator=(const http_param_t &obj){

        if (this != &obj) {
            fill(obj.key, obj.value);
        }
        return *this;
    }

    // Move constructor
    http_param_t(http_param_t&& other) noexcept
        : key(other.key), value(other.value) {
        other.key = nullptr;
        other.value = nullptr;
    }

    // Move assignment
    http_param_t& operator=(http_param_t&& other) noexcept {
        if (this != &other) {
            clear();
            key = other.key;
            value = other.value;
            other.key = nullptr;
            other.value = nullptr;
        }
        return *this;
    }

    // Destructor
    ~http_param_t(){
        clear();
    }

    // fill param bag
    void fill(const char *_key, const char *_value){

        clear(); // clear existing resources

        if (nullptr != _key){

            uint16_t _len = strlen(_key);
            key = pdiutil::safe_new_array<char>(_len + 1);
            if (nullptr != key){
                memcpy(key, _key, _len);
            }
        }

        if (nullptr != _value){

            uint16_t _len = strlen(_value);
            value = pdiutil::safe_new_array<char>(_len + 1);
            if (nullptr != value){
                memcpy(value, _value, _len);
            }
        }
    }

    // check if key matches with provided key 
    bool isKeyMatch(const char *_key) const{

        if (
            nullptr == _key || 
            nullptr == key || 
            strcmp(key, _key) != 0
        )
            return false;
        
        return true;
    }

    // set value if key is matching 
    bool setvalue(const char *_key, const char *_value){

        if (
            nullptr == _key || 
            nullptr == key || 
            strcmp(key, _key) != 0
        )
            return false;
        
        pdiutil::safe_delete_array(value);

        if (nullptr != _value){

            uint16_t _len = strlen(_value);
            value = pdiutil::safe_new_array<char>(_len + 1);
            if (nullptr != value){
                memcpy(value, _value, _len);
            }
        }

        return true;
    }

    // clear request resources and set to defaults
    void clear(){

        pdiutil::safe_delete_array(key);
        pdiutil::safe_delete_array(value);
    }
};

using http_header_t = http_param_t;
using http_query_t = http_param_t;
using http_file_t = http_param_t;

#endif
