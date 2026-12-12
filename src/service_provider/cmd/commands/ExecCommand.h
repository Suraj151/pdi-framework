/********************************** Exec Command *******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 18th July 2026
******************************************************************************/
#ifndef _EXEC_COMMAND_H_
#define _EXEC_COMMAND_H_

#include "CommandCommon.h"

#if defined(ENABLE_PROGRAM_EXEC)

#include <interface/pdi/impl/modules/exec/ProgramProcess.h>

struct ExecCommand : public CommandBase {

	ExecCommand(){
		Clear();
		SetCommand(CMD_NAME_EXEC);
		setArgs(nullptr, CMD_OPTION_MAX);
		setAcceptArgsOptions(true);
		setCmdOptionSeparator(CMD_OPTION_SEPERATOR_SPACE);
	}

	/**
	 * Put the command in the registry under its name.
	 */
	static void RegisterCommand(){
		CommandBase::RegisterCommand(CMD_NAME_EXEC, [](void *arg)->void *{
			return pdiutil::safe_new<ExecCommand>();
		});
	}

	/**
	 * The one line the help listing and every argument error print.
	 */
	const char* getUsage() const override {
		return RODT_ATTR("exec <file> [args]  load a program image and run it in background");
	}

#ifdef ENABLE_AUTH_SERVICE
	/**
	 * Running arbitrary code is privileged, so a session must be logged in.
	 */
	bool needauth() override { return true; }
#endif

	/**
	 * Report a failure and the detail that caused it, which every message shares.
	 */
	pdi_err_t fail(const char *_msg, const char *_detail = nullptr){
		m_terminal->putln();
		m_terminal->write_ro(_msg);
		if( nullptr != _detail ) m_terminal->write(_detail);
		return CMD_ERROR_FAILED;
	}

	/**
	 * Start the program at the path on a task of its own, the words after the
	 * path given to it as its arguments.
	 */
	pdi_err_t execute(cmd_term_inseq_t terminputaction){

#ifdef ENABLE_AUTH_SERVICE
		if( needauth() && !__auth_service.getAuthorized() ){
			return CMD_ERROR_PERM;
		}
#endif

		if( nullptr == m_terminal ) return CMD_ERROR_NOTTY;

#ifdef ENABLE_AUTH_SERVICE
		if( !SessionManager::isRoot() ){
			m_terminal->putln();
			m_terminal->writeln_ro(RODT_ATTR(CMD_MSG_ROOT_REQUIRED));
			return CMD_ERROR_PERM;
		}
#endif

		if( nullptr == getProgramLoader() ){
			return fail(RODT_ATTR("This device cannot load programs"));
		}

		pdiutil::string progfile = resolveArgPath(&m_options[0]);

		if( progfile.empty() ){
			m_terminal->putln();
			m_terminal->write_ro(RODT_ATTR("Usage: "));
			m_terminal->write_ro(getUsage());
			return CMD_ERROR_INVAL;
		}

		pdiutil::string words[CMD_OPTION_MAX];
		const char *argv[CMD_OPTION_MAX];
		int argc = 0;
		argv[argc++] = progfile.c_str();
		for( uint8_t i = 1; i < CMD_OPTION_MAX; i++ ){
			if( nullptr != m_options[i].optionval && m_options[i].optionvalsize > 0 ){
				words[i] = pdiutil::string(m_options[i].optionval, m_options[i].optionvalsize);
				argv[argc++] = words[i].c_str();
			}
		}

		pdiutil::task_id_t pid = -1;
		int32_t err = programSpawn(progfile.c_str(), argc, argv, nullptr, false, pid, [this]( pdiutil::task_id_t _id ){
			m_terminal->putln();
			m_terminal->write_ro(RODT_ATTR("Started : pid "));
			m_terminal->write((int32_t)_id);
		});

		if( PDI_ERR_NOT_FOUND == err ){
			return fail(RODT_ATTR("No such file: "), progfile.c_str());
		}
		if( PDI_ERR_IO == err ){
			return fail(RODT_ATTR("Failed to read program file: "), progfile.c_str());
		}
		if( PDI_ERR_INVALID_ARG == err ){
			return fail(RODT_ATTR("Not a loadable program: "), progfile.c_str());
		}
		if( PDI_ERR_NO_MEM == err ){
			m_terminal->putln();
			m_terminal->write_ro(RODT_ATTR("Out of memory: need "));
			m_terminal->write((uint32_t)__i_fs.getFileSize(progfile.c_str()));
			m_terminal->write_ro(RODT_ATTR(" bytes, free heap "));
			m_terminal->write((uint32_t)__i_dvc_ctrl.get_free_heap());
			return CMD_ERROR_FAILED;
		}
		if( PDI_OK != err ){
			m_terminal->putln();
			m_terminal->write_ro(RODT_ATTR("Failed to start program, err: "));
			m_terminal->write((int32_t)err);
			return CMD_ERROR_FAILED;
		}
		return PDI_OK;
	}
};

#endif

#endif
