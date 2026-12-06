/*******************************  Network Command *****************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 1st June 2019
******************************************************************************/

#ifndef _NETWORK_COMMAND_H_
#define _NETWORK_COMMAND_H_

#include "CommandCommon.h"

#ifdef ENABLE_NETWORK_SERVICE

#define NETWORK_CMD_OPTION_IP			"ip"
#define NETWORK_CMD_OPTION_SCANSTA		"scansta"
#define NETWORK_CMD_OPTION_CONNSTA		"connsta"
#define NETWORK_CMD_OPTION_DELSTA		"delsta"
#define NETWORK_CMD_OPTION_SWCHSTA		"swchsta"
#define NETWORK_CMD_OPTION_LISTSTA		"liststa"
#define NETWORK_CMD_OPTION_ENSTA		"ensta"
#define NETWORK_CMD_OPTION_DISSTA		"dissta"
#define NETWORK_CMD_OPTION_ENAP			"enap"
#define NETWORK_CMD_OPTION_DISAP		"disap"

#define NETWORK_CMD_OPTION_MAXLEN		10


/**
 * Network command
 * e.g. if we want to get device network detail then we can execute command as below
 * net <options> 
 */
struct NetworkCommand : public CommandBase {

	/* Constructor */
	NetworkCommand(){
		Clear();
		SetCommand(CMD_NAME_NETWORK);
		setArgs(RODT_ATTR(""), 1);
		setAcceptArgsOptions(true);
		setCmdOptionSeparator(CMD_OPTION_SEPERATOR_COMMA);
		reservePositionalSlots(4);
	}

	/**
     * @brief Register the command.
     */
    static void RegisterCommand(){
		CommandBase::RegisterCommand(CMD_NAME_NETWORK, [](void *arg)->void *{
			return pdiutil::safe_new<NetworkCommand>();
		});
	}

	const char* getUsage() const override {
		return RODT_ATTR("net ip|scansta|liststa|connsta,<ssid>,<pass>|swchsta,<ssid>|delsta,<ssid>|ensta|dissta|enap|disap  query network / keep, join, switch to, list or drop WiFi stations / turn the station or access point on or off");
	}

	bool carriesSecret(uint16_t operands, const char *first, int16_t firstlen) const override {
		pdiutil::string connsta = CHARPTR_WRAP(NETWORK_CMD_OPTION_CONNSTA);
		return operands > 0 && nullptr != first && firstlen >= (int16_t)connsta.size() &&
		       0 == memcmp(first, connsta.c_str(), connsta.size());
	}

#ifdef ENABLE_AUTH_SERVICE
	/* override the necesity of required permission */
	bool needauth() override { return true; }
#endif

	/* whether the option holds exactly the given word */
	static bool isOption(const CommandOption *option, const char *word){
		size_t len = strlen_ro(word);
		return nullptr != option && nullptr != option->optionval && option->optionvalsize == (int16_t)len &&
		       0 == strncmp_ro(option->optionval, word, len);
	}

	/* list the kept stations in the order they are tried, numbered from 1 */
	void listStations(wifi_config_table &_table){
		for( uint8_t _rank = 0; _rank < WIFI_STA_MAX; _rank++ ){
			int8_t _slot = _table.stationByRank(_rank);
			if( _slot < 0 ){
				break;
			}
			m_terminal->write((uint32_t)(_rank + 1));
			m_terminal->write_ro(RODT_ATTR("  "));
			m_terminal->write(_table.stationSsid((uint8_t)_slot));
			if( _slot == __wifi_service.currentStation() && __status_wifi.wifi_connected ){
				m_terminal->write_ro(RODT_ATTR("  (joined)"));
			}
			m_terminal->putln();
		}
	}

	/* ask which kept station a new one replaces, holding what was given so far */
	pdi_err_t askStationToReplace(wifi_config_table &_table){
		m_terminal->putln();
		m_terminal->write_ro(RODT_ATTR("No free station slot, this device keeps at most "));
		m_terminal->write((uint32_t)WIFI_STA_MAX);
		m_terminal->writeln_ro(RODT_ATTR(" stations:"));
		listStations(_table);
		m_terminal->write_ro(RODT_ATTR("Station to replace (1-"));
		m_terminal->write((uint32_t)_table.stationCount());
		m_terminal->write_ro(RODT_ATTR("), ctrl+c to cancel: "));
		holdOptionValue((int8_t)0);
		holdOptionValue((int8_t)1);
		holdOptionValue((int8_t)2);
		setWaitingForOption((int8_t)3);
		return CMD_ERROR_AGAIN;
	}

	/* keep the given station, or the one the answer to the replace prompt names, and its slot in _slot */
	pdi_err_t keepGivenStation(CommandOption *_ssid, const char *_pass, uint16_t _passlen, CommandOption *_choiceopt, int8_t &_slot){
		wifi_config_table _wifi_credentials;
		__database_service.get_wifi_config_table( &_wifi_credentials );
		_wifi_credentials.normalizeStations();

		_slot = _wifi_credentials.keepStation(_ssid->optionval, (uint16_t)_ssid->optionvalsize, _pass, _passlen);

		if( _slot < 0 ){

			if( nullptr == _choiceopt || nullptr == _choiceopt->optionval || _choiceopt->optionvalsize <= 0 ){
				pdi_err_t _ask = askStationToReplace(_wifi_credentials);
				_ClearObject(&_wifi_credentials);
				return _ask;
			}

			uint32_t _choice = 0;
			bool _number = ParseUint32(_choiceopt->optionval, (uint16_t)_choiceopt->optionvalsize, _choice);
			int8_t _target = ( _number && _choice >= 1 && _choice <= _wifi_credentials.stationCount() )
							 ? _wifi_credentials.stationByRank((uint8_t)(_choice - 1)) : -1;

			if( _target < 0 ){
				m_terminal->putln();
				m_terminal->writeln_ro(RODT_ATTR("not a listed station"));
				_choiceopt->optionval = nullptr;
				_choiceopt->optionvalsize = 0;
				pdi_err_t _ask = askStationToReplace(_wifi_credentials);
				_ClearObject(&_wifi_credentials);
				return _ask;
			}

			_wifi_credentials.putStation((uint8_t)_target, _ssid->optionval, (uint16_t)_ssid->optionvalsize,
										 _pass, _passlen, _wifi_credentials.stationPrio((uint8_t)_target));
			_slot = _target;
		}

		_wifi_credentials.sta_enable = true;

		m_terminal->putln();
		m_terminal->write_ro(RODT_ATTR("Connecting to "));
		m_terminal->writeln(_wifi_credentials.stationSsid((uint8_t)_slot));

		__database_service.set_wifi_config_table( &_wifi_credentials );
		_ClearObject(&_wifi_credentials);
		return PDI_OK;
	}

	/* drop the station named _ssid; false when none is kept, _inuse when it is the one joined */
	bool dropStation(const char *_ssid, uint16_t _len, bool &_inuse){
		wifi_config_table _wifi_credentials;
		__database_service.get_wifi_config_table( &_wifi_credentials );
		_wifi_credentials.normalizeStations();
		int8_t _slot = _wifi_credentials.findStation(_ssid, _len);
		if( _slot < 0 ){
			_ClearObject(&_wifi_credentials);
			return false;
		}
		_inuse = _slot == __wifi_service.currentStation();
		_wifi_credentials.removeStation((uint8_t)_slot);
		__database_service.set_wifi_config_table( &_wifi_credentials );
		_ClearObject(&_wifi_credentials);
		return true;
	}

	/* the slot of the kept station named _ssid, -1 when none; turns the station gate on when it is off */
	int8_t keptStationToJoin(const char *_ssid, uint16_t _len){
		wifi_config_table _wifi_credentials;
		__database_service.get_wifi_config_table( &_wifi_credentials );
		_wifi_credentials.normalizeStations();
		int8_t _slot = _wifi_credentials.findStation(_ssid, _len);
		if( _slot >= 0 && !_wifi_credentials.sta_enable ){
			_wifi_credentials.sta_enable = true;
			__database_service.set_wifi_config_table( &_wifi_credentials );
		}
		_ClearObject(&_wifi_credentials);
		return _slot;
	}

	/* save the station or access point gate */
	void storeGate(bool _station, bool _on){
		wifi_config_table _wifi_credentials;
		__database_service.get_wifi_config_table( &_wifi_credentials );
		if( _station ){
			_wifi_credentials.sta_enable = _on;
		}else{
			_wifi_credentials.ap_enable = _on;
		}
		__database_service.set_wifi_config_table( &_wifi_credentials );
		_ClearObject(&_wifi_credentials);
	}

	/* execute command with provided options */
	pdi_err_t execute(cmd_term_inseq_t terminputaction){

		if( terminputaction == CMD_TERM_INSEQ_CTRL_C ||
		    terminputaction == CMD_TERM_INSEQ_CTRL_Z ){
			return CMD_ERROR_CANCELED;
		}

#ifdef ENABLE_AUTH_SERVICE
		// return in case authentication needed and not authorized yet
		if( needauth() && !__auth_service.getAuthorized()){
			return CMD_ERROR_PERM;
		}
#endif

		pdi_err_t result = PDI_OK;
		CommandOption *cmdoptn1 = &m_options[0];

		if( nullptr != cmdoptn1 && nullptr != cmdoptn1->optionval && cmdoptn1->optionvalsize > 0
			&& cmdoptn1->optionvalsize < NETWORK_CMD_OPTION_MAXLEN ){

			if( 
				cmdoptn1->optionvalsize == (sizeof(NETWORK_CMD_OPTION_IP)-1) && 
				0 == strncmp(cmdoptn1->optionval, NETWORK_CMD_OPTION_IP, strlen(NETWORK_CMD_OPTION_IP)) 
			){
				ServiceProvider *service = ServiceProvider::getService(SERVICE_WIFI);

				if(nullptr != service){
					
					service->printStatusToTerminal(m_terminal);
				}
			}else if( 
				cmdoptn1->optionvalsize == (sizeof(NETWORK_CMD_OPTION_SCANSTA)-1) && 
				0 == strncmp(cmdoptn1->optionval, NETWORK_CMD_OPTION_SCANSTA, (sizeof(NETWORK_CMD_OPTION_SCANSTA)-1)) 
			){
				m_terminal->putln();
				m_terminal->writeln_ro(RODT_ATTR("Scanning ....!"));

				int8_t foundnet = __i_wifi.scanNetworks();

				m_terminal->write_ro(RODT_ATTR("Scan completed. Found networks: "));
				m_terminal->writeln((int32_t)foundnet);
				m_terminal->putln();

				for(int8_t i=0; i<foundnet; i++){
					m_terminal->write_ro(RODT_ATTR("Network "));
					m_terminal->write((int32_t)(i+1));
					m_terminal->write_ro(RODT_ATTR(": "));
					m_terminal->write_ro(__i_wifi.SSID(i).c_str());
					m_terminal->write_ro(RODT_ATTR(", RSSI: "));
					m_terminal->write((int32_t)__i_wifi.RSSI(i));
					m_terminal->write_ro(RODT_ATTR(" dBm, BSSID: "));
					uint8_t *bssid = __i_wifi.BSSID(i);
					if(nullptr != bssid){
						char macstr[36] = {0};
						__snprintf(macstr, sizeof(macstr), "%02X:%02X:%02X:%02X:%02X:%02X", bssid[0], bssid[1], bssid[2], bssid[3], bssid[4], bssid[5]);
						m_terminal->write(macstr);
					}
					m_terminal->write_ro(RODT_ATTR("\r\n"));
				}
			}else if( 
				cmdoptn1->optionvalsize == (sizeof(NETWORK_CMD_OPTION_CONNSTA)-1) && 
				0 == strncmp(cmdoptn1->optionval, NETWORK_CMD_OPTION_CONNSTA, (sizeof(NETWORK_CMD_OPTION_CONNSTA)-1)) 
			){
#ifdef ENABLE_AUTH_SERVICE
				if( !SessionManager::isRoot() ){
					m_terminal->putln();
					m_terminal->writeln_ro(RODT_ATTR(CMD_MSG_ROOT_REQUIRED));
					return CMD_ERROR_PERM;
				}
#endif
				CommandOption *cmdoptn2 = &m_options[1];
				CommandOption *cmdoptn3 = &m_options[2];

				CommandOption *cmdoptn4 = &m_options[3];

				if( nullptr == cmdoptn2 || nullptr == cmdoptn2->optionval || cmdoptn2->optionvalsize <= 0
					|| cmdoptn2->optionvalsize >= WIFI_SSID_BUF_SIZE ){
					// ssid is must
					return CMD_ERROR_ARGS_MISSING;
				}

				// password can be empty for open network
				const char *_pass = "";
				uint16_t _passlen = 0;
				if( nullptr != cmdoptn3 && nullptr != cmdoptn3->optionval && cmdoptn3->optionvalsize > 0 ){
					if( cmdoptn3->optionvalsize >= WIFI_PASSWORD_BUF_SIZE ){
						return CMD_ERROR_INVAL;
					}
					_pass = cmdoptn3->optionval;
					_passlen = (uint16_t)cmdoptn3->optionvalsize;
				}

				int8_t _slot = -1;
				pdi_err_t _kept = keepGivenStation(cmdoptn2, _pass, _passlen, cmdoptn4, _slot);
				if( PDI_OK != _kept ){
					return _kept;
				}
				__wifi_service.requestStation(_slot);
				__wifi_service.restartService(&__i_wifi);

				m_terminal->writeln_ro(RODT_ATTR("Check Station Status after 10 second using 'net ip' command"));
			}else if( isOption(cmdoptn1, RODT_ATTR(NETWORK_CMD_OPTION_LISTSTA)) ){
#ifdef ENABLE_AUTH_SERVICE
				if( !SessionManager::isRoot() ){
					m_terminal->putln();
					m_terminal->writeln_ro(RODT_ATTR(CMD_MSG_ROOT_REQUIRED));
					return CMD_ERROR_PERM;
				}
#endif
				wifi_config_table _wifi_credentials;
				__database_service.get_wifi_config_table( &_wifi_credentials );
				_wifi_credentials.normalizeStations();
				m_terminal->putln();
				if( 0 == _wifi_credentials.stationCount() ){
					m_terminal->writeln_ro(RODT_ATTR("no station kept"));
				}else{
					listStations(_wifi_credentials);
				}
				_ClearObject(&_wifi_credentials);
			}else if( isOption(cmdoptn1, RODT_ATTR(NETWORK_CMD_OPTION_SWCHSTA)) ){
#ifdef ENABLE_AUTH_SERVICE
				if( !SessionManager::isRoot() ){
					m_terminal->putln();
					m_terminal->writeln_ro(RODT_ATTR(CMD_MSG_ROOT_REQUIRED));
					return CMD_ERROR_PERM;
				}
#endif
				CommandOption *cmdoptn2 = &m_options[1];
				if( nullptr == cmdoptn2 || nullptr == cmdoptn2->optionval || cmdoptn2->optionvalsize <= 0 ){
					return CMD_ERROR_ARGS_MISSING;
				}

				CommandOption *cmdoptn3 = &m_options[2];
				if( nullptr != cmdoptn3 && nullptr != cmdoptn3->optionval ){
					return refuseArg(RODT_ATTR(CMD_MSG_EXTRA_OPERAND), cmdoptn3->optionval, cmdoptn3->optionvalsize, CMD_ERROR_INVAL);
				}

				int8_t _slot = keptStationToJoin(cmdoptn2->optionval, (uint16_t)cmdoptn2->optionvalsize);
				if( _slot < 0 ){
					refuseArg(RODT_ATTR("no such station : "), cmdoptn2->optionval, cmdoptn2->optionvalsize, CMD_ERROR_NOENT);
					m_terminal->putln();
					m_terminal->writeln_ro(RODT_ATTR("add it with net connsta,<ssid>,<pass>"));
					return CMD_ERROR_NOENT;
				}

				m_terminal->putln();
				m_terminal->write_ro(RODT_ATTR("Connecting to "));
				m_terminal->write(cmdoptn2->optionval, (uint32_t)cmdoptn2->optionvalsize);
				m_terminal->putln();

				__wifi_service.requestStation(_slot);
				__wifi_service.restartService(&__i_wifi);

				m_terminal->writeln_ro(RODT_ATTR("Check Station Status after 10 second using 'net ip' command"));
			}else if( isOption(cmdoptn1, RODT_ATTR(NETWORK_CMD_OPTION_DELSTA)) ){
#ifdef ENABLE_AUTH_SERVICE
				if( !SessionManager::isRoot() ){
					m_terminal->putln();
					m_terminal->writeln_ro(RODT_ATTR(CMD_MSG_ROOT_REQUIRED));
					return CMD_ERROR_PERM;
				}
#endif
				CommandOption *cmdoptn2 = &m_options[1];
				if( nullptr == cmdoptn2 || nullptr == cmdoptn2->optionval || cmdoptn2->optionvalsize <= 0 ){
					return CMD_ERROR_ARGS_MISSING;
				}

				bool _inuse = false;
				if( !dropStation(cmdoptn2->optionval, (uint16_t)cmdoptn2->optionvalsize, _inuse) ){
					return refuseArg(RODT_ATTR("no such station : "), cmdoptn2->optionval, cmdoptn2->optionvalsize, CMD_ERROR_NOENT);
				}

				m_terminal->putln();
				m_terminal->write_ro(RODT_ATTR("Removed station "));
				m_terminal->write(cmdoptn2->optionval, (uint32_t)cmdoptn2->optionvalsize);
				m_terminal->putln();

				if( _inuse ){
					__wifi_service.restartService(&__i_wifi);
				}
			}else if( isOption(cmdoptn1, RODT_ATTR(NETWORK_CMD_OPTION_ENSTA)) || isOption(cmdoptn1, RODT_ATTR(NETWORK_CMD_OPTION_DISSTA)) ||
					  isOption(cmdoptn1, RODT_ATTR(NETWORK_CMD_OPTION_ENAP)) || isOption(cmdoptn1, RODT_ATTR(NETWORK_CMD_OPTION_DISAP)) ){
#ifdef ENABLE_AUTH_SERVICE
				if( !SessionManager::isRoot() ){
					m_terminal->putln();
					m_terminal->writeln_ro(RODT_ATTR(CMD_MSG_ROOT_REQUIRED));
					return CMD_ERROR_PERM;
				}
#endif
				bool station = isOption(cmdoptn1, RODT_ATTR(NETWORK_CMD_OPTION_ENSTA)) || isOption(cmdoptn1, RODT_ATTR(NETWORK_CMD_OPTION_DISSTA));
				bool on = isOption(cmdoptn1, RODT_ATTR(NETWORK_CMD_OPTION_ENSTA)) || isOption(cmdoptn1, RODT_ATTR(NETWORK_CMD_OPTION_ENAP));

				storeGate(station, on);
				__wifi_service.restartService(&__i_wifi);

				m_terminal->putln();
				m_terminal->write_ro(station ? RODT_ATTR("Station ") : RODT_ATTR("Access point "));
				m_terminal->writeln_ro(on ? RODT_ATTR("on") : RODT_ATTR("off"));
			}else{
				result = refuseArg(RODT_ATTR(CMD_MSG_UNKNOWN_SUBCOMMAND), cmdoptn1->optionval, cmdoptn1->optionvalsize, CMD_ERROR_OPT);
			}
		}else{
			result = CMD_ERROR_INVAL;
		}

		return result;
	}
};
#endif

#endif
