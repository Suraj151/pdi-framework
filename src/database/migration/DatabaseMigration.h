/************************** Database Migration **********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

The migrations the database still runs: one db_migrate() overload per table
struct whose fields moved or grew, picked over the do-nothing template in
DatabaseTable.h. Each overload calls the steps of its table's migration file
under this folder. Once a step's deprecation notice has run its course, its call
is removed from DatabaseMigration.cpp and its file stays here as history.

Author          : Suraj I.
created Date    : 30th Nov 2026
******************************************************************************/

#ifndef _DATABASE_MIGRATION_H_
#define _DATABASE_MIGRATION_H_

#include <config/Config.h>

#ifdef ENABLE_WIFI_SERVICE
/**
 * carry a wifi record written by an earlier version of the table into the
 * current layout.
 *
 * @param   uint16_t       _from_version  version the record was written by
 * @param   wifi_configs*  _table         the record as read over the struct defaults
 * @param   uint16_t       _stored_len    bytes the record held
 * @return  bool           true when the record is usable
 */
bool db_migrate(uint16_t _from_version, wifi_configs *_table, uint16_t _stored_len);
#endif

#endif
