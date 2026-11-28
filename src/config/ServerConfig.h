/*************************** Server Config page *******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 1st June 2019
******************************************************************************/
#ifndef _SERVER_CONFIG_H_
#define _SERVER_CONFIG_H_

#include "Common.h"

#define DEFAULT_LOGIN_USERNAME     USER
#define DEFAULT_LOGIN_PASSWORD     PASSPHRASE

#ifdef ENABLE_HTTP_SERVER
#define SERVER_SESSION_NAME     "pdi_session"
#endif
#define SERVER_COOKIE_MAX_AGE   300

#define LOGIN_CONFIGS_BUF_SIZE 25

struct login_credential {

  // Default Constructor
  login_credential(){
    clear();
  }

  // Clear members method
  void clear(){
    memset((void *)this, 0, sizeof(*this));
    memset(username, 0, LOGIN_CONFIGS_BUF_SIZE);
    memset(password, 0, LOGIN_CONFIGS_BUF_SIZE);
    #ifdef ENABLE_HTTP_SERVER
    memset(session_name, 0, LOGIN_CONFIGS_BUF_SIZE);
    #endif

    memcpy(username, DEFAULT_LOGIN_USERNAME, sizeof(DEFAULT_LOGIN_USERNAME));
    memcpy(password, DEFAULT_LOGIN_PASSWORD, sizeof(DEFAULT_LOGIN_PASSWORD));
    #ifdef ENABLE_HTTP_SERVER
    memcpy(session_name, SERVER_SESSION_NAME, sizeof(SERVER_SESSION_NAME));
    #endif

    cookie_max_age = SERVER_COOKIE_MAX_AGE;
  }

  char username[LOGIN_CONFIGS_BUF_SIZE];
  char password[LOGIN_CONFIGS_BUF_SIZE];
  #ifdef ENABLE_HTTP_SERVER
  char session_name[LOGIN_CONFIGS_BUF_SIZE];
  #endif
  uint16_t cookie_max_age;
};

// const login_credential PROGMEM _login_credential_defaults = {
//   DEFAULT_LOGIN_USERNAME,  DEFAULT_LOGIN_PASSWORD, SERVER_SESSION_NAME, SERVER_COOKIE_MAX_AGE
// };

const size_t login_credential_size = sizeof(login_credential) + 5;

using login_credential_table = login_credential;

#ifdef ENABLE_HTTP_SERVER

#ifndef WEB_MAX_SESSIONS
#define WEB_MAX_SESSIONS 2
#endif

#ifndef WEB_SESSION_TOKEN_BYTES
#define WEB_SESSION_TOKEN_BYTES 16
#endif

#define WEB_SESSION_TOKEN_HEX_LEN (WEB_SESSION_TOKEN_BYTES * 2)

#ifndef WEB_SESSION_ABSOLUTE_MAX_AGE
#define WEB_SESSION_ABSOLUTE_MAX_AGE 28800
#endif

#ifndef WEB_LOGIN_MAX_ATTEMPTS
#define WEB_LOGIN_MAX_ATTEMPTS 5
#endif

#ifndef WEB_LOGIN_LOCKOUT_DURATION
#define WEB_LOGIN_LOCKOUT_DURATION 300
#endif

#ifndef WEB_CSRF_FIELD_NAME
#define WEB_CSRF_FIELD_NAME "csrf"
#endif

struct web_session_t : public session_t {

  web_session_t() : m_cookieIssuedAt(0) {
    clearToken();
  }

  void clear() override {
    session_t::clear();
    clearToken();
    m_cookieIssuedAt = 0;
  }

  void clearToken(){
    memset(m_token, 0, sizeof(m_token));
    memset(m_csrf, 0, sizeof(m_csrf));
  }

  char m_token[WEB_SESSION_TOKEN_HEX_LEN + 1];
  char m_csrf[WEB_SESSION_TOKEN_HEX_LEN + 1];

  // when the client cookie was last handed out. the browser expiry is fixed at
  // the moment it is issued, so it has to be reissued to follow the session
  uint32_t m_cookieIssuedAt;
};

#endif

#endif
