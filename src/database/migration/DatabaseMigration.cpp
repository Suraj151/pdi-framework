/************************** Database Migration **********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 30th Nov 2026
******************************************************************************/

#include "DatabaseMigration.h"

#ifdef ENABLE_WIFI_SERVICE

#include "WiFiTableMigration.h"

bool db_migrate(uint16_t _from_version, wifi_configs *_table, uint16_t _stored_len)
{
  if( 1 == _from_version ){
    return WiFiTableMigration::fromV1(_table, _stored_len);
  }
  return true;
}

#endif
