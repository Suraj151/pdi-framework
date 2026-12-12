/******************************** POSIX stdlib ********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

The caller's environment variables: the session's own, over the base file every
session shares.

Author          : Suraj I.
created Date    : 7th Dec 2026
******************************************************************************/

#ifndef _PDI_STDLIB_H_
#define _PDI_STDLIB_H_

#include "pdi_errno.h"

#if defined(ENABLE_POSIX_API) && defined(ENABLE_CMD_SERVICE)

/**
 * @brief The value of an environment variable. The text is held for the caller
 *        until its next call to this function.
 * @param name The variable.
 * @return The value, or nullptr when the variable is not set.
 */
const char *pdi_getenv(const char *name);

/**
 * @brief Sets an environment variable for the caller's session.
 * @param name The variable.
 * @param value Its value.
 * @param overwrite 0 to keep a value already set.
 * @return 0, or -1 with pdi_errno set; EINVAL for a name that is not one,
 *         ENOTSUP with no session, ENOMEM when the session holds no more.
 */
int pdi_setenv(const char *name, const char *value, int overwrite);

/**
 * @brief Drops an environment variable from the caller's session.
 * @param name The variable.
 * @return 0, or -1 with pdi_errno set; EINVAL for a name that is not one.
 */
int pdi_unsetenv(const char *name);

#endif

#ifdef ENABLE_POSIX_API

/**
 * @brief Ends the calling program with a status, from any depth of its calls.
 *        It returns only when the caller is not a loaded program.
 * @param status The status its starter reads, of which the low 8 bits count.
 */
void pdi_exit(int status);

#endif

#endif
