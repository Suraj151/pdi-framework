/****************************** Timedatectl Command ***************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 23rd July 2026
******************************************************************************/

#ifndef _TIMEDATECTL_COMMAND_H_
#define _TIMEDATECTL_COMMAND_H_

#include "CommandCommon.h"
#include <utility/DataTypeConversions.h>
#include <interface/pdi/middlewares/iNtpInterface.h>
#include <service_provider/time/TimeServiceProvider.h>

/**
 * timedatectl command
 *
 * Clock status: local time, UTC, time zone, NTP sync state and the configured
 * NTP server; set-timezone takes a fixed-offset POSIX TZ string and keeps it.
 */
struct TimedatectlCommand : public CommandBase {

	/* Constructor */
	TimedatectlCommand(){
		Clear();
		SetCommand(CMD_NAME_TIMEDATECTL);
		setArgs(RODT_ATTR(""), 2);
		setAcceptArgsOptions(true);
		setCmdOptionSeparator(CMD_OPTION_SEPERATOR_SPACE);
	}

	/**
     * @brief Register the command.
     */
    static void RegisterCommand(){
		CommandBase::RegisterCommand(CMD_NAME_TIMEDATECTL, [](void *arg)->void *{
			return pdiutil::safe_new<TimedatectlCommand>();
		});
	}

	const char* getUsage() const override {
		return RODT_ATTR("timedatectl [set-timezone <TZ>]  clock status, or set the zone (POSIX TZ, e.g. IST-5:30)");
	}

	/* execute command with provided options */
	pdi_err_t execute(cmd_term_inseq_t terminputaction){

		if( nullptr == m_terminal ){
			return CMD_ERROR_NOTTY;
		}

		if( optionGiven(&m_options[0]) ){
			return setTimeZone();
		}

		bool synced = __i_ntp.is_valid_ntptime();
		uint32_t utcEpoch = synced ? (uint32_t)__i_ntp.get_ntp_time() : 0;
		uint32_t localEpoch = synced ? __time_service.localTime(utcEpoch) : 0;

		char localbuf[24], utcbuf[24], offsetbuf[8];
		EpochToDateTimeString(localEpoch, localbuf, sizeof(localbuf));
		EpochToDateTimeString(utcEpoch, utcbuf, sizeof(utcbuf));
		UtcOffsetToString(__time_service.localOffset(), offsetbuf);

		m_terminal->putln();
		m_terminal->write_ro(RODT_ATTR("Local time      : "));
		m_terminal->writeln(localbuf);
		m_terminal->write_ro(RODT_ATTR("Universal time  : "));
		m_terminal->writeln(utcbuf);
		m_terminal->write_ro(RODT_ATTR("Time zone       : "));
		if( 0 != __time_service.timeZone()[0] ){
			m_terminal->write(__time_service.timeZone());
			m_terminal->write_ro(RODT_ATTR(" ("));
			m_terminal->write(offsetbuf);
			m_terminal->writeln_ro(RODT_ATTR(")"));
		}else{
			m_terminal->writeln(offsetbuf);
		}
		m_terminal->write_ro(RODT_ATTR("NTP synchronized: "));
		m_terminal->writeln_ro(synced ? RODT_ATTR("yes") : RODT_ATTR("no"));
		m_terminal->write_ro(RODT_ATTR("NTP server      : "));
		m_terminal->writeln_ro(RODT_ATTR(NTP_SERVER1));

		return PDI_OK;
	}

	/**
	 * Takes the zone the second word names, for root only, and says why when it
	 * cannot.
	 */
	pdi_err_t setTimeZone(){

		pdiutil::string verb(m_options[0].optionval, (size_t)m_options[0].optionvalsize);
		pdiutil::string settz = CHARPTR_WRAP("set-timezone");
		if( verb != settz ){
			return refuseArg(RODT_ATTR(CMD_MSG_UNKNOWN_SUBCOMMAND), m_options[0].optionval, m_options[0].optionvalsize, CMD_ERROR_OPT);
		}

#ifdef ENABLE_AUTH_SERVICE
		if( !__auth_service.getAuthorized() ){
			return CMD_ERROR_PERM;
		}
		if( !SessionManager::isRoot() ){
			m_terminal->putln();
			m_terminal->writeln_ro(RODT_ATTR(CMD_MSG_ROOT_REQUIRED));
			return CMD_ERROR_PERM;
		}
#endif

		if( !optionGiven(&m_options[1]) ){
			return CMD_ERROR_ARGS_MISSING;
		}

		pdi_err_t err = __time_service.setTimeZone(m_options[1].optionval, m_options[1].optionvalsize);
		if( CMD_ERROR_INVAL == err ){
			return refuseArg(RODT_ATTR("not a fixed-offset POSIX time zone : "), m_options[1].optionval, m_options[1].optionvalsize, CMD_ERROR_INVAL);
		}
		if( PDI_OK != err ){
			pdiutil::string path = CHARPTR_WRAP(TIME_ZONE_FILE);
			writeFailure(RODT_ATTR("timedatectl: "), path.c_str(), (int32_t)err);
			return err;
		}
		return PDI_OK;
	}
};

#endif
