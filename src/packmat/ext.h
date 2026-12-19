/****************************************************************************
**
**  This file is part of GAP, a system for computational discrete algebra.
**
**  Copyright of GAP belongs to its developers, whose names are too numerous
**  to list here. Please refer to the COPYRIGHT file for details.
**
**  SPDX-License-Identifier: GPL-2.0-or-later
**
**  Internal to the packed matrix core: the kind EXT, GF(q) for q = p^e <=
**  2^16, e >= 2, as e planes of the kind of GF(p) (packmat.h). A cell is
**  exchanged as its index c = sum c_k p^k, c_k the coefficient of x^k.
**
**  The context is the header, the rank table (x^l has rank l + 1), then
**  ExtInfo, then log[q] and exp[q]: index c = x^log[c] for c > 0, exp[l]
**  the index of x^l for l < q - 1, exp[q - 1] = 1; for GF(2^e), e <= 8,
**  then rows[q] (ext_rows).
*/

#ifndef PACKMAT_EXT_H
#define PACKMAT_EXT_H

#include "ops.h"

namespace packmat {

// Largest degree: 2^16
static const uint32_t EXT_MAX_DEGREE = 16;

struct ExtInfo {
    packmat_field plane;    // GF(p) in the kind of the planes, unranked
    uint32_t      p, e, q;
    // ceil(2^32 / p): c / p is c * mu >> 32 for c < 2^32 / p, as the error
    // mu * p - 2^32 is below p; digits() needs c < 2^16
    uint32_t      mu;
    uint8_t       conway[EXT_MAX_DEGREE];    // X^e + sum conway[k] X^k
};

// Bytes of a table of q uint16_t, in whole words
inline size_t ext_table_bytes(uint64_t q)
{
    return ((size_t)q * sizeof(uint16_t) + 7) & ~(size_t)7;
}

inline const ExtInfo & ext_info(const packmat_field * f)
{
    PACKMAT_ASSERT(f->kind == PACKMAT_EXT && f->ranked);
    return *reinterpret_cast<const ExtInfo *>(
        reinterpret_cast<const char *>(f + 1) + ext_table_bytes(f->n));
}

inline const packmat_field * ext_plane(const packmat_field * f)
{
    return &ext_info(f).plane;
}

inline const uint16_t * ext_log(const packmat_field * f)
{
    return reinterpret_cast<const uint16_t *>(&ext_info(f) + 1);
}

inline const uint16_t * ext_exp(const packmat_field * f)
{
    return ext_log(f) + ext_table_bytes(f->n) / sizeof(uint16_t);
}

// GF(2^e), e <= 8, also keeps rows[s], the rows of M_s (row k in byte k,
// bit j the coefficient of x^k in s x^j), for its planes' multipliers
inline bool ext_has_rows(uint64_t q)
{
    return q <= 256 && (q & (q - 1)) == 0;
}

inline const uint64_t * ext_rows(const packmat_field * f)
{
    PACKMAT_ASSERT(ext_has_rows(f->n));
    return reinterpret_cast<const uint64_t *>(
        ext_exp(f) + ext_table_bytes(f->n) / sizeof(uint16_t));
}

// packmat_field.short_ops of GF(p^e), the index in PACKMAT_SHORT_OPS
// (ext.cc): GF2 planes with e <= 8, GF3 with e <= 4, PK with e <= 3; 0 for
// the others
inline uint32_t ext_short_ops(uint32_t p, uint32_t e)
{
    switch (p) {
    case 2:
        return e <= 8 ? e - 1 : 0;
    case 3:
        return e <= 4 ? 6 + e : 0;
    case 5:
        return e <= 3 ? 9 + e : 0;
    case 7:
        return e <= 3 ? 11 + e : 0;
    default:
        return 0;
    }
}

/****************************************************************************
**
**  Field arithmetic on indices
*/

struct ExtArith {
    const uint16_t * log;
    const uint16_t * exp;
    uint32_t         p, e, q1, mu;

    explicit ExtArith(const packmat_field * f)
        : log(ext_log(f)), exp(ext_exp(f)), p(ext_info(f).p),
          e(ext_info(f).e), q1((uint32_t)f->n - 1), mu(ext_info(f).mu)
    {
    }

    uint64_t mul(uint64_t a, uint64_t b) const
    {
        if (a == 0 || b == 0)
            return 0;
        uint32_t l = (uint32_t)log[a] + log[b];
        return exp[l >= q1 ? l - q1 : l];
    }

    // a != 0
    uint64_t inv(uint64_t a) const
    {
        PACKMAT_ASSERT(a != 0);
        return exp[log[a] ? q1 - log[a] : 0];
    }

    // x^l * a, l < q - 1
    uint64_t mul_pow(uint64_t a, uint32_t l) const
    {
        PACKMAT_ASSERT(l < q1);
        if (a == 0)
            return 0;
        const uint32_t k = log[a] + l;
        return exp[k >= q1 ? k - q1 : k];
    }

    // Coefficients of c, c_k for k < e; c < 2^16, so without division
    void digits(uint64_t c, uint32_t * d) const
    {
        for (uint32_t k = 0; k < e; k++) {
            const uint64_t t = (c * mu) >> 32;
            d[k] = (uint32_t)(c - t * p);
            c = t;
        }
    }

    uint64_t index(const uint32_t * d) const
    {
        uint64_t c = 0;
        for (uint32_t k = e; k-- > 0;)
            c = c * p + d[k];
        return c;
    }

    // a + b and -a, coefficient by coefficient
    uint64_t add(uint64_t a, uint64_t b) const
    {
        if (p == 2)
            return a ^ b;
        uint32_t da[EXT_MAX_DEGREE], db[EXT_MAX_DEGREE];
        digits(a, da);
        digits(b, db);
        for (uint32_t k = 0; k < e; k++)
            da[k] = (da[k] + db[k]) % p;
        return index(da);
    }

    uint64_t neg(uint64_t a) const
    {
        if (p == 2)
            return a;
        uint32_t d[EXT_MAX_DEGREE];
        digits(a, d);
        for (uint32_t k = 0; k < e; k++)
            d[k] = d[k] ? p - d[k] : 0;
        return index(d);
    }
};

// The scalars of echelon.cc's elimination over EXT
struct ExtScalars {
    static uint64_t inv(const packmat_field & f, uint64_t a)
    {
        return ExtArith(&f).inv(a);
    }
    static uint64_t mul(const packmat_field & f, uint64_t a, uint64_t b)
    {
        return ExtArith(&f).mul(a, b);
    }
    static uint64_t neg(const packmat_field & f, uint64_t a)
    {
        return ExtArith(&f).neg(a);
    }
};

// echelon.cc: elimination row by row with ExtScalars
Echelon ext_row_echelon;
Invert  ext_row_invert;

// ext.cc: by blocks of pivots from 32 rows and columns (80 for e > 4) of
// whole units, else ext_row_echelon
EchelonScratch ext_echelon_scratch;
Echelon        ext_echelon;

// For tests and tuning only (not thread-safe): [0] the most pivots per
// block of ext_echelon and ext_invert if nonzero (at most 128), which then
// take the blocks for matrices of any size; [1] if nonzero, the products of
// the blocks get the scratch of one row, so that they go by halves and by
// rows
extern uint32_t ext_block_override[2];

// For tests: the plan of ext_echelon's blocks on nrows x ncols (of
// ext_invert's if inverse), ncols > cpw / 2: pivots per block, rows per
// pass, columns per chunk
void ext_block_plan(const packmat_field * f,
                    uint32_t              nrows,
                    uint32_t              ncols,
                    bool                  inverse,
                    uint32_t *            B,
                    uint32_t *            rc,
                    uint32_t *            cc);

// fn(c, d) for the chunks [c, d) of at most cc > 0 columns of [lo, n), in
// order, until it returns a status other than PACKMAT_OK; that status.
// Without c += cc, which wraps for n near 2^32.
template <class Fn>
int ext_chunks(uint32_t lo, uint32_t n, uint32_t cc, Fn fn)
{
    int st = PACKMAT_OK;
    for (uint32_t c = lo; c < n && st == PACKMAT_OK;) {
        const uint32_t d = n - c < cc ? n : c + cc;
        st = fn(c, d);
        c = d;
    }
    return st;
}

// The column swaps that undo the row swaps perm[k] != k of an inverse by
// blocks, in reverse order; scratch for a plane of m. For ext_invert, and
// tests.
int ext_unswap_columns(packmat_mat      m,
                       const uint32_t * perm,
                       void *           scratch,
                       Poll &           pl);

// ext.cc: on cells up to 32 rows, else as ext_echelon by blocks or
// ext_row_invert
InvertScratch ext_invert_scratch;
Invert        ext_invert;

}    // namespace packmat

#endif    // PACKMAT_EXT_H
