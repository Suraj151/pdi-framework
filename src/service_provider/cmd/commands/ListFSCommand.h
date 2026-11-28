/*************************** List File System Command *************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 1st June 2019
******************************************************************************/

#ifndef _LIST_FILE_SYSTEM_COMMAND_H_
#define _LIST_FILE_SYSTEM_COMMAND_H_

#include "CommandCommon.h"
#include <service_provider/time/TimeServiceProvider.h>
#include <utility/DataTypeConversions.h>
#include <interface/pdi/middlewares/iNtpInterface.h>
#if defined(ENABLE_AUTH_SERVICE) && defined(ENABLE_STORAGE_SERVICE)
#include <service_provider/user/UserStoreService.h>
#endif

#ifdef ENABLE_STORAGE_SERVICE
/**
 * list file system command
 * 
 * e.g. if we want to list the files & directories in the current directory, we can execute command as below
 * ls
 */
struct ListFSCommand : public CommandBase {

	/* Constructor */
	ListFSCommand(){
		Clear();
		SetCommand(CMD_NAME_LS);
		setArgs(RODT_ATTR("lah"), 1);
		setLongOption(RODT_ATTR(CMD_LONG_OPTION_JSON));
		setAcceptArgsOptions(true);
		setCmdOptionSeparator(CMD_OPTION_SEPERATOR_SPACE);
	}

	/**
     * @brief Register the command.
     */
    static void RegisterCommand(){
		CommandBase::RegisterCommand(CMD_NAME_LS, [](void *arg)->void *{
			return pdiutil::safe_new<ListFSCommand>();
		});
	}

	const char* getUsage() const override {
		return RODT_ATTR("ls [-l] [-a] [-h] [--json] [<path>]  list names (-l long rows, -a names starting with '.', -h sizes as 1.5K)");
	}

#ifdef ENABLE_AUTH_SERVICE
	/* override the necesity of required permission */
	bool needauth() override { return true; }
#endif

	/* execute command with provided options */
	pdi_err_t execute(cmd_term_inseq_t terminputaction){

#ifdef ENABLE_AUTH_SERVICE
		// return in case authentication needed and not authorized yet
		if( needauth() && !__auth_service.getAuthorized()){
			return CMD_ERROR_PERM;
		}
#endif

		pdi_err_t result = PDI_OK;

		if(nullptr != m_terminal){

			// Optional positional arg: resolve against PWD; missing → PWD itself.
			CommandOption *cmdoptn = nullptr;
			bool longrows = false, hidden = false, human = false;
			for( uint8_t i = 0; i < CMD_OPTION_MAX; i++ ){
				CommandOption *opt = &m_options[i];
				if( !optionGiven(opt) ){
					break;
				}
				if( isLongOption(opt->optionval, opt->optionvalsize) ){
					continue;
				}
				if( opt->optionvalsize > 1 && '-' == opt->optionval[0] ){
					for( int16_t c = 1; c < opt->optionvalsize; c++ ){
						longrows = longrows || ('l' == opt->optionval[c]);
						hidden = hidden || ('a' == opt->optionval[c]);
						human = human || ('h' == opt->optionval[c]);
					}
				}else if( nullptr == cmdoptn ){
					cmdoptn = opt;
				}
			}
			pdiutil::string target = (nullptr != cmdoptn) ? resolveArgPath(cmdoptn) : pdiutil::string();
			if( target.empty() ){
				target = SessionManager::getPWD();
			}

			pdiutil::vector<file_info_t> itemlist;
			int resultCode = 0;
			bool onefile = false;
			if( __i_fs.isFileExist(target.c_str()) && !__i_fs.isDirectory(target.c_str()) ){
				onefile = true;
				bool typed = ( nullptr != cmdoptn && nullptr != cmdoptn->optionval && cmdoptn->optionvalsize > 0 );
				pdiutil::string shown = typed ? pdiutil::string(cmdoptn->optionval, cmdoptn->optionvalsize) : target;
				resultCode = addEntry(target.c_str(), shown.c_str(), itemlist);
			}else{
				resultCode = __i_fs.getDirFileList(target.c_str(), itemlist);
				if( resultCode >= 0 ){
					addDotEntries(target, itemlist);
				}
			}

			m_terminal->putln();

			if(resultCode < 0){
				result = CMD_ERROR_FAILED;
				writeFailure(RODT_ATTR(CMD_MSG_FAILED), target.c_str(), (int32_t)resultCode);
			}

			if( !hidden && !onefile ){
				dropHidden(itemlist);
			}

			if( longOptionGiven() ){
				writeJson(itemlist);
				for (uint16_t i = 0; i < itemlist.size(); i++) {
					pdiutil::safe_delete_array(itemlist[i].m_name);
				}
				itemlist.clear();
				return result;
			}

			if( !longrows ){
				if( resultCode >= 0 ){
					m_terminal->putln();
				}
				printNames(itemlist);
				for (uint16_t i = 0; i < itemlist.size(); i++) {
					pdiutil::safe_delete_array(itemlist[i].m_name);
				}
				itemlist.clear();
				return result;
			}

			// m_terminal->write_ro(RODT_ATTR("Used : "));
			// m_terminal->write((int64_t)__i_fs.getUsedSize());
			// m_terminal->write_ro(RODT_ATTR(", Free : "));
			// m_terminal->writeln((int64_t)__i_fs.getFreeSize());
			m_terminal->putln();

			// Current local year, computed once, used to pick between
			// "%b %d %H:%M" (same year) and "%b %d  %Y" (different year) —
			// matches GNU coreutils' `ls -l` display policy.
			uint32_t nowLocal = __i_ntp.is_valid_ntptime()
				? __time_service.localTime((uint32_t)__i_ntp.get_ntp_time())
				: 0;
			char nowYear[5];
			EpochToDateTimeString(nowLocal, nowYear, sizeof(nowYear), "%Y");

			pdiutil::vector<pdiutil::string> owners;
			pdiutil::vector<pdiutil::string> groups;
			uint32_t ownerwidth = 0, groupwidth = 0, sizewidth = 1;
			for (file_info_t &item : itemlist) {
				pdiutil::string owner, group;
				ownerOf(item, owner, group);
				ownerwidth = pdistd::max(ownerwidth, (uint32_t)owner.size());
				groupwidth = pdistd::max(groupwidth, (uint32_t)group.size());
				char sizebuf[24];
				sizeText(item.m_size, human, sizebuf, sizeof(sizebuf));
				sizewidth = pdistd::max(sizewidth, (uint32_t)strlen(sizebuf));
				owners.push_back(owner);
				groups.push_back(group);
			}

			for (uint16_t i = 0; i < itemlist.size(); i++) {
				bool named = (i < owners.size() && i < groups.size());
				printRow(itemlist[i], nowYear, named ? owners[i].c_str() : "", ownerwidth,
						 named ? groups[i].c_str() : "", groupwidth, sizewidth, human);
				// deallocates memory for items
				pdiutil::safe_delete_array(itemlist[i].m_name);
			}

			itemlist.clear();
		}

		return result;
	}

private:

	/**
	 * The entries as a json array: name, type, size in bytes, octal mode, owner,
	 * group and the modify time in seconds since the epoch, 0 when unknown.
	 */
	void writeJson(const pdiutil::vector<file_info_t> &items){
		m_terminal->write("[");
		for( uint16_t i = 0; i < items.size(); i++ ){
			if( 0 != i ) m_terminal->write(",");
			m_terminal->putln();
			m_terminal->write("{");
			bool first = true;
			jsonString(RODT_ATTR("name"), items[i].m_name, first);
			const char *type = (FILE_TYPE_DIR == items[i].m_type) ? RODT_ATTR("directory")
							 : (FILE_TYPE_CHR == items[i].m_type) ? RODT_ATTR("character")
							 : (FILE_TYPE_BLK == items[i].m_type) ? RODT_ATTR("block")
							 : (FILE_TYPE_LINK == items[i].m_type) ? RODT_ATTR("link") : RODT_ATTR("file");
			pdiutil::string typetext = CHARPTR_WRAP_RO(type);
			jsonString(RODT_ATTR("type"), typetext.c_str(), first);
			jsonNumber(RODT_ATTR("size"), (int64_t)items[i].m_size, first);
			char mode[8];
			mode[0] = '0';
			mode[1] = (char)('0' + ((items[i].m_perms >> 6) & 7));
			mode[2] = (char)('0' + ((items[i].m_perms >> 3) & 7));
			mode[3] = (char)('0' + (items[i].m_perms & 7));
			mode[4] = 0;
			jsonString(RODT_ATTR("mode"), mode, first);
			jsonNumber(RODT_ATTR("uid"), (int64_t)items[i].m_uid, first);
			jsonNumber(RODT_ATTR("gid"), (int64_t)items[i].m_gid, first);
			jsonNumber(RODT_ATTR("mtime"), (int64_t)items[i].m_mtime, first);
			m_terminal->write("}");
		}
		m_terminal->putln();
		m_terminal->write("]");
	}


	/**
	 * Adds one listing row for the path under the name given; 0, or the error that
	 * kept it out.
	 */
	int addEntry(const char *path, const char *name, pdiutil::vector<file_info_t> &itemlist){
		file_info_t meta;
		memset(&meta, 0, sizeof(meta));
		pdi_err_t got = __i_fs.getFileMeta(path, meta);
		if( 0 != got ){
			return got;
		}
		uint32_t namelen = (uint32_t)strlen(name);
		meta.m_name = pdiutil::safe_new_array<char>(namelen + 1);
		if( nullptr == meta.m_name ){
			return PDI_ERR_NO_MEM;
		}
		memcpy(meta.m_name, name, namelen + 1);
		itemlist.push_back(meta);
		return 0;
	}

	/**
	 * Puts the . and .. rows at the head of a directory's listing when its filesystem
	 * did not give them.
	 */
	void addDotEntries(const pdiutil::string &dir, pdiutil::vector<file_info_t> &itemlist){
		for( uint16_t i = 0; i < itemlist.size(); i++ ){
			if( nullptr != itemlist[i].m_name && 0 == strcmp(itemlist[i].m_name, ".") ){
				return;
			}
		}

		size_t cut = dir.size();
		while( cut > 1 && FILE_SEPARATOR[0] == dir[cut - 1] ) cut--;
		while( cut > 0 && FILE_SEPARATOR[0] != dir[cut - 1] ) cut--;
		pdiutil::string parent = (cut > 1) ? dir.substr(0, cut - 1) : pdiutil::string(FILE_SEPARATOR);

		pdiutil::vector<file_info_t> dots;
		if( 0 == addEntry(dir.c_str(), ".", dots) && 0 == addEntry(parent.c_str(), "..", dots) ){
			itemlist.insert(itemlist.begin(), dots.begin(), dots.end());
			return;
		}
		for( uint16_t i = 0; i < dots.size(); i++ ){
			pdiutil::safe_delete_array(dots[i].m_name);
		}
	}

	/**
	 * Takes out the entries whose name starts with '.', which only -a shows.
	 */
	void dropHidden(pdiutil::vector<file_info_t> &itemlist){
		uint16_t kept = 0;
		for( uint16_t i = 0; i < itemlist.size(); i++ ){
			if( nullptr != itemlist[i].m_name && '.' == itemlist[i].m_name[0] ){
				pdiutil::safe_delete_array(itemlist[i].m_name);
				continue;
			}
			itemlist[kept++] = itemlist[i];
		}
		while( itemlist.size() > kept ){
			itemlist.pop_back();
		}
	}

	/**
	 * Writes the names alone: down columns as wide as the longest name across
	 * LS_LINE_WIDTH on the terminal, one per line into a pipe or a file.
	 */
	void printNames(const pdiutil::vector<file_info_t> &itemlist){
		uint16_t count = (uint16_t)itemlist.size();
		if( 0 == count ){
			return;
		}
		session_t *session = SessionManager::current();
		bool onterminal = ( nullptr != session && m_terminal == session->m_terminal );
		uint32_t widest = 1;
		for( uint16_t i = 0; i < count; i++ ){
			uint32_t len = ( nullptr != itemlist[i].m_name ) ? (uint32_t)strlen(itemlist[i].m_name) : 0;
			widest = pdistd::max(widest, len);
		}
		uint32_t columns = onterminal ? (uint32_t)LS_LINE_WIDTH / (widest + 2) : 1;
		columns = pdistd::max(columns, (uint32_t)1);
		uint32_t rows = (count + columns - 1) / columns;
		for( uint32_t r = 0; r < rows; r++ ){
			for( uint32_t c = 0; c < columns; c++ ){
				uint32_t at = c * rows + r;
				if( at >= count ){
					break;
				}
				const char *name = ( nullptr != itemlist[at].m_name ) ? itemlist[at].m_name : "";
				bool last = ( c + 1 == columns ) || ( (c + 1) * rows + r >= count );
				if( last ){
					m_terminal->write(name);
				}else{
					m_terminal->write_column(name, widest + 1, false);
				}
			}
			m_terminal->putln();
		}
	}

	/**
	 * A size as ls shows it: whole bytes, or with -h a short form such as 1.5K
	 * from 1024 bytes up.
	 */
	void sizeText(uint64_t size, bool human, char *out, uint8_t outsize){
		if( human && size >= 1024 ){
			BytesToSizeString(size, true, out, outsize);
		}else{
			Uint64ToString(size, out, outsize - 1, 0);
		}
	}

	/**
	 * The owner and group names of an entry, or their ids where names are not kept.
	 */
	void ownerOf(const file_info_t &item, pdiutil::string &owner, pdiutil::string &group){
#if defined(ENABLE_AUTH_SERVICE) && defined(ENABLE_STORAGE_SERVICE)
		__user_store_service.resolveOwnerNames(item.m_uid, item.m_gid, owner, group);
#else
		owner = pdiutil::to_string((uint32_t)item.m_uid);
		group = pdiutil::to_string((uint32_t)item.m_gid);
#endif
	}

	/**
	 * Writes one row the way ls -l does: mode, owner, group, size, time, name, each
	 * column as wide as its widest entry in the listing.
	 */
	void printRow(const file_info_t &item, const char *nowYear, const char *owner, uint32_t ownerwidth,
				  const char *group, uint32_t groupwidth, uint32_t sizewidth, bool human){
		char permbuf[12];
		FilePermsToString(item.m_perms, item.m_type, permbuf);
		permbuf[10] = ' ';
		permbuf[11] = '\0';
		m_terminal->write(permbuf);

		m_terminal->write_column(owner, ownerwidth, false);
		m_terminal->write_column(group, groupwidth, false);

		char sizebuf[24];
		sizeText(item.m_size, human, sizebuf, sizeof(sizebuf));
		m_terminal->write_column(sizebuf, sizewidth, true);

		char tsbuf[16];

		// Mtime column, ls-style: shift UTC by TZ then pick fmt by year.
		uint32_t mtimeLocal = item.m_mtime ? __time_service.localTime(item.m_mtime) : 0;
		char mYear[5];
		EpochToDateTimeString(mtimeLocal, mYear, sizeof(mYear), "%Y");
		const char* mfmt = __are_arrays_equal(mYear, nowYear, 4)
			? "%b %d %H:%M" : "%b %d  %Y";
		EpochToDateTimeString(mtimeLocal, tsbuf, sizeof(tsbuf), mfmt);
		m_terminal->write(tsbuf);
		m_terminal->write(' ');

		m_terminal->writeln(item.m_name);
	}
};
#endif


#endif
