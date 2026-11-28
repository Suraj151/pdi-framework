/************************* Data Type Converters *******************************
This file is part of the PDI stack.

This is free software. You can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
Created Date    : 1st June 2019
******************************************************************************/

#include "DataTypeConversions.h"

/**
 * @brief Converts a binary-coded decimal (BCD) value to an unsigned 8-bit integer.
 * 
 * This function converts a BCD value into its equivalent unsigned 8-bit integer.
 *
 * @param val The BCD value to convert.
 * @return The converted unsigned 8-bit integer.
 */
uint8_t BcdToUint8(uint8_t val)
{
    return val - 6 * (val >> 4);
}

/**
 * @brief Converts an unsigned 8-bit integer to a binary-coded decimal (BCD) value.
 * 
 * This function converts an unsigned 8-bit integer into its equivalent BCD value.
 *
 * @param val The unsigned 8-bit integer to convert.
 * @return The converted BCD value.
 */
uint8_t Uint8ToBcd(uint8_t val)
{
    return val + 6 * (val / 10);
}

/**
 * @brief Converts a string to an unsigned 64-bit integer.
 * 
 * This function parses a string and converts it into an unsigned 64-bit integer.
 *
 * @param pString The string to convert.
 * @param _len The maximum length of the string to parse (default is 32).
 * @return The converted unsigned 64-bit integer.
 */
uint64_t StringToUint64(const char *pString, uint8_t _len)
{
    if (nullptr == pString)
    {
        return 0;
    }

    uint64_t value = 0;
    uint8_t n = 0;

    while ((*pString == '0' || *pString == ' ' || *pString == '"') && n < _len)
    {
        pString++;
        n++;
    }

    while ((*pString >= '0' && *pString <= '9') && n < _len)
    {
        value *= 10;
        value += *pString - '0';
        pString++;
        n++;
    }
    return value;
}

/**
 * @brief Converts a string to an unsigned 32-bit integer.
 * 
 * This function parses a string and converts it into an unsigned 32-bit integer.
 *
 * @param pString The string to convert.
 * @param _len The maximum length of the string to parse (default is 32).
 * @return The converted unsigned 32-bit integer.
 */
uint16_t StringToOctalUint16(const char *pString, uint8_t _len)
{
    if (nullptr == pString) return 0;

    uint16_t value = 0;
    uint8_t n = 0;

    while ((*pString == ' ' || *pString == '"') && n < _len) { pString++; n++; }

    while (n < _len && *pString >= '0' && *pString <= '7') {
        value = (uint16_t)((value << 3) | (uint16_t)(*pString - '0'));
        pString++;
        n++;
    }
    return value;
}

int32_t StringToInt32(const char *pString, uint8_t _len)
{
    if (nullptr == pString)
    {
        return 0;
    }

    bool negative = false;
    uint8_t n = 0;

    while ((*pString == ' ' || *pString == '"') && n < _len)
    {
        pString++;
        n++;
    }

    if (n < _len && ('-' == *pString || '+' == *pString))
    {
        negative = ('-' == *pString);
        pString++;
        n++;
    }

    int64_t value = 0;

    while ((*pString >= '0' && *pString <= '9') && n < _len)
    {
        if (value <= (int64_t)INT32_MAX + 1)
        {
            value = value * 10 + (*pString - '0');
        }
        pString++;
        n++;
    }

    if (negative)
    {
        return (value > (int64_t)INT32_MAX + 1) ? INT32_MIN : (int32_t)(-value);
    }
    return (value > (int64_t)INT32_MAX) ? INT32_MAX : (int32_t)value;
}

uint32_t StringToUint32(const char *pString, uint8_t _len)
{
    if (nullptr == pString)
    {
        return 0;
    }

    uint32_t value = 0;
    uint8_t n = 0;

    while ((*pString == '0' || *pString == ' ' || *pString == '"') && n < _len)
    {
        pString++;
        n++;
    }

    while ((*pString >= '0' && *pString <= '9') && n < _len)
    {
        value *= 10;
        value += *pString - '0';
        pString++;
        n++;
    }
    return value;
}

/**
 * @brief Converts a string to an unsigned 16-bit integer.
 * 
 * This function parses a string and converts it into an unsigned 16-bit integer.
 *
 * @param pString The string to convert.
 * @param _len The maximum length of the string to parse (default is 32).
 * @return The converted unsigned 16-bit integer.
 */
uint16_t StringToUint16(const char *pString, uint8_t _len)
{
    if (nullptr == pString)
    {
        return 0;
    }

    uint16_t value = 0;
    uint8_t n = 0;

    while ((*pString == '0' || *pString == ' ' || *pString == '"') && n < _len)
    {
        pString++;
        n++;
    }

    while ((*pString >= '0' && *pString <= '9') && n < _len)
    {
        value *= 10;
        value += *pString - '0';
        pString++;
        n++;
    }
    return value;
}

/**
 * @brief Converts a string to an unsigned 8-bit integer.
 * 
 * This function parses a string and converts it into an unsigned 8-bit integer.
 *
 * @param pString The string to convert.
 * @param _len The maximum length of the string to parse (default is 32).
 * @return The converted unsigned 8-bit integer.
 */
uint8_t StringToUint8(const char *pString, uint8_t _len)
{
    if (nullptr == pString)
    {
        return 0;
    }

    uint8_t value = 0, n = 0;

    while ((*pString == '0' || *pString == ' ' || *pString == '"') && n < _len)
    {
        pString++;
        n++;
    }

    while ((*pString >= '0' && *pString <= '9') && n < _len)
    {
        value *= 10;
        value += *pString - '0';
        pString++;
        n++;
    }
    return value;
}

/**
 * @brief Converts a string to a hexadecimal 16-bit integer.
 * 
 * This function parses a string and converts it into a hexadecimal 16-bit integer.
 *
 * @param pString The string to convert.
 * @param _strlen The length of the string to parse.
 * @return The converted hexadecimal 16-bit integer.
 */
uint16_t StringToHex16(const char *pString, uint8_t _strlen)
{
    if (nullptr == pString)
    {
        return 0;
    }

    uint16_t value = 0;
    uint16_t hexValue = 0;
    uint16_t hexWeight = 1;

    for (uint8_t i = 0; i < _strlen - 1; i++)
        hexWeight *= 16;

    while (*pString == ' ' || *pString == '"')
        pString++;

    while ((*pString >= '0' && *pString <= '9') ||
           (*pString >= 'A' && *pString <= 'F') ||
           (*pString >= 'a' && *pString <= 'f'))
    {
        if (*pString >= 'A' && *pString <= 'F')
            value = 10 + (*pString - 'A');
        else if (*pString >= 'a' && *pString <= 'f')
            value = 10 + (*pString - 'a');
        else
            value = (*pString - '0');

        hexValue += hexWeight * value;
        hexWeight /= 16;
        pString++;
    }
    return hexValue;
}

/**
 * @brief Converts a hexadecimal string to a 64-bit value.
 *        Leading spaces and quotes are skipped; the first non-hex character ends it.
 * @param pString The string to convert.
 * @param _len The maximum length of the string.
 * @param _digits Where the count of hex digits read is put, when given; more than 16 means the value did not fit.
 * @return The parsed 64-bit value.
 */
uint64_t StringToHex64(const char *pString, uint8_t _len, uint8_t *_digits)
{
    uint64_t value = 0;
    uint8_t digits = 0;

    if (nullptr != pString)
    {
        uint8_t n = 0;

        while (n < _len && (*pString == ' ' || *pString == '"')) { pString++; n++; }

        while (n < _len)
        {
            char c = *pString;
            uint8_t nibble;

            if (c >= '0' && c <= '9') nibble = (uint8_t)(c - '0');
            else if (c >= 'a' && c <= 'f') nibble = (uint8_t)(10 + c - 'a');
            else if (c >= 'A' && c <= 'F') nibble = (uint8_t)(10 + c - 'A');
            else break;

            value = (value << 4) | nibble;
            if (digits < 0xFF) digits++;
            pString++;
            n++;
        }
    }

    if (nullptr != _digits) *_digits = digits;
    return value;
}

/**
 * @brief Converts a hexadecimal string to a 32-bit value.
 *        Leading spaces and quotes are skipped; the first non-hex character ends it.
 * @param pString The string to convert.
 * @param _len The maximum length of the string.
 * @param _digits Where the count of hex digits read is put, when given; more than 8 means the value did not fit.
 * @return The parsed 32-bit value.
 */
uint32_t StringToHex32(const char *pString, uint8_t _len, uint8_t *_digits)
{
    return (uint32_t)StringToHex64(pString, _len, _digits);
}

/**
 * @brief Converts a signed 32-bit integer to a string.
 * 
 * This function converts a signed 32-bit integer into a string representation.
 *
 * @param val The signed 32-bit integer to convert.
 * @param pString The buffer to store the resulting string.
 * @param _maxlen The maximum length of the string buffer.
 * @param _padmax The number of padding characters to add (default is 0).
 */
void Int32ToString(int32_t val, char *pString, uint8_t _maxlen, uint8_t _padmax)
{
    if (nullptr == pString || _maxlen == 0) return;
    memset(pString, 0, _maxlen);

    // Reverse-build digits into a local buffer. No newlib usage so this is
    // safe to call from a preempted context.
    char tmp[12];                   // "-2147483648" + NUL fits
    int tpos = sizeof(tmp);
    bool neg = (val < 0);
    uint32_t u;
    if (val == INT32_MIN) {
        u = 2147483648u;            // |INT32_MIN| as unsigned
    } else {
        u = neg ? (uint32_t)(-val) : (uint32_t)val;
    }
    if (u == 0) {
        tmp[--tpos] = '0';
    } else {
        while (u > 0 && tpos > 0) {
            tmp[--tpos] = '0' + (u % 10);
            u /= 10;
        }
    }
    if (neg && tpos > 0) tmp[--tpos] = '-';

    int len = (int)sizeof(tmp) - tpos;
    if (len > _maxlen - 1) len = _maxlen - 1;
    memcpy(pString, &tmp[tpos], len);
    for (int l = len; l < _padmax && l < _maxlen - 1; l++)
        pString[l] = ' ';
}

/**
 * @brief Converts a signed 64-bit integer to a string.
 * 
 * This function converts a signed 64-bit integer into a string representation.
 *
 * @param val The signed 64-bit integer to convert.
 * @param pString The buffer to store the resulting string.
 * @param _maxlen The maximum length of the string buffer.
 * @param _padmax The number of padding characters to add (default is 0).
 */
void Int64ToString(int64_t val, char *pString, uint8_t _maxlen, uint8_t _padmax)
{
    if (nullptr == pString || _maxlen == 0) return;
    memset(pString, 0, _maxlen);

    char tmp[21];                   // "-9223372036854775808" + NUL fits
    int tpos = sizeof(tmp);
    bool neg = (val < 0);
    uint64_t u;
    if (val == INT64_MIN) {
        u = 9223372036854775808ull; // |INT64_MIN| as unsigned
    } else {
        u = neg ? (uint64_t)(-val) : (uint64_t)val;
    }
    if (u == 0) {
        tmp[--tpos] = '0';
    } else {
        while (u > 0 && tpos > 0) {
            tmp[--tpos] = '0' + (u % 10);
            u /= 10;
        }
    }
    if (neg && tpos > 0) tmp[--tpos] = '-';

    int len = (int)sizeof(tmp) - tpos;
    if (len > _maxlen - 1) len = _maxlen - 1;
    memcpy(pString, &tmp[tpos], len);
    for (int l = len; l < _padmax && l < _maxlen - 1; l++)
        pString[l] = ' ';
}

/**
 * @brief Converts an unsigned 32-bit integer to a decimal string.
 *
 * @param val The unsigned 32-bit integer to convert.
 * @param pString The buffer to store the resulting string.
 * @param _maxlen The maximum length of the string buffer.
 * @param _padmax The number of padding characters to add (default is 0).
 */
void Uint32ToString(uint32_t val, char *pString, uint8_t _maxlen, uint8_t _padmax)
{
    if (nullptr == pString || _maxlen == 0) return;
    memset(pString, 0, _maxlen);

    char tmp[11];                   // "4294967295" + NUL fits
    int tpos = sizeof(tmp);
    if (val == 0) {
        tmp[--tpos] = '0';
    } else {
        while (val > 0 && tpos > 0) {
            tmp[--tpos] = '0' + (val % 10);
            val /= 10;
        }
    }

    int len = (int)sizeof(tmp) - tpos;
    if (len > _maxlen - 1) len = _maxlen - 1;
    memcpy(pString, &tmp[tpos], len);
    for (int l = len; l < _padmax && l < _maxlen - 1; l++)
        pString[l] = ' ';
}

/**
 * @brief Converts an unsigned 64-bit integer to a decimal string.
 *
 * @param val The unsigned 64-bit integer to convert.
 * @param pString The buffer to store the resulting string.
 * @param _maxlen The maximum length of the string buffer.
 * @param _padmax The number of padding characters to add.
 */
void Uint64ToString(uint64_t val, char *pString, uint8_t _maxlen, uint8_t _padmax)
{
    if (nullptr == pString || _maxlen == 0) return;
    memset(pString, 0, _maxlen);

    char tmp[21];                   // "18446744073709551615" + NUL fits
    int tpos = sizeof(tmp);
    if (val == 0) {
        tmp[--tpos] = '0';
    } else {
        while (val > 0 && tpos > 0) {
            tmp[--tpos] = '0' + (char)(val % 10);
            val /= 10;
        }
    }

    int len = (int)sizeof(tmp) - tpos;
    if (len > _maxlen - 1) len = _maxlen - 1;
    memcpy(pString, &tmp[tpos], len);
    for (int l = len; l < _padmax && l < _maxlen - 1; l++)
        pString[l] = ' ';
}

/**
 * @brief Renders a microsecond count as seconds and a fraction of the given length.
 *
 * @param val The microsecond count to render.
 * @param pString The buffer to store the resulting string.
 * @param _maxlen The maximum length of the string buffer.
 * @param _fraclen The number of fractional digits to keep.
 */
void MicrosToTimeString(uint64_t val, char *pString, uint8_t _maxlen, uint8_t _fraclen)
{
    if (nullptr == pString || _maxlen == 0) return;
    memset(pString, 0, _maxlen);

    if (_fraclen > 6) _fraclen = 6;

    char secs[21];
    Uint64ToString(val / 1000000ULL, secs, sizeof(secs));
    uint32_t frac = (uint32_t)(val % 1000000ULL);

    uint8_t pos = 0;
    for (uint8_t i = 0; secs[i] != 0 && pos < _maxlen - 1; i++) {
        pString[pos++] = secs[i];
    }

    if (0 == _fraclen) return;

    if (pos < _maxlen - 1) pString[pos++] = '.';

    uint32_t div = 100000;
    for (uint8_t d = 0; d < _fraclen && pos < _maxlen - 1; d++) {
        pString[pos++] = '0' + (char)((frac / div) % 10);
        div /= 10;
    }
}

/**
 * @brief Converts an unsigned 32-bit integer to a hexadecimal string (no "0x" prefix).
 * @param val The unsigned 32-bit integer to convert.
 * @param pString The buffer to store the resulting string.
 * @param _maxlen The maximum length of the string buffer.
 * @param cap If true, uses uppercase A-F (default is false).
 * @param _padmin Fewest digits, zero padded on the left, up to 8 (default is 0).
 */
void Uint32ToHexString(uint32_t val, char *pString, uint8_t _maxlen, bool cap, uint8_t _padmin)
{
    if (nullptr == pString || _maxlen == 0) return;
    memset(pString, 0, _maxlen);

    char tmp[9];                    // "FFFFFFFF" + NUL fits
    int tpos = sizeof(tmp);
    const char base = cap ? 'A' : 'a';
    if (val == 0) {
        tmp[--tpos] = '0';
    } else {
        while (val > 0 && tpos > 0) {
            uint32_t n = val & 0xF;
            tmp[--tpos] = (n < 10) ? ('0' + n) : (base + (n - 10));
            val >>= 4;
        }
    }
    while (tpos > 1 && ((int)sizeof(tmp) - tpos) < (int)_padmin) {
        tmp[--tpos] = '0';
    }

    int len = (int)sizeof(tmp) - tpos;
    if (len > _maxlen - 1) len = _maxlen - 1;
    memcpy(pString, &tmp[tpos], len);
}

/**
 * @brief Converts a byte array to a lowercase hex string.
 * @param bytes Source byte array.
 * @param bytelen Number of bytes to encode.
 * @param out Destination buffer, must hold at least (bytelen*2 + 1) bytes.
 */
void BytesToHexString(const uint8_t *bytes, uint8_t bytelen, char *out)
{
    if (nullptr == bytes || nullptr == out) return;
    static const char kHex[] = "0123456789abcdef";
    for (uint8_t i = 0; i < bytelen; i++) {
        out[i*2]     = kHex[(bytes[i] >> 4) & 0x0F];
        out[i*2 + 1] = kHex[ bytes[i]       & 0x0F];
    }
    out[bytelen*2] = '\0';
}

/**
 * @brief Renders a hardware address as hex bytes joined by a separator.
 *
 * @param bytes Source byte array.
 * @param bytelen Number of bytes in the address.
 * @param separator Character placed between bytes, none when zero.
 * @param cap True for uppercase hex digits.
 * @return The rendered address, empty when there is nothing to render.
 */
pdiutil::string BytesToMacString(const uint8_t *bytes, uint8_t bytelen, char separator, bool cap)
{
    pdiutil::string out;
    if (nullptr == bytes || 0 == bytelen) return out;

    pdiutil::string digits;
    if (cap) {
        digits = CHARPTR_WRAP("0123456789ABCDEF");
    } else {
        digits = CHARPTR_WRAP("0123456789abcdef");
    }

    for (uint8_t i = 0; i < bytelen; i++) {
        if (0 != separator && i > 0) out += separator;
        out += digits[(bytes[i] >> 4) & 0x0F];
        out += digits[bytes[i] & 0x0F];
    }

    return out;
}

/**
 * @brief Renders a permission bitmask in the ten character `ls -l` form.
 */
void FilePermsToString(uint16_t perms, file_type_t type, char *out)
{
    if (nullptr == out) return;
    static const char kRwx[3] = { 'r', 'w', 'x' };
    static const char kType[FILE_TYPE_MAX] = { '-', 'd', 'l', 'c', 'b' };
    out[0] = (type < FILE_TYPE_MAX) ? kType[type] : '-';
    for (uint8_t b = 0; b < 9; b++) {
        out[1 + b] = (perms & (1 << (8 - b))) ? kRwx[b % 3] : '-';
    }
    out[10] = '\0';
}

/**
 * @brief Parses a hex string into a byte array.
 * @param hex Source hex string (2*bytelen characters, upper or lower case).
 * @param bytelen Number of bytes to decode.
 * @param out Destination byte array of size bytelen.
 * @return true on success, false if any character was not a hex digit.
 */
bool HexStringToBytes(const char *hex, uint8_t bytelen, uint8_t *out)
{
    if (nullptr == hex || nullptr == out) return false;
    for (uint8_t i = 0; i < bytelen; i++) {
        uint8_t hi, lo;
        char c = hex[i*2];
        if (c >= '0' && c <= '9')      hi = c - '0';
        else if (c >= 'a' && c <= 'f') hi = 10 + (c - 'a');
        else if (c >= 'A' && c <= 'F') hi = 10 + (c - 'A');
        else return false;
        c = hex[i*2 + 1];
        if (c >= '0' && c <= '9')      lo = c - '0';
        else if (c >= 'a' && c <= 'f') lo = 10 + (c - 'a');
        else if (c >= 'A' && c <= 'F') lo = 10 + (c - 'A');
        else return false;
        out[i] = (hi << 4) | lo;
    }
    return true;
}

/**
 * @brief Reads the number a string starts with: blanks, a sign, digits and a fraction.
 * @param pString The string to read.
 * @return The number read, or zero when the string starts with none.
 */
double StringToDouble(const char *pString)
{
    if (nullptr == pString) return 0;

    while (' ' == *pString || '\t' == *pString) pString++;
    bool negative = ('-' == *pString);
    if ('-' == *pString || '+' == *pString) pString++;

    double value = 0;
    while (*pString >= '0' && *pString <= '9') {
        value = value * 10 + (*pString - '0');
        pString++;
    }
    if ('.' == *pString) {
        pString++;
        double scale = 0.1;
        while (*pString >= '0' && *pString <= '9') {
            value += (*pString - '0') * scale;
            scale /= 10;
            pString++;
        }
    }
    return negative ? -value : value;
}

/**
 * @brief Converts a floating-point value to a string.
 *
 * @param val The floating-point value to convert.
 * @param pString The buffer to store the resulting string.
 * @param _maxlen The maximum length of the string buffer.
 */
void FloatToString(double val, char *pString, uint8_t _maxlen, uint8_t _padmax)
{
    if (nullptr == pString || _maxlen == 0) return;
    memset(pString, 0, _maxlen);

    // Match the default "%f" form: fixed 6 decimal places, leading sign for
    // negatives, no scientific notation. Intentionally simple — no NaN/Inf
    // handling (callers are expected to filter those).
    bool neg = (val < 0.0);
    if (neg) val = -val;

    uint64_t int_part = (uint64_t)val;
    double frac = val - (double)int_part;
    uint64_t frac_part = (uint64_t)(frac * 1000000.0 + 0.5);
    if (frac_part >= 1000000ull) { frac_part -= 1000000ull; int_part += 1; }

    int pos = 0;
    if (neg && pos < _maxlen - 1) pString[pos++] = '-';

    // Integer part via reverse-digit buffer
    char tmp[21];
    int tpos = sizeof(tmp);
    if (int_part == 0) {
        tmp[--tpos] = '0';
    } else {
        while (int_part > 0 && tpos > 0) {
            tmp[--tpos] = '0' + (int_part % 10);
            int_part /= 10;
        }
    }
    int ilen = (int)sizeof(tmp) - tpos;
    if (pos + ilen > _maxlen - 1) ilen = _maxlen - 1 - pos;
    if (ilen > 0) { memcpy(pString + pos, &tmp[tpos], ilen); pos += ilen; }

    if (pos < _maxlen - 1) pString[pos++] = '.';

    // Fixed 6 fractional digits, leading zeros preserved
    char fbuf[6];
    for (int i = 5; i >= 0; i--) {
        fbuf[i] = '0' + (frac_part % 10);
        frac_part /= 10;
    }
    int flen = 6;
    if (pos + flen > _maxlen - 1) flen = _maxlen - 1 - pos;
    if (flen > 0) { memcpy(pString + pos, fbuf, flen); pos += flen; }

    for (int l = pos; l < _padmax && l < _maxlen - 1; l++) pString[l] = ' ';
}

// 3-letter English month abbreviations; indexed 1..12 (slot 0 unused so
// month arithmetic reads naturally). Declared extern in the header.
const char __g_month_abbr[13][4] = {
    "   ", "Jan", "Feb", "Mar", "Apr", "May", "Jun",
    "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
};

// Width the format string would produce for a real timestamp; used to
// left-align the "-" sentinel for epoch == 0 so callers get stable columns.
static uint8_t EpochFmtWidth(const char *fmt)
{
    uint8_t w = 0;
    while (*fmt) {
        if (*fmt == '%' && *(fmt + 1)) {
            switch (*(fmt + 1)) {
                case 'Y': w += 4; break;
                case 'b': w += 3; break;
                case 'y': case 'm': case 'd': case 'e':
                case 'H': case 'M': case 'S': w += 2; break;
                case '%': w += 1; break;
                default:  w += 2; break; // unknown %X passes through as-is
            }
            fmt += 2;
        } else {
            w += 1;
            fmt++;
        }
    }
    return w;
}

/**
 * Breaks an epoch down into the calendar fields, so everything that reads the
 * clock reads one instant rather than converting its own.
 */
void EpochToDateTime(uint32_t epoch, datetime_t &out)
{
    uint32_t sec_of_day = epoch % 86400u;
    uint32_t days = epoch / 86400u;

    out.m_hour   = (uint8_t)(sec_of_day / 3600u);
    out.m_minute = (uint8_t)((sec_of_day % 3600u) / 60u);
    out.m_second = (uint8_t)(sec_of_day % 60u);

    out.m_weekday = (uint8_t)((days + 4u) % 7u);

    // Civil-from-days (Howard Hinnant). Shift epoch (1970-01-01) to an era
    // starting 0000-03-01 so month arithmetic becomes uniform.
    int32_t z = (int32_t)days + 719468;
    int32_t era = (z >= 0 ? z : z - 146096) / 146097;
    uint32_t doe = (uint32_t)(z - era * 146097);              // [0, 146096]
    uint32_t yoe = (doe - doe/1460 + doe/36524 - doe/146096) / 365; // [0, 399]
    int32_t y = (int32_t)yoe + era * 400;
    uint32_t doy = doe - (365*yoe + yoe/4 - yoe/100);         // [0, 365]
    uint32_t mp  = (5*doy + 2) / 153;                         // [0, 11]
    uint32_t d   = doy - (153*mp + 2)/5 + 1;                  // [1, 31]
    uint32_t m   = mp < 10 ? mp + 3 : mp - 9;                 // [1, 12]
    if (m <= 2) y += 1;

    out.m_year  = (uint16_t)((y < 0) ? 0 : y);
    out.m_month = (uint8_t)m;
    out.m_day   = (uint8_t)d;
}

/**
 * The epoch the calendar fields name, the reverse of EpochToDateTime; 0 for a
 * date before 1970 or a month outside 1-12.
 */
uint32_t DateTimeToEpoch(const datetime_t &in)
{
    if (in.m_year < 1970 || in.m_month < 1 || in.m_month > 12 || in.m_day < 1) return 0;

    int32_t y = (int32_t)in.m_year - (in.m_month <= 2 ? 1 : 0);
    int32_t era = y / 400;
    uint32_t yoe = (uint32_t)(y - era * 400);
    uint32_t mp = in.m_month > 2 ? in.m_month - 3u : in.m_month + 9u;
    uint32_t doy = (153u * mp + 2u) / 5u + in.m_day - 1u;
    uint32_t doe = yoe * 365u + yoe / 4u - yoe / 100u + doy;
    uint32_t days = (uint32_t)(era * 146097 + (int32_t)doe - 719468);

    return days * 86400u + in.m_hour * 3600u + in.m_minute * 60u + in.m_second;
}

/**
 * @brief Converts a Unix epoch (seconds since 1970-01-01 UTC) into a
 *        human-readable string using a strftime-style format. epoch == 0
 *        renders as a dash padded to the format's rendered width.
 *
 * Uses Howard Hinnant's civil-from-days algorithm so it does not pull in
 * newlib's gmtime/localtime.
 */
void EpochToDateTimeString(uint32_t epoch, char *pString, uint8_t _maxlen,
                           const char *fmt)
{
    if (nullptr == pString || _maxlen == 0) return;
    if (nullptr == fmt) fmt = "%Y-%m-%d %H:%M:%S";
    memset(pString, 0, _maxlen);

    uint8_t width = EpochFmtWidth(fmt);

    // Sentinel: unknown time. Emit a dash left-padded blank to keep the
    // callers' fixed-width columns aligned to what a real timestamp would use.
    if (epoch == 0) {
        int n = (_maxlen - 1 < width) ? (_maxlen - 1) : width;
        if (n > 0) {
            pString[0] = '-';
            for (int i = 1; i < n; i++) pString[i] = ' ';
        }
        return;
    }

    // Refuse to write a truncated date; a half-formed timestamp is worse
    // than none for downstream parsers/log scrapers.
    if (_maxlen <= width) {
        pString[0] = '\0';
        return;
    }

    datetime_t parts;
    EpochToDateTime(epoch, parts);

    uint32_t hh = parts.m_hour;
    uint32_t mm = parts.m_minute;
    uint32_t ss = parts.m_second;
    uint32_t d  = parts.m_day;
    uint32_t m  = parts.m_month;
    uint32_t yr = parts.m_year;

    uint8_t pos = 0;
    while (*fmt && (uint8_t)(pos + 1) < _maxlen) {
        if (*fmt == '%' && *(fmt + 1)) {
            char c = *(fmt + 1);
            switch (c) {
                case 'Y':
                    pString[pos++] = '0' + (yr / 1000) % 10;
                    pString[pos++] = '0' + (yr / 100) % 10;
                    pString[pos++] = '0' + (yr / 10) % 10;
                    pString[pos++] = '0' + yr % 10;
                    break;
                case 'y':
                    pString[pos++] = '0' + (yr / 10) % 10;
                    pString[pos++] = '0' + yr % 10;
                    break;
                case 'm':
                    pString[pos++] = '0' + (m / 10);
                    pString[pos++] = '0' + (m % 10);
                    break;
                case 'b': {
                    uint8_t mi = (m >= 1 && m <= 12) ? (uint8_t)m : 0;
                    pString[pos++] = __g_month_abbr[mi][0];
                    pString[pos++] = __g_month_abbr[mi][1];
                    pString[pos++] = __g_month_abbr[mi][2];
                    break;
                }
                case 'd':
                    pString[pos++] = '0' + (d / 10);
                    pString[pos++] = '0' + (d % 10);
                    break;
                case 'e':
                    pString[pos++] = (d < 10) ? ' ' : (char)('0' + (d / 10));
                    pString[pos++] = '0' + (d % 10);
                    break;
                case 'H':
                    pString[pos++] = '0' + (hh / 10);
                    pString[pos++] = '0' + (hh % 10);
                    break;
                case 'M':
                    pString[pos++] = '0' + (mm / 10);
                    pString[pos++] = '0' + (mm % 10);
                    break;
                case 'S':
                    pString[pos++] = '0' + (ss / 10);
                    pString[pos++] = '0' + (ss % 10);
                    break;
                case '%':
                    pString[pos++] = '%';
                    break;
                default:
                    pString[pos++] = '%';
                    if ((uint8_t)(pos + 1) < _maxlen) pString[pos++] = c;
                    break;
            }
            fmt += 2;
        } else {
            pString[pos++] = *fmt++;
        }
    }
    pString[pos] = '\0';
}

/**
 * @brief Counts the number of digits in a signed 32-bit integer.
 *
 * This function calculates the number of digits in a signed 32-bit integer.
 *
 * @param x The signed 32-bit integer.
 * @return The number of digits in the integer.
 */
uint8_t Int32DigitCount(int32_t x)
{
    if (x == INT32_MIN)
        return 10 + 1;
    if (x < 0)
        return Int32DigitCount(-x) + 1;

    if (x >= 10000)
    {
        if (x >= 10000000)
        {
            if (x >= 100000000)
            {
                if (x >= 1000000000)
                    return 10;
                return 9;
            }
            return 8;
        }
        if (x >= 100000)
        {
            if (x >= 1000000)
                return 7;
            return 6;
        }
        return 5;
    }
    if (x >= 100)
    {
        if (x >= 1000)
            return 4;
        return 3;
    }
    if (x >= 10)
        return 2;
    return 1;
}

/**
 * @brief Counts the number of digits in a signed 64-bit integer.
 * 
 * This function calculates the number of digits in a signed 64-bit integer.
 *
 * @param x The signed 64-bit integer.
 * @return The number of digits in the integer.
 */
uint8_t Int64DigitCount(int64_t x)
{
    if (x == INT64_MIN)
        return 19 + 1;
    if (x < 0)
        return Int64DigitCount(-x) + 1;

    if (x >= 10000000000)
    {
        if (x >= 100000000000000)
        {
            if (x >= 10000000000000000)
            {
                if (x >= 100000000000000000)
                {
                    if (x >= 1000000000000000000)
                        return 19;
                    return 18;
                }
                return 17;
            }
            if (x >= 1000000000000000)
                return 16;
            return 15;
        }
        if (x >= 1000000000000)
        {
            if (x >= 10000000000000)
                return 14;
            return 13;
        }
        if (x >= 100000000000)
            return 12;
        return 11;
    }
    if (x >= 100000)
    {
        if (x >= 10000000)
        {
            if (x >= 100000000)
            {
                if (x >= 1000000000)
                    return 10;
                return 9;
            }
            return 8;
        }
        if (x >= 1000000)
            return 7;
        return 6;
    }
    if (x >= 100)
    {
        if (x >= 1000)
        {
            if (x >= 10000)
                return 5;
            return 4;
        }
        return 3;
    }
    if (x >= 10)
        return 2;
    return 1;
}
/**
 * @brief Re-scales a value from one range onto another.
 * @param value The value to re-scale.
 * @param fromlow Lower bound of the value's current range.
 * @param fromhigh Upper bound of the value's current range.
 * @param tolow Lower bound of the target range.
 * @param tohigh Upper bound of the target range.
 * @return The re-scaled value, or tolow when the source range is empty.
 */
int32_t MapRange(int32_t value, int32_t fromlow, int32_t fromhigh, int32_t tolow, int32_t tohigh)
{
    if (fromhigh == fromlow)
    {
        return tolow;
    }

    int64_t span = (int64_t)(value - fromlow) * (int64_t)(tohigh - tolow);
    return (int32_t)(span / (int64_t)(fromhigh - fromlow)) + tolow;
}

/**
 * @brief Names a mounted filesystem's type.
 * @param type The type recorded on the mount.
 * @return A read-only label, "unknown" for a type with no name.
 */
const char *VfsTypeToString(vfs_type_t type)
{
    switch (type)
    {
    case VFS_TYPE_LITTLEFS: return RODT_ATTR("littlefs");
    case VFS_TYPE_SPIFFS:   return RODT_ATTR("spiffs");
    case VFS_TYPE_SD:       return RODT_ATTR("sd");
    case VFS_TYPE_TMPFS:    return RODT_ATTR("tmpfs");
    case VFS_TYPE_PROCFS:   return RODT_ATTR("procfs");
    case VFS_TYPE_SYSFS:    return RODT_ATTR("sysfs");
    case VFS_TYPE_DEVFS:    return RODT_ATTR("devfs");
    case VFS_TYPE_VFAT:     return RODT_ATTR("vfat");
    default:                return RODT_ATTR("unknown");
    }
}

/**
 * @brief Reads a big-endian (network order) 16-bit value.
 * @param at The first of the two bytes.
 * @return The value.
 */
uint16_t BytesToUint16BE(const uint8_t *at)
{
    return (uint16_t)(((uint16_t)at[0] << 8) | at[1]);
}

/**
 * @brief Reads a big-endian (network order) 32-bit value.
 * @param at The first of the four bytes.
 * @return The value.
 */
uint32_t BytesToUint32BE(const uint8_t *at)
{
    return ((uint32_t)at[0] << 24) | ((uint32_t)at[1] << 16) | ((uint32_t)at[2] << 8) | (uint32_t)at[3];
}

/**
 * @brief Reads a big-endian (network order) 64-bit value.
 * @param at The first of the eight bytes.
 * @return The value.
 */
uint64_t BytesToUint64BE(const uint8_t *at)
{
    return ((uint64_t)BytesToUint32BE(at) << 32) | (uint64_t)BytesToUint32BE(at + 4);
}

/**
 * @brief Reads a little-endian 16-bit value.
 * @param at The first of the two bytes.
 * @return The value.
 */
uint16_t BytesToUint16LE(const uint8_t *at)
{
    return (uint16_t)(at[0] | ((uint16_t)at[1] << 8));
}

/**
 * @brief Reads a little-endian 32-bit value.
 * @param at The first of the four bytes.
 * @return The value.
 */
uint32_t BytesToUint32LE(const uint8_t *at)
{
    return (uint32_t)at[0] | ((uint32_t)at[1] << 8) | ((uint32_t)at[2] << 16) | ((uint32_t)at[3] << 24);
}

/**
 * @brief Writes a 16-bit value in big-endian (network) order.
 * @param val The value.
 * @param at Where the two bytes go.
 */
void Uint16ToBytesBE(uint16_t val, uint8_t *at)
{
    at[0] = (uint8_t)(val >> 8);
    at[1] = (uint8_t)val;
}

/**
 * @brief Writes a 32-bit value in big-endian (network) order.
 * @param val The value.
 * @param at Where the four bytes go.
 */
void Uint32ToBytesBE(uint32_t val, uint8_t *at)
{
    at[0] = (uint8_t)(val >> 24);
    at[1] = (uint8_t)(val >> 16);
    at[2] = (uint8_t)(val >> 8);
    at[3] = (uint8_t)val;
}

/**
 * @brief Writes a 64-bit value in big-endian (network) order.
 * @param val The value.
 * @param at Where the eight bytes go.
 */
void Uint64ToBytesBE(uint64_t val, uint8_t *at)
{
    Uint32ToBytesBE((uint32_t)(val >> 32), at);
    Uint32ToBytesBE((uint32_t)val, at + 4);
}

/**
 * @brief Writes a 16-bit value in little-endian order.
 * @param val The value.
 * @param at Where the two bytes go.
 */
void Uint16ToBytesLE(uint16_t val, uint8_t *at)
{
    at[0] = (uint8_t)val;
    at[1] = (uint8_t)(val >> 8);
}

/**
 * @brief Writes a 32-bit value in little-endian order.
 * @param val The value.
 * @param at Where the four bytes go.
 */
void Uint32ToBytesLE(uint32_t val, uint8_t *at)
{
    at[0] = (uint8_t)val;
    at[1] = (uint8_t)(val >> 8);
    at[2] = (uint8_t)(val >> 16);
    at[3] = (uint8_t)(val >> 24);
}

/**
 * @brief Appends a 32-bit value in big-endian (network) order.
 * @param out The bytes to append to.
 * @param val The value.
 */
void AppendUint32BE(pdiutil::vector<uint8_t> &out, uint32_t val)
{
    uint8_t bytes[4];
    Uint32ToBytesBE(val, bytes);
    out.insert(out.end(), bytes, bytes + 4);
}

/**
 * @brief Appends a 64-bit value in big-endian (network) order.
 * @param out The bytes to append to.
 * @param val The value.
 */
void AppendUint64BE(pdiutil::vector<uint8_t> &out, uint64_t val)
{
    uint8_t bytes[8];
    Uint64ToBytesBE(val, bytes);
    out.insert(out.end(), bytes, bytes + 8);
}

/**
 * @brief Reads a whole number written as nothing but digits that fits 32 bits.
 * @param pString The digits.
 * @param _len How many characters to read.
 * @param out The number, set only when the digits are one.
 * @return Whether every character was a digit and the number fit.
 */
bool ParseUint32(const char *pString, uint16_t _len, uint32_t &out)
{
    if (nullptr == pString || 0 == _len) {
        return false;
    }
    uint32_t value = 0;
    for (uint16_t i = 0; i < _len; i++) {
        if (pString[i] < '0' || pString[i] > '9') {
            return false;
        }
        uint32_t digit = (uint32_t)(pString[i] - '0');
        if (value > (0xFFFFFFFFUL - digit) / 10) {
            return false;
        }
        value = value * 10 + digit;
    }
    out = value;
    return true;
}

/**
 * @brief Reads a number written as nothing but octal digits, no larger than max.
 * @param pString The digits.
 * @param _len How many characters to read.
 * @param max The largest value taken.
 * @param out The number, set only when the digits are one.
 * @return Whether every character was an octal digit and the number fit max.
 */
bool ParseOctal(const char *pString, uint16_t _len, uint32_t max, uint32_t &out)
{
    if (nullptr == pString || 0 == _len) {
        return false;
    }
    uint32_t value = 0;
    for (uint16_t i = 0; i < _len; i++) {
        if (pString[i] < '0' || pString[i] > '7') {
            return false;
        }
        value = (value << 3) | (uint32_t)(pString[i] - '0');
        if (value > max) {
            return false;
        }
    }
    out = value;
    return true;
}

/**
 * @brief Reads a whole number, an optional sign then nothing but digits, that
 *        fits 64 bits.
 * @param pString The text.
 * @param _len How many characters to read.
 * @param out The number, set only when the text is one.
 * @return Whether the text was a number and it fit.
 */
bool ParseInt64(const char *pString, uint16_t _len, int64_t &out)
{
    if (nullptr == pString || 0 == _len) {
        return false;
    }
    uint16_t i = 0;
    bool negative = false;
    if ('-' == pString[0] || '+' == pString[0]) {
        negative = ('-' == pString[0]);
        i = 1;
    }
    if (i >= _len) {
        return false;
    }
    uint64_t limit = negative ? (uint64_t)INT64_MAX + 1 : (uint64_t)INT64_MAX;
    uint64_t value = 0;
    for (; i < _len; i++) {
        if (pString[i] < '0' || pString[i] > '9') {
            return false;
        }
        uint64_t digit = (uint64_t)(pString[i] - '0');
        if (value > (limit - digit) / 10) {
            return false;
        }
        value = value * 10 + digit;
    }
    out = negative ? (int64_t)(0 - value) : (int64_t)value;
    return true;
}

/**
 * @brief Reads a POSIX TZ string that names a zone and its fixed offset, such as
 *        IST-5:30, UTC0 or <+0545>-5:45; one carrying daylight-saving rules is refused.
 * @param tz The zone text.
 * @param _len How many characters to read.
 * @param utcoffset Seconds local time is ahead of UTC, set only when the text is one.
 * @return Whether the text was a fixed-offset zone.
 */
bool ParsePosixTz(const char *tz, uint16_t _len, int32_t &utcoffset)
{
    if (nullptr == tz || 0 == _len) {
        return false;
    }

    uint16_t i = 0;
    uint16_t namelen = 0;
    if ('<' == tz[0]) {
        i = 1;
        while (i < _len && '>' != tz[i]) {
            char c = tz[i];
            bool allowed = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || '+' == c || '-' == c;
            if (!allowed) {
                return false;
            }
            i++;
            namelen++;
        }
        if (i >= _len) {
            return false;
        }
        i++;
    } else {
        while (i < _len && ((tz[i] >= 'A' && tz[i] <= 'Z') || (tz[i] >= 'a' && tz[i] <= 'z'))) {
            i++;
            namelen++;
        }
    }
    if (namelen < 3) {
        return false;
    }

    bool west = true;
    if (i < _len && ('+' == tz[i] || '-' == tz[i])) {
        west = ('+' == tz[i]);
        i++;
    }

    uint32_t parts[3] = {0, 0, 0};
    uint8_t count = 0;
    while (count < 3) {
        uint16_t start = i;
        while (i < _len && tz[i] >= '0' && tz[i] <= '9') {
            i++;
        }
        if (i == start || (i - start) > 2 || !ParseUint32(tz + start, (uint16_t)(i - start), parts[count])) {
            return false;
        }
        count++;
        if (count < 3 && i < _len && ':' == tz[i]) {
            i++;
            continue;
        }
        break;
    }

    if (i != _len || parts[0] > 24 || parts[1] > 59 || parts[2] > 59) {
        return false;
    }

    int32_t seconds = (int32_t)(parts[0] * 3600 + parts[1] * 60 + parts[2]);
    utcoffset = west ? -seconds : seconds;
    return true;
}

/**
 * @brief Writes an offset from UTC as a sign, hours and minutes, such as +0530.
 * @param utcoffset Seconds local time is ahead of UTC.
 * @param out At least 6 characters, NUL terminated on return.
 */
void UtcOffsetToString(int32_t utcoffset, char *out)
{
    if (nullptr == out) {
        return;
    }
    uint32_t magnitude = (utcoffset < 0) ? (uint32_t)(0 - (int64_t)utcoffset) : (uint32_t)utcoffset;
    uint32_t hours = (magnitude / 3600) % 100;
    uint32_t minutes = (magnitude % 3600) / 60;
    out[0] = (utcoffset < 0) ? '-' : '+';
    out[1] = (char)('0' + hours / 10);
    out[2] = (char)('0' + hours % 10);
    out[3] = (char)('0' + minutes / 10);
    out[4] = (char)('0' + minutes % 10);
    out[5] = 0;
}

/**
 * @brief Writes a size in bytes as fdisk, lsblk and df -h do: "3.7G" short, "3.75
 * GiB" long.
 * @param bytes The size.
 * @param shortform One letter unit and one decimal for small values.
 * @param out Where the text goes.
 * @param outsize Bytes out holds.
 */
void BytesToSizeString(uint64_t bytes, bool shortform, char *out, uint8_t outsize)
{
  if( nullptr == out || 0 == outsize ){
    return;
  }
  const char units[] = {'B', 'K', 'M', 'G', 'T', 'P', 'E'};
  uint8_t unit = 0;
  uint64_t whole = bytes;
  while( unit < 6 && whole >= 1024 ){
    whole /= 1024;
    unit++;
  }
  uint8_t decimals = 0;
  uint64_t scale = 1;
  uint64_t scaled = 0;
  for( ;; ){
    decimals = shortform ? ((whole < 10 && unit > 0) ? 1 : 0) : ((unit > 0) ? 2 : 0);
    scale = (1 == decimals) ? 10 : (2 == decimals) ? 100 : 1;
    uint64_t divisor = (uint64_t)1 << (10 * unit);
    uint64_t rest = bytes % divisor;
    uint64_t part = divisor;
    while( part > ((uint64_t)1 << 40) ){
      rest >>= 10;
      part >>= 10;
    }
    scaled = (bytes / divisor) * scale + (rest * scale + part / 2) / part;
    if( unit > 0 && unit < 6 && scaled >= 1024 * scale ){
      unit++;
      whole = bytes >> (10 * unit);
      continue;
    }
    break;
  }
  uint64_t integer = scaled / scale;
  uint64_t fraction = scaled % scale;
  if( 2 == decimals && 0 == fraction % 10 ){
    fraction /= 10;
    decimals = 1;
  }
  if( 1 == decimals && 0 == fraction ){
    decimals = 0;
  }

  char number[24];
  uint8_t len = 0;
  char digits[21];
  uint8_t d = 0;
  do {
    digits[d++] = (char)('0' + integer % 10);
    integer /= 10;
  } while( integer > 0 && d < sizeof(digits) );
  while( d > 0 ) number[len++] = digits[--d];
  if( decimals > 0 ){
    number[len++] = '.';
    uint64_t power = (2 == decimals) ? 10 : 1;
    while( power > 0 ){
      number[len++] = (char)('0' + (fraction / power) % 10);
      power /= 10;
    }
  }
  number[len] = '\0';

  uint8_t at = 0;
  for( uint8_t i = 0; i < len && at + 1 < outsize; i++ ) out[at++] = number[i];
  if( shortform ){
    if( at + 1 < outsize ) out[at++] = units[unit];
  }else{
    const char *suffix = (0 == unit) ? " B" : (1 == unit) ? " KiB" : (2 == unit) ? " MiB" : (3 == unit) ? " GiB" : (4 == unit) ? " TiB" : (5 == unit) ? " PiB" : " EiB";
    for( const char *c = suffix; '\0' != *c && at + 1 < outsize; c++ ) out[at++] = *c;
  }
  out[at] = '\0';
}
