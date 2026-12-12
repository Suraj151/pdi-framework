/******************************** PDI STD Char Traits *************************
This file is part of the PDI stack.

This is free software. You can redistribute it and/or modify it but without any
warranty.

The character operations behind the string, built once.

Author          : Suraj I.
Created Date    : 29th Nov 2026
******************************************************************************/

#include "../DataTypeDef.h"

namespace pdistd {

    typedef size_t __attribute__((__may_alias__)) word_t;

    /**
     * How many characters come before the terminator.
     */
    size_t char_traits::length(const char *s)
    {
        const char *at = s;
        while ('\0' != *at)
        {
            ++at;
        }
        return (size_t)(at - s);
    }

    /**
     * Compares n characters as unsigned bytes: below zero when a orders first, zero when
     * they match, above zero when b orders first.
     */
    int char_traits::compare(const char *a, const char *b, size_t n)
    {
        for (size_t i = 0; i < n; ++i)
        {
            unsigned char x = (unsigned char)a[i];
            unsigned char y = (unsigned char)b[i];
            if (x != y)
            {
                return (x < y) ? -1 : 1;
            }
        }
        return 0;
    }

    /**
     * The first of the n characters at s that equals c, or null.
     */
    const char *char_traits::find(const char *s, size_t n, char c)
    {
        for (size_t i = 0; i < n; ++i)
        {
            if (c == s[i])
            {
                return s + i;
            }
        }
        return 0;
    }

    /**
     * Copies n characters from src to dst; the two must not overlap.
     */
    char *char_traits::copy(char *dst, const char *src, size_t n)
    {
        size_t i = 0;
        if (0 == (((size_t)dst ^ (size_t)src) & (sizeof(word_t) - 1)))
        {
            for (; i < n && 0 != (((size_t)(dst + i)) & (sizeof(word_t) - 1)); ++i)
            {
                dst[i] = src[i];
            }
            for (; i + sizeof(word_t) <= n; i += sizeof(word_t))
            {
                *(word_t *)(dst + i) = *(const word_t *)(src + i);
            }
        }
        for (; i < n; ++i)
        {
            dst[i] = src[i];
        }
        return dst;
    }

    /**
     * Copies n characters from src to dst, the two allowed to overlap.
     */
    char *char_traits::move(char *dst, const char *src, size_t n)
    {
        bool aligned = (0 == (((size_t)dst ^ (size_t)src) & (sizeof(word_t) - 1)));
        if (dst < src)
        {
            size_t i = 0;
            if (aligned)
            {
                for (; i < n && 0 != (((size_t)(dst + i)) & (sizeof(word_t) - 1)); ++i)
                {
                    dst[i] = src[i];
                }
                for (; i + sizeof(word_t) <= n; i += sizeof(word_t))
                {
                    *(word_t *)(dst + i) = *(const word_t *)(src + i);
                }
            }
            for (; i < n; ++i)
            {
                dst[i] = src[i];
            }
        }
        else if (dst > src)
        {
            size_t i = n;
            if (aligned)
            {
                for (; i > 0 && 0 != (((size_t)(dst + i)) & (sizeof(word_t) - 1)); --i)
                {
                    dst[i - 1] = src[i - 1];
                }
                for (; i >= sizeof(word_t); i -= sizeof(word_t))
                {
                    *(word_t *)(dst + i - sizeof(word_t)) = *(const word_t *)(src + i - sizeof(word_t));
                }
            }
            for (; i > 0; --i)
            {
                dst[i - 1] = src[i - 1];
            }
        }
        return dst;
    }

    /**
     * Sets n characters at dst to c.
     */
    char *char_traits::assign(char *dst, size_t n, char c)
    {
        size_t i = 0;
        for (; i < n && 0 != (((size_t)(dst + i)) & (sizeof(word_t) - 1)); ++i)
        {
            dst[i] = c;
        }
        if (i + sizeof(word_t) <= n)
        {
            word_t fill = 0;
            for (size_t b = 0; b < sizeof(word_t); ++b)
            {
                fill = (word_t)((fill << 8) | (unsigned char)c);
            }
            for (; i + sizeof(word_t) <= n; i += sizeof(word_t))
            {
                *(word_t *)(dst + i) = fill;
            }
        }
        for (; i < n; ++i)
        {
            dst[i] = c;
        }
        return dst;
    }

} // namespace pdistd
