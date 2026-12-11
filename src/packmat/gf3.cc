/****************************************************************************
**
**  This file is part of GAP, a system for computational discrete algebra.
**
**  Copyright of GAP belongs to its developers, whose names are too numerous
**  to list here. Please refer to the COPYRIGHT file for details.
**
**  SPDX-License-Identifier: GPL-2.0-or-later
**
**  The kind GF3 (gf3.h): entries, passes over units, rows, columns,
**  copies, transposition and products on the two planes.
*/

#include "gf3.h"

namespace packmat {

const uint32_t Gf3::CPW;

/****************************************************************************
**
**  Passes over units. d == a and d == b take loops of their own, which
**  need no overlap test to be vectorised.
*/

void Gf3::add_units(uint64_t *       d,
                    const uint64_t * a,
                    const uint64_t * b,
                    size_t           units)
{
    if (d == a) {
        PACKMAT_IVDEP
        for (size_t k = 0; k < units; k++)
            add(d[2 * k], d[2 * k + 1], d[2 * k], d[2 * k + 1], b[2 * k],
                b[2 * k + 1]);
        return;
    }
    if (d == b) {
        PACKMAT_IVDEP
        for (size_t k = 0; k < units; k++)
            add(d[2 * k], d[2 * k + 1], a[2 * k], a[2 * k + 1], d[2 * k],
                d[2 * k + 1]);
        return;
    }
    PACKMAT_IVDEP
    for (size_t k = 0; k < units; k++)
        add(d[2 * k], d[2 * k + 1], a[2 * k], a[2 * k + 1], b[2 * k],
            b[2 * k + 1]);
}

void Gf3::sub_units(uint64_t *       d,
                    const uint64_t * a,
                    const uint64_t * b,
                    size_t           units)
{
    if (d == a) {
        PACKMAT_IVDEP
        for (size_t k = 0; k < units; k++)
            add(d[2 * k], d[2 * k + 1], d[2 * k], d[2 * k + 1], b[2 * k + 1],
                b[2 * k]);
        return;
    }
    if (d == b) {
        PACKMAT_IVDEP
        for (size_t k = 0; k < units; k++)
            add(d[2 * k], d[2 * k + 1], a[2 * k], a[2 * k + 1], d[2 * k + 1],
                d[2 * k]);
        return;
    }
    PACKMAT_IVDEP
    for (size_t k = 0; k < units; k++)
        add(d[2 * k], d[2 * k + 1], a[2 * k], a[2 * k + 1], b[2 * k + 1],
            b[2 * k]);
}

void Gf3::neg_units(uint64_t * d, const uint64_t * a, size_t units)
{
    if (d == a) {
        PACKMAT_IVDEP
        for (size_t k = 0; k < units; k++) {
            const uint64_t x = d[2 * k];
            d[2 * k] = d[2 * k + 1];
            d[2 * k + 1] = x;
        }
        return;
    }
    PACKMAT_IVDEP
    for (size_t k = 0; k < units; k++) {
        d[2 * k] = a[2 * k + 1];
        d[2 * k + 1] = a[2 * k];
    }
}

namespace {

typedef Cells<1> U;    // positions in the unit space: U::row_bit

const uint32_t CPW = Gf3::CPW;

inline size_t units_of(packmat_mat m)
{
    return (size_t)layout_units(CPW, m.nrows, m.ncols);
}

inline void zero(packmat_mat m)
{
    const size_t words = 2 * units_of(m);
    if (words)
        memset(m.w, 0, words * sizeof(uint64_t));
}

// Row i of m, whose rows share units, in the low bits of x0 and x1
inline void
shared_row(packmat_mat m, uint32_t i, uint64_t & x0, uint64_t & x1)
{
    const uint32_t   r = layout_rpw(CPW, m.ncols);
    const unsigned   s = i % r * m.ncols;
    const uint64_t   mask = bit_range(0, m.ncols);
    const uint64_t * u = m.w + 2 * (size_t)(i / r);
    x0 = (u[0] >> s) & mask;
    x1 = (u[1] >> s) & mask;
}

// (x0, x1) negated where sgn is set
inline void negate_where(uint64_t & x0, uint64_t & x1, uint64_t sgn)
{
    const uint64_t t = (x0 ^ x1) & sgn;
    x0 ^= t;
    x1 ^= t;
}

// Cells [lo, hi) of the unit space of w negated, or zeroed
inline void neg_cells(uint64_t * w, uint64_t lo, uint64_t hi)
{
    if (lo < hi)
        for_words(lo, hi, [w](size_t k, uint64_t m) {
            negate_where(w[2 * k], w[2 * k + 1], m);
        });
}

inline void zero_cells(uint64_t * w, uint64_t lo, uint64_t hi)
{
    if (lo < hi)
        for_words(lo, hi, [w](size_t k, uint64_t m) {
            w[2 * k] &= ~m;
            w[2 * k + 1] &= ~m;
        });
}

// first_bit and last_bit_end of ops.h on the nonzero cells
inline uint64_t first_cell(const uint64_t * w, uint64_t lo, uint64_t hi)
{
    if (lo >= hi)
        return hi;
    size_t       k = (size_t)(lo / 64);
    const size_t b = (size_t)((hi - 1) / 64);
    uint64_t     x = (w[2 * k] | w[2 * k + 1]) & (~(uint64_t)0 << (lo % 64));
    for (;;) {
        if (k == b)
            x &= ~(uint64_t)0 >> (63 - (hi - 1) % 64);
        if (x)
            return (uint64_t)k * 64 + ctz64(x);
        if (k == b)
            return hi;
        k++;
        x = w[2 * k] | w[2 * k + 1];
    }
}

inline uint64_t last_cell_end(const uint64_t * w, uint64_t lo, uint64_t hi)
{
    if (lo >= hi)
        return lo;
    size_t       k = (size_t)((hi - 1) / 64);
    const size_t a = (size_t)(lo / 64);
    uint64_t     x =
        (w[2 * k] | w[2 * k + 1]) & (~(uint64_t)0 >> (63 - (hi - 1) % 64));
    for (;;) {
        if (k == a)
            x &= ~(uint64_t)0 << (lo % 64);
        if (x)
            return (uint64_t)k * 64 + 64 - clz64(x);
        if (k == a)
            return lo;
        k--;
        x = w[2 * k] | w[2 * k + 1];
    }
}

// copy_bits of ops.h on the plane of s and d, whose words are 2 apart
inline void copy_plane(
    uint64_t * d, uint64_t d0, const uint64_t * s, uint64_t s0, uint64_t n)
{
    if (n == 0)
        return;
    d += 2 * (d0 / 64);
    s += 2 * (s0 / 64);
    unsigned ds = (unsigned)(d0 % 64), ss = (unsigned)(s0 % 64);
    while (n > 0) {
        const unsigned take = n < 64 - ds ? (unsigned)n : 64 - ds;
        uint64_t       x = s[0] >> ss;
        if (ss + take > 64)
            x |= s[2] << (64 - ss);
        const uint64_t m = bit_range(ds, ds + take);
        *d = (*d & ~m) | ((x << ds) & m);
        n -= take;
        d += 2;
        ds = 0;
        ss += take;
        s += 2 * (ss / 64);
        ss %= 64;
    }
}

// Cells [s0, s0 + n) of the unit space of s to [d0, d0 + n) of d's
inline void copy_cells(
    uint64_t * d, uint64_t d0, const uint64_t * s, uint64_t s0, uint64_t n)
{
    copy_plane(d, d0, s, s0, n);
    copy_plane(d + 1, d0, s + 1, s0, n);
}

// Calls fn(t, x) for each nonzero cell x of the `cells` cells from lo on
// in the unit space of w, t its index from lo
template <class Fn>
inline void
for_nonzero(const uint64_t * w, uint64_t lo, uint64_t cells, Fn fn)
{
    if (cells == 0)
        return;
    for_words(lo, lo + cells, [&](size_t k, uint64_t m) {
        const uint64_t x0 = w[2 * k], x1 = w[2 * k + 1];
        for (uint64_t x = (x0 | x1) & m; x; x &= x - 1) {
            const unsigned c = ctz64(x);
            fn((uint64_t)k * 64 + c - lo, 1 + ((x1 >> c) & 1));
        }
    });
}

inline uint64_t neg3(uint64_t x)
{
    return ((x & 1) << 1) | (x >> 1);
}

/****************************************************************************
**
**  Kernels of kernels.h
*/

uint64_t gf3_mat_get(const packmat_field *,
                     const uint64_t * m,
                     uint32_t         ncols,
                     uint32_t         i,
                     uint32_t         j)
{
    PACKMAT_ASSERT(j < ncols);
    return gf3_get(m, U::row_bit(ncols, i) + j);
}

void gf3_mat_set(const packmat_field * f,
                 uint64_t *            m,
                 uint32_t              ncols,
                 uint32_t              i,
                 uint32_t              j,
                 uint64_t              x)
{
    PACKMAT_ASSERT(j < ncols && x < f->n);
    (void)f;
    gf3_put(m, U::row_bit(ncols, i) + j, x);
}

uint64_t gf3_vec_get(const packmat_field *, const uint64_t * v, uint32_t i)
{
    return gf3_get(v, i);
}

void gf3_vec_set(const packmat_field * f,
                 uint64_t *            v,
                 uint32_t              i,
                 uint64_t              x)
{
    PACKMAT_ASSERT(x < f->n);
    (void)f;
    gf3_put(v, i, x);
}

void gf3_identity(const packmat_field *,
                  uint64_t * m,
                  uint32_t   nrows,
                  uint32_t   ncols)
{
    const size_t words = 2 * (size_t)layout_units(CPW, nrows, ncols);
    if (words)
        memset(m, 0, words * sizeof(uint64_t));
    const uint32_t d = nrows < ncols ? nrows : ncols;
    for (uint32_t i = 0; i < d; i++) {
        const uint64_t ub = U::row_bit(ncols, i) + i;
        m[2 * (ub / 64)] |= (uint64_t)1 << (ub % 64);
    }
}

// Plane 1 is zero, plane 0 GF2's identity
int gf3_is_identity(const packmat_field *,
                    const uint64_t * m,
                    uint32_t         nrows,
                    uint32_t         ncols)
{
    if (nrows != ncols)
        return 0;
    const uint32_t n = nrows;
    const uint32_t r = layout_rpw(CPW, n);
    if (r > 1) {
        const size_t units = (size_t)layout_units(CPW, n, n);
        for (size_t k = 0; k < units; k++) {
            if (m[2 * k + 1] != 0 ||
                m[2 * k] != CellKernels<1>::identity_word(n, r, k))
                return 0;
        }
        return 1;
    }
    const size_t s = layout_stride(CPW, n);
    for (uint32_t i = 0; i < n; i++) {
        const uint64_t * row = m + 2 * (size_t)i * s;
        for (size_t t = 0; t < s; t++) {
            const uint64_t want = t == i / CPW ? (uint64_t)1 << (i % CPW) : 0;
            if (row[2 * t] != want || row[2 * t + 1] != 0)
                return 0;
        }
    }
    return 1;
}

// The first differing unit holds the first differing entry, at its lowest
// cell where either plane differs
int gf3_compare(const packmat_field * f,
                const uint64_t *      a,
                const uint64_t *      b,
                size_t                words)
{
    for (size_t k = 0; k < words; k += 2) {
        const uint64_t x = (a[k] ^ b[k]) | (a[k + 1] ^ b[k + 1]);
        if (x == 0)
            continue;
        const unsigned s = ctz64(x);
        uint64_t       ca = ((a[k] >> s) & 1) | (((a[k + 1] >> s) & 1) << 1);
        uint64_t       cb = ((b[k] >> s) & 1) | (((b[k + 1] >> s) & 1) << 1);
        const uint16_t * rank = rank_table(f);
        if (rank) {
            ca = rank[ca];
            cb = rank[cb];
        }
        return ca < cb ? -1 : 1;
    }
    return 0;
}

// Unused bits of both planes zero, no cell (1, 1)
inline bool unit_ok(const uint64_t * u, uint32_t cells)
{
    const uint64_t used = CellKernels<1>::cell_mask(cells);
    return ((u[0] | u[1]) & ~used) == 0 && (u[0] & u[1]) == 0;
}

int gf3_check(const packmat_field *,
              const uint64_t * m,
              uint32_t         nrows,
              uint32_t         ncols)
{
    if (nrows == 0 || ncols == 0)
        return 1;
    const uint32_t r = layout_rpw(CPW, ncols);
    if (r > 1) {
        const size_t units = (size_t)layout_units(CPW, nrows, ncols);
        for (size_t k = 0; k < units; k++) {
            const uint64_t left = nrows - (uint64_t)k * r;
            const uint32_t rows = left < r ? (uint32_t)left : r;
            if (!unit_ok(m + 2 * k, rows * ncols))
                return 0;
        }
        return 1;
    }
    const size_t s = layout_stride(CPW, ncols);
    for (uint32_t i = 0; i < nrows; i++) {
        const uint64_t * row = m + 2 * (size_t)i * s;
        for (size_t t = 0; t < s; t++) {
            const uint32_t left = ncols - (uint32_t)t * CPW;
            if (!unit_ok(row + 2 * t, left < CPW ? left : CPW))
                return 0;
        }
    }
    return 1;
}

/****************************************************************************
**
**  Whole objects and vectors
*/

void add(packmat_mat d, packmat_mat a, packmat_mat b)
{
    Gf3::add_units(d.w, a.w, b.w, units_of(d));
}

void sub(packmat_mat d, packmat_mat a, packmat_mat b)
{
    Gf3::sub_units(d.w, a.w, b.w, units_of(d));
}

void neg(packmat_mat d, packmat_mat a)
{
    Gf3::neg_units(d.w, a.w, units_of(d));
}

void scale(packmat_mat d, packmat_mat a, uint64_t s)
{
    if (s == 0)
        zero(d);
    else if (s == 2)
        Gf3::neg_units(d.w, a.w, units_of(d));
    else if (d.w != a.w && units_of(d))
        memcpy(d.w, a.w, 2 * units_of(d) * sizeof(uint64_t));
}

void addmul(packmat_mat d, packmat_mat a, uint64_t s)
{
    Gf3::addmul_units(d.w, a.w, units_of(d), s);
}

uint64_t weight(packmat_mat m)
{
    const size_t units = units_of(m);
    uint64_t     n = 0;
    for (size_t k = 0; k < units; k++)
        n += popcount64(m.w[2 * k] | m.w[2 * k + 1]);
    return n;
}

uint64_t distance(packmat_mat a, packmat_mat b)
{
    const size_t units = units_of(a);
    uint64_t     n = 0;
    for (size_t k = 0; k < units; k++)
        n += popcount64((a.w[2 * k] ^ b.w[2 * k]) |
                        (a.w[2 * k + 1] ^ b.w[2 * k + 1]));
    return n;
}

// Units [0, units) of a times those of b: the cells with product 1 and 2
// summed cell by cell into (z0, z1)
inline void dot_units(uint64_t &       z0,
                      uint64_t &       z1,
                      const uint64_t * a,
                      const uint64_t * b,
                      size_t           units)
{
    for (size_t k = 0; k < units; k++) {
        const uint64_t a0 = a[2 * k], a1 = a[2 * k + 1];
        const uint64_t b0 = b[2 * k], b1 = b[2 * k + 1];
        Gf3::add(z0, z1, z0, z1, (a0 & b0) | (a1 & b1),
                 (a0 & b1) | (a1 & b0));
    }
}

// The sum of the cells of (z0, z1)
inline uint64_t cell_sum(uint64_t z0, uint64_t z1)
{
    return (popcount64(z0) + 2 * popcount64(z1)) % 3;
}

uint64_t dot(packmat_mat a, packmat_mat b)
{
    uint64_t z0 = 0, z1 = 0;
    dot_units(z0, z1, a.w, b.w, units_of(a));
    return cell_sum(z0, z1);
}

// The first nonzero entry is 1 or 2, its own inverse
int normalize(packmat_mat v)
{
    const uint64_t end = v.ncols;
    const uint64_t p = first_cell(v.w, 0, end);
    if (p == end)
        return PACKMAT_ZERO;
    if (gf3_get(v.w, p) == 2)
        neg_cells(v.w, p, end);
    return PACKMAT_OK;
}

/****************************************************************************
**
**  Rows
*/

void scale_row(
    packmat_mat m, uint32_t i, uint64_t s, uint32_t from, uint32_t to)
{
    if (from >= to || s == 1)
        return;
    const uint64_t base = U::row_bit(m.ncols, i);
    if (s == 0)
        zero_cells(m.w, base + from, base + to);
    else
        neg_cells(m.w, base + from, base + to);
}

// Unit u of d += s * (x0, x1)
inline void add_unit(uint64_t * u, uint64_t x0, uint64_t x1, uint64_t s)
{
    if (s == 2) {
        const uint64_t t = x0;
        x0 = x1;
        x1 = t;
    }
    Gf3::add(u[0], u[1], u[0], u[1], x0, x1);
}

// Rows i and j may share a unit, at different shifts: then the cells of
// row j are shifted into place first
void addmul_row(packmat_mat d,
                uint32_t    i,
                packmat_mat a,
                uint32_t    j,
                uint64_t    s,
                uint32_t    from,
                uint32_t    to)
{
    if (from >= to || s == 0)
        return;
    const uint32_t ncols = d.ncols;
    if (layout_rpw(CPW, ncols) > 1) {
        const uint64_t   db = U::row_bit(ncols, i), ab = U::row_bit(ncols, j);
        const unsigned   as = (unsigned)(ab % 64), ds = (unsigned)(db % 64);
        const uint64_t   m = bit_range(from, to);
        const uint64_t * au = a.w + 2 * (ab / 64);
        add_unit(d.w + 2 * (db / 64), ((au[0] >> as) & m) << ds,
                 ((au[1] >> as) & m) << ds, s);
        return;
    }
    const size_t     st = layout_stride(CPW, ncols);
    uint64_t *       dr = d.w + 2 * (size_t)i * st;
    const uint64_t * ar = a.w + 2 * (size_t)j * st;
    const size_t     ka = from / 64, kb = (to - 1) / 64;
    const uint64_t   ma = ~(uint64_t)0 << (from % 64);
    const uint64_t   mb = ~(uint64_t)0 >> (63 - (to - 1) % 64);
    if (ka == kb) {
        add_unit(dr + 2 * ka, ar[2 * ka] & ma & mb, ar[2 * ka + 1] & ma & mb,
                 s);
        return;
    }
    add_unit(dr + 2 * ka, ar[2 * ka] & ma, ar[2 * ka + 1] & ma, s);
    Gf3::addmul_units(dr + 2 * (ka + 1), ar + 2 * (ka + 1), kb - ka - 1, s);
    add_unit(dr + 2 * kb, ar[2 * kb] & mb, ar[2 * kb + 1] & mb, s);
}

uint32_t position_nonzero_in_row(packmat_mat m, uint32_t i, uint32_t from)
{
    if (from >= m.ncols)
        return m.ncols;
    const uint64_t base = U::row_bit(m.ncols, i);
    return (uint32_t)(first_cell(m.w, base + from, base + m.ncols) - base);
}

uint32_t position_last_nonzero_in_row(packmat_mat m, uint32_t i)
{
    const uint64_t base = U::row_bit(m.ncols, i);
    return (uint32_t)(last_cell_end(m.w, base, base + m.ncols) - base);
}

void swap_rows(packmat_mat m, uint32_t i, uint32_t j)
{
    if (i == j || m.ncols == 0)
        return;
    if (layout_rpw(CPW, m.ncols) > 1) {
        const uint64_t bi = U::row_bit(m.ncols, i);
        const uint64_t bj = U::row_bit(m.ncols, j);
        const unsigned si = (unsigned)(bi % 64), sj = (unsigned)(bj % 64);
        const uint64_t mask = bit_range(0, m.ncols);
        for (unsigned q = 0; q < 2; q++) {
            uint64_t & wi = m.w[2 * (bi / 64) + q];
            uint64_t & wj = m.w[2 * (bj / 64) + q];
            // also right if wi and wj are the same word
            const uint64_t x = ((wi >> si) ^ (wj >> sj)) & mask;
            wi ^= x << si;
            wj ^= x << sj;
        }
        return;
    }
    const size_t words = 2 * (size_t)layout_stride(CPW, m.ncols);
    uint64_t *   ri = m.w + i * words;
    uint64_t *   rj = m.w + j * words;
    for (size_t k = 0; k < words; k++) {
        const uint64_t t = ri[k];
        ri[k] = rj[k];
        rj[k] = t;
    }
}

/****************************************************************************
**
**  Columns, cell by cell in each row
*/

void swap_cols(packmat_mat m, uint32_t i, uint32_t j)
{
    if (i == j)
        return;
    RowWalk<1> r(m.ncols, 0);
    for (uint32_t row = 0; row < m.nrows; row++, r.next()) {
        const uint64_t xi = gf3_get(m.w, r.bit + i);
        gf3_put(m.w, r.bit + i, gf3_get(m.w, r.bit + j));
        gf3_put(m.w, r.bit + j, xi);
    }
}

void mult_col(packmat_mat m, uint32_t i, uint64_t s)
{
    if (s == 1)
        return;
    RowWalk<1> r(m.ncols, 0);
    for (uint32_t row = 0; row < m.nrows; row++, r.next()) {
        const uint64_t p = r.bit + i;
        gf3_put(m.w, p, s == 0 ? 0 : neg3(gf3_get(m.w, p)));
    }
}

void add_cols(packmat_mat m, uint32_t i, uint32_t j, uint64_t s)
{
    if (s == 0)
        return;
    RowWalk<1> r(m.ncols, 0);
    for (uint32_t row = 0; row < m.nrows; row++, r.next()) {
        const uint64_t pi = r.bit + i;
        const uint64_t x = gf3_get(m.w, pi) + s * gf3_get(m.w, r.bit + j);
        gf3_put(m.w, pi, x % 3);
    }
}

/****************************************************************************
**
**  Copies
*/

void copy_row(packmat_mat d, uint32_t i, packmat_mat a, uint32_t j)
{
    copy_cells(d.w, U::row_bit(d.ncols, i), a.w, U::row_bit(a.ncols, j),
               a.ncols);
}

// A range, or an index list of consecutive values; len > 0
bool is_run(const packmat_index & x)
{
    if (!x.idx)
        return true;
    for (uint32_t k = 1; k < x.len; k++) {
        if (x.idx[k] != x.idx[0] + k)
            return false;
    }
    return true;
}

void copy_submatrix(packmat_mat   d,
                    packmat_mat   a,
                    packmat_index drows,
                    packmat_index srows,
                    packmat_index dcols,
                    packmat_index scols)
{
    const uint32_t ncols = dcols.len;
    if (ncols == 0)
        return;
    const bool     run = is_run(dcols) && is_run(scols);
    const uint64_t dc = index_at(dcols, 0), sc = index_at(scols, 0);
    for (uint32_t k = 0; k < drows.len; k++) {
        const uint64_t db = U::row_bit(d.ncols, index_at(drows, k));
        const uint64_t sb = U::row_bit(a.ncols, index_at(srows, k));
        if (run) {
            copy_cells(d.w, db + dc, a.w, sb + sc, ncols);
            continue;
        }
        for (uint32_t t = 0; t < ncols; t++)
            gf3_put(d.w, db + index_at(dcols, t),
                    gf3_get(a.w, sb + index_at(scols, t)));
    }
}

/****************************************************************************
**
**  Transposition by blocks of 64 x 64 cells, each plane as GF2's
*/

// Rows of plane q of a matrix whose rows share units, in order, a lane of
// ncols bits at a time; or written so
struct PlaneReader {
    const uint64_t * w;
    uint64_t         x, mask;
    uint32_t         n, r, left;

    // From row i on
    PlaneReader(packmat_mat m, unsigned q, uint64_t i)
        : w(m.w + 2 * (i / layout_rpw(CPW, m.ncols)) + q), x(0),
          mask(bit_range(0, m.ncols)), n(m.ncols),
          r(layout_rpw(CPW, m.ncols)), left(0)
    {
        const uint32_t l = (uint32_t)(i % r);
        if (l > 0) {
            x = *w >> (l * n);
            w += 2;
            left = r - l;
        }
    }

    uint64_t next()
    {
        if (left == 0) {
            x = *w;
            w += 2;
            left = r;
        }
        const uint64_t row = x & mask;
        x >>= n;
        left--;
        return row;
    }
};

struct PlaneWriter {
    uint64_t * w;
    uint64_t   x;
    uint32_t   n, r, used;

    PlaneWriter(packmat_mat m, unsigned q)
        : w(m.w + q), x(0), n(m.ncols), r(layout_rpw(CPW, m.ncols)), used(0)
    {
    }

    void put(uint64_t row)
    {
        x |= row << (used * n);
        if (++used == r) {
            *w = x;
            w += 2;
            x = 0;
            used = 0;
        }
    }

    // The last word, if rows are left in it
    void flush()
    {
        if (used > 0)
            *w = x;
    }
};

// Block (i0, j0) of a, 64 rows from i0 and 64 columns from j0, becomes
// block (j0, i0) of d, plane by plane. If rows of a share units, there is
// one block column; if rows of d do, one block row, written in order.
void transpose(packmat_mat d, packmat_mat a)
{
    const uint32_t nr = a.nrows, nc = a.ncols;
    if (nr == 0 || nc == 0)
        return;
    // a vector has the same words as a row and as a column
    if (nr == 1 || nc == 1) {
        memcpy(d.w, a.w, 2 * units_of(a) * sizeof(uint64_t));
        return;
    }
    const bool   ashared = layout_rpw(CPW, nc) > 1;
    const bool   dshared = layout_rpw(CPW, nr) > 1;
    const size_t sa = layout_stride(CPW, nc), sd = layout_stride(CPW, nr);
    PlaneWriter  wd[2] = { PlaneWriter(d, 0), PlaneWriter(d, 1) };
    uint64_t     blk[64];
    for (uint64_t i0 = 0; i0 < nr; i0 += 64) {
        const uint32_t rows = nr - i0 < 64 ? (uint32_t)(nr - i0) : 64;
        for (uint64_t j0 = 0; j0 < nc; j0 += 64) {
            const uint32_t cols = nc - j0 < 64 ? (uint32_t)(nc - j0) : 64;
            unsigned       e = 0;
            while ((1u << e) < rows || (1u << e) < cols)
                e++;
            for (unsigned q = 0; q < 2; q++) {
                if (ashared) {
                    PlaneReader ra(a, q, i0);
                    for (uint32_t t = 0; t < rows; t++)
                        blk[t] = ra.next();
                }
                else {
                    const uint64_t * w =
                        a.w + 2 * ((size_t)i0 * sa + j0 / 64) + q;
                    for (uint32_t t = 0; t < rows; t++)
                        blk[t] = w[2 * (size_t)t * sa];
                }
                for (uint32_t t = rows; t < (1u << e); t++)
                    blk[t] = 0;

                transpose_block(blk, e);

                if (dshared)
                    for (uint32_t t = 0; t < cols; t++)
                        wd[q].put(blk[t]);
                else {
                    uint64_t * w = d.w + 2 * ((size_t)j0 * sd + i0 / 64) + q;
                    for (uint32_t t = 0; t < cols; t++)
                        w[2 * (size_t)t * sd] = blk[t];
                }
            }
        }
    }
    wd[0].flush();
    wd[1].flush();
}

/****************************************************************************
**
**  Products
*/

// The rows of d += v * b, d the units of a row of b, or of one unit if
// b's rows share units; v of k cells. Sums the rows with entry 1 and those
// with entry 2 apart, by chunks of CHUNK units, so that the sign needs no
// branch. Ticks words: those of each row added, and per chunk those of d
// and of v, whose scan is the work of a zero v. True if the caller must
// stop.
const size_t CHUNK = 64;

bool vec_mul(
    uint64_t * d, const uint64_t * v, uint32_t k, packmat_mat b, Poll & p)
{
    const uint32_t n = b.ncols;
    const size_t   vu = gf3_units(k);
    if (layout_rpw(CPW, n) > 1) {
        uint64_t z0 = 0, z1 = 0;
        for (size_t u = 0; u < vu; u++) {
            const uint64_t v0 = v[2 * u], v1 = v[2 * u + 1];
            for (uint64_t x = v0 | v1; x; x &= x - 1) {
                const unsigned c = ctz64(x);
                uint64_t       y0, y1;
                shared_row(b, (uint32_t)(64 * u + c), y0, y1);
                negate_where(y0, y1, 0 - ((v1 >> c) & 1));
                Gf3::add(z0, z1, z0, z1, y0, y1);
                if (p.tick(2))
                    return true;
            }
        }
        Gf3::add(d[0], d[1], d[0], d[1], z0, z1);
        return p.tick(2 + 2 * vu);
    }
    const size_t s = layout_stride(CPW, n);
    for (size_t w0 = 0; w0 < s; w0 += CHUNK) {
        const size_t cw = s - w0 < CHUNK ? s - w0 : CHUNK;
        uint64_t     acc[2][2 * CHUNK];
        memset(acc, 0, sizeof acc);
        for (size_t u = 0; u < vu; u++) {
            const uint64_t v0 = v[2 * u], v1 = v[2 * u + 1];
            for (uint64_t x = v0 | v1; x; x &= x - 1) {
                const unsigned   c = ctz64(x);
                const uint64_t * row = b.w + 2 * ((64 * u + c) * s + w0);
                uint64_t *       a = acc[(v1 >> c) & 1];
                Gf3::add_units(a, a, row, cw);
                if (p.tick(2 * cw))
                    return true;
            }
        }
        Gf3::sub_units(acc[0], acc[0], acc[1], cw);
        Gf3::add_units(d + 2 * w0, d + 2 * w0, acc[0], cw);
        if (p.tick(2 * (cw + vu)))
            return true;
    }
    return false;
}

size_t mul_scratch(const packmat_field *, uint32_t, uint32_t, uint32_t)
{
    return 0;
}

// Row by row as v * b; a row of a or d that shares a unit is a unit of its
// own here
int product(packmat_mat d,
            packmat_mat a,
            packmat_mat b,
            void *,
            packmat_poll poll,
            void *       data)
{
    zero(d);
    Poll p(poll, data);
    if (p.tick(num_words(d)))
        return PACKMAT_INTERRUPTED;
    const uint32_t m = a.nrows, k = a.ncols, n = b.ncols;
    if (m == 0 || k == 0 || n == 0)
        return PACKMAT_OK;
    const bool   ashared = layout_rpw(CPW, k) > 1;
    const bool   dshared = layout_rpw(CPW, n) > 1;
    const size_t sa = 2 * layout_stride(CPW, k),
                 sd = 2 * layout_stride(CPW, n);
    for (uint32_t i = 0; i < m; i++) {
        uint64_t         ai[2], di[2] = { 0, 0 };
        const uint64_t * aw = a.w + i * sa;
        uint64_t *       dw = dshared ? di : d.w + i * sd;
        if (ashared) {
            shared_row(a, i, ai[0], ai[1]);
            aw = ai;
        }
        if (vec_mul(dw, aw, k, b, p))
            return PACKMAT_INTERRUPTED;
        if (dshared) {
            const uint32_t r = layout_rpw(CPW, n);
            const unsigned sh = i % r * n;
            d.w[2 * (i / r)] |= di[0] << sh;
            d.w[2 * (i / r) + 1] |= di[1] << sh;
        }
    }
    return PACKMAT_OK;
}

// d[i] = row i of m times v; the 64 entries of a unit of d are stored at
// once. Ticks 1 + the words of each row.
int mat_mul_vec(packmat_mat  d,
                packmat_mat  m,
                packmat_mat  v,
                packmat_poll poll,
                void *       data)
{
    zero(d);
    Poll p(poll, data);
    if (p.tick(num_words(d)))
        return PACKMAT_INTERRUPTED;
    const uint32_t nc = m.ncols, nr = m.nrows;
    if (nc == 0)
        return PACKMAT_OK;
    const bool   shared = layout_rpw(CPW, nc) > 1;
    const size_t s = shared ? 1 : layout_stride(CPW, nc);
    for (uint32_t i0 = 0; i0 < nr; i0 += 64) {
        const uint32_t i1 = nr - i0 < 64 ? nr : i0 + 64;
        uint64_t       w0 = 0, w1 = 0;
        for (uint32_t i = i0; i < i1; i++) {
            uint64_t z0 = 0, z1 = 0;
            if (shared) {
                uint64_t r[2];
                shared_row(m, i, r[0], r[1]);
                dot_units(z0, z1, r, v.w, 1);
            }
            else
                dot_units(z0, z1, m.w + 2 * (size_t)i * s, v.w, s);
            const uint64_t x = cell_sum(z0, z1);
            w0 |= (x & 1) << (i - i0);
            w1 |= (x >> 1) << (i - i0);
            // a stop leaves d's unit as it was, also a valid object
            if (p.tick(1 + 2 * s))
                return PACKMAT_INTERRUPTED;
        }
        d.w[2 * (i0 / 64)] = w0;
        d.w[2 * (i0 / 64) + 1] = w1;
    }
    return PACKMAT_OK;
}

// Each nonzero a[i,j] gives a block of b.nrows times b.ncols cells: copies
// of the rows of b, negated for a[i,j] = 2. Ticks the words of d, of the
// scan of each row of a and of every row of a block.
int kronecker(packmat_mat  d,
              packmat_mat  a,
              packmat_mat  b,
              packmat_poll poll,
              void *       data)
{
    zero(d);
    Poll p(poll, data);
    if (p.tick(num_words(d)))
        return PACKMAT_INTERRUPTED;
    const uint64_t len = b.ncols;
    const uint64_t scan = 2 * (1 + (uint64_t)a.ncols / 64);
    bool           stop = false;
    RowWalk<1>     ra(a.ncols, 0);
    for (uint32_t i = 0; i < a.nrows && !stop; i++, ra.next()) {
        for_nonzero(a.w, ra.bit, a.ncols, [&](uint64_t j, uint64_t x) {
            if (stop)
                return;
            RowWalk<1> rd(d.ncols, i * b.nrows);
            RowWalk<1> rb(b.ncols, 0);
            for (uint32_t k = 0; k < b.nrows; k++, rd.next(), rb.next()) {
                const uint64_t db = rd.bit + j * len;
                copy_cells(d.w, db, b.w, rb.bit, len);
                if (x == 2)
                    neg_cells(d.w, db, db + len);
                if (p.tick(2 * (1 + len / 64))) {
                    stop = true;
                    return;
                }
            }
        });
        stop = stop || p.tick(scan);
    }
    return stop ? PACKMAT_INTERRUPTED : PACKMAT_OK;
}

}    // namespace

const Kernels gf3_kernels = { gf3_mat_get, gf3_mat_set,  gf3_vec_get,
                              gf3_vec_set, gf3_identity, gf3_is_identity,
                              gf3_compare, gf3_check };

const Ops gf3_ops = { add,
                      sub,
                      neg,
                      scale,
                      addmul,
                      weight,
                      distance,
                      dot,
                      normalize,
                      scale_row,
                      addmul_row,
                      position_nonzero_in_row,
                      position_last_nonzero_in_row,
                      swap_rows,
                      swap_cols,
                      mult_col,
                      add_cols,
                      copy_row,
                      copy_submatrix,
                      transpose,
                      mul_scratch,
                      product,
                      mat_mul_vec,
                      kronecker,
                      gf3_echelon_scratch,
                      gf3_echelon,
                      generic_invert_scratch,
                      generic_invert,
                      &gf3_whole_elim };

}    // namespace packmat
