/************************** Input/Output Interface ***************************
This file is part of the PDI stack.

This is free software. You can redistribute it and/or modify it but without any
warranty.

The iIOInterface class defines an abstract interface for input/output operations.
It provides a standardized API for connecting, disconnecting, sending, and receiving
data. This interface is designed to be implemented by various communication backends
such as serial, network, or other I/O devices.

Author          : Suraj I.
Created Date    : 1st Jan 2024
******************************************************************************/

#ifndef _I_IO_INTERFACE_H_
#define _I_IO_INTERFACE_H_

#include "DataTypeDef.h"
#include "StringOperations.h"
#include "DataTypeConversions.h"

/**
 * @class iIOInterface
 * @brief Abstract interface for input/output operations.
 *
 * The iIOInterface class provides a set of virtual methods for managing connections,
 * sending data, receiving data, and checking connection states. It is designed to
 * be implemented by specific I/O backends such as serial communication or network
 * sockets.
 */
class iIOInterface
{

public:
  /**
   * @brief Constructor for the iIOInterface class.
   *
   * Initializes the iIOInterface object.
   */
  iIOInterface() {}

  /**
   * @brief Destructor for the iIOInterface class.
   *
   * Cleans up resources used by the iIOInterface object.
   */
  virtual ~iIOInterface() {}

  // Connection management APIs

  /**
   * @brief Connects to a host using an IP address and port.
   * @param host Pointer to the host IP address.
   * @param port The port number to connect to.
   * @return Connection status (0 for success, negative for failure).
   */
  virtual int16_t connect(const uint8_t *host, uint16_t port) { return -1; }

  /**
   * @brief Connects using a port and speed (e.g., for serial communication).
   * @param port The port number to connect to.
   * @param speed The communication speed (e.g., baud rate).
   * @return Connection status (0 for success, negative for failure).
   */
  virtual int16_t connect(uint16_t port, uint64_t speed) { return -1; }

  /**
   * @brief Disconnects the current connection.
   * @return Disconnection status (0 for success, negative for failure).
   */
  virtual int16_t disconnect() = 0;

  /**
   * @brief Opens a connection using a port and speed.
   * @param port The port number to open (default is 0).
   * @param speed The communication speed (default is 115200).
   * @return Connection status (0 for success, negative for failure).
   */
  virtual int16_t open(uint16_t port = 0, uint64_t speed = 115200) { return connect(port, speed); }

  /**
   * @brief Closes the current connection.
   * @return Disconnection status (0 for success, negative for failure).
   */
  virtual int16_t close() { return disconnect(); }

  // Data sending APIs

  /**
   * @brief Writes a single byte of data.
   * @param c The byte to write.
   * @return Number of bytes written.
   */
  virtual int32_t write(uint8_t c) = 0;

  /**
   * @brief Writes a string of bytes.
   * @param c_str Pointer to the byte string.
   * @return Number of bytes written.
   */
  virtual int32_t write(const uint8_t *c_str) = 0;

  /**
   * @brief Writes a specified number of bytes.
   * @param c_str Pointer to the byte string.
   * @param size The number of bytes to write.
   * @return Number of bytes written.
   */
  virtual int32_t write(const uint8_t *c_str, uint32_t size) = 0;

  /**
   * @brief Writes a single character.
   * @param c The character to write.
   * @return Number of bytes written.
   */
  virtual int32_t write(char c) { return write((uint8_t)c); }

  /**
   * @brief Writes a string of characters.
   * @param c_str Pointer to the character string.
   * @return Number of bytes written.
   */
  virtual int32_t write(const char *c_str) { if(c_str) return write((const uint8_t *)c_str); return 0; }

  /**
   * @brief Writes a specified number of characters.
   * @param c_str Pointer to the character string.
   * @param size The number of characters to write.
   * @return Number of bytes written.
   */
  virtual int32_t write(const char *c_str, uint32_t size) { if(c_str) return write((const uint8_t *)c_str, size); return 0; }

  /**
   * @brief Writes one column of a table: the text padded with spaces to the width
   *        given, on the left or the right, then the space that ends the column.
   *        Unlike write_pad the text is never cut, so a column sized to its widest
   *        value shows every value whole.
   * @param c_str The text.
   * @param width The column width.
   * @param alignright Pad before the text rather than after it.
   * @return Number of bytes written.
   */
  int32_t write_column(const char *c_str, uint32_t width, bool alignright = false) {
    uint32_t size = (nullptr != c_str) ? (uint32_t)strlen(c_str) : 0;
    int32_t written = 0;
    for (uint32_t i = size; alignright && i < width; i++) {
      written += write((uint8_t)' ');
    }
    if (size > 0) {
      written += write(c_str);
    }
    for (uint32_t i = size; !alignright && i < width; i++) {
      written += write((uint8_t)' ');
    }
    written += write((uint8_t)' ');
    return written;
  }

  /**
   * @brief Writes a specified number of characters.
   * @param c_str Pointer to the character string.
   * @param maxsize The maximum number of characters to write.
   * @param prepad If true, pads before the string; otherwise, pads after.
   * @param pad The character to use for padding (default is space).
   * @return Number of bytes written.
   */
  virtual int32_t write_pad(const char *c_str, uint32_t maxsize, bool prepad=false, char pad=' ') {
    uint32_t size = strlen(c_str);
    if (size < maxsize) {

      for (size_t i = 0; prepad && (i < maxsize - size); i++) {
        write((uint8_t)pad);
      }

      write(c_str);

      for (size_t i = 0; !prepad && (i < maxsize - size); i++){
        write((uint8_t)pad);
      }

      return maxsize;
    } 
    return write(c_str, maxsize); 
  }

  /**
   * @brief Writes a newline character.
   * @return Number of bytes written.
   */
  virtual int32_t putln() { return write(TERMINAL_NEW_LINE); }

  /**
   * @brief Writes a character followed by a newline.
   * @param c The character to write.
   * @return Number of bytes written.
   */
  virtual int32_t writeln(char c) { return (write(c) + putln()); }

  /**
   * @brief Writes a string followed by a newline.
   * @param c_str The string to write.
   * @return Number of bytes written.
   */
  virtual int32_t writeln(const char *c_str = "") { return (write(c_str) + putln()); }

  /**
   * @brief Writes a string of characters followed by a newline.
   * @param c_str Pointer to the character string.
   * @param size The number of characters to write.
   * @return Number of bytes written.
   */
  virtual int32_t writeln(const char *c_str, uint32_t size) { return (write(c_str, size) + putln()); }

  /**
   * @brief Writes an integer value as a string.
   * @param val The integer value to write.
   * @return Number of bytes written.
   */
  virtual int32_t write(int32_t val) {
    char tembuff[25];
    memset(tembuff, 0, 25);
    __sprintf(tembuff, "%d", val);
    return write(tembuff);
  }

  /**
   * @brief Writes a long integer value as a string.
   * @param val The long integer value to write.
   * @return Number of bytes written.
   */
  virtual int32_t write(int64_t val) {
    char tembuff[25];
    memset(tembuff, 0, 25);
    Int64ToString(val, tembuff, sizeof(tembuff), 0);
    return write(tembuff);
  }

  /**
   * @brief Writes an unsigned integer value as a string.
   * @param val The unsigned integer value to write.
   * @param hex If true, writes the value in hexadecimal format.
   * @param cap If true, uses uppercase letters for hexadecimal.
   * @return Number of bytes written.
   */
  virtual int32_t write(uint32_t val, bool hex = false, bool cap = false) {
    char tembuff[25];
    memset(tembuff, 0, 25);
    __sprintf(tembuff, hex ? (cap ? "%X" : "%x") : "%u", val);
    return write(tembuff);
  }

  /**
   * @brief Writes a floating-point value as a string.
   * @param val The floating-point value to write.
   * @return Number of bytes written.
   */
  virtual int32_t write(double val) {
    char tembuff[25];
    memset(tembuff, 0, 25);
    __sprintf(tembuff, "%f", val);
    return write(tembuff);
  }

  /**
   * @brief Writes an integer value followed by a newline.
   * @param val The integer value to write.
   * @return Number of bytes written.
   */
  virtual int32_t writeln(int32_t val) { return (write(val) + putln()); }

  /**
   * @brief Writes a long integer value followed by a newline.
   * @param val The long integer value to write.
   * @return Number of bytes written.
   */
  virtual int32_t writeln(int64_t val) { return (write(val) + putln()); }

  /**
   * @brief Writes a floating-point value followed by a newline.
   * @param val The floating-point value to write.
   * @return Number of bytes written.
   */
  virtual int32_t writeln(double val) { return (write(val) + putln()); }

  /**
   * @brief Writes an unsigned integer value followed by a newline.
   * @param val The unsigned integer value to write.
   * @param hex If true, writes the value in hexadecimal format.
   * @param cap If true, uses uppercase letters for hexadecimal.
   * @return Number of bytes written.
   */
  virtual int32_t writeln(uint32_t val, bool hex = false, bool cap = false) { return (write(val, hex, cap) + putln()); }

  /**
   * @brief Writes a read-only string.
   * @param c_str The string to write.
   * @return Number of bytes written.
   */
  virtual int32_t write_ro(const char *c_str) { return 0; }

  /**
   * @brief Writes a read-only string followed by a newline.
   * @param c_str The string to write.
   * @return Number of bytes written.
   */
  virtual int32_t writeln_ro(const char *c_str) { return (write_ro(c_str) + putln()); }

  /**
   * @brief Writes a specified number of characters from read only region.
   * @param c_str Pointer to the ro character string.
   * @param len length of the ro character string.
   * @param maxsize The maximum number of characters to write.
   * @param prepad If true, pads before the string; otherwise, pads after.
   * @param pad The character to use for padding (default is space).
   * @return Number of bytes written.
   */
  virtual int32_t write_pad_ro(const char *c_str, uint32_t len, uint32_t maxsize, bool prepad=false, char pad=' ') {
    if (len < maxsize) {
      for (uint32_t i = 0; prepad && (i < maxsize - len); i++) {
        write((uint8_t)pad);
      }
      write_ro(c_str);
      for (uint32_t i = 0; !prepad && (i < maxsize - len); i++) {
        write((uint8_t)pad);
      }
      return maxsize;
    }
    return write_ro(c_str);
  }

  // Data receiving APIs

  /**
   * @brief Reads a single byte of data.
   * @return The byte read.
   */
  virtual uint8_t read() = 0;

  /**
   * @brief Reads a specified number of bytes into a buffer.
   * @param buf Pointer to the buffer to store the data.
   * @param size The number of bytes to read.
   * @return Number of bytes read.
   */
  virtual int32_t read(uint8_t *buf, uint32_t size) = 0;

  // Utility APIs

  /**
   * @brief Checks the number of bytes available to read.
   * @return Number of bytes available.
   */
  virtual int32_t available() = 0;
  virtual bool availableforwrite(uint32_t size) { return true; }

  /**
   * @brief Whether every further write is refused for good, as by a pipe that
   *        filled with no reader to drain it, so a writer can stop.
   */
  virtual bool writeRefused() const { return false; }

  /**
   * @brief Writes bytes exactly as given, where write may tidy a command's line
   * ends for a non terminal.
   */
  virtual int32_t writeData(const uint8_t *c_str, uint32_t size) { return write(c_str, size); }

  /**
   * @brief Reads until provided char not get.
   * @param _outstr Reference to the string to store the accumulated data.
   * @param _delimiter The character to read until.
   * @param _yield Optional callback function to yield control during reading.
   * This function reads bytes from the input until it encounters the specified delimiter character.
   * If the delimiter is found, it stops reading and returns the accumulated string.
   * If the delimiter is not found, it continues reading until no more bytes are available.
   * If a null byte (0) is encountered, it also stops reading.
   * A byte the string has no room for is left unread, so a growth the heap
   * refuses ends the read early instead of losing input.
   * @return The accumulated string.
   */
  virtual void readStringUntil(pdiutil::string &_outstr, char _delimiter, bool _keepdelimiterinstr = false, const CallBackVoidArgFn &_yield = nullptr, uint32_t _maxlen = 0) {

    uint8_t c = 0;
    uint32_t len = 0;
    uint32_t cap = (_maxlen > 0) ? _maxlen : IO_READ_SPAN_MAX;

    if(_yield != nullptr) {
      _yield();
    }

    while (available() > 0) {
      if (_outstr.size() >= _outstr.capacity()) {
        _outstr.reserve(_outstr.size() + (_outstr.size() >> 1) + 16);
        if (_outstr.size() >= _outstr.capacity()) {
          break;
        }
      }
      // Read a byte from the input
      c = read();
      if (_delimiter != 0 && c == _delimiter) {
        if(_keepdelimiterinstr)
          _outstr += c;
        break;
      }
      _outstr += c;
      if(_yield != nullptr) {
        _yield();
      }
      len++;
      if (len >= cap) {
        break; // Stop reading if max length is reached
      }
    }
  }

  /**
   * @brief Reads a line of text until a newline character is encountered.
   * @param _outstr Reference to the string to store the line.
   * @param _yield Optional callback function to yield control during reading.
   * This function reads bytes from the input until it encounters a newline character ('\n').
   * It accumulates the read characters into the provided string.
   */
  virtual void readLine(pdiutil::string &_outstr, const CallBackVoidArgFn &_yield = nullptr, uint32_t _maxlen = 0){
    _outstr.clear();
    readStringUntil(_outstr, '\r', false, _yield, _maxlen);
    readStringUntil(_outstr, '\n', false, _yield, _maxlen);
  }

  /**
   * @brief Checks if the connection is active.
   * @return Connection status (1 for connected, 0 for disconnected).
   */
  virtual int8_t connected() = 0;

  /**
   * @brief Checks if the connection is open.
   * @return Connection status (1 for open, 0 for closed).
   */
  virtual int8_t isopen() { return connected(); }

  /**
   * @brief Closes one side of the stream and keeps the other: after IO_SHUT_WRITE
   *        the peer reads to its end while this side still reads what it sends.
   * @param how IO_SHUT_READ, IO_SHUT_WRITE or IO_SHUT_BOTH.
   * @return PDI_OK, or PDI_ERR_NOT_SUPPORTED where the stream has no half close.
   */
  virtual pdi_err_t shutdown(io_shut_t how) { (void)how; return PDI_ERR_NOT_SUPPORTED; }

  /**
   * @brief What the stream is ready for now, without waiting: built on available(),
   *        availableforwrite() and connected(), unless a transport knows better.
   * @param events IO_READY_READ and/or IO_READY_WRITE asked for.
   * @return The ready bits among those asked, IO_READY_HANGUP whenever the stream is
   *         not connected (and readable then, so a reader meets the end).
   */
  virtual io_ready_t poll(io_ready_t events)
  {
    io_ready_t ready = 0;
    if ((events & IO_READY_READ) && available() > 0) ready |= IO_READY_READ;
    if (connected() <= 0)
    {
      ready |= IO_READY_HANGUP;
      if (events & IO_READY_READ) ready |= IO_READY_READ;
      return ready;
    }
    if ((events & IO_READY_WRITE) && availableforwrite(1)) ready |= IO_READY_WRITE;
    return ready;
  }

  /**
   * @brief Whether both directions are closed or the connection was reset, so
   *        nothing more can be read or sent.
   * @return true once hung up.
   */
  bool hungUp() { return 0 != (poll(0) & IO_READY_HANGUP); }

  /**
   * @brief Whether the stream is still worth serving: connected, or its peer
   *        has ended its sending but left input unread that can still be
   *        answered.
   * @return true while there is a peer to serve.
   */
  bool live() { return connected() > 0 || (available() > 0 && !hungUp()); }

  /**
   * @brief Flushes the I/O buffer.
   * @param flushtype Which side to act on; output only unless asked otherwise.
   */
  virtual void flush(int16_t flushtype = FLUSH_TX) {}

  /**
   * @brief Is secure flag.
   */
  virtual bool isSecure() { return false; }

  /**
   * @brief Commit IO operations in case if queued.
   * @return return respective status. depends on operations done inside commit.
   */
  virtual int32_t commit() { return 0; };
};


/**
 * @class iTerminalInterface
 * @brief Interface for terminal-specific operations.
 *
 * The iTerminalInterface class extends the iIOInterface class and provides
 * additional methods for terminal-specific operations such as cursor movement,
 * text color, and background color.
 */
class iTerminalInterface : public iIOInterface
{
public:
  /**
   * @brief Constructor for the iTerminalInterface class.
   *
   * Initializes the iTerminalInterface object.
   */
  iTerminalInterface(): m_terminal_type(TERMINAL_TYPE_SERIAL), m_column_width(80), m_row_count(24)
#ifdef ENABLE_CONTEXTUAL_EXECUTION
    , m_holders(1), m_hungup(false)
#endif
  {}

  /**
   * @brief Destructor for the iTerminalInterface class.
   *
   * Cleans up resources used by the iTerminalInterface object.
   */
  virtual ~iTerminalInterface() {}

  /**
   * @brief Erases the display and sets the cursor to home position.
   * @param None
   * @return None
   */
  void csi_erase_display()
  {
    write_ro(RODT_ATTR(TERMINAL_ESCAPE_SEQ));
    write_ro(RODT_ATTR("2J"));
    write_ro(RODT_ATTR(TERMINAL_ESCAPE_SEQ));
    write_ro(RODT_ATTR("H"));
  }

  /**
   * @brief Erases in the current line.
   * @param lineerasemode The mode for erasing in the current line.
   * 0: Erase from cursor to end of line
   * 1: Erase from beginning of line to cursor
   * 2: Erase entire line
   * @return None
   */
  void csi_erase_in_line(int32_t lineerasemode)
  {
    write_ro(RODT_ATTR(TERMINAL_ESCAPE_SEQ));
    write(lineerasemode);
    write_ro(RODT_ATTR("K"));
  }

  /**
   * @brief Moves the cursor to the home position (top-left corner).
   * @param None
   * @return None
   */ 
  void csi_cursor_home()
  {
    write_ro(RODT_ATTR(TERMINAL_ESCAPE_SEQ));
    write_ro(RODT_ATTR("H"));
  }

  /**
   * @brief Device status report
   * @param None
   * @return None
   */ 
  void csi_dsr()
  {
    write_ro(RODT_ATTR(TERMINAL_ESCAPE_SEQ));
    write_ro(RODT_ATTR("6n"));
  }

  /**
   * @brief Moves the cursor to a specified position.
   * @param x The x-coordinate (column) to move to.
   * @param y The y-coordinate (row) to move to.
   * @return None
   */
  void csi_cursor_move(uint16_t x, uint16_t y)
  {
    write_ro(RODT_ATTR(TERMINAL_ESCAPE_SEQ));
    write((int32_t)y);
    write((uint8_t)';');
    write((int32_t)x);
    write_ro(RODT_ATTR("H"));
  }


  /**
   * @brief Moves the cursor left by a specified number of steps.
   * @param steps The number of steps to move left (default is 1).
   * @return None
   */
  void csi_cursor_move_left(int32_t steps=1)
  {
    if(steps <= 0) return;
    write_ro(RODT_ATTR(TERMINAL_ESCAPE_SEQ));
    write(steps);
    write_ro(RODT_ATTR("D"));
  }


  /**
   * @brief Moves the cursor right by a specified number of steps.
   * @param steps The number of steps to move right (default is 1).
   * @return None
   */
  void csi_cursor_move_right(int32_t steps=1)
  {
    if(steps <= 0) return;
    write_ro(RODT_ATTR(TERMINAL_ESCAPE_SEQ));
    write(steps);
    write_ro(RODT_ATTR("C"));
  }

  /** 
   * @brief Moves the cursor up by a specified number of steps.
   * @param steps The number of steps to move up (default is 1).
   * @return None
   */
  void csi_cursor_move_up(int32_t steps=1)
  {
    if(steps <= 0) return;
    write_ro(RODT_ATTR(TERMINAL_ESCAPE_SEQ));
    write(steps);
    write_ro(RODT_ATTR("A"));
  }

  /**
   * @brief Moves the cursor down by a specified number of steps.
   * @param steps The number of steps to move down (default is 1).
   * @return None
   */
  void csi_cursor_move_down(int32_t steps=1)
  {
    if(steps <= 0) return;
    write_ro(RODT_ATTR(TERMINAL_ESCAPE_SEQ));
    write(steps);
    write_ro(RODT_ATTR("B"));
  }
  
  /**
   * @brief Set the text color using ANSI escape codes.
   * @param color The color code (0-255) for the text.
   * @return None
   */
  // void csi_set_text_color(uint8_t color)
  // {
  //   write_ro(RODT_ATTR(TERMINAL_ESCAPE_SEQ));
  //   write_ro(RODT_ATTR("38;5;"));
  //   write(color);
  //   write_ro(RODT_ATTR("m"));
  // }

  /**
   * @brief Set the background color using ANSI escape codes.
   * @param color The color code (0-255) for the background.
   * @return None
   */
  // void csi_bg_color(uint8_t color)
  // {
  //   write_ro(RODT_ATTR(TERMINAL_ESCAPE_SEQ));
  //   write_ro(RODT_ATTR("48;5;"));
  //   write(color);
  //   write_ro(RODT_ATTR("m"));
  // }

  /**
   * @brief Enables reverse video (swaps foreground/background), giving a
   *        light-background bar with dark text on a typical dark terminal.
   * @param None
   * @return None
   */
  void csi_reverse_video()
  {
    write_ro(RODT_ATTR(TERMINAL_ESCAPE_SEQ));
    write_ro(RODT_ATTR("7m"));
  }

  /**
   * @brief Resets the text and background color to default.
   * @param None
   * @return None
   */
  void csi_reset_style_color()
  {
    write_ro(RODT_ATTR(TERMINAL_ESCAPE_SEQ));
    write_ro(RODT_ATTR("0m"));
  }

  /**
   * @brief With timestamp will print timestamp first
   * derived class should implement this function to print timestamp
   * @param None
   * @return this
   */
  virtual iTerminalInterface* with_timestamp()
  {
    return this;
  }

  /**
   * @brief Sets the terminal type.
   * @param type The terminal type to set.
   */
  void set_terminal_type(terminal_types_t type)
  {
    m_terminal_type = type;
  }

  /**
   * @brief Gets the terminal type.
   * @return The current terminal type.
   */
  terminal_types_t get_terminal_type() const
  {
    return m_terminal_type;
  }

  /**
   * @brief Sets the terminal width in columns.
   * @param columns The number of columns; ignored when zero.
   */
  void set_column_width(uint16_t columns)
  {
    if( columns > 0 ) m_column_width = columns;
  }

  /**
   * @brief Gets the terminal width in columns.
   * @return The current column width.
   */
  uint16_t get_column_width() const
  {
    return m_column_width;
  }

  /**
   * @brief Sets the terminal height in rows.
   * @param rows The number of rows; ignored when zero.
   */
  void set_row_count(uint16_t rows)
  {
    if( rows > 0 ) m_row_count = rows;
  }

  /**
   * @brief Gets the terminal height in rows.
   * @return The current row count.
   */
  uint16_t get_row_count() const
  {
    return m_row_count;
  }

  /**
   * @brief Takes one more hold on the terminal for a task that prints to it; the
   * one who made the terminal holds the first.
   */
  void retainTerminal()
  {
#ifdef ENABLE_CONTEXTUAL_EXECUTION
    CRITICAL_SECTION_ENTER
    m_holders++;
    CRITICAL_SECTION_EXIT
#endif
  }

  /**
   * @brief Gives up one hold on the terminal, freeing it when that was the last;
   * the caller's pointer is cleared either way.
   */
  template <typename T>
  static void releaseTerminal(T *&terminal)
  {
    if (nullptr == terminal) {
      return;
    }
#ifdef ENABLE_CONTEXTUAL_EXECUTION
    iTerminalInterface *held = terminal;
    bool last = false;
    CRITICAL_SECTION_ENTER
    last = (0 == --held->m_holders);
    CRITICAL_SECTION_EXIT
    if (!last) {
      terminal = nullptr;
      return;
    }
#endif
    pdiutil::safe_delete(terminal);
  }

  /**
   * @brief Marks the terminal's session as ended, or begun again when false, so
   * nothing a task writes after the end reaches it.
   */
  void setHungUp(bool hungup)
  {
#ifdef ENABLE_CONTEXTUAL_EXECUTION
    __atomic_store_n(&m_hungup, hungup, __ATOMIC_RELEASE);
#endif
  }

  /**
   * @brief Whether the terminal's session has ended.
   */
  bool isHungUp() const
  {
#ifdef ENABLE_CONTEXTUAL_EXECUTION
    return __atomic_load_n(&m_hungup, __ATOMIC_ACQUIRE);
#else
    return false;
#endif
  }

  private:
    terminal_types_t m_terminal_type;
    uint16_t m_column_width;
    uint16_t m_row_count;
#ifdef ENABLE_CONTEXTUAL_EXECUTION
    uint16_t m_holders;
    bool m_hungup;
#endif
};

#endif
