/********************************* Kill Command *******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 19th July 2026
******************************************************************************/

#ifndef _KILL_COMMAND_H_
#define _KILL_COMMAND_H_

#include "CommandCommon.h"

#if defined(ENABLE_AUTH_SERVICE) && defined(ENABLE_STORAGE_SERVICE)
#include <service_provider/user/UserStoreService.h>
#endif

/**
 * kill command — deliver a signal to a scheduler task (PID = scheduler task id).
 *
 * e.g.
 *   kill 5           deliver SIG_TERM (15) — polite reap
 *   kill 9 5         deliver SIG_KILL — uncatchable reap
 *   kill 15 5        explicit SIG_TERM
 *
 * Permission:
 *   - root (uid=0) may kill any task
 *   - other users may only kill tasks owned by their session
 *   - kernel-owned tasks (owner=0) are only killable by root
 */
struct KillCommand : public CommandBase {

	KillCommand(){
		Clear();
		SetCommand(CMD_NAME_KILL);
		setArgs(RODT_ATTR(""), 2);
		setAcceptArgsOptions(true);
		setCmdOptionSeparator(CMD_OPTION_SEPERATOR_SPACE);
	}

	static void RegisterCommand(){
		CommandBase::RegisterCommand(CMD_NAME_KILL, [](void *arg)->void *{
			return pdiutil::safe_new<KillCommand>();
		});
	}

	const char* getUsage() const override {
		return RODT_ATTR("kill [<sig>] <pid>  signal a scheduler task (1[HUP]/9[KILL]/15[TERM]/18[CONT]/19[STOP])");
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

		// Positional: <pid> OR <sig> <pid>. First slot is the signal only when a
		// second slot is populated too; otherwise it's the pid.
		CommandOption *a0 = &m_options[0];
		CommandOption *a1 = &m_options[1];
		bool have0 = ( nullptr != a0 && nullptr != a0->optionval && a0->optionvalsize > 0 );
		bool have1 = ( nullptr != a1 && nullptr != a1->optionval && a1->optionvalsize > 0 );

		if( !have0 ){
			return CMD_ERROR_ARGS_MISSING;
		}

		CommandOption *sOpt = have1 ? a0 : nullptr;
		CommandOption *pOpt = have1 ? a1 : a0;

		uint32_t pid = 0;
		pdi_err_t taken = takeNumber(RODT_ATTR("invalid pid : "), pOpt->optionval, pOpt->optionvalsize, 0, INT16_MAX, pid);
		if( PDI_OK != taken ){
			return taken;
		}
		uint32_t sig = SIG_TERM;
		if( nullptr != sOpt && !ParseUint32(sOpt->optionval, (uint16_t)sOpt->optionvalsize, sig) ){
			sig = SIG_NONE;
		}
		if( sig != SIG_TERM && sig != SIG_KILL && sig != SIG_HUP && sig != SIG_STOP && sig != SIG_CONT ){
			return refuseArg(RODT_ATTR("unsupported signal : "), sOpt->optionval, sOpt->optionvalsize, CMD_ERROR_INVAL);
		}

		task_t record;
		if( !__task_scheduler.copyTask((pdiutil::task_id_t)pid, record) || record.m_state == TASK_STATE_ZOMBIE ){
			return refuseArg(RODT_ATTR("no such pid : "), pOpt->optionval, pOpt->optionvalsize, CMD_ERROR_FAILED);
		}
		uint8_t task_owner = record.m_owner;

#if defined(ENABLE_AUTH_SERVICE) && defined(ENABLE_STORAGE_SERVICE)
		bool isRoot = SessionManager::isRoot();
		if( !isRoot ){
			session_t *cur = SessionManager::current();
			uint8_t cur_sid = (nullptr != cur) ? cur->m_sid : 0;
			if( task_owner != cur_sid ){
				m_terminal->putln();
				m_terminal->writeln_ro(RODT_ATTR("not owner"));
				return CMD_ERROR_FAILED;
			}
		}
#endif

		if( (SIG_STOP == sig || SIG_CONT == sig) && !record.m_stoppable ){
			m_terminal->putln();
			m_terminal->writeln_ro(RODT_ATTR("task cannot be stopped or continued"));
			return CMD_ERROR_FAILED;
		}

		if( !__task_scheduler.sendSignal((pdiutil::task_id_t)pid, (signal_t)sig) ){
			m_terminal->putln();
			m_terminal->writeln_ro(RODT_ATTR("signal delivery failed"));
			return CMD_ERROR_FAILED;
		}

		return PDI_OK;
	}
};

#endif
