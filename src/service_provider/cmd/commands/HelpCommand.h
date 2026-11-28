/******************************** Help Command ********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 28th May 2026
******************************************************************************/

#ifndef _HELP_COMMAND_H_
#define _HELP_COMMAND_H_

#include "CommandCommon.h"

struct HelpCommand : public CommandBase {

	static constexpr uint8_t HELP_COL_NAME = 12;

	HelpCommand(){
		Clear();
		SetCommand(CMD_NAME_HELP);
		setArgs(RODT_ATTR(""), 0);
		setLongOption(RODT_ATTR(CMD_LONG_OPTION_JSON));
		setAcceptArgsOptions(true);
		setCmdOptionSeparator(CMD_OPTION_SEPERATOR_SPACE);
	}

	static void RegisterCommand(){
		CommandBase::RegisterCommand(CMD_NAME_HELP, [](void *arg)->void *{
			return pdiutil::safe_new<HelpCommand>();
		});
	}

	const char* getUsage() const override {
		return RODT_ATTR("help [--json]  list every registered command with a one-line usage");
	}

	pdi_err_t execute(cmd_term_inseq_t terminputaction){

		if(nullptr != m_terminal && longOptionGiven()){
			return writeCatalogue();
		}

		if(nullptr != m_terminal){
			m_terminal->putln();
			m_terminal->write_ro(RODT_ATTR("Registered commands ("));
			m_terminal->write((int32_t)CommandBase::CommandRegistry().size());
			m_terminal->writeln_ro(RODT_ATTR("):"));

			for (uint16_t i = 0; i < CommandBase::CommandRegistry().size(); i++){
				const char *cmdname = CommandBase::CommandRegistry()[i].cmdname;
				auto registrar = CommandBase::CommandRegistry()[i].cmdregistrar;

				m_terminal->write_ro(RODT_ATTR("  "));
				m_terminal->write(cmdname);
				// space-pad name to HELP_COL_NAME so descriptions align regardless
				// of terminal tab width; overflowing names still get one space gap.
				uint8_t nlen = (uint8_t)strlen(cmdname);
				if (nlen >= HELP_COL_NAME) {
					m_terminal->write_ro(RODT_ATTR(" "));
				} else {
					for (uint8_t j = nlen; j < HELP_COL_NAME; j++) m_terminal->write_ro(RODT_ATTR(" "));
				}

				// getUsage is a virtual, so we need a live instance to dispatch
				// on. Registry entries are factories — spin up a scratch command,
				// read its usage, delete it. Only runs on explicit `help` calls
				// so the transient heap churn is bounded and infrequent.
				const char *usage = nullptr;
				CommandBase *inst = nullptr;
				if (nullptr != registrar) {
					inst = (CommandBase*)registrar(nullptr);
					if (nullptr != inst) usage = inst->getUsage();
				}
				if (nullptr != usage) {
					m_terminal->write_ro(usage);
				}
				pdiutil::safe_delete(inst);
				m_terminal->writeln();
			}
		}

		return PDI_OK;
	}
private:

	/**
	 * Every registered command as a json array: its name, usage line, flag
	 * letters, most operands and whether it reads name=value pairs.
	 */
	pdi_err_t writeCatalogue(){

		m_terminal->putln();
		m_terminal->write("[");

		for (uint16_t i = 0; i < CommandBase::CommandRegistry().size(); i++){
			const char *cmdname = CommandBase::CommandRegistry()[i].cmdname;
			auto registrar = CommandBase::CommandRegistry()[i].cmdregistrar;
			CommandBase *inst = (nullptr != registrar) ? (CommandBase*)registrar(nullptr) : nullptr;

			if (0 != i) m_terminal->write(",");
			m_terminal->putln();
			m_terminal->write("{");
			bool first = true;
			jsonString(RODT_ATTR("name"), cmdname, first);
			if (nullptr != inst) {
				pdiutil::string usage = (nullptr != inst->getUsage()) ? CHARPTR_WRAP_RO(inst->getUsage()) : pdiutil::string();
				pdiutil::string flags = (nullptr != inst->m_argflags) ? CHARPTR_WRAP_RO(inst->m_argflags) : pdiutil::string();
				jsonString(RODT_ATTR("usage"), usage.c_str(), first);
				jsonString(RODT_ATTR("flags"), flags.c_str(), first);
				jsonNumber(RODT_ATTR("operands"), inst->m_argmax, first);
				jsonKey(RODT_ATTR("keyvalue"), first);
				m_terminal->write_ro(inst->m_argkeyvalue ? RODT_ATTR("true") : RODT_ATTR("false"));
			}
			m_terminal->write("}");
			pdiutil::safe_delete(inst);
			__i_dvc_ctrl.yield();
		}

		m_terminal->putln();
		m_terminal->write("]");
		return PDI_OK;
	}
};

#endif
