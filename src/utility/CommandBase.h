/******************************** Command Base ********************************
This file is part of the PDI stack.

This is free software. You can redistribute it and/or modify it but without any
warranty.

The CommandBase utility provides an abstraction layer for handling commands
within the PDI stack. It allows for defining commands, parsing arguments,
validating options, and executing commands with user-defined logic.

Author          : Suraj I.
Created Date    : 1st June 2019
******************************************************************************/

#ifndef _COMMAND_BASE_H_
#define _COMMAND_BASE_H_

#include "StringOperations.h"
#include "iIOInterface.h"
#include "ErrorText.h"

//Elliminate any previously defined macro
#undef min
#undef max

/**
 * @enum cmd_status_t
 * @brief Represents the status of a command.
 */
enum cmd_status : uint8_t {
    CMD_STATUS_IDLE = 0,             ///< Command is idle.
    CMD_STATUS_ACTIVE,               ///< Command is active.
    CMD_STATUS_INACTIVE,             ///< Command is inactive.
    CMD_STATUS_MAX                   ///< Unknown or unhandled status.
};
typedef enum cmd_status cmd_status_t;

/* Command constants */
#ifndef CMD_SIZE_MAX
#define CMD_SIZE_MAX                16  ///< Maximum size of a command.
#endif

#ifndef CMD_OPTION_MAX
#define CMD_OPTION_MAX              3   ///< Maximum number of options for a command.
#endif

#ifndef CMD_OPTION_SIZE_MAX
#define CMD_OPTION_SIZE_MAX         3   ///< Maximum size of an option.
#endif

#define CMD_MSG_INVALID_OPTION "invalid option : " /* what a command prints before an option it does not take */
#define CMD_MSG_EXTRA_OPERAND "extra operand : " /* what a command prints before an operand past the ones it takes */
#define CMD_MSG_UNKNOWN_SUBCOMMAND "unknown sub-command : " /* what a command prints before a sub-command it does not have */

#ifndef CMD_ARG_FLAGS_MAX
#define CMD_ARG_FLAGS_MAX           12  ///< Most flag letters one command declares, with the terminator.
#endif

#ifndef CMD_LONG_OPTION_MAX
#define CMD_LONG_OPTION_MAX         12  ///< Longest long option name one command declares, with the terminator.
#endif

#define CMD_OPTION_SEPERATOR_COMMA  "," ///< Comma as a Separator for options.
#define CMD_OPTION_SEPERATOR_SPACE  " " ///< Space as a Separator for options.
#define CMD_OPTION_SEPERATOR_SEMICOLON  ";" ///< Semicolon as a Separator for options.
#define CMD_OPTION_ASSIGN_OPERATOR  "=" ///< Assignment operator for options.

/**
 * CommandExecutionInterface class
 */
struct CommandBase;

class CommandExecutionInterface
{
public:

	virtual pdi_err_t executeCommand(pdiutil::string *cmd = nullptr, cmd_term_inseq_t inseq = CMD_TERM_INSEQ_ENTER) = 0;

	/**
	 * Runs a command that is waiting again on its own session, as if its answer
	 * had come in, for a command that waits for time rather than for input.
	 */
	virtual void wakeCommand(struct CommandBase *cmd) {}
};

/**
 * @struct CommandBase
 * @brief Represents the base structure for a command.
 *
 * This structure provides the foundation for defining and executing commands.
 * It includes support for options, argument parsing, and terminal interaction.
 */
typedef struct CommandBase {

    /**
     * @struct CommandOption
     * @brief Represents an option for a command.
     *
     * This structure defines an individual option for a command, including its
     * name, value, and size.
     */
    struct CommandOption {
        char option[CMD_OPTION_SIZE_MAX]; ///< Name of the option.
        char *optionval;                 ///< Value of the option.
        int16_t optionvalsize;           ///< Size of the option value.
        bool holdingoptn;                ///< Indicates if the option value is held.

        /**
         * @brief Constructor for the CommandOption structure.
         *
         * Initializes the option with default values.
         */
        CommandOption() : optionval(nullptr), optionvalsize(0), holdingoptn(false) {
            Clear(true);
        }

        /**
         * @brief Clears the option data.
         * @param deep If true, clears the option name as well.
         */
        void Clear(bool deep = false){
            if(holdingoptn && optionvalsize){
                pdiutil::safe_delete_array(optionval);
            }
            optionval = nullptr;
            optionvalsize = 0;
            holdingoptn = false;
            if(deep){
                memset(option, 0, CMD_OPTION_SIZE_MAX);
            }
        }
    };

    /**
     * @struct CommandProp
     * @brief Represents properties for a command.
     *
     */
    struct CommandProp {
        const char* cmdname;
        CallBackVoidPointerArgVoidPointerRetFn cmdregistrar;
        CommandProp(const char* n = nullptr, CallBackVoidPointerArgVoidPointerRetFn r = nullptr)
            : cmdname(n), cmdregistrar(r) {}
    };

    /* Members */
    const char* m_cmd;                     ///< Command name.
    CommandOption m_options[CMD_OPTION_MAX];      ///< Array of command options.
    uint8_t m_optionindx;                         ///< Index of the current option.
    int8_t m_waitingoptionindx;                   ///< Index of the option waiting for input.
    iTerminalInterface *m_terminal;              ///< Terminal interface for command interaction.
    session_t *m_owner;                          ///< Session that owns this in-flight command.
    cmd_status_t m_status;                        ///< Status of the command.
    pdi_err_t m_result;                          ///< Result of the command execution.
    bool m_acceptArgsOptions;                   ///< Flag to accept argumental options.
    const char* m_optionseparator;               ///< Separator for options.
    uint16_t m_iterations;
    static CommandExecutionInterface *m_cmdexecinterface;  ///< Interface for command execution.
    bool m_runinbackground;
    bool m_executing;
    bool m_argsoverflow;                         ///< More free values were given than the options hold.
    const char* m_argflags;                      ///< Read only flag letters the command takes; nullptr when it reads every word itself.
    int16_t m_argmax;                            ///< Most operands the command takes; -1 when its words are not checked.
    bool m_argkeyvalue;                          ///< Every operand is a name=value pair.
    const char* m_arglong;                       ///< Read only long option the command takes, without its dashes; nullptr for none.

    /**
     * @brief The registry of every command known to the build.
     *
     * Commands register from global constructors in other translation units,
     * which run in an order the linker decides. The registry is created on its
     * first use so it exists whichever constructor gets there first.
     *
     * @return Reference to the registry.
     */
    static pdiutil::vector<CommandProp> &CommandRegistry(){

        static pdiutil::vector<CommandProp> registry;
        return registry;
    }

    /**
     * @brief Constructor for the CommandBase structure.
     *
     * Initializes the command with default values.
     */
    CommandBase(){
        // Clear();
    }

    /**
     * @brief Destructor for the CommandBase structure.
     *
     * Commands are created by their registrar and released through a
     * CommandBase pointer, both from the command list and from help, so the
     * derived destructor has to be reachable for its members to be released.
     * An option value the command was holding is owned by it and is released
     * here, since a command can be dropped while it still holds one.
     */
    virtual ~CommandBase(){
        ClearOptions(true);
    }

    /**
     * @brief Sets the terminal interface for the command.
     * @param terminal Pointer to the terminal interface.
     */
    void SetTerminal(iTerminalInterface *terminal){
        m_terminal = terminal;
    }

    /**
     * @brief Sets the command execution interface.
     * @param cmdexecinterface Pointer to the command execution interface.
     */
    static void SetCommandExecutionInterface(CommandExecutionInterface *cmdexecinterface){
        m_cmdexecinterface = cmdexecinterface;
    }

    /**
     * @brief Register the command.
     * @param cmdname unique name for command.
     * @param cmdregistrar registar for the command.
     */
    static void RegisterCommand(const char* cmdname, CallBackVoidPointerArgVoidPointerRetFn cmdregistrar){

        if(nullptr != cmdname && nullptr != cmdregistrar)
            CommandRegistry().push_back(CommandProp(cmdname, cmdregistrar));
    }

    /**
     * @brief Checks if the command is registered.
     * @param cmdname The command name to check.
     * @return True if the command registered, false otherwise.
     */
    static bool IsCommandRegistered(const char *cmdname){

        for (uint16_t i = 0; i < CommandRegistry().size(); i++){
            
            if(isCommandMatch(CommandRegistry()[i].cmdname, cmdname)){

                return true;
            }
        }
        return false;
    }

    /**
     * @brief Get the command if registered.
     * @param cmdname The command name to check.
     * @return Command instance if the command registered, nullptr otherwise.
     */
    static CommandBase* GetCommand(const char *cmdname){

        for (uint16_t i = 0; i < CommandRegistry().size(); i++){
            
            if(isCommandMatch(CommandRegistry()[i].cmdname, cmdname) && nullptr != CommandRegistry()[i].cmdregistrar){

                return (CommandBase*)CommandRegistry()[i].cmdregistrar(nullptr);
            }
        }
        return nullptr;
    }

    /**
     * @brief Sets the command name.
     * @param _cmd The command name to set.
     * @return True if the command name was set successfully, false otherwise.
     */
    bool SetCommand(const char *_cmd){
        if(nullptr != _cmd){
            int16_t cmdsize = strlen(_cmd);
            if( cmdsize < CMD_SIZE_MAX ){
                // memcpy(m_cmd, _cmd, cmdsize);
                m_cmd = _cmd;
                return true;
            }
        }
        return false;
    }

    /**
     * @brief Adds an available option for the command.
     * @param _optn The option name to add.
     * @return True if the option was added successfully, false otherwise.
     */
    bool AddOption(const char *_optn){
        if(nullptr != _optn){
            int16_t optnsize = strlen(_optn);
            if( m_optionindx < CMD_OPTION_MAX && optnsize < CMD_OPTION_SIZE_MAX ){
                memcpy(m_options[m_optionindx].option, _optn, optnsize);
                m_optionindx++;
                return true;
            }
        }
        return false;
    }

    /**
     * @brief Retrieves an available option from parsed command line data.
     * @param _optn The option name to retrieve.
     * @return Pointer to the CommandOption structure, or nullptr if not found.
     */
    CommandOption *RetrieveOption(const char *_optn){
        if( nullptr != _optn ){
            for (uint8_t i = 0; i < CMD_OPTION_MAX; i++){
                if (m_options[i].optionval != nullptr && m_options[i].optionvalsize > 0 &&
                    __are_str_equals(m_options[i].option, _optn, CMD_OPTION_SIZE_MAX)){
                    return &m_options[i];
                }
            }
        }
        return nullptr;
    }

    /**
     * @brief Checks if the passed argument matches the current command.
     * @param cmdname The command name to check against.
     * @param _cmd The command to validate.
     * @param _partialmatch If true, allows partial matching of the command.
     * @return True if the command matches, false otherwise.
     */
    static bool isCommandMatch(const char *cmdname, const char *_cmd, bool _partialmatch = false){

        if( nullptr == _cmd ){
            return false;
        }

        // int16_t cmd_len = strlen(_cmd);
        int16_t cmd_max_len = pdistd::min((size_t)CMD_SIZE_MAX, strlen(_cmd));
        int16_t cmd_start_indx = 0;//__strstr(_cmd, cmdname, cmd_max_len);
        int16_t cmd_end_indx = __strstr(_cmd+cmd_start_indx, " ");
        cmd_end_indx = cmd_end_indx < 0 ? cmd_max_len : (cmd_start_indx+cmd_end_indx);
        // cmd_end_indx = cmd_end_indx > cmd_max_len ? cmd_max_len : cmd_end_indx;

        if( cmd_start_indx >= 0 && cmd_start_indx < cmd_end_indx && cmd_end_indx <= cmd_max_len ){

            char argcmd[CMD_SIZE_MAX];
            memset(argcmd, 0, CMD_SIZE_MAX);
            // one byte stays for the terminator: a name that filled the buffer
            // left the comparison below reading past the end of it
            int16_t argcmd_len = pdistd::min((int)CMD_SIZE_MAX - 1, (int)abs(cmd_end_indx - cmd_start_indx));
            memcpy(argcmd, _cmd + cmd_start_indx, argcmd_len);

            if( _partialmatch ){
                return __are_arrays_equal(cmdname, argcmd, argcmd_len);
            }
            return __are_str_equals(cmdname, argcmd, argcmd_len);
        }
        return false;
        // return ((nullptr != _cmd) && __are_arrays_equal(cmdname, _cmd, strlen(cmdname)));
    }

    bool isValidCommand(const char *_cmd, bool _partialmatch = false){
        return isCommandMatch(m_cmd, _cmd, _partialmatch);
    }

    /**
     * @brief Checks if the passed argument matches an available option and returns its index.
     * @param _optn The option name to validate.
     * @return The index of the option if valid, or -1 if invalid.
     */
    int8_t getOptionIndex(const char *_optn){
        for (uint8_t i = 0; nullptr != _optn && i < CMD_OPTION_MAX; i++){
            if(__are_str_equals(m_options[i].option, _optn, CMD_OPTION_SIZE_MAX)){
                return i;
            }
        }
        return -1;
    }

    /**
     * @brief Checks if the passed argument is a valid option.
     * @param _optn The option name to validate.
     * @return True if the option is valid, false otherwise.
     */
    bool isValidOption(const char *_optn){
        return (getOptionIndex(_optn) != -1);
    }

    /**
     * @brief Checks if the command is waiting for an option.
     * @param _optn The option name to check.
     * @return True if the command is waiting for an option, false otherwise.
     */
    bool isWaitingForOption(const char *_optn = nullptr){

        if( nullptr == _optn ){
            return (m_waitingoptionindx != -1);
        }else{
            return (m_waitingoptionindx == getOptionIndex(_optn));
        }
    }

    bool isWaitingForOption(int8_t idx){
        return (m_waitingoptionindx == idx);
    }

    /**
     * @brief Checks if the command is running in background.
     * @return True if the command is running in background, false otherwise.
     */
    bool isRunningInBackground(){
        return m_runinbackground;
    }

    /**
     * True while this command's own execution is still on the stack, so that
     * a line run from inside it cannot delete it from under itself.
     */
    bool isExecuting(){
        return m_executing;
    }

    /**
     * @brief Stop running in background.
     * @return True if the command stopped running in background, false otherwise.
     */
    virtual bool stopRunningInBackground(){
        return !m_runinbackground;
    }

    /**
     * @brief Sets the flag indicating that the command needs more input from the user.
     * @param _optn The option name for which input is required.
     */
    void setWaitingForOption(const char *_optn){
        m_waitingoptionindx = getOptionIndex(_optn);
    }

    void setWaitingForOption(int8_t idx){
        m_waitingoptionindx = idx;
    }

    void reservePositionalSlots(uint8_t n){
        if( n <= CMD_OPTION_MAX && n > m_optionindx ){
            m_optionindx = n;
        }
    }

    /**
     * @brief Sets whether to accept argument options.
     * @param _accept Indicates whether to accept argument options.
     */
    void setAcceptArgsOptions(bool _accept){
        m_acceptArgsOptions = _accept;
        m_optionseparator = nullptr;
    }

    /**
     * @brief Declares the words the command takes, checked before it runs: the
     *        flag letters it knows ("" for none, nullptr when a leading '-' is
     *        an operand to it) and the most operands it takes. A flag it does
     *        not know, an operand past the last, or, for name=value commands, a
     *        word without '=' is refused, naming the word, and nothing runs.
     * @param flags Read only flag letters.
     * @param maxoperands Most operands.
     * @param keyvalue Every operand is a name=value pair.
     */
    void setArgs(const char *flags, int16_t maxoperands, bool keyvalue = false){
        m_argflags = flags;
        m_argmax = maxoperands;
        m_argkeyvalue = keyvalue;
    }

    /**
     * @brief Declares the one long option the command takes, such as json for
     *        --json; it is neither a flag nor an operand.
     * @param name Read only name, without its dashes.
     */
    void setLongOption(const char *name){
        m_arglong = name;
    }

    /**
     * @brief Whether a word is the declared long option.
     * @param word The word.
     * @param size Its length.
     * @return True for --name when the command declared name.
     */
    bool isLongOption(const char *word, int16_t size) const {
        if( nullptr == m_arglong || nullptr == word || size < 3 || '-' != word[0] || '-' != word[1] ){
            return false;
        }
        char name[CMD_LONG_OPTION_MAX];
        size_t namelen = strlen_ro(m_arglong);
        if( namelen >= sizeof(name) || (size_t)(size - 2) != namelen ){
            return false;
        }
        memcpy_ro(name, m_arglong, namelen);
        return 0 == memcmp(word + 2, name, namelen);
    }

    /**
     * @brief Whether the declared long option was given among the command's words.
     * @return True when one of them is --name.
     */
    bool longOptionGiven() const {
        for( uint8_t i = 0; i < CMD_OPTION_MAX; i++ ){
            if( isLongOption(m_options[i].optionval, m_options[i].optionvalsize) ){
                return true;
            }
        }
        return false;
    }

    /**
     * @brief Writes "key": in a json object, after a comma unless it is the first.
     * @param key Read only key.
     * @param first True for the object's first key; cleared on return.
     */
    void jsonKey(const char *key, bool &first){
        if( !first ){
            m_terminal->write(",");
        }
        first = false;
        m_terminal->write("\"");
        m_terminal->write_ro(key);
        m_terminal->write("\":");
    }

    /**
     * @brief Writes "key":"value" in a json object, the value escaped.
     * @param key Read only key.
     * @param value The text.
     * @param first True for the object's first key; cleared on return.
     */
    void jsonString(const char *key, const char *value, bool &first){
        jsonKey(key, first);
        pdiutil::string quoted = "\"";
        __append_json_escaped(quoted, (nullptr != value) ? value : "");
        quoted += "\"";
        m_terminal->write(quoted.c_str());
    }

    /**
     * @brief Writes "key":number in a json object.
     * @param key Read only key.
     * @param value The number.
     * @param first True for the object's first key; cleared on return.
     */
    void jsonNumber(const char *key, int64_t value, bool &first){
        jsonKey(key, first);
        m_terminal->write(value);
    }

    /**
     * @brief Sets the command option separator.
     * @param separator The separator string for options.
     */
    void setCmdOptionSeparator(const char* separator){
        m_optionseparator = separator;
    }

    /**
     * @brief Holds the value of an option if provided.
     * @param _optn The option name to hold the value for.
     * @return True if the option value was held successfully, false otherwise.
     */
    bool holdOptionValue(const char *_optn){
        return holdOptionValue(getOptionIndex(_optn));
    }

    bool holdOptionValue(int8_t optindx){
        if( optindx != -1 && optindx < m_optionindx ){
            if( !m_options[optindx].holdingoptn &&
                nullptr != m_options[optindx].optionval &&
                m_options[optindx].optionvalsize ){
                char *val = pdiutil::safe_new_array<char>(m_options[optindx].optionvalsize+2);
                if( nullptr != val ){
                    memcpy(val, m_options[optindx].optionval, m_options[optindx].optionvalsize);
                    m_options[optindx].optionval = val;
                    m_options[optindx].holdingoptn = true;
                }
            }
            return m_options[optindx].holdingoptn;
        }
        return false;
    }

    /**
     * @brief Remove quoting from a value span, in place.
     *
     * The quotes are the shell's: they bound the value against the separator
     * and are not part of what the command was given. Removing them only ever
     * shortens the span, so the characters that survive are packed towards its
     * start and the span stays a slice of the line the parser already holds.
     * A single quoted run is literal, a double quoted one takes a backslash
     * escape, matching what a shell hands a command.
     */
    void stripQuotes(char *_args, int16_t &_start, int16_t &_end){

        // Strip whitespace around quoted string
        while( _end > _start && (' ' == _args[_start] || '\t' == _args[_start]) ) _start++;
        while( _end > _start && (' ' == _args[_end-1] || '\t' == _args[_end-1]) ) _end--;

        int16_t write = _start;
        bool insingle = false;
        bool indouble = false;

        for( int16_t read = _start; read < _end; read++ ){

            char c = _args[read];

            if( '\\' == c && !insingle && (read+1) < _end ){
                _args[write++] = _args[++read];
                continue;
            }

            if( '\'' == c && !indouble ){
                insingle = !insingle;
                continue;
            }

            if( '"' == c && !insingle ){
                indouble = !indouble;
                continue;
            }

            _args[write++] = c;
        }

        _end = write;
    }

    /**
     * @brief Executes the command with the provided arguments.
     * @param _args The command arguments.
     * @param _len The length of the arguments.
     * @param _waiting_option Indicates if the command is waiting for an option.
     * @return The result of the command execution.
     */
    pdi_err_t executeCommand(char *_args, int16_t _len, bool _waiting_option = false, cmd_term_inseq_t inseq = CMD_TERM_INSEQ_NONE){
        m_result = CMD_ERROR_UNSET;
        m_executing = true;
        pdi_err_t argcheck = PDI_OK;
        if(_args != nullptr){
            if( !_waiting_option ){
                int16_t cmd_max_len = _len;
                int16_t cmd_start_indx = 0;//__strstr(_args, m_cmd, _len);
                int16_t cmd_end_indx = __strstr(_args+cmd_start_indx, " ");
                cmd_end_indx = cmd_end_indx < 0 ? cmd_max_len : (cmd_start_indx+cmd_end_indx);
                cmd_end_indx = cmd_end_indx > cmd_max_len ? cmd_max_len : cmd_end_indx;

                // check if command start and end indices are valid
                if( cmd_start_indx >= 0 && cmd_start_indx < cmd_end_indx && cmd_end_indx <= cmd_max_len ){
                    char argcmd[CMD_SIZE_MAX];
                    memset(argcmd, 0, CMD_SIZE_MAX);
                    // a line with no space is as long as the line itself, so the
                    // copy is bounded by the buffer and leaves room to terminate
                    memcpy(argcmd, _args+cmd_start_indx,
                           pdistd::min((int)CMD_SIZE_MAX - 1, (int)abs(cmd_end_indx-cmd_start_indx)));
                    if( isValidCommand(argcmd) ){
                        if( m_argmax >= 0 ){
                            argcheck = checkArgs(_args, _len);
                        }
                        char argoptn[CMD_OPTION_SIZE_MAX];
                        // get the option start and end indices
                        int16_t optn_start_indx = cmd_end_indx;
                        int16_t optn_end_indx = __strstr(_args+optn_start_indx, CMD_OPTION_ASSIGN_OPERATOR);
                        optn_end_indx += optn_end_indx != -1 ? optn_start_indx : 0;
                        if( optn_end_indx != -1 && m_optionindx > 0 ){
                            if( optn_end_indx < cmd_max_len && optn_start_indx < optn_end_indx ){
                                do{
                                    memset(argoptn, 0, CMD_OPTION_SIZE_MAX);
                                    memcpy(argoptn, _args+optn_start_indx, optn_end_indx-optn_start_indx);
                                    // get the option value start and end indices
                                    int16_t optn_val_start_index = optn_end_indx+strlen(CMD_OPTION_ASSIGN_OPERATOR);
                                    int16_t optn_val_end_index = __strstr_unquoted(_args+optn_val_start_index, m_optionseparator);
                                    optn_val_end_index += optn_val_end_index != -1 ? optn_val_start_index : cmd_max_len+1;
                                    optn_val_end_index = optn_val_end_index > cmd_max_len ? cmd_max_len : optn_val_end_index;
                                    // the value is taken inside the quotes, the scan still resumes past them
                                    int16_t val_start_index = optn_val_start_index;
                                    int16_t val_end_index = optn_val_end_index;
                                    stripQuotes(_args, val_start_index, val_end_index);
                                    char *argoptntrimmed = __strtrim(argoptn);
                                    int8_t validoptnindex = getOptionIndex(argoptntrimmed);
                                    if( validoptnindex != -1 ){
                                        m_options[validoptnindex].optionval = (_args+val_start_index);
                                        m_options[validoptnindex].optionvalsize = val_end_index - val_start_index;
                                        m_result = PDI_OK;
                                    }else{
                                        if( PDI_OK == argcheck ){
                                            refuseArg(RODT_ATTR(CMD_MSG_INVALID_OPTION), argoptntrimmed, (int16_t)strlen(argoptntrimmed), CMD_ERROR_OPT);
                                        }
                                        m_result = CMD_ERROR_OPT;
                                        break;
                                    }
                                    // next option start index will start with last option value end index
                                    optn_start_indx = optn_val_end_index+(m_optionseparator != nullptr ? strlen(m_optionseparator) : 1);
                                    // optn_start_indx += optn_start_indx != -1 ? (optn_val_end_index+strlen(m_optionseparator)) : 0;
                                    // the last option leaves this past the end, and the
                                    // loop condition only sees it after the search below
                                    optn_end_indx = optn_start_indx < cmd_max_len ?
                                        __strstr(_args+optn_start_indx, CMD_OPTION_ASSIGN_OPERATOR) : -1;
                                    optn_end_indx += optn_end_indx != -1 ? optn_start_indx : 0;
                                } while ( optn_start_indx > 0 && optn_end_indx > 0 && optn_end_indx < cmd_max_len && optn_start_indx < optn_end_indx);
                            }else{
                                m_result = CMD_ERROR_INVAL;
                            }
                        }else{

                            // the first value starts one past the command, so a
                            // command given on its own has none. reading from
                            // there would start past the terminator and walk
                            // whatever follows the command line in memory.
                            if(m_acceptArgsOptions && (cmd_end_indx + 1) < cmd_max_len){

                                // if command has free options.
                                uint8_t option_indx = m_waitingoptionindx != -1 ? m_waitingoptionindx : 0;
                                int16_t optn_val_start_index = cmd_end_indx + 1;
                                int16_t optn_val_end_index = -1;

                                do{
                                    // get the option value start and end indices
                                    optn_val_end_index = __strstr_unquoted(_args+optn_val_start_index, m_optionseparator);
                                    optn_val_end_index += optn_val_end_index != -1 ? optn_val_start_index : cmd_max_len+1;
                                    optn_val_end_index = optn_val_end_index > cmd_max_len ? cmd_max_len : optn_val_end_index;
                                    // the value is taken inside the quotes, the scan still resumes past them
                                    int16_t val_start_index = optn_val_start_index;
                                    int16_t val_end_index = optn_val_end_index;
                                    stripQuotes(_args, val_start_index, val_end_index);

                                    m_options[option_indx].optionval = (_args+val_start_index);
                                    m_options[option_indx++].optionvalsize = val_end_index - val_start_index;
                                    m_result = PDI_OK;

                                    // next option value start index will start with last option value end index
                                    optn_val_start_index = optn_val_end_index+(m_optionseparator != nullptr ? strlen(m_optionseparator) : 1);
                                } while ( optn_val_start_index > 0 && optn_val_end_index > 0 && optn_val_start_index < cmd_max_len && option_indx < CMD_OPTION_MAX);

                                while( optn_val_start_index > 0 && optn_val_start_index < cmd_max_len ){
                                    if( ' ' != _args[optn_val_start_index] && '\t' != _args[optn_val_start_index] ){
                                        m_argsoverflow = true;
                                        break;
                                    }
                                    optn_val_start_index++;
                                }
                            }

                            // if command dont have any options by default
                            m_result = PDI_OK;
                        }
                    }else{
                        m_result = CMD_ERROR_INVALID;
                    }
                }else{
                    m_result = CMD_ERROR_NOENT;
                }
            }else{
                if( m_waitingoptionindx != -1 && m_waitingoptionindx < m_optionindx ){
                    m_options[m_waitingoptionindx].optionval = _args;
                    m_options[m_waitingoptionindx].optionvalsize = _len;
                    m_waitingoptionindx = -1;
                    m_result = PDI_OK;
                }else{
                }
            }
        }

        if( PDI_OK != argcheck ){
            m_result = argcheck;
        }

        /* execute command if format is ok */
        if( PDI_OK == m_result ){
            // if( nullptr != m_terminal ){
            // 	m_terminal->write_ro(RODT_ATTR("Executing cmd : "));
            // 	m_terminal->write(m_cmd);
            // 	m_terminal->write(RODT_ATTR("\n"));
            // }
            m_status = CMD_STATUS_ACTIVE;
            m_result = execute(inseq);
            m_iterations++;
        }

        /* Perform terminal input actions if any */
        if( inseq > CMD_TERM_INSEQ_NONE && inseq < CMD_TERM_INSEQ_MAX ){
            m_result = executeTermInputAction(inseq);
        }

        if( CMD_ERROR_AGAIN != m_result ){
            m_status = CMD_STATUS_INACTIVE;
            ResultToTerminal(m_result);
            // once executed clear the options
            ClearOptions();
            m_iterations = 0;
        }
        m_executing = false;
        return m_result;
    }

    /**
     * @brief Clears the command data.
     */
    void Clear(){
        // memset(m_cmd, 0, CMD_SIZE_MAX);
        m_cmd = nullptr;
        ClearOptions(true);
        m_optionindx = 0;
        m_terminal = nullptr;
        m_owner = nullptr;
        m_status = CMD_STATUS_MAX;
        m_result = CMD_ERROR_UNSET;
        m_acceptArgsOptions = false;
        m_optionseparator = CMD_OPTION_SEPERATOR_COMMA;
        m_iterations = 0;
        m_runinbackground = false;
        m_executing = false;
        m_argflags = nullptr;
        m_argmax = -1;
        m_argkeyvalue = false;
        m_arglong = nullptr;
    }

    /**
     * @brief Clears the command options.
     * @param deep If true, clears the option names as well.
     */
    void ClearOptions(bool deep = false){
        for (uint8_t i = 0; i < CMD_OPTION_MAX; i++){
            m_options[i].Clear(deep);
        }
        m_argsoverflow = false;
        if(deep)
            m_waitingoptionindx = -1;
    }

    /**
     * @brief Checks the words after the command against the ones it declared,
     *        quotes kept together as one word.
     * @param _args The command line.
     * @param _len Its length.
     * @return PDI_OK, or CMD_ERROR_OPT / CMD_ERROR_INVAL after naming the word.
     */
    pdi_err_t checkArgs(const char *_args, int16_t _len){
        char flags[CMD_ARG_FLAGS_MAX];
        memset(flags, 0, sizeof(flags));
        if( nullptr != m_argflags ){
            size_t flagslen = strlen_ro(m_argflags);
            memcpy_ro(flags, m_argflags, pdistd::min(flagslen, sizeof(flags) - 1));
        }

        int16_t at = 0;
        int16_t operands = 0;
        bool first = true;
        while( at < _len ){
            while( at < _len && (' ' == _args[at] || '\t' == _args[at]) ) at++;
            if( at >= _len || '\0' == _args[at] ) break;
            int16_t start = at;
            char quote = 0;
            bool equals = false;
            while( at < _len && '\0' != _args[at] ){
                char c = _args[at];
                if( '\\' == c && quote != '\'' && at + 1 < _len ){
                    at += 2;
                    continue;
                }
                if( 0 != quote ){
                    if( c == quote ) quote = 0;
                }else if( '"' == c || '\'' == c ){
                    quote = c;
                }else if( ' ' == c || '\t' == c ){
                    break;
                }else if( '=' == c ){
                    equals = true;
                }
                at++;
            }
            if( first ){
                first = false;
                continue;
            }
            int16_t size = at - start;
            if( isLongOption(_args + start, size) ){
                continue;
            }
            bool flag = ( size > 1 && '-' == _args[start] && nullptr != m_argflags );
            for( int16_t c = 1; flag && !m_argkeyvalue && c < size; c++ ){
                if( nullptr == strchr(flags, _args[start + c]) ){
                    return refuseArg(RODT_ATTR(CMD_MSG_INVALID_OPTION), _args + start, size, CMD_ERROR_OPT);
                }
            }
            if( flag && m_argkeyvalue ){
                return refuseArg(RODT_ATTR(CMD_MSG_INVALID_OPTION), _args + start, size, CMD_ERROR_OPT);
            }
            if( flag ){
                continue;
            }
            if( m_argkeyvalue && !equals ){
                return refuseArg(RODT_ATTR(CMD_MSG_INVALID_OPTION), _args + start, size, CMD_ERROR_OPT);
            }
            if( ++operands > m_argmax ){
                return refuseArg(RODT_ATTR(CMD_MSG_EXTRA_OPERAND), _args + start, size, CMD_ERROR_INVAL);
            }
        }
        return PDI_OK;
    }

    /**
     * @brief Says which word was refused and why.
     * @param why Read only reason, e.g. CMD_MSG_INVALID_OPTION.
     * @param word The word.
     * @param size Its length.
     * @param code The refusal to give back.
     * @return code.
     */
    pdi_err_t refuseArg(const char *why, const char *word, int16_t size, pdi_err_t code){
        if( nullptr != m_terminal ){
            m_terminal->putln();
            m_terminal->write_ro(why);
            m_terminal->write(word, (uint32_t)size);
        }
        return code;
    }

    /**
     * @brief Reads a whole number from what the user typed and refuses it,
     *        naming the word and the range taken, when it is not a number or
     *        is outside min..max.
     * @param why Read only reason, e.g. "invalid pid : ".
     * @param word The word.
     * @param size Its length.
     * @param min The smallest value taken.
     * @param max The largest value taken.
     * @param out The number.
     * @return PDI_OK, or CMD_ERROR_INVAL after naming the word.
     */
    pdi_err_t takeNumber(const char *why, const char *word, int16_t size, uint32_t min, uint32_t max, uint32_t &out){
        if( size <= 0 || !ParseUint32(word, (uint16_t)size, out) || out < min || out > max ){
            refuseArg(why, word, size, CMD_ERROR_INVAL);
            writeRange(min, max);
            return CMD_ERROR_INVAL;
        }
        return PDI_OK;
    }

    /**
     * @brief Writes " (<min> to <max>)", the range a refused number had to be in.
     * @param min The smallest value taken.
     * @param max The largest value taken.
     */
    void writeRange(int64_t min, int64_t max){
        if( nullptr == m_terminal ){
            return;
        }
        m_terminal->write_ro(RODT_ATTR(" ("));
        m_terminal->write(min);
        m_terminal->write_ro(RODT_ATTR(" to "));
        m_terminal->write(max);
        m_terminal->write_ro(RODT_ATTR(")"));
    }

    /**
     * @brief Writes a name the user typed, or '' for an empty one so a given
     *        empty name still shows in the message.
     * @param name The name.
     */
    void writeName(const char *name){
        if( nullptr == m_terminal ){
            return;
        }
        if( nullptr == name || '\0' == name[0] ){
            m_terminal->write_ro(RODT_ATTR("''"));
        }else{
            m_terminal->write(name);
        }
    }

    /**
     * @brief Writes "<prefix><what> : <reason>", the way a command names what it
     *        failed on and why, in words, or by its code when the code has no
     *        words yet; the caller places the line.
     * @param prefix The read only text before what failed, e.g. "dd: ".
     * @param what What failed, usually a path.
     * @param code The code it failed with.
     */
    void writeFailure(const char *prefix, const char *what, int32_t code){
        if( nullptr == m_terminal ){
            return;
        }
        m_terminal->write_ro(prefix);
        writeName(what);
        m_terminal->write_ro(RODT_ATTR(" : "));
        const char *reason = ErrorToText(code);
        if( nullptr != reason ){
            m_terminal->write_ro(reason);
        }else{
            m_terminal->write(code);
        }
    }

    /**
     * @brief Outputs the command result to the terminal.
     * @param res The result of the command execution.
     */
    void ResultToTerminal(pdi_err_t res){
        if( nullptr != m_terminal &&
            CMD_ERROR_AGAIN != res &&
            CMD_ERROR_INTR != res &&
            CMD_RESULT_FALSE != res &&
            PDI_OK != res &&
            !isWaitingForOption()
        ){
            m_terminal->writeln();
            m_terminal->write_ro(RODT_ATTR("CmdErr : "));
            m_terminal->write((int32_t)res);
            // For argument-shaped failures, append the command's usage line
            // right below the error code — the command already provides it via
            // getUsage(), so we avoid duplicating the string in every command.
            if( res == CMD_ERROR_ARGS_MISSING ||
                res == CMD_ERROR_INVAL ||
                res == CMD_ERROR_OPT ){
                const char *u = this->getUsage();
                if( nullptr != u ){
                    m_terminal->writeln();
                    m_terminal->write_ro(RODT_ATTR("usage: "));
                    m_terminal->write_ro(u);
                }
            }
            // switch (res){
            // case CMD_ERROR_INVAL:
            //     // m_terminal->write_ro(RODT_ATTR("Arg Error"));
            //     // break;
            // case CMD_ERROR_ARGS_MISSING:
            //     // m_terminal->write_ro(RODT_ATTR("Arg Missing"));
            //     // break;
            // case CMD_ERROR_NOENT:
            //     // m_terminal->write_ro(RODT_ATTR("CMD Not Found"));
            //     // break;
            // case CMD_ERROR_INVALID:
            //     // m_terminal->write_ro(RODT_ATTR("CMD invalid"));
            //     // break;
            // case CMD_ERROR_OPT:
            //     // m_terminal->write_ro(RODT_ATTR("Option invalid"));
            //     // break;
            // case CMD_ERROR_PERM:
            //     // m_terminal->write_ro(RODT_ATTR("Required login"));
            //     // break;
            // case CMD_ERROR_ACCES:
            //     // m_terminal->write_ro(RODT_ATTR("Wrong Credential"));
            //     // break;
            // case CMD_ERROR_CANCELED:
            //     // m_terminal->write_ro(RODT_ATTR("Aborted!"));
            //     // break;
            // case CMD_ERROR_UNSET:
            //     // m_terminal->write_ro(RODT_ATTR("Unknown"));
            //     // break;
            // // case PDI_OK:
            //     // m_terminal->write_ro(RODT_ATTR("Success"));
            //     // break;
            // default:
            //     break;
            // }
            m_terminal->writeln();
        }
    }

    /**
     * @brief Checks if the command requires authentication.
     * @return True if authentication is required, false otherwise.
     */
    virtual bool needauth() { return false; }

    /**
     * @brief Whether the currently-awaited option should be entered with echo suppressed.
     */
    virtual bool wantsMaskedInput() { return false; }

    /**
     * @brief Whether a line naming this command with these words holds a secret, so it is kept out of history.
     * @param operands The number of words after the command name.
     * @param first The first of them, not terminated; nullptr when there is none.
     * @param firstlen Its length.
     */
    virtual bool carriesSecret(uint16_t operands, const char *first, int16_t firstlen) const { return false; }

    /**
     * @brief Whether a waiting command manages the session line buffer itself.
     *        When true the input loop won't wipe the buffer between inputs, so
     *        the command can preload it (e.g. an in-place line editor).
     */
    virtual bool preservesLineBuffer() { return false; }

    /**
     * @brief Whether a waiting command leaves typed keys for the shell. When true
     *        the input loop only looks for ctrl+c and keeps every other key until
     *        the command is done (e.g. a timed wait).
     */
    virtual bool holdsInput() { return false; }

    /**
     * @brief Keeps what follows this command on its line, for a command that
     *        waits for time, so the shell can run it once the wait is over.
     */
    virtual void keepLineTail(const pdiutil::string &line, uint16_t next) {}

    /**
     * @brief Hands back the line kept by keepLineTail and the pipeline to go on
     *        from; false when nothing was kept.
     */
    virtual bool takeLineTail(pdiutil::string &line, uint16_t &next) { return false; }

    /**
     * @brief Whether a waiting command paints the active input line itself.
     *        When true the input loop stops echoing typed characters, edits and
     *        cursor moves, and routes every keystroke to the command so it can
     *        render (e.g. a horizontally scrolling line editor).
     */
    virtual bool managesLineRender() { return false; }

    /**
     * @brief Returns a one-line usage description of the command in RO/flash
     *        memory (must be `RODT_ATTR`-wrapped). Read with `write_ro`.
     *        Backs `help` output and the `usage:` line printed on argument
     *        errors. Default returns nullptr — commands that haven't been
     *        migrated print nothing beyond their name in `help`.
     *
     *        Recommended format:
     *            "<verb> [args]  brief description"
     *        e.g. "kill p=<pid> [s=<sig>]  signal a scheduler task by pid"
     * @return RO string pointer, or nullptr if the command has no usage line.
     */
    virtual const char* getUsage() const { return nullptr; }

    /**
     * @brief Executes the command logic.
     * @return The result of the command execution.
     */
    virtual pdi_err_t execute(cmd_term_inseq_t terminputaction) = 0;

    /**
     * What the argument at this position names, so the line editor knows what to
     * offer for it. Paths suit most commands, which is why that is the default.
     */
    virtual cmd_complete_t completionFor(uint8_t argindex) const { return CMD_COMPLETE_PATH; }

    /**
     * @brief Executes the terminal input action.
     * @param terminputaction The terminal input action to execute.
     * @return The result of the command execution.
     */
    virtual pdi_err_t executeTermInputAction(cmd_term_inseq_t terminputaction){

        if( terminputaction == CMD_TERM_INSEQ_CTRL_C ||
            terminputaction == CMD_TERM_INSEQ_CTRL_Z ){
            m_status = CMD_STATUS_INACTIVE;
            ClearOptions();
            m_waitingoptionindx = -1;
            return CMD_ERROR_CANCELED;
        }
        return m_result;
    }
    
} cmd_t;

#endif
