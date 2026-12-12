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

// For rows that share units, ncols <= 32: r = 64 / ncols rows a unit, and
// ceil(2^64 / r), so that i / r = mulhi(i, that) for i < 2^32
struct Shares {
    uint32_t r;
    uint64_t inv;
};

const Shares SHARES[33] = {
#define S(r) { r, ~(uint64_t)0 / r + 1 }
    { 0, 0 }, S(64), S(32), S(21), S(16), S(12), S(10), S(9), S(8),
    S(7),     S(6),  S(5),  S(5),  S(4),  S(4),  S(4),  S(4), S(3),
    S(3),     S(3),  S(3),  S(3),  S(2),  S(2),  S(2),  S(2), S(2),
    S(2),     S(2),  S(2),  S(2),  S(2),  S(2)
#undef S
};

// U::row_bit, without its divisions
inline uint64_t row_bit(uint32_t ncols, uint32_t i)
{
    if (ncols > CPW / 2 || ncols == 0)
        return (uint64_t)i * layout_stride(CPW, ncols) * 64;
    const Shares & sh = SHARES[ncols];
    const uint64_t q = mulhi(i, sh.inv);
    return q * 64 + (i - q * sh.r) * ncols;
}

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

// 2 units_of(m), without divisions for a single row
inline size_t words_of(packmat_mat m)
{
    if (m.nrows != 1)
        return 2 * units_of(m);
    return m.ncols <= CPW / 2 ? (m.ncols > 0 ? 2 : 0)
                              : 2 * gf3_units(m.ncols);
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
    return gf3_get(m, row_bit(ncols, i) + j);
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
    gf3_put(m, row_bit(ncols, i) + j, x);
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
        const uint64_t ub = row_bit(ncols, i) + i;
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

// The sum of the products of the cells of `units` units of a and b. Where
// both cells are nonzero, the product is 1 + [the cells differ], and the
// cells differ iff their planes 0 do.
inline uint64_t
dot_units(const uint64_t * a, const uint64_t * b, size_t units)
{
    uint64_t c = 0;
    for (size_t k = 0; k < units; k++) {
        const uint64_t a0 = a[2 * k], a1 = a[2 * k + 1];
        const uint64_t b0 = b[2 * k], b1 = b[2 * k + 1];
        const uint64_t nz = (a0 | a1) & (b0 | b1);
        c += popcount64(nz) + popcount64(nz & (a0 ^ b0));
    }
    return c % 3;
}

uint64_t dot(packmat_mat a, packmat_mat b)
{
    return dot_units(a.w, b.w, units_of(a));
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
    const uint64_t base = row_bit(m.ncols, i);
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
        const uint64_t   db = row_bit(ncols, i), ab = row_bit(ncols, j);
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
    const uint64_t base = row_bit(m.ncols, i);
    return (uint32_t)(first_cell(m.w, base + from, base + m.ncols) - base);
}

uint32_t position_last_nonzero_in_row(packmat_mat m, uint32_t i)
{
    const uint64_t base = row_bit(m.ncols, i);
    return (uint32_t)(last_cell_end(m.w, base, base + m.ncols) - base);
}

void swap_rows(packmat_mat m, uint32_t i, uint32_t j)
{
    if (i == j || m.ncols == 0)
        return;
    if (layout_rpw(CPW, m.ncols) > 1) {
        const uint64_t bi = row_bit(m.ncols, i);
        const uint64_t bj = row_bit(m.ncols, j);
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
    copy_cells(d.w, row_bit(d.ncols, i), a.w, row_bit(a.ncols, j), a.ncols);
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
        const uint64_t db = row_bit(d.ncols, index_at(drows, k));
        const uint64_t sb = row_bit(a.ncols, index_at(srows, k));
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

// The 8 x 8 bit matrix x, row i at bits 8 i, transposed (Hacker's
// Delight 7-3)
inline uint64_t transpose8(uint64_t x)
{
    uint64_t t = (x ^ (x >> 7)) & 0x00AA00AA00AA00AAull;
    x ^= t ^ (t << 7);
    t = (x ^ (x >> 14)) & 0x0000CCCC0000CCCCull;
    x ^= t ^ (t << 14);
    t = (x ^ (x >> 28)) & 0x00000000F0F0F0F0ull;
    return x ^ t ^ (t << 28);
}

// `rows` rows of n <= 8 bits from bits n i to bits 8 i, or back
inline uint64_t spread8(uint64_t x, uint32_t n, uint32_t rows)
{
    if (n == 8)
        return x;
    const uint64_t m = bit_range(0, n);
    uint64_t       y = 0;
    for (uint32_t i = 0; i < rows; i++)
        y |= ((x >> (n * i)) & m) << (8 * i);
    return y;
}

inline uint64_t gather8(uint64_t y, uint32_t n, uint32_t rows)
{
    if (n == 8)
        return y;
    const uint64_t m = bit_range(0, n);
    uint64_t       x = 0;
    for (uint32_t i = 0; i < rows; i++)
        x |= ((y >> (8 * i)) & m) << (n * i);
    return x;
}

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
    // a and d of at most 8 x 8 cells take one unit each
    if (nr <= 8 && nc <= 8) {
        for (unsigned q = 0; q < 2; q++)
            d.w[q] = gather8(transpose8(spread8(a.w[q], nc, nr)), nr, nc);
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
// stop. Each route counts on a copy of the poll, which stays in a
// register: through the reference, each tick was a load and a store
// (munk: v * M at 20, 20 entries, ... ns).
const size_t CHUNK = 64;

// Out of line: the short rows and the wide ones would cost the inlined
// rows of 1 to 4 units registers
#if defined(__GNUC__)
#define GF3_NOINLINE __attribute__((noinline))
#else
#define GF3_NOINLINE
#endif

// vec_mul for rows of b that share units, r to a unit. Walks the nonzero
// entries of v, so that a zero v costs its scan: with 64 u = h r + o,
// entry c of unit u of v is row (o + c) % r of unit h + (o + c) / r of b,
// and x / r = (x rinv) >> 16 for x < 128, rinv = ceil(2^16 / r). Two sums
// for alternate entries halve the chain of additions.
struct SharedRows {
    const uint64_t * w;
    uint64_t         mask;
    uint32_t         n, r, rinv;

    // row e < 128 of b from unit h on, negated where sgn is all ones
    void row(const uint64_t * bh,
             uint32_t         e,
             uint64_t         sgn,
             uint64_t &       y0,
             uint64_t &       y1) const
    {
        const uint32_t eh = (e * rinv) >> 16;
        const unsigned sh = (e - eh * r) * n;
        y0 = (bh[2 * eh] >> sh) & mask;
        y1 = (bh[2 * eh + 1] >> sh) & mask;
        negate_where(y0, y1, sgn);
    }
};

// r = 64 / n and rinv for n <= 32, without divisions
const uint8_t  SHARED_R[33] = { 0, 64, 32, 21, 16, 12, 10, 9, 8, 7, 6,
                                5, 5,  4,  4,  4,  4,  3,  3, 3, 3, 3,
                                2, 2,  2,  2,  2,  2,  2,  2, 2, 2, 2 };
const uint16_t SHARED_RINV[33] = { 0,     1024,  2048,  3121,  4096,  5462,
                                   6554,  7282,  8192,  9363,  10923, 13108,
                                   13108, 16384, 16384, 16384, 16384, 21846,
                                   21846, 21846, 21846, 21846, 32768, 32768,
                                   32768, 32768, 32768, 32768, 32768, 32768,
                                   32768, 32768, 32768 };

inline bool shared_vec_mul(
    uint64_t * d, const uint64_t * v, uint32_t k, packmat_mat b, Poll & p)
{
    SharedRows br;
    br.w = b.w;
    br.n = b.ncols;
    br.mask = bit_range(0, br.n);
    br.r = SHARED_R[br.n];
    br.rinv = SHARED_RINV[br.n];
    PACKMAT_ASSERT(br.n >= 1 && br.n <= CPW / 2 &&
                   br.r == layout_rpw(CPW, br.n) &&
                   br.rinv == (65535 + br.r) / br.r);
    const size_t vu = gf3_units(k);
    Poll         q = p;
    uint64_t     z0 = 0, z1 = 0, w0 = 0, w1 = 0;
    for (size_t u = 0; u < vu; u++) {
        const uint64_t v0 = v[2 * u], v1 = v[2 * u + 1];
        uint64_t       x = v0 | v1;
        if (x == 0)
            continue;
        const uint64_t   h = u == 0 ? 0 : 64 * (uint64_t)u / br.r;
        const uint32_t   o = (uint32_t)(64 * (uint64_t)u - h * br.r);
        const uint64_t * bh = b.w + 2 * h;
        uint64_t         entries = 0;
        while (x) {
            uint64_t       y0, y1;
            const unsigned c = ctz64(x);
            x &= x - 1;
            br.row(bh, o + c, 0 - ((v1 >> c) & 1), y0, y1);
            Gf3::add(z0, z1, z0, z1, y0, y1);
            entries++;
            if (x == 0)
                break;
            const unsigned c2 = ctz64(x);
            x &= x - 1;
            br.row(bh, o + c2, 0 - ((v1 >> c2) & 1), y0, y1);
            Gf3::add(w0, w1, w0, w1, y0, y1);
            entries++;
        }
        // a tick per unit of v keeps the poll's call out of the loop
        if (q.tick(2 * entries)) {
            p = q;
            return true;
        }
    }
    Gf3::add(z0, z1, z0, z1, w0, w1);
    Gf3::add(d[0], d[1], d[0], d[1], z0, z1);
    const bool stop = q.tick(2 + 2 * vu);
    p = q;
    return stop;
}

// shared_vec_mul for vec_mul; product calls it inline for v * M
GF3_NOINLINE bool vec_mul_shared(
    uint64_t * d, const uint64_t * v, uint32_t k, packmat_mat b, Poll & p)
{
    return shared_vec_mul(d, v, k, b, p);
}

// vec_mul for rows of W units, the sums in registers: each nonzero entry
// adds its row of b, for entry 2 with the planes swapped under a mask
template <unsigned W>
bool vec_mul_units(
    uint64_t * d, const uint64_t * v, uint32_t k, packmat_mat b, Poll & p)
{
    uint64_t     z[2 * W] = {};
    const size_t vu = gf3_units(k);
    for (size_t u = 0; u < vu; u++) {
        const uint64_t v0 = v[2 * u], v1 = v[2 * u + 1];
        for (uint64_t x = v0 | v1; x; x &= x - 1) {
            const unsigned   c = ctz64(x);
            const uint64_t   sgn = 0 - ((v1 >> c) & 1);
            const uint64_t * row = b.w + 2 * W * (64 * u + c);
            for (unsigned q = 0; q < W; q++) {
                uint64_t y0 = row[2 * q], y1 = row[2 * q + 1];
                negate_where(y0, y1, sgn);
                Gf3::add(z[2 * q], z[2 * q + 1], z[2 * q], z[2 * q + 1], y0,
                         y1);
            }
            if (p.tick(2 * W))
                return true;
        }
    }
    for (unsigned q = 0; q < W; q++)
        Gf3::add(d[2 * q], d[2 * q + 1], d[2 * q], d[2 * q + 1], z[2 * q],
                 z[2 * q + 1]);
    return p.tick(2 * (W + vu));
}

// vec_mul for rows of more than 4 units, by chunks; a zero v costs its
// scan
GF3_NOINLINE bool vec_mul_wide(
    uint64_t * d, const uint64_t * v, uint32_t k, packmat_mat b, Poll & p)
{
    const size_t s = layout_stride(CPW, b.ncols);
    const size_t vu = gf3_units(k);
    uint64_t     any = 0;
    for (size_t u = 0; u < 2 * vu; u++)
        any |= v[u];
    if (any == 0)
        return p.tick(2 * vu);
    Poll q = p;
    for (size_t w0 = 0; w0 < s; w0 += CHUNK) {
        const size_t cw = s - w0 < CHUNK ? s - w0 : CHUNK;
        uint64_t     acc[2][2 * CHUNK];
        memset(acc[0], 0, 2 * cw * sizeof(uint64_t));
        memset(acc[1], 0, 2 * cw * sizeof(uint64_t));
        for (size_t u = 0; u < vu; u++) {
            const uint64_t v0 = v[2 * u], v1 = v[2 * u + 1];
            for (uint64_t x = v0 | v1; x; x &= x - 1) {
                const unsigned   c = ctz64(x);
                const uint64_t * row = b.w + 2 * ((64 * u + c) * s + w0);
                uint64_t *       a = acc[(v1 >> c) & 1];
                Gf3::add_units(a, a, row, cw);
                if (q.tick(2 * cw)) {
                    p = q;
                    return true;
                }
            }
        }
        Gf3::sub_units(acc[0], acc[0], acc[1], cw);
        Gf3::add_units(d + 2 * w0, d + 2 * w0, acc[0], cw);
        if (q.tick(2 * (cw + vu))) {
            p = q;
            return true;
        }
    }
    p = q;
    return false;
}

bool vec_mul(
    uint64_t * d, const uint64_t * v, uint32_t k, packmat_mat b, Poll & p)
{
    const uint32_t n = b.ncols;
    if (n <= CPW / 2)
        return vec_mul_shared(d, v, k, b, p);
    switch (layout_stride(CPW, n)) {
    case 1:
        return vec_mul_units<1>(d, v, k, b, p);
    case 2:
        return vec_mul_units<2>(d, v, k, b, p);
    case 3:
        return vec_mul_units<3>(d, v, k, b, p);
    case 4:
        return vec_mul_units<4>(d, v, k, b, p);
    default:
        return vec_mul_wide(d, v, k, b, p);
    }
}

/****************************************************************************
**
**  Products whose factors both have at most 32 columns: their rows share
**  units. A group of g rows of a or d is a unit of g lanes of w =
**  max(a.ncols, b.ncols) bits, row l in lane l: the storage units of a
**  factor with w columns, else repacked. Bit t of each lane of a's planes,
**  spread over the low b.ncols bits of its lane, selects row t of b, copied
**  into every lane, or its negative, so a unit of d takes a.ncols steps
**  without branches (GF2's tiny_product on two planes).
*/

int tiny_product(packmat_mat d, packmat_mat a, packmat_mat b, Poll & p)
{
    const uint32_t k = a.ncols, n = b.ncols;
    const uint32_t w = k > n ? k : n;
    const uint32_t g = 64 / w;
    const uint64_t bmask = bit_range(0, n);
    // bit 0 of every lane
    const uint64_t lanes = bit_range(0, g * w) / bit_range(0, w);

    uint64_t    b0[32], b1[32];
    PlaneReader rb0(b, 0, 0), rb1(b, 1, 0);
    for (uint32_t t = 0; t < k; t++) {
        b0[t] = rb0.next() * lanes;
        b1[t] = rb1.next() * lanes;
    }

    PlaneReader ra0(a, 0, 0), ra1(a, 1, 0);
    PlaneWriter wd0(d, 0), wd1(d, 1);
    size_t      unit = 0;
    for (uint64_t i0 = 0; i0 < a.nrows; i0 += g, unit++) {
        const uint64_t left = a.nrows - i0;
        const uint32_t rows = left < g ? (uint32_t)left : g;
        uint64_t       x0 = 0, x1 = 0;
        if (k == w) {
            x0 = a.w[2 * unit];
            x1 = a.w[2 * unit + 1];
        }
        else
            for (uint32_t l = 0; l < rows; l++) {
                x0 |= ra0.next() << (l * w);
                x1 |= ra1.next() << (l * w);
            }

        uint64_t z0 = 0, z1 = 0;
        for (uint32_t t = 0; t < k; t++) {
            const uint64_t m1 = ((x0 >> t) & lanes) * bmask;
            const uint64_t m2 = ((x1 >> t) & lanes) * bmask;
            Gf3::add(z0, z1, z0, z1, (m1 & b0[t]) | (m2 & b1[t]),
                     (m1 & b1[t]) | (m2 & b0[t]));
        }

        if (n == w) {
            d.w[2 * unit] = z0;
            d.w[2 * unit + 1] = z1;
        }
        else
            for (uint32_t l = 0; l < rows; l++) {
                wd0.put((z0 >> (l * w)) & bmask);
                wd1.put((z1 >> (l * w)) & bmask);
            }
        // a unit a step, and repacked rows
        if (p.tick(2 * (1 + k + (k == n ? 0 : rows)))) {
            zero(d);
            return PACKMAT_INTERRUPTED;
        }
    }
    wd0.flush();
    wd1.flush();
    return PACKMAT_OK;
}

/****************************************************************************
**
**  Products by greasing: rows of a and b at units. For each group of l
**  rows of b, a table of their 3^l combinations, each entry one addition
**  from an earlier one; each row of d adds the entries that its cells of a
**  select, g tables per pass over the rows of d. Columns go by slices of
**  units, so that the tables fit in GREASE_WORDS of scratch. Ticks: the
**  words of the tables built, then per row of a its words added, or 1.
*/

}    // namespace

uint32_t gf3_mul_route_override = 0;
uint32_t gf3_grease_override[3] = { 0, 0, 0 };

namespace {

const size_t   GREASE_WORDS = ((size_t)256 << 10) / sizeof(uint64_t);
const unsigned GREASE_L_MAX = 6;
const unsigned GREASE_G_MAX = 4;

struct GreasePlan {
    unsigned l, g;     // rows of b per table, tables per pass
    uint32_t e;        // 3^l
    size_t   slice;    // units of a table entry
};

// Measured on munk (WP19): tables of 3 rows of b, 4 from 128 rows of a on;
// 4 tables a pass
GreasePlan grease_plan(uint32_t m, uint32_t k, uint32_t n)
{
    GreasePlan g;
    g.l = m >= 128 ? 4 : 3;
    if (g.l > k)
        g.l = k;
    if (gf3_grease_override[0])
        g.l = gf3_grease_override[0] < GREASE_L_MAX ? gf3_grease_override[0]
                                                    : GREASE_L_MAX;
    g.e = 1;
    for (unsigned t = 0; t < g.l; t++)
        g.e *= 3;
    const uint32_t groups = (k + g.l - 1) / g.l;
    const uint32_t o = gf3_grease_override[1];
    g.g = o ? (o < GREASE_G_MAX ? o : GREASE_G_MAX) : 4;
    // tables of entries of a unit at least
    while (g.g > 1 && (g.g > groups || 2 * (size_t)g.g * g.e > GREASE_WORDS))
        g.g--;
    const size_t width = layout_stride(CPW, n);
    g.slice = GREASE_WORDS / (2 * (size_t)g.g * g.e);
    if (gf3_grease_override[2] && gf3_grease_override[2] < g.slice)
        g.slice = gf3_grease_override[2];
    if (g.slice > width)
        g.slice = width;
    return g;
}

size_t grease_scratch(uint32_t m, uint32_t k, uint32_t n)
{
    const GreasePlan g = grease_plan(m, k, n);
    return 2 * (size_t)g.g * g.e * g.slice * sizeof(uint64_t);
}

// Table T of the combinations of the `len` rows of b from row r on, units
// [o, o + w)
inline void grease_table(uint64_t *  T,
                         packmat_mat b,
                         size_t      sb,
                         uint32_t    r,
                         unsigned    len,
                         size_t      o,
                         size_t      w)
{
    memset(T, 0, 2 * w * sizeof(uint64_t));
    for (uint32_t y = 0, base = 1; y < len; y++, base *= 3) {
        const uint64_t * row = b.w + (size_t)(r + y) * sb + 2 * o;
        for (uint32_t x = base; x < 3 * base; x++)
            Gf3::add_units(T + (size_t)x * 2 * w,
                           T + (size_t)(x - base) * 2 * w, row, w);
    }
}

// Rows of d, units [o, o + w), += the entries of G tables at T[t] that the
// cells [c[t], c[t] + len[t]) of each row of a select
template <unsigned G>
bool grease_rows(packmat_mat        d,
                 packmat_mat        a,
                 size_t             sd,
                 size_t             sa,
                 uint64_t * const * T,
                 const uint32_t *   c,
                 const unsigned *   len,
                 size_t             o,
                 size_t             w,
                 Poll &             pp)
{
    Poll p = pp;
    for (uint32_t i = 0; i < a.nrows; i++) {
        const uint64_t * ai = a.w + (size_t)i * sa;
        const uint64_t * s[G];
        bool             any = false;
        for (unsigned t = 0; t < G; t++) {
            const uint32_t x = gf3_digits(ai, c[t], len[t]);
            any = any || x != 0;
            s[t] = T[t] + (size_t)x * 2 * w;
        }
        if (!any) {
            if (p.tick(1)) {
                pp = p;
                return true;
            }
            continue;
        }
        uint64_t * di = d.w + (size_t)i * sd + 2 * o;
        for (size_t q = 0; q < 2 * w; q += 2) {
            uint64_t y0 = di[q], y1 = di[q + 1];
            for (unsigned t = 0; t < G; t++)
                Gf3::add(y0, y1, y0, y1, s[t][q], s[t][q + 1]);
            di[q] = y0;
            di[q + 1] = y1;
        }
        if (p.tick(2 * (uint64_t)G * w)) {
            pp = p;
            return true;
        }
    }
    pp = p;
    return false;
}

bool grease_pass(unsigned           cnt,
                 packmat_mat        d,
                 packmat_mat        a,
                 size_t             sd,
                 size_t             sa,
                 uint64_t * const * T,
                 const uint32_t *   c,
                 const unsigned *   len,
                 size_t             o,
                 size_t             w,
                 Poll &             p)
{
    switch (cnt) {
    case 1:
        return grease_rows<1>(d, a, sd, sa, T, c, len, o, w, p);
    case 2:
        return grease_rows<2>(d, a, sd, sa, T, c, len, o, w, p);
    case 3:
        return grease_rows<3>(d, a, sd, sa, T, c, len, o, w, p);
    default:
        return grease_rows<4>(d, a, sd, sa, T, c, len, o, w, p);
    }
}

int grease_product(
    packmat_mat d, packmat_mat a, packmat_mat b, void * scratch, Poll & p)
{
    const uint32_t   m = a.nrows, k = a.ncols, n = b.ncols;
    const GreasePlan g = grease_plan(m, k, n);
    const size_t     sa = 2 * layout_stride(CPW, k);
    const size_t     sb = 2 * layout_stride(CPW, n), sd = sb;
    const size_t     width = sb / 2;
    const uint32_t   groups = (k + g.l - 1) / g.l;
    uint64_t * const tab = static_cast<uint64_t *>(scratch);
    for (size_t o = 0; o < width; o += g.slice) {
        const size_t w = width - o < g.slice ? width - o : g.slice;
        for (uint32_t g0 = 0; g0 < groups; g0 += g.g) {
            const unsigned cnt = groups - g0 < g.g ? groups - g0 : g.g;
            uint64_t *     T[GREASE_G_MAX];
            uint32_t       c[GREASE_G_MAX];
            unsigned       len[GREASE_G_MAX];
            uint64_t       built = 0;
            for (unsigned t = 0; t < cnt; t++) {
                c[t] = (g0 + t) * g.l;
                len[t] = k - c[t] < g.l ? k - c[t] : g.l;
                T[t] = tab + (size_t)t * g.e * 2 * w;
                grease_table(T[t], b, sb, c[t], len[t], o, w);
                built += (uint64_t)g.e * 2 * w;
            }
            if (p.tick(built))
                return PACKMAT_INTERRUPTED;
            if (grease_pass(cnt, d, a, sd, sa, T, c, len, o, w, p))
                return PACKMAT_INTERRUPTED;
        }
    }
    return PACKMAT_OK;
}

/****************************************************************************
**
**  Routes by shape (gf3_mul_route): tiny for factors of at most 32
**  columns and more than one row of a; greasing for rows of a and b at
**  units from GREASE_MIN rows of a on (munk, WP19); else row by row as v *
**  b.
*/

enum Route { ROUTE_RULE, ROUTE_ROWS, ROUTE_TINY, ROUTE_GREASE };

const uint32_t GREASE_MIN = 24;

Route gf3_mul_route(uint32_t m, uint32_t k, uint32_t n)
{
    const bool  tiny = m > 1 && k <= CPW / 2 && n <= CPW / 2;
    const bool  grease = k > CPW / 2 && n > CPW / 2;
    const Route o = (Route)gf3_mul_route_override;
    if ((o == ROUTE_TINY && tiny) || (o == ROUTE_GREASE && grease) ||
        o == ROUTE_ROWS)
        return o;
    if (tiny)
        return ROUTE_TINY;
    if (grease && m >= GREASE_MIN)
        return ROUTE_GREASE;
    return ROUTE_ROWS;
}

}    // namespace

uint32_t gf3_mul_route_of(uint32_t m, uint32_t k, uint32_t n)
{
    return gf3_mul_route(m, k, n);
}

namespace {

size_t mul_scratch(const packmat_field *, uint32_t m, uint32_t k, uint32_t n)
{
    if (m == 0 || k == 0 || n == 0 || gf3_mul_route(m, k, n) != ROUTE_GREASE)
        return 0;
    return grease_scratch(m, k, n);
}

// Row by row as v * b; a row of a or d that shares a unit is a unit of its
// own here
int rows_product(packmat_mat d, packmat_mat a, packmat_mat b, Poll & p)
{
    const uint32_t m = a.nrows, k = a.ncols, n = b.ncols;
    // a single row starts at the first unit, as if it shared none; so v *
    // M takes no division here, and vec_mul one call, which is inlined
    const bool     ashared = m > 1 && layout_rpw(CPW, k) > 1;
    const bool     dshared = m > 1 && layout_rpw(CPW, n) > 1;
    const size_t   sa = 2 * layout_stride(CPW, k),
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

int product(packmat_mat  d,
            packmat_mat  a,
            packmat_mat  b,
            void *       scratch,
            packmat_poll poll,
            void *       data)
{
    const uint32_t m = a.nrows, k = a.ncols, n = b.ncols;
    // v * M on rows that share units, which gf3_mul_route sends to the rows
    // route: without its divisions and calls
    if (m == 1 && n >= 1 && n <= CPW / 2) {
        d.w[0] = d.w[1] = 0;
        Poll p(poll, data);
        if (p.tick(2))
            return PACKMAT_INTERRUPTED;
        if (k == 0)
            return PACKMAT_OK;
        return shared_vec_mul(d.w, a.w, k, b, p) ? PACKMAT_INTERRUPTED
                                                 : PACKMAT_OK;
    }
    const size_t dw = words_of(d);
    if (dw)
        memset(d.w, 0, dw * sizeof(uint64_t));
    Poll p(poll, data);
    if (p.tick(dw))
        return PACKMAT_INTERRUPTED;
    if (m == 0 || k == 0 || n == 0)
        return PACKMAT_OK;
    switch (gf3_mul_route(m, k, n)) {
    case ROUTE_TINY:
        return tiny_product(d, a, b, p);
    case ROUTE_GREASE:
        return grease_product(d, a, b, scratch, p);
    default:
        return rows_product(d, a, b, p);
    }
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
    const uint32_t r = layout_rpw(CPW, nc);
    if (r > 1) {
        // row l of unit u of m, i = u r + l, against v's only unit
        const uint64_t mask = bit_range(0, nc);
        const uint64_t v0 = v.w[0], vn = v.w[0] | v.w[1];
        uint64_t       w0 = 0, w1 = 0;
        for (uint64_t i0 = 0, u = 0; i0 < nr; i0 += r, u++) {
            const uint64_t a0 = m.w[2 * u], a1 = m.w[2 * u + 1];
            for (uint32_t l = 0; l < r && i0 + l < nr; l++) {
                const uint64_t i = i0 + l;
                const uint64_t r0 = (a0 >> (l * nc)) & mask;
                const uint64_t r1 = (a1 >> (l * nc)) & mask;
                const uint64_t nz = (r0 | r1) & vn;
                const uint64_t x =
                    (popcount64(nz) + popcount64(nz & (r0 ^ v0))) % 3;
                w0 |= (x & 1) << (i % 64);
                w1 |= (x >> 1) << (i % 64);
                if (i % 64 == 63) {
                    d.w[2 * (i / 64)] = w0;
                    d.w[2 * (i / 64) + 1] = w1;
                    w0 = w1 = 0;
                }
                // a stop leaves d's unit as it was, also a valid object
                if (p.tick(3))
                    return PACKMAT_INTERRUPTED;
            }
        }
        if (nr % 64) {
            d.w[2 * (nr / 64)] = w0;
            d.w[2 * (nr / 64) + 1] = w1;
        }
        return PACKMAT_OK;
    }
    const size_t s = layout_stride(CPW, nc);
    for (uint64_t i0 = 0; i0 < nr; i0 += 64) {
        const uint64_t i1 = nr - i0 < 64 ? nr : i0 + 64;
        uint64_t       w0 = 0, w1 = 0;
        for (uint64_t i = i0; i < i1; i++) {
            const uint64_t x = dot_units(m.w + 2 * (size_t)i * s, v.w, s);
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
