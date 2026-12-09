/****************************************************************************
**
**  This file is part of GAP, a system for computational discrete algebra.
**
**  Copyright of GAP belongs to its developers, whose names are too numerous
**  to list here. Please refer to the COPYRIGHT file for details.
**
**  SPDX-License-Identifier: GPL-2.0-or-later
**
**  The kind PK (pk.h): passes over words and rows, v * M, M * v, the dot
**  product and transposition on PK words; other products and elimination
**  by M8's kernels.
*/

#include "pk.h"

#include "lanes.h"

namespace packmat {

const unsigned Pk::B;
const uint32_t Pk::CPW;
const uint64_t Pk::MASK;
const uint64_t Pk::LOW;
const uint64_t Pk::GUARD;
const uint32_t PkRows::CPW;

namespace {

// Calls fn(k0, k1) on runs [k0, k1) of POLL_WORK of the words [0, words),
// the last one shorter, and ticks p by its length after each
template <class Fn>
int runs(size_t words, Poll & p, Fn fn)
{
    size_t k = 0;
    do {
        const size_t e = words - k > POLL_WORK ? k + POLL_WORK : words;
        fn(k, e);
        if (p.tick(e - k))
            return PACKMAT_INTERRUPTED;
        k = e;
    } while (k < words);
    return PACKMAT_OK;
}

// d[k] = op(a[k]) for k in [k0, k1). d == a takes a loop of its own, which
// needs no overlap test to be vectorised (as Narrow::lanes in modn.cc).
template <class Op>
inline void
map1(uint64_t * d, const uint64_t * a, size_t k0, size_t k1, Op op)
{
    if (d == a) {
        PACKMAT_IVDEP
        for (size_t k = k0; k < k1; k++)
            d[k] = op(d[k]);
        return;
    }
    PACKMAT_IVDEP
    for (size_t k = k0; k < k1; k++)
        d[k] = op(a[k]);
}

// d[k] = op(a[k], b[k]); d may be a or b
template <class Op>
inline void map2(uint64_t *       d,
                 const uint64_t * a,
                 const uint64_t * b,
                 size_t           k0,
                 size_t           k1,
                 Op               op)
{
    if (d == a) {
        PACKMAT_IVDEP
        for (size_t k = k0; k < k1; k++)
            d[k] = op(d[k], b[k]);
        return;
    }
    if (d == b) {
        PACKMAT_IVDEP
        for (size_t k = k0; k < k1; k++)
            d[k] = op(a[k], d[k]);
        return;
    }
    PACKMAT_IVDEP
    for (size_t k = k0; k < k1; k++)
        d[k] = op(a[k], b[k]);
}

}    // namespace

/****************************************************************************
**
**  Passes over words. The method of a multiple is chosen outside the
**  loops, so that each loop is straight code. The row passes hold copies
**  of the context and the scalar: where the compiler does not inline the
**  code of a run, it would reload them through a reference after every
**  store.
*/

void Pk::add_words(const packmat_field & f,
                   uint64_t *            d,
                   const uint64_t *      a,
                   const uint64_t *      b,
                   size_t                words)
{
    const packmat_field g = f;
    map2(d, a, b, 0, words,
         [g](uint64_t x, uint64_t y) { return add(g, x, y); });
}

void Pk::sub_words(const packmat_field & f,
                   uint64_t *            d,
                   const uint64_t *      a,
                   const uint64_t *      b,
                   size_t                words)
{
    const packmat_field g = f;
    map2(d, a, b, 0, words,
         [g](uint64_t x, uint64_t y) { return sub(g, x, y); });
}

void Pk::neg_words(const packmat_field & f,
                   uint64_t *            d,
                   const uint64_t *      a,
                   size_t                words)
{
    const packmat_field g = f;
    map1(d, a, 0, words, [g](uint64_t x) { return neg(g, x); });
}

void Pk::mul_words(const packmat_field & f,
                   uint64_t *            d,
                   const uint64_t *      a,
                   size_t                words,
                   const Scalar &        c)
{
    const packmat_field g = f;
    const uint64_t      P = ps(g);
    switch (c.how) {
    case ZERO:
        map1(d, a, 0, words, [](uint64_t) { return (uint64_t)0; });
        return;
    case ONE:
        if (d != a)
            map1(d, a, 0, words, [](uint64_t x) { return x; });
        return;
    case MINUS_ONE:
        map1(d, a, 0, words, [g](uint64_t x) { return neg(g, x); });
        return;
    default:
        if (c.t == 2 && !c.minus)
            map1(d, a, 0, words, [P](uint64_t x) { return times(x, 2, P); });
        else if (c.t == 2)
            map1(d, a, 0, words,
                 [P, g](uint64_t x) { return neg(g, times(x, 2, P)); });
        else if (!c.minus)
            map1(d, a, 0, words, [P](uint64_t x) { return times(x, 3, P); });
        else
            map1(d, a, 0, words,
                 [P, g](uint64_t x) { return neg(g, times(x, 3, P)); });
    }
}

void Pk::addmul_words(const packmat_field & f,
                      uint64_t *            d,
                      const uint64_t *      a,
                      size_t                words,
                      const Scalar &        c)
{
    const packmat_field g = f;
    const uint64_t      P = ps(g);
    switch (c.how) {
    case ZERO:
        return;
    case ONE:
        map2(d, d, a, 0, words,
             [g](uint64_t y, uint64_t x) { return add(g, y, x); });
        return;
    case MINUS_ONE:
        map2(d, d, a, 0, words,
             [g](uint64_t y, uint64_t x) { return sub(g, y, x); });
        return;
    default:
        if (c.t == 2 && !c.minus)
            map2(d, d, a, 0, words, [P, g](uint64_t y, uint64_t x) {
                return add(g, y, times(x, 2, P));
            });
        else if (c.t == 2)
            map2(d, d, a, 0, words, [P, g](uint64_t y, uint64_t x) {
                return sub(g, y, times(x, 2, P));
            });
        else if (!c.minus)
            map2(d, d, a, 0, words, [P, g](uint64_t y, uint64_t x) {
                return add(g, y, times(x, 3, P));
            });
        else
            map2(d, d, a, 0, words, [P, g](uint64_t y, uint64_t x) {
                return sub(g, y, times(x, 3, P));
            });
    }
}

int PkRows::add(const packmat_field & f,
                uint64_t *            d,
                const uint64_t *      a,
                const uint64_t *      b,
                uint32_t              cells,
                Poll &                p)
{
    const packmat_field g = f;
    return runs(pk_words(CPW, cells), p, [&](size_t k0, size_t k1) {
        K::add_words(g, d + k0, a + k0, b + k0, k1 - k0);
    });
}

int PkRows::sub(const packmat_field & f,
                uint64_t *            d,
                const uint64_t *      a,
                const uint64_t *      b,
                uint32_t              cells,
                Poll &                p)
{
    const packmat_field g = f;
    return runs(pk_words(CPW, cells), p, [&](size_t k0, size_t k1) {
        K::sub_words(g, d + k0, a + k0, b + k0, k1 - k0);
    });
}

int PkRows::neg(const packmat_field & f,
                uint64_t *            d,
                const uint64_t *      a,
                uint32_t              cells,
                Poll &                p)
{
    const packmat_field g = f;
    return runs(pk_words(CPW, cells), p, [&](size_t k0, size_t k1) {
        K::neg_words(g, d + k0, a + k0, k1 - k0);
    });
}

int PkRows::mul(const packmat_field & f,
                uint64_t *            d,
                const uint64_t *      a,
                uint32_t              cells,
                const Scalar &        c,
                Poll &                p)
{
    const packmat_field g = f;
    const Scalar        s = c;
    return runs(pk_words(CPW, cells), p, [&](size_t k0, size_t k1) {
        K::mul_words(g, d + k0, a + k0, k1 - k0, s);
    });
}

int PkRows::addmul(const packmat_field & f,
                   uint64_t *            d,
                   const uint64_t *      a,
                   uint32_t              cells,
                   const Scalar &        c,
                   Poll &                p)
{
    const packmat_field g = f;
    const Scalar        s = c;
    return runs(pk_words(CPW, cells), p, [&](size_t k0, size_t k1) {
        K::addmul_words(g, d + k0, a + k0, k1 - k0, s);
    });
}

/****************************************************************************
**
**  Scans
*/

int PkRows::first_nonzero(const uint64_t * a,
                          uint32_t         cells,
                          uint32_t *       pos,
                          Poll &           p)
{
    const size_t words = pk_words(CPW, cells);
    size_t       k = 0;
    do {
        const size_t e = words - k > POLL_WORK ? k + POLL_WORK : words;
        for (size_t t = k; t < e; t++) {
            if (a[t]) {
                if (p.tick(t + 1 - k))
                    return PACKMAT_INTERRUPTED;
                *pos = (uint32_t)(t * CPW + ctz64(a[t]) / K::B);
                return PACKMAT_OK;
            }
        }
        if (p.tick(e - k))
            return PACKMAT_INTERRUPTED;
        k = e;
    } while (k < words);
    *pos = cells;
    return PACKMAT_OK;
}

int PkRows::weight(const uint64_t * a, uint32_t cells, uint64_t * n, Poll & p)
{
    uint64_t  w = 0;
    const int st = runs(pk_words(CPW, cells), p, [&](size_t k0, size_t k1) {
        for (size_t k = k0; k < k1; k++)
            w += popcount64(K::nonzero_guards(a[k]));
    });
    if (st == PACKMAT_OK)
        *n = w;
    return st;
}

// PK word k gives M8 words 2k and 2k + 1, the second only if the row has
// cells there
int PkRows::unpack_m8(uint64_t *       d,
                      const uint64_t * a,
                      uint32_t         cells,
                      Poll &           p)
{
    const size_t words = pk_words(CPW, cells);
    const bool   odd = pk_words(8, cells) % 2 == 1;
    return runs(words, p, [&](size_t k0, size_t k1) {
        const size_t full = odd && k1 == words ? k1 - 1 : k1;
        for (size_t k = k0; k < full; k++) {
            d[2 * k] = Pk::to_bytes(a[k]);
            d[2 * k + 1] = Pk::to_bytes(a[k] >> 32);
        }
        if (full < k1)
            d[2 * full] = Pk::to_bytes(a[full]);
    });
}

int PkRows::pack_m8(uint64_t *       d,
                    const uint64_t * a,
                    uint32_t         cells,
                    Poll &           p)
{
    const size_t words = pk_words(CPW, cells);
    const bool   odd = pk_words(8, cells) % 2 == 1;
    return runs(words, p, [&](size_t k0, size_t k1) {
        const size_t full = odd && k1 == words ? k1 - 1 : k1;
        for (size_t k = k0; k < full; k++) {
            const uint64_t lo = Pk::from_bytes(a[2 * k]);
            d[k] = lo | Pk::from_bytes(a[2 * k + 1]) << 32;
        }
        if (full < k1)
            d[full] = Pk::from_bytes(a[2 * full]);
    });
}

namespace {

// The context of M8 for the same p: M8's kernels read nothing else
packmat_field m8_field(const packmat_field & f)
{
    packmat_field g = f;
    g.kind = PACKMAT_M8;
    g.bits = 8;
    g.cpw = 8;
    g.ranked = 0;
    return g;
}

/****************************************************************************
**
**  v * M on PK words: for t <= (p - 1) / 2, acc[t - 1] sums the rows of M
**  whose entry in v is t, minus those whose entry is p - t; then d is the
**  sum of t acc[t - 1]. Columns go in chunks of CHUNK words, so that the
**  sums stay on the stack. Ticks the words of each row added, and those of
**  d.
*/

const size_t CHUNK = 256;

// Calls fn(j, x) for each nonzero cell x of the vector v, at index j, until
// fn returns true; then returns true
template <class Fn>
inline bool for_nonzero_entries(packmat_mat v, Fn fn)
{
    const size_t words = num_words(v);
    for (size_t k = 0; k < words; k++) {
        const uint64_t w = v.w[k];
        for (uint64_t g = Pk::nonzero_guards(w); g; g &= g - 1) {
            const unsigned c = ctz64(g) / Pk::B;
            if (fn((uint32_t)(k * Pk::CPW + c),
                   (w >> (c * Pk::B)) & Pk::MASK))
                return true;
        }
    }
    return false;
}

int vec_mul(packmat_mat d, packmat_mat v, packmat_mat m, Poll & p)
{
    const packmat_field f = *d.f;
    const uint64_t      P = Pk::ps(f);
    const unsigned      T = (unsigned)(f.n - 1) / 2;
    const uint32_t      n = m.ncols;

    // rows that share words: one word each
    if (n <= Pk::CPW / 2) {
        uint64_t   acc[3] = { 0, 0, 0 };
        const bool stop = for_nonzero_entries(v, [&](uint32_t j, uint64_t x) {
            const uint64_t row = Pk::shared_row(m, j);
            if (x <= T)
                acc[x - 1] = Pk::add(f, acc[x - 1], row);
            else
                acc[f.n - x - 1] = Pk::sub(f, acc[f.n - x - 1], row);
            return p.tick(1);
        });
        if (stop)
            return PACKMAT_INTERRUPTED;
        uint64_t r = Pk::add(f, acc[0], Pk::times(acc[1], 2, P));
        if (T == 3)
            r = Pk::add(f, r, Pk::times(acc[2], 3, P));
        d.w[0] = r;
        return p.tick(1) ? PACKMAT_INTERRUPTED : PACKMAT_OK;
    }

    const size_t s = layout_stride(Pk::CPW, n);
    for (size_t w0 = 0; w0 < s; w0 += CHUNK) {
        const size_t cw = s - w0 < CHUNK ? s - w0 : CHUNK;
        uint64_t     acc[3][CHUNK];
        for (unsigned t = 0; t < T; t++)
            memset(acc[t], 0, cw * sizeof(uint64_t));
        const bool stop = for_nonzero_entries(v, [&](uint32_t j, uint64_t x) {
            const uint64_t * row = m.w + j * s + w0;
            if (x <= T)
                Pk::add_words(f, acc[x - 1], acc[x - 1], row, cw);
            else
                Pk::sub_words(f, acc[f.n - x - 1], acc[f.n - x - 1], row, cw);
            return p.tick(cw);
        });
        if (stop)
            return PACKMAT_INTERRUPTED;
        uint64_t * dw = d.w + w0;
        for (size_t k = 0; k < cw; k++) {
            uint64_t r = Pk::add(f, acc[0][k], Pk::times(acc[1][k], 2, P));
            if (T == 3)
                r = Pk::add(f, r, Pk::times(acc[2][k], 3, P));
            dw[k] = r;
        }
        if (p.tick(cw))
            return PACKMAT_INTERRUPTED;
    }
    return PACKMAT_OK;
}

/****************************************************************************
**
**  Dot products. Byte e of a word holds cells 2e and 2e + 1, so a row
**  times a vector is the sum of (byte & 15) lo[e] + (byte >> 4) hi[e] over
**  the bytes of the row, with lo[e] and hi[e] the vector's cells 2e and 2e
**  + 1, split from its bytes once per DOT_CHUNK words. Compilers vectorise
**  this; the same byte of the row and of the vector holds the same cells
**  on any byte order.
*/

const size_t DOT_CHUNK = 64;

// lo, hi = the cells of the bytes of `words` words of v
inline void split(unsigned char *  lo,
                  unsigned char *  hi,
                  const uint64_t * v,
                  size_t           words)
{
    const unsigned char * vb = reinterpret_cast<const unsigned char *>(v);
    for (size_t e = 0; e < 8 * words; e++) {
        lo[e] = vb[e] & 15;
        hi[e] = vb[e] >> 4;
    }
}

// The sum of the products of the cells of `words` words of a with lo and
// hi; at most 16 DOT_CHUNK 36 < 2^32. Two sums of products of bytes, which
// clang forms by dot-product instructions; one sum of both it does not.
inline uint32_t nib_dot(const uint64_t *      a,
                        const unsigned char * lo,
                        const unsigned char * hi,
                        size_t                words)
{
    const unsigned char * ab = reinterpret_cast<const unsigned char *>(a);
    uint32_t              s = 0, t = 0;
    for (size_t e = 0; e < 8 * words; e++) {
        s += (uint32_t)(unsigned char)(ab[e] & 15) * lo[e];
        t += (uint32_t)(unsigned char)(ab[e] >> 4) * hi[e];
    }
    return s + t;
}

}    // namespace

/****************************************************************************
**
**  Transposition by blocks of 16 x 16 cells, 16 words: swapping the
**  off-diagonal blocks of 8, 4, 2 and 1 cells transposes a block in place.
**  A row of at most 8 cells that shares its word is a block's word of its
**  own.
*/

namespace {

// Swaps the cells of x[r] under mask << sh with those of x[r + h] under
// mask, for the rows r of each pair of h-row groups
inline void swap_blocks(uint64_t * x, unsigned h, unsigned sh, uint64_t mask)
{
    for (unsigned r = 0; r < 16; r++) {
        if (r & h)
            continue;
        const uint64_t t = ((x[r] >> sh) ^ x[r + h]) & mask;
        x[r] ^= t << sh;
        x[r + h] ^= t;
    }
}

inline void transpose16(uint64_t * x)
{
    swap_blocks(x, 8, 32, 0x00000000ffffffffull);
    swap_blocks(x, 4, 16, 0x0000ffff0000ffffull);
    swap_blocks(x, 2, 8, 0x00ff00ff00ff00ffull);
    swap_blocks(x, 1, 4, 0x0f0f0f0f0f0f0f0full);
}

}    // namespace

template <>
void Generic<Pk>::transpose(packmat_mat d, packmat_mat a)
{
    const uint32_t nr = a.nrows, nc = a.ncols;
    const uint32_t ra = layout_rpw(CPW, nc), rd = layout_rpw(CPW, nr);
    const size_t   sa = ra > 1 ? 1 : layout_stride(CPW, nc);
    const size_t   sd = layout_stride(CPW, nr);
    // rows of d that share words are ORed in; other words of d are written
    // once
    if (rd > 1)
        zero(d);
    for (uint32_t i0 = 0; i0 < nr; i0 += CPW) {
        for (size_t k = 0; k < sa; k++) {
            uint64_t x[16];
            for (uint32_t r = 0; r < 16; r++)
                x[r] = i0 + r >= nr ? 0
                       : ra > 1     ? Pk::shared_row(a, i0 + r)
                                    : a.w[(i0 + r) * sa + k];
            transpose16(x);
            for (uint32_t c = 0; c < 16 && k * CPW + c < nc; c++) {
                const size_t j = k * CPW + c;
                if (rd > 1)
                    d.w[j / rd] |= x[c] << (j % rd * nr * B);
                else
                    d.w[j * sd + i0 / CPW] = x[c];
            }
        }
    }
}

uint64_t Pk::dot(packmat_mat a, packmat_mat b)
{
    const size_t words = num_words(a);
    uint64_t     s = 0;
    for (size_t k0 = 0; k0 < words; k0 += DOT_CHUNK) {
        const size_t  cw = words - k0 < DOT_CHUNK ? words - k0 : DOT_CHUNK;
        unsigned char lo[8 * DOT_CHUNK], hi[8 * DOT_CHUNK];
        split(lo, hi, b.w + k0, cw);
        s += nib_dot(a.w + k0, lo, hi, cw);
    }
    return mod_reduce(*a.f, s);
}

// d[i] = row i of m times v, by chunks of DOT_CHUNK words of v: entry i of
// d holds the residue of the chunks so far. Ticks 1 + the words of each
// chunk of each row.
int Pk::mat_mul_vec(packmat_mat  d,
                    packmat_mat  m,
                    packmat_mat  v,
                    packmat_poll poll,
                    void *       data)
{
    Generic<Pk>::zero(d);
    Poll p(poll, data);
    if (p.tick(num_words(d)))
        return PACKMAT_INTERRUPTED;
    const packmat_field f = *d.f;
    const uint32_t      nc = m.ncols;
    if (nc == 0)
        return PACKMAT_OK;
    if (nc <= CPW / 2) {
        unsigned char lo[8], hi[8];
        split(lo, hi, v.w, 1);
        for (uint32_t i = 0; i < m.nrows; i++) {
            const uint64_t row = Pk::shared_row(m, i);
            d.w[i / CPW] |= mod_reduce(f, nib_dot(&row, lo, hi, 1))
                            << (i % CPW * B);
            if (p.tick(2))
                return PACKMAT_INTERRUPTED;
        }
        return PACKMAT_OK;
    }
    const size_t s = layout_stride(CPW, nc);
    for (size_t k0 = 0; k0 < s; k0 += DOT_CHUNK) {
        const size_t  cw = s - k0 < DOT_CHUNK ? s - k0 : DOT_CHUNK;
        unsigned char lo[8 * DOT_CHUNK], hi[8 * DOT_CHUNK];
        split(lo, hi, v.w + k0, cw);
        for (uint32_t i = 0; i < m.nrows; i++) {
            uint64_t &     w = d.w[i / CPW];
            const unsigned sh = i % CPW * B;
            const uint64_t r =
                mod_reduce(f, ((w >> sh) & MASK) +
                                  nib_dot(m.w + i * s + k0, lo, hi, cw));
            w = (w & ~(MASK << sh)) | r << sh;
            if (p.tick(1 + cw))
                return PACKMAT_INTERRUPTED;
        }
    }
    return PACKMAT_OK;
}

// Blocked products by M8's panels (lanes.cc), with their scratch; the
// others row by row, as v * M on PK words
size_t
Pk::mul_scratch(const packmat_field *, uint32_t m, uint32_t k, uint32_t n)
{
    return blocked(m, k, n) ? pk_lane_mul_scratch(k, n) : 0;
}

int Pk::product(packmat_mat  d,
                packmat_mat  a,
                packmat_mat  b,
                void *       scratch,
                packmat_poll poll,
                void *       data)
{
    Generic<Pk>::zero(d);
    Poll p(poll, data);
    if (p.tick(num_words(d)))
        return PACKMAT_INTERRUPTED;
    const uint32_t m = a.nrows, k = a.ncols, n = b.ncols;
    if (m == 0 || k == 0 || n == 0)
        return PACKMAT_OK;
    if (blocked(m, k, n))
        return pk_lane_product(m8_field(*d.f), d, a, b, scratch, p);

    // a row of a or d that shares a word is a word of its own here
    const bool   ashared = layout_rpw(CPW, k) > 1;
    const bool   dshared = layout_rpw(CPW, n) > 1;
    const size_t sa = layout_stride(CPW, k), sd = layout_stride(CPW, n);
    for (uint32_t i = 0; i < m; i++) {
        uint64_t   ai = 0, di = 0;
        uint64_t * aw = a.w + i * sa;
        uint64_t * dw = dshared ? &di : d.w + i * sd;
        if (ashared) {
            ai = shared_row(a, i);
            aw = &ai;
        }
        if (vec_mul(packmat_vec_view(d.f, dw, n),
                    packmat_vec_view(a.f, aw, k), b, p))
            return PACKMAT_INTERRUPTED;
        if (dshared) {
            const uint32_t r = layout_rpw(CPW, n);
            d.w[i / r] |= di << (i % r * n * B);
        }
    }
    return PACKMAT_OK;
}

/****************************************************************************
**
**  Elimination on PK words is the generic code. From LANE_ELIM_MIN rows and
**  columns on, where M8 eliminates in lanes, packmat_rank,
**  packmat_determinant and packmat_inverse eliminate in M8 cells instead,
**  in their working copy (echelon.cc), which these convert to and from.
*/

namespace {

int work_field(const packmat_field * f,
               uint32_t              nrows,
               uint32_t              ncols,
               packmat_field *       w)
{
    if (nrows < LANE_ELIM_MIN || ncols < LANE_ELIM_MIN)
        return 0;
    *w = m8_field(*f);
    return 1;
}

// w = a, w an M8 view of a's dimensions; work_field gives M8 only to
// matrices of at least 12 columns, whose rows share no word in either kind
void to_m8(packmat_mat w, packmat_mat a)
{
    PACKMAT_ASSERT(a.ncols >= LANE_ELIM_MIN);
    const size_t s = layout_stride(Pk::CPW, a.ncols);
    const size_t s8 = layout_stride(8, a.ncols);
    Poll         p(0, 0);
    for (uint32_t i = 0; i < a.nrows; i++)
        PkRows::unpack_m8(w.w + i * s8, a.w + i * s, a.ncols, p);
}

// d = w, the inverse of to_m8
void from_m8(packmat_mat d, packmat_mat w)
{
    PACKMAT_ASSERT(d.ncols >= LANE_ELIM_MIN);
    const size_t s = layout_stride(Pk::CPW, d.ncols);
    const size_t s8 = layout_stride(8, d.ncols);
    Poll         p(0, 0);
    for (uint32_t i = 0; i < d.nrows; i++)
        PkRows::pack_m8(d.w + i * s, w.w + i * s8, d.ncols, p);
}

}    // namespace

const Kernels pk_kernels = cell_kernels<4>();
const Ops     pk_ops = make_ops<Pk>(generic_echelon_scratch,
                                    generic_echelon,
                                    generic_invert_scratch,
                                    generic_invert,
                                    work_field,
                                    to_m8,
                                    from_m8);

}    // namespace packmat
