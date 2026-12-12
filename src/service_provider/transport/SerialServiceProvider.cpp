/****************************** Serial Services *******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 1st June 2019
******************************************************************************/

#include <config/Config.h>

#if defined(ENABLE_SERIAL_SERVICE)

#include "SerialServiceProvider.h"
#include <service_provider/session/SessionManager.h>
#ifdef ENABLE_CMD_SERVICE
#include <service_provider/cmd/CommandLineServiceProvider.h>
#endif

/**
 * SerialServiceProvider constructor
 */
SerialServiceProvider::SerialServiceProvider() : ServiceProvider(SERVICE_SERIAL, RODT_ATTR("Serial"))
{
#ifdef ENABLE_DRIVER_CORE
  m_devices = nullptr;
#endif
}

/**
 * SerialServiceProvider destructor
 */
SerialServiceProvider::~SerialServiceProvider()
{
#ifdef ENABLE_DRIVER_CORE
  pdiutil::safe_delete(m_devices);
#endif
}

#ifdef ENABLE_DRIVER_CORE
/**
 * Lets go of every device on a stop, so the next start finds them afresh and
 * scans again.
 */
void SerialServiceProvider::resetServiceState()
{
  pdiutil::safe_delete(m_devices);
}
#endif

/**
 * initialize the serial service
 *
 * @return PDI_OK once the service is up, else the reason it is not.
 */
pdi_err_t SerialServiceProvider::initService(void *arg)
{
  __utl_event.add_event_listener(EVENT_SERIAL_AVAILABLE, [&](void *e){

    if( nullptr != e ){

      serial_event_t *serialevent = reinterpret_cast<serial_event_t *>(e);

      // on receive serial event process the serial data
      this->processSerial(serialevent);
      // Process in async task
      // if( SERIAL_TYPE_UART == serialevent->source ){

      //   __task_scheduler.setTimeout( [&]() { 
      //   }, 1, __i_dvc_ctrl.millis_now() );
      // }
    }
  });

#ifdef ENABLE_DRIVER_CORE
  if( nullptr == m_devices ){
    m_devices = pdiutil::safe_new<DeviceManager>();
    if( nullptr != m_devices ){
      this->serviceSetInterval( [&]() {
        if( nullptr != this->m_devices ){
          this->m_devices->scan();
        }
      }, DEVICE_SCAN_INTERVAL_MS, __i_dvc_ctrl.millis_now() );
    }
  }
#endif

  return ServiceProvider::initService(arg);
}

/**
 * handle processing of received serial data based on its type
 *
 * @param serial_event_t* se
 */
void SerialServiceProvider::processSerial(serial_event_t *se)
{
  if(nullptr != se && nullptr != se->serial){

    se->serial->set_terminal_type(TERMINAL_TYPE_SERIAL);

    if( SERIAL_IFACE_UART == se->source && SERIAL_IFACE_CMD == se->dest ){

      #ifdef ENABLE_CMD_SERVICE
      if( nullptr == SessionManager::findByTerminal(se->serial) ){
        __cmd_service.useTerminal(se->serial);
      }
      __cmd_service.processTerminalInput(se->serial);
      #endif
    }

    // make sure to flush serial if no more data available
    __i_dvc_ctrl.wait(1);
    //if(!se->serial->available()) 
    se->serial->flush();
  }
}

/**
 * append available serial json data
 *
 */
void SerialServiceProvider::appendSerialJsonPayload(pdiutil::string &_payload, pdiutil::vector<pdiutil::string> *allowedlist){

  _payload += "{\"";
  _payload += SERIAL_PAYLOAD_DATA_KEY;
  _payload += CHARPTR_WRAP("\":{");

  bool _remove_comma = false;
  for (uint8_t _port = 0; _port < MAX_SERIAL_PORT; _port++) {

    int _iface_keys_max_len = strlen(SERIAL_INTERFACE_UART) + 6;
    char _iface_label_uppercase[_iface_keys_max_len];

    __get_iface_key_informat(SERIAL_INTERFACE_UART, _port, _iface_label_uppercase, nullptr, _iface_keys_max_len);
    if( _port != 0 && this->isAllowedSerialPort(SERIAL_INTERFACE_UART, _port, allowedlist) ){ // uart port 0 is used by cmd

      _payload += "\"";
      _payload += _iface_label_uppercase;
      _payload += CHARPTR_WRAP("\":{\"");
      _payload += SERIAL_PAYLOAD_MODE_KEY;
      _payload += CHARPTR_WRAP("\":");
      _payload += pdiutil::to_string((int)SERIAL_READ);
      _payload += CHARPTR_WRAP(",\"");
      _payload += SERIAL_PAYLOAD_VALUE_KEY;
      _payload += CHARPTR_WRAP("\":");
      _payload += CHARPTR_WRAP("\"\"");  // todo read data from serial uart
      _payload += CHARPTR_WRAP("},");

      _remove_comma = true;
    }

    __get_iface_key_informat(SERIAL_INTERFACE_SPI, _port, _iface_label_uppercase, nullptr, _iface_keys_max_len);
    if( this->isAllowedSerialPort(SERIAL_INTERFACE_SPI, _port, allowedlist) ){

      _payload += "\"";
      _payload += _iface_label_uppercase;
      _payload += CHARPTR_WRAP("\":{\"");
      _payload += SERIAL_PAYLOAD_MODE_KEY;
      _payload += CHARPTR_WRAP("\":");
      _payload += pdiutil::to_string((int)SERIAL_READ);
      _payload += CHARPTR_WRAP(",\"");
      _payload += SERIAL_PAYLOAD_VALUE_KEY;
      _payload += CHARPTR_WRAP("\":");
      _payload += CHARPTR_WRAP("\"\"");  // todo read data from serial spi
      _payload += CHARPTR_WRAP("},");

      _remove_comma = true;
    }
    __i_dvc_ctrl.yield();

    __get_iface_key_informat(SERIAL_INTERFACE_I2C, _port, _iface_label_uppercase, nullptr, _iface_keys_max_len);
    if( this->isAllowedSerialPort(SERIAL_INTERFACE_I2C, _port, allowedlist) ){

      _payload += "\"";
      _payload += _iface_label_uppercase;
      _payload += CHARPTR_WRAP("\":{\"");
      _payload += SERIAL_PAYLOAD_MODE_KEY;
      _payload += CHARPTR_WRAP("\":");
      _payload += pdiutil::to_string((int)SERIAL_READ);
      _payload += CHARPTR_WRAP(",\"");
      _payload += SERIAL_PAYLOAD_VALUE_KEY;
      _payload += CHARPTR_WRAP("\":");
      _payload += CHARPTR_WRAP("\"\"");  // todo read data from serial i2c
      _payload += CHARPTR_WRAP("},");

      _remove_comma = true;
    }

    __get_iface_key_informat(SERIAL_INTERFACE_CAN, _port, _iface_label_uppercase, nullptr, _iface_keys_max_len);
    if( this->isAllowedSerialPort(SERIAL_INTERFACE_CAN, _port, allowedlist) ){

      _payload += "\"";
      _payload += _iface_label_uppercase;
      _payload += CHARPTR_WRAP("\":{\"");
      _payload += SERIAL_PAYLOAD_MODE_KEY;
      _payload += CHARPTR_WRAP("\":");
      _payload += pdiutil::to_string((int)SERIAL_READ);
      _payload += CHARPTR_WRAP(",\"");
      _payload += SERIAL_PAYLOAD_VALUE_KEY;
      _payload += CHARPTR_WRAP("\":");
      _payload += CHARPTR_WRAP("\"\"");  // todo read data from serial can
      _payload += CHARPTR_WRAP("},");

      _remove_comma = true;
    }
    __i_dvc_ctrl.yield();
  }

  if( _remove_comma ){
    _payload.pop_back(); // remove last comma
  }

  _payload += CHARPTR_WRAP("}}");
}

/**
 * handle received serial json data
 *
 */
void SerialServiceProvider::applySerialJsonPayload(char *_payload, uint16_t _payload_length, pdiutil::vector<pdiutil::string> *allowedlist){

  LogI("Applying Serial from Json Payload : %s\n", _payload);

  if(
    0 <= __strstr( _payload, (char*)SERIAL_PAYLOAD_DATA_KEY, _payload_length - strlen(SERIAL_PAYLOAD_DATA_KEY) ) &&
    0 <= __strstr( _payload, (char*)SERIAL_PAYLOAD_MODE_KEY, _payload_length - strlen(SERIAL_PAYLOAD_MODE_KEY) ) &&
    0 <= __strstr( _payload, (char*)SERIAL_PAYLOAD_VALUE_KEY, _payload_length - strlen(SERIAL_PAYLOAD_VALUE_KEY) )
  ){

    int _iface_json_data_max_len = MAX_SERIAL_DATA_LENGTH_FOR_IOT_PAYLOAD, _iface_keys_max_len = 10;
    char _iface_json_data[_iface_json_data_max_len]; 
    char _iface_mode[_iface_keys_max_len]; 
    char _iface_data[_iface_json_data_max_len];

    for (uint8_t _port = 0; _port < MAX_SERIAL_PORT; _port++) {

      // Decode the UART mode and value. uart port 0 is allocated for cmd so not using
      memset( _iface_json_data, 0, _iface_json_data_max_len);
      memset( _iface_mode, 0, _iface_keys_max_len); 
      memset( _iface_data, 0, _iface_json_data_max_len);
      if( _port != 0 && this->isAllowedSerialPort(SERIAL_INTERFACE_UART, _port, allowedlist) && 
        __get_iface_data_fromjson(SERIAL_INTERFACE_UART, _port, _payload, _payload_length, _iface_json_data, _iface_json_data_max_len)
      ){

        if( 
          __get_from_json( _iface_json_data, SERIAL_PAYLOAD_MODE_KEY, _iface_mode, _iface_keys_max_len ) && 
          __get_from_json( _iface_json_data, SERIAL_PAYLOAD_VALUE_KEY, _iface_data, _iface_json_data_max_len ) 
        ){

            LogI("Applying to : %s%d, mode : %s, value : %s\n", SERIAL_INTERFACE_UART, _port, _iface_mode, _iface_data);

            if( !__are_arrays_equal(_iface_mode, NOT_APPLICABLE, 2) ){

              uint8_t _mode = StringToUint8( _iface_mode, _iface_keys_max_len );
              if( _port == 1 && _mode == SERIAL_WRITE && !__are_arrays_equal(_iface_data, NOT_APPLICABLE, 2) ){

                iSerialInterface *uart1 = iSerialInterface::getSerialInstance(SERIAL_IFACE_UART1);
                if( uart1 != nullptr ){

                  uart1->write((const char*) _iface_data);
                }
              }
            }
        }
      }
      __i_dvc_ctrl.yield();

      // Decode the SPI mode and value
      memset( _iface_json_data, 0, _iface_json_data_max_len);
      memset( _iface_mode, 0, _iface_keys_max_len); 
      memset( _iface_data, 0, _iface_json_data_max_len);
      if( this->isAllowedSerialPort(SERIAL_INTERFACE_SPI, _port, allowedlist) && 
        __get_iface_data_fromjson(SERIAL_INTERFACE_SPI, _port, _payload, _payload_length, _iface_json_data, _iface_json_data_max_len)
      ){

        if( 
          __get_from_json( _iface_json_data, SERIAL_PAYLOAD_MODE_KEY, _iface_mode, _iface_keys_max_len ) && 
          __get_from_json( _iface_json_data, SERIAL_PAYLOAD_VALUE_KEY, _iface_data, _iface_json_data_max_len ) 
        ){

            LogI("Applying to : %s%d, mode : %s, value : %s\n", SERIAL_INTERFACE_SPI, _port, _iface_mode, _iface_data);

            uint8_t _mode = StringToUint8( _iface_mode, _iface_keys_max_len );
            // todo send data on serial
        }
      }
      __i_dvc_ctrl.yield();

      // Decode the I2C mode and value
      memset( _iface_json_data, 0, _iface_json_data_max_len);
      memset( _iface_mode, 0, _iface_keys_max_len); 
      memset( _iface_data, 0, _iface_json_data_max_len);
      if( this->isAllowedSerialPort(SERIAL_INTERFACE_I2C, _port, allowedlist) && 
        __get_iface_data_fromjson(SERIAL_INTERFACE_I2C, _port, _payload, _payload_length, _iface_json_data, _iface_json_data_max_len)
      ){

        if( 
          __get_from_json( _iface_json_data, SERIAL_PAYLOAD_MODE_KEY, _iface_mode, _iface_keys_max_len ) && 
          __get_from_json( _iface_json_data, SERIAL_PAYLOAD_VALUE_KEY, _iface_data, _iface_json_data_max_len ) 
        ){

            LogI("Applying to : %s%d, mode : %s, value : %s\n", SERIAL_INTERFACE_I2C, _port, _iface_mode, _iface_data);

            uint8_t _mode = StringToUint8( _iface_mode, _iface_keys_max_len );
            // todo send data on serial
        }
      }
      __i_dvc_ctrl.yield();

      // Decode the CAN mode and value
      memset( _iface_json_data, 0, _iface_json_data_max_len);
      memset( _iface_mode, 0, _iface_keys_max_len); 
      memset( _iface_data, 0, _iface_json_data_max_len);
      if( this->isAllowedSerialPort(SERIAL_INTERFACE_CAN, _port, allowedlist) && 
        __get_iface_data_fromjson(SERIAL_INTERFACE_CAN, _port, _payload, _payload_length, _iface_json_data, _iface_json_data_max_len)
      ){

        if( 
          __get_from_json( _iface_json_data, SERIAL_PAYLOAD_MODE_KEY, _iface_mode, _iface_keys_max_len ) && 
          __get_from_json( _iface_json_data, SERIAL_PAYLOAD_VALUE_KEY, _iface_data, _iface_json_data_max_len ) 
        ){

            LogI("Applying to : %s%d, mode : %s, value : %s\n", SERIAL_INTERFACE_CAN, _port, _iface_mode, _iface_data);

            uint8_t _mode = StringToUint8( _iface_mode, _iface_keys_max_len );
            // todo send data on serial
        }
      }
      __i_dvc_ctrl.yield();

    }
  }
}

/**
 * check if serial port is allowed in allowedlist
 *
 * @param uint8_t _port
 * @param pdiutil::vector<pdiutil::string>* allowedlist
 * @return bool
 */
bool SerialServiceProvider::isAllowedSerialPort(const char* serial, uint8_t _port, pdiutil::vector<pdiutil::string> *allowedlist){

  int _iface_keys_max_len = strlen(serial) + 6;
  char _iface_label_uppercase[_iface_keys_max_len];
  char _iface_label_lowercase[_iface_keys_max_len];

  __get_iface_key_informat(serial, _port, _iface_label_uppercase, _iface_label_lowercase, _iface_keys_max_len);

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


SerialServiceProvider __serial_service;

#endif