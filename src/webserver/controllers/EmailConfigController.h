/************************** Email Config Controller ****************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 1st June 2019
******************************************************************************/

#ifndef _WEB_SERVER_EMAIL_CONFIG_CONTROLLER_
#define _WEB_SERVER_EMAIL_CONFIG_CONTROLLER_

#include "Controller.h"
#include <service_provider/email/EmailServiceProvider.h>
#include <webserver/pages/EmailConfigPage.h>
#include <webserver/pages/WiFiConfigPage.h>

#define TEST_EMAIL_MESSAGE "this is test mail from pdistack"

/**
 * EmailConfigController class
 */
class EmailConfigController : public Controller
{

protected:
	/**
	 * @var	email_config_table*  m_email_configs
	 */
	email_config_table *m_email_configs;

public:
	/**
	 * EmailConfigController constructor
	 */
	EmailConfigController() : Controller("email"), m_email_configs(nullptr)
	{
	}

	/**
	 * EmailConfigController destructor
	 */
	~EmailConfigController()
	{
		if (nullptr != this->m_email_configs) _ClearObject(this->m_email_configs);
		pdiutil::safe_delete(this->m_email_configs);
	}

	/**
	 * register email config controller
	 *
	 */
	void boot(void)
	{

		if (nullptr != this->m_route_handler)
		{
			this->m_route_handler->register_route(
				WEB_SERVER_EMAIL_CONFIG_ROUTE, [&]()
				{ this->handleEmailConfigRoute(); },
				ROOT_AUTH_MIDDLEWARE);
		}
	}

	/**
	 * build email config html.
	 *
	 * @param	char*		_page
	 * @param	bool|false	_is_error
	 * @param	bool|false	_enable_flash
	 * @param	bool|false	_is_test_mail
	 * @param	int|PAGE_HTML_MAX_SIZE	_max_size
	 */
	void build_email_config_html(char *_page, bool _is_error = false, bool _enable_flash = false, bool _is_test_mail = false, int _max_size = PAGE_HTML_MAX_SIZE)
	{

		// memset(_page, 0, _max_size);
		concat_header_html( _page );
		strcat_ro(_page, WEB_SERVER_EMAIL_CONFIG_PAGE_TOP);
		CONTINUE_SEND_IN_CHUNK(_page);

		char _port[10];
		memset(_port, 0, 10);
		__appendUintToBuff(_port, "%d", this->m_email_configs->mail_port, 8);
		pdiutil::string _password_type_ro = CHARPTR_WRAP("password");
		// char _freq[10];memset( _freq, 0, 10 );
		// __appendUintToBuff( _freq, "%d", this->m_email_configs->mail_frequency, 8 );

		concat_tr_input_html_tags(_page, RODT_ATTR("Domain:"), RODT_ATTR("ml_dmn"), this->m_email_configs->sending_domain, DEFAULT_SENDING_DOMAIN_MAX_SIZE - 1);
		concat_tr_input_html_tags(_page, RODT_ATTR("Mail Server:"), RODT_ATTR("ml_srvr"), this->m_email_configs->mail_host, DEFAULT_MAIL_HOST_MAX_SIZE - 1);

		concat_tr_input_html_tags(_page, RODT_ATTR("Mail Port:"), RODT_ATTR("ml_prt"), _port);
		concat_tr_input_html_tags(_page, RODT_ATTR("Mail Username:"), RODT_ATTR("ml_usr"), this->m_email_configs->mail_username, DEFAULT_MAIL_USERNAME_MAX_SIZE - 1);
		concat_tr_input_html_tags(_page, RODT_ATTR("Mail Password:"), RODT_ATTR("ml_psw"), this->m_email_configs->mail_password, DEFAULT_MAIL_PASSWORD_MAX_SIZE - 1, (char *)_password_type_ro.c_str());
		CONTINUE_SEND_IN_CHUNK(_page);

		concat_tr_input_html_tags(_page, RODT_ATTR("Mail From:"), RODT_ATTR("ml_frm"), this->m_email_configs->mail_from, DEFAULT_MAIL_FROM_MAX_SIZE - 1);
		concat_tr_input_html_tags(_page, RODT_ATTR("Mail From Name:"), RODT_ATTR("ml_frnm"), this->m_email_configs->mail_from_name, DEFAULT_MAIL_FROM_NAME_MAX_SIZE - 1);

		concat_tr_input_html_tags(_page, RODT_ATTR("Mail To:"), RODT_ATTR("ml_to"), this->m_email_configs->mail_to, DEFAULT_MAIL_TO_MAX_SIZE - 1);
		concat_tr_input_html_tags(_page, RODT_ATTR("Mail Subject:"), RODT_ATTR("ml_sub"), this->m_email_configs->mail_subject, DEFAULT_MAIL_SUBJECT_MAX_SIZE - 1);
		concat_tr_input_html_tags(_page, RODT_ATTR("Send Test Mail ?"), RODT_ATTR("tstml"), "test", HTML_INPUT_TAG_DEFAULT_MAXLENGTH, HTML_INPUT_CHECKBOX_TAG_TYPE, false);
		// concat_tr_input_html_tags( _page, RODT_ATTR("Mail Frequency:"), RODT_ATTR("ml_freq"), _freq );
		CONTINUE_SEND_IN_CHUNK(_page);

		concat_csrf_input_html_tag( _page );
		strcat_ro(_page, WEB_SERVER_WIFI_CONFIG_PAGE_BOTTOM);

		if (_enable_flash)
			concat_flash_message_div(_page, _is_error ? RODT_ATTR("Invalid length error") : _is_test_mail ? HTML_EMAIL_SUCCESS_FLASH
																									 : HTML_SUCCESS_FLASH,
									 _is_error ? ALERT_DANGER : ALERT_SUCCESS);
		strcat_ro(_page, WEB_SERVER_FOOTER_HTML);
		CONTINUE_SEND_IN_CHUNK(_page);
	}

	/**
	 * build and send email config page.
	 * when posted, get email configs from client and set them in database.
	 */
	void handleEmailConfigRoute(void)
	{

		if (nullptr == this->m_web_resource ||
			nullptr == this->m_web_resource->m_db_conn ||
			nullptr == this->m_web_resource->m_server ||
			nullptr == this->m_route_handler)
		{
			return;
		}

		this->m_email_configs = pdiutil::safe_new<email_config_table>();
		char *_page = (nullptr != this->m_email_configs) ? pdiutil::safe_new_array<char>(PAGE_HTML_MAX_SIZE) : nullptr;
		if (nullptr == _page)
		{
			if (nullptr != this->m_email_configs) _ClearObject(this->m_email_configs);
			pdiutil::safe_delete(this->m_email_configs);
			return;
		}
		this->m_web_resource->m_db_conn->get_email_config_table(this->m_email_configs);

		LogI("Handling Email Config route\n");

		bool _is_posted = false;
		bool _is_test_mail = false;
		bool _is_error = true;

		if (this->m_web_resource->m_server->isPostRequest() && this->m_web_resource->m_server->hasArg(CHARPTR_WRAP("ml_dmn")) && this->m_web_resource->m_server->hasArg(CHARPTR_WRAP("ml_srvr")))
		{

			pdiutil::string _mail_domain = this->m_web_resource->m_server->arg(CHARPTR_WRAP("ml_dmn"));
			pdiutil::string _mail_server = this->m_web_resource->m_server->arg(CHARPTR_WRAP("ml_srvr"));
			pdiutil::string _mail_port = this->m_web_resource->m_server->arg(CHARPTR_WRAP("ml_prt"));
			pdiutil::string _mail_username = this->m_web_resource->m_server->arg(CHARPTR_WRAP("ml_usr"));
			pdiutil::string _mail_password = this->m_web_resource->m_server->arg(CHARPTR_WRAP("ml_psw"));
			pdiutil::string _mail_from = this->m_web_resource->m_server->arg(CHARPTR_WRAP("ml_frm"));
			pdiutil::string _mail_from_name = this->m_web_resource->m_server->arg(CHARPTR_WRAP("ml_frnm"));
			pdiutil::string _mail_to = this->m_web_resource->m_server->arg(CHARPTR_WRAP("ml_to"));
			pdiutil::string _mail_subject = this->m_web_resource->m_server->arg(CHARPTR_WRAP("ml_sub"));
			// pdiutil::string _mail_frequency = this->m_web_resource->m_server->arg(CHARPTR_WRAP("ml_freq"));
			pdiutil::string _test_mail = this->m_web_resource->m_server->arg(CHARPTR_WRAP("tstml"));
			__i_dvc_ctrl.yield();

			LogI("\nSubmitted info :\n");
			LogI("mail domain : %s\n",_mail_domain.c_str());
			LogI("mail server : %s\n",_mail_server.c_str());
			LogI("mail port : %s\n",_mail_port.c_str());
			LogI("mail username : %s\n",_mail_username.c_str());
			LogI("mail password : %s\n",_mail_password.c_str());
			LogI("mail from : %s\n",_mail_from.c_str());
			LogI("mail from name : %s\n",_mail_from_name.c_str());
			LogI("mail to : %s\n",_mail_to.c_str());
			LogI("mail subject : %s\n",_mail_subject.c_str());
			LogI("test mail : %s\n\n",_test_mail.c_str());
			__i_dvc_ctrl.yield();

			if (_mail_domain.size() < DEFAULT_SENDING_DOMAIN_MAX_SIZE && _mail_server.size() < DEFAULT_MAIL_HOST_MAX_SIZE &&
				_mail_username.size() < DEFAULT_MAIL_USERNAME_MAX_SIZE && _mail_password.size() < DEFAULT_MAIL_PASSWORD_MAX_SIZE &&
				_mail_from.size() < DEFAULT_MAIL_FROM_MAX_SIZE && _mail_from_name.size() < DEFAULT_MAIL_FROM_NAME_MAX_SIZE &&
				_mail_to.size() < DEFAULT_MAIL_TO_MAX_SIZE && _mail_subject.size() < DEFAULT_MAIL_SUBJECT_MAX_SIZE)
			{

				_ClearObject(this->m_email_configs);

				strncpy(this->m_email_configs->sending_domain, _mail_domain.c_str(), _mail_domain.size());
				strncpy(this->m_email_configs->mail_host, _mail_server.c_str(), _mail_server.size());
				this->m_email_configs->mail_port = StringToUint16(_mail_port.c_str());
				strncpy(this->m_email_configs->mail_username, _mail_username.c_str(), _mail_username.size());
				strncpy(this->m_email_configs->mail_password, _mail_password.c_str(), _mail_password.size());
				strncpy(this->m_email_configs->mail_from, _mail_from.c_str(), _mail_from.size());
				strncpy(this->m_email_configs->mail_from_name, _mail_from_name.c_str(), _mail_from_name.size());
				strncpy(this->m_email_configs->mail_to, _mail_to.c_str(), _mail_to.size());
				strncpy(this->m_email_configs->mail_subject, _mail_subject.c_str(), _mail_subject.size());
				// this->m_email_configs->mail_frequency = (uint16_t)_mail_frequency.toInt();
				pdiutil::string test_flag = CHARPTR_WRAP("test");
				_is_test_mail = (bool)(_test_mail == test_flag);
				__i_dvc_ctrl.yield();

				this->m_web_resource->m_db_conn->set_email_config_table(this->m_email_configs);
				_is_error = false;
			}
			_is_posted = true;
		}

		BEGIN_SEND_IN_CHUNK(HTTP_RESP_OK, MIME_TYPE_TEXT_HTML, _page);
		this->build_email_config_html(_page, _is_error, _is_posted, _is_test_mail);
		END_SENDING_CHUNK();

		// this->m_web_resource->m_server->send(HTTP_RESP_OK, MIME_TYPE_TEXT_HTML, _page);
		pdiutil::safe_delete_array(_page);
		if (nullptr != this->m_email_configs) _ClearObject(this->m_email_configs);
		pdiutil::safe_delete(this->m_email_configs);

		if (_is_posted && !_is_error && _is_test_mail)
		{
			pdiutil::string _test_message_ro = CHARPTR_WRAP(TEST_EMAIL_MESSAGE);
			__email_service.sendMail(_test_message_ro.c_str());
			// __email_service.sendMail( RODT_ATTR("this is test mail") );
		}
	}
};

#endif
