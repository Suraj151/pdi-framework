/*************************** Storage Controller ******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 1st June 2019
******************************************************************************/

#ifndef _WEB_SERVER_STORAGE_CONTROLLER_
#define _WEB_SERVER_STORAGE_CONTROLLER_

#include "Controller.h"
#include <webserver/pages/StorageListPage.h>
#ifdef ENABLE_AUTH_SERVICE
#include <service_provider/user/UserStoreService.h>
#endif

#define CURRENT_PATH_ATTRIBUTE	"?cp="

/**
 * StorageController class
 */
class StorageController : public Controller
{

public:
	/**
	 * StorageController constructor
	 */
	StorageController() : Controller("storage")
	{
	}

	/**
	 * StorageController destructor
	 */
	~StorageController()
	{
	}

	/**
	 * register storage controller
	 *
	 */
	void boot(void)
	{
		if (nullptr != this->m_route_handler)
		{
			this->m_route_handler->register_route(
				WEB_SERVER_STORAGE_LIST_ROUTE, [&]()
				{ this->handleStorageListRoute(); },
				AUTH_MIDDLEWARE);

			this->m_route_handler->register_route(
				WEB_SERVER_STORAGE_FILE_UPLOAD_ROUTE, [&]()
				{ this->handleStorageFileUploadRoute(); },
				AUTH_MIDDLEWARE);				

			this->m_route_handler->register_route(
				WEB_SERVER_STORAGE_FILE_LIST_ROUTE, [&]()
				{ this->handleStorageFileListRoute(); },
				AUTH_MIDDLEWARE);				

			this->m_route_handler->register_route(
				WEB_SERVER_STORAGE_FILE_DELETE_ROUTE, [&]()
				{ this->handleStorageFileDeleteRoute(); },
				AUTH_MIDDLEWARE);				
		}
		if (nullptr != this->m_web_resource->m_server)
		{
			this->m_web_resource->m_server->setStoragePath(__i_fs.getHomeDirectory());
		}
	}

	/**
	 * build storage html.
	 *
	 * @param	char*	_page
	 * @param	bool|false	_enable_flash
	 * @param	const char*|nullptr	_message
	 * @param	FLASH_MSG_TYPE|ALERT_SUCCESS	_alert_type
	 * @param	int|PAGE_HTML_MAX_SIZE	_max_size
	 */
	void build_storage_html(char *_page, bool _enable_flash = false, const char *_message = nullptr, FLASH_MSG_TYPE _alert_type = ALERT_SUCCESS, int _max_size = PAGE_HTML_MAX_SIZE)
	{
		if (nullptr == this->m_web_resource ||
			nullptr == this->m_web_resource->m_server ||
			nullptr == this->m_web_resource->m_db_conn)
		{
			return;
		}

		// memset(_page, 0, _max_size);
		concat_header_html( _page, true );
		strcat_ro(_page, WEB_SERVER_STORAGE_LIST_PAGE_TOP);
		CONTINUE_SEND_IN_CHUNK(_page);

		// Prepare the path to fetch
		pdiutil::string currentpath = __i_fs.getHomeDirectory();
		__i_fs.appendFileSeparator(currentpath);
		if(!this->m_web_resource->m_server->arg("cp").empty()){
			pdiutil::string cp = this->m_web_resource->m_server->arg("cp");
			__i_fs.updatePathNotations(cp.c_str(), currentpath);
			currentpath.replace("//", "/"); // avoid double file seperator in path
			__i_fs.appendFileSeparator(currentpath);
		}

		// pdiutil::vector<file_info_t> itemlist;
		// int resultCode = __i_fs.getDirFileList(currentpath.c_str(), itemlist);
		
		// if(!(resultCode < 0)){
		if(true){

			strcat_ro(_page, HTML_TABLE_OPEN_TAG);
			concat_id_attribute(_page, RODT_ATTR("strg-tbl"));
			concat_style_attribute(_page, RODT_ATTR("width:100%;margin-bottom:10px;"));
			strcat_ro(_page, HTML_TAG_CLOSE_BRACKET);
			CONTINUE_SEND_IN_CHUNK(_page);

			// char *_storage_table_heading[] = {"", "Name", "Size"};
			// concat_table_heading_row(_page, _storage_table_heading, 3, nullptr, nullptr, nullptr, RODT_ATTR("text-align:left"));

			// Add current pah and stat in row
			pdiutil::string stat;
			stat += pdiutil::to_string(__i_fs.getFreeSize(currentpath.c_str()));
			stat += (char*)CHARPTR_WRAP(" Bytes Free");
			char *_storage_path_row[] = {(char*)currentpath.c_str(), (char*)stat.c_str()};
			const char *_storage_path_row_colspan[] = {RODT_ATTR("4"), RODT_ATTR("3' class='num")};
			concat_table_data_row(_page, _storage_path_row, 2, RODT_ATTR("pth"), nullptr, nullptr, nullptr, _storage_path_row_colspan);
			CONTINUE_SEND_IN_CHUNK(_page);

			// Add empty row
			char *_storage_empty_row[] = {"&nbsp;"};
			const char *_storage_empty_row_colspan[] = {RODT_ATTR("7")};
			concat_table_data_row(_page, _storage_empty_row, 1, nullptr, nullptr, nullptr, nullptr, _storage_empty_row_colspan);

			// Add loader empty row
			pdiutil::string loaderdiv = CHARPTR_WRAP("<div id='ldr' class='ldr'></div>");
			char *_storage_loader_row[] = {(char*)loaderdiv.c_str()};
			concat_table_data_row(_page, _storage_loader_row, 1, nullptr, nullptr, nullptr, nullptr, _storage_empty_row_colspan);
			CONTINUE_SEND_IN_CHUNK(_page);

			// // Prepare temporary buffers
			// uint32_t filenamenavlen = strlen(WEB_SERVER_STORAGE_LIST_ROUTE) + strlen(CURRENT_PATH_ATTRIBUTE) + currentpath.length() + 2*FILE_NAME_MAX_SIZE + 100;
			// uint32_t tempbufferlen = max(filenamenavlen, (uint32_t)(max(strlen(SVG_ICON48_1416_PATH_FOLDER), strlen(SVG_ICON48_1216_PATH_FILE)) + 100));
			// char *tempbuffer = new char[tempbufferlen]; 
			// char *filenamenav = new char[filenamenavlen]; 

			// for (file_info_t item : itemlist) {

			// 	// avoid current directory
			// 	if( strcmp((const char*)item.m_name, ".") == 0 || strlen(_page) > (PAGE_HTML_MAX_SIZE - 500) ){
			// 		delete[] item.m_name;
			// 		continue;
			// 	}

			// 	// Build link element
			// 	memset(filenamenav, 0, filenamenavlen);
			// 	memset(tempbuffer, 0, tempbufferlen);
			// 	pdiutil::string _path = currentpath + item.m_name;
			// 	if( __i_fs.isDirectory(_path.c_str()) ){
			// 		strcat(tempbuffer, WEB_SERVER_STORAGE_LIST_ROUTE);
			// 		strcat(tempbuffer, CURRENT_PATH_ATTRIBUTE);
			// 	}
			// 	strncat(tempbuffer, _path.c_str(), _path.length());
			// 	concat_link_element(
			// 		filenamenav,
			// 		(const char*)tempbuffer,
			// 		(const char*)item.m_name
			// 	);

			// 	// Build svg element 
			// 	memset(tempbuffer, 0, tempbufferlen);
			// 	concat_svg_tag(
			// 		tempbuffer, 
			// 		item.m_type == FILE_TYPE_DIR ? SVG_ICON48_1416_PATH_FOLDER : SVG_ICON48_1216_PATH_FILE,
			// 		RODT_ATTR("margin-left:0;"),
			// 		item.m_type == FILE_TYPE_DIR ? RODT_ATTR("0 0 14 16") : RODT_ATTR("0 0 12 16"),
			// 		24,24
			// 	);

			// 	// Build table row and append
			// 	char filesize[16]; memset(filesize, 0, 16); Int64ToString(item.m_size, filesize, 15);
			// 	char *_storage_table_row_data[] = {
			// 		tempbuffer, 
			// 		filenamenav, 
			// 		filesize
			// 	};
			// 	concat_table_data_row(_page, _storage_table_row_data, 3, nullptr, nullptr, nullptr, nullptr);

			// 	// deallocates memory for items
			// 	delete[] item.m_name;
			// }

			// delete[] tempbuffer;
			// delete[] filenamenav;
			// itemlist.clear();
			
			strcat_ro(_page, HTML_TABLE_CLOSE_TAG);
		}

		strcat_ro(_page, WEB_SERVER_STORAGE_LIST_PAGE_BOTTOM_SCRIPT1);
		CONTINUE_SEND_IN_CHUNK(_page);
		strcat_ro(_page, WEB_SERVER_STORAGE_LIST_PAGE_ROW_SCRIPT);
		CONTINUE_SEND_IN_CHUNK(_page);
		strcat_ro(_page, WEB_SERVER_STORAGE_LIST_PAGE_BOTTOM_FORMS1);
		concat_csrf_input_html_tag(_page);
		CONTINUE_SEND_IN_CHUNK(_page);
		strcat_ro(_page, WEB_SERVER_STORAGE_LIST_PAGE_BOTTOM_FORMS2);
		concat_csrf_input_html_tag(_page);
		CONTINUE_SEND_IN_CHUNK(_page);
		strcat_ro(_page, WEB_SERVER_STORAGE_LIST_PAGE_BOTTOM_FORMS3);
		CONTINUE_SEND_IN_CHUNK(_page);
		strcat_ro(_page, WEB_SERVER_STORAGE_LIST_PAGE_BOTTOM_SCRIPT2);
		CONTINUE_SEND_IN_CHUNK(_page);

		if (_enable_flash)
			concat_flash_message_div(_page, nullptr != _message ? (char *)_message : HTML_SUCCESS_FLASH, _alert_type);
		strcat_ro(_page, WEB_SERVER_FOOTER_HTML);
		CONTINUE_SEND_IN_CHUNK(_page);
	}

	/**
	 * build and send storage list page.
	 */
	void handleStorageListRoute(void)
	{
		LogI("Handling Storage list route\n");

		if (nullptr == this->m_web_resource ||
			nullptr == this->m_web_resource->m_db_conn ||
			nullptr == this->m_web_resource->m_server)
		{
			return;
		}

		bool _is_error = this->m_web_resource->m_server->hasArg("err");
		pdiutil::string _message;

		if (_is_error)
		{
			pdiutil::string _err = this->m_web_resource->m_server->arg("err");
			_message = (_err == CHARPTR_WRAP("perm")) ? CHARPTR_WRAP("Permission denied.") : CHARPTR_WRAP("Operation failed.");
		}

		char *_page = pdiutil::safe_new_array<char>(PAGE_HTML_MAX_SIZE);
		if (nullptr == _page) return;

		BEGIN_SEND_IN_CHUNK(HTTP_RESP_OK, MIME_TYPE_TEXT_HTML, _page);
		this->build_storage_html(_page, _is_error, _is_error ? _message.c_str() : nullptr, ALERT_DANGER);
		END_SENDING_CHUNK();

		// this->m_web_resource->m_server->send(HTTP_RESP_OK, MIME_TYPE_TEXT_HTML, _page);
		pdiutil::safe_delete_array(_page);
	}

	/**
	 * append a failure reason to the redirect location so the list page can
	 * report it. only a denied permission is called out as such.
	 *
	 * @param	pdiutil::string&	_loc
	 * @param	pdi_err_t	_result
	 */
	void appendErrorToLocation(pdiutil::string &_loc, pdi_err_t _result)
	{
		_loc += (_loc.find('?') != pdiutil::string::npos) ? "&" : "?";
		_loc += CHARPTR_WRAP("err=");
		_loc += (PDI_ERR_PERM == _result) ? CHARPTR_WRAP("perm") : CHARPTR_WRAP("fail");
	}

	/**
	 * whether a path names a file staged for an upload bound for the directory,
	 * one entry directly inside that directory's staging directory.
	 *
	 * @param	const pdiutil::string&	_path
	 * @param	const pdiutil::string&	_dir
	 * @return	bool
	 */
	bool isStagedUpload(const pdiutil::string &_path, const pdiutil::string &_dir)
	{
		pdiutil::string stagingdir = __i_fs.getStagingDirectory(_dir.c_str());
		const char *tempdir = stagingdir.c_str();
		size_t dirlen = stagingdir.size();
		if( 0 == dirlen || _path.size() <= dirlen || 0 != strncmp(_path.c_str(), tempdir, dirlen) ){
			return false;
		}

		const char *name = _path.c_str() + dirlen;
		if( 0 == strcmp(name, ".") || 0 == strcmp(name, "..") ){
			return false;
		}
		for( size_t i = 0; 0 != name[i]; i++ ){
			if( FILE_SEPARATOR[0] == name[i] ){
				return false;
			}
		}
		return __i_fs.isFileExist(_path.c_str()) && !__i_fs.isDirectory(_path.c_str());
	}

	/**
	 * removes an upload's staged file once moved or refused, and the staging
	 * directory once nothing else is staged in it.
	 *
	 * @param	const pdiutil::string&	_path
	 * @param	const pdiutil::string&	_dir
	 */
	void dropStaging(const pdiutil::string &_path, const pdiutil::string &_dir)
	{
		pdiutil::string stagingdir = __i_fs.getStagingDirectory(_dir.c_str());
		__i_fs.beginPrivileged();
		if( __i_fs.isFileExist(_path.c_str()) ){
			__i_fs.deleteFile(_path.c_str());
		}
		if( stagingdir != __i_fs.getTempDirectory() ){
			pdiutil::vector<file_info_t> left;
			__i_fs.getDirFileList(stagingdir.c_str(), left);
			bool empty = true;
			for( uint32_t i = 0; i < left.size(); i++ ){
				const char *name = left[i].m_name;
				empty = empty && nullptr != name && (0 == strcmp(name, ".") || 0 == strcmp(name, ".."));
				pdiutil::safe_delete_array(left[i].m_name);
			}
			if( empty ){
				__i_fs.deleteDirectory(stagingdir.c_str());
			}
		}
		__i_fs.endPrivileged();
	}

	/**
	 * assign a freshly uploaded file to the logged in user.
	 *
	 * the staged file is created while the request body is parsed, before the
	 * session is known, so it lands owned by root and has to be handed over.
	 *
	 * @param	const char*	_path
	 */
	void claimUploadedFile(const char *_path)
	{
#ifdef ENABLE_AUTH_SERVICE
		__i_fs.beginPrivileged();
		__i_fs.setFileOwner(_path, SessionManager::getCurrentUid(), SessionManager::getCurrentGid());
		__i_fs.endPrivileged();
#endif
	}

	/**
	 * handle upload, build and send storage list page.
	 */
	void handleStorageFileUploadRoute(void)
	{
		LogI("Handling Storage file upload route\n");

		if (nullptr == this->m_web_resource ||
			nullptr == this->m_web_resource->m_db_conn ||
			nullptr == this->m_web_resource->m_server)
		{
			return;
		}

		pdiutil::string loc = WEB_SERVER_HOME_ROUTE;
		pdiutil::string currentdir;
		if(!this->m_web_resource->m_server->arg("loc").empty()){
			loc = this->m_web_resource->m_server->arg("loc");
			currentdir = loc;

			// Remove path uri and atributes to get current path
			currentdir.replace(WEB_SERVER_STORAGE_LIST_ROUTE, "");
			currentdir.replace(CURRENT_PATH_ATTRIBUTE, "");
			__i_fs.appendFileSeparator(currentdir);
		}

		if(this->m_web_resource->m_server->isPostRequest() && this->m_web_resource->m_server->hasArg("nf")){

			pdiutil::string nf = this->m_web_resource->m_server->arg("nf");

			// Move file to expected location
			if( currentdir.length() > 0 && __i_fs.isDirectory(currentdir.c_str()) && __i_fs.isFileExist(nf.c_str()) ){

				// prepare filepath in current directory
				pdiutil::string newfilepath = currentdir + __i_fs.basename(nf.c_str());

				// find new name if file already exist
				for (uint32_t i = 1; i < 1000; i++){

					if( !__i_fs.isFileExist(newfilepath.c_str()) ){
						break;
					}
					newfilepath = currentdir;
					newfilepath += '(' + pdiutil::to_string(i) + ')';
					newfilepath += __i_fs.basename(nf.c_str());
				}

				pdi_err_t _result = PDI_ERR_PERM;
				bool staged = this->isStagedUpload(nf, currentdir);
				if( staged && __i_fs.checkAccess(currentdir.c_str(), VfsFileSystemInterfaceImpl::VFS_ACCESS_W) ){
					__i_fs.beginPrivileged();
					_result = __i_fs.rename(nf.c_str(), newfilepath.c_str());
					__i_fs.endPrivileged();
				}

				if( PDI_OK == _result ){
					this->claimUploadedFile(newfilepath.c_str());
				}else{
					this->appendErrorToLocation(loc, _result);
				}
				if( staged ){
					this->dropStaging(nf, currentdir);
				}
			}
		}

		if(this->m_web_resource->m_server->isPostRequest() && this->m_web_resource->m_server->hasArg("nd")){

			pdiutil::string nd = this->m_web_resource->m_server->arg("nd");

			// Create folder to expected location
			if( currentdir.length() > 0 && __i_fs.isDirectory(currentdir.c_str()) && nd.length() > 0 ){

				// prepare folder path in current directory
				pdiutil::string newfolderpath = currentdir + nd.substr(0, FILE_NAME_MAX_SIZE);

				if ( !__i_fs.isDirExist(newfolderpath.c_str()) ){
					__i_fs.createDirectory(newfolderpath.c_str());
				}				
			}
		}

        this->m_web_resource->m_server->addHeader(CHARPTR_WRAP(HTTP_HEADER_KEY_LOCATION), loc);
        this->m_web_resource->m_server->send(HTTP_RESP_MOVED_PERMANENTLY);
	}


	/**
	 * build and send storage file list page.
	 */
	void handleStorageFileListRoute(void)
	{
		LogI("Handling Storage file list route\n");

		if (nullptr == this->m_web_resource ||
			nullptr == this->m_web_resource->m_db_conn ||
			nullptr == this->m_web_resource->m_server)
		{
			return;
		}

		// Prepare the path to fetch
		pdiutil::string currentpath = __i_fs.getHomeDirectory();
		__i_fs.appendFileSeparator(currentpath);
		if(!this->m_web_resource->m_server->arg("cp").empty()){
			pdiutil::string cp = this->m_web_resource->m_server->arg("cp");
			__i_fs.updatePathNotations(cp.c_str(), currentpath);
			currentpath.replace("//", "/"); // avoid double file seperator in path
			__i_fs.appendFileSeparator(currentpath);
		}

		pdiutil::vector<file_info_t> itemlist;
		int resultCode = __i_fs.getDirFileList(currentpath.c_str(), itemlist);

		// Prepare temporary buffers
		uint32_t tempbufferlen = pdistd::max(strlen(SVG_ICON48_1616_PATH_TRASH), pdistd::max(strlen(SVG_ICON48_1416_PATH_FOLDER), strlen(SVG_ICON48_1216_PATH_FILE))) + 100;
		char *tempbuffer = pdiutil::safe_new_array<char>(tempbufferlen);
		if (nullptr == tempbuffer) {
			for (file_info_t &item : itemlist) {
				pdiutil::safe_delete_array(item.m_name);
			}
			itemlist.clear();
			this->m_web_resource->m_server->send(HTTP_RESP_SERVICE_UNAVAILABLE);
			return;
		}

		pdiutil::string jsonresp = "{";
		jsonresp += CHARPTR_WRAP("\"dsvg\":\"");

		// Build folder svg element 
		memset(tempbuffer, 0, tempbufferlen);
		concat_svg_tag(
			tempbuffer, 
			SVG_ICON48_1416_PATH_FOLDER,
			RODT_ATTR("margin-left:0;"),
			RODT_ATTR("0 0 14 16"),
			24,24
		);

		jsonresp += tempbuffer;
		jsonresp += CHARPTR_WRAP("\",\"fsvg\":\"");

		// Build file svg element 
		memset(tempbuffer, 0, tempbufferlen);
		concat_svg_tag(
			tempbuffer, 
			SVG_ICON48_1216_PATH_FILE,
			RODT_ATTR("margin-left:0;"),
			RODT_ATTR("0 0 12 16"),
			24,24
		);

		jsonresp += tempbuffer;
		jsonresp += CHARPTR_WRAP("\",\"tsvg\":\"");

		// Build trash svg element 
		pdiutil::string _trash_colour_ro = CHARPTR_WRAP("#797979");
		memset(tempbuffer, 0, tempbufferlen);
		concat_svg_tag(
			tempbuffer, 
			SVG_ICON48_1616_PATH_TRASH,
			nullptr,
			nullptr,
			16,16, (char *)_trash_colour_ro.c_str()
		);

		jsonresp += tempbuffer;
		jsonresp += CHARPTR_WRAP("\",\"csrf\":\"");
		jsonresp += get_csrf_token();
		jsonresp += CHARPTR_WRAP("\",\"lst\":[");

		if(!(resultCode < 0)){

			for (file_info_t item : itemlist) {

				// avoid current directory
				if( strcmp((const char*)item.m_name, ".") == 0 ){
					pdiutil::safe_delete_array(item.m_name);
					continue;
				}

				// Build link element
				memset(tempbuffer, 0, tempbufferlen);
				pdiutil::string _path = currentpath + item.m_name;
				if( __i_fs.isDirectory(_path.c_str()) ){
					strcat(tempbuffer, WEB_SERVER_STORAGE_LIST_ROUTE);
					strcat(tempbuffer, CURRENT_PATH_ATTRIBUTE);
				}
				strncat(tempbuffer, _path.c_str(), _path.length());

				char permbuf[11];
				FilePermsToString(item.m_perms, item.m_type, permbuf);

				jsonresp += CHARPTR_WRAP("{\"n\":\"");
				__append_json_escaped(jsonresp, (const char*)item.m_name);
				jsonresp += CHARPTR_WRAP("\",\"s\":\"");
				jsonresp += pdiutil::to_string(item.m_size);
				jsonresp += CHARPTR_WRAP("\",\"t\":\"");
				jsonresp += item.m_type == FILE_TYPE_DIR ? "D":"F";
				jsonresp += CHARPTR_WRAP("\",\"p\":\"");
				jsonresp += permbuf;
#ifdef ENABLE_AUTH_SERVICE
				pdiutil::string owner, group;
				__user_store_service.resolveOwnerNames(item.m_uid, item.m_gid, owner, group);
				jsonresp += CHARPTR_WRAP("\",\"o\":\"");
				__append_json_escaped(jsonresp, owner.c_str());
				jsonresp += CHARPTR_WRAP("\",\"g\":\"");
				__append_json_escaped(jsonresp, group.c_str());
#endif
				jsonresp += CHARPTR_WRAP("\",\"l\":\"");
				__append_json_escaped(jsonresp, tempbuffer);
				jsonresp += CHARPTR_WRAP("\"},");

				// deallocates memory for items
				pdiutil::safe_delete_array(item.m_name);
			}

			if( !jsonresp.empty() && ',' == jsonresp.back() ){
				jsonresp.pop_back();
			}
			itemlist.clear();
		}

		pdiutil::safe_delete_array(tempbuffer);
		jsonresp += CHARPTR_WRAP("]}");

		this->m_web_resource->m_server->send(HTTP_RESP_OK, MIME_TYPE_APPLICATION_JSON, jsonresp.c_str());
	}

	/**
	 * handle delete, build and send storage list page.
	 */
	void handleStorageFileDeleteRoute(void)
	{
		LogI("Handling Storage file delete route\n");

		if (nullptr == this->m_web_resource ||
			nullptr == this->m_web_resource->m_db_conn ||
			nullptr == this->m_web_resource->m_server)
		{
			return;
		}

		pdiutil::string loc = WEB_SERVER_HOME_ROUTE;
		if(this->m_web_resource->m_server->isPostRequest() && !this->m_web_resource->m_server->arg("df").empty()){

			pdiutil::string df = this->m_web_resource->m_server->arg("df");
			pdiutil::string currentdir;

			if(!this->m_web_resource->m_server->arg("loc").empty()){
				loc = this->m_web_resource->m_server->arg("loc");
				currentdir = loc;

				// Remove path uri and atributes to get current path
				currentdir.replace(WEB_SERVER_STORAGE_LIST_ROUTE, "");
				currentdir.replace(CURRENT_PATH_ATTRIBUTE, "");
				__i_fs.appendFileSeparator(currentdir);
			}

			// Move file to expected location
			if( currentdir.length() > 0 && __i_fs.isDirectory(currentdir.c_str()) && 
				(__i_fs.isFileExist(df.c_str()) || __i_fs.isDirExist(df.c_str())) ){

				// delete file/dir
				pdi_err_t _result = PDI_OK;
				if( __i_fs.isDirectory(df.c_str()) ){
					_result = __i_fs.deleteDirectory(df.c_str());
				}else{
					_result = __i_fs.deleteFile(df.c_str());
				}

				if( PDI_OK != _result ){
					this->appendErrorToLocation(loc, _result);
				}
			}
		}

        this->m_web_resource->m_server->addHeader(CHARPTR_WRAP(HTTP_HEADER_KEY_LOCATION), loc);
        this->m_web_resource->m_server->send(HTTP_RESP_MOVED_PERMANENTLY);
	}

};

#endif
