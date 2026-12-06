/********************** String Operations Utility *****************************
This file is part of the PDI stack.

This is free software. You can redistribute it and/or modify it but without any
warranty.

The StringOperations utility provides a collection of helper functions for
manipulating and processing strings. These functions include searching,
trimming, comparing, and converting strings, as well as performing operations
like finding and replacing substrings.

Author          : Suraj I.
Created Date    : 1st June 2019
******************************************************************************/

#ifndef __STRING_OPERATIONS_H__
#define __STRING_OPERATIONS_H__

#include "DataTypeDef.h"

/**
 * @brief Finds the first occurrence of a substring in a string.
 * @param str The main string to search in.
 * @param substr The substring to search for.
 * @param _len The maximum length to search (default is 300).
 * @return The index of the first occurrence of the substring, or -1 if not found.
 */
int __strstr(const char *str, const char *substr, int _len = 300);

/**
 * @brief Finds the first occurrence of a substring that is not inside quotes.
 * A quoted run is text, so a separator within one belongs to the value rather
 * than to whatever is scanning for it.
 * @param str The main string to search in.
 * @param substr The substring to search for.
 * @param _len The maximum length to search (default is 300).
 * @return The index of the first unquoted occurrence, or -1 if not found.
 */
int __strstr_unquoted(const char *str, const char *substr, int _len = 300);

/**
 * @brief Finds the first occurrence of a substring in a length delimited buffer.
 * Unlike the null terminated variant this one is binary safe, it never stops
 * on a null byte and searches the whole given length.
 * @param str The main buffer to search in.
 * @param _strlen The number of valid bytes in the buffer.
 * @param substr The substring to search for.
 * @param _substrlen The length of the substring.
 * @param _from The buffer offset to start searching from.
 * @return The index of the first occurrence of the substring, or -1 if not found.
 */
int32_t __strstr(const char *str, uint32_t _strlen, const char *substr, uint32_t _substrlen, uint32_t _from = 0);

/**
 * @brief Whether a name matches a shell glob: `*` any run, `?` one character, `[...]` a set
 * or range, `[!...]` its complement, and a backslash taking the next character literally.
 * @param _pattern The glob to match against.
 * @param _plen The length of the glob.
 * @param _str The name to test.
 * @param _slen The length of the name.
 * @return True when the whole name matches the whole glob.
 */
bool __glob_match(const char *_pattern, uint32_t _plen, const char *_str, uint32_t _slen);

/**
 * @brief The 32 bit FNV-1a hash of a run of bytes, for telling lines apart cheaply.
 * @param _data The bytes to hash.
 * @param _len The number of bytes.
 * @return The hash value.
 */
uint32_t __hash32(const char *_data, uint32_t _len);

/**
 * Appends text as one fixed width column, padding it out or truncating it to
 * the width, the way iTerminalInterface::write_pad writes one.
 */
void __append_padded(pdiutil::string &_out, const char *_str, uint32_t _width, bool _prepad = false, char _pad = ' ');

/**
 * Appends a number as one fixed width column.
 */
void __append_padded_num(pdiutil::string &_out, int64_t _value, uint32_t _width, bool _prepad = false, char _pad = ' ');

/**
 * Appends text as the body of a json string, escaping quotes, backslashes and
 * control characters.
 */
void __append_json_escaped(pdiutil::string &_out, const char *_str);

/**
 * The nth whitespace separated field of a line, empty where the line is short.
 */
bool __line_field(const pdiutil::string &line, uint8_t index, pdiutil::string &out);

/**
 * Splits text at each separator, keeping an empty piece between two separators but
 * not an empty last piece.
 */
void __split(const pdiutil::string &_str, char _sep, pdiutil::vector<pdiutil::string> &_out);

/**
 * Whether a separated list holds the item as one of its pieces, whole.
 */
bool __list_contains(const pdiutil::string &_list, char _sep, const pdiutil::string &_item);

/**
 * Takes every trailing copy of the character off the text, keeping a text that is
 * only that character.
 */
void __strip_trailing(pdiutil::string &_str, char _ch);

/**
 * Whether two byte runs of the given length are equal, reading every byte so the
 * time taken does not depend on where they first differ.
 */
bool __are_bytes_equal(const uint8_t *_a, const uint8_t *_b, uint32_t _len);

/**
 * @brief Whether the character is a letter.
 * @param c The character to test.
 * @return True when the character is a to z in either case.
 */
bool __is_alpha(char c);

/**
 * @brief Whether the character is a decimal digit.
 * @param c The character to test.
 * @return True when the character is 0 to 9.
 */
bool __is_digit(char c);

/**
 * @brief Whether the character is a letter or a decimal digit.
 * @param c The character to test.
 * @return True when the character is alphanumeric.
 */
bool __is_alnum(char c);

/**
 * @brief Whether the character separates words without ending the line.
 * @param c The character to test.
 * @return True when the character is a space or a tab.
 */
bool __is_blank(char c);

/**
 * @brief Trims leading and trailing whitespace from a string.
 * @param str The string to trim.
 * @param _overflow_limit The maximum length of the string (default is 300).
 * @return A pointer to the trimmed string.
 */
char *__strtrim(char *str, uint16_t _overflow_limit = 300);

/**
 * @brief Trims leading and trailing occurrences of a specific character from a string.
 * @param str The string to trim.
 * @param _val The character to trim.
 * @param _overflow_limit The maximum length of the string (default is 300).
 * @return A pointer to the trimmed string.
 */
char *__strtrim_val(char *str, char _val, uint16_t _overflow_limit = 300);

/**
 * @brief Compares two strings for equality.
 * @param str1 The first string to compare.
 * @param str2 The second string to compare.
 * @param _overflow_limit The maximum length of the strings (default is 300).
 * @return True if the strings are equal, false otherwise.
 */
bool __are_str_equals(const char *str1, const char *str2, uint16_t _overflow_limit = 300);

/**
 * @brief Copies text into a fixed buffer, zero filling the buffer first.
 * @param dest The buffer to copy into.
 * @param destsize The size of the buffer in bytes.
 * @param src The text to copy.
 * @param srclen The number of bytes of text.
 * @return True if the text and its terminator fit, false with the buffer untouched otherwise.
 */
bool __copy_to_buffer(char *dest, uint32_t destsize, const char *src, uint32_t srclen);

/**
 * @brief Compares two character arrays for equality.
 * @param array1 The first array to compare.
 * @param array2 The second array to compare.
 * @param len The length of the arrays to compare (default is 300).
 * @return True if the arrays are equal, false otherwise.
 */
bool __are_arrays_equal(const char *array1, const char *array2, uint16_t len = 300);

/**
 * @brief Appends an unsigned integer to a string buffer using a specified format.
 * @param _str The string buffer to append to.
 * @param _format The format string (e.g., "%u").
 * @param _value The unsigned integer value to append.
 * @param _len The maximum length of the string buffer.
 */
void __appendUintToBuff(char *_str, const char *_format, uint32_t _value, int _len);

/**
 * @brief Converts an IP address from integer format to string format.
 * @param _str The string buffer to store the IP address.
 * @param _ip The IP address in integer format (4 bytes).
 * @param _len The maximum length of the string buffer (default is 15).
 */
void __int_ip_to_str(char *_str, uint8_t *_ip, int _len = 15);

/**
 * @brief Converts an IP address from string format to integer format.
 * @param _str The IP address in string format.
 * @param _ip The buffer to store the IP address in integer format (4 bytes).
 * @param _len The maximum length of the string (default is 15).
 * @param _clear_str_after_done If true, clears the string after conversion (default is true).
 */
void __str_ip_to_int(char *_str, uint8_t *_ip, int _len = 15, bool _clear_str_after_done = true);

/**
 * @brief Finds and replaces a substring in a string.
 * @param _str The main string to modify.
 * @param _find_str The substring to find.
 * @param _replace_with The substring to replace with.
 * @param _occurence The number of occurrences to replace.
 * @param _max_len Capacity of _str including the terminator. The result is
 * written back only when it fits; -1 allows no growth beyond the current text.
 */
void __find_and_replace(char *_str, const char *_find_str, const char *_replace_with, int _occurence, int32_t _max_len = -1);

/**
 * @brief Extracts a value from a JSON string based on a key.
 * @param _str The JSON string to parse.
 * @param _key The key to search for.
 * @param _value The buffer to store the extracted value.
 * @param _max_value_len The maximum length of the value buffer.
 * @return True if the key-value pair was found, false otherwise.
 */
bool __get_from_json(const char *_str, const char *_key, char *_value, int _max_value_len);


/**
 * @brief Convert to lowercase if any uppercase char.
 * @param _str The string to convert to lower.
 * @param _strlen The length of the string.
 */
void __tolowercase(char *_str, int _strlen);

/**
 * @brief Convert to uppercase if any lowercase char.
 * @param _str The string to convert to upper.
 * @param _strlen The length of the string.
 */
void __touppercase(char *_str, int _strlen);

/**
 * @brief Get the provided interface in uppercase and lowercase format.
 * @param _iface The interface perfix.
 * @param _ifaceport The interface port.
 * @param _ifaceuppercase The pointer to the buffer to store interface format in uppercase.
 * @param _ifaceuppercase The pointer to the buffer to store interface format in lowercase.
 * @param _maxlen The max length of the formatted out.
 */
void __get_iface_key_informat( const char* _iface, uint16_t _ifaceport, char* _ifaceuppercase, char* _ifacelowercase, int _maxlen );

/**
 * @brief Get the data for provided interface key.
 * @param _iface The interface perfix.
 * @param _ifaceport The interface port.
 * @param _jsonpayload The pointer to the json payload.
 * @param _ifacejsondata The pointer to the buffer to store interface json data.
 * @param _maxlen The max length of the iface json data.
 * @return True if the key-value pair was found, false otherwise.
 */
bool __get_iface_data_fromjson( const char* _iface, uint16_t _ifaceport, char* _jsonpayload, int _jsonpayloadlen, char* _ifacejsondata, int _maxjsondatalen );

/**
 * @brief Preempt-safe replacement for vsnprintf.
 *
 * Uses the DataTypeConversions helpers internally instead of newlib's printf
 * family, so it is safe to call from any context (including preempted tasks)
 * on runtimes that do not isolate newlib's _reent per task.
 *
 * Supported format specifiers: %d %i %ld (signed decimal), %u %lu (unsigned
 * decimal), %x %X %lx %lX (hex), %f (fixed 6-decimal float), %s (string),
 * %c (char), %% (literal %). Width / precision modifiers are not supported.
 *
 * @param str    Destination buffer.
 * @param size   Size of the destination buffer including space for the NUL.
 * @param format Format string.
 * @param args   Variadic arguments.
 * @return Number of bytes written, excluding the trailing NUL.
 */
int __vsnprintf(char *str, int size, const char *format, va_list args);

/**
 * @brief Variadic wrapper around __vsnprintf. Same contract as snprintf.
 */
int __snprintf(char *str, int size, const char *format, ...);

/**
 * @brief Variadic wrapper that does not bound the output. Provided only for
 * API parity; prefer __snprintf with an explicit size.
 */
int __sprintf(char *str, const char *format, ...);

#endif
