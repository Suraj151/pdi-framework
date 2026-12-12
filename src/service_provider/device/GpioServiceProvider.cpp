/****************************** Gpio service **********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 1st June 2019
******************************************************************************/
#include <config/Config.h>

#if defined(ENABLE_GPIO_SERVICE)


#include "GpioServiceProvider.h"

#ifdef ENABLE_DEVICE_IOT
#include <service_provider/iot/DeviceIotServiceProvider.h>
#endif


#ifndef ENABLE_GPIO_BASIC_ONLY
__gpio_event_track_t __gpio_event_track = {
  {false}, {0}, -1, 0, {0}
};
#endif

/**
 * GpioServiceProvider constructor.
 */
GpioServiceProvider::GpioServiceProvider():
  m_gpio_http_request_cb_id(0),
  m_update_gpio_table_from_copy(true),
  m_pending_event_post(-1),
  #ifdef ENABLE_HTTP_CLIENT
  m_http_client(Http_Client::GetStaticInstance()),
  #endif
  ServiceProvider(SERVICE_GPIO, RODT_ATTR("GPIO"))
{
  for (size_t i = 0; i < MAX_DIGITAL_GPIO_PINS; i++) {
    this->m_digital_blinker[i] = nullptr;
  }
}

/**
 * GpioServiceProvider destructor
 */
GpioServiceProvider::~GpioServiceProvider(){

#ifdef ENABLE_HTTP_CLIENT
  this->m_http_client = nullptr;
#endif

  for (size_t i = 0; i < MAX_DIGITAL_GPIO_PINS; i++) {
    if( nullptr != this->m_digital_blinker[i] ){
      __i_dvc_ctrl.releaseGpioBlinkerInstance(this->m_digital_blinker[i]);
      this->m_digital_blinker[i] = nullptr;
    }
  }
}

/**
 * Forget the http post task id and ask for the pin table to be reloaded, the
 * way a service that has never run yet asks for it.
 */
void GpioServiceProvider::resetServiceState(){

  this->m_gpio_http_request_cb_id = 0;
  this->m_update_gpio_table_from_copy = true;
  this->m_pending_event_post = -1;
}

/**
 * Init gpio services if enabled
 */
pdi_err_t GpioServiceProvider::initService(void *arg){

#ifdef ENABLE_HTTP_CLIENT
  iClientInterface* _client = static_cast<iClientInterface*>(arg);

  if( nullptr == _client ){
#ifdef ENABLE_TLS_SERVICE
    _client = __i_instance.getSharedTlsClientInstance();
#else
    _client = __i_instance.getSharedTcpClientInstance();
#endif
  }

  if( nullptr == _client ){
    return PDI_ERR_FAILURE;
  }

  if( nullptr != this->m_http_client ){
    this->m_http_client->SetClient(_client);
  }
#endif

  this->handleGpioModes();
  __database_service.get_gpio_config_table(&this->m_gpio_config_copy);

  this->serviceSetInterval( [&]() { this->handleGpioOperations(); }, GPIO_OPERATION_DURATION, __i_dvc_ctrl.millis_now() );
  this->serviceSetInterval( [&]() { this->enable_update_gpio_table_from_copy(); }, GPIO_TABLE_UPDATE_DURATION, __i_dvc_ctrl.millis_now() );

  iTerminalInterface *line = serviceBootLine();
  if( nullptr != line ){
    uint8_t configured = 0;
    for( uint8_t i = 0; i < MAX_GPIO_PINS; i++ ){
      if( OFF != this->m_gpio_config_copy.gpio_mode[i] ) configured++;
    }
    line->write((uint32_t)configured);
    line->write_ro(RODT_ATTR(" of "));
    line->write((uint32_t)MAX_GPIO_PINS);
    line->writeln_ro(RODT_ATTR(" pins configured"));
  }

  return ServiceProvider::initService(arg);
}

#ifdef ENABLE_HTTP_CLIENT
/**
 * post gpio data to server specified in gpio configs, without waiting for the
 * reply. The reply decides the success kept for the event at _evtidx, if any
 *
 * @param   bool    isEventPost   an event alert rather than the periodic data post
 * @param   int8_t  _evtidx       event whose success the reply decides, -1 for none
 * @return  bool    whether the post was started
 */
bool GpioServiceProvider::handleGpioHttpRequest( bool isEventPost, int8_t _evtidx ){

  bool status = false;

  pdiutil::string posturl = this->m_gpio_config_copy.gpio_host;

  if( isEventPost ){
    posturl += CHARPTR_WRAP(GPIO_EVENT_POST_HTTP_URL);
  }else{
    posturl += CHARPTR_WRAP(GPIO_DATA_POST_HTTP_URL);
  }

  LogI("Handling GPIO Http Request\n");

  if( posturl.size() > 5 &&
    ( isEventPost ? true : ( this->m_gpio_config_copy.gpio_post_frequency > 0 ) ) &&
    nullptr != this->m_http_client
  ){

    pdiutil::string mac_placeholder = CHARPTR_WRAP("[mac]");
    pdiutil::string::size_type mac_index = posturl.find(mac_placeholder.c_str());
    if( pdiutil::string::npos != mac_index )
    {
      posturl.replace( mac_index, 5, __i_dvc_ctrl.getDeviceMac().c_str() );
    }

    pdiutil::string duid_placeholder = CHARPTR_WRAP("[duid]");
    pdiutil::string::size_type duid_index = posturl.find(duid_placeholder.c_str());
    if( pdiutil::string::npos != duid_index )
    {
#ifdef ENABLE_DEVICE_IOT
      posturl.replace( duid_index, 6, __device_iot_service.getDeviceId() );
#else
      posturl.replace( duid_index, 6, "" );
#endif
    }

    pdiutil::string *_payload = this->m_http_client->Begin() ? pdiutil::safe_new<pdiutil::string>() : nullptr;

    if( nullptr != _payload ){

      this->appendGpioJsonPayload( *_payload, isEventPost );

      pdiutil::string user_agent = CHARPTR_WRAP("pdistack");
      pdiutil::string content_type_json = CHARPTR_WRAP("application/json");

      #ifdef ENABLE_DEVICE_IOT
      this->m_http_client->SetUserAgent(user_agent.c_str());
      __device_iot_service.setDeviceAuthorization(this->m_http_client);
      #else
      pdiutil::string auth_user = CHARPTR_WRAP("gpio");
      this->m_http_client->SetUserAgent(user_agent.c_str());
      this->m_http_client->SetBasicAuthorization(auth_user.c_str(), __i_dvc_ctrl.getDeviceMac().c_str());
      #endif

      pdiutil::string content_type_key = CHARPTR_WRAP(HTTP_HEADER_KEY_CONTENT_TYPE);
      this->m_http_client->AddReqHeader(content_type_key.c_str(), content_type_json.c_str());
      this->m_http_client->SetTimeout(2*MILLISECOND_DURATION_1000);

      LogI("posting data : %s\n", _payload->c_str());

      status = ( 0 <= this->m_http_client->PostAsync( posturl.c_str(), _payload->c_str(), [_evtidx](void *arg){
        Http_Client *client = reinterpret_cast<Http_Client*>(arg);
        if( _evtidx >= 0 && _evtidx < MAX_GPIO_EVENTS ){
          __gpio_event_track.is_last_event_succeed[_evtidx] = ( HTTP_RESP_OK == client->GetRespStatusCode() );
        }
        client->End(true);
      }) );
      pdiutil::safe_delete(_payload);
    }
  }else{
    LogI("GPIO Http Request not initializing or failed or Not Configured Correctly\n");
  }

  return status;
}
#endif

/**
 * append gpio payload to string arg
 *
 * @param pdiutil::string& _payload
 */
void GpioServiceProvider::appendGpioJsonPayload( pdiutil::string &_payload, bool isEventPost, pdiutil::vector<pdiutil::string> *allowedlist ){

  _payload += "{";

  if( __i_dvc_ctrl.getDeviceMac().size() ){

    _payload += "\"";
    _payload += CHARPTR_WRAP(GPIO_PAYLOAD_MAC_KEY);
    _payload += CHARPTR_WRAP("\":\"");
    _payload += __i_dvc_ctrl.getDeviceMac().c_str();
    _payload += CHARPTR_WRAP("\",");
  }

#ifdef ENABLE_DEVICE_IOT

  const char* _duid = __device_iot_service.getDeviceId();
  if( _duid && _duid[0] != '\0' ){

    _payload += "\"";
    _payload += CHARPTR_WRAP(GPIO_PAYLOAD_DUID_KEY);
    _payload += CHARPTR_WRAP("\":\"");
    __append_json_escaped(_payload, _duid);
    _payload += CHARPTR_WRAP("\",");
  }
#endif

#ifndef ENABLE_GPIO_BASIC_ONLY
  if( isEventPost ){

    _payload += "\"";
    _payload += CHARPTR_WRAP(GPIO_EVENT_PIN_KEY);
    _payload += CHARPTR_WRAP("\":\"");

    if( __gpio_event_track.event_gpio_pin < MAX_DIGITAL_GPIO_PINS ){
      _payload += "D";
      _payload += pdiutil::to_string(__gpio_event_track.event_gpio_pin);
    }else{
      _payload += "A";
      _payload += pdiutil::to_string(__gpio_event_track.event_gpio_pin - MAX_DIGITAL_GPIO_PINS);
    }

    _payload += CHARPTR_WRAP("\",");
  }
#endif

  _payload += "\"";
  _payload += CHARPTR_WRAP(GPIO_PAYLOAD_DATA_KEY);
  _payload += CHARPTR_WRAP("\":{");

  bool _remove_comma = false;
  for (uint8_t _pin = 0; _pin < MAX_DIGITAL_GPIO_PINS; _pin++) {

    if( !__i_dvc_ctrl.isExceptionalGpio(_pin) && this->isAllowedGpioPin(_pin, allowedlist) ){

      _payload += "\"D";
      _payload += pdiutil::to_string(_pin);
      _payload += CHARPTR_WRAP("\":{\"");
      _payload += CHARPTR_WRAP(GPIO_PAYLOAD_MODE_KEY);
      _payload += CHARPTR_WRAP("\":");
      _payload += pdiutil::to_string(this->m_gpio_config_copy.gpio_mode[_pin]);
      _payload += CHARPTR_WRAP(",\"");
      _payload += CHARPTR_WRAP(GPIO_PAYLOAD_VALUE_KEY);
      _payload += CHARPTR_WRAP("\":");
      _payload += pdiutil::to_string(this->m_gpio_config_copy.gpio_readings[_pin]);
      _payload += CHARPTR_WRAP("},");

      _remove_comma = true;
    }
  }

  for (uint8_t _pin = 0; _pin < MAX_ANALOG_GPIO_PINS; _pin++) {

    if( !__i_dvc_ctrl.isExceptionalGpio(MAX_DIGITAL_GPIO_PINS+_pin) && this->isAllowedGpioPin(MAX_DIGITAL_GPIO_PINS+_pin, allowedlist) ){

      _payload += "\"A";
      _payload += pdiutil::to_string(_pin);
      _payload += CHARPTR_WRAP("\":{\"");
      _payload += CHARPTR_WRAP(GPIO_PAYLOAD_MODE_KEY);
      _payload += CHARPTR_WRAP("\":");
      _payload += pdiutil::to_string(this->m_gpio_config_copy.gpio_mode[MAX_DIGITAL_GPIO_PINS+_pin]);
      _payload += CHARPTR_WRAP(",\"");
      _payload += CHARPTR_WRAP(GPIO_PAYLOAD_VALUE_KEY);
      _payload += CHARPTR_WRAP("\":");
      _payload += pdiutil::to_string(this->m_gpio_config_copy.gpio_readings[MAX_DIGITAL_GPIO_PINS+_pin]);
      _payload += CHARPTR_WRAP("},");

      _remove_comma = true;
    }
  }

  if( _remove_comma ){
    _payload.pop_back(); // remove last comma
  }

  _payload += CHARPTR_WRAP("}}");
}

/**
 * apply json payload to gpio operations
 *
 * @param char* _payload
 */
void GpioServiceProvider::applyGpioJsonPayload( char* _payload, uint16_t _payload_length, pdiutil::vector<pdiutil::string> *allowedlist ){

  LogI("Applying GPIO from Json Payload : %s\n", _payload);

  pdiutil::string data_key = CHARPTR_WRAP(GPIO_PAYLOAD_DATA_KEY);
  pdiutil::string mode_key = CHARPTR_WRAP(GPIO_PAYLOAD_MODE_KEY);
  pdiutil::string value_key = CHARPTR_WRAP(GPIO_PAYLOAD_VALUE_KEY);

  if(
    0 <= __strstr( _payload, (char*)data_key.c_str(), _payload_length - strlen(data_key.c_str()) ) &&
    0 <= __strstr( _payload, (char*)mode_key.c_str(), _payload_length - strlen(mode_key.c_str()) ) &&
    0 <= __strstr( _payload, (char*)value_key.c_str(), _payload_length - strlen(value_key.c_str()) )
  ){

    int _pin_data_max_len = 30, _pin_values_max_len = 6;
    char _pin_label_uppercase[_pin_values_max_len]; //memset( _pin_label, 0, _pin_values_max_len); _pin_label[0] = 'D';
    char _pin_label_lowercase[_pin_values_max_len];
    char _pin_data[_pin_data_max_len], _pin_mode[_pin_values_max_len], _pin_value[_pin_values_max_len];
    // Decode the pin mode and value
    for (uint8_t _pin = 0; _pin < (MAX_GPIO_PINS); _pin++) {

      uint8_t _pin_label_n = _pin;

      memset( _pin_label_uppercase, 0, _pin_values_max_len);
      memset( _pin_label_lowercase, 0, _pin_values_max_len);
      if( _pin < MAX_DIGITAL_GPIO_PINS ){

        __appendUintToBuff(_pin_label_uppercase, "D%d", _pin_label_n, _pin_values_max_len-1);
        __appendUintToBuff(_pin_label_lowercase, "d%d", _pin_label_n, _pin_values_max_len-1);
      }else{
        _pin_label_n = _pin - MAX_DIGITAL_GPIO_PINS;

        __appendUintToBuff(_pin_label_uppercase, "A%d", _pin_label_n, _pin_values_max_len-1);
        __appendUintToBuff(_pin_label_lowercase, "a%d", _pin_label_n, _pin_values_max_len-1);
      }

      memset( _pin_data, 0, _pin_data_max_len);
      memset( _pin_mode, 0, _pin_values_max_len); 
      memset( _pin_value, 0, _pin_values_max_len);
      if( !__i_dvc_ctrl.isExceptionalGpio(_pin) && (__get_from_json( _payload, _pin_label_uppercase, _pin_data, _pin_data_max_len ) || __get_from_json( _payload, _pin_label_lowercase, _pin_data, _pin_data_max_len )) ){

        if( allowedlist != nullptr ){

          bool _is_allowed = false;

          for( size_t i=0; i < allowedlist->size(); i++ ){

            if( __are_str_equals( allowedlist->at(i).c_str(), _pin_label_uppercase, strlen( _pin_label_uppercase ) ) ||
                __are_str_equals( allowedlist->at(i).c_str(), _pin_label_lowercase, strlen( _pin_label_lowercase ) ) ){

              _is_allowed = true;
              break;
            }
          }

          if( !_is_allowed ){

            continue;
          }
        }

        if( __get_from_json( _pin_data, mode_key.c_str(), _pin_mode, _pin_values_max_len ) ){

          if( __get_from_json( _pin_data, value_key.c_str(), _pin_value, _pin_values_max_len ) ){

            LogI("Applying to : %s, mode : %s, value : %s\n", _pin_label_uppercase, _pin_mode, _pin_value);

            uint8_t _mode_before = this->m_gpio_config_copy.gpio_mode[_pin];
            bool _taken = true;

            if( !__are_arrays_equal(_pin_mode, NOT_APPLICABLE, 2) ){

              _taken = this->setGpioModeIfValid( _pin, StringToUint16( _pin_mode, _pin_values_max_len ) );
            }

            if( _taken && !__are_arrays_equal(_pin_value, NOT_APPLICABLE, 2) ){

              _taken = this->setGpioValueIfValid( _pin, StringToUint16( _pin_value, _pin_values_max_len ) );
            }

            if( _taken ){

              this->m_update_gpio_table_from_copy = true;
            }else{

              this->m_gpio_config_copy.gpio_mode[_pin] = _mode_before;
            }
          }
        }
      }
    }

    if( this->m_update_gpio_table_from_copy ){

      for (uint8_t _pin = 0; _pin < MAX_GPIO_PINS; _pin++) {

        if( !__i_dvc_ctrl.isExceptionalGpio(_pin) ){
          __i_dvc_ctrl.gpioMode((GPIO_MODE)this->m_gpio_config_copy.gpio_mode[_pin], _pin);
        }
      }
    }
  }

}
#ifndef ENABLE_GPIO_BASIC_ONLY
/**
 * apply gpio event json payload to gpio operations
 *
 * @param char* _payload
 */
void GpioServiceProvider::applyGpioEventJsonPayload( char* _payload, uint16_t _payload_length, pdiutil::vector<pdiutil::string> *allowedlist ){

  LogI("Applying GPIO Events from Json Payload : %s\n", _payload);

  pdiutil::string comparator_key = CHARPTR_WRAP(GPIO_EVENT_COMPARATOR_KEY);
  pdiutil::string value_key = CHARPTR_WRAP(GPIO_PAYLOAD_VALUE_KEY);
  pdiutil::string data_key = CHARPTR_WRAP(GPIO_PAYLOAD_DATA_KEY);

  if(
    0 <= __strstr( _payload, (char*)comparator_key.c_str(), _payload_length - strlen(data_key.c_str()) ) &&
    0 <= __strstr( _payload, (char*)value_key.c_str(), _payload_length - strlen(value_key.c_str()) )
  ){

    int _iface_data_max_len = 150, _iface_keys_max_len = 6;
    char _iface_label_uppercase[_iface_keys_max_len]; //memset( _iface_label, 0, _iface_keys_max_len); _iface_label[0] = 'D';
    char _iface_label_lowercase[_iface_keys_max_len];
    char _iface_data[_iface_data_max_len], _iface_comparator[_iface_keys_max_len], _iface_value[_iface_keys_max_len];

    for (uint8_t _pin = 0; _pin < (MAX_DIGITAL_GPIO_PINS + MAX_ANALOG_GPIO_PINS); _pin++) {

      if( !__i_dvc_ctrl.isExceptionalGpio(_pin) && this->isAllowedGpioPin(_pin, allowedlist) ){

        memset( _iface_data, 0, _iface_data_max_len);
        memset( _iface_comparator, 0, _iface_keys_max_len); 
        memset( _iface_value, 0, _iface_keys_max_len);

        if( _pin < MAX_DIGITAL_GPIO_PINS ){
          __get_iface_key_informat("D", _pin, _iface_label_uppercase, _iface_label_lowercase, _iface_keys_max_len);
        }else{
          __get_iface_key_informat("A", _pin - MAX_DIGITAL_GPIO_PINS, _iface_label_uppercase, _iface_label_lowercase, _iface_keys_max_len);
        }        

        if( 
          __get_from_json( _payload, _iface_label_uppercase, _iface_data, _iface_data_max_len ) || 
          __get_from_json( _payload, _iface_label_lowercase, _iface_data, _iface_data_max_len ) 
        ){

          int _iface_data_index = 0;
          for(uint8_t _ifevnt = 0; _ifevnt < MAX_EVENTS_PER_GPIO; _ifevnt++) {

            // In array of events use index to point to next item in array
            
            int _iface_val_len = strlen(_iface_value);
            if( _iface_val_len > 0 ){

              int _found_idx = __strstr(_iface_data + _iface_data_index, _iface_value, strlen(_iface_data + _iface_data_index));

              // Unknown error, break if not found
              if( _found_idx < 0 ){

                _iface_data_index = 0;
                break;
              }else{

                _iface_data_index += _found_idx + _iface_val_len;
                // Break for out of bond index
                if( _iface_data_index >= strlen(_iface_data) ){
                  
                  _iface_data_index = 0;
                  break;
                }else{

                  // search last _iface_value object end by comma 
                  _found_idx = __strstr(_iface_data + _iface_data_index, ",", strlen(_iface_data + _iface_data_index));

                  // Unknown error, break if not found
                  if( _found_idx < 0 ){

                    _iface_data_index = 0;
                    break;
                  }else{

                    _iface_data_index += _found_idx + 1;
                    // Break for out of bond index
                    if( _iface_data_index >= strlen(_iface_data) ){
                      
                      _iface_data_index = 0;
                      break;
                    }
                  }
                }
              }
            }

            if( __get_from_json( _iface_data + _iface_data_index, comparator_key.c_str(), _iface_comparator, _iface_keys_max_len ) ){

              if( __get_from_json( _iface_data + _iface_data_index, value_key.c_str(), _iface_value, _iface_keys_max_len ) ){

                LogI("Applying to : %s, cmp : %s, value : %s\n", _iface_label_uppercase, _iface_comparator, _iface_value);

                uint8_t _comparator = StringToUint8( _iface_comparator, _iface_keys_max_len );
                uint16_t _value = StringToUint16( _iface_value, _iface_keys_max_len );

                this->m_gpio_config_copy.updateGpioEvent(_pin, HTTP_SERVER, _comparator, _value);
                this->m_update_gpio_table_from_copy = true;
              }else{
                break;
              }
            }else{
              break;
            }
          }
        }else{

          this->m_gpio_config_copy.clearGpioEvents(_pin);
        }
      }else{

        this->m_gpio_config_copy.clearGpioEvents(_pin);
      }
    }
  }
}
#endif

#ifndef ENABLE_GPIO_BASIC_ONLY
/**
 * Set the Http host for gpio data/events
 *
 * @param const char* _host
 */
void GpioServiceProvider::setHttpHost(const char* _host){

  int16_t len = strlen(_host);

  if( len < GPIO_HOST_BUF_SIZE ){

    memset(this->m_gpio_config_copy.gpio_host, 0, GPIO_HOST_BUF_SIZE);
    memcpy( this->m_gpio_config_copy.gpio_host, _host, len );
    this->m_update_gpio_table_from_copy = true;
  }
}
#endif

#ifdef ENABLE_EMAIL_SERVICE
/**
 * handle gpio email event; the event counts as delivered once the server takes the mail
 * @return bool true when the mail was taken to send
 */
bool GpioServiceProvider::handleGpioEventOverEmail(uint8_t _evtidx){

  bool status = false;
  __gpio_event_track.is_last_event_succeed[_evtidx] = false;

  LogI("Handling GPIO email event\n");

  pdiutil::string *_payload = pdiutil::safe_new<pdiutil::string>();

  if( nullptr != _payload ){

    this->appendGpioJsonPayload( *_payload, true );

    *_payload += CHARPTR_WRAP("\n\nRegards\n");

    if( __i_dvc_ctrl.getDeviceMac().size() ){

      *_payload += __i_dvc_ctrl.getDeviceMac().c_str();
    }

    status = __email_service.sendMail( *_payload, [_evtidx](bool sent){
      __gpio_event_track.is_last_event_succeed[_evtidx] = sent;
    });

    pdiutil::safe_delete(_payload);
  }

  return status;
}
#endif

/**
 * handle gpio operations as per gpio configs
 */
void GpioServiceProvider::handleGpioOperations(){

  for (uint8_t _pin = 0; _pin < MAX_GPIO_PINS; _pin++) {

    if( DIGITAL_BLINK != this->m_gpio_config_copy.gpio_mode[_pin] ){

      if( _pin < MAX_DIGITAL_GPIO_PINS && nullptr != this->m_digital_blinker[_pin] ){
        __i_dvc_ctrl.releaseGpioBlinkerInstance(this->m_digital_blinker[_pin]);
        this->m_digital_blinker[_pin] = nullptr;
      }
    }

    switch ( __i_dvc_ctrl.isExceptionalGpio(_pin) ? OFF : this->m_gpio_config_copy.gpio_mode[_pin] ) {

      default:
      case OFF:{
        this->m_gpio_config_copy.gpio_readings[_pin] = 0;
        #ifndef ENABLE_GPIO_BASIC_ONLY
        this->m_gpio_config_copy.clearGpioEvents(_pin);
        #endif
        break;
      }
      case DIGITAL_WRITE:{
        __i_dvc_ctrl.gpioWrite(DIGITAL_WRITE, _pin, this->m_gpio_config_copy.gpio_readings[_pin] );
        break;
      }
      case DIGITAL_READ:{
        this->m_gpio_config_copy.gpio_readings[_pin] = __i_dvc_ctrl.gpioRead(DIGITAL_READ, _pin);
        break;
      }
      case DIGITAL_BLINK:{
        if(_pin < MAX_DIGITAL_GPIO_PINS){
          if( nullptr != this->m_digital_blinker[_pin] ){

            this->m_digital_blinker[_pin]->updateConfig( _pin, this->m_gpio_config_copy.gpio_readings[_pin] );
            this->m_digital_blinker[_pin]->start();
          }else{

            this->m_digital_blinker[_pin] = __i_dvc_ctrl.createGpioBlinkerInstance( _pin, this->m_gpio_config_copy.gpio_readings[_pin] );
          }
        }else{
          LogW("\nOut Of Range GPIO blink Config : %d", _pin);
        }
        break;
      }
      case ANALOG_WRITE:{
        __i_dvc_ctrl.gpioWrite(ANALOG_WRITE, _pin, this->m_gpio_config_copy.gpio_readings[_pin] );
        break;
      }
      case ANALOG_READ:{
        if( MAX_DIGITAL_GPIO_PINS <= _pin  ){
          this->m_gpio_config_copy.gpio_readings[_pin] = __i_dvc_ctrl.gpioRead(ANALOG_READ,(_pin-MAX_DIGITAL_GPIO_PINS));
        }
        break;
      }
    }
  }

#ifndef ENABLE_GPIO_BASIC_ONLY
  #ifdef ENABLE_HTTP_CLIENT
  if( this->m_pending_event_post >= 0 && nullptr != this->m_http_client &&
      HTTP_ASYNC_IDLE == this->m_http_client->GetAsyncState() ){

    uint8_t _evtidx = (uint8_t)this->m_pending_event_post;
    this->m_pending_event_post = -1;
    __gpio_event_track.event_gpio_pin = this->m_gpio_config_copy.gpio_events[_evtidx].gpioNumber;
    if( !this->handleGpioHttpRequest(true, (int8_t)_evtidx) ){
      __gpio_event_track.is_last_event_succeed[_evtidx] = false;
    }
  }
  #endif

  for (uint8_t _evtidx = 0; _evtidx < MAX_GPIO_EVENTS; _evtidx++) {

    uint8_t _gpionumber = this->m_gpio_config_copy.gpio_events[_evtidx].gpioNumber;

    const gpio_event &_rule = this->m_gpio_config_copy.gpio_events[_evtidx];
    uint32_t _signature = ((uint32_t)_rule.gpioNumber << 20) | ((uint32_t)(_rule.eventCondition & 0x03) << 18) |
                          ((uint32_t)(_rule.eventChannel & 0x03) << 16) | _rule.eventConditionValue;
    if( _signature != __gpio_event_track.tracked_rule[_evtidx] ){
      __gpio_event_track.tracked_rule[_evtidx] = _signature;
      __gpio_event_track.last_event_millis[_evtidx] = 0;
      __gpio_event_track.fired &= (uint8_t)~(1u << _evtidx);
      __gpio_event_track.is_last_event_succeed[_evtidx] = false;
      if( this->m_pending_event_post == (int8_t)_evtidx ){
        this->m_pending_event_post = -1;
      }
    }

    if( !__i_dvc_ctrl.isExceptionalGpio(_gpionumber) && this->m_gpio_config_copy.gpioHasEvents(_gpionumber) ){

      bool _is_event_condition = this->m_gpio_config_copy.gpio_events[_evtidx].isEventOccur(
        this->m_gpio_config_copy.gpio_readings[_gpionumber]
      );

      uint32_t _now = __i_dvc_ctrl.millis_now();
      uint32_t debounceduration = __gpio_event_track.is_last_event_succeed[_evtidx] ?
      GPIO_EVENT_DURATION_FOR_SUCCEED : GPIO_EVENT_DURATION_FOR_FAILED;

      if( _now < __gpio_event_track.last_event_millis[_evtidx] ){
        __gpio_event_track.last_event_millis[_evtidx] = 0;
        __gpio_event_track.fired &= (uint8_t)~(1u << _evtidx);
      }
      uint32_t _time_elapse = _now - __gpio_event_track.last_event_millis[_evtidx];

      if(_is_event_condition){

        LogI("\nGPIO Event %d occured\n", (int)_evtidx);
      }else{

        // Reduce the last event millis once event stop occuring for few countdowns
        // uint32_t millistoreduce = (debounceduration / (MILLISECOND_DURATION_10000 * 6)) * MILLISECOND_DURATION_1000;

        // if( __gpio_event_track.last_event_millis[_evtidx] > millistoreduce ){
        //   __gpio_event_track.last_event_millis[_evtidx] = __gpio_event_track.last_event_millis[_evtidx] - millistoreduce;
        // }
        __gpio_event_track.last_event_millis[_evtidx] = 0;
        __gpio_event_track.fired &= (uint8_t)~(1u << _evtidx);
      }

      bool _has_fired = 0 != (__gpio_event_track.fired & (1u << _evtidx));
      if( _is_event_condition && ((debounceduration < _time_elapse) || !_has_fired || (__gpio_event_track.event_gpio_pin == -1)) ){

        __gpio_event_track.event_gpio_pin = _gpionumber;
        __gpio_event_track.last_event_millis[_evtidx] = _now;
        __gpio_event_track.fired |= (uint8_t)(1u << _evtidx);
        switch ( this->m_gpio_config_copy.gpio_events[_evtidx].eventChannel ) {

          #ifdef ENABLE_EMAIL_SERVICE
          case EMAIL:{
            this->handleGpioEventOverEmail(_evtidx);
            break;
          }
          #endif
          #ifdef ENABLE_HTTP_CLIENT
          case HTTP_SERVER:{
            if( nullptr != this->m_http_client && HTTP_ASYNC_IDLE != this->m_http_client->GetAsyncState() ){
              this->m_pending_event_post = (int8_t)_evtidx;
            }else{
              if( !this->handleGpioHttpRequest(true, (int8_t)_evtidx) ){
                __gpio_event_track.is_last_event_succeed[_evtidx] = false;
              }
            }
            break;
          }
          #endif
          default: break;
        }
      }
    }
  }
#endif

  if( this->m_update_gpio_table_from_copy ){
    __database_service.set_gpio_config_table(&this->m_gpio_config_copy);
    this->m_update_gpio_table_from_copy = false;
  }

}

/**
 * enable gpio data update to database from virtual table
 */
void GpioServiceProvider::enable_update_gpio_table_from_copy(){
  this->m_update_gpio_table_from_copy = true;
}

/**
 * Sets a pin's mode in the working copy when it is one the service knows,
 * leaving the pin as it was otherwise.
 */
bool GpioServiceProvider::setGpioModeIfValid(uint8_t _pin, uint16_t _mode){

  if( _pin >= MAX_GPIO_PINS || _mode >= GPIO_MODE_MAX ){
    return false;
  }

  this->m_gpio_config_copy.gpio_mode[_pin] = (uint8_t)_mode;
  return true;
}

/**
 * Sets a pin's value in the working copy when its mode can hold it, leaving
 * the pin as it was otherwise.
 */
bool GpioServiceProvider::setGpioValueIfValid(uint8_t _pin, uint16_t _value){

  if( _pin >= MAX_GPIO_PINS ){
    return false;
  }

  uint8_t _mode = this->m_gpio_config_copy.gpio_mode[_pin];
  bool _fits = ANALOG_WRITE == _mode ? _value < ANALOG_GPIO_RESOLUTION :
               DIGITAL_BLINK == _mode ? true : _value < GPIO_STATE_MAX;

  if( !_fits ){
    return false;
  }

  this->m_gpio_config_copy.gpio_readings[_pin] = _value;
  return true;
}

/**
 * handle gpio modes for their operations.
 */
void GpioServiceProvider::handleGpioModes( int _gpio_config_type ){

  gpio_config_table _gpio_configs;
  __database_service.get_gpio_config_table(&_gpio_configs);

  for (uint8_t _pin = 0; _pin < MAX_GPIO_PINS; _pin++) {

    if( !__i_dvc_ctrl.isExceptionalGpio(_pin) ){
      __i_dvc_ctrl.gpioMode((GPIO_MODE)_gpio_configs.gpio_mode[_pin], _pin);
    }
  }

  this->m_gpio_config_copy = _gpio_configs;

#ifdef ENABLE_HTTP_CLIENT
  if( strlen( this->m_gpio_config_copy.gpio_host ) > 5 &&
    this->m_gpio_config_copy.gpio_post_frequency > 0
  ){
    this->m_gpio_http_request_cb_id = this->serviceUpdateInterval(
      this->m_gpio_http_request_cb_id,
      [&]() { this->handleGpioHttpRequest(); },
      this->m_gpio_config_copy.gpio_post_frequency*MILLISECOND_DURATION_1000
    );
  }else{
    __task_scheduler.clearInterval( this->m_gpio_http_request_cb_id );
    this->m_gpio_http_request_cb_id = 0;
  }
#endif

}

/**
 * check if gpio pin is allowed in allowedlist
 *
 * @param uint8_t _pin
 * @param pdiutil::vector<pdiutil::string>* allowedlist
 * @return bool
 */
bool GpioServiceProvider::isAllowedGpioPin(uint8_t _pin, pdiutil::vector<pdiutil::string> *allowedlist){

  int _iface_keys_max_len = 6;
  char _iface_label_uppercase[_iface_keys_max_len]; //memset( _pin_label, 0, _iface_keys_max_len); _pin_label[0] = 'D';
  char _iface_label_lowercase[_iface_keys_max_len];
  uint8_t _pin_label_n = _pin;

  if( _pin < MAX_DIGITAL_GPIO_PINS ){

    __get_iface_key_informat("D", _pin_label_n, _iface_label_uppercase, _iface_label_lowercase, _iface_keys_max_len);
  }else{
    _pin_label_n = _pin - MAX_DIGITAL_GPIO_PINS;

    __get_iface_key_informat("A", _pin_label_n, _iface_label_uppercase, _iface_label_lowercase, _iface_keys_max_len);
  }

  if( allowedlist != nullptr ){

    for( size_t i=0; i < allowedlist->size(); i++ ){

      if( __are_str_equals( allowedlist->at(i).c_str(), _iface_label_uppercase, strlen( _iface_label_uppercase ) ) ||
          __are_str_equals( allowedlist->at(i).c_str(), _iface_label_lowercase, strlen( _iface_label_lowercase ) ) ){

        return true;
      }
    }

    return false;
  }

  return true;
}

/**
 * print gpio configs to terminal
 */
void GpioServiceProvider::printConfigToTerminal(iTerminalInterface *terminal)
{
  if( nullptr != terminal ){

    terminal->writeln();
    terminal->writeln_ro(RODT_ATTR("GPIO Configs (mode) :"));
    for (uint8_t _pin = 0; _pin < MAX_GPIO_PINS; _pin++) {
      terminal->write((int32_t)this->m_gpio_config_copy.gpio_mode[_pin]);
      terminal->write_ro(RODT_ATTR("\t"));
    }

    terminal->writeln();
    terminal->writeln_ro(RODT_ATTR("GPIO Configs (readings) :"));
    for (uint8_t _pin = 0; _pin < MAX_GPIO_PINS; _pin++) {
      terminal->write((int32_t)this->m_gpio_config_copy.gpio_readings[_pin]);
      terminal->write_ro(RODT_ATTR("\t"));
    }

#ifndef ENABLE_GPIO_BASIC_ONLY

    terminal->writeln();
    terminal->writeln_ro(RODT_ATTR("GPIO Configs (events) :"));
    for (uint8_t _evtidx = 0; _evtidx < MAX_GPIO_EVENTS; _evtidx++) {

			uint8_t gpionumber = this->m_gpio_config_copy.gpio_events[_evtidx].gpioNumber;

			if( this->m_gpio_config_copy.gpioHasEvents(gpionumber) ){

        if( gpionumber < MAX_DIGITAL_GPIO_PINS ){
          
          terminal->write_ro(RODT_ATTR("D"));
          terminal->write((int32_t)gpionumber);
        }else{

          terminal->write_ro(RODT_ATTR("A"));
          terminal->write((int32_t)gpionumber-MAX_DIGITAL_GPIO_PINS);
        }
        terminal->write_ro(RODT_ATTR("\t"));
        terminal->write((int32_t)this->m_gpio_config_copy.gpio_events[_evtidx].gpioNumber);
        terminal->write_ro(RODT_ATTR("\t"));
        terminal->write((int32_t)this->m_gpio_config_copy.gpio_events[_evtidx].eventCondition);
        terminal->write_ro(RODT_ATTR("\t"));
        terminal->write((int32_t)this->m_gpio_config_copy.gpio_events[_evtidx].eventConditionValue);
        terminal->write_ro(RODT_ATTR("\t"));
        terminal->writeln((int32_t)this->m_gpio_config_copy.gpio_events[_evtidx].eventChannel);
      }
    }

    terminal->writeln_ro(RODT_ATTR("GPIO Configs (server) :"));
    terminal->write(this->m_gpio_config_copy.gpio_host);
    terminal->write_ro(RODT_ATTR("\t"));
    terminal->writeln((int32_t)this->m_gpio_config_copy.gpio_post_frequency);
#endif
  }
}

GpioServiceProvider __gpio_service;

#endif
