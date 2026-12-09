/****************************************************************************
**
**  This file is part of GAP, a system for computational discrete algebra.
**
**  Copyright of GAP belongs to its developers, whose names are too numerous
**  to list here. Please refer to the COPYRIGHT file for details.
**
**  SPDX-License-Identifier: GPL-2.0-or-later
**
**  Gaussian elimination over prime n: the functions of packmat.h, which
**  call the elimination entries of the kind's Ops table, and the generic
**  entries, row by row on the row kernels of ops.h.
*/

#include "ops.h"

using namespace packmat;

// Words that row operations on cells [from, ncols) of a row touch
static uint64_t
row_words(const packmat_field & f, uint32_t from, uint32_t ncols)
{
    return 1 + (uint64_t)(ncols - from) * f.bits / 64;
}

size_t
packmat::generic_echelon_scratch(const packmat_field *, uint32_t, uint32_t)
{
    return 0;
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
        uint64_t       inv = 0;
        const int      unit = mod_inv(f, x, &inv);
        PACKMAT_ASSERT(unit == PACKMAT_OK);
        (void)unit;
        d = mod_mul(f, d, x);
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
            const uint64_t s = mod_neg(f, y);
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
        *det = r < nr ? 0 : odd ? mod_neg(f, d) : d;
    return PACKMAT_OK;
}

size_t packmat::generic_invert_scratch(const packmat_field *, uint32_t)
{
    return 0;
}

// Gauss-Jordan inversion of the square m in place. Step k turns column k
// into a unit vector and stores column k of the inverse there instead,
// which needs no second matrix; the row swaps of the steps, in perm,
// become column swaps at the end, in reverse order.
int packmat::generic_invert(
    packmat_mat m, uint32_t * perm, void *, packmat_poll poll, void * data)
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

        uint64_t  inv = 0;
        const int unit = mod_inv(f, packmat_mat_get(m, k, k), &inv);
        PACKMAT_ASSERT(unit == PACKMAT_OK);
        (void)unit;
        packmat_mat_set(m, k, k, 1);
        op.scale_row(m, k, inv, 0, n);
        for (uint32_t r = 0; r < n; r++) {
            const uint64_t y = r == k ? 0 : packmat_mat_get(m, r, k);
            if (y == 0)
                continue;
            packmat_mat_set(m, r, k, 0);
            op.addmul_row(m, r, m, k, mod_neg(f, y), 0, n);
            if (p.tick(words))
                return PACKMAT_INTERRUPTED;
        }
    }
    for (uint32_t k = n; k-- > 0;)
        op.swap_cols(m, k, perm[k]);
    return PACKMAT_OK;
}

static size_t
matrix_bytes(const packmat_field * f, uint32_t nrows, uint32_t ncols)
{
    return (size_t)layout_words(f->cpw, nrows, ncols) * sizeof(uint64_t);
}

// The context of the working copy of rank, determinant and inverse of an
// nrows x ncols matrix over f: f, or the one the kind writes to *w
static const packmat_field * work_field(const packmat_field * f,
                                        uint32_t              nrows,
                                        uint32_t              ncols,
                                        packmat_field *       w)
{
    const Ops & op = ops(f);
    return op.work_field && op.work_field(f, nrows, ncols, w) ? w : f;
}

// The working copy of a in context wf at the start of scratch, which has
// matrix_bytes of it
static packmat_mat
work_copy(packmat_mat a, const packmat_field * wf, void * scratch)
{
    const packmat_mat s = packmat_mat_view(
        wf, static_cast<uint64_t *>(scratch), a.nrows, a.ncols);
    PACKMAT_ASSERT(disjoint(s, a));
    if (wf == a.f)
        packmat_copy(s, a);
    else
        ops(a.f).to_work(s, a);
    return s;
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
// in dst, or in the working copy if it is of another kind
size_t
packmat_rank_scratch(const packmat_field * f, uint32_t nrows, uint32_t ncols)
{
    packmat_field               w;
    const packmat_field * const wf = work_field(f, nrows, ncols, &w);
    return matrix_bytes(wf, nrows, ncols) +
           ops(wf).echelon_scratch(wf, nrows, ncols);
}

int packmat_rank(packmat_mat  a,
                 uint32_t *   rank,
                 void *       scratch,
                 packmat_poll poll,
                 void *       data)
{
    packmat_field               w;
    const packmat_field * const wf = work_field(a.f, a.nrows, a.ncols, &w);
    const size_t                bytes = matrix_bytes(wf, a.nrows, a.ncols);
    return ops(wf).echelon(work_copy(a, wf, scratch), 0,
                           ECHELON_STOP_ANYWHERE, 0, rank, 0,
                           after(scratch, bytes), poll, data);
}

size_t packmat_determinant_scratch(const packmat_field * f, uint32_t n)
{
    packmat_field               w;
    const packmat_field * const wf = work_field(f, n, n, &w);
    return matrix_bytes(wf, n, n) + ops(wf).echelon_scratch(wf, n, n);
}

int packmat_determinant(packmat_mat  a,
                        uint64_t *   det,
                        void *       scratch,
                        packmat_poll poll,
                        void *       data)
{
    PACKMAT_ASSERT(a.nrows == a.ncols);
    packmat_field               w;
    const packmat_field * const wf = work_field(a.f, a.nrows, a.ncols, &w);
    const size_t                bytes = matrix_bytes(wf, a.nrows, a.ncols);
    const int                   res =
        ops(wf).echelon(work_copy(a, wf, scratch), 0,
                        ECHELON_STOP_SINGULAR | ECHELON_STOP_ANYWHERE, 0, 0,
                        det, after(scratch, bytes), poll, data);
    if (res != PACKMAT_SINGULAR)
        return res;
    *det = 0;
    return PACKMAT_OK;
}

size_t packmat_inverse_scratch(const packmat_field * f, uint32_t n)
{
    packmat_field               w;
    const packmat_field * const wf = work_field(f, n, n, &w);
    return perm_bytes(n) + (wf == f ? 0 : matrix_bytes(wf, n, n)) +
           ops(wf).invert_scratch(wf, n);
}

int packmat_inverse(packmat_mat  dst,
                    packmat_mat  a,
                    void *       scratch,
                    packmat_poll poll,
                    void *       data)
{
    PACKMAT_ASSERT(a.nrows == a.ncols && same_shape(dst, a));
    PACKMAT_ASSERT(disjoint(dst, a));
    packmat_copy(dst, a);
    uint32_t * const            perm = static_cast<uint32_t *>(scratch);
    void * const                rest = after(scratch, perm_bytes(a.nrows));
    packmat_field               w;
    const packmat_field * const wf = work_field(a.f, a.nrows, a.ncols, &w);
    if (wf == a.f)
        return ops(a.f).invert(dst, perm, rest, poll, data);
    const packmat_mat c = work_copy(a, wf, rest);
    const int         st = ops(wf).invert(
        c, perm, after(rest, matrix_bytes(wf, a.nrows, a.ncols)), poll, data);
    if (st == PACKMAT_OK)
        ops(a.f).from_work(dst, c);
    return st;
}

}    // extern "C"
