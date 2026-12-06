/****************************** Power Command *********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 20th Nov 2026
******************************************************************************/

#ifndef _POWER_COMMAND_H_
#define _POWER_COMMAND_H_

#include "CommandCommon.h"

#ifdef ENABLE_POWER_SERVICE

#include <service_provider/device/PowerServiceProvider.h>

#define POWER_COL_LABEL 9                   /* row label column of the power status */

/**
 * power command
 * power                       what the device runs on and can do
 * power profile [name]        show or set performance, balanced or power-saver
 * power cpu [mhz]             show or set the processor clock
 * power radio [none|min|max]  show or set the radio's power saving
 * power txpower <dbm>         set the radio's transmit power
 * power hold | release        keep the device awake, or stop keeping it
 * power standby <s> [-f]      sleep with memory kept for s seconds
 * power off <s> [-f]          power down for s seconds, waking as a boot
 * power wake                  why the device last came up
 */
struct PowerCommand : public CommandBase {

	PowerCommand(){
		Clear();
		SetCommand(CMD_NAME_POWER);
		setArgs(RODT_ATTR("f"), 2);
		setAcceptArgsOptions(true);
		setCmdOptionSeparator(CMD_OPTION_SEPERATOR_SPACE);
	}

	/**
	 * Registers the command.
	 */
	static void RegisterCommand(){
		CommandBase::RegisterCommand(CMD_NAME_POWER, [](void *arg)->void *{
			return pdiutil::safe_new<PowerCommand>();
		});
	}

	const char* getUsage() const override {
		return RODT_ATTR("power [profile|cpu|radio|txpower|hold|release|standby|off|wake] [value] [-f]  how the device uses power");
	}

#ifdef ENABLE_AUTH_SERVICE
	bool needauth() override { return true; }
#endif

	pdi_err_t execute(cmd_term_inseq_t terminputaction){
#ifdef ENABLE_AUTH_SERVICE
		if( needauth() && !__auth_service.getAuthorized() ){
			return CMD_ERROR_PERM;
		}
#endif
		if( nullptr == m_terminal ){
			return CMD_ERROR_NOTTY;
		}

		const CommandOption *words[2] = {nullptr, nullptr};
		uint8_t count = 0;
		bool force = false;
		for( uint8_t i = 0; i < CMD_OPTION_MAX; i++ ){
			const CommandOption *option = &m_options[i];
			if( nullptr == option->optionval || 0 == option->optionvalsize ){
				continue;
			}
			if( '-' == option->optionval[0] ){
				force = true;
				continue;
			}
			if( count < 2 ){
				words[count++] = option;
			}
		}

		if( 0 == count ){
			return writeStatus();
		}

		pdiutil::string verb(words[0]->optionval, words[0]->optionvalsize);
		const CommandOption *value = words[1];

		if( isVerb(verb, RODT_ATTR(POWER_VERB_WAKE)) && nullptr == value ){
			pdiutil::string name;
			PowerServiceProvider::wakeName(__i_dvc_ctrl.wake_cause(), name);
			writeRow(RODT_ATTR(POWER_VERB_WAKE), name.c_str());
			return PDI_OK;
		}
		if( isVerb(verb, RODT_ATTR(POWER_VERB_PROFILE)) ){
			return nullptr == value ? showProfile() : setProfile(value);
		}
		if( isVerb(verb, RODT_ATTR(POWER_VERB_CPU)) ){
			return nullptr == value ? showCpu() : setCpu(value);
		}
		if( isVerb(verb, RODT_ATTR(POWER_VERB_RADIO)) ){
			return nullptr == value ? showRadio() : setRadio(value);
		}
		if( isVerb(verb, RODT_ATTR(POWER_VERB_TX)) && nullptr != value ){
			return setTxPower(value);
		}
		if( (isVerb(verb, RODT_ATTR(POWER_VERB_HOLD)) || isVerb(verb, RODT_ATTR(POWER_VERB_RELEASE))) && nullptr == value ){
			return changeHold(isVerb(verb, RODT_ATTR(POWER_VERB_HOLD)));
		}
		if( (isVerb(verb, RODT_ATTR(POWER_VERB_STANDBY)) || isVerb(verb, RODT_ATTR(POWER_VERB_OFF))) && nullptr != value ){
			return sleepFor(isVerb(verb, RODT_ATTR(POWER_VERB_OFF)), value, force);
		}
		return refuseArg(RODT_ATTR("invalid operand : "), words[0]->optionval, words[0]->optionvalsize, CMD_ERROR_INVAL);
	}

private:

	/**
	 * Whether a typed the user typed is the read only verb given.
	 */
	bool isVerb(const pdiutil::string &typed, const char *verb){
		pdiutil::string known = CHARPTR_WRAP_RO(verb);
		return known == typed;
	}

	/**
	 * Writes one status row: its read only label in the label column, then the text.
	 */
	void writeRow(const char *label, const char *text){
		m_terminal->putln();
		pdiutil::string name = CHARPTR_WRAP_RO(label);
		m_terminal->write_pad(name.c_str(), POWER_COL_LABEL);
		m_terminal->write(text);
	}

	/**
	 * Refuses a change unless the session is root, naming why; true when it may go on.
	 */
	bool mayChange(){
#ifdef ENABLE_AUTH_SERVICE
		if( !SessionManager::isRoot() ){
			m_terminal->putln();
			m_terminal->writeln_ro(RODT_ATTR(CMD_MSG_ROOT_REQUIRED));
			return false;
		}
#endif
		return true;
	}

	/**
	 * Writes "power: <what> : <reason>" for a change the service refused.
	 */
	pdi_err_t refused(const char *what, pdi_err_t code){
		m_terminal->putln();
		writeFailure(RODT_ATTR("power: "), what, code);
		return code;
	}

	/**
	 * Says why off is refused on a board whose wake pin is not known to be wired.
	 */
	pdi_err_t refuseUnwired(){
		m_terminal->putln();
		m_terminal->write_ro(RODT_ATTR("power: this board wakes from off only with its wake pin wired to reset; add the line '"
		                               POWER_KEY_OFF_WIRED " yes' to the power config once it is"));
		return CMD_ERROR_FAILED;
	}

	/**
	 * Writes what the device runs on and what it can do.
	 */
	pdi_err_t writeStatus(){
		showProfile();
		showCpu();
		showRadio();

		uint16_t caps = __i_dvc_ctrl.power_capabilities();
		pdiutil::string states;
		if( 0 != (caps & POWER_CAP_STANDBY) ){
			states += CHARPTR_WRAP(POWER_STATE_STANDBY);
		}
		if( 0 != (caps & POWER_CAP_OFF) ){
			if( !states.empty() ){
				states += ' ';
			}
			states += CHARPTR_WRAP(POWER_STATE_OFF);
		}
		if( states.empty() ){
			states = "-";
		}
		writeRow(RODT_ATTR("sleeps"), states.c_str());

		pdiutil::string name;
		PowerServiceProvider::wakeName(__i_dvc_ctrl.wake_cause(), name);
		writeRow(RODT_ATTR(POWER_VERB_WAKE), name.c_str());

		char number[8];
		Uint32ToString(__power_service.holds(), number, sizeof(number));
		writeRow(RODT_ATTR("holds"), number);
		return PDI_OK;
	}

	/**
	 * Writes the profile in use.
	 */
	pdi_err_t showProfile(){
		pdiutil::string name;
		PowerServiceProvider::profileName(__power_service.profile(), name);
		writeRow(RODT_ATTR(POWER_VERB_PROFILE), name.c_str());
		return PDI_OK;
	}

	/**
	 * Writes the processor clock and every clock the board can run at.
	 */
	pdi_err_t showCpu(){
		char number[8];
		Uint32ToString(__i_dvc_ctrl.cpu_frequency(), number, sizeof(number));
		pdiutil::string text = number;
		text += CHARPTR_WRAP(" MHz (");
		uint16_t clocks[POWER_FREQ_MAX];
		uint8_t count = __i_dvc_ctrl.cpu_frequencies(clocks, POWER_FREQ_MAX);
		for( uint8_t i = 0; i < count; i++ ){
			if( i > 0 ){
				text += ' ';
			}
			Uint32ToString(clocks[i], number, sizeof(number));
			text += number;
		}
		text += ')';
		writeRow(RODT_ATTR(POWER_VERB_CPU), text.c_str());
		return PDI_OK;
	}

	/**
	 * Writes the radio's power saving in use.
	 */
	pdi_err_t showRadio(){
		pdiutil::string name;
		PowerServiceProvider::radioName(__power_service.radio(), name);
		writeRow(RODT_ATTR(POWER_VERB_RADIO), name.c_str());
		return PDI_OK;
	}

	/**
	 * Says that a change just applied can disturb the radio on some device
	 * ports, whose README tells what it does there.
	 */
	void noteNetworkMayPause(){
		m_terminal->writeln_ro(RODT_ATTR(CMD_MSG_NETWORK_MAY_PAUSE));
	}

	/**
	 * Applies and keeps the profile the user named.
	 */
	pdi_err_t setProfile(const CommandOption *value){
		if( !mayChange() ){
			return CMD_ERROR_PERM;
		}
		pdiutil::string typed(value->optionval, value->optionvalsize);
		uint8_t profile = POWER_PROFILE_BALANCED;
		if( !PowerServiceProvider::profileFromName(typed.c_str(), profile) ){
			refuseArg(RODT_ATTR("invalid profile : "), value->optionval, value->optionvalsize, CMD_ERROR_INVAL);
			m_terminal->write_ro(RODT_ATTR(" (" POWER_NAME_PERFORMANCE ", " POWER_NAME_BALANCED ", " POWER_NAME_SAVER ")"));
			return CMD_ERROR_INVAL;
		}
		pdi_err_t set = __power_service.setProfile(profile, true);
		if( PDI_OK != set ){
			return refused(typed.c_str(), set);
		}
		pdi_err_t shown = showProfile();
		noteNetworkMayPause();
		return shown;
	}

	/**
	 * Runs the processor at the clock the user named and keeps it.
	 */
	pdi_err_t setCpu(const CommandOption *value){
		if( !mayChange() ){
			return CMD_ERROR_PERM;
		}
		uint32_t mhz = 0;
		pdi_err_t taken = takeNumber(RODT_ATTR("invalid clock : "), value->optionval, value->optionvalsize, 1, 0xFFFF, mhz);
		if( PDI_OK != taken ){
			return taken;
		}
		pdi_err_t set = __power_service.setCpu((uint16_t)mhz, true);
		if( PDI_ERR_INVALID_ARG == set ){
			refuseArg(RODT_ATTR("not a clock this board runs at : "), value->optionval, value->optionvalsize, CMD_ERROR_INVAL);
			return CMD_ERROR_INVAL;
		}
		if( PDI_OK != set ){
			pdiutil::string typed(value->optionval, value->optionvalsize);
			return refused(typed.c_str(), set);
		}
		pdi_err_t shown = showCpu();
		noteNetworkMayPause();
		return shown;
	}

	/**
	 * Sets and keeps the radio's power saving the user named.
	 */
	pdi_err_t setRadio(const CommandOption *value){
		if( !mayChange() ){
			return CMD_ERROR_PERM;
		}
		pdiutil::string typed(value->optionval, value->optionvalsize);
		uint8_t level = WIFI_RADIO_SAVE_NONE;
		if( !PowerServiceProvider::radioFromName(typed.c_str(), level) ){
			refuseArg(RODT_ATTR("invalid radio saving : "), value->optionval, value->optionvalsize, CMD_ERROR_INVAL);
			m_terminal->write_ro(RODT_ATTR(" (" POWER_NAME_RADIO_NONE ", " POWER_NAME_RADIO_MIN ", " POWER_NAME_RADIO_MAX ")"));
			return CMD_ERROR_INVAL;
		}
		pdi_err_t set = __power_service.setRadio(level, true);
		if( PDI_OK != set ){
			return refused(typed.c_str(), set);
		}
		pdi_err_t shown = showRadio();
		noteNetworkMayPause();
		return shown;
	}

	/**
	 * Sets and keeps the radio's transmit power the user named.
	 */
	pdi_err_t setTxPower(const CommandOption *value){
		if( !mayChange() ){
			return CMD_ERROR_PERM;
		}
		uint32_t dbm = 0;
		pdi_err_t taken = takeNumber(RODT_ATTR("invalid power : "), value->optionval, value->optionvalsize, 0, POWER_TX_DBM_MAX, dbm);
		if( PDI_OK != taken ){
			return taken;
		}
		pdiutil::string typed(value->optionval, value->optionvalsize);
		pdi_err_t set = __power_service.setTxPower(dbm, true);
		if( PDI_OK != set ){
			return refused(typed.c_str(), set);
		}
		typed += CHARPTR_WRAP(" dBm");
		writeRow(RODT_ATTR(POWER_VERB_TX), typed.c_str());
		return PDI_OK;
	}

	/**
	 * Adds a hold, or takes one away.
	 */
	pdi_err_t changeHold(bool add){
		if( !mayChange() ){
			return CMD_ERROR_PERM;
		}
		if( add ){
			__power_service.hold();
		}else if( !__power_service.release() ){
			m_terminal->putln();
			m_terminal->write_ro(RODT_ATTR("power: no hold to release"));
			return CMD_ERROR_INVAL;
		}
		char number[8];
		Uint32ToString(__power_service.holds(), number, sizeof(number));
		writeRow(RODT_ATTR("holds"), number);
		return PDI_OK;
	}

	/**
	 * Puts the device into standby or off for the seconds the user named, refused
	 * while another session or a hold keeps it unless forced.
	 */
	pdi_err_t sleepFor(bool off, const CommandOption *value, bool force){
		if( !mayChange() ){
			return CMD_ERROR_PERM;
		}
		uint32_t seconds = 0;
		pdi_err_t taken = takeNumber(RODT_ATTR("invalid seconds : "), value->optionval, value->optionvalsize, 1, POWER_SLEEP_MAX_S, seconds);
		if( PDI_OK != taken ){
			return taken;
		}

		uint8_t others = SessionManager::activeCount() > 1 ? (uint8_t)(SessionManager::activeCount() - 1) : 0;
		uint8_t holds = __power_service.holds();
		if( !force && (others > 0 || holds > 0) ){
			m_terminal->putln();
			m_terminal->write_ro(RODT_ATTR("power: kept awake by "));
			m_terminal->write((int32_t)others);
			m_terminal->write_ro(RODT_ATTR(" other session(s) and "));
			m_terminal->write((int32_t)holds);
			m_terminal->write_ro(RODT_ATTR(" hold(s), add -f to go ahead"));
			return CMD_ERROR_FAILED;
		}

		pdi_err_t ready = off ? __power_service.offReady() : PDI_OK;
		if( PDI_ERR_STATE == ready ){
			return refuseUnwired();
		}
		if( PDI_OK != ready ){
			pdiutil::string name = CHARPTR_WRAP(POWER_STATE_OFF);
			return refused(name.c_str(), ready);
		}

		pdiutil::string text(value->optionval, value->optionvalsize);
		text += CHARPTR_WRAP(" s");
		writeRow(off ? RODT_ATTR(POWER_STATE_OFF) : RODT_ATTR(POWER_STATE_STANDBY), text.c_str());
		__i_dvc_ctrl.wait(200);

		pdi_err_t slept = off ? __power_service.off(seconds) : __power_service.standby(seconds);
		if( PDI_ERR_STATE == slept ){
			return refuseUnwired();
		}
		if( PDI_OK != slept ){
			pdiutil::string typed = off ? CHARPTR_WRAP(POWER_STATE_OFF) : CHARPTR_WRAP(POWER_STATE_STANDBY);
			return refused(typed.c_str(), slept);
		}
		pdiutil::string woke = CHARPTR_WRAP(POWER_WAKE_NAME_TIMER);
		writeRow(RODT_ATTR(POWER_VERB_WAKE), woke.c_str());
		return PDI_OK;
	}
};

#endif

#endif
