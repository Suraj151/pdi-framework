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
        for (size_t i = 0; i < n; ++i)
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
        if (dst < src)
        {
            for (size_t i = 0; i < n; ++i)
            {
                dst[i] = src[i];
            }
        }
        else if (dst > src)
        {
            for (size_t i = n; i > 0; --i)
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
        for (size_t i = 0; i < n; ++i)
        {
            dst[i] = c;
        }
        return dst;
    }

} // namespace pdistd
