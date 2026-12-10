/****************************************************************************
**
**  This file is part of GAP, a system for computational discrete algebra.
**
**  Copyright of GAP belongs to its developers, whose names are too numerous
**  to list here. Please refer to the COPYRIGHT file for details.
**
**  SPDX-License-Identifier: GPL-2.0-or-later
**
**  Elimination of the kind PK on its words, with Four Russians tables:
**  packmat_echelon for rows that start at words, and rank, determinant and
**  inverse, which copy rows that share words (at most 8 columns) into rows
**  of a word each. packmat_echelon on shared rows takes echelon.cc's code;
**  rank, determinant and inverse of rows of at most 4 words go row by row
**  (Narrow), the inverse of 65 to 175 rows through M8 cells.
**
**  A block holds the pivots of up to g l consecutive columns c0, c0 + 1, ....
**  The block's pivot rows so far are reduced among themselves: 1 at their own
**  pivot column, 0 at the block's other ones. So the entry of a row at column
**  c0 + b, reduced by them as echelon.cc would, is its entry minus its
**  entries at the earlier pivot columns times theirs at c0 + b; the search
**  reads cells only. The row it finds is swapped up, reduced by the pivot
**  rows, normed, and reduces them in turn. Then each l pivot rows fill a
**  table of all their p^l combinations, and every row that echelon.cc would
**  clear subtracts the entries that its entries z at the pivot columns
**  select, in one pass over the row:
**
**      row i:  | ... | z0 z1 | z2 z3 | ... |
**                     c0
**      row i -= T0[z0 + p z1] + T1[z2 + p z3]
**
**  That is the only combination of the pivot rows that clears those
**  columns, so every row, transformation included, ends as in echelon.cc.
**  Without PACKMAT_ECHELON_REDUCED, the pivot rows then return to the form
**  echelon.cc leaves them in. A table larger than the scratch goes by
**  slices of words, the slice of the pivot columns last, so that every
**  slice can read z.
**
**  The inverse is Gauss-Jordan in place as generic_invert: the pivot rows
**  of a block become A^-1 at the pivot columns, A the block of the raw
**  pivot rows there, and A^-1 times themselves elsewhere (P), and every
**  other row, zeroed at the pivot columns, subtracts z P.
**
**  Polls: a search ticks 1 per row it reads, a row operation its words, a
**  table its entries times its words, a row of the bulk its words times its
**  tables, or 1. A stop lands between whole row operations, after a search
**  step or after the bulk of a block; with ECHELON_STOP_ANYWHERE, and in
**  the inverse, at once.
*/

#include "pk.h"

namespace packmat {

uint32_t pk_elim_override[3] = { 0, 0, 0 };

namespace {

const size_t   TABLE_WORDS = ((size_t)256 << 10) / sizeof(uint64_t);
const unsigned BITS_MAX = 6;
const unsigned TABLES_MAX = 4;
const unsigned BLOCK_MAX = BITS_MAX * TABLES_MAX;
const uint32_t CPW = Pk::CPW;

inline uint32_t power(uint64_t p, unsigned l)
{
    uint32_t q = 1;
    while (l-- > 0)
        q *= (uint32_t)p;
    return q;
}

// Pivot rows per table for blocks that update `rows` rows, measured on
// munk (WP18): larger tables pay only for many rows, later for p = 7, whose
// tables are larger
inline unsigned table_bits(uint64_t p, uint64_t rows)
{
    if (p == 5)
        return rows < 20 ? 1 : rows < 400 ? 2 : 3;
    return rows < 40 ? 1 : rows < 2000 ? 2 : 3;
}

// The plan of a call whose blocks update at most `rows` rows and that
// finds at most `most` pivots: L, the most pivot rows per table, and g
// tables per block, no more than the pivots fill, with entries of at least
// the words that a block's pivot columns span
struct Plan {
    unsigned L, g;

    Plan(uint64_t p, uint64_t rows, uint64_t most)
        : L(table_bits(p, rows)), g(2)
    {
        if (pk_elim_override[0])
            L = pk_elim_override[0] < BITS_MAX ? pk_elim_override[0]
                                               : BITS_MAX;
        while (L > 1 && 2 * (uint64_t)power(p, L) > TABLE_WORDS)
            L--;
        if (pk_elim_override[1])
            g = pk_elim_override[1] < TABLES_MAX ? pk_elim_override[1]
                                                 : TABLES_MAX;
        while (g > 1 &&
               ((uint64_t)(g - 1) * L >= most ||
                (uint64_t)g * power(p, L) * ((g * L + 14) / CPW + 1) >
                    TABLE_WORDS))
            g--;
    }

    // Pivot rows per table of a block that updates `rows` rows
    unsigned bits(uint64_t p, uint64_t rows) const
    {
        if (pk_elim_override[0])
            return L;
        const unsigned l = table_bits(p, rows);
        return l < L ? l : L;
    }
};

// Words of the tables of a plan on rows of `width` words: g tables of full
// rows, or what TABLE_WORDS holds
size_t table_words(uint64_t p, const Plan & plan, size_t width)
{
    const size_t e = (size_t)plan.g * power(p, plan.L);
    return e * width <= TABLE_WORDS ? e * width : TABLE_WORDS / e * e;
}

// Words per row in the elimination: rows of a word or more each
inline size_t row_words(uint32_t ncols)
{
    return pk_words(CPW, ncols);
}

inline uint64_t cell(const uint64_t * row, uint32_t j)
{
    return (row[j / CPW] >> (j % CPW * Pk::B)) & Pk::MASK;
}

inline void set_cell(uint64_t * row, uint32_t j, uint64_t x)
{
    uint64_t &     w = row[j / CPW];
    const unsigned s = j % CPW * Pk::B;
    w = (w & ~(Pk::MASK << s)) | x << s;
}

// Rows of s words each from w on
struct Rows {
    uint64_t * w;
    size_t     s;

    uint64_t * row(uint32_t i) const
    {
        return w + (size_t)i * s;
    }
};

struct Elim {
    const packmat_field f;
    const SmallMod      mod;
    const uint64_t      p;
    Rows                m, t;    // t.w = 0 without a transformation
    const uint32_t      nr, nc;
    uint64_t * const    tab;
    const size_t        tab_words;
    const Plan &        plan;
    Poll                poll;
    bool                anywhere, stop;

    // the block: pivot rows r, ..., r + b - 1 at columns c0, ..., c0 + b - 1,
    // in tables of l; U, the window of each pivot row as it became one
    uint32_t r, c0, b;
    unsigned l;
    uint8_t  U[BLOCK_MAX][BLOCK_MAX];

    Elim(const packmat_field & ff,
         Rows                  mm,
         uint32_t              nrows,
         uint32_t              ncols,
         Rows                  tt,
         void *                scratch,
         size_t                words,
         const Plan &          pl,
         Poll &                pp)
        : f(ff), mod(ff.n), p(ff.n), m(mm), t(tt), nr(nrows), nc(ncols),
          tab(static_cast<uint64_t *>(scratch)), tab_words(words), plan(pl),
          poll(pp), anywhere(false), stop(false), r(0), c0(0), b(0), l(1)
    {
    }

    // Count w word operations; true if the caller must stop now. Without
    // `anywhere` a stop waits for the caller's next whole row operation.
    bool tick(uint64_t w)
    {
        if (!stop && poll.tick(w))
            stop = true;
        return stop && anywhere;
    }

    void swap(uint32_t i, uint32_t j)
    {
        uint64_t *ri = m.row(i), *rj = m.row(j);
        for (size_t k = 0; k < m.s; k++) {
            const uint64_t x = ri[k];
            ri[k] = rj[k];
            rj[k] = x;
        }
        if (!t.w)
            return;
        ri = t.row(i);
        rj = t.row(j);
        for (size_t k = 0; k < t.s; k++) {
            const uint64_t x = ri[k];
            ri[k] = rj[k];
            rj[k] = x;
        }
    }

    // d += c a, or d = c d, on n words; short rows inline
    void addmul_words(uint64_t *         d,
                      const uint64_t *   a,
                      size_t             n,
                      const Pk::Scalar & c) const
    {
        const packmat_field g = f;
        if (n > 4) {
            Pk::addmul_words(g, d, a, n, c);
            return;
        }
        for (size_t k = 0; k < n; k++)
            d[k] = Pk::addmul(g, d[k], a[k], c);
    }

    void mul_words(uint64_t * d, size_t n, const Pk::Scalar & c) const
    {
        const packmat_field g = f;
        if (n > 4) {
            Pk::mul_words(g, d, d, n, c);
            return;
        }
        for (size_t k = 0; k < n; k++)
            d[k] = Pk::mul(g, d[k], c);
    }

    // Row d += s row a, in m from word lo on and in all of t; true if the
    // caller must stop now
    bool addmul(uint32_t d, uint32_t a, uint64_t s, size_t lo)
    {
        const Pk::Scalar c = Pk::scalar(f, s);
        addmul_words(m.row(d) + lo, m.row(a) + lo, m.s - lo, c);
        if (t.w)
            addmul_words(t.row(d), t.row(a), t.s, c);
        return tick(m.s - lo + (t.w ? t.s : 0));
    }

    bool scale(uint32_t d, uint64_t s, size_t lo)
    {
        const Pk::Scalar c = Pk::scalar(f, s);
        mul_words(m.row(d) + lo, m.s - lo, c);
        if (t.w)
            mul_words(t.row(d), t.s, c);
        return tick(m.s - lo + (t.w ? t.s : 0));
    }

    // Row i at column c0 + b reduced by the pivot rows, whose cells there
    // are q
    uint64_t reduced_entry(uint32_t i, const uint64_t * q) const
    {
        const uint64_t * ri = m.row(i);
        uint64_t         v = cell(ri, c0 + b);
        for (uint32_t x = 0; x < b; x++)
            v += (p - cell(ri, c0 + x)) * q[x];
        return mod(v);
    }

    // The first row from r + b on whose reduced entry at c0 + b is nonzero,
    // and that entry in *v; nr if none, -1 if the caller must stop now
    int64_t search(uint64_t * v)
    {
        uint64_t q[BLOCK_MAX];
        for (uint32_t x = 0; x < b; x++)
            q[x] = cell(m.row(r + x), c0 + b);
        for (uint32_t i = r + b; i < nr; i++) {
            *v = reduced_entry(i, q);
            if (tick(1))
                return -1;
            if (*v)
                return i;
        }
        return nr;
    }

    // Row r + b, of reduced entry v at c0 + b, becomes pivot b: reduced by
    // the pivot rows, normed, and they by it, in m from word lo on. With
    // `record`, its window of w cells goes to U[b]. With `inverse`, as
    // Gauss-Jordan in place. True if the caller must stop now.
    bool
    add_pivot(uint64_t v, size_t lo, uint32_t w, bool record, bool inverse)
    {
        const uint32_t R = r + b, j = c0 + b;
        uint64_t *     row = m.row(R);
        uint64_t       z[BLOCK_MAX];
        for (uint32_t x = 0; x < b; x++) {
            z[x] = cell(row, c0 + x);
            if (inverse)
                set_cell(row, c0 + x, 0);
        }
        for (uint32_t x = 0; x < b; x++)
            if (z[x] && addmul(R, r + x, p - z[x], lo))
                return true;
        uint64_t  inv = 0;
        const int unit = mod_inv(f, v, &inv);
        PACKMAT_ASSERT(unit == PACKMAT_OK && cell(row, j) == v);
        (void)unit;
        if (inverse)
            set_cell(row, j, 1);
        if (inv != 1 && scale(R, inv, lo))
            return true;
        if (record)
            for (uint32_t y = 0; y < w; y++)
                U[b][y] = (uint8_t)cell(row, c0 + y);
        for (uint32_t x = 0; x < b; x++) {
            uint64_t *     px = m.row(r + x);
            const uint64_t y = cell(px, j);
            if (y == 0)
                continue;
            if (inverse)
                set_cell(px, j, 0);
            if (addmul(r + x, R, p - y, lo))
                return true;
        }
        b++;
        return false;
    }

    // The pivot rows from the reduced form back to echelon.cc's: row x +=
    // its entries in U at the later pivot columns times those rows
    bool restore(size_t lo)
    {
        for (uint32_t x = 0; x < b; x++)
            for (uint32_t y = x + 1; y < b; y++)
                if (U[x][y] && addmul(r + x, r + y, U[x][y], lo))
                    return true;
        return false;
    }

    // Rows from `from` on but the pivot rows, words [o, o + n) of their
    // rows in x, += the entries of the G tables at tab, e words apart,
    // that their cells at the pivot columns select; with `zero`, those
    // cells are zeroed first
    template <unsigned G, bool EX>
    bool rows_pass(const Rows & x,
                   size_t       o,
                   size_t       n,
                   size_t       e,
                   uint32_t     from,
                   bool         zero)
    {
        const packmat_field g = f;
        for (uint32_t i = from; i < nr; i++) {
            if (i == r) {
                i += b - 1;
                continue;
            }
            uint64_t *       mi = m.row(i);
            const uint64_t * s[G];
            bool             any = false;
            for (unsigned y = 0; y < G; y++) {
                const uint32_t c = y * l;
                const uint32_t z =
                    pk_digits(p, mi, c0 + c, b - c < l ? b - c : l);
                any = any || z != 0;
                s[y] = tab + y * e + (size_t)z * n;
            }
            if (!any) {
                if (tick(1))
                    return true;
                continue;
            }
            if (zero)
                for (uint32_t y = 0; y < b; y++)
                    set_cell(mi, c0 + y, 0);
            uint64_t * d = x.row(i) + o;
            for (size_t k = 0; k < n; k++) {
                uint64_t w = d[k];
                for (unsigned y = 0; y < G; y++)
                    w = EX ? Pk::add_excess7(w, s[y][k])
                           : Pk::add(g, w, s[y][k]);
                d[k] = w;
            }
            if (tick((uint64_t)G * n))
                return true;
        }
        return false;
    }

    // Words [o, o + n) of the rows of x: the tables of the negated
    // combinations of the pivot rows, for p = 7 in excess form
    // (Pk::add_excess7), then the rows pass. True if the caller must stop
    // now.
    bool slice(const Rows & x, size_t o, size_t n, uint32_t from, bool zero)
    {
        const packmat_field g = f;
        const unsigned      cnt = (b + l - 1) / l;
        const size_t        e = (size_t)power(p, l) * n;
        PACKMAT_ASSERT(cnt * e <= tab_words);
        const bool ex = p == 7;
        for (unsigned y = 0; y < cnt; y++) {
            uint64_t * T = tab + y * e;
            for (size_t k = 0; k < n; k++)
                T[k] = ex ? Pk::LOW : 0;
            const uint32_t len = b - y * l < l ? b - y * l : l;
            for (uint32_t q = 0, base = 1; q < len;
                 q++, base *= (uint32_t)p) {
                const uint64_t * row = x.row(r + y * l + q) + o;
                for (uint32_t z = base; z < base * p; z++) {
                    uint64_t *       d = T + (size_t)z * n;
                    const uint64_t * s = T + (size_t)(z - base) * n;
                    if (ex)
                        for (size_t k = 0; k < n; k++)
                            d[k] =
                                Pk::sub(g, s[k] - Pk::LOW, row[k]) + Pk::LOW;
                    else
                        for (size_t k = 0; k < n; k++)
                            d[k] = Pk::sub(g, s[k], row[k]);
                }
            }
        }
        if (tick(cnt * e))
            return true;
        return ex ? pass<true>(cnt, x, o, n, e, from, zero)
                  : pass<false>(cnt, x, o, n, e, from, zero);
    }

    template <bool EX>
    bool pass(unsigned     cnt,
              const Rows & x,
              size_t       o,
              size_t       n,
              size_t       e,
              uint32_t     from,
              bool         zero)
    {
        switch (cnt) {
        case 1:
            return rows_pass<1, EX>(x, o, n, e, from, zero);
        case 2:
            return rows_pass<2, EX>(x, o, n, e, from, zero);
        case 3:
            return rows_pass<3, EX>(x, o, n, e, from, zero);
        default:
            return rows_pass<4, EX>(x, o, n, e, from, zero);
        }
    }

    // Words [lo, hi) of the rows of x by slices of at most sl words
    bool
    slices(const Rows & x, size_t lo, size_t hi, size_t sl, uint32_t from)
    {
        for (size_t o = lo; o < hi; o += sl)
            if (slice(x, o, hi - o < sl ? hi - o : sl, from, false))
                return true;
        return false;
    }

    // The bulk of a block: every row from `from` on but the pivot rows
    // subtracts its combination of them, in m from word lo on and in t,
    // the slice of the pivot columns last; with `inverse`, zeroed at the
    // pivot columns first. True if the caller must stop now.
    bool bulk(uint32_t from, size_t lo, bool inverse)
    {
        const size_t sl = tab_words / ((b + l - 1) / l * (size_t)power(p, l));
        const size_t w0 = c0 / CPW;
        const size_t ww = m.s - w0 < sl ? m.s - w0 : sl;    // window slice
        PACKMAT_ASSERT((c0 + b - 1) / CPW < w0 + ww);
        if (t.w && slices(t, 0, t.s, sl, from))
            return true;
        if (slices(m, lo, w0, sl, from) || slices(m, w0 + ww, m.s, sl, from))
            return true;
        return slice(m, w0, ww, from, inverse);
    }

    int echelon(unsigned   flags,
                uint32_t * pivots,
                uint32_t * rank,
                uint64_t * det)
    {
        const bool reduced = flags & PACKMAT_ECHELON_REDUCED;
        anywhere = flags & ECHELON_STOP_ANYWHERE;
        // rank and determinant need neither the reduced nor the final
        // form of the pivot rows
        const bool keep = !anywhere || t.w || pivots;
        uint64_t   d = 1;
        bool       odd = false;
        r = 0;
        for (uint32_t c = 0; c < nc && r < nr;) {
            c0 = c;
            l = plan.bits(p, reduced ? nr : nr - r);
            const uint32_t W = nc - c0 < plan.g * l ? nc - c0 : plan.g * l;
            const size_t   lo = c0 / CPW;
            bool           gap = false;
            b = 0;
            while (b < W && r + b < nr) {
                uint64_t      v = 0;
                const int64_t i = search(&v);
                if (i < 0 || stop)
                    return PACKMAT_INTERRUPTED;
                if (i == nr) {
                    if (flags & ECHELON_STOP_SINGULAR)
                        return PACKMAT_SINGULAR;
                    gap = true;
                    break;
                }
                if (i != r + b) {
                    swap((uint32_t)i, r + b);
                    odd = !odd;
                }
                d = mod(d * v);
                if (pivots)
                    pivots[r + b] = c0 + b;
                if (add_pivot(v, lo, W, keep && !reduced, false))
                    return PACKMAT_INTERRUPTED;
            }
            if (b > 0) {
                if (bulk(reduced ? 0 : r + b, lo, false))
                    return PACKMAT_INTERRUPTED;
                if (!reduced && keep && restore(lo))
                    return PACKMAT_INTERRUPTED;
                if (stop)
                    return PACKMAT_INTERRUPTED;
            }
            r += b;
            c = c0 + b + (gap ? 1 : 0);
        }
        if (rank)
            *rank = r;
        if (det)
            *det = r < nr ? 0 : odd ? mod_neg(f, d) : d;
        return PACKMAT_OK;
    }

    // In place, as generic_invert; the column swaps are the caller's
    int invert(uint32_t * perm)
    {
        anywhere = true;
        const uint32_t n = nr;
        l = plan.bits(p, n);
        for (uint32_t k = 0; k < n; k += b) {
            r = c0 = k;
            const uint32_t W = n - k < plan.g * l ? n - k : plan.g * l;
            b = 0;
            while (b < W) {
                uint64_t      v = 0;
                const int64_t i = search(&v);
                if (i < 0)
                    return PACKMAT_INTERRUPTED;
                if (i == n)
                    return PACKMAT_SINGULAR;
                perm[k + b] = (uint32_t)i;
                if (i != k + b)
                    swap((uint32_t)i, k + b);
                if (add_pivot(v, 0, W, false, true))
                    return PACKMAT_INTERRUPTED;
            }
            if (bulk(0, 0, true))
                return PACKMAT_INTERRUPTED;
        }
        return PACKMAT_OK;
    }
};

/****************************************************************************
**
**  Rows of at most NARROW_WORDS words: rank, determinant and inverse row by
**  row, as
**  generic_echelon and generic_invert, with a table of the negated
**  multiples of each pivot row, so that clearing a row is one addition
**  per word; the polls of Elim with one pivot per block.
*/

const uint32_t NARROW_WORDS = 8;

// Rows of at most this many words take the narrow code
const size_t narrow_words = 4;

template <unsigned W>
struct Narrow {
    const packmat_field f;
    const SmallMod      mod;
    const uint64_t      p;
    const Rows          m;
    const uint32_t      nr, nc;
    Poll                poll;
    uint64_t            T[8][W];

    Narrow(
        const packmat_field & ff, Rows mm, uint32_t r, uint32_t c, Poll & pp)
        : f(ff), mod(ff.n), p(ff.n), m(mm), nr(r), nc(c), poll(pp)
    {
    }

    void swap(uint32_t i, uint32_t j)
    {
        uint64_t *ri = m.row(i), *rj = m.row(j);
        for (unsigned k = 0; k < W; k++) {
            const uint64_t x = ri[k];
            ri[k] = rj[k];
            rj[k] = x;
        }
    }

    // The first row from r on with a nonzero cell at column c, its cell in
    // *v; nr if none, -1 if the caller must stop
    int64_t search(uint32_t r, uint32_t c, uint64_t * v)
    {
        for (uint32_t i = r; i < nr; i++) {
            *v = cell(m.row(i), c);
            if (poll.tick(1))
                return -1;
            if (*v)
                return i;
        }
        return nr;
    }

    // Row r times the inverse of v, words [lo, W), then T[z] = -z row r
    bool pivot(uint32_t r, uint64_t v, unsigned lo)
    {
        uint64_t * row = m.row(r);
        uint64_t   inv = 0;
        const int  unit = mod_inv(f, v, &inv);
        PACKMAT_ASSERT(unit == PACKMAT_OK);
        (void)unit;
        const packmat_field g = f;
        if (inv != 1) {
            const Pk::Scalar s = Pk::scalar(g, inv);
            for (unsigned k = lo; k < W; k++)
                row[k] = Pk::mul(g, row[k], s);
            if (poll.tick(W - lo))
                return true;
        }
        for (unsigned k = lo; k < W; k++)
            T[0][k] = 0;
        for (uint64_t z = 1; z < g.n; z++)
            for (unsigned k = lo; k < W; k++)
                T[z][k] = Pk::sub(g, T[z - 1][k], row[k]);
        return poll.tick(g.n * (W - lo));
    }

    // Row i += T[z], z its cell at column c, words [lo, W); with `zero`,
    // that cell is zeroed first
    bool clear(uint32_t i, uint32_t c, unsigned lo, bool zero)
    {
        uint64_t *     x = m.row(i);
        const uint64_t z = cell(x, c);
        if (z == 0)
            return poll.tick(1);
        if (zero)
            set_cell(x, c, 0);
        const packmat_field g = f;
        for (unsigned k = lo; k < W; k++)
            x[k] = Pk::add(g, x[k], T[z][k]);
        return poll.tick(W - lo);
    }

    int echelon(bool singular, uint32_t * rank, uint64_t * det)
    {
        uint32_t r = 0;
        uint64_t d = 1;
        bool     odd = false;
        for (uint32_t c = 0; c < nc && r < nr; c++) {
            const unsigned lo = c / CPW;
            uint64_t       v = 0;
            const int64_t  i = search(r, c, &v);
            if (i < 0)
                return PACKMAT_INTERRUPTED;
            if (i == nr) {
                if (singular)
                    return PACKMAT_SINGULAR;
                continue;
            }
            if (i != r) {
                swap((uint32_t)i, r);
                odd = !odd;
            }
            d = mod(d * v);
            if (pivot(r, v, lo))
                return PACKMAT_INTERRUPTED;
            for (uint32_t k = r + 1; k < nr; k++)
                if (clear(k, c, lo, false))
                    return PACKMAT_INTERRUPTED;
            r++;
        }
        if (rank)
            *rank = r;
        if (det)
            *det = r < nr ? 0 : odd ? mod_neg(f, d) : d;
        return PACKMAT_OK;
    }

    int invert(uint32_t * perm)
    {
        for (uint32_t k = 0; k < nr; k++) {
            uint64_t      v = 0;
            const int64_t i = search(k, k, &v);
            if (i < 0)
                return PACKMAT_INTERRUPTED;
            if (i == nr)
                return PACKMAT_SINGULAR;
            perm[k] = (uint32_t)i;
            if (i != k)
                swap((uint32_t)i, k);
            set_cell(m.row(k), k, 1);
            if (pivot(k, v, 0))
                return PACKMAT_INTERRUPTED;
            for (uint32_t j = 0; j < nr; j++)
                if (j != k && clear(j, k, 0, true))
                    return PACKMAT_INTERRUPTED;
        }
        return PACKMAT_OK;
    }
};

// The narrow code for rows of s words, if it takes them: up to
// narrow_words; pk_elim_override[2] = 1 turns it off, w + 1 takes up to w
inline bool narrow(size_t s)
{
    const uint32_t o = pk_elim_override[2];
    const size_t   most = o == 0 ? narrow_words : o - 1;
    return s >= 1 && s <= most && s <= NARROW_WORDS;
}

template <unsigned W>
int narrow_echelon_w(const packmat_field & f,
                     Rows                  m,
                     uint32_t              nr,
                     uint32_t              nc,
                     bool                  singular,
                     uint32_t *            rank,
                     uint64_t *            det,
                     Poll &                p)
{
    if (m.s < W)
        return narrow_echelon_w<W - 1>(f, m, nr, nc, singular, rank, det, p);
    return Narrow<W>(f, m, nr, nc, p).echelon(singular, rank, det);
}

template <>
int narrow_echelon_w<0>(const packmat_field &,
                        Rows,
                        uint32_t,
                        uint32_t,
                        bool,
                        uint32_t *,
                        uint64_t *,
                        Poll &)
{
    PACKMAT_ASSERT(0);
    return PACKMAT_INVALID;
}

int narrow_echelon(const packmat_field & f,
                   Rows                  m,
                   uint32_t              nr,
                   uint32_t              nc,
                   bool                  singular,
                   uint32_t *            rank,
                   uint64_t *            det,
                   Poll &                p)
{
    return narrow_echelon_w<NARROW_WORDS>(f, m, nr, nc, singular, rank, det,
                                          p);
}

template <unsigned W>
int narrow_invert_w(
    const packmat_field & f, Rows m, uint32_t n, uint32_t * perm, Poll & p)
{
    if (m.s < W)
        return narrow_invert_w<W - 1>(f, m, n, perm, p);
    return Narrow<W>(f, m, n, n, p).invert(perm);
}

template <>
int narrow_invert_w<0>(
    const packmat_field &, Rows, uint32_t, uint32_t *, Poll &)
{
    PACKMAT_ASSERT(0);
    return PACKMAT_INVALID;
}

int narrow_invert(
    const packmat_field & f, Rows m, uint32_t n, uint32_t * perm, Poll & p)
{
    return narrow_invert_w<NARROW_WORDS>(f, m, n, perm, p);
}

// Column swaps of the inverse, in reverse order, on rows of s words
void swap_columns(Rows m, uint32_t n, const uint32_t * perm)
{
    for (uint32_t k = n; k-- > 0;) {
        const uint32_t j = perm[k];
        if (j == k)
            continue;
        for (uint32_t i = 0; i < n; i++) {
            uint64_t *     row = m.row(i);
            const uint64_t x = cell(row, k);
            set_cell(row, k, cell(row, j));
            set_cell(row, j, x);
        }
    }
}

// Rows of a word or more of a, at d with s = row_words(a.ncols) words each;
// ticks the words, true if the caller must stop
bool copy_rows(Rows d, packmat_mat a, Poll & p)
{
    if (layout_rpw(CPW, a.ncols) > 1) {
        for (uint32_t i = 0; i < a.nrows; i++)
            d.w[i] = Pk::shared_row(a, i);
    }
    else if (a.nrows > 0 && d.s > 0) {
        memcpy(d.w, a.w, (size_t)a.nrows * d.s * sizeof(uint64_t));
    }
    return p.tick((uint64_t)a.nrows * d.s);
}

// The inverse of copy_rows
void store_rows(packmat_mat dst, Rows s)
{
    const uint32_t rpw = layout_rpw(CPW, dst.ncols);
    if (rpw == 1) {
        if (dst.nrows > 0 && s.s > 0)
            memcpy(dst.w, s.w, (size_t)dst.nrows * s.s * sizeof(uint64_t));
        return;
    }
    Generic<Pk>::zero(dst);
    for (uint32_t i = 0; i < dst.nrows; i++)
        dst.w[i / rpw] |= s.w[i] << (i % rpw * dst.ncols * Pk::B);
}

// Table words of rank, determinant and packmat_echelon of nrows x ncols,
// and of the inverse of n x n, by their plans
size_t echelon_tables(const packmat_field * f, uint32_t nrows, uint32_t ncols)
{
    if (nrows == 0 || ncols == 0)
        return 0;
    return table_words(f->n, Plan(f->n, nrows, nrows < ncols ? nrows : ncols),
                       row_words(ncols));
}

size_t invert_tables(const packmat_field * f, uint32_t n)
{
    if (n == 0)
        return 0;
    return table_words(f->n, Plan(f->n, n, n), row_words(n));
}

int run_echelon(Rows                  m,
                uint32_t              nr,
                uint32_t              nc,
                packmat_mat *         t,
                unsigned              flags,
                uint32_t *            pivots,
                uint32_t *            rank,
                uint64_t *            det,
                void *                scratch,
                Poll &                p,
                const packmat_field & f)
{
    const Rows tr = { t ? t->w : 0, t ? row_words(t->ncols) : 0 };
    const Plan plan(f.n, nr, nr < nc ? nr : nc);
    Elim       e(f, m, nr, nc, t && t->ncols ? tr : Rows{ 0, 0 }, scratch,
           nr && nc ? table_words(f.n, plan, row_words(nc)) : 0, plan, p);
    const int  st = e.echelon(flags, pivots, rank, det);
    p = e.poll;
    return st;
}

}    // namespace

size_t
pk_echelon_scratch(const packmat_field * f, uint32_t nrows, uint32_t ncols)
{
    if (layout_rpw(CPW, ncols) > 1)
        return generic_echelon_scratch(f, nrows, ncols);
    return echelon_tables(f, nrows, ncols) * sizeof(uint64_t);
}

int pk_echelon(packmat_mat   m,
               packmat_mat * t,
               unsigned      flags,
               uint32_t *    pivots,
               uint32_t *    rank,
               uint64_t *    det,
               void *        scratch,
               packmat_poll  poll,
               void *        data)
{
    PACKMAT_ASSERT(m.f->prime);
    PACKMAT_ASSERT(!t ||
                   (t->f == m.f && t->nrows == m.nrows && disjoint(*t, m)));
    PACKMAT_ASSERT(!det || m.nrows == m.ncols);
    if (layout_rpw(CPW, m.ncols) > 1 || (t && layout_rpw(CPW, t->ncols) > 1))
        return generic_echelon(m, t, flags, pivots, rank, det, scratch, poll,
                               data);
    Poll       p(poll, data);
    const Rows mr = { m.w, row_words(m.ncols) };
    return run_echelon(mr, m.nrows, m.ncols, t, flags, pivots, rank, det,
                       scratch, p, *m.f);
}

// Rank and determinant: rows of a word or more in a copy, then the tables
static size_t
pk_rank_scratch(const packmat_field * f, uint32_t nrows, uint32_t ncols)
{
    const size_t s = row_words(ncols);
    return ((size_t)nrows * s +
            (narrow(s) ? 0 : echelon_tables(f, nrows, ncols))) *
           sizeof(uint64_t);
}

static int pk_rank(packmat_mat  a,
                   uint32_t *   rank,
                   void *       scratch,
                   packmat_poll poll,
                   void *       data)
{
    Poll       p(poll, data);
    const Rows c = { static_cast<uint64_t *>(scratch), row_words(a.ncols) };
    if (copy_rows(c, a, p))
        return PACKMAT_INTERRUPTED;
    if (narrow(c.s))
        return narrow_echelon(*a.f, c, a.nrows, a.ncols, false, rank, 0, p);
    return run_echelon(c, a.nrows, a.ncols, 0, ECHELON_STOP_ANYWHERE, 0, rank,
                       0, c.w + (size_t)a.nrows * c.s, p, *a.f);
}

static size_t pk_determinant_scratch(const packmat_field * f, uint32_t n)
{
    return pk_rank_scratch(f, n, n);
}

static int pk_determinant(packmat_mat  a,
                          uint64_t *   det,
                          void *       scratch,
                          packmat_poll poll,
                          void *       data)
{
    Poll       p(poll, data);
    const Rows c = { static_cast<uint64_t *>(scratch), row_words(a.ncols) };
    if (copy_rows(c, a, p))
        return PACKMAT_INTERRUPTED;
    const int st =
        narrow(c.s)
            ? narrow_echelon(*a.f, c, a.nrows, a.ncols, true, 0, det, p)
            : run_echelon(c, a.nrows, a.ncols, 0,
                          ECHELON_STOP_SINGULAR | ECHELON_STOP_ANYWHERE, 0, 0,
                          det, c.w + (size_t)a.nrows * c.s, p, *a.f);
    if (st != PACKMAT_SINGULAR)
        return st;
    *det = 0;
    return PACKMAT_OK;
}

namespace {

/****************************************************************************
**
**  From 65 to 175 rows M8's lanes invert faster (munk, WP18: 1.04-1.37
**  times at 100 and 128 rows): the inverse goes through a copy in M8
**  cells, about twice the bytes, whose conversions tick the caller's poll.
*/

inline bool m8_inverse(uint32_t n)
{
    return n > 64 && n < 176 && pk_elim_override[2] == 0 &&
           pk_elim_override[0] == 0;
}

// The context of M8 for the same p: M8's kernels read nothing else
packmat_field m8_of(const packmat_field & f)
{
    packmat_field g = f;
    g.kind = PACKMAT_M8;
    g.bits = 8;
    g.cpw = 8;
    g.ranked = 0;
    return g;
}

// The words of an n x n matrix in M8 cells
inline size_t m8_words(uint32_t n)
{
    return (size_t)n * layout_stride(8, n);
}

int m8_invert(packmat_mat  dst,
              packmat_mat  a,
              uint32_t *   perm,
              uint64_t *   w8,
              packmat_poll poll,
              void *       data)
{
    const uint32_t      n = a.nrows;
    const size_t        s = row_words(n), s8 = layout_stride(8, n);
    const packmat_field f8 = m8_of(*a.f);
    Poll                p(poll, data);
    for (uint32_t i = 0; i < n; i++) {
        const uint64_t * ai = a.w + i * s;
        uint64_t *       wi = w8 + i * s8;
        for (size_t k = 0; k < s; k++) {
            wi[2 * k] = Pk::to_bytes(ai[k]);
            if (2 * k + 1 < s8)
                wi[2 * k + 1] = Pk::to_bytes(ai[k] >> 32);
        }
    }
    Generic<Pk>::zero(dst);
    if (p.tick((uint64_t)n * s))
        return PACKMAT_INTERRUPTED;
    const int st = ops(&f8).invert(packmat_mat_view(&f8, w8, n, n), perm,
                                   w8 + m8_words(n), poll, data);
    if (st != PACKMAT_OK)
        return st;
    for (uint32_t i = 0; i < n; i++) {
        uint64_t *       di = dst.w + i * s;
        const uint64_t * wi = w8 + i * s8;
        for (size_t k = 0; k < s; k++)
            di[k] =
                Pk::from_bytes(wi[2 * k]) |
                (2 * k + 1 < s8 ? Pk::from_bytes(wi[2 * k + 1]) << 32 : 0);
    }
    return PACKMAT_OK;
}

}    // namespace

// The inverse: n indices, rows of a word in a copy if a's share words, then
// the tables; or n indices and a copy in M8 cells
static size_t pk_inverse_scratch(const packmat_field * f, uint32_t n)
{
    const size_t perm = ((size_t)n * sizeof(uint32_t) + 7) / 8;
    if (m8_inverse(n)) {
        const packmat_field f8 = m8_of(*f);
        return (perm + m8_words(n)) * sizeof(uint64_t) +
               ops(&f8).invert_scratch(&f8, n);
    }
    const size_t copy = layout_rpw(CPW, n) > 1 ? n : 0;
    const size_t tables = narrow(row_words(n)) ? 0 : invert_tables(f, n);
    return (perm + copy + tables) * sizeof(uint64_t);
}

static int pk_inverse(packmat_mat  dst,
                      packmat_mat  a,
                      void *       scratch,
                      packmat_poll poll,
                      void *       data)
{
    PACKMAT_ASSERT(a.f->prime && a.nrows == a.ncols);
    const uint32_t n = a.nrows;
    Poll           p(poll, data);
    uint32_t *     perm = static_cast<uint32_t *>(scratch);
    uint64_t *     rest = static_cast<uint64_t *>(scratch) +
                      ((size_t)n * sizeof(uint32_t) + 7) / 8;
    if (m8_inverse(n))
        return m8_invert(dst, a, perm, rest, poll, data);
    // a's rows go to dst, or to a copy of a word each
    const bool shared = layout_rpw(CPW, n) > 1;
    Rows       c = { dst.w, row_words(n) };
    if (shared) {
        c.w = rest;
        rest += n;
        Generic<Pk>::zero(dst);
    }
    if (copy_rows(c, a, p))
        return PACKMAT_INTERRUPTED;
    int st;
    if (narrow(c.s))
        st = narrow_invert(*a.f, c, n, perm, p);
    else {
        const Plan plan(a.f->n, n, n);
        Elim e(*a.f, c, n, n, Rows{ 0, 0 }, rest, invert_tables(a.f, n), plan,
               p);
        st = e.invert(perm);
    }
    if (st != PACKMAT_OK)
        return st;
    swap_columns(c, n, perm);
    if (shared)
        store_rows(dst, c);
    return PACKMAT_OK;
}

const WholeElim pk_whole_elim = { pk_rank_scratch,        pk_rank,
                                  pk_determinant_scratch, pk_determinant,
                                  pk_inverse_scratch,     pk_inverse };

}    // namespace packmat
