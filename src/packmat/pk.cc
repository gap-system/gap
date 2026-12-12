/****************************************************************************
**
**  This file is part of GAP, a system for computational discrete algebra.
**
**  Copyright of GAP belongs to its developers, whose names are too numerous
**  to list here. Please refer to the COPYRIGHT file for details.
**
**  SPDX-License-Identifier: GPL-2.0-or-later
**
**  The kind PK (pk.h): passes over words, v * M, M * v, the dot product,
**  transposition and products on PK words, products also by M8's panel
**  kernel. Elimination is in pkelim.cc.
*/

#include "pk.h"

#include "lanes.h"

namespace packmat {

const unsigned Pk::B;
const uint32_t Pk::CPW;
const uint64_t Pk::MASK;
const uint64_t Pk::LOW;
const uint64_t Pk::GUARD;

namespace {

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
**  v * M on PK words: acc[x] sums the rows of M whose entry in v is x, x in
**  [1, p); then d is the sum over t <= (p - 1) / 2 of t (acc[t] - acc[p -
**  t]). Indexing the sums by the entry needs no branch on it. Columns go in
**  chunks of CHUNK words, so that the sums stay on the stack. Ticks the
**  words of each row added, and those of d. Rows of 2 or 3 words go by
**  vec_mul_lanes instead.
*/

const size_t CHUNK = 128;

// Words of a vector of len cells, without the divisions of plain_words
inline size_t pk_vec_words(uint32_t len)
{
    return len / Pk::CPW + (len % Pk::CPW != 0);
}

// Calls fn(j, x) for each nonzero cell x of the vector v, at index j, until
// fn returns true; then returns true
template <class Fn>
inline bool for_nonzero_entries(packmat_mat v, Fn fn)
{
    const size_t words = pk_vec_words(v.ncols);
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

// Word k of d from the sums acc[x], each `stride` words apart
inline uint64_t combine(const packmat_field & f,
                        const uint64_t *      acc,
                        size_t                stride,
                        size_t                k)
{
    const uint64_t P = Pk::ps(f);
    const uint64_t n = f.n;
    uint64_t       r = Pk::sub(f, acc[stride + k], acc[(n - 1) * stride + k]);
    r = Pk::add(
        f, r,
        Pk::times(Pk::sub(f, acc[2 * stride + k], acc[(n - 2) * stride + k]),
                  2, P));
    if (n == 7)
        r = Pk::add(
            f, r,
            Pk::times(Pk::sub(f, acc[3 * stride + k], acc[4 * stride + k]), 3,
                      P));
    return r;
}

// vec_mul for rows of W words, with W known to the compiler; for W > 1 two
// sets of sums for alternate entries, so that an entry rarely waits for the
// sum that the one before it changed
template <unsigned W>
int vec_mul_words(const packmat_field & f,
                  packmat_mat           d,
                  packmat_mat           v,
                  packmat_mat           m,
                  Poll &                p)
{
    const packmat_field g = f;
    Poll                q = p;
    uint64_t            acc[2][7 * W] = {};
    // one set for rows of a word, whose merge would cost as much
    const unsigned flip = W > 1 ? 1 : 0;
    unsigned       par = 0;
    const bool stop = for_nonzero_entries(v, [&, g](uint32_t j, uint64_t x) {
        const uint64_t * row = m.w + (size_t)j * W;
        uint64_t *       ax = acc[par] + x * W;
        par ^= flip;
        for (unsigned k = 0; k < W; k++)
            ax[k] = Pk::add(g, ax[k], row[k]);
        return q.tick(W);
    });
    if (stop) {
        p = q;
        return PACKMAT_INTERRUPTED;
    }
    if (flip)
        for (unsigned k = 0; k < 7 * W; k++)
            acc[0][k] = Pk::add(g, acc[0][k], acc[1][k]);
    for (unsigned k = 0; k < W; k++)
        d.w[k] = combine(g, acc[0], W, k);
    const bool st = q.tick(W);
    p = q;
    return st ? PACKMAT_INTERRUPTED : PACKMAT_OK;
}

// vec_mul for rows of W words in 16-bit lanes, a lane per cell: the sums of
// products of up to LANE_ROWS rows, below 6 + 36 LANE_ROWS < 43690, are
// reduced by (x * m18) >> 18 = floor(x / p), m18 = ceil(2^18 / p). Byte e
// of a word holds the same two cells in rows, v and d, on any byte order.
// Ticks W for each row.
const uint32_t LANE_ROWS = 1024;

template <unsigned W>
int vec_mul_lanes(const packmat_field & f,
                  packmat_mat           d,
                  packmat_mat           v,
                  packmat_mat           m,
                  Poll &                p)
{
    const uint32_t P = (uint32_t)f.n;
    const uint32_t m18 = (uint32_t)((((uint64_t)1 << 18) + P - 1) / P);
    const uint32_t k = m.nrows;
    Poll           q = p;
    uint16_t       lo[8 * W] = {}, hi[8 * W] = {};
    for (uint64_t t0 = 0; t0 < k; t0 += LANE_ROWS) {
        const uint64_t t1 = k - t0 < LANE_ROWS ? k : t0 + LANE_ROWS;
        for (uint64_t t = t0; t < t1; t++) {
            const uint16_t c =
                (uint16_t)((v.w[t / Pk::CPW] >> (t % Pk::CPW * Pk::B)) &
                           Pk::MASK);
            const unsigned char * b =
                reinterpret_cast<const unsigned char *>(m.w + (size_t)t * W);
            for (unsigned e = 0; e < 8 * W; e++) {
                lo[e] = (uint16_t)(lo[e] + c * (b[e] & 15));
                hi[e] = (uint16_t)(hi[e] + c * (b[e] >> 4));
            }
            if (q.tick(W)) {
                p = q;
                return PACKMAT_INTERRUPTED;
            }
        }
        for (unsigned e = 0; e < 8 * W; e++) {
            lo[e] = (uint16_t)(lo[e] - P * ((lo[e] * m18) >> 18));
            hi[e] = (uint16_t)(hi[e] - P * ((hi[e] * m18) >> 18));
        }
    }
    unsigned char * db = reinterpret_cast<unsigned char *>(d.w);
    for (unsigned e = 0; e < 8 * W; e++)
        db[e] = (unsigned char)(lo[e] | hi[e] << 4);
    p = q;
    return PACKMAT_OK;
}

// v * M for at most SPARSE nonzero entries x of v, at j: d += x row j of
// m; sums per entry value would cost more to set up and combine. Ticks
// the words of each row.
const unsigned SPARSE = 4;

bool sparse_vec_mul(const packmat_field & f,
                    packmat_mat           d,
                    packmat_mat           v,
                    packmat_mat           m,
                    Poll &                p)
{
    const uint32_t n = m.ncols;
    const size_t   rw = n <= Pk::CPW / 2 ? 1 : layout_stride(Pk::CPW, n);
    return for_nonzero_entries(v, [&](uint32_t j, uint64_t x) {
        const Pk::Scalar c = Pk::scalar(f, x);
        if (n <= Pk::CPW / 2)
            d.w[0] = Pk::addmul(f, d.w[0], Pk::shared_row(m, j), c);
        else
            Pk::addmul_words(f, d.w, m.w + j * rw, rw, c);
        return p.tick(rw);
    });
}

// d zero; first the scan of v, ticked, which is all the work of a zero v
int vec_mul(packmat_mat d, packmat_mat v, packmat_mat m, Poll & p)
{
    const packmat_field f = *d.f;
    const uint32_t      n = m.ncols;

    const size_t vw = pk_vec_words(v.ncols);
    unsigned     cnt = 0;
    for (size_t w = 0; w < vw && cnt <= SPARSE; w++)
        cnt += popcount64(Pk::nonzero_guards(v.w[w]));
    if (p.tick(vw))
        return PACKMAT_INTERRUPTED;
    if (cnt <= SPARSE)
        return sparse_vec_mul(f, d, v, m, p) ? PACKMAT_INTERRUPTED
                                             : PACKMAT_OK;

    // rows that share words: one word each
    if (n <= Pk::CPW / 2) {
        uint64_t   acc[7] = { 0, 0, 0, 0, 0, 0, 0 };
        Poll       q = p;
        const bool stop = for_nonzero_entries(v, [&](uint32_t j, uint64_t x) {
            acc[x] = Pk::add(f, acc[x], Pk::shared_row(m, j));
            return q.tick(1);
        });
        p = q;
        if (stop)
            return PACKMAT_INTERRUPTED;
        d.w[0] = combine(f, acc, 1, 0);
        return p.tick(1) ? PACKMAT_INTERRUPTED : PACKMAT_OK;
    }

    const size_t s = layout_stride(Pk::CPW, n);
    switch (s) {
    case 1:
        return vec_mul_words<1>(f, d, v, m, p);
    case 2:
        return vec_mul_lanes<2>(f, d, v, m, p);
    case 3:
        return vec_mul_lanes<3>(f, d, v, m, p);
    case 4:
        return vec_mul_words<4>(f, d, v, m, p);
    default:
        break;
    }
    // p = 7: the sums in excess form (Pk::add_excess7)
    const bool ex = f.n == 7;
    Poll       q = p;
    for (size_t w0 = 0; w0 < s; w0 += CHUNK) {
        const size_t cw = s - w0 < CHUNK ? s - w0 : CHUNK;
        uint64_t     acc[7 * CHUNK];
        for (size_t k = cw; k < f.n * cw; k++)
            acc[k] = ex ? Pk::LOW : 0;
        const bool stop =
            for_nonzero_entries(v, [&, f](uint32_t j, uint64_t x) {
                const uint64_t * row = m.w + j * s + w0;
                uint64_t *       ax = acc + x * cw;
                if (ex)
                    for (size_t k = 0; k < cw; k++)
                        ax[k] = Pk::add_excess7(row[k], ax[k]) + Pk::LOW;
                else
                    for (size_t k = 0; k < cw; k++)
                        ax[k] = Pk::add(f, ax[k], row[k]);
                return q.tick(cw);
            });
        if (stop) {
            p = q;
            return PACKMAT_INTERRUPTED;
        }
        if (ex)
            for (size_t k = cw; k < f.n * cw; k++)
                acc[k] -= Pk::LOW;
        uint64_t * dw = d.w + w0;
        for (size_t k = 0; k < cw; k++)
            dw[k] = combine(f, acc, cw, k);
        if (q.tick(cw)) {
            p = q;
            return PACKMAT_INTERRUPTED;
        }
    }
    p = q;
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
    // a vector has the same words as a row and as a column
    if (nr == 1 || nc == 1) {
        memcpy(d.w, a.w, plain_words(a) * sizeof(uint64_t));
        return;
    }
    const uint32_t ra = layout_rpw(CPW, nc), rd = layout_rpw(CPW, nr);
    const size_t   sa = ra > 1 ? 1 : layout_stride(CPW, nc);
    const size_t   sd = layout_stride(CPW, nr);
    // rows of d that share words are ORed in; other words of d are written
    // once
    if (rd > 1)
        zero(d);
    for (uint64_t i0 = 0; i0 < nr; i0 += CPW) {
        for (size_t k = 0; k < sa; k++) {
            uint64_t x[16];
            for (uint32_t r = 0; r < 16; r++)
                x[r] = i0 + r >= nr ? 0
                       : ra > 1     ? Pk::shared_row(a, (uint32_t)(i0 + r))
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
    const size_t words = plain_words(a);
    uint64_t     s = 0;
    for (size_t k0 = 0; k0 < words; k0 += DOT_CHUNK) {
        const size_t  cw = words - k0 < DOT_CHUNK ? words - k0 : DOT_CHUNK;
        unsigned char lo[8 * DOT_CHUNK], hi[8 * DOT_CHUNK];
        split(lo, hi, b.w + k0, cw);
        s += nib_dot(a.w + k0, lo, hi, cw);
    }
    return mod_reduce(*a.f, s);
}

// The dot product of rows of at most 8 cells by multiplications of words:
// their even and their odd cells as bytes, times those of the vector in
// reversed byte order, hold the sum of their products in byte 3, since no
// byte of the product passes 4 * 36 < 256
struct SwarVec {
    uint64_t e, o;

    static uint64_t reversed(uint64_t x)
    {
        return (x & 0xff) << 24 | (x & 0xff00) << 8 | (x >> 8 & 0xff00) |
               x >> 24;
    }

    explicit SwarVec(uint64_t v)
        : e(reversed(v & 0x0f0f0f0f)), o(reversed(v >> 4 & 0x0f0f0f0f))
    {
    }

    uint64_t dot(uint64_t x) const
    {
        return ((x & 0x0f0f0f0f) * e >> 24 & 0xff) +
               ((x >> 4 & 0x0f0f0f0f) * o >> 24 & 0xff);
    }
};

// d[i] = row i of m times v, by chunks of DOT_CHUNK words of v: entry i of
// d holds the residue of the chunks so far; the 16 entries of a word of d
// are stored at once. Rows that share words by SwarVec. Ticks 1 + the words
// of each chunk of each row.
int Pk::mat_mul_vec(packmat_mat  d,
                    packmat_mat  m,
                    packmat_mat  v,
                    packmat_poll poll,
                    void *       data)
{
    Generic<Pk>::zero(d);
    Poll p(poll, data);
    if (p.tick(plain_words(d)))
        return PACKMAT_INTERRUPTED;
    const SmallMod mod(d.f->n);
    const uint32_t nc = m.ncols, nr = m.nrows;
    if (nc == 0)
        return PACKMAT_OK;
    if (nc <= CPW / 2) {
        const SwarVec sv(v.w[0]);
        for (uint64_t i0 = 0; i0 < nr; i0 += CPW) {
            const uint64_t i1 = nr - i0 < CPW ? nr : i0 + CPW;
            uint64_t       w = 0;
            for (uint64_t i = i0; i < i1; i++) {
                const uint64_t row = Pk::shared_row(m, (uint32_t)i);
                w |= mod(sv.dot(row)) << ((i - i0) * B);
                if (p.tick(2))
                    return PACKMAT_INTERRUPTED;
            }
            d.w[i0 / CPW] = w;
        }
        return PACKMAT_OK;
    }
    const size_t s = layout_stride(CPW, nc);
    for (size_t k0 = 0; k0 < s; k0 += DOT_CHUNK) {
        const size_t  cw = s - k0 < DOT_CHUNK ? s - k0 : DOT_CHUNK;
        unsigned char lo[8 * DOT_CHUNK], hi[8 * DOT_CHUNK];
        split(lo, hi, v.w + k0, cw);
        for (uint64_t i0 = 0; i0 < nr; i0 += CPW) {
            const uint64_t i1 = nr - i0 < CPW ? nr : i0 + CPW;
            const uint64_t old = d.w[i0 / CPW];
            uint64_t       w = 0;
            for (uint64_t i = i0; i < i1; i++) {
                const unsigned sh = (i - i0) * B;
                const uint64_t r = mod(((old >> sh) & MASK) +
                                       nib_dot(m.w + i * s + k0, lo, hi, cw));
                w |= r << sh;
                // a stop leaves d's word as it was, also a valid object
                if (p.tick(1 + cw))
                    return PACKMAT_INTERRUPTED;
            }
            d.w[i0 / CPW] = w;
        }
    }
    return PACKMAT_OK;
}

/****************************************************************************
**
**  Products. Routes by shape (pk_mul_route):
**  - grease: rows of a and b at words. For each group of l rows of b, a
**    table of their p^l combinations, each entry one addition from an
**    earlier one; each row of d adds the entries that its cells of a
**    select, g tables per pass over the rows of d. Columns go by slices of
**    words, so that the tables fit in GREASE_WORDS of scratch. For p = 7
**    the entries are in excess form, which saves two operations a word.
**  - panels: M8's panel kernel (lanes.cc), with M8's scratch.
**  - rows: each row of a as v * M, for fewer than BLOCKED_DIM rows of a or
**    columns of b.
*/

uint32_t pk_mul_route_override = 0;
uint32_t pk_grease_override[3] = { 0, 0, 0 };

namespace {

const size_t   GREASE_WORDS = ((size_t)256 << 10) / sizeof(uint64_t);
const unsigned GREASE_L_MAX = 6;
const unsigned GREASE_G_MAX = 4;

struct GreasePlan {
    unsigned l, g;     // rows of b per table, tables per pass
    uint32_t e;        // p^l
    size_t   slice;    // words of a table entry
};

// Measured on munk (WP18): p = 5 takes tables of 3 rows, 2 a pass; p = 7,
// whose excess form makes adding cheaper than building tables, takes
// tables of 2 rows, 3 a pass from 800 rows of a on
GreasePlan grease_plan(uint64_t p, uint32_t m, uint32_t k, uint32_t n)
{
    GreasePlan g;
    g.l = p == 5 ? 3 : 2;
    if (g.l > k)
        g.l = k;
    if (pk_grease_override[0])
        g.l = pk_grease_override[0] < GREASE_L_MAX ? pk_grease_override[0]
                                                   : GREASE_L_MAX;
    g.e = 1;
    for (unsigned t = 0; t < g.l; t++)
        g.e *= (uint32_t)p;
    // tables of entries of two words at least
    while (g.l > 1 && 2 * (size_t)g.e > GREASE_WORDS) {
        g.l--;
        g.e /= (uint32_t)p;
    }
    const uint32_t groups = (k + g.l - 1) / g.l;
    const uint32_t o = pk_grease_override[1];
    g.g = o                    ? (o < GREASE_G_MAX ? o : GREASE_G_MAX)
          : p == 7 && m >= 800 ? 3
                               : 2;
    while (g.g > 1 && (g.g > groups || 2 * (size_t)g.g * g.e > GREASE_WORDS))
        g.g--;
    const size_t width = layout_stride(Pk::CPW, n);
    g.slice = GREASE_WORDS / ((size_t)g.g * g.e);
    if (pk_grease_override[2] && pk_grease_override[2] < g.slice)
        g.slice = pk_grease_override[2];
    if (g.slice > width)
        g.slice = width;
    return g;
}

size_t grease_scratch(uint64_t p, uint32_t m, uint32_t k, uint32_t n)
{
    const GreasePlan g = grease_plan(p, m, k, n);
    return (size_t)g.g * g.e * g.slice * sizeof(uint64_t);
}

// Table T of the combinations of the `len` rows of b from row r on, words
// [o, o + w); for p = 7 in excess form (Pk::add_excess7)
inline void grease_table(const packmat_field & f,
                         uint64_t *            T,
                         packmat_mat           b,
                         size_t                sb,
                         uint32_t              r,
                         unsigned              len,
                         size_t                o,
                         size_t                w)
{
    const packmat_field g = f;
    const bool          ex = g.n == 7;
    for (size_t q = 0; q < w; q++)
        T[q] = ex ? Pk::LOW : 0;
    for (uint32_t y = 0, base = 1; y < len; y++, base *= (uint32_t)g.n) {
        const uint64_t * row = b.w + (size_t)(r + y) * sb + o;
        for (uint32_t x = base; x < base * g.n; x++) {
            uint64_t *       dst = T + (size_t)x * w;
            const uint64_t * src = T + (size_t)(x - base) * w;
            if (ex)
                for (size_t q = 0; q < w; q++)
                    dst[q] = Pk::add_excess7(row[q], src[q]) + Pk::LOW;
            else
                for (size_t q = 0; q < w; q++)
                    dst[q] = Pk::add(g, src[q], row[q]);
        }
    }
}

// Rows of d, words [o, o + w), += the entries of G tables at T[t] that the
// cells [c[t], c[t] + len[t]) of each row of a select; EX: the tables are
// in excess form
template <unsigned G, bool EX>
bool grease_rows(const packmat_field & f,
                 packmat_mat           d,
                 packmat_mat           a,
                 size_t                sd,
                 size_t                sa,
                 uint64_t * const *    T,
                 const uint32_t *      c,
                 const unsigned *      len,
                 size_t                o,
                 size_t                w,
                 Poll &                pp)
{
    const packmat_field g = f;
    Poll                p = pp;
    for (uint32_t i = 0; i < a.nrows; i++) {
        const uint64_t * ai = a.w + (size_t)i * sa;
        const uint64_t * s[G];
        bool             any = false;
        for (unsigned t = 0; t < G; t++) {
            const uint32_t x = pk_digits(g.n, ai, c[t], len[t]);
            any = any || x != 0;
            s[t] = T[t] + (size_t)x * w;
        }
        if (!any) {
            if (p.tick(1)) {
                pp = p;
                return true;
            }
            continue;
        }
        uint64_t * di = d.w + (size_t)i * sd + o;
        for (size_t q = 0; q < w; q++) {
            uint64_t y = di[q];
            for (unsigned t = 0; t < G; t++)
                y = EX ? Pk::add_excess7(y, s[t][q]) : Pk::add(g, y, s[t][q]);
            di[q] = y;
        }
        if (p.tick((uint64_t)G * w)) {
            pp = p;
            return true;
        }
    }
    pp = p;
    return false;
}

template <bool EX>
bool grease_pass(unsigned              cnt,
                 const packmat_field & f,
                 packmat_mat           d,
                 packmat_mat           a,
                 size_t                sd,
                 size_t                sa,
                 uint64_t * const *    T,
                 const uint32_t *      c,
                 const unsigned *      len,
                 size_t                o,
                 size_t                w,
                 Poll &                p)
{
    switch (cnt) {
    case 1:
        return grease_rows<1, EX>(f, d, a, sd, sa, T, c, len, o, w, p);
    case 2:
        return grease_rows<2, EX>(f, d, a, sd, sa, T, c, len, o, w, p);
    case 3:
        return grease_rows<3, EX>(f, d, a, sd, sa, T, c, len, o, w, p);
    default:
        return grease_rows<4, EX>(f, d, a, sd, sa, T, c, len, o, w, p);
    }
}

int grease_product(
    packmat_mat d, packmat_mat a, packmat_mat b, void * scratch, Poll & p)
{
    const packmat_field f = *d.f;
    const uint32_t      m = a.nrows, k = a.ncols, n = b.ncols;
    const GreasePlan    g = grease_plan(f.n, m, k, n);
    const size_t        sa = layout_stride(Pk::CPW, k);
    const size_t        sb = layout_stride(Pk::CPW, n), sd = sb;
    const uint32_t      groups = (k + g.l - 1) / g.l;
    uint64_t * const    tab = static_cast<uint64_t *>(scratch);
    for (size_t o = 0; o < sb; o += g.slice) {
        const size_t w = sb - o < g.slice ? sb - o : g.slice;
        for (uint32_t g0 = 0; g0 < groups; g0 += g.g) {
            const unsigned cnt = groups - g0 < g.g ? groups - g0 : g.g;
            uint64_t *     T[GREASE_G_MAX];
            uint32_t       c[GREASE_G_MAX];
            unsigned       len[GREASE_G_MAX];
            uint64_t       built = 0;
            for (unsigned t = 0; t < cnt; t++) {
                c[t] = (g0 + t) * g.l;
                len[t] = k - c[t] < g.l ? k - c[t] : g.l;
                T[t] = tab + (size_t)t * g.e * w;
                grease_table(f, T[t], b, sb, c[t], len[t], o, w);
                built += (uint64_t)g.e * w;
            }
            if (p.tick(built))
                return PACKMAT_INTERRUPTED;
            if (f.n == 7 ? grease_pass<true>(cnt, f, d, a, sd, sa, T, c, len,
                                             o, w, p)
                         : grease_pass<false>(cnt, f, d, a, sd, sa, T, c, len,
                                              o, w, p))
                return PACKMAT_INTERRUPTED;
        }
    }
    return PACKMAT_OK;
}

enum Route { ROUTE_RULE, ROUTE_ROWS, ROUTE_GREASE = 3, ROUTE_PANELS };

// Rows of a and b at words
bool grease_takes(uint32_t k, uint32_t n)
{
    return k > Pk::CPW / 2 && n > Pk::CPW / 2;
}

// Panels for at least BLOCKED_DIM rows of a and columns of b
bool panels_take(uint32_t m, uint32_t n)
{
    return m >= BLOCKED_DIM && n >= BLOCKED_DIM;
}

// Greasing beats the panels from these m k n on (munk, WP18): 400^3 for
// p = 5, 300^3 for p = 7
bool grease_pays(uint64_t p, uint32_t m, uint32_t k, uint32_t n)
{
    const uint64_t mkn = (uint64_t)m * k * n;
    return mkn >= (p == 5 ? (uint64_t)64000000 : (uint64_t)27000000);
}

Route pk_mul_route(uint64_t p, uint32_t m, uint32_t k, uint32_t n)
{
    const Route o = (Route)pk_mul_route_override;
    if (o == ROUTE_GREASE && grease_takes(k, n))
        return o;
    if (o == ROUTE_PANELS && panels_take(m, n))
        return o;
    if (o == ROUTE_ROWS)
        return o;
    if (!panels_take(m, n))
        return ROUTE_ROWS;
    if (grease_takes(k, n) && grease_pays(p, m, k, n))
        return ROUTE_GREASE;
    return ROUTE_PANELS;
}

}    // namespace

size_t
Pk::mul_scratch(const packmat_field * f, uint32_t m, uint32_t k, uint32_t n)
{
    if (m == 0 || k == 0 || n == 0)
        return 0;
    switch (pk_mul_route(f->n, m, k, n)) {
    case ROUTE_GREASE:
        return grease_scratch(f->n, m, k, n);
    case ROUTE_PANELS:
        return pk_lane_mul_scratch(k, n);
    default:
        return 0;
    }
}

int Pk::product(packmat_mat  d,
                packmat_mat  a,
                packmat_mat  b,
                void *       scratch,
                packmat_poll poll,
                void *       data)
{
    const uint32_t m = a.nrows, k = a.ncols, n = b.ncols;
    // v * M without the divisions of the layout of shared rows
    const size_t dwords = m == 1 ? pk_vec_words(n) : plain_words(d);
    if (dwords)
        memset(d.w, 0, dwords * sizeof(uint64_t));
    Poll p(poll, data);
    if (p.tick(dwords))
        return PACKMAT_INTERRUPTED;
    if (m == 0 || k == 0 || n == 0)
        return PACKMAT_OK;
    switch (pk_mul_route(d.f->n, m, k, n)) {
    case ROUTE_GREASE:
        return grease_product(d, a, b, scratch, p);
    case ROUTE_PANELS:
        return pk_lane_product(m8_field(*d.f), d, a, b, scratch, p);
    default:
        break;
    }

    // a row of a or d that shares a word is a word of its own here; a
    // single row starts at the first word, as if it shared none
    const bool   ashared = m > 1 && layout_rpw(CPW, k) > 1;
    const bool   dshared = m > 1 && layout_rpw(CPW, n) > 1;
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

const Kernels pk_kernels = cell_kernels<4>();
const Ops     pk_ops = make_ops<Pk>(pk_echelon_scratch,
                                    pk_echelon,
                                    generic_invert_scratch,
                                    generic_invert,
                                    &pk_whole_elim);

}    // namespace packmat
