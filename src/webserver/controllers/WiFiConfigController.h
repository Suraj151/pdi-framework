/************************** WiFi Config Controller ****************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 1st June 2019
******************************************************************************/

#ifndef _WEB_SERVER_WIFI_CONFIG_CONTROLLER_
#define _WEB_SERVER_WIFI_CONFIG_CONTROLLER_

#include "Controller.h"
#include <webserver/pages/WiFiConfigPage.h>
#ifdef ENABLE_WIFI_SERVICE
#include <service_provider/network/WiFiServiceProvider.h>
#endif

/**
 * WiFiConfigController class
 */
class WiFiConfigController : public Controller
{

protected:
  /**
   * @var	wifi_config_table*  m_wifi_configs
   */
  wifi_config_table *m_wifi_configs;

public:
  /**
   * WiFiConfigController constructor
   */
  WiFiConfigController() : Controller("wifi"), m_wifi_configs(nullptr)
  {
  }

  /**
   * WiFiConfigController destructor
   */
  ~WiFiConfigController()
  {
    if (nullptr != this->m_wifi_configs) _ClearObject(this->m_wifi_configs);
    pdiutil::safe_delete(this->m_wifi_configs);
  }

  /**
   * register wifi config controller
   *
   */
  void boot(void)
  {
    if (nullptr != this->m_route_handler)
    {
      this->m_route_handler->register_route(
          WEB_SERVER_WIFI_CONFIG_ROUTE, [&]()
          { this->handleWiFiConfigRoute(); },
          ROOT_AUTH_MIDDLEWARE);
    }
  }

  /**
   * the name, password and priority fields of station slot _slot: slot 0 keeps
   * the page's first names (sta_ssid, sta_pswd, sta_prio), the others carry the
   * slot's number (sta_ssid2, ...).
   */
  void station_field_name(char *_out, uint8_t _size, const char *_field, uint8_t _slot)
  {
    pdiutil::string _fmt = CHARPTR_WRAP("%s%s");
    char _number[4];
    memset(_number, 0, sizeof(_number));
    if (_slot > 0)
    {
      Int32ToString((int32_t)(_slot + 1), _number, sizeof(_number), 0);
    }
    __snprintf(_out, _size, _fmt.c_str(), _field, _number);
  }

  /**
   * appends the rows of station slot _slot: its name and password, and its
   * priority when _with_prio is set.
   */
  void concat_station_rows(char *_page, uint8_t _slot, bool _with_prio, bool _disabled)
  {
    char _label[28];
    char _name[16];
    char _value[4];
    pdiutil::string _label_fmt = CHARPTR_WRAP("WiFi %s %u:");
    pdiutil::string _ssid_field = CHARPTR_WRAP("sta_ssid");
    pdiutil::string _pswd_field = CHARPTR_WRAP("sta_pswd");
    pdiutil::string _prio_field = CHARPTR_WRAP("sta_prio");
    pdiutil::string _text = CHARPTR_WRAP(HTML_INPUT_TEXT_TAG_TYPE);
    pdiutil::string _what = CHARPTR_WRAP("Name");

    __snprintf(_label, sizeof(_label), _label_fmt.c_str(), _what.c_str(), (unsigned)(_slot + 1));
    station_field_name(_name, sizeof(_name), _ssid_field.c_str(), _slot);
    concat_tr_input_html_tags(_page, _label, _name, this->m_wifi_configs->stationSsid(_slot), WIFI_SSID_BUF_SIZE - 1, (char *)_text.c_str(), false, _disabled);

    _what = CHARPTR_WRAP("Password");
    __snprintf(_label, sizeof(_label), _label_fmt.c_str(), _what.c_str(), (unsigned)(_slot + 1));
    station_field_name(_name, sizeof(_name), _pswd_field.c_str(), _slot);
    concat_tr_input_html_tags(_page, _label, _name, (char *)"", WIFI_PASSWORD_BUF_SIZE - 1, (char *)_text.c_str(), false, _disabled);

    pdiutil::string _open_field = CHARPTR_WRAP(WIFI_PAGE_FIELD_STA_OPEN);
    pdiutil::string _checkbox = CHARPTR_WRAP(HTML_INPUT_CHECKBOX_TAG_TYPE);
    pdiutil::string _enable = CHARPTR_WRAP(WIFI_PAGE_CHECKED);
    _what = CHARPTR_WRAP("Open network");
    __snprintf(_label, sizeof(_label), _label_fmt.c_str(), _what.c_str(), (unsigned)(_slot + 1));
    station_field_name(_name, sizeof(_name), _open_field.c_str(), _slot);
    concat_tr_input_html_tags(_page, _label, _name, (char *)_enable.c_str(), HTML_INPUT_TAG_DEFAULT_MAXLENGTH, (char *)_checkbox.c_str(),
                              this->m_wifi_configs->hasStation(_slot) && 0 == this->m_wifi_configs->stationPassword(_slot)[0], _disabled);

    if (_with_prio)
    {
      memset(_value, 0, sizeof(_value));
      if (this->m_wifi_configs->hasStation(_slot))
      {
        Int32ToString((int32_t)this->m_wifi_configs->stationPrio(_slot), _value, sizeof(_value), 0);
      }
      _what = CHARPTR_WRAP("Priority");
      __snprintf(_label, sizeof(_label), _label_fmt.c_str(), _what.c_str(), (unsigned)(_slot + 1));
      station_field_name(_name, sizeof(_name), _prio_field.c_str(), _slot);
      concat_tr_input_html_tags(_page, _label, _name, _value, 2, (char *)_text.c_str(), false, _disabled);
    }
  }

  /**
   * takes the station rows the page posted into the record: a row not posted is
   * left as it is, an emptied name drops that station, an empty password keeps
   * the one saved for the same name unless open network is ticked, and the
   * priorities are numbered again in order afterwards. Nothing changes and false
   * comes back when any row does not fit or no station would be left.
   */
  bool take_station_rows(void)
  {
    pdiutil::string _ssid_field = CHARPTR_WRAP("sta_ssid");
    pdiutil::string _pswd_field = CHARPTR_WRAP("sta_pswd");
    pdiutil::string _prio_field = CHARPTR_WRAP("sta_prio");
    pdiutil::string _open_field = CHARPTR_WRAP(WIFI_PAGE_FIELD_STA_OPEN);
    pdiutil::string _enable = CHARPTR_WRAP(WIFI_PAGE_CHECKED);
    char _name[16];
    uint8_t _left = 0;

    for (uint8_t _pass = 0; _pass < 2; _pass++)
    {
      if (1 == _pass && 0 == _left)
      {
        return false;
      }
      for (uint8_t _slot = 0; _slot < WIFI_STA_MAX; _slot++)
      {
        station_field_name(_name, sizeof(_name), _ssid_field.c_str(), _slot);
        if (!this->m_web_resource->m_server->hasArg(_name))
        {
          _left += (0 == _pass && this->m_wifi_configs->hasStation(_slot)) ? 1 : 0;
          continue;
        }
        pdiutil::string _ssid = this->m_web_resource->m_server->arg(_name);
        station_field_name(_name, sizeof(_name), _pswd_field.c_str(), _slot);
        pdiutil::string _pswd = this->m_web_resource->m_server->arg(_name);
        station_field_name(_name, sizeof(_name), _prio_field.c_str(), _slot);
        pdiutil::string _prio = this->m_web_resource->m_server->arg(_name);

        uint32_t _rank = 0;
        bool _has_prio = _prio.size() > 0;
        bool _fits = _ssid.size() < WIFI_SSID_BUF_SIZE && _pswd.size() < WIFI_PASSWORD_BUF_SIZE &&
                     (_ssid.size() > MIN_ACCEPTED_ARG_SIZE || 0 == _ssid.size()) &&
                     (!_has_prio || (ParseUint32(_prio.c_str(), (uint16_t)_prio.size(), _rank) && _rank >= 1 && _rank <= WIFI_STA_MAX));

        if (0 == _pass)
        {
          if (!_fits)
          {
            return false;
          }
          _left += (0 != _ssid.size()) ? 1 : 0;
          continue;
        }

        if (0 == _ssid.size())
        {
          this->m_wifi_configs->putStation(_slot, "", 0, nullptr, 0, 0);
          continue;
        }
        uint8_t _place = _has_prio ? (uint8_t)_rank : (this->m_wifi_configs->hasStation(_slot) ? this->m_wifi_configs->stationPrio(_slot) : 0);
        station_field_name(_name, sizeof(_name), _open_field.c_str(), _slot);
        bool _open = 0 == _pswd.size() && this->m_web_resource->m_server->arg(_name) == _enable;
        bool _same = this->m_wifi_configs->hasStation(_slot) &&
                     _ssid.size() == strlen(this->m_wifi_configs->stationSsid(_slot)) &&
                     0 == strncmp(_ssid.c_str(), this->m_wifi_configs->stationSsid(_slot), _ssid.size());
        if (!_open && 0 == _pswd.size() && _same)
        {
          this->m_wifi_configs->stationPrio(_slot) = _place;
          continue;
        }
        this->m_wifi_configs->putStation(_slot, _ssid.c_str(), (uint16_t)_ssid.size(), _pswd.c_str(), (uint16_t)_pswd.size(), _place);
      }
    }
    this->m_wifi_configs->normalizeStations();
    return true;
  }

  /**
   * build wifi config html.
   *
   * @param	char*	_page
   * @param	bool|false	_is_error
   * @param	bool|false	_enable_flash
   * @param	int|PAGE_HTML_MAX_SIZE	_max_size
   */
  void build_wifi_config_html(char *_page, bool _is_error = false, bool _enable_flash = false, int _max_size = PAGE_HTML_MAX_SIZE)
  {

    // memset(_page, 0, _max_size);
    char _ip_address[20];
    concat_header_html( _page );
    strcat_ro(_page, WEB_SERVER_WIFI_CONFIG_PAGE_TOP);
    CONTINUE_SEND_IN_CHUNK(_page);

#ifdef ALLOW_WIFI_CONFIG_MODIFICATION

    concat_tr_input_html_tags(_page, RODT_ATTR("WiFi Station:"), RODT_ATTR("sta_en"), WIFI_PAGE_CHECKED, HTML_INPUT_TAG_DEFAULT_MAXLENGTH, HTML_INPUT_CHECKBOX_TAG_TYPE, this->m_wifi_configs->sta_enable);
    for (uint8_t _slot = 0; _slot < WIFI_STA_MAX; _slot++)
    {
      this->concat_station_rows(_page, _slot, true, false);
      CONTINUE_SEND_IN_CHUNK(_page);
    }

    __int_ip_to_str(_ip_address, this->m_wifi_configs->sta_local_ip, 20);
    concat_tr_input_html_tags(_page, RODT_ATTR("WiFi Local Ip:"), RODT_ATTR("sta_lip"), _ip_address);
    __int_ip_to_str(_ip_address, this->m_wifi_configs->sta_gateway, 20);
    concat_tr_input_html_tags(_page, RODT_ATTR("WiFi Gateway:"), RODT_ATTR("sta_gip"), _ip_address);
    __int_ip_to_str(_ip_address, this->m_wifi_configs->sta_subnet, 20);
    concat_tr_input_html_tags(_page, RODT_ATTR("WiFi Subnet:"), RODT_ATTR("sta_sip"), _ip_address);
    CONTINUE_SEND_IN_CHUNK(_page);

    concat_tr_input_html_tags(_page, RODT_ATTR("Access Point:"), RODT_ATTR("ap_en"), WIFI_PAGE_CHECKED, HTML_INPUT_TAG_DEFAULT_MAXLENGTH, HTML_INPUT_CHECKBOX_TAG_TYPE, this->m_wifi_configs->ap_enable);
    concat_tr_input_html_tags(_page, RODT_ATTR("Access Name:"), RODT_ATTR("ap_ssid"), this->m_wifi_configs->ap_ssid, WIFI_SSID_BUF_SIZE - 1);
    concat_tr_input_html_tags(_page, RODT_ATTR("Access Password:"), RODT_ATTR("ap_pswd"), (char *)"", WIFI_PASSWORD_BUF_SIZE - 1);

    __int_ip_to_str(_ip_address, this->m_wifi_configs->ap_local_ip, 20);
    concat_tr_input_html_tags(_page, RODT_ATTR("Access Local Ip:"), RODT_ATTR("ap_lip"), _ip_address);
    __int_ip_to_str(_ip_address, this->m_wifi_configs->ap_gateway, 20);
    concat_tr_input_html_tags(_page, RODT_ATTR("Access Gateway:"), RODT_ATTR("ap_gip"), _ip_address);
    __int_ip_to_str(_ip_address, this->m_wifi_configs->ap_subnet, 20);
    concat_tr_input_html_tags(_page, RODT_ATTR("Access Subnet:"), RODT_ATTR("ap_sip"), _ip_address);

    concat_csrf_input_html_tag( _page );
    strcat_ro(_page, WEB_SERVER_WIFI_CONFIG_PAGE_BOTTOM);
    CONTINUE_SEND_IN_CHUNK(_page);
#else

#ifdef ALLOW_WIFI_SSID_PASSKEY_CONFIG_MODIFICATION_ONLY
    bool _stations_disabled = false;
#else
    bool _stations_disabled = true;
#endif
    for (uint8_t _slot = 0; _slot < WIFI_STA_MAX; _slot++)
    {
      this->concat_station_rows(_page, _slot, false, _stations_disabled);
      CONTINUE_SEND_IN_CHUNK(_page);
    }

    __int_ip_to_str(_ip_address, this->m_wifi_configs->sta_local_ip, 20);
    concat_tr_input_html_tags(_page, RODT_ATTR("WiFi Local Ip:"), RODT_ATTR("sta_lip"), _ip_address, HTML_INPUT_TAG_DEFAULT_MAXLENGTH, HTML_INPUT_TEXT_TAG_TYPE, false, true);
    __int_ip_to_str(_ip_address, this->m_wifi_configs->sta_gateway, 20);
    concat_tr_input_html_tags(_page, RODT_ATTR("WiFi Gateway:"), RODT_ATTR("sta_gip"), _ip_address, HTML_INPUT_TAG_DEFAULT_MAXLENGTH, HTML_INPUT_TEXT_TAG_TYPE, false, true);
    __int_ip_to_str(_ip_address, this->m_wifi_configs->sta_subnet, 20);
    concat_tr_input_html_tags(_page, RODT_ATTR("WiFi Subnet:"), RODT_ATTR("sta_sip"), _ip_address, HTML_INPUT_TAG_DEFAULT_MAXLENGTH, HTML_INPUT_TEXT_TAG_TYPE, false, true);
    CONTINUE_SEND_IN_CHUNK(_page);

    concat_tr_input_html_tags(_page, RODT_ATTR("Access Name:"), RODT_ATTR("ap_ssid"), this->m_wifi_configs->ap_ssid, WIFI_SSID_BUF_SIZE - 1, HTML_INPUT_TEXT_TAG_TYPE, false, true);
    concat_tr_input_html_tags(_page, RODT_ATTR("Access Password:"), RODT_ATTR("ap_pswd"), (char *)"", WIFI_PASSWORD_BUF_SIZE - 1, HTML_INPUT_TEXT_TAG_TYPE, false, true);

    __int_ip_to_str(_ip_address, this->m_wifi_configs->ap_local_ip, 20);
    concat_tr_input_html_tags(_page, RODT_ATTR("Access Local Ip:"), RODT_ATTR("ap_lip"), _ip_address, HTML_INPUT_TAG_DEFAULT_MAXLENGTH, HTML_INPUT_TEXT_TAG_TYPE, false, true);
    __int_ip_to_str(_ip_address, this->m_wifi_configs->ap_gateway, 20);
    concat_tr_input_html_tags(_page, RODT_ATTR("Access Gateway:"), RODT_ATTR("ap_gip"), _ip_address, HTML_INPUT_TAG_DEFAULT_MAXLENGTH, HTML_INPUT_TEXT_TAG_TYPE, false, true);
    __int_ip_to_str(_ip_address, this->m_wifi_configs->ap_subnet, 20);
    concat_tr_input_html_tags(_page, RODT_ATTR("Access Subnet:"), RODT_ATTR("ap_sip"), _ip_address, HTML_INPUT_TAG_DEFAULT_MAXLENGTH, HTML_INPUT_TEXT_TAG_TYPE, false, true);

#ifdef ALLOW_WIFI_SSID_PASSKEY_CONFIG_MODIFICATION_ONLY

    concat_csrf_input_html_tag( _page );
    strcat_ro(_page, WEB_SERVER_WIFI_CONFIG_PAGE_BOTTOM);
    CONTINUE_SEND_IN_CHUNK(_page);

#endif

#endif

    if (_enable_flash && _is_error)
    {
      char _limits[100];
      memset(_limits, 0, sizeof(_limits));
#ifdef ALLOW_WIFI_CONFIG_MODIFICATION
      pdiutil::string _limits_fmt = CHARPTR_WRAP("Not saved: a name takes %d to %d characters, a password up to %d and an address up to %d.");
      __snprintf(_limits, sizeof(_limits), _limits_fmt.c_str(), (int)(MIN_ACCEPTED_ARG_SIZE + 1), (int)(WIFI_SSID_BUF_SIZE - 1),
                 (int)(WIFI_PASSWORD_BUF_SIZE - 1), (int)(WIFI_CONFIGS_IP_BUF_SIZE - 1));
#else
      pdiutil::string _limits_fmt = CHARPTR_WRAP("Not saved: a name takes up to %d characters, a password up to %d.");
      __snprintf(_limits, sizeof(_limits), _limits_fmt.c_str(), (int)(WIFI_SSID_BUF_SIZE - 1), (int)(WIFI_PASSWORD_BUF_SIZE - 1));
#endif
      concat_flash_message_div(_page, _limits, ALERT_DANGER);
    }
    else if (_enable_flash)
    {
      concat_flash_message_div(_page, RODT_ATTR("Config saved Successfully..applying new configs."), ALERT_SUCCESS);
    }
    strcat_ro(_page, WEB_SERVER_FOOTER_HTML);
    CONTINUE_SEND_IN_CHUNK(_page);
  }

  /**
   * build and send wifi config page.
   * when posted, get wifi configs from client and set them in database.
   */
  void handleWiFiConfigRoute(void)
  {

    LogI("Handling WiFi Config route\n");

    if (nullptr == this->m_web_resource ||
        nullptr == this->m_web_resource->m_db_conn ||
        nullptr == this->m_web_resource->m_server ||
        nullptr == this->m_route_handler)
    {
      return;
    }

    this->m_wifi_configs = pdiutil::safe_new<wifi_config_table>();
    char *_page = (nullptr != this->m_wifi_configs) ? pdiutil::safe_new_array<char>(PAGE_HTML_MAX_SIZE) : nullptr;
    if (nullptr == _page)
    {
      if (nullptr != this->m_wifi_configs) _ClearObject(this->m_wifi_configs);
      pdiutil::safe_delete(this->m_wifi_configs);
      return;
    }
    this->m_web_resource->m_db_conn->get_wifi_config_table(this->m_wifi_configs);

    bool _is_posted = false;
    bool _is_error = true;

#if defined(ALLOW_WIFI_CONFIG_MODIFICATION) || defined(ALLOW_WIFI_SSID_PASSKEY_CONFIG_MODIFICATION_ONLY)
    if (this->m_web_resource->m_server->isPostRequest() && this->m_web_resource->m_server->hasArg(CHARPTR_WRAP("sta_ssid")) && this->m_web_resource->m_server->hasArg(CHARPTR_WRAP("sta_pswd")))
    {

      pdiutil::string _sta_lip = this->m_web_resource->m_server->arg(CHARPTR_WRAP("sta_lip"));
      pdiutil::string _sta_gip = this->m_web_resource->m_server->arg(CHARPTR_WRAP("sta_gip"));
      pdiutil::string _sta_sip = this->m_web_resource->m_server->arg(CHARPTR_WRAP("sta_sip"));

      pdiutil::string _ap_ssid = this->m_web_resource->m_server->arg(CHARPTR_WRAP("ap_ssid"));
      pdiutil::string _ap_pswd = this->m_web_resource->m_server->arg(CHARPTR_WRAP("ap_pswd"));
      pdiutil::string _ap_lip = this->m_web_resource->m_server->arg(CHARPTR_WRAP("ap_lip"));
      pdiutil::string _ap_gip = this->m_web_resource->m_server->arg(CHARPTR_WRAP("ap_gip"));
      pdiutil::string _ap_sip = this->m_web_resource->m_server->arg(CHARPTR_WRAP("ap_sip"));
      pdiutil::string _sta_en = this->m_web_resource->m_server->arg(CHARPTR_WRAP("sta_en"));
      pdiutil::string _ap_en = this->m_web_resource->m_server->arg(CHARPTR_WRAP("ap_en"));
      __i_dvc_ctrl.yield();

      LogI("\nSubmitted info :\n");
      LogI("sta local ip : %s\n", _sta_lip.c_str());
      LogI("sta gateway : %s\n", _sta_gip.c_str());
      LogI("sta subnet : %s\n", _sta_sip.c_str());
      LogI("ap ssid : %s\n", _ap_ssid.c_str());
      LogI("ap local ip : %s\n", _ap_lip.c_str());
      LogI("ap gateway : %s\n", _ap_gip.c_str());
      LogI("ap subnet : %s\n\n", _ap_sip.c_str());
      __i_dvc_ctrl.yield();

      const uint8_t _ip_max = WIFI_CONFIGS_IP_BUF_SIZE;

      wifi_station_t _kept[WIFI_STA_MAX];
      for (uint8_t _slot = 0; _slot < WIFI_STA_MAX; _slot++)
      {
        memcpy(_kept[_slot].ssid, this->m_wifi_configs->stationSsid(_slot), WIFI_SSID_BUF_SIZE);
        memcpy(_kept[_slot].password, this->m_wifi_configs->stationPassword(_slot), WIFI_PASSWORD_BUF_SIZE);
        _kept[_slot].prio = this->m_wifi_configs->stationPrio(_slot);
      }

      if (this->take_station_rows()

#ifdef ALLOW_WIFI_CONFIG_MODIFICATION
          && _ap_ssid.size() < WIFI_SSID_BUF_SIZE && _ap_pswd.size() < WIFI_PASSWORD_BUF_SIZE &&
          _ap_ssid.size() > MIN_ACCEPTED_ARG_SIZE &&
          _sta_lip.size() < _ip_max && _sta_gip.size() < _ip_max && _sta_sip.size() < _ip_max &&
          _ap_lip.size() < _ip_max && _ap_gip.size() < _ip_max && _ap_sip.size() < _ip_max
#endif

      )
      {

        char _ip_address[_ip_max];
        memset(_ip_address, 0, _ip_max);

#ifdef ALLOW_WIFI_CONFIG_MODIFICATION

        __copy_to_buffer(_ip_address, _ip_max, _sta_lip.c_str(), _sta_lip.size());
        __str_ip_to_int(_ip_address, this->m_wifi_configs->sta_local_ip, _ip_max);
        __copy_to_buffer(_ip_address, _ip_max, _sta_gip.c_str(), _sta_gip.size());
        __str_ip_to_int(_ip_address, this->m_wifi_configs->sta_gateway, _ip_max);
        __copy_to_buffer(_ip_address, _ip_max, _sta_sip.c_str(), _sta_sip.size());
        __str_ip_to_int(_ip_address, this->m_wifi_configs->sta_subnet, _ip_max);

        __copy_to_buffer(this->m_wifi_configs->ap_ssid, WIFI_SSID_BUF_SIZE, _ap_ssid.c_str(), _ap_ssid.size());
        if (0 != _ap_pswd.size())
        {
          __copy_to_buffer(this->m_wifi_configs->ap_password, WIFI_PASSWORD_BUF_SIZE, _ap_pswd.c_str(), _ap_pswd.size());
        }
        __copy_to_buffer(_ip_address, _ip_max, _ap_lip.c_str(), _ap_lip.size());
        __str_ip_to_int(_ip_address, this->m_wifi_configs->ap_local_ip, _ip_max);
        __copy_to_buffer(_ip_address, _ip_max, _ap_gip.c_str(), _ap_gip.size());
        __str_ip_to_int(_ip_address, this->m_wifi_configs->ap_gateway, _ip_max);
        __copy_to_buffer(_ip_address, _ip_max, _ap_sip.c_str(), _ap_sip.size());
        __str_ip_to_int(_ip_address, this->m_wifi_configs->ap_subnet, _ip_max);

        pdiutil::string _enable_flag = CHARPTR_WRAP(WIFI_PAGE_CHECKED);
        this->m_wifi_configs->sta_enable = (_sta_en == _enable_flag);
        this->m_wifi_configs->ap_enable = (_ap_en == _enable_flag);

#endif

        __i_dvc_ctrl.yield();
        this->m_web_resource->m_db_conn->set_wifi_config_table(this->m_wifi_configs);
        // this->set_wifi_config_table( &this->wifi_configs );
        _is_error = false;
      }
      else
      {
        for (uint8_t _slot = 0; _slot < WIFI_STA_MAX; _slot++)
        {
          this->m_wifi_configs->putStation(_slot, _kept[_slot].ssid, (uint16_t)strlen(_kept[_slot].ssid),
                                        _kept[_slot].password, (uint16_t)strlen(_kept[_slot].password), _kept[_slot].prio);
        }
      }
      _is_posted = true;
    }
#endif

    if (_is_posted && !_is_error){
      this->m_route_handler->send_inactive_session_headers();
    }

    BEGIN_SEND_IN_CHUNK(HTTP_RESP_OK, MIME_TYPE_TEXT_HTML, _page);
    this->build_wifi_config_html(_page, _is_error, _is_posted);
    END_SENDING_CHUNK();

    // this->m_web_resource->m_server->send(HTTP_RESP_OK, MIME_TYPE_TEXT_HTML, _page);
    pdiutil::safe_delete_array(_page);
    if (nullptr != this->m_wifi_configs) _ClearObject(this->m_wifi_configs);
    pdiutil::safe_delete(this->m_wifi_configs);
    if (_is_posted && !_is_error)
    {
      __i_dvc_ctrl.wait(100);
      __wifi_service.restartService(&__i_wifi);
    }
  }
};

#endif
