/****************************************************************************
**
**  This file is part of GAP, a system for computational discrete algebra.
**
**  Copyright of GAP belongs to its developers, whose names are too numerous
**  to list here. Please refer to the COPYRIGHT file for details.
**
**  SPDX-License-Identifier: GPL-2.0-or-later
**
**  This file contains the loops over the entries of packed matrices. It
**  uses no GAP types.
**
**  The entries form an array of unsigned integers of 1, 2 or 4 bytes each;
**  <size> is that number of bytes.
*/

#ifndef GAP_PACKMAT_KERNELS_H
#define GAP_PACKMAT_KERNELS_H

#include <stddef.h>
#include <stdint.h>

static inline uint32_t get_entry(const void * entries, size_t size, size_t i)
{
    switch (size) {
    case 1:
        return ((const uint8_t *)entries)[i];
    case 2:
        return ((const uint16_t *)entries)[i];
    default:
        return ((const uint32_t *)entries)[i];
    }
}

static inline void
set_entry(void * entries, size_t size, size_t i, uint32_t x)
{
    switch (size) {
    case 1:
        ((uint8_t *)entries)[i] = (uint8_t)x;
        break;
    case 2:
        ((uint16_t *)entries)[i] = (uint16_t)x;
        break;
    default:
        ((uint32_t *)entries)[i] = x;
        break;
    }
}

// The first index where the arrays a and b differ, or len if there is none
static inline size_t
first_difference(const void * a, const void * b, size_t size, size_t len)
{
    size_t i = 0;
    while (i < len && get_entry(a, size, i) == get_entry(b, size, i))
        i++;
    return i;
}

#endif    // GAP_PACKMAT_KERNELS_H
