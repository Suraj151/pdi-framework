/******************************* Mkdir Command ********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 1st June 2019
******************************************************************************/

#ifndef _MKDIR_COMMAND_H_
#define _MKDIR_COMMAND_H_

#include "CommandCommon.h"

#ifdef ENABLE_STORAGE_SERVICE
/**
 * mkdir command — create a directory.
 * e.g. mkdir <dir_name>
 */
struct MkdirCommand : public CommandBase {

	MkdirCommand(){
		Clear();
		SetCommand(CMD_NAME_MKDIR);
		setArgs(RODT_ATTR(""), 1);
		setAcceptArgsOptions(true);
	}

	static void RegisterCommand(){
		CommandBase::RegisterCommand(CMD_NAME_MKDIR, [](void *arg)->void *{
			return pdiutil::safe_new<MkdirCommand>();
		});
	}

	const char* getUsage() const override {
		return RODT_ATTR("mkdir <dir>  create directory (no spaces in name)");
	}

#ifdef ENABLE_AUTH_SERVICE
	bool needauth() override { return true; }
#endif

	pdi_err_t execute(cmd_term_inseq_t terminputaction){

#ifdef ENABLE_AUTH_SERVICE
		if( needauth() && !__auth_service.getAuthorized()){
			return CMD_ERROR_PERM;
		}
#endif

		pdi_err_t result = PDI_OK;

		if(nullptr != m_terminal){
			CommandOption *cmdoptn = &m_options[0];
			pdiutil::string dirname = resolveArgPath(cmdoptn);
			if( !dirname.empty() ){
				__strip_trailing(dirname, FILE_SEPARATOR[0]);
				if( dirname.empty() ){
					dirname = FILE_SEPARATOR;
				}
				pdiutil::string::size_type slash = dirname.find_last_of(FILE_SEPARATOR);
				pdiutil::string parent = ( pdiutil::string::npos == slash || 0 == slash ) ? pdiutil::string(FILE_SEPARATOR) : dirname.substr(0, slash);
				int bStatus = ( __i_fs.isDirExist(dirname.c_str()) || __i_fs.isFileExist(dirname.c_str()) ) ?
					PDI_ERR_EXISTS : ( !__i_fs.isDirExist(parent.c_str()) ? STORAGE_ERROR_NO_ENTRY : __i_fs.createDirectory(dirname.c_str()) );
				if (bStatus < 0) {
					result = CMD_ERROR_FAILED;
					m_terminal->putln();
					writeFailure(RODT_ATTR("Failed to create directory: "), dirname.c_str(), (int32_t)bStatus);
				}
			}else{
				result = CMD_ERROR_INVAL;
			}
		}

		return result;
	}
};
#endif


#endif
