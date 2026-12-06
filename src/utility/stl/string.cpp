/******************************** PDI STD String ******************************
This file is part of the PDI stack.

This is free software. You can redistribute it and/or modify it but without any
warranty.

The parts of the string kept out of the header, so each is built once.

Author          : Suraj I.
Created Date    : 29th Nov 2026
******************************************************************************/

#include "../DataTypeDef.h"

namespace pdistd {

    const string::size_type string::npos;

    /**
     * A copy of another string, holding exactly its characters.
     */
    string::string(const string &other) : m_data(0), m_capacity(0), m_size(0)
    {
        assign(other.data(), other.m_size);
    }

    /**
     * Up to n characters of another string from pos.
     */
    string::string(const string &other, size_type pos, size_type n) : m_data(0), m_capacity(0), m_size(0)
    {
        assign(other, pos, n);
    }

    /**
     * The n characters at s, embedded NULs included.
     */
    string::string(const char *s, size_type n) : m_data(0), m_capacity(0), m_size(0)
    {
        if (0 != s)
        {
            assign(s, (npos == n) ? char_traits::length(s) : n);
        }
    }

    /**
     * The characters of s up to its terminator; a null s gives an empty string.
     */
    string::string(const char *s) : m_data(0), m_capacity(0), m_size(0)
    {
        if (0 != s)
        {
            assign(s, char_traits::length(s));
        }
    }

    /**
     * n copies of c.
     */
    string::string(size_type n, char c) : m_data(0), m_capacity(0), m_size(0)
    {
        resize(n, c);
    }

    /**
     * Replaces the text with a copy of another string's; a refused growth leaves it as it was.
     */
    string &string::operator=(const string &other)
    {
        if (this != &other)
        {
            assign(other.data(), other.m_size);
        }
        return *this;
    }

    /**
     * Makes room for n characters and the terminator after them; false when the heap refuses.
     */
    bool string::room(size_type n)
    {
        if (n <= m_capacity && 0 != m_data)
        {
            return true;
        }
        size_type held = (0 == m_data) ? 0 : m_capacity + 1;
        size_type grown = held + (held >> 1);
        if (grown < __PDISTD_MIN_ALLOC_BYTES__)
        {
            grown = __PDISTD_MIN_ALLOC_BYTES__;
        }
        if (grown < n + 1)
        {
            grown = n + 1;
        }
        char *fresh = static_cast<char *>(pdiutil::safe_alloc_bytes(grown));
        if (0 == fresh)
        {
            return false;
        }
        if (0 != m_size)
        {
            char_traits::copy(fresh, m_data, m_size);
        }
        fresh[m_size] = '\0';
        pdiutil::safe_free_bytes(m_data);
        m_data = fresh;
        m_capacity = grown - 1;
        return true;
    }

    /**
     * Makes the string n characters long, new ones copied from c; a growth the heap refuses
     * leaves it unchanged.
     */
    void string::resize(size_type n, char c)
    {
        if (n > m_size)
        {
            if (!room(n))
            {
                return;
            }
            char_traits::assign(m_data + m_size, n - m_size, c);
        }
        m_size = n;
        seal();
    }

    /**
     * Makes room for exactly n characters without changing the text.
     */
    void string::reserve(size_type n)
    {
        if (n <= m_capacity && (0 != m_data || 0 == n))
        {
            return;
        }
        char *fresh = static_cast<char *>(pdiutil::safe_alloc_bytes(n + 1));
        if (0 == fresh)
        {
            return;
        }
        if (0 != m_size)
        {
            char_traits::copy(fresh, m_data, m_size);
        }
        fresh[m_size] = '\0';
        pdiutil::safe_free_bytes(m_data);
        m_data = fresh;
        m_capacity = n;
    }

    /**
     * Appends the n characters at s, which may be part of this string.
     */
    string &string::append(const char *s, size_type n)
    {
        if (0 == s || 0 == n)
        {
            return *this;
        }
        if (holds(s))
        {
            size_type from = s - m_data;
            if (!room(m_size + n))
            {
                return *this;
            }
            char_traits::move(m_data + m_size, m_data + from, n);
        }
        else
        {
            if (!room(m_size + n))
            {
                return *this;
            }
            char_traits::copy(m_data + m_size, s, n);
        }
        m_size += n;
        seal();
        return *this;
    }

    /**
     * Appends up to n characters of another string from pos.
     */
    string &string::append(const string &other, size_type pos, size_type n)
    {
        if (pos > other.m_size)
        {
            pos = other.m_size;
        }
        size_type left = other.m_size - pos;
        return append(other.data() + pos, (n < left) ? n : left);
    }

    /**
     * Replaces the text with the n characters at s; a refused growth leaves it as it was.
     */
    string &string::assign(const char *s, size_type n)
    {
        if (0 == s || 0 == n)
        {
            clear();
            return *this;
        }
        if (holds(s))
        {
            char_traits::move(m_data, s, n);
            m_size = n;
            seal();
            return *this;
        }
        if (n > m_capacity || 0 == m_data)
        {
            char *fresh = static_cast<char *>(pdiutil::safe_alloc_bytes(n + 1));
            if (0 == fresh)
            {
                return *this;
            }
            pdiutil::safe_free_bytes(m_data);
            m_data = fresh;
            m_capacity = n;
        }
        char_traits::copy(m_data, s, n);
        m_size = n;
        seal();
        return *this;
    }

    /**
     * Replaces the text with up to n characters of another string from pos.
     */
    string &string::assign(const string &other, size_type pos, size_type n)
    {
        if (pos > other.m_size)
        {
            pos = other.m_size;
        }
        size_type left = other.m_size - pos;
        return assign(other.data() + pos, (n < left) ? n : left);
    }

    /**
     * Replaces the text with n copies of c.
     */
    string &string::assign(size_type n, char c)
    {
        clear();
        resize(n, c);
        return *this;
    }

    /**
     * Inserts the n characters at s before pos; s may be part of this string.
     */
    string &string::insert(size_type pos, const char *s, size_type n)
    {
        return replace(pos, 0, s, n);
    }

    /**
     * Inserts up to n characters of another string, from pos2, before pos.
     */
    string &string::insert(size_type pos, const string &other, size_type pos2, size_type n)
    {
        if (pos2 > other.m_size)
        {
            pos2 = other.m_size;
        }
        size_type left = other.m_size - pos2;
        return replace(pos, 0, other.data() + pos2, (n < left) ? n : left);
    }

    /**
     * Inserts n copies of c before pos.
     */
    string &string::insert(size_type pos, size_type n, char c)
    {
        return replace(pos, 0, n, c);
    }

    /**
     * Removes up to n characters from pos.
     */
    string &string::erase(size_type pos, size_type n)
    {
        if (pos >= m_size)
        {
            return *this;
        }
        size_type left = m_size - pos;
        if (n > left)
        {
            n = left;
        }
        char_traits::move(m_data + pos, m_data + pos + n, left - n);
        m_size -= n;
        seal();
        return *this;
    }

    /**
     * Replaces up to n1 characters from pos with the n2 characters at s, which may be part of
     * this string; a growth the heap refuses leaves the string unchanged.
     */
    string &string::replace(size_type pos, size_type n1, const char *s, size_type n2)
    {
        if (0 == s)
        {
            n2 = 0;
        }
        if (0 != n2 && holds(s))
        {
            string copy(s, n2);
            if (copy.m_size != n2)
            {
                return *this;
            }
            return replace(pos, n1, copy.m_data, n2);
        }
        if (pos > m_size)
        {
            pos = m_size;
        }
        size_type left = m_size - pos;
        if (n1 > left)
        {
            n1 = left;
        }
        size_type total = m_size - n1 + n2;
        if (total > m_size && !room(total))
        {
            return *this;
        }
        if (0 != m_data)
        {
            char_traits::move(m_data + pos + n2, m_data + pos + n1, left - n1);
            if (0 != n2)
            {
                char_traits::copy(m_data + pos, s, n2);
            }
            m_size = total;
            seal();
        }
        return *this;
    }

    /**
     * Replaces up to n1 characters from pos with up to n2 characters of another string from pos2.
     */
    string &string::replace(size_type pos, size_type n1, const string &other, size_type pos2, size_type n2)
    {
        if (pos2 > other.m_size)
        {
            pos2 = other.m_size;
        }
        size_type left = other.m_size - pos2;
        return replace(pos, n1, other.data() + pos2, (n2 < left) ? n2 : left);
    }

    /**
     * Replaces up to n1 characters from pos with n2 copies of c.
     */
    string &string::replace(size_type pos, size_type n1, size_type n2, char c)
    {
        if (pos > m_size)
        {
            pos = m_size;
        }
        size_type left = m_size - pos;
        if (n1 > left)
        {
            n1 = left;
        }
        size_type total = m_size - n1 + n2;
        if (total > m_size && !room(total))
        {
            return *this;
        }
        if (0 != m_data)
        {
            char_traits::move(m_data + pos + n2, m_data + pos + n1, left - n1);
            char_traits::assign(m_data + pos, n2, c);
            m_size = total;
            seal();
        }
        return *this;
    }

    /**
     * Replaces every occurrence of search with with, scanning on past each replacement.
     */
    string &string::replace(const char *search, const char *with)
    {
        if (0 == search)
        {
            return *this;
        }
        size_type searchlen = char_traits::length(search);
        size_type withlen = (0 == with) ? 0 : char_traits::length(with);
        if (0 == searchlen)
        {
            return *this;
        }
        size_type pos = find(search, 0, searchlen);
        while (npos != pos)
        {
            size_type before = m_size;
            replace(pos, searchlen, with, withlen);
            if (m_size != before - searchlen + withlen)
            {
                break;
            }
            pos = find(search, pos + withlen, searchlen);
        }
        return *this;
    }

    /**
     * Copies up to n characters from pos into s, without a terminator, and says how many.
     */
    string::size_type string::copy(char *s, size_type n, size_type pos) const
    {
        if (pos > m_size)
        {
            pos = m_size;
        }
        size_type left = m_size - pos;
        if (n > left)
        {
            n = left;
        }
        if (0 != n)
        {
            char_traits::copy(s, m_data + pos, n);
        }
        return n;
    }

    /**
     * Where the n characters at s first occur at or after pos, or npos; an empty s is found at pos.
     */
    string::size_type string::find(const char *s, size_type pos, size_type n) const
    {
        if (0 == n)
        {
            return (pos <= m_size) ? pos : npos;
        }
        if (pos >= m_size || n > m_size - pos)
        {
            return npos;
        }
        const char *at = m_data + pos;
        const char *last = m_data + (m_size - n);
        while (at <= last)
        {
            at = char_traits::find(at, (size_type)(last - at) + 1, s[0]);
            if (0 == at)
            {
                return npos;
            }
            if (0 == char_traits::compare(at, s, n))
            {
                return at - m_data;
            }
            ++at;
        }
        return npos;
    }

    /**
     * Where the n characters at s last start at or before pos, or npos.
     */
    string::size_type string::rfind(const char *s, size_type pos, size_type n) const
    {
        if (n > m_size)
        {
            return npos;
        }
        if (0 == n)
        {
            return (pos < m_size) ? pos : m_size;
        }
        size_type start = m_size - n;
        if (pos < start)
        {
            start = pos;
        }
        while (0 != char_traits::compare(m_data + start, s, n))
        {
            if (0 == start)
            {
                return npos;
            }
            --start;
        }
        return start;
    }

    /**
     * The first position at or after pos whose character is (in) or is not (!in) one of the
     * n characters at set, or npos.
     */
    string::size_type string::scanForward(const char *set, size_type pos, size_type n, bool in) const
    {
        for (size_type i = pos; i < m_size; ++i)
        {
            if (in == (0 != char_traits::find(set, n, m_data[i])))
            {
                return i;
            }
        }
        return npos;
    }

    /**
     * The last position at or before pos whose character is (in) or is not (!in) one of the
     * n characters at set, or npos.
     */
    string::size_type string::scanBackward(const char *set, size_type pos, size_type n, bool in) const
    {
        if (0 == m_size)
        {
            return npos;
        }
        size_type i = (pos < m_size) ? pos : m_size - 1;
        while (true)
        {
            if (in == (0 != char_traits::find(set, n, m_data[i])))
            {
                return i;
            }
            if (0 == i)
            {
                return npos;
            }
            --i;
        }
    }

    /**
     * Up to n characters from pos as a new string.
     */
    string string::substr(size_type pos, size_type n) const
    {
        if (pos > m_size)
        {
            pos = m_size;
        }
        size_type left = m_size - pos;
        return string(data() + pos, (n < left) ? n : left);
    }

    /**
     * Compares up to n1 characters from pos with the n2 characters at s, as unsigned bytes and
     * then by length.
     */
    int string::compareWith(size_type pos, size_type n1, const char *s, size_type n2) const
    {
        if (pos > m_size)
        {
            pos = m_size;
        }
        size_type left = m_size - pos;
        if (n1 > left)
        {
            n1 = left;
        }
        size_type common = (n1 < n2) ? n1 : n2;
        int order = char_traits::compare(data() + pos, s, common);
        if (0 != order)
        {
            return order;
        }
        return (n1 < n2) ? -1 : ((n1 > n2) ? 1 : 0);
    }

    /**
     * Compares up to n1 characters from pos with up to n2 characters of another string from pos2.
     */
    int string::compare(size_type pos, size_type n1, const string &other, size_type pos2, size_type n2) const
    {
        if (pos2 > other.m_size)
        {
            pos2 = other.m_size;
        }
        size_type left = other.m_size - pos2;
        return compareWith(pos, n1, other.data() + pos2, (n2 < left) ? n2 : left);
    }

    /**
     * Compares up to n1 characters from pos with up to n2 characters of s.
     */
    int string::compare(size_type pos, size_type n1, const char *s, size_type n2) const
    {
        size_type slen = char_traits::length(s);
        return compareWith(pos, n1, s, (n2 < slen) ? n2 : slen);
    }

    string operator+(const string &lhs, const string &rhs)
    {
        string out;
        out.reserve(lhs.size() + rhs.size());
        out.append(lhs).append(rhs);
        return out;
    }

    string operator+(const string &lhs, const char *rhs)
    {
        string out(lhs);
        out.append(rhs);
        return out;
    }

    string operator+(const string &lhs, char rhs)
    {
        string out(lhs);
        out.push_back(rhs);
        return out;
    }

    string operator+(const char *lhs, const string &rhs)
    {
        string out(lhs);
        out.append(rhs);
        return out;
    }

    string operator+(char lhs, const string &rhs)
    {
        string out((string::size_type)1, lhs);
        out.append(rhs);
        return out;
    }

    /**
     * value in decimal, built from the last digit back; empty when the heap refuses the text.
     */
    template <class Unsigned>
    static string decimalOf(bool negative, Unsigned value)
    {
        char digits[3 * sizeof(Unsigned) + 2];
        char *at = digits + sizeof(digits);
        do
        {
            *--at = (char)('0' + (value % 10));
            value /= 10;
        } while (0 != value);
        if (negative)
        {
            *--at = '-';
        }
        return string(at, (string::size_type)((digits + sizeof(digits)) - at));
    }

    string to_string(int value) { return decimalOf(value < 0, value < 0 ? 0u - (unsigned int)value : (unsigned int)value); }
    string to_string(unsigned int value) { return decimalOf(false, value); }
    string to_string(long value) { return decimalOf(value < 0, value < 0 ? 0ul - (unsigned long)value : (unsigned long)value); }
    string to_string(unsigned long value) { return decimalOf(false, value); }
    string to_string(long long value) { return decimalOf(value < 0, value < 0 ? 0ull - (unsigned long long)value : (unsigned long long)value); }
    string to_string(unsigned long long value) { return decimalOf(false, value); }

} // namespace pdistd
