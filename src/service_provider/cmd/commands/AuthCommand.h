/********************************* Auth Command *******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 1st June 2019
******************************************************************************/

#ifndef _AUTH_COMMAND_H_
#define _AUTH_COMMAND_H_

#include "CommandCommon.h"

#ifdef ENABLE_AUTH_SERVICE

/**
 * login command
 * 
 * e.g. login u=pdiStack, p=pdiStack@123
 */
struct LoginCommand : public CommandBase {

	/* Constructor */
	LoginCommand(){
		Clear();
		SetCommand(CMD_NAME_LOGIN);
		setArgs(RODT_ATTR(""), 2, true);
		AddOption(CMD_OPTION_NAME_U);
		AddOption(CMD_OPTION_NAME_P);
	}

    /**
     * @brief Register the command.
     */
    static void RegisterCommand(){
		CommandBase::RegisterCommand(CMD_NAME_LOGIN, [](void *arg)->void *{
			return pdiutil::safe_new<LoginCommand>();
		});
	}

	const char* getUsage() const override {
		return RODT_ATTR("login [u=<user>,p=<pass>]  interactive login (three-line if args omitted)");
	}

	bool wantsMaskedInput() override { return isWaitingForOption(CMD_OPTION_NAME_P); }
	bool carriesSecret(uint16_t operands, const char *, int16_t) const override { return operands > 0; }

	/* execute command with provided options */
	pdi_err_t execute(cmd_term_inseq_t terminputaction){

		pdi_err_t result = PDI_OK;

		if( !__auth_service.getAuthorized() ){

			char _username[LOGIN_CONFIGS_BUF_SIZE];
			char _password[USER_STORE_PASSWORD_MAX + 1];

			memset(_username, 0, sizeof(_username));
			memset(_password, 0, sizeof(_password));
			bool _toolong = false;

			CommandOption *usernamecmdoptn = RetrieveOption(CMD_OPTION_NAME_U);	
			CommandOption *passwordcmdoptn = RetrieveOption(CMD_OPTION_NAME_P);	

			bool isUsernameProvided = ( nullptr != usernamecmdoptn && nullptr != usernamecmdoptn->optionval && usernamecmdoptn->optionvalsize > 0 );
			bool isPasswordProvided = ( nullptr != passwordcmdoptn && nullptr != passwordcmdoptn->optionval && passwordcmdoptn->optionvalsize > 0 );

			if( isUsernameProvided ){
				if( usernamecmdoptn->optionvalsize >= (int16_t)sizeof(_username) ){
					_toolong = true;
				}else{
					memcpy(_username, usernamecmdoptn->optionval, usernamecmdoptn->optionvalsize);
				}
				if( !isPasswordProvided ){
					holdOptionValue(CMD_OPTION_NAME_U);
				}
			}else{
				setWaitingForOption(CMD_OPTION_NAME_U);
				if( nullptr != m_terminal ){
					m_terminal->putln();
      				m_terminal->write(CMD_NAME_LOGIN);
					m_terminal->write_ro(RODT_ATTR(": "));
				}
				return CMD_ERROR_AGAIN;
			}

			bool isPasswordAnswered = isWaitingForOption(CMD_OPTION_NAME_P) &&
									  terminputaction == CMD_TERM_INSEQ_ENTER;

			if( isPasswordProvided ){
				if( passwordcmdoptn->optionvalsize >= (int16_t)sizeof(_password) ){
					_toolong = true;
				}else{
					memcpy(_password, passwordcmdoptn->optionval, passwordcmdoptn->optionvalsize);
				}
			}else{

				if( terminputaction == CMD_TERM_INSEQ_CTRL_C ||
					terminputaction == CMD_TERM_INSEQ_CTRL_Z ){
					setWaitingForOption(CMD_OPTION_NAME_U);
					return CMD_ERROR_CANCELED;
				}

				if( !isPasswordAnswered ){
					setWaitingForOption(CMD_OPTION_NAME_P);
					if( nullptr != m_terminal ){
						m_terminal->putln();
						m_terminal->write_ro(RODT_ATTR(CMD_MSG_PASSWORD_PROMPT));
					}
					return CMD_ERROR_AGAIN;
				}
			}

			if( !_toolong && strlen(_username) && strlen(_password) && __auth_service.isAuthorized(_username, _password) ){
				__auth_service.setAuthorized(true);
				__auth_service.enterHome();
			}else{

				result = CMD_ERROR_ACCES;
				ResultToTerminal(result);
				setWaitingForOption(CMD_OPTION_NAME_U);
			}
		}

		return result;
	}
};

/**
 * logout command
 * 
 */
struct LogoutCommand : public CommandBase {

	/* Constructor */
	LogoutCommand(){
		Clear();
		SetCommand(CMD_NAME_LOGOUT);
		setArgs(RODT_ATTR(""), 0);
	}

    /**
     * @brief Register the command.
     */
    static void RegisterCommand(){
		CommandBase::RegisterCommand(CMD_NAME_LOGOUT, [](void *arg)->void *{
			return pdiutil::safe_new<LogoutCommand>();
		});
	}

	const char* getUsage() const override {
		return RODT_ATTR("logout  end the session (or close the telnet/SSH channel)");
	}

	/* execute command with provided options */
	pdi_err_t execute(cmd_term_inseq_t terminputaction){

		__auth_service.setAuthorized(false);
		Environment::clearSession();
		#ifdef ENABLE_SCRIPT_RUNNER
		ScriptRunner::clearSession();
		#endif

		#ifdef ENABLE_STORAGE_SERVICE
		SessionManager::setPWD(__i_fs.getHomeDirectory());
		#endif

		if( nullptr != m_terminal ){
			terminal_types_t t = m_terminal->get_terminal_type();
			if( TERMINAL_TYPE_TELNET == t || TERMINAL_TYPE_SSH == t ){
				return CMD_ERROR_INTR;
			}
		}
		return PDI_OK;
	}
};

#endif


#endif
