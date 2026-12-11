/****************************************************************************
**
**  This file is part of GAP, a system for computational discrete algebra.
**
**  Copyright of GAP belongs to its developers, whose names are too numerous
**  to list here. Please refer to the COPYRIGHT file for details.
**
**  SPDX-License-Identifier: GPL-2.0-or-later
**
**  Internal to the packed matrix core: the kind GF3, residues mod 3 on two
**  bit planes (packmat.h). A unit is a pair of words, plane 0 then plane 1,
**  holding 64 cells; residue x is bit 0 of x in plane 0 and bit 1 in plane
**  1. Rows lie in units as GF2's rows lie in words, so positions of cells
**  are bits of the "unit space", bit b in bit b % 64 of unit b / 64.
**
**  x + y takes 6 bitwise operations per unit (gf3search.c found none
**  shorter); -x swaps the planes, so x - y is x + y with y's planes
**  swapped, and the multiples of a unit are 0, x and -x.
*/

#ifndef PACKMAT_GF3_H
#define PACKMAT_GF3_H

#include "ops.h"

namespace packmat {

struct Gf3 {
    static const uint32_t CPW = 64;

    // (z0, z1) = (x0, x1) + (y0, y1)
    static void add(uint64_t & z0,
                    uint64_t & z1,
                    uint64_t   x0,
                    uint64_t   x1,
                    uint64_t   y0,
                    uint64_t   y1)
    {
        const uint64_t u = x0 ^ y0, v = x1 ^ y1;
        z0 = (x1 | u) & ~v;
        z1 = (x0 | v) & ~u;
    }

    // Units [0, units) of d = a + b, a - b, -a; d += a, d -= a; d may be a
    // or b
    static void add_units(uint64_t *       d,
                          const uint64_t * a,
                          const uint64_t * b,
                          size_t           units);
    static void sub_units(uint64_t *       d,
                          const uint64_t * a,
                          const uint64_t * b,
                          size_t           units);
    static void neg_units(uint64_t * d, const uint64_t * a, size_t units);

    // d += s a for s = 1, 2
    static void
    addmul_units(uint64_t * d, const uint64_t * a, size_t units, uint64_t s)
    {
        if (s == 1)
            add_units(d, d, a, units);
        else if (s == 2)
            sub_units(d, d, a, units);
    }
};

// Cells of the unit space of w, from bit position ub
inline uint64_t gf3_get(const uint64_t * w, uint64_t ub)
{
    const uint64_t * u = w + 2 * (ub / 64);
    const unsigned   s = (unsigned)(ub % 64);
    return ((u[0] >> s) & 1) | (((u[1] >> s) & 1) << 1);
}

inline void gf3_put(uint64_t * w, uint64_t ub, uint64_t x)
{
    uint64_t *     u = w + 2 * (ub / 64);
    const unsigned s = (unsigned)(ub % 64);
    const uint64_t bit = (uint64_t)1 << s;
    u[0] = (u[0] & ~bit) | ((x & 1) << s);
    u[1] = (u[1] & ~bit) | ((x >> 1) << s);
}

// Units of a row of `cells` cells that start a unit
inline size_t gf3_units(uint32_t cells)
{
    return cells / 64 + (cells % 64 != 0);
}

// TERNARY[x] for x < 64: the bits of x as digits in base 3, so that cells
// whose planes hold bits x0 and x1 are the digits of TERNARY[x0] + 2
// TERNARY[x1]
const uint16_t TERNARY[64] = {
    0,   1,   3,   4,   9,   10,  12,  13,  27,  28,  30,  31,  36,
    37,  39,  40,  81,  82,  84,  85,  90,  91,  93,  94,  108, 109,
    111, 112, 117, 118, 120, 121, 243, 244, 246, 247, 252, 253, 255,
    256, 270, 271, 273, 274, 279, 280, 282, 283, 324, 325, 327, 328,
    333, 334, 336, 337, 351, 352, 354, 355, 360, 361, 363, 364
};

// The cells [c, c + len) of a row that starts a unit, len <= 6, as digits of
// a number in base 3, cell c the lowest
inline uint32_t gf3_digits(const uint64_t * row, uint32_t c, unsigned len)
{
    const uint64_t * u = row + 2 * (size_t)(c / 64);
    const unsigned   sh = c % 64;
    uint64_t         x0 = u[0] >> sh, x1 = u[1] >> sh;
    if (sh + len > 64) {
        x0 |= u[2] << (64 - sh);
        x1 |= u[3] << (64 - sh);
    }
    const uint64_t m = ((uint64_t)1 << len) - 1;
    return TERNARY[x0 & m] + 2 * (uint32_t)TERNARY[x1 & m];
}

// gf3.cc: product routes for tests and tuning, if nonzero (not
// thread-safe): 1 rows, 2 tiny, 3 grease, where the shape allows it; and
// the greasing plan's rows per table, tables per pass and slice units
extern uint32_t gf3_mul_route_override;
extern uint32_t gf3_grease_override[3];

// gf3.cc: the route an m x k times k x n product takes, in those codes
uint32_t gf3_mul_route_of(uint32_t m, uint32_t k, uint32_t n);

// pkelim.cc: elimination on planes, as pk.h's for PK
EchelonScratch         gf3_echelon_scratch;
Echelon                gf3_echelon;
extern const WholeElim gf3_whole_elim;

}    // namespace packmat

#endif    // PACKMAT_GF3_H
