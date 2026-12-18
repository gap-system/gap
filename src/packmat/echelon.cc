/****************************************************************************
**
**  This file is part of GAP, a system for computational discrete algebra.
**
**  Copyright of GAP belongs to its developers, whose names are too numerous
**  to list here. Please refer to the COPYRIGHT file for details.
**
**  SPDX-License-Identifier: GPL-2.0-or-later
**
**  Gaussian elimination over fields: the functions of packmat.h, which
**  call the elimination entries of the kind's Ops table, and the generic
**  entries, row by row on the row kernels of ops.h, for GF(p) and for
**  EXT.
*/

#include "ext.h"

using namespace packmat;

// Words that row operations on cells [from, ncols) of a row touch
static uint64_t
row_words(const packmat_field & f, uint32_t from, uint32_t ncols)
{
    return 1 + (uint64_t)(ncols - from) * f.bits / 64;
}

namespace {

// Scalars of GF(p): S::inv, S::mul and S::neg of the elimination below
struct PrimeScalars {
    static uint64_t inv(const packmat_field & f, uint64_t x)
    {
        uint64_t  inv = 0;
        const int unit = mod_inv(f, x, &inv);
        PACKMAT_ASSERT(unit == PACKMAT_OK);
        (void)unit;
        return inv;
    }
    static uint64_t mul(const packmat_field & f, uint64_t a, uint64_t b)
    {
        return mod_mul(f, a, b);
    }
    static uint64_t neg(const packmat_field & f, uint64_t a)
    {
        return mod_neg(f, a);
    }
};

}    // namespace

size_t
packmat::generic_echelon_scratch(const packmat_field *, uint32_t, uint32_t)
{
    return 0;
}

template <class S>
static int row_echelon(packmat_mat   m,
                       packmat_mat * t,
                       unsigned      flags,
                       uint32_t *    pivots,
                       uint32_t *    rank,
                       uint64_t *    det,
                       packmat_poll  poll,
                       void *        data)
{
    const packmat_field & f = *m.f;
    PACKMAT_ASSERT(f.prime);
    PACKMAT_ASSERT(!t ||
                   (t->f == m.f && t->nrows == m.nrows && disjoint(*t, m)));
    PACKMAT_ASSERT(!det || m.nrows == m.ncols);

    const Ops &    op = ops(m.f);
    const bool     reduced = flags & PACKMAT_ECHELON_REDUCED;
    const uint32_t nr = m.nrows, nc = m.ncols;
    const uint32_t tc = t ? t->ncols : 0;
    const uint64_t twords = t ? row_words(f, 0, tc) : 0;
    Poll           p(poll, data);

    uint32_t r = 0;          // rank so far
    uint64_t d = 1;          // product of the pivots
    bool     odd = false;    // odd number of swaps
    for (uint32_t c = 0; c < nc && r < nr; c++) {
        uint32_t i = r;
        while (i < nr && packmat_mat_get(m, i, c) == 0)
            i++;
        if (p.tick(1 + nr - r))
            return PACKMAT_INTERRUPTED;
        if (i == nr) {
            if (flags & ECHELON_STOP_SINGULAR)
                return PACKMAT_SINGULAR;
            continue;
        }

        if (i != r) {
            op.swap_rows(m, i, r);
            if (t)
                op.swap_rows(*t, i, r);
            odd = !odd;
        }

        // norm the pivot row; its cells left of c are zero
        const uint64_t x = packmat_mat_get(m, r, c);
        const uint64_t inv = S::inv(f, x);
        d = S::mul(f, d, x);
        op.scale_row(m, r, inv, c, nc);
        if (t)
            op.scale_row(*t, r, inv, 0, tc);

        // clear column c in the other rows; the pivot row is zero left of
        // c, so earlier pivots stay
        const uint64_t mwords = row_words(f, c, nc);
        for (uint32_t k = reduced ? 0 : r + 1; k < nr; k++) {
            if (k == r)
                continue;
            const uint64_t y = packmat_mat_get(m, k, c);
            if (y == 0)
                continue;
            const uint64_t s = S::neg(f, y);
            op.addmul_row(m, k, m, r, s, c, nc);
            if (t)
                op.addmul_row(*t, k, *t, r, s, 0, tc);
            if (p.tick(mwords + twords))
                return PACKMAT_INTERRUPTED;
        }

        if (pivots)
            pivots[r] = c;
        r++;
    }

    if (rank)
        *rank = r;
    if (det)
        *det = r < nr ? 0 : odd ? S::neg(f, d) : d;
    return PACKMAT_OK;
}

int packmat::generic_echelon(packmat_mat   m,
                             packmat_mat * t,
                             unsigned      flags,
                             uint32_t *    pivots,
                             uint32_t *    rank,
                             uint64_t *    det,
                             void *,
                             packmat_poll poll,
                             void *       data)
{
    return row_echelon<PrimeScalars>(m, t, flags, pivots, rank, det, poll,
                                     data);
}

int packmat::ext_row_echelon(packmat_mat   m,
                             packmat_mat * t,
                             unsigned      flags,
                             uint32_t *    pivots,
                             uint32_t *    rank,
                             uint64_t *    det,
                             void *,
                             packmat_poll poll,
                             void *       data)
{
    return row_echelon<ExtScalars>(m, t, flags, pivots, rank, det, poll,
                                   data);
}

size_t packmat::generic_invert_scratch(const packmat_field *, uint32_t)
{
    return 0;
}

// Gauss-Jordan inversion of the square m in place. Step k turns column k
// into a unit vector and stores column k of the inverse there instead,
// which needs no second matrix; the row swaps of the steps, in perm,
// become column swaps at the end, in reverse order.
template <class S>
static int
row_invert(packmat_mat m, uint32_t * perm, packmat_poll poll, void * data)
{
    const packmat_field & f = *m.f;
    PACKMAT_ASSERT(f.prime);
    PACKMAT_ASSERT(m.nrows == m.ncols);

    const Ops &    op = ops(m.f);
    const uint32_t n = m.nrows;
    const uint64_t words = row_words(f, 0, n);
    Poll           p(poll, data);
    for (uint32_t k = 0; k < n; k++) {
        uint32_t i = k;
        while (i < n && packmat_mat_get(m, i, k) == 0)
            i++;
        if (p.tick(1 + n - k))
            return PACKMAT_INTERRUPTED;
        if (i == n)
            return PACKMAT_SINGULAR;
        perm[k] = i;
        op.swap_rows(m, i, k);

        const uint64_t inv = S::inv(f, packmat_mat_get(m, k, k));
        packmat_mat_set(m, k, k, 1);
        op.scale_row(m, k, inv, 0, n);
        for (uint32_t r = 0; r < n; r++) {
            const uint64_t y = r == k ? 0 : packmat_mat_get(m, r, k);
            if (y == 0)
                continue;
            packmat_mat_set(m, r, k, 0);
            op.addmul_row(m, r, m, k, S::neg(f, y), 0, n);
            if (p.tick(words))
                return PACKMAT_INTERRUPTED;
        }
    }
    // a swap moves a cell of each plane in every row
    for (uint32_t k = n; k-- > 0;) {
        if (perm[k] == k)
            continue;
        op.swap_cols(m, k, perm[k]);
        if (p.tick((uint64_t)n * f.degree))
            return PACKMAT_INTERRUPTED;
    }
    return PACKMAT_OK;
}

int packmat::generic_invert(
    packmat_mat m, uint32_t * perm, void *, packmat_poll poll, void * data)
{
    return row_invert<PrimeScalars>(m, perm, poll, data);
}

int packmat::ext_row_invert(
    packmat_mat m, uint32_t * perm, void *, packmat_poll poll, void * data)
{
    return row_invert<ExtScalars>(m, perm, poll, data);
}

static size_t
matrix_bytes(const packmat_field * f, uint32_t nrows, uint32_t ncols)
{
    return (size_t)field_words(f, nrows, ncols) * sizeof(uint64_t);
}

// A copy of a at the start of scratch, which has matrix_bytes of a; false
// if the caller must stop
static bool copy_to_scratch(packmat_mat   a,
                            void *        scratch,
                            packmat_mat & s,
                            packmat_poll  poll,
                            void *        data)
{
    s = packmat_mat_view(a.f, static_cast<uint64_t *>(scratch), a.nrows,
                         a.ncols);
    PACKMAT_ASSERT(disjoint(s, a));
    Poll p(poll, data);
    return !copy_polled(s.w, a.w, num_words(a), p);
}

// The scratch after the first `bytes` bytes, a multiple of 8
static void * after(void * scratch, size_t bytes)
{
    return static_cast<char *>(scratch) + bytes;
}

// Bytes of the permutation of packmat_inverse, rounded up to words
static size_t perm_bytes(uint32_t n)
{
    return ((size_t)n * sizeof(uint32_t) + 7) & ~(size_t)7;
}

extern "C" {

size_t packmat_echelon_scratch(const packmat_field * f,
                               uint32_t              nrows,
                               uint32_t              ncols)
{
    return ops(f).echelon_scratch(f, nrows, ncols);
}

int packmat_echelon(packmat_mat   m,
                    packmat_mat * t,
                    unsigned      flags,
                    uint32_t *    pivots,
                    uint32_t *    rank,
                    uint64_t *    det,
                    void *        scratch,
                    packmat_poll  poll,
                    void *        data)
{
    PACKMAT_ASSERT((flags & ~(unsigned)PACKMAT_ECHELON_REDUCED) == 0);
    return ops(m.f).echelon(m, t, flags, pivots, rank, det, scratch, poll,
                            data);
}

// Rank and determinant eliminate in the working copy of a, the inverse
// in dst; or the kind's own
size_t
packmat_rank_scratch(const packmat_field * f, uint32_t nrows, uint32_t ncols)
{
    const Ops & op = ops(f);
    if (op.whole)
        return op.whole->rank_scratch(f, nrows, ncols);
    return matrix_bytes(f, nrows, ncols) +
           op.echelon_scratch(f, nrows, ncols);
}

int packmat_rank(packmat_mat  a,
                 uint32_t *   rank,
                 void *       scratch,
                 packmat_poll poll,
                 void *       data)
{
    const Ops & op = ops(a.f);
    if (op.whole)
        return op.whole->rank(a, rank, scratch, poll, data);
    const size_t bytes = matrix_bytes(a.f, a.nrows, a.ncols);
    packmat_mat  s;
    if (!copy_to_scratch(a, scratch, s, poll, data))
        return PACKMAT_INTERRUPTED;
    return op.echelon(s, 0, ECHELON_STOP_ANYWHERE, 0, rank, 0,
                      after(scratch, bytes), poll, data);
}

size_t packmat_determinant_scratch(const packmat_field * f, uint32_t n)
{
    const Ops & op = ops(f);
    if (op.whole)
        return op.whole->determinant_scratch(f, n);
    return matrix_bytes(f, n, n) + op.echelon_scratch(f, n, n);
}

int packmat_determinant(packmat_mat  a,
                        uint64_t *   det,
                        void *       scratch,
                        packmat_poll poll,
                        void *       data)
{
    PACKMAT_ASSERT(a.nrows == a.ncols);
    const Ops & op = ops(a.f);
    if (op.whole)
        return op.whole->determinant(a, det, scratch, poll, data);
    const size_t bytes = matrix_bytes(a.f, a.nrows, a.ncols);
    packmat_mat  s;
    if (!copy_to_scratch(a, scratch, s, poll, data))
        return PACKMAT_INTERRUPTED;
    const int res =
        op.echelon(s, 0, ECHELON_STOP_SINGULAR | ECHELON_STOP_ANYWHERE, 0, 0,
                   det, after(scratch, bytes), poll, data);
    if (res != PACKMAT_SINGULAR)
        return res;
    *det = 0;
    return PACKMAT_OK;
}

size_t packmat_inverse_scratch(const packmat_field * f, uint32_t n)
{
    const Ops & op = ops(f);
    if (op.whole)
        return op.whole->inverse_scratch(f, n);
    return perm_bytes(n) + op.invert_scratch(f, n);
}

int packmat_inverse(packmat_mat  dst,
                    packmat_mat  a,
                    void *       scratch,
                    packmat_poll poll,
                    void *       data)
{
    PACKMAT_ASSERT(a.nrows == a.ncols && same_shape(dst, a));
    PACKMAT_ASSERT(disjoint(dst, a));
    const Ops & op = ops(a.f);
    if (op.whole)
        return op.whole->inverse(dst, a, scratch, poll, data);
    Poll p(poll, data);
    if (copy_polled(dst.w, a.w, num_words(a), p))
        return PACKMAT_INTERRUPTED;
    return op.invert(dst, static_cast<uint32_t *>(scratch),
                     after(scratch, perm_bytes(a.nrows)), poll, data);
}

}    // extern "C"
