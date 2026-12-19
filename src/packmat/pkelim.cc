/****************************************************************************
**
**  This file is part of GAP, a system for computational discrete algebra.
**
**  Copyright of GAP belongs to its developers, whose names are too numerous
**  to list here. Please refer to the COPYRIGHT file for details.
**
**  SPDX-License-Identifier: GPL-2.0-or-later
**
**  Elimination of the kinds PK and GF3 on their words, with Four Russians
**  tables: packmat_echelon for rows that start at units, and rank,
**  determinant and inverse, which copy rows that share units (PK: at most 8
**  columns, GF3: 32) into rows of a unit each. packmat_echelon on shared
**  rows takes echelon.cc's code; rank, determinant and inverse of narrow
**  rows go row by row (Narrow), PK's inverse of 65 to 175 rows through M8
**  cells.
**
**  The algorithm is written once, over the seams of a kind (PkSeams,
**  Gf3Seams): the cells of a row, the word arithmetic of rows and table
**  entries, and the layout of rows and copies. A unit is a word for PK and
**  a pair of plane words for GF3; ranges of words in a row start and end
**  at units.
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

#include "gf3.h"
#include "pk.h"

namespace packmat {

uint32_t pk_elim_override[3] = { 0, 0, 0 };

namespace {

const size_t   TABLE_WORDS = ((size_t)256 << 10) / sizeof(uint64_t);
const unsigned BITS_MAX = 6;
const unsigned TABLES_MAX = 4;
const unsigned BLOCK_MAX = BITS_MAX * TABLES_MAX;

inline uint32_t power(uint64_t p, unsigned l)
{
    uint32_t q = 1;
    while (l-- > 0)
        q *= (uint32_t)p;
    return q;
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

/****************************************************************************
**
**  The seams of PK: cells of 4 bits, 16 a word
*/

struct PkSeams {
    typedef Pk::Scalar Scalar;

    static const uint32_t CPW = Pk::CPW;    // cells per unit
    static const unsigned UNIT = 1;         // words per unit
    static const unsigned MULTIPLES = 8;    // room for the multiples of a row

    // Pivot rows per table for blocks that update `rows` rows, measured on
    // munk (WP18): larger tables pay only for many rows, later for p = 7,
    // whose tables are larger
    static unsigned table_bits(uint64_t p, uint64_t rows)
    {
        if (p == 5)
            return rows < 20 ? 1 : rows < 400 ? 2 : 3;
        return rows < 40 ? 1 : rows < 2000 ? 2 : 3;
    }

    // Tables per block
    static unsigned tables(uint64_t, bool)
    {
        return 2;
    }

    // Rows of at most 4 words take the narrow code
    static bool narrow(size_t s, uint64_t, bool)
    {
        return s <= 4;
    }

    static uint64_t cell(const uint64_t * row, uint32_t j)
    {
        return (row[j / CPW] >> (j % CPW * Pk::B)) & Pk::MASK;
    }

    static void set_cell(uint64_t * row, uint32_t j, uint64_t x)
    {
        uint64_t &     w = row[j / CPW];
        const unsigned s = j % CPW * Pk::B;
        w = (w & ~(Pk::MASK << s)) | x << s;
    }

    static uint32_t
    digits(uint64_t p, const uint64_t * row, uint32_t c, unsigned len)
    {
        return pk_digits(p, row, c, len);
    }

    /************************************************************************
    **
    **  Layout
    */

    // Words per row in the elimination: rows of a word or more each
    static size_t row_words(uint32_t ncols)
    {
        return pk_words(CPW, ncols);
    }

    // The first word of the unit of column c
    static size_t word_of(uint32_t c)
    {
        return c / CPW;
    }

    // Words that `cols` consecutive columns span at most
    static size_t span_words(uint64_t cols)
    {
        return (size_t)((cols + 14) / CPW + 1);
    }

    // n words, rounded down to whole units
    static size_t whole(size_t n)
    {
        return n;
    }

    // Rows of a word or more of a, at d with s = row_words(a.ncols) words
    // each; ticks the words by POLL_WORK, true if the caller must stop
    static bool copy_rows(Rows d, packmat_mat a, Poll & p)
    {
        if (layout_rpw(CPW, a.ncols) == 1)
            return copy_polled(d.w, a.w, (size_t)a.nrows * d.s, p);
        for (uint32_t i0 = 0; i0 < a.nrows; i0 += POLL_WORK) {
            const uint32_t i1 =
                a.nrows - i0 < POLL_WORK ? a.nrows : i0 + (uint32_t)POLL_WORK;
            for (uint32_t i = i0; i < i1; i++)
                d.w[i] = Pk::shared_row(a, i);
            if (p.tick(i1 - i0))
                return true;
        }
        return false;
    }

    // The inverse of copy_rows; dst is zero if its rows share words
    static void store_rows(packmat_mat dst, Rows s)
    {
        const uint32_t rpw = layout_rpw(CPW, dst.ncols);
        if (rpw == 1) {
            if (dst.nrows > 0 && s.s > 0)
                memcpy(dst.w, s.w,
                       (size_t)dst.nrows * s.s * sizeof(uint64_t));
            return;
        }
        for (uint32_t i = 0; i < dst.nrows; i++)
            dst.w[i / rpw] |= s.w[i] << (i % rpw * dst.ncols * Pk::B);
    }

    /************************************************************************
    **
    **  Word arithmetic. Tables of p = 7 hold their entries in excess form
    **  (Pk::add_excess7).
    */

    static Scalar scalar(const packmat_field & f, uint64_t s)
    {
        return Pk::scalar(f, s);
    }

    // d += c a, or d = c d, on n words; short rows inline
    static void addmul_words(const packmat_field & f,
                             uint64_t *            d,
                             const uint64_t *      a,
                             size_t                n,
                             const Scalar &        c)
    {
        const packmat_field g = f;
        if (n > 4) {
            Pk::addmul_words(g, d, a, n, c);
            return;
        }
        for (size_t k = 0; k < n; k++)
            d[k] = Pk::addmul(g, d[k], a[k], c);
    }

    static void mul_words(const packmat_field & f,
                          uint64_t *            d,
                          size_t                n,
                          const Scalar &        c)
    {
        const packmat_field g = f;
        if (n > 4) {
            Pk::mul_words(g, d, d, n, c);
            return;
        }
        for (size_t k = 0; k < n; k++)
            d[k] = Pk::mul(g, d[k], c);
    }

    static bool excess(uint64_t p)
    {
        return p == 7;
    }

    // Word k < n of table entry 0
    static void table_zero(uint64_t * T, size_t n, bool ex)
    {
        for (size_t k = 0; k < n; k++)
            T[k] = ex ? Pk::LOW : 0;
    }

    // d = s - row on n words
    static void table_entry(const packmat_field & g,
                            uint64_t *            d,
                            const uint64_t *      s,
                            const uint64_t *      row,
                            size_t                n,
                            bool                  ex)
    {
        if (ex)
            for (size_t k = 0; k < n; k++)
                d[k] = Pk::sub(g, s[k] - Pk::LOW, row[k]) + Pk::LOW;
        else
            for (size_t k = 0; k < n; k++)
                d[k] = Pk::sub(g, s[k], row[k]);
    }

    // d += the entries s[0..G) on n words
    template <unsigned G, bool EX>
    static void add_entries(const packmat_field &    g,
                            uint64_t *               d,
                            const uint64_t * const * s,
                            size_t                   n)
    {
        for (size_t k = 0; k < n; k++) {
            uint64_t w = d[k];
            for (unsigned y = 0; y < G; y++)
                w = EX ? Pk::add_excess7(w, s[y][k]) : Pk::add(g, w, s[y][k]);
            d[k] = w;
        }
    }

    // Unit k of the narrow code: d *= s; d = a - b; d += a
    static void mul_at(const packmat_field & g,
                       uint64_t *            d,
                       unsigned              k,
                       const Scalar &        s)
    {
        d[k] = Pk::mul(g, d[k], s);
    }

    static void sub_at(const packmat_field & g,
                       uint64_t *            d,
                       const uint64_t *      a,
                       const uint64_t *      b,
                       unsigned              k)
    {
        d[k] = Pk::sub(g, a[k], b[k]);
    }

    static void add_at(const packmat_field & g,
                       uint64_t *            d,
                       const uint64_t *      a,
                       unsigned              k)
    {
        d[k] = Pk::add(g, d[k], a[k]);
    }
};

/****************************************************************************
**
**  The seams of GF3: units of 64 cells on two plane words
*/

struct Gf3Seams {
    typedef uint64_t Scalar;    // 1 or 2

    static const uint32_t CPW = Gf3::CPW;
    static const unsigned UNIT = 2;
    static const unsigned MULTIPLES = 3;

    // Measured on munk (WP19): more pivot rows per table and more tables
    // per block than PK, as planes add cheaply; the inverse, whose blocks
    // update all rows, takes one table a block below 300 rows
    static unsigned table_bits(uint64_t, uint64_t rows)
    {
        return rows < 20 ? 1 : rows < 100 ? 2 : rows < 450 ? 3 : 4;
    }

    static unsigned tables(uint64_t rows, bool inverse)
    {
        return inverse && rows < 300 ? 1 : 3;
    }

    // Rows of one unit take the narrow code below 56 rows, the inverse
    // below 48
    static bool narrow(size_t s, uint64_t rows, bool inverse)
    {
        return s <= 2 && rows < (inverse ? 48u : 56u);
    }

    static uint64_t cell(const uint64_t * row, uint32_t j)
    {
        return gf3_get(row, j);
    }

    static void set_cell(uint64_t * row, uint32_t j, uint64_t x)
    {
        gf3_put(row, j, x);
    }

    static uint32_t
    digits(uint64_t, const uint64_t * row, uint32_t c, unsigned len)
    {
        return gf3_digits(row, c, len);
    }

    static size_t row_words(uint32_t ncols)
    {
        return 2 * gf3_units(ncols);
    }

    static size_t word_of(uint32_t c)
    {
        return 2 * (size_t)(c / CPW);
    }

    static size_t span_words(uint64_t cols)
    {
        return 2 * (size_t)((cols + 62) / CPW + 1);
    }

    static size_t whole(size_t n)
    {
        return n & ~(size_t)1;
    }

    static bool copy_rows(Rows d, packmat_mat a, Poll & p)
    {
        const uint32_t nc = a.ncols, r = layout_rpw(CPW, nc);
        if (r == 1)
            return copy_polled(d.w, a.w, (size_t)a.nrows * d.s, p);
        const uint64_t mask = bit_range(0, nc);
        const uint32_t step = (uint32_t)(POLL_WORK / 2);
        for (uint32_t i0 = 0; i0 < a.nrows; i0 += step) {
            const uint32_t i1 = a.nrows - i0 < step ? a.nrows : i0 + step;
            for (uint32_t i = i0; i < i1; i++) {
                const uint64_t * u = a.w + 2 * (size_t)(i / r);
                const unsigned   sh = i % r * nc;
                d.w[2 * (size_t)i] = (u[0] >> sh) & mask;
                d.w[2 * (size_t)i + 1] = (u[1] >> sh) & mask;
            }
            if (p.tick(2 * (uint64_t)(i1 - i0)))
                return true;
        }
        return false;
    }

    static void store_rows(packmat_mat dst, Rows s)
    {
        const uint32_t nc = dst.ncols, r = layout_rpw(CPW, nc);
        if (r == 1) {
            if (dst.nrows > 0 && s.s > 0)
                memcpy(dst.w, s.w,
                       (size_t)dst.nrows * s.s * sizeof(uint64_t));
            return;
        }
        for (uint32_t i = 0; i < dst.nrows; i++) {
            uint64_t *     u = dst.w + 2 * (size_t)(i / r);
            const unsigned sh = i % r * nc;
            u[0] |= s.w[2 * (size_t)i] << sh;
            u[1] |= s.w[2 * (size_t)i + 1] << sh;
        }
    }

    static Scalar scalar(const packmat_field &, uint64_t s)
    {
        return s;
    }

    // d += c a, or d = c d, on n words; short rows inline
    static void addmul_words(const packmat_field &,
                             uint64_t *       d,
                             const uint64_t * a,
                             size_t           n,
                             Scalar           c)
    {
        if (n > 8) {
            Gf3::addmul_units(d, a, n / 2, c);
            return;
        }
        const unsigned q = c == 2;    // -a: a's planes swapped
        for (size_t k = 0; k < n; k += 2)
            Gf3::add(d[k], d[k + 1], d[k], d[k + 1], a[k + q], a[k + 1 - q]);
    }

    static void
    mul_words(const packmat_field &, uint64_t * d, size_t n, Scalar c)
    {
        if (c != 2)
            return;
        for (size_t k = 0; k < n; k += 2) {
            const uint64_t x = d[k];
            d[k] = d[k + 1];
            d[k + 1] = x;
        }
    }

    static bool excess(uint64_t)
    {
        return false;
    }

    static void table_zero(uint64_t * T, size_t n, bool)
    {
        memset(T, 0, n * sizeof(uint64_t));
    }

    static void table_entry(const packmat_field &,
                            uint64_t *       d,
                            const uint64_t * s,
                            const uint64_t * row,
                            size_t           n,
                            bool)
    {
        Gf3::sub_units(d, s, row, n / 2);
    }

    template <unsigned G, bool>
    static void add_entries(const packmat_field &,
                            uint64_t *               d,
                            const uint64_t * const * s,
                            size_t                   n)
    {
        for (size_t k = 0; k < n; k += 2) {
            uint64_t w0 = d[k], w1 = d[k + 1];
            for (unsigned y = 0; y < G; y++)
                Gf3::add(w0, w1, w0, w1, s[y][k], s[y][k + 1]);
            d[k] = w0;
            d[k + 1] = w1;
        }
    }

    static void
    mul_at(const packmat_field &, uint64_t * d, unsigned k, Scalar s)
    {
        if (s != 2)
            return;
        const uint64_t x = d[k];
        d[k] = d[k + 1];
        d[k + 1] = x;
    }

    static void sub_at(const packmat_field &,
                       uint64_t *       d,
                       const uint64_t * a,
                       const uint64_t * b,
                       unsigned         k)
    {
        Gf3::add(d[k], d[k + 1], a[k], a[k + 1], b[k + 1], b[k]);
    }

    static void add_at(const packmat_field &,
                       uint64_t *       d,
                       const uint64_t * a,
                       unsigned         k)
    {
        Gf3::add(d[k], d[k + 1], d[k], d[k + 1], a[k], a[k + 1]);
    }
};

/****************************************************************************
**
**  The block algorithm
*/

// The plan of a call whose blocks update at most `rows` rows and that
// finds at most `most` pivots: L, the most pivot rows per table, and g
// tables per block, no more than the pivots fill, with entries of at least
// the words that a block's pivot columns span
template <class K>
struct Plan {
    unsigned L, g;

    Plan(uint64_t p, uint64_t rows, uint64_t most, bool inverse = false)
        : L(K::table_bits(p, rows)), g(K::tables(rows, inverse))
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
                (uint64_t)g * power(p, L) * K::span_words((uint64_t)g * L) >
                    TABLE_WORDS))
            g--;
    }

    // Pivot rows per table of a block that updates `rows` rows
    unsigned bits(uint64_t p, uint64_t rows) const
    {
        if (pk_elim_override[0])
            return L;
        const unsigned l = K::table_bits(p, rows);
        return l < L ? l : L;
    }
};

// Words of the tables of a plan on rows of `width` words: g tables of full
// rows, or what TABLE_WORDS holds
template <class K>
size_t table_words(uint64_t p, const Plan<K> & plan, size_t width)
{
    const size_t e = (size_t)plan.g * power(p, plan.L);
    return e * width <= TABLE_WORDS ? e * width
                                    : K::whole(TABLE_WORDS / e) * e;
}

template <class K>
struct Elim {
    typedef typename K::Scalar Scalar;

    const packmat_field f;
    const SmallMod      mod;
    const uint64_t      p;
    Rows                m, t;    // t.w = 0 without a transformation
    const uint32_t      nr, nc;
    uint64_t * const    tab;
    const size_t        tab_words;
    const Plan<K> &     plan;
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
         const Plan<K> &       pl,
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

    // Row d += s row a, in m from word lo on and in all of t; true if the
    // caller must stop now
    bool addmul(uint32_t d, uint32_t a, uint64_t s, size_t lo)
    {
        const Scalar c = K::scalar(f, s);
        K::addmul_words(f, m.row(d) + lo, m.row(a) + lo, m.s - lo, c);
        if (t.w)
            K::addmul_words(f, t.row(d), t.row(a), t.s, c);
        return tick(m.s - lo + (t.w ? t.s : 0));
    }

    bool scale(uint32_t d, uint64_t s, size_t lo)
    {
        const Scalar c = K::scalar(f, s);
        K::mul_words(f, m.row(d) + lo, m.s - lo, c);
        if (t.w)
            K::mul_words(f, t.row(d), t.s, c);
        return tick(m.s - lo + (t.w ? t.s : 0));
    }

    // Row i at column c0 + b reduced by the pivot rows, whose cells there
    // are q
    uint64_t reduced_entry(uint32_t i, const uint64_t * q) const
    {
        const uint64_t * ri = m.row(i);
        uint64_t         v = K::cell(ri, c0 + b);
        for (uint32_t x = 0; x < b; x++)
            v += (p - K::cell(ri, c0 + x)) * q[x];
        return mod(v);
    }

    // The first row from r + b on whose reduced entry at c0 + b is nonzero,
    // and that entry in *v; nr if none, -1 if the caller must stop now
    int64_t search(uint64_t * v)
    {
        uint64_t q[BLOCK_MAX];
        for (uint32_t x = 0; x < b; x++)
            q[x] = K::cell(m.row(r + x), c0 + b);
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
            z[x] = K::cell(row, c0 + x);
            if (inverse)
                K::set_cell(row, c0 + x, 0);
        }
        for (uint32_t x = 0; x < b; x++)
            if (z[x] && addmul(R, r + x, p - z[x], lo))
                return true;
        uint64_t  inv = 0;
        const int unit = mod_inv(f, v, &inv);
        PACKMAT_ASSERT(unit == PACKMAT_OK && K::cell(row, j) == v);
        (void)unit;
        if (inverse)
            K::set_cell(row, j, 1);
        if (inv != 1 && scale(R, inv, lo))
            return true;
        if (record)
            for (uint32_t y = 0; y < w; y++)
                U[b][y] = (uint8_t)K::cell(row, c0 + y);
        for (uint32_t x = 0; x < b; x++) {
            uint64_t *     px = m.row(r + x);
            const uint64_t y = K::cell(px, j);
            if (y == 0)
                continue;
            if (inverse)
                K::set_cell(px, j, 0);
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
                    K::digits(p, mi, c0 + c, b - c < l ? b - c : l);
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
                    K::set_cell(mi, c0 + y, 0);
            K::template add_entries<G, EX>(g, x.row(i) + o, s, n);
            if (tick((uint64_t)G * n))
                return true;
        }
        return false;
    }

    // Words [o, o + n) of the rows of x: the tables of the negated
    // combinations of the pivot rows, for PK's p = 7 in excess form, then
    // the rows pass. True if the caller must stop now.
    bool slice(const Rows & x, size_t o, size_t n, uint32_t from, bool zero)
    {
        const packmat_field g = f;
        const unsigned      cnt = (b + l - 1) / l;
        const size_t        e = (size_t)power(p, l) * n;
        PACKMAT_ASSERT(cnt * e <= tab_words);
        const bool ex = K::excess(p);
        for (unsigned y = 0; y < cnt; y++) {
            uint64_t * T = tab + y * e;
            K::table_zero(T, n, ex);
            const uint32_t len = b - y * l < l ? b - y * l : l;
            for (uint32_t q = 0, base = 1; q < len;
                 q++, base *= (uint32_t)p) {
                const uint64_t * row = x.row(r + y * l + q) + o;
                for (uint32_t z = base; z < base * p; z++)
                    K::table_entry(g, T + (size_t)z * n,
                                   T + (size_t)(z - base) * n, row, n, ex);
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
        const size_t sl =
            K::whole(tab_words / ((b + l - 1) / l * (size_t)power(p, l)));
        const size_t w0 = K::word_of(c0);
        const size_t ww = m.s - w0 < sl ? m.s - w0 : sl;    // window slice
        PACKMAT_ASSERT(K::word_of(c0 + b - 1) < w0 + ww);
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
            const size_t   lo = K::word_of(c0);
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

template <class K, unsigned W>
struct Narrow {
    const packmat_field f;
    const SmallMod      mod;
    const uint64_t      p;
    const Rows          m;
    const uint32_t      nr, nc;
    Poll                poll;
    uint64_t            T[K::MULTIPLES][W];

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
            *v = K::cell(m.row(i), c);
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
            const typename K::Scalar s = K::scalar(g, inv);
            for (unsigned k = lo; k < W; k += K::UNIT)
                K::mul_at(g, row, k, s);
            if (poll.tick(W - lo))
                return true;
        }
        for (unsigned k = lo; k < W; k++)
            T[0][k] = 0;
        for (uint64_t z = 1; z < g.n; z++)
            for (unsigned k = lo; k < W; k += K::UNIT)
                K::sub_at(g, T[z], T[z - 1], row, k);
        return poll.tick(g.n * (W - lo));
    }

    // Row i += T[z], z its cell at column c, words [lo, W); with `zero`,
    // that cell is zeroed first
    bool clear(uint32_t i, uint32_t c, unsigned lo, bool zero)
    {
        uint64_t *     x = m.row(i);
        const uint64_t z = K::cell(x, c);
        if (z == 0)
            return poll.tick(1);
        if (zero)
            K::set_cell(x, c, 0);
        const packmat_field g = f;
        for (unsigned k = lo; k < W; k += K::UNIT)
            K::add_at(g, x, T[z], k);
        return poll.tick(W - lo);
    }

    int echelon(bool singular, uint32_t * rank, uint64_t * det)
    {
        uint32_t r = 0;
        uint64_t d = 1;
        bool     odd = false;
        for (uint32_t c = 0; c < nc && r < nr; c++) {
            const unsigned lo = (unsigned)K::word_of(c);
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
            K::set_cell(m.row(k), k, 1);
            if (pivot(k, v, 0))
                return PACKMAT_INTERRUPTED;
            for (uint32_t j = 0; j < nr; j++)
                if (j != k && clear(j, k, 0, true))
                    return PACKMAT_INTERRUPTED;
        }
        return PACKMAT_OK;
    }
};

// The narrow code for `rows` rows of s words, if it takes them:
// K::narrow's rule; pk_elim_override[2] = 1 turns it off, w + 1 takes up
// to w words
template <class K>
inline bool narrow(size_t s, uint64_t rows, bool inverse)
{
    const uint32_t o = pk_elim_override[2];
    const bool     rule = o == 0 ? K::narrow(s, rows, inverse) : s <= o - 1;
    return s >= 1 && rule && s <= NARROW_WORDS;
}

template <class K, unsigned W>
struct NarrowW {
    static int echelon(const packmat_field & f,
                       Rows                  m,
                       uint32_t              nr,
                       uint32_t              nc,
                       bool                  singular,
                       uint32_t *            rank,
                       uint64_t *            det,
                       Poll &                p)
    {
        if (m.s < W)
            return NarrowW<K, W - K::UNIT>::echelon(f, m, nr, nc, singular,
                                                    rank, det, p);
        return Narrow<K, W>(f, m, nr, nc, p).echelon(singular, rank, det);
    }

    static int invert(const packmat_field & f,
                      Rows                  m,
                      uint32_t              n,
                      uint32_t *            perm,
                      Poll &                p)
    {
        if (m.s < W)
            return NarrowW<K, W - K::UNIT>::invert(f, m, n, perm, p);
        return Narrow<K, W>(f, m, n, n, p).invert(perm);
    }
};

template <class K>
struct NarrowW<K, 0> {
    static int echelon(const packmat_field &,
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

    static int
    invert(const packmat_field &, Rows, uint32_t, uint32_t *, Poll &)
    {
        PACKMAT_ASSERT(0);
        return PACKMAT_INVALID;
    }
};

template <class K>
int narrow_echelon(const packmat_field & f,
                   Rows                  m,
                   uint32_t              nr,
                   uint32_t              nc,
                   bool                  singular,
                   uint32_t *            rank,
                   uint64_t *            det,
                   Poll &                p)
{
    return NarrowW<K, NARROW_WORDS>::echelon(f, m, nr, nc, singular, rank,
                                             det, p);
}

// Out of line: inlined into the inverse, its register pressure made PK's
// narrow inverse 1.1-1.2 times slower (Apple clang, WP19)
#if defined(__GNUC__)
#define ELIM_NOINLINE __attribute__((noinline))
#else
#define ELIM_NOINLINE
#endif

template <class K>
ELIM_NOINLINE int narrow_invert(
    const packmat_field & f, Rows m, uint32_t n, uint32_t * perm, Poll & p)
{
    return NarrowW<K, NARROW_WORDS>::invert(f, m, n, perm, p);
}

// Column swaps of the inverse, in reverse order, on rows of s words; a
// swap ticks a word of each row. True if the caller must stop.
template <class K>
bool swap_columns(Rows m, uint32_t n, const uint32_t * perm, Poll & p)
{
    for (uint32_t k = n; k-- > 0;) {
        const uint32_t j = perm[k];
        if (j == k)
            continue;
        for (uint32_t i = 0; i < n; i++) {
            uint64_t *     row = m.row(i);
            const uint64_t x = K::cell(row, k);
            K::set_cell(row, k, K::cell(row, j));
            K::set_cell(row, j, x);
        }
        if (p.tick(n))
            return true;
    }
    return false;
}

// Table words of rank, determinant and packmat_echelon of nrows x ncols,
// and of the inverse of n x n, by their plans
template <class K>
size_t echelon_tables(const packmat_field * f, uint32_t nrows, uint32_t ncols)
{
    if (nrows == 0 || ncols == 0)
        return 0;
    return table_words(f->n,
                       Plan<K>(f->n, nrows, nrows < ncols ? nrows : ncols),
                       K::row_words(ncols));
}

template <class K>
size_t invert_tables(const packmat_field * f, uint32_t n)
{
    if (n == 0)
        return 0;
    return table_words(f->n, Plan<K>(f->n, n, n, true), K::row_words(n));
}

template <class K>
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
    const Rows    tr = { t ? t->w : 0, t ? K::row_words(t->ncols) : 0 };
    const Plan<K> plan(f.n, nr, nr < nc ? nr : nc);
    Elim<K>       e(f, m, nr, nc, t && t->ncols ? tr : Rows{ 0, 0 }, scratch,
              nr && nc ? table_words(f.n, plan, K::row_words(nc)) : 0, plan,
                    p);
    const int     st = e.echelon(flags, pivots, rank, det);
    p = e.poll;
    return st;
}

/****************************************************************************
**
**  The entries of the kernel tables, for a kind K
*/

template <class K>
size_t
echelon_scratch(const packmat_field * f, uint32_t nrows, uint32_t ncols)
{
    if (layout_rpw(K::CPW, ncols) > 1)
        return generic_echelon_scratch(f, nrows, ncols);
    return echelon_tables<K>(f, nrows, ncols) * sizeof(uint64_t);
}

template <class K>
int echelon(packmat_mat   m,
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
    if (layout_rpw(K::CPW, m.ncols) > 1 ||
        (t && layout_rpw(K::CPW, t->ncols) > 1))
        return generic_echelon(m, t, flags, pivots, rank, det, scratch, poll,
                               data);
    Poll       p(poll, data);
    const Rows mr = { m.w, K::row_words(m.ncols) };
    return run_echelon<K>(mr, m.nrows, m.ncols, t, flags, pivots, rank, det,
                          scratch, p, *m.f);
}

// Rank works on a^T (rank a = rank a^T) if a's rows share units and a^T's
// do not: a copy of a's rows, a unit each, would take up to cpw times a's
// words, a^T about as many
template <class K>
bool rank_on_transpose(uint32_t nrows, uint32_t ncols)
{
    return ncols > 0 && ncols <= K::CPW / 2 && nrows > K::CPW / 2;
}

// Rank and determinant: rows of a unit or more in a copy, then the tables
template <class K>
size_t rank_scratch(const packmat_field * f, uint32_t nrows, uint32_t ncols)
{
    if (rank_on_transpose<K>(nrows, ncols)) {
        const uint32_t t = nrows;
        nrows = ncols;
        ncols = t;
    }
    const size_t s = K::row_words(ncols);
    return words_bytes((uint64_t)nrows * s +
                       (narrow<K>(s, nrows, false)
                            ? 0
                            : echelon_tables<K>(f, nrows, ncols)));
}

// Words of the transposition buffer of transpose_rows, on the stack
const size_t TRANSPOSE_WORDS = 1024;

// transpose_rows by blocks of a's rows that are whole units of a and of c's
// rows, each transposed in a buffer, copied and ticked; at most cpw / 2
// rows at the end by cells. Out of line for its buffer.
template <class K>
ELIM_NOINLINE bool transpose_blocks(packmat_mat a, Rows c, Poll & p)
{
    const uint32_t nr = a.nrows, nc = a.ncols;
    const uint32_t rpw = layout_rpw(K::CPW, nc);
    uint32_t       step = K::CPW;
    while (step % rpw)
        step += K::CPW;
    // words of the buffer for `step` rows of a
    const size_t   sw = (size_t)nc * (step / K::CPW) * K::UNIT;
    const uint32_t R = (uint32_t)(TRANSPOSE_WORDS / sw) * step;
    uint64_t       t[TRANSPOSE_WORDS];
    uint32_t       i0 = 0;
    while (R > 0 && nr - i0 > K::CPW / 2) {
        const uint32_t    h = nr - i0 < R ? nr - i0 : R;
        const size_t      u = K::row_words(h);
        const packmat_mat blk =
            packmat_mat_view(a.f, a.w + (size_t)(i0 / rpw) * K::UNIT, h, nc);
        ops(a.f).transpose(packmat_mat_view(a.f, t, nc, h), blk);
        for (uint32_t j = 0; j < nc; j++)
            memcpy(c.row(j) + (size_t)(i0 / K::CPW) * K::UNIT, t + j * u,
                   u * sizeof(uint64_t));
        i0 += h;
        if (p.tick((uint64_t)nc * u))
            return true;
    }
    if (i0 == nr)
        return false;
    // fewer rows than make a unit of their own in a transposition
    const size_t lo = (size_t)(i0 / K::CPW) * K::UNIT;
    for (uint32_t j = 0; j < nc; j++)
        memset(c.row(j) + lo, 0, (c.s - lo) * sizeof(uint64_t));
    for (uint32_t i = i0; i < nr; i++) {
        const uint64_t * u = a.w + (size_t)(i / rpw) * K::UNIT;
        for (uint32_t j = 0; j < nc; j++)
            K::set_cell(c.row(j), i, K::cell(u, i % rpw * nc + j));
    }
    return p.tick((uint64_t)nc * (c.s - lo));
}

// a^T into the rows of c (rows at units), for a whose rows share units: at
// once if its words make one tick, else by blocks; a column is copied, as
// it has a row's layout. True if the caller must stop.
template <class K>
bool transpose_rows(packmat_mat a, Rows c, Poll & p)
{
    const uint64_t words = (uint64_t)a.ncols * c.s;
    if (a.ncols == 1)
        return copy_polled(c.w, a.w, c.s, p);
    if (words > POLL_WORK)
        return transpose_blocks<K>(a, c, p);
    ops(a.f).transpose(packmat_mat_view(a.f, c.w, a.ncols, a.nrows), a);
    return p.tick(words);
}

template <class K>
int rank(packmat_mat  a,
         uint32_t *   rank,
         void *       scratch,
         packmat_poll poll,
         void *       data)
{
    Poll     p(poll, data);
    uint32_t nr = a.nrows, nc = a.ncols;
    Rows     c = { static_cast<uint64_t *>(scratch), 0 };
    if (rank_on_transpose<K>(nr, nc)) {
        // a^T has rows at units
        c.s = K::row_words(nr);
        if (transpose_rows<K>(a, c, p))
            return PACKMAT_INTERRUPTED;
        nr = a.ncols;
        nc = a.nrows;
    }
    else {
        c.s = K::row_words(nc);
        if (K::copy_rows(c, a, p))
            return PACKMAT_INTERRUPTED;
    }
    if (narrow<K>(c.s, nr, false))
        return narrow_echelon<K>(*a.f, c, nr, nc, false, rank, 0, p);
    return run_echelon<K>(c, nr, nc, 0, ECHELON_STOP_ANYWHERE, 0, rank, 0,
                          c.w + (size_t)nr * c.s, p, *a.f);
}

template <class K>
size_t determinant_scratch(const packmat_field * f, uint32_t n)
{
    return rank_scratch<K>(f, n, n);
}

template <class K>
int determinant(packmat_mat  a,
                uint64_t *   det,
                void *       scratch,
                packmat_poll poll,
                void *       data)
{
    Poll       p(poll, data);
    const Rows c = { static_cast<uint64_t *>(scratch),
                     K::row_words(a.ncols) };
    if (K::copy_rows(c, a, p))
        return PACKMAT_INTERRUPTED;
    const int st =
        narrow<K>(c.s, a.nrows, false)
            ? narrow_echelon<K>(*a.f, c, a.nrows, a.ncols, true, 0, det, p)
            : run_echelon<K>(c, a.nrows, a.ncols, 0,
                             ECHELON_STOP_SINGULAR | ECHELON_STOP_ANYWHERE, 0,
                             0, det, c.w + (size_t)a.nrows * c.s, p, *a.f);
    if (st != PACKMAT_SINGULAR)
        return st;
    *det = 0;
    return PACKMAT_OK;
}

// The inverse: n indices, rows of a unit in a copy if a's share units, then
// the tables
inline uint64_t perm_words(uint32_t n)
{
    return ((uint64_t)n * sizeof(uint32_t) + 7) / 8;
}

template <class K>
size_t inverse_scratch(const packmat_field * f, uint32_t n)
{
    const size_t copy = layout_rpw(K::CPW, n) > 1 ? K::row_words(n) * n : 0;
    const size_t tables =
        narrow<K>(K::row_words(n), n, true) ? 0 : invert_tables<K>(f, n);
    return words_bytes(perm_words(n) + copy + tables);
}

template <class K>
int inverse(packmat_mat  dst,
            packmat_mat  a,
            void *       scratch,
            packmat_poll poll,
            void *       data)
{
    PACKMAT_ASSERT(a.f->prime && a.nrows == a.ncols);
    const uint32_t n = a.nrows;
    Poll           p(poll, data);
    uint32_t *     perm = static_cast<uint32_t *>(scratch);
    uint64_t *     rest = static_cast<uint64_t *>(scratch) + perm_words(n);
    // a's rows go to dst, or to a copy of a unit each
    const bool shared = layout_rpw(K::CPW, n) > 1;
    Rows       c = { dst.w, K::row_words(n) };
    if (shared) {
        c.w = rest;
        rest += K::row_words(n) * n;
        // valid after a stop; store_rows ORs the rows in
        memset(dst.w, 0, num_words(dst) * sizeof(uint64_t));
    }
    if (K::copy_rows(c, a, p))
        return PACKMAT_INTERRUPTED;
    int st;
    if (narrow<K>(c.s, n, true))
        st = narrow_invert<K>(*a.f, c, n, perm, p);
    else {
        const Plan<K> plan(a.f->n, n, n, true);
        Elim<K> e(*a.f, c, n, n, Rows{ 0, 0 }, rest, invert_tables<K>(a.f, n),
                  plan, p);
        st = e.invert(perm);
    }
    if (st != PACKMAT_OK)
        return st;
    if (swap_columns<K>(c, n, perm, p))
        return PACKMAT_INTERRUPTED;
    if (shared)
        K::store_rows(dst, c);
    return PACKMAT_OK;
}

}    // namespace

size_t
pk_echelon_scratch(const packmat_field * f, uint32_t nrows, uint32_t ncols)
{
    return echelon_scratch<PkSeams>(f, nrows, ncols);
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
    return echelon<PkSeams>(m, t, flags, pivots, rank, det, scratch, poll,
                            data);
}

size_t
gf3_echelon_scratch(const packmat_field * f, uint32_t nrows, uint32_t ncols)
{
    return echelon_scratch<Gf3Seams>(f, nrows, ncols);
}

int gf3_echelon(packmat_mat   m,
                packmat_mat * t,
                unsigned      flags,
                uint32_t *    pivots,
                uint32_t *    rank,
                uint64_t *    det,
                void *        scratch,
                packmat_poll  poll,
                void *        data)
{
    return echelon<Gf3Seams>(m, t, flags, pivots, rank, det, scratch, poll,
                             data);
}

namespace {

/****************************************************************************
**
**  From 65 to 175 rows M8's lanes invert faster than PK's tables (munk,
**  WP18: 1.04-1.37 times at 100 and 128 rows): the inverse goes through a
**  copy in M8 cells, about twice the bytes, whose conversions tick the
**  caller's poll.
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
    const size_t        s = PkSeams::row_words(n), s8 = layout_stride(8, n);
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

size_t pk_inverse_scratch(const packmat_field * f, uint32_t n)
{
    if (m8_inverse(n)) {
        const packmat_field f8 = m8_of(*f);
        return (perm_words(n) + m8_words(n)) * sizeof(uint64_t) +
               ops(&f8).invert_scratch(&f8, n);
    }
    return inverse_scratch<PkSeams>(f, n);
}

int pk_inverse(packmat_mat  dst,
               packmat_mat  a,
               void *       scratch,
               packmat_poll poll,
               void *       data)
{
    const uint32_t n = a.nrows;
    if (m8_inverse(n))
        return m8_invert(dst, a, static_cast<uint32_t *>(scratch),
                         static_cast<uint64_t *>(scratch) + perm_words(n),
                         poll, data);
    return inverse<PkSeams>(dst, a, scratch, poll, data);
}

}    // namespace

const WholeElim pk_whole_elim = {
    rank_scratch<PkSeams>, rank<PkSeams>,      determinant_scratch<PkSeams>,
    determinant<PkSeams>,  pk_inverse_scratch, pk_inverse
};

const WholeElim gf3_whole_elim = {
    rank_scratch<Gf3Seams>,        rank<Gf3Seams>,
    determinant_scratch<Gf3Seams>, determinant<Gf3Seams>,
    inverse_scratch<Gf3Seams>,     inverse<Gf3Seams>
};

}    // namespace packmat
