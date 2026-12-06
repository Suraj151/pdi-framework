/********************** String Operations Utility *****************************
This file is part of the PDI stack.

This is free software. You can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
Created Date    : 1st June 2019
******************************************************************************/

#include "DataTypeConversions.h"
#include "StringOperations.h"

/**
 * @brief Finds the first occurrence of a substring in a string.
 * 
 * This function searches for the first occurrence of a substring within a given string.
 * If the substring is found, it returns the index of the first occurrence; otherwise, it returns -1.
 *
 * @param str The main string to search in.
 * @param substr The substring to search for.
 * @param _len The maximum length to search (default is 300).
 * @return The index of the first occurrence of the substring, or -1 if not found.
 */
int __strstr(const char *str, const char *substr, int _len)
{
    if (nullptr == str || nullptr == substr || 0 == strlen(str) || 0 == strlen(substr))
    {
        return -1;
    }

    int n = 0;

    while (*(str+n) && n < _len)
    {
        char *pattern = (char *)substr;

        int p = 0;
        while (*(str+n+p) && *pattern && *(str+n+p) == *pattern)
        {
            p++;
            pattern++;
        }

        if (!*pattern)
            return n;

        n++;
    }

    return -1;
}

int __strstr_unquoted(const char *str, const char *substr, int _len)
{
    if (nullptr == str || nullptr == substr || 0 == strlen(str) || 0 == strlen(substr))
    {
        return -1;
    }

    int n = 0;
    bool insingle = false;
    bool indouble = false;

    while (*(str + n) && n < _len)
    {
        char c = *(str + n);

        if ('\'' == c && !indouble)
        {
            insingle = !insingle;
            n++;
            continue;
        }

        if ('"' == c && !insingle)
        {
            indouble = !indouble;
            n++;
            continue;
        }

        if (!insingle && !indouble)
        {
            char *pattern = (char *)substr;

            int p = 0;
            while (*(str + n + p) && *pattern && *(str + n + p) == *pattern)
            {
                p++;
                pattern++;
            }

            if (!*pattern)
                return n;
        }

        n++;
    }

    return -1;
}

int32_t __strstr(const char *str, uint32_t _strlen, const char *substr, uint32_t _substrlen, uint32_t _from)
{
    if (nullptr == str || nullptr == substr || 0 == _substrlen || _substrlen > _strlen)
    {
        return -1;
    }

    uint32_t last = _strlen - _substrlen;

    for (uint32_t n = _from; n <= last; n++)
    {
        const char *hit = (const char *)memchr(str + n, substr[0], (last - n) + 1);

        if (nullptr == hit)
        {
            break;
        }

        n = (uint32_t)(hit - str);

        if (0 == memcmp(hit, substr, _substrlen))
        {
            return (int32_t)n;
        }
    }

    return -1;
}

/**
 * @brief Whether a name matches a shell glob: `*` any run, `?` one character, `[...]` a set
 * or range, `[!...]` its complement, and a backslash taking the next character literally.
 * @param _pattern The glob to match against.
 * @param _plen The length of the glob.
 * @param _str The name to test.
 * @param _slen The length of the name.
 * @return True when the whole name matches the whole glob.
 */
bool __glob_match(const char *_pattern, uint32_t _plen, const char *_str, uint32_t _slen)
{
    if (nullptr == _pattern || nullptr == _str) {
        return false;
    }

    uint32_t p = 0, s = 0;
    uint32_t starp = 0, stars = 0;
    bool starred = false;

    while (s < _slen) {

        if (p < _plen && '*' == _pattern[p]) {
            starred = true;
            starp = ++p;
            stars = s;
            continue;
        }

        bool matched = false;
        uint32_t next = p;

        if (p < _plen && '?' == _pattern[p]) {
            matched = true;
            next = p + 1;
        } else if (p < _plen && '[' == _pattern[p]) {
            uint32_t q = p + 1;
            bool negate = (q < _plen && ('!' == _pattern[q] || '^' == _pattern[q]));
            if (negate) q++;
            bool inset = false;
            bool first = true;
            while (q < _plen && (first || ']' != _pattern[q])) {
                char lo = _pattern[q];
                char hi = lo;
                if (q + 2 < _plen && '-' == _pattern[q + 1] && ']' != _pattern[q + 2]) {
                    hi = _pattern[q + 2];
                    q += 2;
                }
                if (_str[s] >= lo && _str[s] <= hi) inset = true;
                q++;
                first = false;
            }
            if (q < _plen) {
                matched = (inset != negate);
                next = q + 1;
            } else {
                matched = ('[' == _str[s]);
                next = p + 1;
            }
        } else if (p < _plen && '\\' == _pattern[p] && p + 1 < _plen) {
            matched = (_pattern[p + 1] == _str[s]);
            next = p + 2;
        } else if (p < _plen) {
            matched = (_pattern[p] == _str[s]);
            next = p + 1;
        }

        if (matched) {
            p = next;
            s++;
        } else if (starred) {
            p = starp;
            s = ++stars;
        } else {
            return false;
        }
    }

    while (p < _plen && '*' == _pattern[p]) {
        p++;
    }

    return p == _plen;
}

/**
 * @brief The 32 bit FNV-1a hash of a run of bytes, for telling lines apart cheaply.
 * @param _data The bytes to hash.
 * @param _len The number of bytes.
 * @return The hash value.
 */
uint32_t __hash32(const char *_data, uint32_t _len)
{
    uint32_t h = 2166136261u;
    for (uint32_t i = 0; i < _len && nullptr != _data; i++) {
        h ^= (uint8_t)_data[i];
        h *= 16777619u;
    }
    return h;
}

/**
 * Appends text as one fixed width column, padding it out or truncating it to
 * the width, the way iTerminalInterface::write_pad writes one.
 */
void __append_padded(pdiutil::string &_out, const char *_str, uint32_t _width, bool _prepad, char _pad)
{
    uint32_t len = (nullptr != _str) ? strlen(_str) : 0;

    if (len >= _width) {
        for (uint32_t i = 0; i < _width; i++) {
            _out += _str[i];
        }
        return;
    }

    for (uint32_t i = 0; _prepad && (i < _width - len); i++) {
        _out += _pad;
    }

    if (0 != len) {
        _out += _str;
    }

    for (uint32_t i = 0; !_prepad && (i < _width - len); i++) {
        _out += _pad;
    }
}

/**
 * Appends a number as one fixed width column.
 */
void __append_padded_num(pdiutil::string &_out, int64_t _value, uint32_t _width, bool _prepad, char _pad)
{
    char buf[24];

    memset(buf, 0, sizeof(buf));
    Int64ToString(_value, buf, sizeof(buf), 0);
    __append_padded(_out, buf, _width, _prepad, _pad);
}

/**
 * The nth whitespace separated field of a line, empty where the line is short.
 */
bool __line_field(const pdiutil::string &line, uint8_t index, pdiutil::string &out)
{
  out.clear();

  pdiutil::string::size_type cursor = 0;
  uint8_t seen = 0;

  while (cursor < line.length())
  {
    while (cursor < line.length() &&
           (line[cursor] == ' ' || line[cursor] == '\t'))
    {
      cursor++;
    }
    if (cursor >= line.length()) break;

    pdiutil::string::size_type stop = cursor;
    while (stop < line.length() && line[stop] != ' ' && line[stop] != '\t')
    {
      stop++;
    }

    if (seen == index)
    {
      out = line.substr(cursor, stop - cursor);
      return true;
    }

    cursor = stop;
    seen++;
  }

  return false;
}

/**
 * Splits text at each separator, keeping an empty piece between two separators but
 * not an empty last piece.
 */
void __split(const pdiutil::string &_str, char _sep, pdiutil::vector<pdiutil::string> &_out)
{
    pdiutil::string::size_type start = 0, end;
    while ((end = _str.find(_sep, start)) != pdiutil::string::npos) {
        _out.push_back(_str.substr(start, end - start));
        start = end + 1;
    }
    if (start < _str.size()) {
        _out.push_back(_str.substr(start));
    }
}

/**
 * Whether two byte runs of the given length are equal, reading every byte so the
 * time taken does not depend on where they first differ.
 */
bool __are_bytes_equal(const uint8_t *_a, const uint8_t *_b, uint32_t _len)
{
    if (nullptr == _a || nullptr == _b)
    {
        return false;
    }
    uint8_t _diff = 0;
    for (uint32_t i = 0; i < _len; i++)
    {
        _diff |= (uint8_t)(_a[i] ^ _b[i]);
    }
    return 0 == _diff;
}

/**
 * Whether a separated list holds the item as one of its pieces, whole.
 */
bool __list_contains(const pdiutil::string &_list, char _sep, const pdiutil::string &_item)
{
    pdiutil::string::size_type at = 0;
    while (at <= _list.size()) {
        pdiutil::string::size_type stop = _list.find(_sep, at);
        stop = (pdiutil::string::npos == stop) ? _list.size() : stop;
        if (stop - at == _item.size() && 0 == strncmp(_list.c_str() + at, _item.c_str(), _item.size())) {
            return true;
        }
        at = stop + 1;
    }
    return false;
}

/**
 * Takes every trailing copy of the character off the text, keeping a text that is
 * only that character.
 */
void __strip_trailing(pdiutil::string &_str, char _ch)
{
    while (_str.size() > 1 && _ch == _str[_str.size() - 1]) {
        _str.erase(_str.size() - 1);
    }
}

/**
 * Appends text as the body of a json string, escaping quotes, backslashes and
 * control characters.
 */
void __append_json_escaped(pdiutil::string &_out, const char *_str)
{
    if (nullptr == _str) return;

    for (const char *p = _str; 0 != *p; p++) {
        uint8_t c = (uint8_t)*p;
        if ('"' == c || '\\' == c) {
            _out += '\\';
            _out += (char)c;
        } else if (c < 0x20) {
            uint8_t low = c & 0x0f;
            _out += "\\u00";
            _out += (char)('0' + (c >> 4));
            _out += (char)(low < 10 ? '0' + low : 'a' + low - 10);
        } else {
            _out += (char)c;
        }
    }
}

/**
 * @brief Trims a specific character from both ends of a string.
 * 
 * This function removes occurrences of a specified character from the beginning and end of a string.
 *
 * @param str The string to trim.
 * @param _val The character to trim.
 * @param _overflow_limit The maximum length of the string (default is 300).
 * @return A pointer to the trimmed string.
 */
char *__strtrim_val(char *str, char _val, uint16_t _overflow_limit)
{
    if (nullptr == str)
    {
        return nullptr;
    }

    uint16_t n = 0;
    uint16_t len = strlen(str);

    if (0 == len)
    {
        return nullptr;
    }

    while (*str && n < _overflow_limit)
    {
        char *_begin = str;

        while (*_begin && *_begin == _val && n < len && n < _overflow_limit)
        {
            _begin++;
            n++;
        }
        while (len > 0 && *(str + len - 1) && n < _overflow_limit)
        {
            if (*(str + len - 1) == _val)
            {
                *(str + len - 1) = 0;
                n++;
                len--;
            }
            else
            {
                break;
            }
        }

        return _begin;
    }

    return nullptr;
}

/**
 * @brief Whether the character is a letter.
 *
 * @param c The character to test.
 * @return True when the character is a to z in either case.
 */
bool __is_alpha(char c)
{
    return ('a' <= c && 'z' >= c) || ('A' <= c && 'Z' >= c);
}

/**
 * @brief Whether the character is a decimal digit.
 *
 * @param c The character to test.
 * @return True when the character is 0 to 9.
 */
bool __is_digit(char c)
{
    return '0' <= c && '9' >= c;
}

/**
 * @brief Whether the character is a letter or a decimal digit.
 *
 * @param c The character to test.
 * @return True when the character is alphanumeric.
 */
bool __is_alnum(char c)
{
    return __is_alpha(c) || __is_digit(c);
}

bool __is_blank(char c)
{
    return ' ' == c || '\t' == c;
}

/**
 * @brief Trims whitespace from both ends of a string.
 *
 * This function removes leading and trailing whitespace from a string.
 *
 * @param str The string to trim.
 * @param _overflow_limit The maximum length of the string (default is 300).
 * @return A pointer to the trimmed string.
 */
char *__strtrim(char *str, uint16_t _overflow_limit)
{
    return __strtrim_val(str, ' ', _overflow_limit);
}

/**
 * @brief Compares two strings for equality.
 * 
 * This function checks whether two strings are equal.
 *
 * @param str1 The first string to compare.
 * @param str2 The second string to compare.
 * @param _overflow_limit The maximum length of the strings (default is 300).
 * @return True if the strings are equal, false otherwise.
 */
bool __are_str_equals(const char *str1, const char *str2, uint16_t _overflow_limit)
{
    if (nullptr == str1 || nullptr == str2)
    {
        return false;
    }

    uint16_t len = strlen(str1);
    if (len != strlen(str2))
    {
        return false;
    }

    for (uint16_t i = 0; i < len && i < _overflow_limit; i++)
    {
        if (str1[i] != str2[i])
        {
            return false;
        }
    }
    return true;
}

/**
 * @brief Copies text into a fixed buffer, zero filling the buffer first.
 * @param dest The buffer to copy into.
 * @param destsize The size of the buffer in bytes.
 * @param src The text to copy.
 * @param srclen The number of bytes of text.
 * @return True if the text and its terminator fit, false with the buffer untouched otherwise.
 */
bool __copy_to_buffer(char *dest, uint32_t destsize, const char *src, uint32_t srclen)
{
    if (nullptr == dest || (nullptr == src && srclen > 0) || srclen >= destsize)
    {
        return false;
    }

    memset(dest, 0, destsize);
    if (srclen > 0)
    {
        memcpy(dest, src, srclen);
    }
    return true;
}

/**
 * @brief Compares two character arrays for equality.
 * 
 * This function checks whether two character arrays are equal.
 *
 * @param array1 The first array to compare.
 * @param array2 The second array to compare.
 * @param len The length of the arrays to compare.
 * @return True if the arrays are equal, false otherwise.
 */
bool __are_arrays_equal(const char *array1, const char *array2, uint16_t len)
{
    if (nullptr == array1 || nullptr == array2)
    {
        return false;
    }

    for (uint16_t i = 0; i < len; i++)
    {
        if (array1[i] != array2[i])
        {
            return false;
        }
    }
    return true;
}

/**
 * @brief Appends an unsigned integer to a string buffer using a specified format.
 * 
 * This function appends a formatted unsigned integer to a string buffer.
 *
 * @param _str The string buffer to append to.
 * @param _format The format string (e.g., "%u").
 * @param _value The unsigned integer value to append.
 * @param _len The maximum length of the string buffer.
 */
void __appendUintToBuff(char *_str, const char *_format, uint32_t _value, int _len)
{
    if (nullptr == _str || nullptr == _format) return;

    char value[20];
    memset(value, 0, sizeof(value));
    int pos = 0;
    const char *p = _format;

    // Copy literal prefix up to the '%' specifier.
    while (*p && *p != '%' && pos < (int)sizeof(value) - 1) {
        value[pos++] = *p++;
    }

    // Substitute the %d / %u specifier with the decimal form of _value.
    // (Callers of this helper only ever use a single integer placeholder.)
    if (*p == '%') {
        p++;
        if (*p == 'd' || *p == 'u') {
            p++;
            char num[15];
            Uint32ToString(_value, num, sizeof(num));
            int numlen = (int)strlen(num);
            if (pos + numlen > (int)sizeof(value) - 1) numlen = (int)sizeof(value) - 1 - pos;
            if (numlen > 0) {
                memcpy(value + pos, num, numlen);
                pos += numlen;
            }
        }
    }

    // Copy any literal suffix after the specifier.
    while (*p && pos < (int)sizeof(value) - 1) {
        value[pos++] = *p++;
    }
    value[pos] = '\0';

    strncat(_str, value, _len);
}

/**
 * @brief Converts an IP address from integer format to string format.
 * 
 * This function converts an IP address represented as an array of 4 bytes into a string.
 *
 * @param _str The string buffer to store the IP address.
 * @param _ip The IP address in integer format (4 bytes).
 * @param _len The maximum length of the string buffer (default is 15).
 */
void __int_ip_to_str(char *_str, uint8_t *_ip, int _len)
{
    if (nullptr == _str || nullptr == _ip || _len <= 0) return;
    memset(_str, 0, _len);

    int pos = 0;
    for (int i = 0; i < 4; i++) {
        char num[4]; // max "255" + NUL
        Uint32ToString((uint32_t)_ip[i], num, sizeof(num));
        int n = (int)strlen(num);
        if (pos + n > _len - 1) n = _len - 1 - pos;
        if (n > 0) { memcpy(_str + pos, num, n); pos += n; }
        if (i < 3 && pos < _len - 1) _str[pos++] = '.';
    }
    _str[pos] = '\0';
}

/**
 * Helper: copy `src_len` bytes from `src` into `str` at `pos`, bounded by
 * (size - 1) so a trailing NUL slot is always preserved. Returns the new pos.
 */
static int __snprintf_copy(char *str, int size, int pos, const char *src, int src_len)
{
    if (pos >= size - 1 || src_len <= 0) return pos;
    int room = size - 1 - pos;
    int n = (src_len < room) ? src_len : room;
    memcpy(str + pos, src, n);
    return pos + n;
}

int __vsnprintf(char *str, int size, const char *format, va_list args)
{
    if (nullptr == str || size <= 0 || nullptr == format) return 0;

    int pos = 0;
    const char *p = format;

    while (*p && pos < size - 1) {
        if (*p != '%') {
            str[pos++] = *p++;
            continue;
        }

        // Consume '%'
        p++;

        // Flags: '0' (zero-pad) and '-' (left-justify)
        bool zero_pad = false;
        bool left_justify = false;
        while (*p == '0' || *p == '-') {
            if (*p == '0') zero_pad = true;
            else left_justify = true;
            p++;
        }

        // Width (decimal digits)
        int width = 0;
        while (*p >= '0' && *p <= '9') {
            width = width * 10 + (*p - '0');
            p++;
        }

        // Length modifier 'l'
        bool is_long = false;
        if (*p == 'l') { is_long = true; p++; }

        char tmp[32];
        int tmplen = 0;
        bool valid_spec = true;

        switch (*p) {
            case 'd':
            case 'i': {
                int32_t v = is_long ? (int32_t)va_arg(args, long)
                                    : (int32_t)va_arg(args, int);
                Int32ToString(v, tmp, sizeof(tmp));
                tmplen = (int)strlen(tmp);
                p++;
                break;
            }
            case 'u': {
                uint32_t v = is_long ? (uint32_t)va_arg(args, unsigned long)
                                     : (uint32_t)va_arg(args, unsigned int);
                Uint32ToString(v, tmp, sizeof(tmp));
                tmplen = (int)strlen(tmp);
                p++;
                break;
            }
            case 'x':
            case 'X': {
                bool cap = (*p == 'X');
                uint32_t v = is_long ? (uint32_t)va_arg(args, unsigned long)
                                     : (uint32_t)va_arg(args, unsigned int);
                Uint32ToHexString(v, tmp, sizeof(tmp), cap);
                tmplen = (int)strlen(tmp);
                // Zero-pad makes no sense for negative sign here; hex is unsigned.
                p++;
                break;
            }
            case 'f': {
                double v = va_arg(args, double);
                FloatToString(v, tmp, sizeof(tmp));
                tmplen = (int)strlen(tmp);
                p++;
                break;
            }
            case 's': {
                const char *s = va_arg(args, const char *);
                int slen = 0;
                if (nullptr != s) {
                    while (s[slen]) slen++;
                }
                // Apply width directly into the output for strings (no tmp copy).
                if (!left_justify && width > slen) {
                    for (int i = 0; i < width - slen && pos < size - 1; i++) {
                        str[pos++] = ' ';
                    }
                }
                for (int i = 0; i < slen && pos < size - 1; i++) {
                    str[pos++] = s[i];
                }
                if (left_justify && width > slen) {
                    for (int i = 0; i < width - slen && pos < size - 1; i++) {
                        str[pos++] = ' ';
                    }
                }
                p++;
                valid_spec = false; // handled inline, skip the tmp-based copy below
                break;
            }
            case 'c': {
                char c = (char)va_arg(args, int);
                tmp[0] = c;
                tmp[1] = '\0';
                tmplen = 1;
                p++;
                break;
            }
            case '%': {
                tmp[0] = '%';
                tmp[1] = '\0';
                tmplen = 1;
                p++;
                break;
            }
            default: {
                // Unrecognised specifier — echo it so it's visible.
                if (pos < size - 1) str[pos++] = '%';
                if (is_long && pos < size - 1) str[pos++] = 'l';
                if (*p && pos < size - 1) { str[pos++] = *p; p++; }
                valid_spec = false;
                break;
            }
        }

        if (!valid_spec) continue;

        // Apply width padding to numeric/char/literal-% conversions.
        if (width > tmplen && tmplen < (int)sizeof(tmp) - 1) {
            int shift = width - tmplen;
            if (tmplen + shift > (int)sizeof(tmp) - 1) shift = (int)sizeof(tmp) - 1 - tmplen;

            if (left_justify) {
                // Append spaces after the value (zero-pad ignored when left-justifying).
                for (int i = 0; i < shift; i++) tmp[tmplen + i] = ' ';
                tmplen += shift;
                tmp[tmplen] = '\0';
            } else {
                char pad = zero_pad ? '0' : ' ';
                if (zero_pad && tmplen > 0 && tmp[0] == '-') {
                    // Keep the '-' first, pad zeros between it and the digits.
                    memmove(tmp + 1 + shift, tmp + 1, tmplen - 1);
                    for (int i = 0; i < shift; i++) tmp[1 + i] = '0';
                } else {
                    memmove(tmp + shift, tmp, tmplen);
                    for (int i = 0; i < shift; i++) tmp[i] = pad;
                }
                tmplen += shift;
                tmp[tmplen] = '\0';
            }
        }

        pos = __snprintf_copy(str, size, pos, tmp, tmplen);
    }

    str[pos] = '\0';
    return pos;
}

int __snprintf(char *str, int size, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    int r = __vsnprintf(str, size, format, args);
    va_end(args);
    return r;
}

int __sprintf(char *str, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    // No size bound — callers are responsible for buffer sizing. Pass the
    // largest positive value that fits in __vsnprintf's `int size` parameter
    // (INT_MAX is 32767 on 16-bit int platforms like AVR).
    int r = __vsnprintf(str, INT_MAX, format, args);
    va_end(args);
    return r;
}

/**
 * @brief Converts an IP address from string format to integer format.
 * 
 * This function converts an IP address represented as a string into an array of 4 bytes.
 *
 * @param _str The IP address in string format.
 * @param _ip The buffer to store the IP address in integer format (4 bytes).
 * @param _len The maximum length of the string (default is 15).
 * @param _clear_str_after_done If true, clears the string after conversion (default is true).
 */
void __str_ip_to_int(char *_str, uint8_t *_ip, int _len, bool _clear_str_after_done)
{
    _ip[0] = StringToUint8(_str, 3);
    for (uint8_t i = 0, _ip_index = 1; i < strlen(_str) && i < _len; i++)
    {
        if (_str[i] == '.' && _ip_index < 4)
        {
            _ip[_ip_index++] = StringToUint8(&_str[i + 1], 3);
        }
    }
    if (_clear_str_after_done)
    {
        memset(_str, 0, _len);
    }
}

/**
 * @brief Finds and replaces a substring in a string.
 * 
 * This function searches for a substring in a string and replaces it with another substring.
 *
 * @param _str The main string to modify.
 * @param _find_str The substring to find.
 * @param _replace_with The substring to replace with.
 * @param _occurence The number of occurrences to replace.
 * @param _max_len Capacity of _str including the terminator. The result is
 * written back only when it fits; -1 allows no growth beyond the current text.
 */
void __find_and_replace(char *_str, const char *_find_str, const char *_replace_with, int _occurence, int32_t _max_len)
{
    if (nullptr == _str || nullptr == _find_str || nullptr == _replace_with)
    {
        return;
    }

    int _str_len = strlen(_str);
    int _find_str_len = strlen(_find_str);
    int _replace_str_len = strlen(_replace_with);

    if (_find_str_len <= 0 || _occurence <= 0)
    {
        return;
    }

    if (_max_len <= 0)
    {
        _max_len = _str_len + 1;
    }

    int _total_len = _str_len + (_replace_str_len * _occurence) + 1;
    char *_buf = pdiutil::safe_new_array<char>(_total_len);

    if (nullptr == _buf)
    {
        return;
    }

    int j = 0, o = 0, w = 0;
    for (; j < _str_len && o < _occurence;)
    {
        int _occur_index = __strstr(&_str[j], _find_str, _str_len-j);
        if (_occur_index >= 0)
        {
            memcpy(&_buf[w], &_str[j], _occur_index);
            w += _occur_index;
            memcpy(&_buf[w], _replace_with, _replace_str_len);
            w += _replace_str_len;
            j += _occur_index + _find_str_len;
            o++;
        }
        else
        {
            break;
        }
    }

    if (o > 0)
    {
        memcpy(&_buf[w], &_str[j], _str_len - j);
        w += _str_len - j;
        _buf[w] = 0;

        if (w < _max_len)
        {
            memcpy(_str, _buf, w + 1);
        }
    }

    pdiutil::safe_delete_array(_buf);
}

/**
 * @brief Extracts a value from a JSON string based on a key.
 * 
 * This function parses a JSON string and retrieves the value associated with a specified key.
 *
 * @param _str The JSON string to parse.
 * @param _key The key to search for.
 * @param _value The buffer to store the extracted value.
 * @param _max_value_len The maximum length of the value buffer.
 * @return True if the key-value pair was found, false otherwise.
 */
bool __get_from_json(const char *_str, const char *_key, char *_value, int _max_value_len)
{
    if (nullptr == _str || nullptr == _key || nullptr == _value || _max_value_len <= 0)
    {
        return false;
    }

    int _str_len = strlen(_str);
    int _key_len = strlen(_key);

    const char* pos = nullptr;
    int i = 0;
    while (i < _str_len && nullptr == pos) {

        if ('"' != _str[i]) { i++; continue; }

        int _open = ++i;
        while (i < _str_len && '"' != _str[i]) {
            if ('\\' == _str[i] && (i + 1) < _str_len) i++;
            i++;
        }
        if (i >= _str_len) return false;
        int _close = i++;

        int j = i;
        while (j < _str_len && (' ' == _str[j] || '\t' == _str[j] || '\r' == _str[j] || '\n' == _str[j])) j++;

        if (j < _str_len && ':' == _str[j] && (_close - _open) == _key_len && 0 == memcmp(_str + _open, _key, _key_len)) {
            pos = _str + j + 1;
        }
    }
    if (nullptr == pos)
        return false;

    while ((*pos == ' ' || *pos == '\t' || *pos == '\n') && (pos - _str) < _str_len ) pos++; // skip whitespace

    int quotes = 0, braces = 0, brackets = 0;
    const char* start = pos;
    const char* end = pos;

    while (*end) {
        char c = *end;

        if (c == '"') {

            // Count consecutive backslashes before this quote
            int backslashes = 0;
            const char* tmp = end - 1;
            while (tmp >= start && *tmp == '\\') {
                backslashes++;
                tmp--;
            }
            // If even number of backslashes → quote is not escaped
            if (backslashes % 2 == 0) {
                quotes ^= 1; // toggle inside/outside string
            }
        }else if (!quotes) {

            if (c == '{') braces++;
            else if (c == '}') braces--;
            else if (c == '[') brackets++;
            else if (c == ']') brackets--;
            else if (c == LIST_SEPARATOR_CHAR && braces == 0 && brackets == 0) break;
        }

        if (braces < 0 || brackets < 0) break; // safety
        end++;
    }

    int len = end - start;
    if (len >= _max_value_len) len = _max_value_len - 1;

    memset(_value, 0, _max_value_len);
    memcpy(_value, start, len);

    // the trimmed pointer walks forward inside _value, so the shift back to the
    // front overlaps and has to carry the trimmed length along with its nul
    char* _trimmedstr = __strtrim_val(_value, LIST_SEPARATOR_CHAR, _max_value_len);
    if( nullptr != _trimmedstr )
    memmove(_value, _trimmedstr, strlen(_trimmedstr) + 1);

    _trimmedstr = __strtrim(_value, _max_value_len);
    if( nullptr != _trimmedstr )
    memmove(_value, _trimmedstr, strlen(_trimmedstr) + 1);

    _trimmedstr = __strtrim_val(_value, '"', _max_value_len);
    if( nullptr != _trimmedstr )
    memmove(_value, _trimmedstr, strlen(_trimmedstr) + 1);

    return true;
}

/**
 * @brief Convert to lowercase if any uppercase char.
 * @param _str The string to convert to lower.
 * @param _strlen The length of the string.
 */
void __tolowercase(char *_str, int _strlen){

    for (uint16_t i = 0; i < strlen(_str) && i < _strlen; i++)
    {
        if (_str[i] >= 'A' && _str[i] <= 'Z')
        {
            _str[i] = _str[i] + 32;
        }
    }
}

/**
 * @brief Convert to uppercase if any lowercase char.
 * @param _str The string to convert to upper.
 * @param _strlen The length of the string.
 */
void __touppercase(char *_str, int _strlen){

    for (uint16_t i = 0; (nullptr != _str) && (i < strlen(_str)) && (i < _strlen); i++)
    {
        if (_str[i] >= 'a' && _str[i] <= 'z')
        {
            _str[i] = _str[i] - 32;
        }
    }
}

/**
 * @brief Get the provided interface in uppercase and lowercase format.
 * @param _iface The interface perfix.
 * @param _ifaceport The interface port.
 * @param _ifaceuppercase The pointer to the buffer to store interface format in uppercase.
 * @param _ifaceuppercase The pointer to the buffer to store interface format in lowercase.
 * @param _maxlen The max length of the formatted out.
 */
void __get_iface_key_informat( const char* _iface, uint16_t _ifaceport, char* _ifaceuppercase, char* _ifacelowercase, int _maxlen ){

    if( nullptr != _ifaceuppercase ){

        memset(_ifaceuppercase, 0, _maxlen);
        memcpy(_ifaceuppercase, _iface, strlen(_iface));
        __touppercase(_ifaceuppercase, _maxlen);
        __appendUintToBuff(_ifaceuppercase, "%d", _ifaceport, _maxlen - 1);
    }

    if( nullptr != _ifacelowercase ){

        memset(_ifacelowercase, 0, _maxlen);
        memcpy(_ifacelowercase, _iface, strlen(_iface));
        __tolowercase(_ifacelowercase, _maxlen);
        __appendUintToBuff(_ifacelowercase, "%d", _ifaceport, _maxlen - 1);
    }
}

/**
 * @brief Get the data for provided interface key.
 * @param _iface The interface perfix.
 * @param _ifaceport The interface port.
 * @param _jsonpayload The pointer to the json payload.
 * @param _ifacejsondata The pointer to the buffer to store interface json data.
 * @param _maxlen The max length of the iface json data.
 * @return True if the key-value pair was found, false otherwise.
 */
bool __get_iface_data_fromjson( const char* _iface, uint16_t _ifaceport, char* _jsonpayload, int _jsonpayloadlen, char* _ifacejsondata, int _maxjsondatalen ){

    int _iface_key_max_len = strlen(_iface) + 6;
    char _iface_label_uppercase[_iface_key_max_len];
    char _iface_label_lowercase[_iface_key_max_len];

    __get_iface_key_informat(_iface, _ifaceport, _iface_label_uppercase, _iface_label_lowercase, _iface_key_max_len);

    if (
        0 <= __strstr(_jsonpayload, _iface_label_uppercase, _jsonpayloadlen - strlen(_iface_label_uppercase)) ||
        0 <= __strstr(_jsonpayload, _iface_label_lowercase, _jsonpayloadlen - strlen(_iface_label_lowercase)) 
    ){

        if (
            __get_from_json(_jsonpayload, _iface_label_uppercase, _ifacejsondata, _maxjsondatalen) || 
            __get_from_json(_jsonpayload, _iface_label_lowercase, _ifacejsondata, _maxjsondatalen))
        {
            return true;
        }
    }

    return false;
}
