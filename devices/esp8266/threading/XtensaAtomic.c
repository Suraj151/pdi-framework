/****************************** Xtensa Atomic *********************************
This file is part of the PDI stack.

This is free software. You can redistribute it and/or modify it but without any
warranty.

The lx106 has no atomic read-modify-write instruction, so the compiler calls a
library routine for one; the core does not supply it. Interrupts are masked and
the previous level restored, so it nests inside any critical section.

Author          : Suraj I.
Created Date    : 11th Dec 2026
******************************************************************************/

/**
 * Adds to a 32-bit value as one step and answers what it held before.
 */
unsigned int __atomic_fetch_add_4(volatile void *ptr, unsigned int val, int memorder)
{
    unsigned int state;
    volatile unsigned int *word = (volatile unsigned int *)ptr;
    (void)memorder;
    __asm__ __volatile__("rsil %0, 15" : "=a"(state) : : "memory");
    unsigned int had = *word;
    *word = had + val;
    __asm__ __volatile__("wsr %0, ps\n\tisync" : : "a"(state) : "memory");
    return had;
}
