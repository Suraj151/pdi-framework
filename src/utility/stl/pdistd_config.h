/******************************** PDI STD Config ******************************
This file is part of the PDI stack.

This is free software. You can redistribute it and/or modify it but without any
warranty.

Settings shared by the framework's own standard library containers.

Author          : Suraj I.
Created Date    : 29th Nov 2026
******************************************************************************/

#ifndef _PDISTD_CONFIG_H_
#define _PDISTD_CONFIG_H_

#include <stddef.h>

#ifndef __PDISTD_MIN_ALLOC_BYTES__
#define __PDISTD_MIN_ALLOC_BYTES__ 8 /* smallest first allocation a container makes, in bytes */
#endif

namespace pdistd {

    typedef decltype(nullptr) nullptr_t;

    /**
     * Stops the program on a programming error the containers cannot recover from.
     */
    [[noreturn]] inline void fatal()
    {
        __builtin_trap();
    }

} // namespace pdistd

#endif // _PDISTD_CONFIG_H_
