/*********************************** Ps Command *******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 19th July 2026
******************************************************************************/

#ifndef _PS_COMMAND_H_
#define _PS_COMMAND_H_

#include "CommandCommon.h"
#include <helpers/ProcHelper.h>
#include <utility/TaskRecord.h>

/**
 * ps command — snapshot of scheduler tasks.
 *
 * e.g.
 *   ps            list all tasks owned by any session (including kernel)
 *   ps <sid>    filter by owner session id
 */
struct PsCommand : public CommandBase {

	PsCommand(){
		Clear();
		SetCommand(CMD_NAME_PS);
		setArgs(RODT_ATTR(""), 1);
		setLongOption(RODT_ATTR(CMD_LONG_OPTION_JSON));
		setAcceptArgsOptions(true);
		setCmdOptionSeparator(CMD_OPTION_SEPERATOR_SPACE);
	}

	static void RegisterCommand(){
		CommandBase::RegisterCommand(CMD_NAME_PS, [](void *arg)->void *{
			return pdiutil::safe_new<PsCommand>();
		});
	}

	const char* getUsage() const override {
		return RODT_ATTR("ps [<sid>] [--json]  list scheduler tasks (POSIX-style; filter by owner sid)");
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
			return CMD_ERROR_FAILED;
		}

		uint8_t filter_owner = 0xFF;
		CommandOption *ucmdoptn = &m_options[0];
		if( isLongOption(ucmdoptn->optionval, ucmdoptn->optionvalsize) ){
			ucmdoptn = &m_options[1];
		}
		if( optionGiven(ucmdoptn) ){
			uint32_t sid = 0;
			pdi_err_t taken = takeNumber(RODT_ATTR("invalid sid : "), ucmdoptn->optionval, ucmdoptn->optionvalsize, 0, 0xFE, sid);
			if( PDI_OK != taken ){
				return taken;
			}
			filter_owner = (uint8_t)sid;
		}

		if( longOptionGiven() ){
			return writeJson(filter_owner);
		}

		printProcessTable(m_terminal, filter_owner, false);
		return PDI_OK;
	}

private:

	/**
	 * The tasks the table would show, as a json array with the same fields as its
	 * columns; cpu is the lifetime share in hundredths of a percent.
	 */
	pdi_err_t writeJson(uint8_t filter_owner){

#ifdef ENABLE_PROCFS
		pdiutil::vector<file_info_t> items;
		int listed = __i_fs.getDirFileList(PROC_MOUNT_PREFIX, items);
		if( listed < 0 ){
			pdiutil::string proc = CHARPTR_WRAP(PROC_MOUNT_PREFIX);
			m_terminal->putln();
			writeFailure(RODT_ATTR(CMD_MSG_FAILED), proc.c_str(), (int32_t)listed);
			return CMD_ERROR_FAILED;
		}
#endif
		m_terminal->putln();
		m_terminal->write("[");
#ifdef ENABLE_PROCFS
		uint64_t now = __i_dvc_ctrl.millis_now();
		pdiutil::string line, field;
		bool firstrow = true;
		for( uint32_t i = 0; i < items.size(); i++ ){
			if( !isTaskEntry(items[i].m_name) || !readTaskStat(items[i].m_name, line) ) continue;
			if( 0xFF != filter_owner && (uint8_t)taskStatNumber(line, 3) != filter_owner ) continue;
			if( !firstrow ) m_terminal->write(",");
			firstrow = false;
			m_terminal->putln();
			m_terminal->write("{");
			bool first = true;
			jsonNumber(RODT_ATTR("pid"), taskStatNumber(line, 0), first);
			jsonNumber(RODT_ATTR("owner"), taskStatNumber(line, 3), first);
			taskStatField(line, 2, field);
			jsonString(RODT_ATTR("state"), field.c_str(), first);
			jsonNumber(RODT_ATTR("priority"), taskStatNumber(line, 4), first);
			jsonNumber(RODT_ATTR("nice"), taskStatNumber(line, 5), first);
			taskStatField(line, 10, field);
			jsonString(RODT_ATTR("policy"), field.c_str(), first);
			jsonNumber(RODT_ATTR("cpu"), (int64_t)taskCpuShare((uint64_t)taskStatNumber(line, 7), (uint64_t)taskStatNumber(line, 8), now), first);
			jsonNumber(RODT_ATTR("runs"), taskStatNumber(line, 6), first);
			jsonNumber(RODT_ATTR("interval"), taskStatNumber(line, 9), first);
			taskStatField(line, 1, field);
			jsonString(RODT_ATTR("name"), field.c_str(), first);
			m_terminal->write("}");
			__i_dvc_ctrl.yield();
		}
		for( uint32_t i = 0; i < items.size(); i++ ){
			pdiutil::safe_delete_array(items[i].m_name);
		}
#endif
		m_terminal->putln();
		m_terminal->write("]");
		return PDI_OK;
	}
};

#endif
