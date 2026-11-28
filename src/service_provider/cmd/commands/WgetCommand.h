/******************************** Wget Command ********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 10th Sep 2026
******************************************************************************/

#ifndef _WGET_COMMAND_H_
#define _WGET_COMMAND_H_

#include "CommandCommon.h"

#if defined(ENABLE_HTTP_CLIENT) && defined(ENABLE_STORAGE_SERVICE)

#include <transports/http/HTTPClient.h>

/**
 * wget command
 * e.g. if we want to download a resource to a file, we can execute command as below
 * wget <file_path> <url>
 * the path may name a directory or be left out, in which case the file is taken
 * into the working directory under the name the url ends with
 */
struct WgetCommand : public CommandBase {

	/* Constructor */
	WgetCommand(){
		Clear();
		SetCommand(CMD_NAME_WGET);
		setArgs(RODT_ATTR(""), 2);
		setAcceptArgsOptions(true);
		setCmdOptionSeparator(CMD_OPTION_SEPERATOR_SPACE);
		m_streaming = false;
		m_waketask = -1;
		m_chunk = nullptr;
		m_handle = PDI_ERR_NOT_SUPPORTED;
		m_tailnext = 0;
		resetTransfer();
	}

	~WgetCommand(){
		stopRunningInBackground();
	}

	/**
     * @brief Register the command.
     */
    static void RegisterCommand(){
		CommandBase::RegisterCommand(CMD_NAME_WGET, [](void *arg)->void *{
			return pdiutil::safe_new<WgetCommand>();
		});
	}

	const char* getUsage() const override {
		return RODT_ATTR("wget [path] <url>  download a http/https url to a file");
	}

#ifdef ENABLE_AUTH_SERVICE
	/* override the necesity of required permission */
	bool needauth() override { return true; }
#endif

	bool holdsInput() override {
		return m_streaming;
	}

	void keepLineTail(const pdiutil::string &line, uint16_t next) override {
		m_tail = line;
		m_tailnext = next;
	}

	bool takeLineTail(pdiutil::string &line, uint16_t &next) override {
		if( m_tail.empty() ){
			return false;
		}
		line = m_tail;
		next = m_tailnext;
		m_tail.clear();
		return true;
	}

	/**
	 * Abandons a download still under way: the transfer is cancelled and the
	 * partial file removed under the identity of the session that started it
	 */
	bool stopRunningInBackground() override {
		__task_scheduler.clearTimeout(m_waketask);
		m_waketask = -1;
		if( m_streaming ){
			m_streaming = false;
			Http_Client *http = Http_Client::GetStaticInstance();
			if( nullptr != http ){
				http->CancelAsyncStream();
			}
			closeOutput();
			session_t *previous = SessionManager::current();
			if( nullptr != m_owner ){
				SessionManager::setCurrent(m_owner);
			}
			__i_fs.deleteFile(m_dest.c_str());
			SessionManager::setCurrent(previous);
		}
		closeOutput();
		pdiutil::safe_delete_array(m_chunk);
		return CommandBase::stopRunningInBackground();
	}

	/* execute command with provided options */
	pdi_err_t execute(cmd_term_inseq_t terminputaction){

#ifdef ENABLE_AUTH_SERVICE
		// return in case authentication needed and not authorized yet
		if( needauth() && !__auth_service.getAuthorized()){
			return CMD_ERROR_PERM;
		}
#endif

		if( m_streaming ){
			if( CMD_TERM_INSEQ_CTRL_C == terminputaction || CMD_TERM_INSEQ_CTRL_Z == terminputaction ){
				stopRunningInBackground();
				return CMD_ERROR_CANCELED;
			}
			return pumpStream();
		}

		pdi_err_t result = PDI_OK;

		if(nullptr != m_terminal){
			// Get first option which may be the destination path and second option
			// which must be the url. a lone option is the url itself
			CommandOption *cmdoptn1 = &m_options[0];
			CommandOption *cmdoptn2 = &m_options[1];
			bool hasfirst = ( nullptr != cmdoptn1 && nullptr != cmdoptn1->optionval && cmdoptn1->optionvalsize > 0 );
			bool hassecond = ( nullptr != cmdoptn2 && nullptr != cmdoptn2->optionval && cmdoptn2->optionvalsize > 0 );

			if( hasfirst ){

				CommandOption *urloptn = hassecond ? cmdoptn2 : cmdoptn1;
				CommandOption *pathoptn = hassecond ? cmdoptn1 : nullptr;

				pdiutil::string url;
				url.append(urloptn->optionval, (pdiutil::string::size_type)urloptn->optionvalsize);

				bool validurl = false;
				pdiutil::string urlname;
				{
					http_req_t probe;
					validurl = probe.init(url.c_str());
					urlname = fileNameFromUri(probe.uri);
				}

				if( !validurl ){

					result = CMD_ERROR_INVAL;
					m_terminal->putln();
					m_terminal->writeln_ro(RODT_ATTR("not a http or https url"));

				}else{

					pdiutil::string destpath = resolveDestPath(pathoptn, urlname);

					if( destpath.empty() ){

						result = CMD_ERROR_INVAL;
						m_terminal->putln();
						m_terminal->writeln_ro(RODT_ATTR("url names no file, give a path"));

					}else if( !destNameFits(destpath) ){

						result = CMD_ERROR_INVAL;
						m_terminal->putln();
						m_terminal->write_ro(RODT_ATTR("file name is longer than "));
						m_terminal->write((int32_t)FILE_NAME_MAX_SIZE);
						m_terminal->write_ro(RODT_ATTR(", give a shorter path in argument"));

					}else{

						result = downloadTo(url, destpath);
					}
				}
			}else{
				result = CMD_ERROR_INVAL;
			}
		}

		return result;
	}

protected:

	/**
	 * The file name the url's path ends with, taken without any query or
	 * fragment. Empty where the url names no file of its own.
	 */
	pdiutil::string fileNameFromUri(const char *uri){

		pdiutil::string name;

		if( nullptr == uri ){
			return name;
		}

		int16_t len = (int16_t)strlen(uri);
		int16_t end = 0;
		while( end < len && '?' != uri[end] && '#' != uri[end] ){
			end++;
		}

		int16_t start = end;
		while( start > 0 && FILE_SEPARATOR[0] != uri[start-1] ){
			start--;
		}

		if( start < end ){
			name.append(uri + start, (pdiutil::string::size_type)(end - start));
		}

		return name;
	}

	/**
	 * Where the download lands, joining the url's own name onto a directory
	 * argument or onto the working directory when no path is given.
	 */
	pdiutil::string resolveDestPath(const CommandBase::CommandOption *pathoptn, const pdiutil::string &urlname){

		if( nullptr == pathoptn ){
			return resolveArgPathStr(urlname.c_str(), (int16_t)urlname.size());
		}

		pdiutil::string destpath = resolveArgPath(pathoptn);

		if( !destpath.empty() && __i_fs.isDirExist(destpath.c_str()) ){

			if( urlname.empty() ){
				return pdiutil::string();
			}

			__i_fs.appendFileSeparator(destpath);
			destpath.append(urlname);
		}

		return destpath;
	}

	/**
	 * Whether the name the path ends with is one the filesystem can hold, so an
	 * oversized name is refused before anything is fetched.
	 */
	bool destNameFits(const pdiutil::string &destpath){

		pdiutil::string::size_type at = destpath.find_last_of(FILE_SEPARATOR[0]);
		pdiutil::string::size_type start = (pdiutil::string::npos == at) ? 0 : at + 1;

		return (destpath.size() - start) <= FILE_NAME_MAX_SIZE;
	}

	static constexpr uint8_t PROGRESS_CELLS = 20;
	static constexpr uint32_t PROGRESS_STEP = 4096;

	/**
	 * Redraws the transfer line in place, as a filled bar where the length is
	 * known and as a running byte count where the server did not give one.
	 */
	void renderProgress(uint64_t done, uint64_t total){

		m_terminal->write('\r');

		if( 0 < total ){

			uint32_t pct = (uint32_t)((done * 100) / total);
			uint32_t filled = (pct * PROGRESS_CELLS) / 100;

			m_terminal->write('[');

			for( uint32_t cell = 0; cell < PROGRESS_CELLS; cell++ ){
				m_terminal->write((char)((cell < filled) ? '=' : ' '));
			}

			m_terminal->write_ro(RODT_ATTR("] "));
			m_terminal->write_pad(pdiutil::to_string((int)pct).c_str(), 3, true);
			m_terminal->write_ro(RODT_ATTR("%  "));
			m_terminal->write((int64_t)done);
			m_terminal->write('/');
			m_terminal->write((int64_t)total);

		}else{

			m_terminal->write_ro(RODT_ATTR("downloaded "));
			m_terminal->write((int64_t)done);
		}

		m_terminal->write_ro(RODT_ATTR(" bytes   "));
	}

	/**
	 * Fetches the url into the path, replacing any file already there and
	 * leaving nothing behind when the transfer does not complete.
	 */
	pdi_err_t downloadTo(const pdiutil::string &url, const pdiutil::string &destpath){

		Http_Client *http = Http_Client::GetStaticInstance();

		if( nullptr == http ){
			return CMD_ERROR_FAILED;
		}

		if( HTTP_ASYNC_IDLE != http->GetAsyncState() ){
			m_terminal->putln();
			m_terminal->write_ro(RODT_ATTR("http client busy, try again"));
			return CMD_ERROR_FAILED;
		}

		if( __i_fs.isFileExist(destpath.c_str()) ){
			__i_fs.deleteFile(destpath.c_str());
		}

		// the client that carries this url is the http client's to choose
		http->SetClient(nullptr);

		pdi_err_t started = startStream(http, url, destpath);

		if( PDI_OK == started ){
			setWaitingForOption((int8_t)0);
			return CMD_ERROR_AGAIN;
		}

		if( PDI_ERR_NOT_SUPPORTED != started ){
			m_terminal->putln();
			m_terminal->write_ro(RODT_ATTR("wget: no task free to wait on"));
			return CMD_ERROR_FAILED;
		}

		pdiutil::string path = destpath;
		int writeerr = 0;
		bool hinted = false;
		uint64_t wanted = 0;
		uint64_t contentlen = 0;
		uint64_t available = 0;
		uint64_t done = 0;
		uint64_t nextmark = 0;
		int32_t lastpct = -1;

		m_terminal->putln();
		m_terminal->write_ro(RODT_ATTR("Checking link.."));

		int64_t got = http->DownloadStream(url.c_str(), [&](const uint8_t *buf, uint64_t sz) -> bool {

			if( !hinted ){
				hinted = true;
				available = __i_fs.getFreeSize(path.c_str());
				contentlen = sz;
				if( 0 < sz && sz > available ){
					wanted = sz;
					return false;
				}
				m_terminal->putln();
				renderProgress(0, contentlen);
				return true;
			}

			int written = __i_fs.writeFile(path.c_str(), (const char *)buf, (uint32_t)sz, true);

			if( written != (int)sz ){
				writeerr = written;
				return false;
			}

			done += sz;

			if( 0 < contentlen ){

				int32_t pct = (int32_t)((done * 100) / contentlen);

				if( pct != lastpct ){
					lastpct = pct;
					renderProgress(done, contentlen);
				}

			}else if( done >= nextmark ){

				nextmark = done + PROGRESS_STEP;
				renderProgress(done, 0);
			}

			return true;
		});

		if( 0 < wanted ){

			__i_fs.deleteFile(destpath.c_str());
			m_terminal->putln();
			m_terminal->write_ro(RODT_ATTR("not enough space: needs "));
			m_terminal->write((int64_t)wanted);
			m_terminal->write_ro(RODT_ATTR(" bytes, "));
			m_terminal->write((int64_t)available);
			m_terminal->write_ro(RODT_ATTR(" free"));
			return CMD_ERROR_FAILED;
		}

		if( 0 > writeerr ){

			__i_fs.deleteFile(destpath.c_str());
			m_terminal->putln();
			writeFailure(RODT_ATTR("Failed to write: "), destpath.c_str(), (int32_t)writeerr);
			return CMD_ERROR_FAILED;
		}

		if( got <= 0 ){

			__i_fs.deleteFile(destpath.c_str());
			m_terminal->putln();
			writeFailure(RODT_ATTR("Failed to download: "), url.c_str(), (int32_t)got);
			return CMD_ERROR_FAILED;
		}

		m_terminal->putln();
		m_terminal->write_ro(RODT_ATTR("saved "));
		m_terminal->write((int64_t)got);
		m_terminal->write_ro(RODT_ATTR(" bytes to "));
		m_terminal->write(destpath.c_str());

		return PDI_OK;
	}

	static constexpr uint32_t STREAM_POLL_MS = 10;
	static constexpr uint32_t STREAM_CHUNK = 1024;

	bool m_streaming;
	int32_t m_waketask;
	uint8_t *m_chunk;
	pdi_fhandle_t m_handle;
	pdiutil::string m_url;
	pdiutil::string m_dest;
	pdiutil::string m_tail;
	uint16_t m_tailnext;
	bool m_hinted;
	uint64_t m_contentlen;
	uint64_t m_done;
	uint64_t m_nextmark;
	int32_t m_lastpct;

	void resetTransfer(){
		m_hinted = false;
		m_contentlen = 0;
		m_done = 0;
		m_nextmark = 0;
		m_lastpct = -1;
	}

	/**
	 * Hands the transfer to the http client's background task where the session can
	 * come back to this command; anything but PDI_OK leaves nothing started.
	 */
	pdi_err_t startStream(Http_Client *http, const pdiutil::string &url, const pdiutil::string &destpath){

		bool resumable = ( nullptr != m_owner && m_terminal == m_owner->m_terminal );
#ifdef ENABLE_SCRIPT_RUNNER
		resumable = resumable && !ScriptRunner::detached();
#endif
		if( !resumable ){
			return PDI_ERR_NOT_SUPPORTED;
		}

		m_chunk = pdiutil::safe_new_array<uint8_t>(STREAM_CHUNK);
		if( nullptr == m_chunk ){
			return PDI_ERR_NOT_SUPPORTED;
		}

		m_handle = __i_fs.openFile(destpath.c_str(), FILE_OPEN_WRITE | FILE_OPEN_CREATE | FILE_OPEN_TRUNCATE);
		if( m_handle < 0 && PDI_ERR_NOT_SUPPORTED != m_handle ){
			m_handle = PDI_ERR_NOT_SUPPORTED;
			pdiutil::safe_delete_array(m_chunk);
			return PDI_ERR_NOT_SUPPORTED;
		}

		if( PDI_OK != http->DownloadStreamAsync(url.c_str()) ){
			closeOutput();
			__i_fs.deleteFile(destpath.c_str());
			pdiutil::safe_delete_array(m_chunk);
			return PDI_ERR_NOT_SUPPORTED;
		}

		m_url = url;
		m_dest = destpath;
		resetTransfer();
		m_streaming = true;
		reservePositionalSlots(1);

		if( PDI_OK != armWake() ){
			stopRunningInBackground();
			return PDI_ERR_NO_MEM;
		}
		return PDI_OK;
	}

	/**
	 * Closes the file the transfer writes through, committing what it holds
	 */
	pdi_err_t closeOutput(){
		pdi_err_t closed = PDI_OK;
		if( m_handle >= 0 ){
			closed = __i_fs.closeFile(m_handle);
		}
		m_handle = PDI_ERR_NOT_SUPPORTED;
		return closed;
	}

	/**
	 * Schedules the next look at the transfer
	 */
	pdi_err_t armWake(){
		m_waketask = __task_scheduler.setTimeout([&]() {
			m_waketask = -1;
			if( nullptr != m_cmdexecinterface ){
				m_cmdexecinterface->wakeCommand(this);
			}
		}, STREAM_POLL_MS, __i_dvc_ctrl.millis_now(), DEFAULT_TASK_PRIORITY, RODT_ATTR(CMD_NAME_WGET));
		return ( m_waketask < 0 ) ? PDI_ERR_NO_MEM : PDI_OK;
	}

	/**
	 * Moves what the transfer holds into the file and the progress line, then waits
	 * for more or reports how the download ended.
	 */
	pdi_err_t pumpStream(){

		Http_Client *http = Http_Client::GetStaticInstance();

		if( nullptr == http ){
			stopRunningInBackground();
			return CMD_ERROR_FAILED;
		}

		if( !m_hinted ){
			uint64_t length = 0;
			if( http->AsyncStreamHinted(length) ){
				m_hinted = true;
				m_contentlen = length;
				uint64_t available = __i_fs.getFreeSize(m_dest.c_str());
				if( 0 < length && length > available ){
					stopRunningInBackground();
					m_terminal->putln();
					m_terminal->write_ro(RODT_ATTR("not enough space: needs "));
					m_terminal->write((int64_t)length);
					m_terminal->write_ro(RODT_ATTR(" bytes, "));
					m_terminal->write((int64_t)available);
					m_terminal->write_ro(RODT_ATTR(" free"));
					return CMD_ERROR_FAILED;
				}
				m_terminal->putln();
				renderProgress(0, m_contentlen);
			}
		}

		int32_t got = 0;
		while( 0 < (got = http->ReadAsyncStream(m_chunk, STREAM_CHUNK)) ){

			int written = ( m_handle >= 0 ) ?
				__i_fs.writeFileHandle(m_handle, (const char *)m_chunk, (uint32_t)got) :
				__i_fs.writeFile(m_dest.c_str(), (const char *)m_chunk, (uint32_t)got, true);

			if( written != got ){
				pdiutil::string dest = m_dest;
				stopRunningInBackground();
				m_terminal->putln();
				writeFailure(RODT_ATTR("Failed to write: "), dest.c_str(), (int32_t)written);
				return CMD_ERROR_FAILED;
			}

			m_done += (uint64_t)got;

			if( 0 < m_contentlen ){
				int32_t pct = (int32_t)((m_done * 100) / m_contentlen);
				if( pct != m_lastpct ){
					m_lastpct = pct;
					renderProgress(m_done, m_contentlen);
				}
			}else if( m_done >= m_nextmark ){
				m_nextmark = m_done + PROGRESS_STEP;
				renderProgress(m_done, 0);
			}
		}

		if( !http->AsyncStreamEnded() ){
			if( PDI_OK != armWake() ){
				stopRunningInBackground();
				m_terminal->putln();
				m_terminal->write_ro(RODT_ATTR("wget: no task free to wait on"));
				return CMD_ERROR_FAILED;
			}
			setWaitingForOption((int8_t)0);
			return CMD_ERROR_AGAIN;
		}

		int64_t result = http->FinishAsyncStream();
		m_streaming = false;
		pdiutil::safe_delete_array(m_chunk);
		pdi_err_t closed = closeOutput();

		if( 0 < result && PDI_OK != closed ){
			__i_fs.deleteFile(m_dest.c_str());
			m_terminal->putln();
			writeFailure(RODT_ATTR("Failed to write: "), m_dest.c_str(), (int32_t)closed);
			return CMD_ERROR_FAILED;
		}

		if( result <= 0 ){
			__i_fs.deleteFile(m_dest.c_str());
			m_terminal->putln();
			writeFailure(RODT_ATTR("Failed to download: "), m_url.c_str(), (int32_t)result);
			return CMD_ERROR_FAILED;
		}

		m_terminal->putln();
		m_terminal->write_ro(RODT_ATTR("saved "));
		m_terminal->write((int64_t)result);
		m_terminal->write_ro(RODT_ATTR(" bytes to "));
		m_terminal->write(m_dest.c_str());

		return PDI_OK;
	}
};
#endif


#endif
