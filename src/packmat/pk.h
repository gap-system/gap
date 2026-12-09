/****************************************************************************
**
**  This file is part of GAP, a system for computational discrete algebra.
**
**  Copyright of GAP belongs to its developers, whose names are too numerous
**  to list here. Please refer to the COPYRIGHT file for details.
**
**  SPDX-License-Identifier: GPL-2.0-or-later
**
**  Internal to the packed matrix core: PK, residues mod p = 5 or 7 in
**  cells of B = 4 bits, CPW = 16 per word. Pk is the word arithmetic, and
**  PkRows in pk.cc has passes over rows of words that poll.
**
**  Cell j of a word occupies bits [4j, 4j + 4), and its top bit is the
**  guard. Guards are zero and cells hold residues, at most p - 1 < 8. A
**  sum of two cells is below 16, so words add as integers, and the guard
**  of each cell of s + 8 - p is set iff that cell of s is at least p.
*/

#ifndef PACKMAT_PK_H
#define PACKMAT_PK_H

#include "ops.h"

namespace packmat {

struct Pk {
    static const unsigned B = 4;
    static const uint32_t CPW = 16;
    static const uint64_t MASK = 0xf;
    static const uint64_t LOW = 0x1111111111111111ull;
    static const uint64_t GUARD = LOW << (B - 1);

    // p in each cell
    static uint64_t ps(const packmat_field & f)
    {
        return f.n * LOW;
    }

    // Cells of s below 2p, reduced mod p
    static uint64_t reduce(uint64_t s, uint64_t P)
    {
        const uint64_t g = (s + (GUARD - P)) & GUARD;
        return s - ((g - (g >> (B - 1))) & P);
    }

    // The guard of each nonzero cell of x, whose cells are below 8
    static uint64_t nonzero_guards(uint64_t x)
    {
        return (x + (GUARD - LOW)) & GUARD;
    }

    static uint64_t add(const packmat_field & f, uint64_t x, uint64_t y)
    {
        return reduce(x + y, ps(f));
    }

    // x + p - y in each cell, at most 2p - 1
    static uint64_t sub(const packmat_field & f, uint64_t x, uint64_t y)
    {
        const uint64_t P = ps(f);
        return reduce(x + (P - y), P);
    }

    static uint64_t neg(const packmat_field & f, uint64_t x)
    {
        const uint64_t g = nonzero_guards(x);
        return (ps(f) - x) & (g - (g >> (B - 1)));
    }

    /************************************************************************
    **
    **  Multiples. 0, 1 and p - 1 are special. Otherwise t = min(s, p - s)
    **  is 2 or 3: double, add x for t = 3, and negate if t = p - s.
    */

    enum How { ZERO, ONE, MINUS_ONE, DOUBLING };

    struct Scalar {
        How      how;
        bool     minus;    // DOUBLING: multiply by p - t
        unsigned t;        // DOUBLING: min(s, p - s)
    };

    static Scalar scalar(const packmat_field & f, uint64_t s)
    {
        PACKMAT_ASSERT((f.n == 5 || f.n == 7) && s < f.n);
        Scalar c;
        c.minus = 2 * s > f.n;
        c.t = (unsigned)(c.minus ? f.n - s : s);
        c.how = s == 0         ? ZERO
                : s == 1       ? ONE
                : s == f.n - 1 ? MINUS_ONE
                               : DOUBLING;
        return c;
    }

    // x times t = 2 or 3
    static uint64_t times(uint64_t x, unsigned t, uint64_t P)
    {
        const uint64_t r = reduce(x << 1, P);
        return t == 2 ? r : reduce(r + x, P);
    }

    static uint64_t mul(const packmat_field & f, uint64_t x, const Scalar & c)
    {
        switch (c.how) {
        case ZERO:
            return 0;
        case ONE:
            return x;
        case MINUS_ONE:
            return neg(f, x);
        default: {
            const uint64_t r = times(x, c.t, ps(f));
            return c.minus ? neg(f, r) : r;
        }
        }
    }

    // y + s x
    static uint64_t
    addmul(const packmat_field & f, uint64_t y, uint64_t x, const Scalar & c)
    {
        switch (c.how) {
        case ZERO:
            return y;
        case ONE:
            return add(f, y, x);
        case MINUS_ONE:
            return sub(f, y, x);
        default: {
            const uint64_t r = times(x, c.t, ps(f));
            return c.minus ? sub(f, y, r) : add(f, y, r);
        }
        }
    }

    static int inverse(const packmat_field & f, uint64_t x, uint64_t * inv)
    {
        return mod_inv(f, x, inv);
    }
};

/****************************************************************************
**
**  Passes over a row of `cells` cells in words of PK, which start at word
**  0; unused cells are zero. Each ticks p after every POLL_WORK words and
**  after the last ones, and stops after a tick that asks it to, returning
**  PACKMAT_INTERRUPTED; then the words it did not reach are unchanged. In
**  the arithmetic, d may be a or b.
*/

struct PkRows {
    typedef Pk            K;
    typedef K::Scalar     Scalar;
    static const uint32_t CPW = K::CPW;

    static int add(const packmat_field & f,
                   uint64_t *            d,
                   const uint64_t *      a,
                   const uint64_t *      b,
                   uint32_t              cells,
                   Poll &                p);
    static int sub(const packmat_field & f,
                   uint64_t *            d,
                   const uint64_t *      a,
                   const uint64_t *      b,
                   uint32_t              cells,
                   Poll &                p);
    static int neg(const packmat_field & f,
                   uint64_t *            d,
                   const uint64_t *      a,
                   uint32_t              cells,
                   Poll &                p);

    // d = s a
    static int mul(const packmat_field & f,
                   uint64_t *            d,
                   const uint64_t *      a,
                   uint32_t              cells,
                   const Scalar &        c,
                   Poll &                p);

    // d += s a
    static int addmul(const packmat_field & f,
                      uint64_t *            d,
                      const uint64_t *      a,
                      uint32_t              cells,
                      const Scalar &        c,
                      Poll &                p);

    // *pos = the first nonzero cell, or cells; unchanged after a stop
    static int first_nonzero(const uint64_t * a,
                             uint32_t         cells,
                             uint32_t *       pos,
                             Poll &           p);

    // *n = the number of nonzero cells; unchanged after a stop
    static int
    weight(const uint64_t * a, uint32_t cells, uint64_t * n, Poll & p);

    // Cells to and from M8 words: cell j in bits [8 (j mod 8), 8 (j mod
    // 8) + 8) of word j / 8; the unused cells of the last word are zero.
    // pack_m8 takes residues mod p. Ticks count the PK words.
    static int
    unpack_m8(uint64_t * d, const uint64_t * a, uint32_t cells, Poll & p);
    static int
    pack_m8(uint64_t * d, const uint64_t * a, uint32_t cells, Poll & p);
};

// Words of a row of `cells` cells
inline size_t pk_words(uint32_t cpw, uint32_t cells)
{
    return cells / cpw + (cells % cpw != 0);
}

}    // namespace packmat

#endif    // PACKMAT_PK_H
