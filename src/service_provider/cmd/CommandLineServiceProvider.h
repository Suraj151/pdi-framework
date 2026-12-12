/******************************** CMD Service *********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 1st June 2019
******************************************************************************/

#ifndef _COMMANDLINE_SERVICE_H_
#define _COMMANDLINE_SERVICE_H_

#include <service_provider/ServiceProvider.h>

// commands
#include "commands/AuthCommand.h"
#include "commands/WhoAmICommand.h"
#include "commands/IdCommand.h"
#include "commands/WhoCommand.h"
#include "commands/SuCommand.h"
#include "commands/PasswdCommand.h"
#include "commands/UseraddCommand.h"
#include "commands/UserdelCommand.h"
#include "commands/GroupsCommand.h"
#include "commands/ServiceCommand.h"
#include "commands/ListFSCommand.h"
#include "commands/ChangeDirFSCommand.h"
#include "commands/PWDFSCommand.h"
#include "commands/MkdirCommand.h"
#include "commands/TouchCommand.h"
#include "commands/ChmodCommand.h"
#include "commands/ChownCommand.h"
#include "commands/UmaskCommand.h"
#include "commands/RemoveFSCommand.h"
#include "commands/MoveFSCommand.h"
#include "commands/CopyFSCommand.h"
#include "commands/FileFSCommand.h"
#include "commands/ClearScreenCommand.h"
#include "commands/PsCommand.h"
#include "commands/TopCommand.h"
#include "commands/KillCommand.h"
#include "commands/PkillCommand.h"
#include "commands/ReniceCommand.h"
#include "commands/SSHKeygenCommand.h"
#include "commands/TlsCommand.h"
#include "commands/RebootCommand.h"
#include "commands/PowerCommand.h"
#include "commands/NetworkCommand.h"
#include "commands/WatchCommand.h"
#include "commands/DeviceIotCommand.h"
#include "commands/HelpCommand.h"
#include "commands/UptimeCommand.h"
#include "commands/FreeCommand.h"
#include "commands/LoggerCommand.h"
#include "commands/WhichCommand.h"
#include "commands/BasenameCommand.h"
#include "commands/SeqCommand.h"
#include "commands/HistoryCommand.h"
#include "commands/SleepCommand.h"
#include "commands/UnameCommand.h"
#include "commands/HostnameCommand.h"
#include "commands/EchoCommand.h"
#include "commands/EnvCommand.h"
#include "commands/ExportCommand.h"
#include "commands/ReadCommand.h"
#include "commands/UnsetCommand.h"
#include "commands/TestCommand.h"
#include "commands/TrueCommand.h"
#include "commands/FalseCommand.h"
#ifdef ENABLE_SCRIPT_RUNNER
#include "commands/SourceCommand.h"
#endif
#ifdef DEVICE_SUPPORTS_NTP
#include "commands/DateCommand.h"
#include "commands/TimedatectlCommand.h"
#endif
#include "commands/HostCommand.h"
#include "commands/PingCommand.h"
#include "commands/HexdumpCommand.h"
#include "commands/DdCommand.h"
#include "commands/DfFSCommand.h"
#include "commands/DatabaseCommand.h"
#include "commands/MountCommand.h"
#include "commands/UmountCommand.h"
#include "commands/WcFSCommand.h"
#include "commands/DuCommand.h"
#include "commands/FindCommand.h"
#include "commands/StatCommand.h"
#include "commands/SortCommand.h"
#include "commands/TeeCommand.h"
#include "commands/DiffCommand.h"
#include "commands/HeadFSCommand.h"
#include "commands/TailFSCommand.h"
#include "commands/GrepFSCommand.h"
#include "commands/ExecCommand.h"
#include "commands/CrontabCommand.h"
#include "commands/UdevadmCommand.h"
#include "commands/LsblkCommand.h"
#include "commands/BlkidCommand.h"
#include "commands/WipefsCommand.h"
#include "commands/SfdiskCommand.h"
#include "commands/MkfsCommand.h"
#include "commands/ArecordCommand.h"
#include "commands/WgetCommand.h"
#include "ShellParser.h"


#ifdef ENABLE_STORAGE_SERVICE
/**
 * Defines constants for cmd history file path.
 */
static const char 		CMD_TERMINAL_HISTORY_STATIC_FILEPATH   []PROG_RODT_ATTR = CMD_TERMINAL_HISTORY_FILEPATH;
static const uint16_t 	CMD_TERMINAL_HISTORY_MAX_LINES     = 25;
static const uint16_t 	CMD_TERMINAL_HISTORY_ROTATE_SLACK  = 8;

#endif


/**
 * CommandLineServiceProvider class
 */
class CommandLineServiceProvider : public ServiceProvider, public CommandExecutionInterface
{

public:
	/**
	 * CommandLineServiceProvider constructor
	 */
	CommandLineServiceProvider();

	/**
	 * CommandLineServiceProvider destructor
	 */
	~CommandLineServiceProvider();

    /**
     * init service
     */
    pdi_err_t initService(void *arg = nullptr) override;
    bool isEssentialService() const override { return true; }

	pdi_err_t processTerminalInput(iTerminalInterface *terminal);
	pdi_err_t executeCommand(pdiutil::string *cmd = nullptr, cmd_term_inseq_t inseq = CMD_TERM_INSEQ_NONE) override;

	/**
	 * Runs a command that is waiting again on its own session, as if its answer
	 * had come in, for a command that waits for time rather than for input.
	 */
	void wakeCommand(cmd_t *cmd) override;
	static void startInteraction();
    bool useTerminal(iTerminalInterface *terminal);
	void releaseSession(session_t *session);
	void retargetTerminal(iTerminalInterface *from, iTerminalInterface *to);
	bool isSessionBusy(session_t *session);
	/**
	 * @brief Whether a command of the session is still running, not counting one
	 *        that only waits for the user's input.
	 *
	 * @param session The session.
	 * @return true while one of its commands runs.
	 */
	bool isSessionRunning(session_t *session);
	bool getCommandExecutedFromHistory(pdiutil::string &cmdExec, int16_t index, const char* pattern = nullptr);

	/**
	 * Whether the shell has input to take: bytes on the terminal, or keys its session
	 * kept while looking for ctrl+c.
	 */
	bool hasPendingInput(iTerminalInterface *terminal);

private:

	friend class ScriptRunner;

	/**
	 * Whether a key waits for the shell, the session's typed ahead keys first.
	 */
	static bool keyWaiting(session_t *session, iTerminalInterface *terminal);

	/**
	 * The next key for the shell, the session's typed ahead keys first.
	 */
	static char nextKey(session_t *session, iTerminalInterface *terminal);

#ifdef ENABLE_TELNET_SERVICE
	/**
	 * Takes one byte through the telnet protocol, refusing every option offered; true when it was protocol, not data.
	 */
	bool consumeTelnetByte(session_t *session, iTerminalInterface *terminal, uint8_t c);
#endif

	/**
	 * @var	pdiutil::vector<cmd_t>	m_cmdlist
	 */
    pdiutil::vector<cmd_t*> m_cmdlist;

	#ifdef ENABLE_STORAGE_SERVICE
	/**
	 * @var	pdiutil::string	m_termhistoryfile
	 */
	pdiutil::string m_termhistoryfile;
	#endif

	int16_t getCommandWaitingForUserInput();
	cmd_t* getCommandToExecute(const char *cmdname);

	/**
	 * Names the first word of what was not found. A line can hold several
	 * commands, so the one that failed is not always the one the line starts
	 * with.
	 */
	void reportUnknownCommand(const char *text, uint16_t len);
#ifdef ENABLE_STORAGE_SERVICE
	/**
	 * Points the session output descriptor at the redirect target, resolved
	 * against the working directory. False when the file will not open.
	 */
	bool openRedirect(const pdiutil::string &target, bool append);

	/**
	 * Points the session input descriptor at the named file, resolved against
	 * the working directory. False when the file will not open.
	 */
	bool openSource(const pdiutil::string &source);

	/**
	 * Runs every stage in turn, carrying each one's output into the next
	 * through a pipe and sending the last one to the target, the sink or the terminal.
	 */
	pdi_err_t runPipeline(const char *line, const ShellParser::Line &parsed, uint16_t index,
	                      iTerminalInterface *sink = nullptr, const ShellParser::Captures *captures = nullptr);

	/**
	 * Turns a command written as [ ... ] into the test it stands for, false
	 * when it opens with [ and never closes it.
	 */
	bool testFromBrackets(pdiutil::string &text);

	/**
	 * Runs every $(...) one pipeline holds, before the pipeline itself, and
	 * keeps each answer for the expansion to put in as text.
	 */
	pdi_err_t capturePipeline(const char *line, const ShellParser::Line &parsed, uint16_t index,
	                          ShellParser::Captures &captures, uint8_t depth);

#endif
	/**
	 * Parses one line and dispatches it, without the history, cleanup and
	 * prompt that an interactively typed line carries around it.
	 */
	pdi_err_t runLine(pdiutil::string &line, bool &named_noent, iTerminalInterface *sink = nullptr,
	                  uint8_t depth = 0, uint16_t from = 0, pdi_err_t prior = CMD_ERROR_NOENT);

#ifdef ENABLE_STORAGE_SERVICE
	/**
	 * Whether a command in the line holds a secret, which keeps the line out of
	 * history; a line that cannot be parsed or asked about counts as one that does.
	 */
	bool lineCarriesSecret(const pdiutil::string &line);
#endif

	/**
	 * Answers the command waiting on this session and, once it is done, runs
	 * what followed it on its line unless it was cancelled.
	 */
	pdi_err_t answerWaiting(int16_t index, pdiutil::string *cmd, cmd_term_inseq_t inseq);

	/**
	 * Releases every command that has finished, leaving the ones still waiting
	 * for input, running in background, or executing on the stack.
	 */
	void reapFinishedCommands();

	cmd_t* getActiveCommandByName(const char* _cmd);
};

extern CommandLineServiceProvider __cmd_service;

#endif
