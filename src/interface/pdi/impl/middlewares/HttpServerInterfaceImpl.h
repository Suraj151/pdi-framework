/********************** HTTP Server Interface Impl ****************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 1st June 2025
******************************************************************************/

#ifndef _HTTP_SERVER_INTERFACE_IMPL_H_
#define _HTTP_SERVER_INTERFACE_IMPL_H_

#include <interface/pdi/middlewares/iServerInterface.h>

// pulled in directly because Config.h only reaches the http settings when a
// http role is enabled, and this header is parsed either way
#include <config/HttpConfig.h>

/**
 * HttpServerInterfaceImpl class
 */
class HttpServerInterfaceImpl : public iHttpServerInterface
{

public:
  /**
   * HttpServerInterfaceImpl constructor.
   */
  HttpServerInterfaceImpl();
  /**
   * HttpServerInterfaceImpl destructor.
   */
  virtual ~HttpServerInterfaceImpl();

  virtual void begin(uint16_t port=80, bool secure=false) override;
  virtual void handleClient() override;
  virtual void close() override;

  #ifdef ENABLE_TLS_SERVICE
  virtual bool isSecure() const override { return m_secure; }
  #endif

  #ifdef ENABLE_TLS_SERVICE
  virtual void setServerCertificatePath(const char* path) override;
  virtual void setServerPrivateKeyPath(const char* path) override;
  virtual void setClientCertificateAuthorityPath(const char* path) override;
  #endif

  virtual void on(const pdiutil::string &uri, CallBackVoidArgFn handler) override;
  virtual void onNotFound(CallBackVoidArgFn fn) override;   // called when handler is not assigned

  virtual pdiutil::string arg(const pdiutil::string &name) const override;                        // get request argument value by name
  virtual bool hasArg(const pdiutil::string &name) const override;                                // check if argument exists
  virtual bool isPostRequest() const override;                                                    // check if request method is POST

  virtual void collectHeaders(const char *headerKeys[], const size_t headerKeysCount) override;   // set the request headers to collect
  virtual pdiutil::string header(const pdiutil::string &name) const override;                     // get request header value by name
  virtual bool hasHeader(const pdiutil::string &name) const override;                             // check if header exists
  virtual void addHeader(const pdiutil::string &name, const pdiutil::string &value) override;

  virtual void setStoragePath(const pdiutil::string &storagepath) override;                  // set storage path for static files
  virtual bool handleStaticFileRequest() override;
  virtual void setUploadGate(CallBackVoidArgBoolRetFn gate) override;

  virtual void send(int code, mimetype_t content_type = MIME_TYPE_MAX, const char *content = nullptr, bool send_in_chunks = false) override;
  virtual void sendChunk(const char *chunk = nullptr) override;
protected:

  iTcpServerInterface* m_server;
  iClientInterface* m_client;
  uint64_t m_currentclient_lastactivity_timestamp;
  volatile bool m_handlingclientfromcb;
  bool m_close_after_response;
  bool m_responded;
  #ifdef ENABLE_TLS_SERVICE
  bool m_secure;
  #endif

  #if defined(ENABLE_HTTPS_SERVER) && defined(ENABLE_TLS_SERVICE)
  iTcpServerInterface* m_insecure_server;
  void sendHttpsRedirect();
  #endif

  #ifdef ENABLE_TLS_SERVICE
  pdiutil::string m_serverCertPath;
  pdiutil::string m_serverKeyPath;
  pdiutil::string m_clientCaPath;
  #endif

  struct UriToHandlerMap{
    pdiutil::string uri;
    CallBackVoidArgFn urihandler = nullptr;
    static CallBackVoidArgFn notFoundHandler;

    UriToHandlerMap(const pdiutil::string &uri, CallBackVoidArgFn handler)
      : uri(uri), urihandler(handler) {}
  };
  
  pdiutil::vector<UriToHandlerMap> m_uriHandlerMap;
  pdiutil::string m_responseHeaders;

  pdiutil::string m_storagePath; // Storage path for static files
  CallBackVoidArgBoolRetFn m_uploadGate;

  struct HttpRequestData{

    pdiutil::string method; // HTTP method
    pdiutil::string version; // HTTP version
    pdiutil::string uri;    // Request URI
    pdiutil::string body; // Request body
    pdiutil::vector<http_header_t> headers;
    pdiutil::vector<http_query_t> queries; // Query parameters
    pdiutil::vector<http_query_t> formdata; // Form data parameters
    pdiutil::vector<http_file_t> files; // Uploaded files
    bool isPending; // Indicates if the request is still being processed
    uint8_t refused;

    void clear() {
      pdiutil::string().swap(method);
      pdiutil::string().swap(version);
      pdiutil::string().swap(uri);
      pdiutil::string().swap(body);
      for (auto &header : headers) {
        header.setvalue((const char*)header.key, nullptr);
      }
      pdiutil::vector<http_query_t>().swap(queries);
      pdiutil::vector<http_query_t>().swap(formdata);
      pdiutil::vector<http_file_t>().swap(files);
      isPending = false;
      refused = HTTP_REQUEST_ACCEPTED;
    }

  } m_clientRequest;

  void parseRequest();
  void prepareResponseHeader(pdiutil::string& _header, int code, const char *content_type, uint32_t content_length, bool chunk_encoding = false);
  void sendResponse(int code, mimetype_t content_type, const char *content, bool chunk_encoding = false);
  void closeClient();

  /**
   * @brief whether a connection is waiting on any port this server listens on.
   */
  bool hasWaitingClient();

  /**
   * @brief whether the request's protocol version takes a chunked reply; one older
   * than 1.1 is sent the body as it is and the connection closed after it.
   */
  bool requestTakesChunks() const;

  /**
   * @brief deletes every file the request staged that its route left in place.
   */
  void dropUnclaimedUploads();
};

#endif
