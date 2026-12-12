/************************* Device IOT service *********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 1st June 2019
******************************************************************************/

#ifndef _DEVICE_IOT_SERVICE_PROVIDER_H_
#define _DEVICE_IOT_SERVICE_PROVIDER_H_

#include <service_provider/ServiceProvider.h>
#include <service_provider/transport/MqttServiceProvider.h>
#include <service_provider/database/DatabaseServiceProvider.h>
#include <service_provider/transport/SerialServiceProvider.h>
#include <transports/http/HTTPClient.h>

/**
 * DeviceIotServiceProvider class
 */
class DeviceIotServiceProvider : public ServiceProvider {

  public:

    /**
     * DeviceIotServiceProvider constructor.
     */
    DeviceIotServiceProvider();
    /**
		 * DeviceIotServiceProvider destructor
		 */
    ~DeviceIotServiceProvider();

    pdi_err_t initService(void *arg = nullptr) override;

    /**
     * Drop the registration token, the sampling position and everything the
     * server last configured, so a restart asks for its config again.
     */
    void resetServiceState() override;

    /**
     * Needs the transport it reports over and the pins it reports about, each of
     * which brings up what it needs in turn.
     */
    uint8_t getServiceDependencies(service_t *_out, uint8_t _max) const override {
      uint8_t _n = 0;
    #ifdef ENABLE_MQTT_SERVICE
      if( _max > _n ) _out[_n++] = SERVICE_MQTT;
    #endif
    #ifdef ENABLE_GPIO_SERVICE
      if( _max > _n ) _out[_n++] = SERVICE_GPIO;
    #endif
      return _n;
    }

    /**
     * Generate and store the device key when there is none yet. True once a
     * key is in place.
     */
    bool ensureDeviceKey( device_iot_config_table *_device_iot_configs );

    /**
     * Authorize a request as this device, with its key when it has one and
     * its mac otherwise.
     */
    void setDeviceAuthorization( Http_Client *_client, const device_iot_config_table *_device_iot_configs = nullptr ) const;

    void handleRegistrationOtpRequest(  device_iot_config_table *_device_iot_configs, pdiutil::string &_response  );
    void handleDeviceIotConfigRequest( void );
    void handleDeviceIotConfigResponse( Http_Client *client );
    void handleConnectivityCheck( void );
#if defined(ENABLE_MQTT_SERVICE)
    void configureMQTT( void );
    static void handleSubscribeCallback( uint32_t *args, const char* topic, uint32_t topic_len, const char *data, uint32_t data_len );
#endif
    void handleServerConfigurableParameters(char *json_resp);
    void beginSensorData( void );
    void handleSensorData( void );
    void initDeviceIotSensor( iDeviceIotInterface *_device );
    const char* getDeviceId() const;
    void printConfigToTerminal(iTerminalInterface *terminal) override;

    /**
		 * @var	variables received from server config
		 */
    uint64_t  m_server_configurable_device_id;
    uint16_t  m_server_configurable_mqtt_keep_alive;
    uint16_t  m_server_configurable_sample_per_publish;
    uint16_t  m_server_configurable_sensor_data_publish_freq;

    char      m_server_configurable_channel_host[DEVICE_IOT_CONFIG_CHANNEL_MAX_BUFF_SIZE];
    pdiutil::net_port_t m_server_configurable_channel_port;
    uint8_t   m_server_configurable_channel_secure;
    char      m_server_configurable_channel_read[DEVICE_IOT_CONFIG_CHANNEL_MAX_BUFF_SIZE];
    char      m_server_configurable_channel_write[DEVICE_IOT_CONFIG_CHANNEL_MAX_BUFF_SIZE];

    pdiutil::vector<pdiutil::string> m_server_configurable_interface_read;
    pdiutil::vector<pdiutil::string> m_server_configurable_interface_write;

    bool      m_handle_channel_write_asap;

  protected:

    device_iot_config_table m_device_iot_configs;
    bool      m_token_validity;
    uint16_t  m_sample_index;

    pdiutil::task_id_t m_handle_sensor_data_cb_id;
    pdiutil::task_id_t m_mqtt_connection_check_cb_id;
    pdiutil::task_id_t m_device_config_request_cb_id;

    /**
		 * @var	iDeviceIotInterface*  m_device_iot
		 */
    iDeviceIotInterface   *m_device_iot;
    /**
     * @var	Http_Client  *m_http_client
     */
    Http_Client           *m_http_client;
};

extern DeviceIotServiceProvider __device_iot_service;

#endif
