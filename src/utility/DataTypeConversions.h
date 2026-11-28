/************************* Data Type Converters *******************************
This file is part of the PDI stack.

This is free software. You can redistribute it and/or modify it but without any
warranty.

The DataTypeConversions utility provides a collection of helper functions for
converting between various data types, such as binary-coded decimal (BCD),
strings, integers, and hexadecimal values. These functions are designed to
simplify data manipulation and formatting tasks within the PDI stack.

Author          : Suraj I.
Created Date    : 1st June 2019
******************************************************************************/

#ifndef __DATA_TYPE_CONVERSIONS_H__
#define __DATA_TYPE_CONVERSIONS_H__

#include "DataTypeDef.h"

/**
 * @brief Converts a binary-coded decimal (BCD) value to an unsigned 8-bit integer.
 * @param val The BCD value to convert.
 * @return The converted unsigned 8-bit integer.
 */
uint8_t BcdToUint8(uint8_t val);

/**
 * @brief Converts an unsigned 8-bit integer to a binary-coded decimal (BCD) value.
 * @param val The unsigned 8-bit integer to convert.
 * @return The converted BCD value.
 */
uint8_t Uint8ToBcd(uint8_t val);

/**
 * @brief Converts a string to an unsigned 64-bit integer.
 * @param pString The string to convert.
 * @param _len The maximum length of the string (default is 32).
 * @return The converted unsigned 64-bit integer.
 */
uint64_t StringToUint64(const char *pString, uint8_t _len = 32);

/**
 * @brief Converts a string to an unsigned 32-bit integer.
 * @param pString The string to convert.
 * @param _len The maximum length of the string (default is 32).
 * @return The converted unsigned 32-bit integer.
 */
uint32_t StringToUint32(const char *pString, uint8_t _len = 32);

/**
 * @brief Writes a size in bytes as fdisk, lsblk and df -h do: "3.7G" short, "3.75
 * GiB" long.
 * @param bytes The size.
 * @param shortform One letter unit and one decimal for small values.
 * @param out Where the text goes.
 * @param outsize Bytes out holds.
 */
void BytesToSizeString(uint64_t bytes, bool shortform, char *out, uint8_t outsize);

/**
 * @brief Reads a whole number written as nothing but digits that fits 32 bits.
 * @param pString The digits.
 * @param _len How many characters to read.
 * @param out The number, set only when the digits are one.
 * @return Whether every character was a digit and the number fit.
 */
bool ParseUint32(const char *pString, uint16_t _len, uint32_t &out);

/**
 * @brief Reads a number written as nothing but octal digits, no larger than max.
 * @param pString The digits.
 * @param _len How many characters to read.
 * @param max The largest value taken.
 * @param out The number, set only when the digits are one.
 * @return Whether every character was an octal digit and the number fit max.
 */
bool ParseOctal(const char *pString, uint16_t _len, uint32_t max, uint32_t &out);

/**
 * @brief Reads a whole number, an optional sign then nothing but digits, that
 *        fits 64 bits.
 * @param pString The text.
 * @param _len How many characters to read.
 * @param out The number, set only when the text is one.
 * @return Whether the text was a number and it fit.
 */
bool ParseInt64(const char *pString, uint16_t _len, int64_t &out);

/**
 * @brief Reads a POSIX TZ string that names a zone and its fixed offset, such as
 *        IST-5:30, UTC0 or <+0545>-5:45; one carrying daylight-saving rules is refused.
 * @param tz The zone text.
 * @param _len How many characters to read.
 * @param utcoffset Seconds local time is ahead of UTC, set only when the text is one.
 * @return Whether the text was a fixed-offset zone.
 */
bool ParsePosixTz(const char *tz, uint16_t _len, int32_t &utcoffset);

/**
 * @brief Writes an offset from UTC as a sign, hours and minutes, such as +0530.
 * @param utcoffset Seconds local time is ahead of UTC.
 * @param out At least 6 characters, NUL terminated on return.
 */
void UtcOffsetToString(int32_t utcoffset, char *out);

/**
 * @brief Converts a string to a signed 32-bit integer.
 * @param pString The string to convert.
 * @param _len The maximum length of the string (default is 32).
 * @return The converted signed 32-bit integer.
 */
int32_t StringToInt32(const char *pString, uint8_t _len = 32);

/**
 * @brief Converts a string to an unsigned 16-bit integer.
 * @param pString The string to convert.
 * @param _len The maximum length of the string (default is 32).
 * @return The converted unsigned 16-bit integer.
 */
uint16_t StringToUint16(const char *pString, uint8_t _len = 32);

/**
 * @brief Converts a string to an unsigned 8-bit integer.
 * @param pString The string to convert.
 * @param _len The maximum length of the string (default is 32).
 * @return The converted unsigned 8-bit integer.
 */
uint8_t StringToUint8(const char *pString, uint8_t _len = 32);

/**
 * @brief Converts an octal string (leading '0' optional) to a 16-bit value.
 *        Digits outside 0-7 terminate parsing.
 * @param pString The string to convert.
 * @param _len The maximum length of the string.
 * @return The parsed 16-bit octal value.
 */
uint16_t StringToOctalUint16(const char *pString, uint8_t _len);

/**
 * @brief Converts a string to a hexadecimal 16-bit integer.
 * @param pString The string to convert.
 * @param _strlen The length of the string.
 * @return The converted hexadecimal 16-bit integer.
 */
uint16_t StringToHex16(const char *pString, uint8_t _strlen);

/**
 * @brief Converts a hexadecimal string to a 32-bit value.
 *        Leading spaces and quotes are skipped; the first non-hex character ends it.
 * @param pString The string to convert.
 * @param _len The maximum length of the string.
 * @param _digits Where the count of hex digits read is put, when given; more than 8 means the value did not fit.
 * @return The parsed 32-bit value.
 */
uint32_t StringToHex32(const char *pString, uint8_t _len, uint8_t *_digits = nullptr);

/**
 * @brief Converts a hexadecimal string to a 64-bit value.
 *        Leading spaces and quotes are skipped; the first non-hex character ends it.
 * @param pString The string to convert.
 * @param _len The maximum length of the string.
 * @param _digits Where the count of hex digits read is put, when given; more than 16 means the value did not fit.
 * @return The parsed 64-bit value.
 */
uint64_t StringToHex64(const char *pString, uint8_t _len, uint8_t *_digits = nullptr);

/**
 * @brief Converts a signed 32-bit integer to a string.
 * @param val The signed 32-bit integer to convert.
 * @param pString The buffer to store the resulting string.
 * @param _maxlen The maximum length of the string buffer.
 * @param _padmax The number of padding characters to add (default is 0).
 */
void Int32ToString(int32_t val, char *pString, uint8_t _maxlen, uint8_t _padmax = 0);

/**
 * @brief Converts a signed 64-bit integer to a string.
 * @param val The signed 64-bit integer to convert.
 * @param pString The buffer to store the resulting string.
 * @param _maxlen The maximum length of the string buffer.
 * @param _padmax The number of padding characters to add (default is 0).
 */
void Int64ToString(int64_t val, char *pString, uint8_t _maxlen, uint8_t _padmax = 0);

/**
 * @brief Converts an unsigned 32-bit integer to a decimal string.
 * @param val The unsigned 32-bit integer to convert.
 * @param pString The buffer to store the resulting string.
 * @param _maxlen The maximum length of the string buffer.
 * @param _padmax The number of padding characters to add (default is 0).
 */
void Uint32ToString(uint32_t val, char *pString, uint8_t _maxlen, uint8_t _padmax = 0);

/**
 * @brief Converts an unsigned 64-bit integer to a decimal string.
 * @param val The unsigned 64-bit integer to convert.
 * @param pString The buffer to store the resulting string.
 * @param _maxlen The maximum length of the string buffer.
 * @param _padmax The number of padding characters to add (default is 0).
 */
void Uint64ToString(uint64_t val, char *pString, uint8_t _maxlen, uint8_t _padmax = 0);

/**
 * @brief Renders a microsecond count as seconds and a fraction of the given length.
 * @param val The microsecond count to render.
 * @param pString The buffer to store the resulting string.
 * @param _maxlen The maximum length of the string buffer.
 * @param _fraclen The number of fractional digits to keep (default is 6).
 */
void MicrosToTimeString(uint64_t val, char *pString, uint8_t _maxlen, uint8_t _fraclen = 6);

/**
 * @brief Converts an unsigned 32-bit integer to a hexadecimal string (no "0x" prefix).
 * @param val The unsigned 32-bit integer to convert.
 * @param pString The buffer to store the resulting string.
 * @param _maxlen The maximum length of the string buffer.
 * @param cap If true, uses uppercase A-F (default is false).
 * @param _padmin Fewest digits, zero padded on the left, up to 8 (default is 0).
 */
void Uint32ToHexString(uint32_t val, char *pString, uint8_t _maxlen, bool cap = false, uint8_t _padmin = 0);

/**
 * @brief Converts a byte array to a lowercase hex string.
 * @param bytes Source byte array.
 * @param bytelen Number of bytes to encode.
 * @param out Destination buffer, must hold at least (bytelen*2 + 1) bytes.
 */
void BytesToHexString(const uint8_t *bytes, uint8_t bytelen, char *out);

/**
 * @brief Renders a hardware address as hex bytes joined by a separator.
 * @param bytes Source byte array.
 * @param bytelen Number of bytes in the address.
 * @param separator Character placed between bytes, none when zero (default is ':').
 * @param cap True for uppercase hex digits (default is true).
 * @return The rendered address, empty when there is nothing to render.
 */
pdiutil::string BytesToMacString(const uint8_t *bytes, uint8_t bytelen, char separator = ':', bool cap = true);

/**
 * @brief Renders a permission bitmask in the ten character `ls -l` form.
 *
 * Produces a leading type flag followed by the owner, group and other triads,
 * for example `drwxr-xr-x`.
 *
 * @param perms Permission bits, the low nine of which are used.
 * @param type The entry's type, shown as d, c, b, l or -.
 * @param out Destination buffer, must hold at least 11 bytes.
 */
void FilePermsToString(uint16_t perms, file_type_t type, char *out);

/**
 * @brief Names a mounted filesystem's type.
 *
 * @param type The type recorded on the mount.
 * @return A read-only label, "unknown" for a type with no name.
 */
const char *VfsTypeToString(vfs_type_t type);

/**
 * @brief Parses a hex string into a byte array.
 * @param hex Source hex string (2*bytelen characters, upper or lower case).
 * @param bytelen Number of bytes to decode.
 * @param out Destination byte array of size bytelen.
 * @return true on success, false if any character was not a hex digit.
 */
bool HexStringToBytes(const char *hex, uint8_t bytelen, uint8_t *out);

/**
 * @brief Reads the number a string starts with: blanks, a sign, digits and a fraction.
 * @param pString The string to read.
 * @return The number read, or zero when the string starts with none.
 */
double StringToDouble(const char *pString);

/**
 * @brief Converts a floating-point value to a string.
 * @param val The floating-point value to convert.
 * @param pString The buffer to store the resulting string.
 * @param _maxlen The maximum length of the string buffer.
 * @param _padmax The number of padding characters to add (default is 0).
 */
void FloatToString(double val, char *pString, uint8_t _maxlen, uint8_t _padmax = 0);

/**
 * @brief 3-letter English month abbreviations, indexed 1..12
 *        (slot 0 is a blank sentinel so month arithmetic reads naturally).
 *        Sits in .rodata; single copy shared across the whole build.
 */
extern const char __g_month_abbr[13][4];

/**
 * @brief Converts a Unix epoch (seconds since 1970-01-01 UTC) into a
 *        human-readable string using a strftime-style format.
 *        For local time, add the desired offset in seconds before calling.
 *        An epoch value of 0 is treated as "unknown" and written as a dash
 *        padded (with spaces) to the width the format would have produced.
 *
 *        Supported specifiers:
 *          %Y - 4-digit year        %y - 2-digit year
 *          %m - 2-digit month       %b - 3-letter month name (Jan..Dec)
 *          %d - 2-digit day         %H - 2-digit hour (24h)
 *          %M - 2-digit minute      %S - 2-digit second
 *          %e - day, space-padded   %% - literal '%'
 *        Any other characters (including unknown '%X') are copied verbatim.
 *
 * @param epoch  Unix epoch seconds to format.
 * @param pString Output buffer.
 * @param _maxlen Capacity of the output buffer (including the NUL terminator).
 * @param fmt    Format string. Defaults to "%Y-%m-%d %H:%M:%S" (19 chars + NUL).
 */
void EpochToDateTimeString(uint32_t epoch, char *pString, uint8_t _maxlen,
                           const char *fmt = "%Y-%m-%d %H:%M:%S");

/**
 * Breaks an epoch down into the calendar fields, so everything that reads the
 * clock reads one instant rather than converting its own.
 */
void EpochToDateTime(uint32_t epoch, datetime_t &out);

/**
 * The epoch the calendar fields name, the reverse of EpochToDateTime; 0 for a
 * date before 1970 or a month outside 1-12.
 */
uint32_t DateTimeToEpoch(const datetime_t &in);

/**
 * @brief Counts the number of digits in a signed 32-bit integer.
 * @param x The signed 32-bit integer.
 * @return The number of digits in the integer.
 */
uint8_t Int32DigitCount(int32_t x);

/**
 * @brief Counts the number of digits in a signed 64-bit integer.
 * @param x The signed 64-bit integer.
 * @return The number of digits in the integer.
 */
uint8_t Int64DigitCount(int64_t x);

/**
 * @brief Re-scales a value from one range onto another, as the arduino cores'
 *        map() does. Kept here so callers do not depend on a core global.
 * @param value The value to re-scale.
 * @param fromlow Lower bound of the value's current range.
 * @param fromhigh Upper bound of the value's current range.
 * @param tolow Lower bound of the target range.
 * @param tohigh Upper bound of the target range.
 * @return The re-scaled value, or tolow when the source range is empty.
 */
int32_t MapRange(int32_t value, int32_t fromlow, int32_t fromhigh, int32_t tolow, int32_t tohigh);

/**
 * @brief Reads a big-endian (network order) 16-bit value.
 * @param at The first of the two bytes.
 * @return The value.
 */
uint16_t BytesToUint16BE(const uint8_t *at);

/**
 * @brief Reads a big-endian (network order) 32-bit value.
 * @param at The first of the four bytes.
 * @return The value.
 */
uint32_t BytesToUint32BE(const uint8_t *at);

/**
 * @brief Reads a big-endian (network order) 64-bit value.
 * @param at The first of the eight bytes.
 * @return The value.
 */
uint64_t BytesToUint64BE(const uint8_t *at);

/**
 * @brief Reads a little-endian 16-bit value.
 * @param at The first of the two bytes.
 * @return The value.
 */
uint16_t BytesToUint16LE(const uint8_t *at);

/**
 * @brief Reads a little-endian 32-bit value.
 * @param at The first of the four bytes.
 * @return The value.
 */
uint32_t BytesToUint32LE(const uint8_t *at);

/**
 * @brief Writes a 16-bit value in big-endian (network) order.
 * @param val The value.
 * @param at Where the two bytes go.
 */
void Uint16ToBytesBE(uint16_t val, uint8_t *at);

/**
 * @brief Writes a 32-bit value in big-endian (network) order.
 * @param val The value.
 * @param at Where the four bytes go.
 */
void Uint32ToBytesBE(uint32_t val, uint8_t *at);

/**
 * @brief Writes a 64-bit value in big-endian (network) order.
 * @param val The value.
 * @param at Where the eight bytes go.
 */
void Uint64ToBytesBE(uint64_t val, uint8_t *at);

/**
 * @brief Writes a 16-bit value in little-endian order.
 * @param val The value.
 * @param at Where the two bytes go.
 */
void Uint16ToBytesLE(uint16_t val, uint8_t *at);

/**
 * @brief Writes a 32-bit value in little-endian order.
 * @param val The value.
 * @param at Where the four bytes go.
 */
void Uint32ToBytesLE(uint32_t val, uint8_t *at);

/**
 * @brief Appends a 32-bit value in big-endian (network) order.
 * @param out The bytes to append to.
 * @param val The value.
 */
void AppendUint32BE(pdiutil::vector<uint8_t> &out, uint32_t val);

/**
 * @brief Appends a 64-bit value in big-endian (network) order.
 * @param out The bytes to append to.
 * @param val The value.
 */
void AppendUint64BE(pdiutil::vector<uint8_t> &out, uint64_t val);

#endif
