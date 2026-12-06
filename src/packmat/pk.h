/****************************************************************************
**
**  This file is part of GAP, a system for computational discrete algebra.
**
**  Copyright of GAP belongs to its developers, whose names are too numerous
**  to list here. Please refer to the COPYRIGHT file for details.
**
**  SPDX-License-Identifier: GPL-2.0-or-later
**
**  Internal to the packed matrix core: the word arithmetic of PK, residues
**  mod an odd prime p < 128 in cells of B = 1 + bitlength(p - 1) bits, CPW
**  = floor(64 / B) per word. No kind uses it yet: Pk<B> has the interface
**  that ops.h expects of a kind, reading p from f.n, and PkRows<B> in pk.cc
**  has passes over rows of words that poll.
**
**  Cell j of a word occupies bits [j B, (j + 1) B), its top bit is the
**  guard, and the 64 mod B bits above the last cell are spare. Guards and
**  spare bits are zero and cells hold residues, at most p - 1 < 2^(B - 1).
**  A sum of two cells is below 2^B, so words add as integers, and the
**  guard of each cell of s + 2^(B - 1) - p is set iff that cell of s is at
**  least p.
*/

#ifndef PACKMAT_PK_H
#define PACKMAT_PK_H

#include "ops.h"

namespace packmat {

// Bits per cell for the odd prime p < 128
inline unsigned pk_bits(uint64_t p)
{
    PACKMAT_ASSERT(p > 2 && p < 128 && p % 2 == 1);
    return 65 - clz64(p - 1);
}

// Bit 0 of each of `fields` fields of b bits
constexpr uint64_t pk_low(unsigned b, unsigned fields)
{
    return fields == 0 ? 0 : (pk_low(b, fields - 1) << b) | 1;
}

template <unsigned BITS>
struct Pk {
    static const unsigned B = BITS;
    static const uint32_t CPW = 64 / B;
    static const uint64_t MASK = ((uint64_t)1 << B) - 1;
    static const uint64_t LOW = pk_low(B, CPW);
    static const uint64_t GUARD = LOW << (B - 1);
    static const uint64_t CELLS = LOW * MASK;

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

    // The guard of each nonzero cell of x, whose cells are below 2^(B - 1)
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
    **  Multiples. 0, 1 and p - 1 are special. Otherwise the smaller t of s
    **  and p - s multiplies by doubling and adding, or s by Shoup's method
    **  in fields of 2B bits; see scalar() for the choice.
    */

    enum How { ZERO, ONE, MINUS_ONE, DOUBLING, SHOUP };

    struct Scalar {
        How      how;
        bool     minus;    // DOUBLING: multiply by p - t
        uint64_t t;        // DOUBLING: min(s, p - s)
        uint64_t s, sp;    // SHOUP: s and floor(s 2^B / p)
    };

    static Scalar scalar(const packmat_field & f, uint64_t s, How how)
    {
        PACKMAT_ASSERT(s < f.n);
        Scalar c;
        c.minus = 2 * s > f.n;
        c.t = c.minus ? f.n - s : s;
        c.s = s;
        c.sp = (s << B) / f.n;
        c.how = s == 0 ? ZERO : s == 1 ? ONE : s == f.n - 1 ? MINUS_ONE : how;
        return c;
    }

    // Reductions of doubling by t >= 1: one per bit below the top one, and
    // one per further set bit
    static unsigned reductions(uint64_t t)
    {
        return 62 - clz64(t) + popcount64(t);
    }

    // Doubling if it takes at most 3 reductions, else Shoup's method
    static Scalar scalar(const packmat_field & f, uint64_t s)
    {
        const uint64_t t = 2 * s > f.n ? f.n - s : s;
        return scalar(f, s, t && reductions(t) <= 3 ? DOUBLING : SHOUP);
    }

    // x times t, by the bits of t from the top
    static uint64_t doubling(uint64_t x, uint64_t t, uint64_t P)
    {
        PACKMAT_ASSERT(t > 0);
        uint64_t       r = x;
        const unsigned top = 63 - clz64(t);
        for (unsigned i = top; i-- > 0;) {
            r = reduce(r << 1, P);
            if ((t >> i) & 1)
                r = reduce(r + x, P);
        }
        return r;
    }

    // Fields of 2B bits for the cells of Shoup's method: the even cells, and
    // the odd ones shifted down by B. If CPW is odd, the field of the last
    // cell may pass bit 63; then TOP_SHIFT is its shift, else 0.
    static const uint32_t EVEN_FIELDS = 64 / (2 * B);
    static const uint64_t EVEN = pk_low(2 * B, EVEN_FIELDS) * MASK;
    static const uint64_t ODD = pk_low(2 * B, CPW / 2) * MASK;
    static const unsigned TOP_SHIFT =
        EVEN_FIELDS < (CPW + 1) / 2 ? (CPW - 1) * B : 0;

    // x s - q p in each field of v, where q = floor(x s' / 2^B) is floor(x
    // s / p) or one less: below 2p
    static uint64_t shoup_fields(uint64_t v, const Scalar & c, uint64_t p)
    {
        const uint64_t q = ((v * c.sp) >> B) & EVEN;
        return v * c.s - q * p;
    }

    static uint64_t
    shoup(const packmat_field & f, uint64_t x, const Scalar & c)
    {
        uint64_t r = shoup_fields(x & EVEN, c, f.n) |
                     shoup_fields((x >> B) & ODD, c, f.n) << B;
        if (TOP_SHIFT)
            r |= shoup_fields(x >> TOP_SHIFT, c, f.n) << TOP_SHIFT;
        return reduce(r, ps(f));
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
        case DOUBLING: {
            const uint64_t r = doubling(x, c.t, ps(f));
            return c.minus ? neg(f, r) : r;
        }
        default:
            return shoup(f, x, c);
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
        case DOUBLING: {
            const uint64_t r = doubling(x, c.t, ps(f));
            return c.minus ? sub(f, y, r) : add(f, y, r);
        }
        default:
            return add(f, y, shoup(f, x, c));
        }
    }

    static int inverse(const packmat_field & f, uint64_t x, uint64_t * inv)
    {
        return mod_inv(f, x, inv);
    }
};

template <unsigned BITS>
const unsigned Pk<BITS>::B;
template <unsigned BITS>
const uint32_t Pk<BITS>::CPW;
template <unsigned BITS>
const uint64_t Pk<BITS>::MASK;
template <unsigned BITS>
const uint64_t Pk<BITS>::LOW;
template <unsigned BITS>
const uint64_t Pk<BITS>::GUARD;
template <unsigned BITS>
const uint64_t Pk<BITS>::CELLS;
template <unsigned BITS>
const uint32_t Pk<BITS>::EVEN_FIELDS;
template <unsigned BITS>
const uint64_t Pk<BITS>::EVEN;
template <unsigned BITS>
const uint64_t Pk<BITS>::ODD;
template <unsigned BITS>
const unsigned Pk<BITS>::TOP_SHIFT;

/****************************************************************************
**
**  Passes over a row of `cells` cells in words of PK, which start at word
**  0; unused cells are zero. Each ticks p after every POLL_WORK words and
**  after the last ones, and stops after a tick that asks it to, returning
**  PACKMAT_INTERRUPTED; then the words it did not reach are unchanged. In
**  the arithmetic, d may be a or b.
*/

template <unsigned BITS>
struct PkRows {
    typedef Pk<BITS>           K;
    typedef typename K::Scalar Scalar;
    static const uint32_t      CPW = K::CPW;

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

    // *pos = the first nonzero cell, or cells
    static int first_nonzero(const uint64_t * a,
                             uint32_t         cells,
                             uint32_t *       pos,
                             Poll &           p);

    // *n = the number of nonzero cells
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

template <unsigned BITS>
const uint32_t PkRows<BITS>::CPW;

// Words of a row of `cells` cells
inline size_t pk_words(uint32_t cpw, uint32_t cells)
{
    return cells / cpw + (cells % cpw != 0);
}

}    // namespace packmat

#endif    // PACKMAT_PK_H
