/******************************* SafeAlloc *************************************
This file is part of the PDI stack.

This is free software. You can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
Created Date    : 6th June 2026
******************************************************************************/

#include "DataTypeDef.h"
#include <interface/pdi.h>

namespace pdiutil {

// Lives in .bss, so it reads false throughout static initialization. Allocations
// made from global constructors run before __i_instance and __i_dvc_ctrl exist,
// and querying them there dispatches on an unconstructed vtable.
static bool s_heap_check_armed = false;

void enable_heap_check() {
    s_heap_check_armed = true;
}

static uint32_t s_refusals = 0;

/**
 * @brief How many allocations the heap check has refused since boot.
 */
uint32_t safe_alloc_refusals() {
#ifdef ENABLE_CONTEXTUAL_EXECUTION
    return __atomic_load_n(&s_refusals, __ATOMIC_RELAXED);
#else
    return s_refusals;
#endif
}

/**
 * @brief Counts one refused allocation, for a caller that judged the heap itself.
 */
void note_refusal() {
#ifdef ENABLE_CONTEXTUAL_EXECUTION
    __atomic_fetch_add(&s_refusals, 1, __ATOMIC_RELAXED);
#else
    s_refusals++;
#endif
}

/**
 * @brief The most bytes one allocation could take right now under the same two
 *        checks as has_heap_for(); the largest size_t when the check is not armed or the port reports neither figure.
 */
size_t heap_room() {
    if (!s_heap_check_armed) return (size_t)-1;
    iUtilityInterface &utility = __i_instance.getUtilityInstance();
    size_t room = (size_t)-1;
    uint32_t free_heap = utility.get_free_heap();
    if (free_heap != 0) {
        room = (free_heap > PDI_SAFE_ALLOC_HEAP_MARGIN) ? (size_t)(free_heap - PDI_SAFE_ALLOC_HEAP_MARGIN) : 0;
    }
    uint32_t largest_block = utility.get_max_free_block();
    if (largest_block != 0 && (size_t)largest_block < room) {
        room = largest_block;
    }
    return room;
}

bool has_heap_for(size_t bytes) {
    if (!s_heap_check_armed) return true;

    iUtilityInterface &utility = __i_instance.getUtilityInstance();

    // the margin is headroom the rest of the system keeps once this request is
    // taken, so it belongs to the total heap and not to the block it comes from
    uint32_t free_heap = utility.get_free_heap();
    if (free_heap != 0 && free_heap < (bytes + PDI_SAFE_ALLOC_HEAP_MARGIN)) {
        s_refusals++;
        return false;
    }

    // malloc needs the bytes in one piece, so the largest free block has to hold
    // the request itself. A port that cannot report it answers zero.
    if (bytes > PDI_SAFE_ALLOC_SMALL_REQUEST) {
        uint32_t largest_block = utility.get_max_free_block();
        if (largest_block != 0 && largest_block < bytes) {
            s_refusals++;
            return false;
        }
    }

    return true;
}

} // namespace pdiutil
