/******************************** Auth Services *******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 1st June 2019
******************************************************************************/

#include <config/Config.h>

#if defined(ENABLE_AUTH_SERVICE)

#include "AuthServiceProvider.h"
#include <service_provider/session/SessionManager.h>
#include <service_provider/user/UserStoreService.h>

/**
 * AuthServiceProvider constructor
 */
AuthServiceProvider::AuthServiceProvider(): m_initStatus(false), ServiceProvider(SERVICE_AUTH, RODT_ATTR("Auth"))
{
}

/**
 * AuthServiceProvider destructor
 */
AuthServiceProvider::~AuthServiceProvider()
{
}

/**
 * initialize the auth service
 *
 * @return PDI_OK once the service is up, else the reason it is not.
 */
pdi_err_t AuthServiceProvider::initService(void *arg)
{
  m_initStatus = __database_service.get_login_credential_table(&m_login_credentials);

  pdi_err_t _base = ServiceProvider::initService(arg);
  return m_initStatus ? _base : PDI_ERR_FAILURE;
}

/**
 * Logs a password check that failed, naming the account as asked for, cut to
 * the longest name an account can have and with anything unprintable shown as ?.
 *
 * @param const char* username
 */
static void logRefusedPassword(const char *username)
{
  char name[LOGIN_CONFIGS_BUF_SIZE];
  uint8_t i = 0;
  for( ; i < sizeof(name) - 1 && '\0' != username[i]; i++ ){
    name[i] = ( username[i] < 0x20 || username[i] > 0x7E ) ? '?' : username[i];
  }
  name[i] = '\0';
  SysLogW("auth: password refused for %s\n", name);
}

/**
 * handle auth check
 *
 * @param const char* username
 * @param const char* password
 */
bool AuthServiceProvider::isAuthorized(const char *username, const char *password)
{
  if( nullptr == username || nullptr == password ) return false;

  bool ok = false;

#ifdef ENABLE_STORAGE_SERVICE
  pdiutil::string shadow_path = CHARPTR_WRAP(USER_STORE_SHADOW_PATH);
  if( __i_fs.isFileExist(shadow_path.c_str()) ){
    ok = __user_store_service.verifyPassword(username, password);
  }else
#endif
  {
    ok = ( m_initStatus &&
        __are_str_equals(username, m_login_credentials.username, LOGIN_CONFIGS_BUF_SIZE) &&
        __are_str_equals(password, m_login_credentials.password, LOGIN_CONFIGS_BUF_SIZE)
    );
  }

  if( ok ){
    m_lastVerifiedUsername = username;
  }else{
    logRefusedPassword(username);
  }
  return ok;
}

/**
 * set authorised status
 *
 * @param bool auth
 */
void AuthServiceProvider::setAuthorized(bool auth)
{
  session_t *s = SessionManager::current();
  if( nullptr == s ) return;
  if( auth ){
    pdiutil::string username = !m_lastVerifiedUsername.empty() ? m_lastVerifiedUsername : m_login_credentials.username;
    uint16_t uid = USER_STORE_ROOT_UID;
    uint16_t gid = USER_STORE_ROOT_GID;
#ifdef ENABLE_STORAGE_SERVICE
    pdiutil::string shadow_path = CHARPTR_WRAP(USER_STORE_SHADOW_PATH);
    user_record_t rec;
    if( __user_store_service.findUserByName(username.c_str(), rec) ){
      uid = rec.m_uid;
      gid = rec.m_gid;
    }else if( __i_fs.isFileExist(shadow_path.c_str()) ){
      uid = USER_STORE_NOBODY_UID;
      gid = USER_STORE_NOBODY_GID;
    }
#endif
    PDI_LOCK_GUARD(SessionManager::tableLock());
    s->m_isAuthorized = auth;
    s->m_username = username;
    s->m_loginAt = (uint32_t)__i_dvc_ctrl.millis_now();
    s->m_lastActivityAt = s->m_loginAt;
    s->m_uid = uid;
    s->m_gid = gid;
#ifdef ENABLE_STORAGE_SERVICE
    s->m_umask = FILE_UMASK_DEFAULT;
#endif
  }else{
    PDI_LOCK_GUARD(SessionManager::tableLock());
    s->m_isAuthorized = auth;
    s->m_username.clear();
    s->m_loginAt = 0;
    s->m_lastActivityAt = 0;
    s->m_uid = 0;
    s->m_gid = 0;
#ifdef ENABLE_STORAGE_SERVICE
    s->m_umask = FILE_UMASK_DEFAULT;
#endif
    m_lastVerifiedUsername.clear();
  }
}

/**
 * record a verified username for a non-password auth method
 *
 * @param const char* username
 */
void AuthServiceProvider::setVerifiedUsername(const char *username)
{
  if( nullptr != username ){
    m_lastVerifiedUsername = username;
  }
}

/**
 * Moves the current session to its user's home, as a login does, leaving it in
 * place when the account names none.
 */
void AuthServiceProvider::enterHome()
{
#ifdef ENABLE_STORAGE_SERVICE
  pdiutil::string home;
  if( __user_store_service.homeOf(getUsername(), home) ){
    SessionManager::setPWD(home.c_str());
  }
#endif
}

/**
 * get authorised status
 *
 * @return bool
 */
bool AuthServiceProvider::getAuthorized()
{
  session_t *s = SessionManager::current();
  return ( nullptr != s && s->m_isAuthorized );
}

/**
 * get username
 *
 * @return const char*
 */
const char *AuthServiceProvider::getUsername()
{
  session_t *s = SessionManager::current();
  if( nullptr != s && !s->m_username.empty() ){
    return s->m_username.c_str();
  }
  return m_login_credentials.username;
}

/**
 * print login configs to terminal
 */
void AuthServiceProvider::printConfigToTerminal(iTerminalInterface *terminal)
{
  if( nullptr != terminal && m_initStatus ){

    terminal->writeln();
    terminal->writeln_ro(RODT_ATTR("Login Configs :"));
    terminal->writeln(m_login_credentials.username);
  }
}


AuthServiceProvider __auth_service;

#endif