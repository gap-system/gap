/****************************************************************************
**
**  This file is part of GAP, a system for computational discrete algebra.
**
**  Copyright of GAP belongs to its developers, whose names are too numerous
**  to list here. Please refer to the COPYRIGHT file for details.
**
**  SPDX-License-Identifier: GPL-2.0-or-later
**
**  Kernels of the kind GF2: one bit per cell, 64 cells per word.
*/

#include "ops.h"

namespace packmat {

const Kernels gf2_kernels = cell_kernels<1>();

namespace {

/****************************************************************************
**
**  Rows of a matrix whose rows share words (1 <= ncols <= 32), read or
**  written in order, a lane of ncols bits at a time
*/

struct LaneReader {
    const uint64_t * w;
    uint64_t         x, mask;
    uint32_t         n, r, left;

    // From row i on
    LaneReader(packmat_mat m, uint64_t i)
        : w(m.w + i / layout_rpw(64, m.ncols)), x(0),
          mask(bit_range(0, m.ncols)), n(m.ncols), r(layout_rpw(64, m.ncols)),
          left(0)
    {
        const uint32_t l = (uint32_t)(i % r);
        if (l > 0) {
            x = *w++ >> (l * n);
            left = r - l;
        }
    }

    uint64_t next()
    {
        if (left == 0) {
            x = *w++;
            left = r;
        }
        const uint64_t row = x & mask;
        x >>= n;
        left--;
        return row;
    }
};

struct LaneWriter {
    uint64_t * w;
    uint64_t   x;
    uint32_t   n, r, used;

    explicit LaneWriter(packmat_mat m)
        : w(m.w), x(0), n(m.ncols), r(layout_rpw(64, m.ncols)), used(0)
    {
    }

    void put(uint64_t row)
    {
        x |= row << (used * n);
        if (++used == r) {
            *w++ = x;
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

// Word arithmetic for ops.h: + is XOR, a scalar 0 or 1 is a mask
struct Gf2 {
    static const unsigned B = 1;
    typedef Cells<1>      C;

    struct Scalar {
        uint64_t mask;
    };

    static Scalar scalar(const packmat_field &, uint64_t s)
    {
        Scalar c = { 0 - s };
        return c;
    }

    static uint64_t add(const packmat_field &, uint64_t x, uint64_t y)
    {
        return x ^ y;
    }

    static uint64_t sub(const packmat_field &, uint64_t x, uint64_t y)
    {
        return x ^ y;
    }

    static uint64_t neg(const packmat_field &, uint64_t x)
    {
        return x;
    }

    static uint64_t mul(const packmat_field &, uint64_t x, const Scalar & c)
    {
        return x & c.mask;
    }

    static uint64_t
    addmul(const packmat_field &, uint64_t y, uint64_t x, const Scalar & c)
    {
        return y ^ (x & c.mask);
    }

    // x is 1
    static int inverse(const packmat_field &, uint64_t, uint64_t * inv)
    {
        *inv = 1;
        return PACKMAT_OK;
    }

    // Parity of the common set bits
    static uint64_t dot(packmat_mat a, packmat_mat b)
    {
        const size_t words = num_words(a);
        uint64_t     x = 0;
        for (size_t k = 0; k < words; k++)
            x ^= a.w[k] & b.w[k];
        return popcount64(x) & 1;
    }

    // If both factors have at most 32 columns, their rows share words. A
    // group of g rows of a or d is a word of g lanes of w = max(a.ncols,
    // b.ncols) bits, row l in lane l: the storage words of a factor with
    // w columns, else repacked. Bit t of every lane of a, spread over the
    // low b.ncols bits of its lane, masks row t of b copied into every
    // lane, so a word of d takes a.ncols steps without branches.
    static int
    tiny_product(packmat_mat d, packmat_mat a, packmat_mat b, Poll & p)
    {
        const uint32_t k = a.ncols, n = b.ncols;
        const uint32_t w = k > n ? k : n;
        const uint32_t g = 64 / w;
        const uint64_t bmask = bit_range(0, n);
        // bit 0 of every lane
        const uint64_t lanes = bit_range(0, g * w) / bit_range(0, w);

        uint64_t   brow[32];
        LaneReader rb(b, 0);
        for (uint32_t t = 0; t < k; t++)
            brow[t] = rb.next() * lanes;

        LaneReader ra(a, 0);
        LaneWriter wd(d);
        size_t     word = 0;
        for (uint64_t i0 = 0; i0 < a.nrows; i0 += g, word++) {
            const uint64_t left = a.nrows - i0;
            const uint32_t rows = left < g ? (uint32_t)left : g;
            uint64_t       x = 0;
            if (k == w)
                x = a.w[word];
            else
                for (uint32_t l = 0; l < rows; l++)
                    x |= ra.next() << (l * w);

            uint64_t acc = 0;
            for (uint32_t t = 0; t < k; t++)
                acc ^= (((x >> t) & lanes) * bmask) & brow[t];

            if (n == w)
                d.w[word] = acc;
            else
                for (uint32_t l = 0; l < rows; l++)
                    wd.put((acc >> (l * w)) & bmask);
            // repacked rows count as work too
            if (p.tick(1 + k + (k == n ? 0 : rows))) {
                Generic<Gf2>::zero(d);
                return PACKMAT_INTERRUPTED;
            }
        }
        wd.flush();
        return PACKMAT_OK;
    }

    static size_t mul_scratch(uint32_t, uint32_t, uint32_t)
    {
        return 0;
    }

    // Row i of d is the XOR of the rows k of b with a[i,k] = 1. If rows
    // of b share words, they are at most 32 bits and add up in a register.
    static int product(packmat_mat d,
                       packmat_mat a,
                       packmat_mat b,
                       void *,
                       packmat_poll poll,
                       void *       data)
    {
        Poll p(poll, data);
        // a single row is faster through its set bits
        if (a.nrows > 1 && layout_rpw(64, a.ncols) > 1 &&
            layout_rpw(64, b.ncols) > 1)
            return tiny_product(d, a, b, p);
        Generic<Gf2>::zero(d);
        if (p.tick(num_words(d)))
            return PACKMAT_INTERRUPTED;
        const uint32_t n = b.ncols;
        const uint32_t r = layout_rpw(64, n);
        const size_t   stride = layout_stride(64, n);
        const uint64_t mask = r > 1 ? bit_range(0, n) : 0;
        const uint64_t scan = 1 + (uint64_t)a.ncols / 64;
        bool           stop = false;
        for (uint32_t i = 0; i < a.nrows && !stop; i++) {
            const uint64_t lo = C::row_bit(a.ncols, i);
            if (r > 1) {
                uint64_t acc = 0, bits = 0;
                for_nonzero_cells<1>(a.w, lo, a.ncols, [&](uint64_t k) {
                    acc ^= (b.w[k / r] >> ((k % r) * n)) & mask;
                    bits++;
                });
                d.w[i / r] |= acc << ((i % r) * n);
                stop = p.tick(scan + bits);
                continue;
            }
            uint64_t * dr = d.w + i * stride;
            for_nonzero_cells<1>(a.w, lo, a.ncols, [&](uint64_t k) {
                if (stop)
                    return;
                const uint64_t * br = b.w + k * stride;
                for (size_t t = 0; t < stride; t++)
                    dr[t] ^= br[t];
                stop = p.tick(stride);
            });
            stop = stop || p.tick(scan);
        }
        return stop ? PACKMAT_INTERRUPTED : PACKMAT_OK;
    }

    // Entry i of d is the parity of row i of m AND v
    static int mat_mul_vec(packmat_mat  d,
                           packmat_mat  m,
                           packmat_mat  v,
                           packmat_poll poll,
                           void *       data)
    {
        Generic<Gf2>::zero(d);
        Poll p(poll, data);
        if (p.tick(num_words(d)))
            return PACKMAT_INTERRUPTED;
        const uint32_t n = m.ncols;
        const uint32_t r = layout_rpw(64, n);
        const size_t   stride = layout_stride(64, n);
        for (uint32_t i = 0; i < m.nrows; i++) {
            uint64_t x = 0;
            if (r > 1)
                x = (m.w[i / r] >> ((i % r) * n)) & v.w[0];
            else {
                const uint64_t * row = m.w + i * stride;
                for (size_t t = 0; t < stride; t++)
                    x ^= row[t] & v.w[t];
            }
            d.w[i / 64] |= (uint64_t)(popcount64(x) & 1) << (i % 64);
            if (p.tick(1 + stride))
                return PACKMAT_INTERRUPTED;
        }
        return PACKMAT_OK;
    }
};

}    // namespace

/****************************************************************************
**
**  Transposition by blocks of 64 x 64 bits, replacing the cell by cell
**  kernel of ops.h
*/

// Entry h: the low j = 2^h bits of every 2j-bit group
static const uint64_t SWAP_MASK[6] = {
    0x5555555555555555ull, 0x3333333333333333ull, 0x0f0f0f0f0f0f0f0full,
    0x00ff00ff00ff00ffull, 0x0000ffff0000ffffull, 0x00000000ffffffffull
};

// Transpose the s x s bit matrix, s = 2^e <= 64, whose row t is blk[t]
// with column c in bit c; no bits from s on are set. Eklundh: for j =
// s/2, ..., 1, swap the off-diagonal j x j quarters of every 2j x 2j
// block on the diagonal.
static void transpose_block(uint64_t * blk, unsigned e)
{
    const unsigned s = 1u << e;
    for (unsigned h = e; h-- > 0;) {
        const unsigned j = 1u << h;
        const uint64_t m = SWAP_MASK[h];
        for (unsigned base = 0; base < s; base += 2 * j)
            for (unsigned t = base; t < base + j; t++) {
                const uint64_t x = ((blk[t] >> j) ^ blk[t + j]) & m;
                blk[t] ^= x << j;
                blk[t + j] ^= x;
            }
    }
}

// Block (i0, j0) of a, 64 rows from i0 and 64 columns from j0, becomes
// block (j0, i0) of d. If rows of a share words, there is one block
// column; if rows of d do, one block row, written in order.
template <>
void Generic<Gf2>::transpose(packmat_mat d, packmat_mat a)
{
    const uint32_t nr = a.nrows, nc = a.ncols;
    if (nr == 0 || nc == 0)
        return;
    // a vector has the same words as a row and as a column
    if (nr == 1 || nc == 1) {
        memcpy(d.w, a.w, num_words(a) * sizeof(uint64_t));
        return;
    }
    const bool   ashared = layout_rpw(64, nc) > 1;
    const bool   dshared = layout_rpw(64, nr) > 1;
    const size_t sa = layout_stride(64, nc), sd = layout_stride(64, nr);
    LaneWriter   wd(d);
    uint64_t     blk[64];
    for (uint64_t i0 = 0; i0 < nr; i0 += 64) {
        const uint32_t rows = nr - i0 < 64 ? (uint32_t)(nr - i0) : 64;
        for (uint64_t j0 = 0; j0 < nc; j0 += 64) {
            const uint32_t cols = nc - j0 < 64 ? (uint32_t)(nc - j0) : 64;
            unsigned       e = 0;
            while ((1u << e) < rows || (1u << e) < cols)
                e++;

            if (ashared) {
                LaneReader ra(a, i0);
                for (uint32_t t = 0; t < rows; t++)
                    blk[t] = ra.next();
            }
            else {
                const uint64_t * w =
                    a.w + (size_t)i0 * sa + (size_t)(j0 / 64);
                for (uint32_t t = 0; t < rows; t++)
                    blk[t] = w[(size_t)t * sa];
            }
            for (uint32_t t = rows; t < (1u << e); t++)
                blk[t] = 0;

            transpose_block(blk, e);

            if (dshared)
                for (uint32_t t = 0; t < cols; t++)
                    wd.put(blk[t]);
            else {
                uint64_t * w = d.w + (size_t)j0 * sd + (size_t)(i0 / 64);
                for (uint32_t t = 0; t < cols; t++)
                    w[(size_t)t * sd] = blk[t];
            }
        }
    }
    wd.flush();
}

const Ops gf2_ops = make_ops<Gf2>();

}    // namespace packmat
