/******************************** Directory List *******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Building the entry list a directory listing hands back, so a listing the heap
cannot hold whole is refused rather than handed back with entries missing.

Author          : Suraj I.
created Date    : 7th Dec 2026
******************************************************************************/

#ifndef _DIR_LIST_H_
#define _DIR_LIST_H_

#include "DataTypeDef.h"

/**
 * Adds entry to the list; false when the list cannot grow, the entry's name
 * then freed so the caller refuses the listing without a leak.
 */
static inline bool dirListAdd(pdiutil::vector<file_info_t> &items, file_info_t &entry)
{
    uint32_t count = (uint32_t)items.size();
    items.push_back(entry);
    if (items.size() != count + 1)
    {
        pdiutil::safe_delete_array(entry.m_name);
        return false;
    }
    return true;
}

/**
 * Frees the names of the entries from index from on and drops them, putting the
 * list back as it was before a refused listing added to it.
 */
static inline void dirListDrop(pdiutil::vector<file_info_t> &items, uint32_t from)
{
    while (items.size() > from)
    {
        pdiutil::safe_delete_array(items.back().m_name);
        items.pop_back();
    }
}

#endif
