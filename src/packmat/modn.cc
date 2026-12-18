/****************************************************************************
**
**  This file is part of GAP, a system for computational discrete algebra.
**
**  Copyright of GAP belongs to its developers, whose names are too numerous
**  to list here. Please refer to the COPYRIGHT file for details.
**
**  SPDX-License-Identifier: GPL-2.0-or-later
**
**  Kernels of the residue kinds M8, M16, M32 and M64, and the C API of
**  residue arithmetic.
*/

#include "lanes.h"

// The narrow lanes ask clang to vectorise their loops (PACKMAT_APART);
// where it cannot (UBSan, -Oz), the loops run as written, which is no
// reason for a warning
#if defined(__clang__)
#pragma clang diagnostic ignored "-Wunknown-warning-option"
#pragma clang diagnostic ignored "-Wpass-failed"
#endif

namespace packmat {

const Kernels m64_kernels = cell_kernels<64>();
const Kernels m8_kernels = cell_kernels<8>();
const Kernels m16_kernels = cell_kernels<16>();
const Kernels m32_kernels = cell_kernels<32>();

namespace {

/****************************************************************************
**
**  Products with delayed reduction. A sum of products of residues stays
**  in one to three words and is reduced once per block of products. The
**  kind of sum follows from s = n - 1:
**
**    ACC1   s < 2^28: one word holds K1 >= KC products on a residue
**    ACC1H  s < 2^32: products fit a word; their sum and the sum of their
**           high halves give the exact sum of < 2^32 products
**    ACC2   two words hold K2 >= ACC2_MIN products, reduced every K2
**    ACC3   three words, for s^2 close to 2^128
**
**  Blocked products for s >= 2^32 and n < 2^63 use Winograd's inner
**  product (kernelw), with half the multiplications, into three words.
**
**  Products of m x k by k x n with m, n >= BLOCKED_DIM and m*k*n >=
**  BLOCKED_MIN copy a panel of KC rows and NC columns of b into the
**  scratch and run micro-kernels of MR x NR entries over it; the others
**  read b in place.
**  Both take k in steps of KC, with the residues kept in d in between, so
**  that d is a valid matrix at each poll.
**
**    for each NC columns of b, jc:
**      for each KC rows of b, pc:
**        panel = b[pc.., jc..], NR columns at a time, zero padded
**        for each MR rows of a, i:
**          for each NR columns of the panel, jr:
**            d[i.., jc+jr..] += a[i.., pc..] * panel[.., jr..]
**
**  For s < 2^32 the panel holds 32-bit residues, so that compilers turn
**  the micro-kernel into SIMD multiply-accumulates. The narrow kinds (s <
**  2^32) take the same kernels, reading and writing their cells in place.
*/

enum AccKind { ACC1, ACC1H, ACC2, ACC3 };

const uint32_t KC = 256;
const uint32_t NC = 124;
const uint64_t ACC2_MIN = 16;

struct MulPlan {
    AccKind  kind;
    uint32_t K;    // products added to a residue before a reduction
};

inline uint32_t cap32(uint64_t x)
{
    return x > 0xffffffffu ? 0xffffffffu : (uint32_t)x;
}

MulPlan mul_plan(const packmat_field & f)
{
    const uint64_t s = f.n - 1;
    MulPlan        p;
    if (s >> 32 == 0) {
        const uint64_t k1 = (~(uint64_t)0 - s) / (s * s);
        p.kind = k1 >= KC ? ACC1 : ACC1H;
        p.K = p.kind == ACC1 ? cap32(k1) : 0xffffffffu;
        return p;
    }
    // s^2 < (h + 1) 2^64 for h = mulhi(s, s), so s + K2 s^2 < 2^128
    const uint64_t k2 = ~(uint64_t)0 / (mulhi(s, s) + 1);
    p.kind = k2 >= ACC2_MIN ? ACC2 : ACC3;
    p.K = p.kind == ACC2 ? cap32(k2) : 0xffffffffu;
    return p;
}

inline uint32_t round_up(uint32_t x, uint32_t r)
{
    return (x + r - 1) / r * r;
}

/****************************************************************************
**
**  Operands of the products. A view gives the cells of a matrix by row and
**  column: block<R>(i, c) is rows i to i + R - 1 from column c on, and
**  rows(i, c) all rows from i on; both have get(r, t) and set(r, j, x)
**  relative to their first cell. Any number of rows may follow in a block
**  of a WordView; R bounds the rows of a block of a LaneView.
*/

// Rows of cells of type T at a stride of NR cells, or of ld if NR is 0:
// panels, and copies of rows of a
template <class T, int NR>
struct PanelRows {
    const T * p;
    size_t    ld;

    uint64_t get(uint32_t t, uint32_t j) const
    {
        return p[(size_t)t * (NR ? NR : ld) + j];
    }
};

// M64: a word per cell, rows at a stride
struct WordView {
    uint64_t * w;
    size_t     ld;

    explicit WordView(packmat_mat m) : w(m.w), ld(m.ncols)
    {
    }

    struct Block {
        uint64_t * p;
        size_t     ld;

        uint64_t get(uint32_t i, uint32_t t) const
        {
            return p[i * ld + t];
        }
        void set(uint32_t i, uint32_t j, uint64_t x) const
        {
            p[i * ld + j] = x;
        }
    };

    template <int R>
    Block block(uint32_t i, uint32_t c) const
    {
        Block b = { w + (size_t)i * ld + c, ld };
        return b;
    }

    Block rows(uint32_t i, uint32_t c) const
    {
        return block<1>(i, c);
    }

    // The rows of a that a micro-kernel reads: in place
    template <int R>
    Block a_block(uint32_t i, uint32_t c, uint32_t, uint32_t *) const
    {
        return block<R>(i, c);
    }
};

// Rows of m share words, and its number of columns does not divide CPW
// (M8 with 3 columns): then rows do not start at multiples of a stride
template <class T>
inline bool lane_irregular(packmat_mat m)
{
    const uint32_t CPW = 64 / (8 * sizeof(T));
    return layout_rpw(CPW, m.ncols) > 1 && CPW % m.ncols != 0;
}

// Cells of type T in the layout of packmat.h: rows start at multiples of
// ld cells, or, with IRR, anywhere
template <class T, bool IRR>
struct LaneView {
    static const uint32_t CPW = 64 / (8 * sizeof(T));

    uint64_t * w;
    size_t     ld;
    uint32_t   r, nc;

    explicit LaneView(packmat_mat m)
        : w(m.w), r(layout_rpw(CPW, m.ncols)), nc(m.ncols)
    {
        PACKMAT_ASSERT(IRR || !lane_irregular<T>(m));
        ld = r > 1 ? nc : (size_t)layout_stride(CPW, nc) * CPW;
    }

    // first cell of row i
    size_t row(uint32_t i) const
    {
        return IRR && r > 1 ? (size_t)(i / r) * CPW + (i % r) * nc
                            : (size_t)i * ld;
    }

    uint64_t get(uint32_t i, uint32_t j) const
    {
        return lane_load<T>(w, (row(i) + j) ^ lane_flip<T>());
    }

    template <int R>
    struct Block {
        uint64_t * w;
        size_t     off[R];

        uint64_t get(uint32_t i, uint32_t t) const
        {
            return lane_load<T>(w, (off[i] + t) ^ lane_flip<T>());
        }
        void set(uint32_t i, uint32_t j, uint64_t x) const
        {
            lane_store<T>(w, (off[i] + j) ^ lane_flip<T>(), (T)x);
        }
    };

    template <int R>
    Block<R> block(uint32_t i, uint32_t c) const
    {
        Block<R> b;
        b.w = w;
        for (int k = 0; k < R; k++)
            b.off[k] = row(i + k) + c;
        return b;
    }

    struct Rows;
    Rows rows(uint32_t i, uint32_t c) const;

    // The rows of a that a micro-kernel reads, copied to buf as R x kc
    // 32-bit cells: clang does not vectorise the micro-kernel over rows of
    // narrow cells read in place
    template <int R>
    PanelRows<uint32_t, 0>
    a_block(uint32_t i, uint32_t c, uint32_t kc, uint32_t * buf) const
    {
        for (int k = 0; k < R; k++) {
            const size_t off = row(i + k) + c;
            for (uint32_t t = 0; t < kc; t++)
                buf[(size_t)k * kc + t] =
                    lane_load<T>(w, (off + t) ^ lane_flip<T>());
        }
        PanelRows<uint32_t, 0> p = { buf, kc };
        return p;
    }
};

template <class T, bool IRR>
const uint32_t LaneView<T, IRR>::CPW;

// Rows from i on, columns from c on. Without IRR, row t starts at cell
// first + t * ld, which compilers advance by additions.
template <class T, bool IRR>
struct LaneView<T, IRR>::Rows {
    LaneView v;
    uint32_t i, c;
    size_t   first;

    uint64_t get(uint32_t t, uint32_t j) const
    {
        if (IRR)
            return v.get(i + t, c + j);
        return lane_load<T>(v.w,
                            (first + (size_t)t * v.ld + j) ^ lane_flip<T>());
    }
};

template <class T, bool IRR>
typename LaneView<T, IRR>::Rows LaneView<T, IRR>::rows(uint32_t i,
                                                       uint32_t c) const
{
    Rows x = { *this, i, c, row(i) + c };
    return x;
}

/****************************************************************************
**
**  Sums of products
*/

// Products of residues below 2^32 summed in one word
struct Acc1 {
    uint64_t v;

    void init(uint64_t r)
    {
        v = r;
    }
    void add(uint64_t x, uint64_t y)
    {
        v += (uint64_t)(uint32_t)x * (uint32_t)y;
    }
    uint64_t reduce(const packmat_field & f) const
    {
        return mod_reduce(f, v);
    }
};

// The sum of fewer than 2^32 numbers p < 2^64 from c, their sum mod 2^64,
// and h, the sum of their high halves: the low halves sum to l = c - 2^32 h
// (mod 2^64), and the sum is 2^32 h + l.
inline uint64_t reduce_split(const packmat_field & f, uint64_t c, uint64_t h)
{
    const uint64_t l = c - (h << 32);
    const uint64_t hi = (h >> 32) + (c < l);
    return mod_reduce2(f, hi < f.n ? hi : mod_reduce(f, hi), c);
}

struct Acc1h {
    uint64_t c, h;

    void init(uint64_t r)
    {
        c = r;
        h = 0;
    }
    void add(uint64_t x, uint64_t y)
    {
        const uint64_t p = (uint64_t)(uint32_t)x * (uint32_t)y;
        c += p;
        h += p >> 32;
    }
    uint64_t reduce(const packmat_field & f) const
    {
        return reduce_split(f, c, h);
    }
};

// Two words. The high word of a product is at most 2^64 - 2, so ph + carry
// fits.
struct Acc2 {
    uint64_t lo, hi;

    void init(uint64_t r)
    {
        lo = r;
        hi = 0;
    }
    void add(uint64_t x, uint64_t y)
    {
        uint64_t ph, pl;
        mul_wide(x, y, &ph, &pl);
        lo += pl;
        hi += ph + (lo < pl);
    }
    uint64_t reduce(const packmat_field & f) const
    {
        return mod_reduce2(f, mod_reduce(f, hi), lo);
    }
};

#ifdef PACKMAT_HAVE_INT128
__extension__ typedef unsigned __int128 u128;
#endif

// __builtin_add_overflow: gcc 5 on, icc 19 on, which claims gcc 5 from
// version 18 (as src/intobj.h)
#if defined(__has_builtin)
#if __has_builtin(__builtin_add_overflow)
#define PACKMAT_HAVE_ADD_OVERFLOW
#endif
#elif defined(__INTEL_COMPILER)
#if __INTEL_COMPILER >= 1900
#define PACKMAT_HAVE_ADD_OVERFLOW
#endif
#elif defined(__GNUC__) && __GNUC__ >= 5
#define PACKMAT_HAVE_ADD_OVERFLOW
#endif

// Three words; top counts carries, fewer than 2^32 <= n. In words rather
// than an __int128 sum, which compilers keep in fewer registers.
struct Acc3 {
    uint64_t lo, hi, top;

    void init(uint64_t r)
    {
        lo = r;
        hi = top = 0;
    }
#if defined(PACKMAT_HAVE_INT128) && defined(PACKMAT_GCC) &&                  \
    defined(PACKMAT_HAVE_ADD_OVERFLOW)
    // gcc branches on the carry of a 128-bit sum, which random residues
    // mispredict, but adds the carries of words
    void add(uint64_t x, uint64_t y)
    {
        const u128 p = (u128)x * y;
        const bool c = __builtin_add_overflow(lo, (uint64_t)p, &lo);
        top += __builtin_add_overflow(hi, (uint64_t)(p >> 64) + c, &hi);
    }
#elif defined(PACKMAT_HAVE_INT128)
    // an add-with-carry chain
    void add(uint64_t x, uint64_t y)
    {
        const u128 p = (u128)x * y;
        const u128 s = ((u128)hi << 64 | lo) + p;
        top += s < p;
        lo = (uint64_t)s;
        hi = (uint64_t)(s >> 64);
    }
#else
    void add(uint64_t x, uint64_t y)
    {
        uint64_t ph, pl;
        mul_wide(x, y, &ph, &pl);
        lo += pl;
        ph += lo < pl;
        hi += ph;
        top += hi < ph;
    }
#endif
    uint64_t reduce(const packmat_field & f) const
    {
        return mod_reduce2(f, mod_reduce2(f, top, hi), lo);
    }
};

/****************************************************************************
**
**  Micro-kernels: a, b and d are blocks or panels as above
*/

// d[0..MR, 0..nr) = (d if load) + a[0..MR, 0..kc) * b[0..kc, 0..NR); nr <=
// NR. The sums are reduced every K products.
template <class A, int MR, int NR, class AB, class BB, class DB>
void kernel(const packmat_field & f,
            uint32_t              K,
            const AB &            a,
            const BB &            b,
            uint32_t              kc,
            const DB &            d,
            uint32_t              nr,
            bool                  load)
{
    A acc[MR][NR];
    PACKMAT_UNROLL
    for (int i = 0; i < MR; i++)
        PACKMAT_UNROLL
        for (int j = 0; j < NR; j++)
            acc[i][j].init(load && (uint32_t)j < nr ? d.get(i, j) : 0);
    uint32_t t = 0;
    for (;;) {
        const uint32_t end = kc - t > K ? t + K : kc;
        for (; t < end; t++) {
            uint64_t x[MR], y[NR];
            PACKMAT_UNROLL
            for (int i = 0; i < MR; i++)
                x[i] = a.get(i, t);
            PACKMAT_UNROLL
            for (int j = 0; j < NR; j++)
                y[j] = b.get(t, j);
            PACKMAT_UNROLL
            for (int i = 0; i < MR; i++)
                PACKMAT_UNROLL
                for (int j = 0; j < NR; j++)
                    acc[i][j].add(x[i], y[j]);
        }
        if (t == kc)
            break;
        for (int i = 0; i < MR; i++)
            for (int j = 0; j < NR; j++)
                acc[i][j].init(acc[i][j].reduce(f));
    }
    for (int i = 0; i < MR; i++)
        for (int j = 0; j < NR; j++)
            if ((uint32_t)j < nr)
                d.set(i, j, acc[i][j].reduce(f));
}

// As kernel<Acc1>, over a panel of 32-bit residues with NR columns; kc <=
// K1, so the sums need no reduction inside
template <int MR, int NR, class AB, class DB>
void kernel1(const packmat_field & f,
             const AB &            a,
             const uint32_t *      b,
             uint32_t              kc,
             const DB &            d,
             uint32_t              nr,
             bool                  load)
{
    uint64_t c[MR][NR];
    for (int i = 0; i < MR; i++)
        for (int j = 0; j < NR; j++)
            c[i][j] = load && (uint32_t)j < nr ? d.get(i, j) : 0;
    for (uint32_t t = 0; t < kc; t++) {
        const uint32_t * y = b + (size_t)t * NR;
        for (int i = 0; i < MR; i++) {
            const uint64_t x = (uint32_t)a.get(i, t);
            for (int j = 0; j < NR; j++)
                c[i][j] += x * y[j];
        }
    }
    for (int i = 0; i < MR; i++)
        for (int j = 0; j < NR; j++)
            if ((uint32_t)j < nr)
                d.set(i, j, mod_reduce(f, c[i][j]));
}

// As kernel<Acc1h>, over a panel of 32-bit residues with NR columns
template <int MR, int NR, class AB, class DB>
void kernel1h(const packmat_field & f,
              const AB &            a,
              const uint32_t *      b,
              uint32_t              kc,
              const DB &            d,
              uint32_t              nr,
              bool                  load)
{
    uint64_t c[MR][NR], h[MR][NR];
    for (int i = 0; i < MR; i++)
        for (int j = 0; j < NR; j++) {
            c[i][j] = load && (uint32_t)j < nr ? d.get(i, j) : 0;
            h[i][j] = 0;
        }
    for (uint32_t t = 0; t < kc; t++) {
        const uint32_t * y = b + (size_t)t * NR;
        for (int i = 0; i < MR; i++) {
            const uint64_t x = (uint32_t)a.get(i, t);
            for (int j = 0; j < NR; j++) {
                const uint64_t p = x * y[j];
                c[i][j] += p;
                h[i][j] += p >> 32;
            }
        }
    }
    for (int i = 0; i < MR; i++)
        for (int j = 0; j < NR; j++)
            if ((uint32_t)j < nr)
                d.set(i, j, reduce_split(f, c[i][j], h[i][j]));
}

// Winograd's inner product: x0 y0 + x1 y1 = (x0 + y1)(x1 + y0) - x0 x1 -
// y0 y1, one multiplication for two. The start value subtracts xi[i], the
// sum of x0 x1 over row i of a, and eta[j], that of y0 y1 over column j of
// the panel. Needs n < 2^63, so that x + y < 2^64; the products of sums
// take three words. (For n >= 2^63, reducing x + y costs more than the
// multiplication saved.)
template <int MR, int NR, class AB, class DB>
void kernelw(const packmat_field & f,
             const AB &            a,
             const uint64_t *      b,
             uint32_t              kc,
             const DB &            d,
             uint32_t              nr,
             bool                  load,
             const uint64_t *      xi,
             const uint64_t *      eta)
{
    Acc3 acc[MR][NR];
    for (int i = 0; i < MR; i++)
        for (int j = 0; j < NR; j++) {
            const uint64_t r = load && (uint32_t)j < nr ? d.get(i, j) : 0;
            acc[i][j].init(mod_sub(f, mod_sub(f, r, xi[i]), eta[j]));
        }
    for (uint32_t t = 0; t + 1 < kc; t += 2) {
        const uint64_t * y = b + (size_t)t * NR;
        uint64_t         x0[MR], x1[MR];
        for (int i = 0; i < MR; i++) {
            x0[i] = a.get(i, t);
            x1[i] = a.get(i, t + 1);
        }
        for (int i = 0; i < MR; i++)
            for (int j = 0; j < NR; j++)
                acc[i][j].add(x0[i] + y[NR + j], x1[i] + y[j]);
    }
    if (kc % 2) {
        const uint64_t * y = b + (size_t)(kc - 1) * NR;
        for (int i = 0; i < MR; i++)
            for (int j = 0; j < NR; j++)
                acc[i][j].add(a.get(i, kc - 1), y[j]);
    }
    for (int i = 0; i < MR; i++)
        for (int j = 0; j < NR; j++)
            if ((uint32_t)j < nr)
                d.set(i, j, acc[i][j].reduce(f));
}

// Sum of x[t * step] x[(t + 1) * step] over even t < len - 1
inline uint64_t pair_sum(const packmat_field & f,
                         const uint64_t *      x,
                         size_t                step,
                         uint32_t              len)
{
    Acc3 acc;
    acc.init(0);
    for (uint32_t t = 0; t + 1 < len; t += 2)
        acc.add(x[t * step], x[(t + 1) * step]);
    return acc.reduce(f);
}

// Micro-kernels over a panel, by kind: cell type T, block MR x NR, and
// run<R> for R = MR or 1 rows. SUMS: the kernel takes the pair sums xi
// of its rows of a and eta of its columns of the panel.
struct NoSums {
    enum { SUMS = 0 };
    template <class T>
    static void
    col_sums(const packmat_field &, const T *, uint32_t, uint32_t, uint64_t *)
    {
    }
    template <class AB>
    static void row_sums(
        const packmat_field &, const AB &, uint32_t, uint32_t, uint64_t *)
    {
    }
};

struct Panel1 : NoSums {
    typedef uint32_t T;
    enum { MR = 4, NR = 4 };
    template <int R, class AB, class DB>
    static void run(const packmat_field & f,
                    uint32_t,
                    const AB & a,
                    const T *  b,
                    uint32_t   kc,
                    const DB & d,
                    uint32_t   nr,
                    bool       load,
                    const uint64_t *,
                    const uint64_t *)
    {
        kernel1<R, NR>(f, a, b, kc, d, nr, load);
    }
};

struct Panel1h : NoSums {
    typedef uint32_t T;
    enum { MR = 3, NR = 4 };
    template <int R, class AB, class DB>
    static void run(const packmat_field & f,
                    uint32_t,
                    const AB & a,
                    const T *  b,
                    uint32_t   kc,
                    const DB & d,
                    uint32_t   nr,
                    bool       load,
                    const uint64_t *,
                    const uint64_t *)
    {
        kernel1h<R, NR>(f, a, b, kc, d, nr, load);
    }
};

struct PanelW {
    typedef uint64_t T;
    enum { MR = 3, NR = 2, SUMS = 1 };
    // eta[j] for the ncp columns of the panel
    static void col_sums(const packmat_field & f,
                         const T *             panel,
                         uint32_t              kc,
                         uint32_t              ncp,
                         uint64_t *            eta)
    {
        for (uint32_t j = 0; j < ncp; j++)
            eta[j] = pair_sum(f, panel + (size_t)(j / NR) * NR * kc + j % NR,
                              NR, kc);
    }
    // xi[r] for rows r < R of the block a
    template <class AB>
    static void row_sums(const packmat_field & f,
                         const AB &            a,
                         uint32_t              kc,
                         uint32_t              R,
                         uint64_t *            xi)
    {
        for (uint32_t r = 0; r < R; r++) {
            Acc3 acc;
            acc.init(0);
            for (uint32_t t = 0; t + 1 < kc; t += 2)
                acc.add(a.get(r, t), a.get(r, t + 1));
            xi[r] = acc.reduce(f);
        }
    }
    template <int R, class AB, class DB>
    static void run(const packmat_field & f,
                    uint32_t,
                    const AB &       a,
                    const T *        b,
                    uint32_t         kc,
                    const DB &       d,
                    uint32_t         nr,
                    bool             load,
                    const uint64_t * xi,
                    const uint64_t * eta)
    {
        kernelw<R, NR>(f, a, b, kc, d, nr, load, xi, eta);
    }
};

struct Panel3 : NoSums {
    typedef uint64_t T;
    enum { MR = 3, NR = 2 };
    template <int R, class AB, class DB>
    static void run(const packmat_field & f,
                    uint32_t              K,
                    const AB &            a,
                    const T *             b,
                    uint32_t              kc,
                    const DB &            d,
                    uint32_t              nr,
                    bool                  load,
                    const uint64_t *,
                    const uint64_t *)
    {
        const PanelRows<T, NR> p = { b, NR };
        kernel<Acc3, R, NR>(f, K, a, p, kc, d, nr, load);
    }
};

// Columns [0, nc) of rows [0, kc) of the rows view b into the panel p: NR
// columns at a time, each a kc x NR block, the last one zero padded
template <class T, int NR, class BR>
void pack(T * p, const BR & b, uint32_t kc, uint32_t nc)
{
    const uint32_t full = nc / NR * NR;
    for (uint32_t t = 0; t < kc; t++) {
        T * pt = p + (size_t)t * NR;
        for (uint32_t j = 0; j < full; j += NR)
            for (int x = 0; x < NR; x++)
                pt[(size_t)j * kc + x] = (T)b.get(t, j + x);
        if (full < nc)
            for (int x = 0; x < NR; x++)
                pt[(size_t)full * kc + x] =
                    full + x < nc ? (T)b.get(t, full + x) : 0;
    }
}

// Cells of the largest panel of a k x n right factor under P
template <class P>
size_t panel_cells(uint32_t k, uint32_t n)
{
    return (size_t)(k < KC ? k : KC) * round_up(n < NC ? n : NC, P::NR);
}

// The scratch of a blocked product: the panel, then for SUMS a word of
// pair sums per panel column
template <class P>
size_t panel_bytes(uint32_t k, uint32_t n)
{
    const size_t sums = P::SUMS ? round_up(n < NC ? n : NC, P::NR) : 0;
    return panel_cells<P>(k, n) * sizeof(typename P::T) +
           sums * sizeof(uint64_t);
}

// The panel policy of blocked products over f
enum PanelKind { PANEL1, PANEL1H, PANELW, PANEL3 };

PanelKind panel_kind(const packmat_field & f, const MulPlan & plan)
{
    switch (plan.kind) {
    case ACC1:
        return PANEL1;
    case ACC1H:
        return PANEL1H;
    default:
        return f.n >> 63 == 0 ? PANELW : PANEL3;
    }
}

// packmat_mul_scratch for the residue kinds
size_t
mul_scratch_bytes(const packmat_field & f, uint32_t m, uint32_t k, uint32_t n)
{
    if (!blocked(m, k, n))
        return 0;
    switch (panel_kind(f, mul_plan(f))) {
    case PANEL1:
        return panel_bytes<Panel1>(k, n);
    case PANEL1H:
        return panel_bytes<Panel1h>(k, n);
    case PANELW:
        return panel_bytes<PanelW>(k, n);
    default:
        return panel_bytes<Panel3>(k, n);
    }
}

// d = a * b for an m x k and a k x n matrix, with views of type V.
// Ticks: each entry of a micro-kernel counts 1 + kc, as in a dot product;
// a pair sum counts 1 per pair. The column pair sums follow the panel in
// the scratch.
template <class P, class V>
int product_blocked(const packmat_field & f,
                    uint32_t              K,
                    uint32_t              m,
                    uint32_t              k,
                    uint32_t              n,
                    const V &             d,
                    const V &             a,
                    const V &             b,
                    void *                scratch,
                    Poll &                poll)
{
    typedef typename P::T T;
    const uint32_t        MR = P::MR, NR = P::NR;
    T *                   panel = static_cast<T *>(scratch);
    uint64_t * const      eta =
        P::SUMS ? reinterpret_cast<uint64_t *>(panel + panel_cells<P>(k, n))
                     : 0;
    uint64_t xi[MR];
    uint32_t abuf[MR * KC];
    // steps by the panel just done: jc + NC may pass 2^32
    for (uint32_t jc = 0, nc = 0; jc < n; jc += nc) {
        nc = n - jc < NC ? n - jc : NC;
        const uint32_t ncp = round_up(nc, NR);
        for (uint32_t pc = 0, kc = 0; pc < k; pc += kc) {
            kc = k - pc < KC ? k - pc : KC;
            pack<T, P::NR>(panel, b.rows(pc, jc), kc, nc);
            P::col_sums(f, panel, kc, ncp, eta);
            if (poll.tick((uint64_t)kc * ncp + (P::SUMS ? kc / 2 * ncp : 0)))
                return PACKMAT_INTERRUPTED;
            const uint64_t tick = (uint64_t)MR * NR * (kc + 1);
            uint32_t       i = 0;
            for (; m - i >= MR; i += MR) {
                const auto ar = a.template a_block<P::MR>(i, pc, kc, abuf);
                P::row_sums(f, ar, kc, MR, xi);
                if (P::SUMS && poll.tick((uint64_t)MR * (kc / 2)))
                    return PACKMAT_INTERRUPTED;
                for (uint32_t jr = 0; jr < nc; jr += NR) {
                    P::template run<P::MR>(
                        f, K, ar, panel + (size_t)jr * kc, kc,
                        d.template block<P::MR>(i, jc + jr),
                        nc - jr < NR ? nc - jr : NR, pc > 0, xi,
                        P::SUMS ? eta + jr : 0);
                    if (poll.tick(tick))
                        return PACKMAT_INTERRUPTED;
                }
            }
            for (; i < m; i++) {
                const auto ar = a.template a_block<1>(i, pc, kc, abuf);
                P::row_sums(f, ar, kc, 1, xi);
                for (uint32_t jr = 0; jr < nc; jr += NR) {
                    P::template run<1>(f, K, ar, panel + (size_t)jr * kc, kc,
                                       d.template block<1>(i, jc + jr),
                                       nc - jr < NR ? nc - jr : NR, pc > 0,
                                       xi, P::SUMS ? eta + jr : 0);
                    if (poll.tick(tick / MR))
                        return PACKMAT_INTERRUPTED;
                }
            }
        }
    }
    return PACKMAT_OK;
}

// Rows [i, i + R) of d, for rows [pc, pc + kc) of b read in place: NR
// columns at a time, then one at a time
template <class A, int R, int NR, class V>
bool direct_rows(const packmat_field & f,
                 uint32_t              K,
                 uint32_t              n,
                 const V &             d,
                 const V &             a,
                 const V &             b,
                 uint32_t              i,
                 uint32_t              pc,
                 uint32_t              kc,
                 Poll &                poll)
{
    const auto ar = a.template block<R>(i, pc);
    uint32_t   j = 0;
    for (; n - j >= (uint32_t)NR; j += NR) {
        kernel<A, R, NR>(f, K, ar, b.rows(pc, j), kc,
                         d.template block<R>(i, j), NR, pc > 0);
        if (poll.tick((uint64_t)R * NR * (kc + 1)))
            return true;
    }
    for (; j < n; j++) {
        kernel<A, R, 1>(f, K, ar, b.rows(pc, j), kc,
                        d.template block<R>(i, j), 1, pc > 0);
        if (poll.tick((uint64_t)R * (kc + 1)))
            return true;
    }
    return false;
}

template <class A, int MR, int NR, class V>
int product_direct(const packmat_field & f,
                   uint32_t              K,
                   uint32_t              m,
                   uint32_t              k,
                   uint32_t              n,
                   const V &             d,
                   const V &             a,
                   const V &             b,
                   Poll &                poll)
{
    for (uint32_t pc = 0, kc = 0; pc < k; pc += kc) {
        kc = k - pc < KC ? k - pc : KC;
        uint32_t i = 0;
        for (; m - i >= (uint32_t)MR; i += MR)
            if (direct_rows<A, MR, NR>(f, K, n, d, a, b, i, pc, kc, poll))
                return PACKMAT_INTERRUPTED;
        for (; i < m; i++)
            if (direct_rows<A, 1, NR>(f, K, n, d, a, b, i, pc, kc, poll))
                return PACKMAT_INTERRUPTED;
    }
    return PACKMAT_OK;
}

// d = a * b for the residue kinds, d zeroed and its tick taken; views of
// type V
template <class V>
int product_views(const packmat_field & f,
                  packmat_mat           d,
                  packmat_mat           a,
                  packmat_mat           b,
                  void *                scratch,
                  Poll &                p)
{
    const uint32_t m = a.nrows, k = a.ncols, n = b.ncols;
    const V        vd(d), va(a), vb(b);
    const MulPlan  plan = mul_plan(f);
    if (blocked(m, k, n)) {
        switch (panel_kind(f, plan)) {
        case PANEL1:
            return product_blocked<Panel1>(f, plan.K, m, k, n, vd, va, vb,
                                           scratch, p);
        case PANEL1H:
            return product_blocked<Panel1h>(f, plan.K, m, k, n, vd, va, vb,
                                            scratch, p);
        case PANELW:
            return product_blocked<PanelW>(f, plan.K, m, k, n, vd, va, vb,
                                           scratch, p);
        default:
            return product_blocked<Panel3>(f, plan.K, m, k, n, vd, va, vb,
                                           scratch, p);
        }
    }
    switch (plan.kind) {
    case ACC1:
        return product_direct<Acc1, 4, 4>(f, plan.K, m, k, n, vd, va, vb, p);
    case ACC1H:
        return product_direct<Acc1h, 2, 4>(f, plan.K, m, k, n, vd, va, vb, p);
    case ACC2:
        return product_direct<Acc2, 2, 4>(f, plan.K, m, k, n, vd, va, vb, p);
    default:
        return product_direct<Acc3, 3, 2>(f, plan.K, m, k, n, vd, va, vb, p);
    }
}

/****************************************************************************
**
**  Elimination of M32 and M64 by blocks of pivots, with the outputs of
**  echelon.cc's generic code: the same pivots, row swaps and rows, word
**  for word. Cells of type T, uint32_t or uint64_t.
**
**  The blocks are those of lanes.cc: a block starts at column c0 with rank
**  r so far and finds up to kb pivots in consecutive columns of its window
**  [c0, c0 + W), keeping Q (the windows of the pivot rows reduced among
**  themselves), G = A^-1 (A the raw pivot rows at the pivot columns) and U
**  (the windows of the generic code's pivot rows, R = U Q). Rows change
**  only by swaps during the search.
**
**  Then three products with k = b, the pivots of the block, on the panels
**  above, each sum reduced once: the pivot rows become G P = Q; every
**  other row the generic code would clear, with raw entries z at the pivot
**  columns, becomes row - z Q; without PACKMAT_ECHELON_REDUCED, unless only
**  rank or determinant are asked for, the pivot rows become U Q = R. The
**  products start at column c0 + b: left of c0 the pivot rows and Q are
**  zero; at the pivot columns Q is the identity, R is U, and the other rows
**  become zero. The inverse, Gauss-Jordan in place as generic_invert,
**  takes all columns: the pivot rows get the identity at the pivot columns
**  before G P, the other rows zero there before the product, so that they
**  end as -z A^-1.
**
**  The other rows go by chunks of rows with a nonzero z, whose -z the
**  scratch holds; each chunk packs the panels of Q anew.
**
**  Polls: a search ticks 1 + j / CPW per row it reads for pivot j; a row
**  of the bulk 1 + b / CPW for reading z; a panel b ncp / CPW + 1; a
**  micro-kernel of R rows R (b + 1) NR / CPW. Without ECHELON_STOP_ANYWHERE
**  a stop waits for the next whole row operation: a search step, a
**  transform of the pivot rows, or a chunk.
*/

const uint32_t WIDE_KB_MAX = 64;
const uint32_t WIDE_ROWS_MAX = 512;
const size_t   WIDE_COEF_BYTES = (size_t)1 << 16;

inline uint32_t wide_isqrt(uint32_t x)
{
    uint32_t r = 0;
    for (uint32_t bit = 1u << 15; bit; bit >>= 1)
        if ((uint64_t)(r | bit) * (r | bit) <= x)
            r |= bit;
    return r;
}

}    // namespace

uint32_t wide_block_override = 0;

namespace {

// Pivots per block, about c sqrt(d) for the smaller dimension d, a
// multiple of 4: c = 2 for the echelon form, 2.5 for the inverse, whose
// blocks update all rows. Fitted on Apple M1 (clang).
inline uint32_t wide_block_rule(uint32_t d, bool inverse)
{
    if (wide_block_override)
        return wide_block_override < WIDE_KB_MAX ? wide_block_override
                                                 : WIDE_KB_MAX;
    const uint32_t q = inverse ? 10 : 8;    // c in quarters
    const uint32_t kb = (q * wide_isqrt(d) + 8) / 16 * 4;
    return kb < 8 ? 8 : kb > WIDE_KB_MAX ? WIDE_KB_MAX : kb;
}

// Rows and columns from which blocks beat the generic code: the echelon
// forms, the inverse. Apple M1 (clang) and Zen 4 (gcc 14, clang 19) agree
// within a few percent near both.
const uint32_t WIDE_ECHELON_MIN = 40;
const uint32_t WIDE_INVERT_MIN = 20;

inline bool wide_takes(uint32_t nrows, uint32_t ncols, bool inverse)
{
    const uint32_t d = nrows < ncols ? nrows : ncols;
    return d >= (inverse ? WIDE_INVERT_MIN : WIDE_ECHELON_MIN);
}

// Sums of products in the window, by panel: one word on a residue up to
// 2^28, the sum and its high halves up to 2^32, three words above
template <class P>
struct WindowSum {
    typedef Acc3 A;
};

template <>
struct WindowSum<Panel1> {
    typedef Acc1 A;
};

template <>
struct WindowSum<Panel1h> {
    typedef Acc1h A;
};

inline size_t round8(size_t x)
{
    return (x + 7) & ~(size_t)7;
}

// The scratch of the wide elimination of an nr x nc matrix with blocks of
// up to kb pivots, in cells of the panel: Q, U and G, kb x kb each; the
// coefficients of a chunk of `rows` rows; the panel, kb x ncp; for SUMS
// the column pair sums
template <class P>
struct WideLayout {
    uint32_t kb, rows, ncp;
    size_t   coef, panel, eta, bytes;

    WideLayout(uint32_t nr, uint32_t nc, uint32_t k) : kb(k)
    {
        typedef typename P::T PT;
        const size_t          r = WIDE_COEF_BYTES / ((size_t)kb * sizeof(PT));
        rows = r < WIDE_ROWS_MAX ? (uint32_t)r : WIDE_ROWS_MAX;
        rows = rows < nr ? rows : nr;
        ncp = round_up(nc < NC ? nc : NC, P::NR);
        coef = round8(3 * (size_t)kb * kb * sizeof(PT));
        panel = coef + round8((size_t)rows * kb * sizeof(PT));
        eta = panel + round8((size_t)kb * ncp * sizeof(PT));
        bytes = eta + (P::SUMS ? (size_t)ncp * sizeof(uint64_t) : 0);
    }
};

// x s mod n for a fixed s, by Shoup's method if n < 2^63
struct MulBy {
    uint64_t s, sp;
    bool     shoup;

    MulBy(const packmat_field & f, uint64_t x)
        : s(x), sp(0), shoup(f.n >> 63 == 0)
    {
        if (shoup)
            sp = mod_shoup(f, s);
    }
    uint64_t operator()(const packmat_field & f, uint64_t x) const
    {
        return shoup ? mod_mul_shoup(f, x, s, sp) : mod_mul(f, x, s);
    }
};

// R rows of cells of T by their first elements
template <class T, int R>
struct CellRows {
    uint64_t * w;
    size_t     off[R];

    uint64_t get(uint32_t i, uint32_t j) const
    {
        return lane_load<T>(w, (off[i] + j) ^ lane_flip<T>());
    }
    void set(uint32_t i, uint32_t j, uint64_t x) const
    {
        lane_store<T>(w, (off[i] + j) ^ lane_flip<T>(), (T)x);
    }
};

// Rows rows[t] of cells of T, ld elements apart, from column c on, as
// pack() reads them
template <class T>
struct SrcRows {
    const uint64_t * w;
    size_t           ld;
    const uint32_t * rows;
    uint32_t         c;

    uint64_t get(uint32_t t, uint32_t j) const
    {
        return lane_load<T>(w, (rows[t] * ld + c + j) ^ lane_flip<T>());
    }
};

// Elements per row of a matrix of cells of T: rows start at words, or
// share one in the order of the cells
template <class T>
inline size_t row_elements(packmat_mat m)
{
    const uint32_t CPW = 64 / (8 * sizeof(T));
    return layout_rpw(CPW, m.ncols) > 1
               ? m.ncols
               : (size_t)layout_stride(CPW, m.ncols) * CPW;
}

template <class T, class P>
struct Wide {
    typedef typename P::T PT;    // window, coefficients and panels
    static const uint32_t CPW = 64 / (8 * sizeof(T));
    enum { MR = P::MR, NR = P::NR };

    const packmat_field   f;
    const uint32_t        K;
    packmat_mat           m;
    packmat_mat *         t;
    const uint32_t        nr, nc, tc;
    const size_t          ldm, ldt;
    Poll                  p;
    bool                  anywhere, stop;
    const WideLayout<P> & lay;
    PT *                  Q;
    PT *                  U;
    PT *                  G;
    PT *                  coef;
    PT *                  panel;
    uint64_t *            eta;

    // the block: window [c0, c0 + W), b pivots so far, up to kb
    uint32_t c0, W, b, kb;

    Wide(packmat_mat           mm,
         packmat_mat *         tt,
         const WideLayout<P> & l,
         void *                scratch,
         packmat_poll          poll,
         void *                data)
        : f(*mm.f), K(mul_plan(f).K), m(mm), t(tt), nr(mm.nrows),
          nc(mm.ncols), tc(tt ? tt->ncols : 0), ldm(row_elements<T>(mm)),
          ldt(tt ? row_elements<T>(*tt) : 0), p(poll, data), anywhere(false),
          stop(false), lay(l), c0(0), W(0), b(0), kb(0)
    {
        char *       s = static_cast<char *>(scratch);
        const size_t kk = (size_t)lay.kb * lay.kb;
        Q = reinterpret_cast<PT *>(s);
        U = Q + kk;
        G = U + kk;
        coef = reinterpret_cast<PT *>(s + lay.coef);
        panel = reinterpret_cast<PT *>(s + lay.panel);
        eta = P::SUMS ? reinterpret_cast<uint64_t *>(s + lay.eta) : 0;
    }

    uint64_t cell(uint32_t i, uint32_t j) const
    {
        return lane_load<T>(m.w, ((size_t)i * ldm + j) ^ lane_flip<T>());
    }

    void set_cell(uint32_t i, uint32_t j, uint64_t x)
    {
        lane_store<T>(m.w, ((size_t)i * ldm + j) ^ lane_flip<T>(), (T)x);
    }

    PT & at(PT * X, uint32_t i, uint32_t j) const
    {
        return X[(size_t)i * lay.kb + j];
    }
    PT at(const PT * X, uint32_t i, uint32_t j) const
    {
        return X[(size_t)i * lay.kb + j];
    }

    // Count w word operations; true if the caller must stop now. Without
    // `anywhere` a stop waits for the caller's next whole row operation,
    // without further polls.
    bool tick(uint64_t w)
    {
        if (!stop && p.tick(w))
            stop = true;
        return stop && anywhere;
    }

    void swap(uint32_t i, uint32_t j)
    {
        const Ops & op = ops(m.f);
        op.swap_rows(m, i, j);
        if (t)
            op.swap_rows(*t, i, j);
    }

    // The entry of row i at window column b, reduced by the b pivots
    uint64_t reduced_entry(uint32_t i) const
    {
        const uint64_t raw = cell(i, c0 + b);
        if (b == 0)
            return raw;
        typename WindowSum<P>::A acc;
        acc.init(0);
        for (uint32_t x = 0; x < b; x++) {
            const uint64_t z = cell(i, c0 + x);
            if (z)
                acc.add(z, at(Q, x, b));
        }
        return mod_sub(f, raw, acc.reduce(f));
    }

    // Row r + b, with entry v at column c0 + b reduced, becomes pivot b
    void add_pivot(uint32_t r, uint64_t v)
    {
        const uint32_t j = b;
        uint64_t       raw[WIDE_KB_MAX], q[WIDE_KB_MAX], g[WIDE_KB_MAX];
        typename WindowSum<P>::A acc[WIDE_KB_MAX];
        uint64_t                 inv = 0;
        const int                unit = mod_inv(f, v, &inv);
        PACKMAT_ASSERT(unit == PACKMAT_OK);
        (void)unit;
        for (uint32_t x = 0; x < W; x++) {
            raw[x] = cell(r + j, c0 + x);
            acc[x].init(0);
        }

        // q = (raw - raw[0..j) Q) / v from column j on, g = (e_j - raw[0..j)
        // G) / v
        for (uint32_t y = 0; y < j; y++) {
            const uint64_t s = raw[y];
            if (s == 0)
                continue;
            for (uint32_t x = j; x < W; x++)
                acc[x].add(s, at(Q, y, x));
            for (uint32_t x = 0; x < j; x++)
                acc[x].add(s, at(G, y, x));
        }
        const MulBy by_inv(f, inv);
        for (uint32_t x = 0; x < W; x++) {
            const uint64_t s = acc[x].reduce(f);
            const uint64_t y =
                by_inv(f, x < j ? mod_neg(f, s) : mod_sub(f, raw[x], s));
            q[x] = x < j ? 0 : y;
            g[x] = y;
        }
        g[j] = inv;

        // the earlier rows of Q and G lose their entries at column j
        for (uint32_t y = 0; y < j; y++) {
            const uint64_t s = mod_neg(f, at(Q, y, j));
            at(G, y, j) = 0;
            if (s == 0)
                continue;
            const MulBy by(f, s);
            for (uint32_t x = j; x < W; x++)
                at(Q, y, x) = (PT)mod_add(f, at(Q, y, x), by(f, q[x]));
            for (uint32_t x = 0; x <= j; x++)
                at(G, y, x) = (PT)mod_add(f, at(G, y, x), by(f, g[x]));
        }
        for (uint32_t x = 0; x < W; x++)
            at(Q, j, x) = at(U, j, x) = (PT)q[x];
        for (uint32_t x = 0; x <= j; x++)
            at(G, j, x) = (PT)g[x];
        b++;
    }

    // Rows dst[0..cnt) of the matrix at w, ld elements apart, at columns
    // [cs, ce): (themselves if load, else 0) + a times the b rows src[] at
    // those columns, a with cnt rows of b coefficients, lda apart; the
    // rows src[] are read before any row dst[] at the same columns is
    // written. True if the caller must stop at once.
    bool product(uint64_t *       w,
                 size_t           ld,
                 const uint32_t * dst,
                 uint32_t         cnt,
                 const PT *       a,
                 size_t           lda,
                 const uint32_t * src,
                 uint32_t         cs,
                 uint32_t         ce,
                 bool             load)
    {
        const uint32_t NRU = NR;
        const uint64_t ktick = (uint64_t)(b + 1) * NR / CPW;
        uint64_t       xi[MR];
        // steps by the panel just done: jc + ncp may pass 2^32
        for (uint32_t jc = cs, ncj = 0; jc < ce; jc += ncj) {
            ncj = ce - jc < lay.ncp ? ce - jc : lay.ncp;
            const uint32_t   ncpj = round_up(ncj, NR);
            const SrcRows<T> sr = { w, ld, src, jc };
            pack<PT, NR>(panel, sr, b, ncj);
            P::col_sums(f, panel, b, ncpj, eta);
            if (tick((uint64_t)b * ncpj / CPW + 1))
                return true;
            uint32_t i = 0;
            for (; cnt - i >= (uint32_t)MR; i += MR) {
                const PanelRows<PT, 0> ar = { a + i * lda, lda };
                P::row_sums(f, ar, b, MR, xi);
                CellRows<T, MR> d;
                d.w = w;
                for (uint32_t jr = 0; jr < ncj; jr += NR) {
                    const uint32_t nj = ncj - jr < NRU ? ncj - jr : NRU;
                    for (int k = 0; k < MR; k++)
                        d.off[k] = dst[i + k] * ld + jc + jr;
                    P::template run<MR>(f, K, ar, panel + (size_t)jr * b, b,
                                        d, nj, load, xi,
                                        P::SUMS ? eta + jr : 0);
                    if (tick(MR * ktick))
                        return true;
                }
            }
            for (; i < cnt; i++) {
                const PanelRows<PT, 0> ar = { a + i * lda, lda };
                P::row_sums(f, ar, b, 1, xi);
                CellRows<T, 1> d;
                d.w = w;
                for (uint32_t jr = 0; jr < ncj; jr += NR) {
                    const uint32_t nj = ncj - jr < NRU ? ncj - jr : NRU;
                    d.off[0] = dst[i] * ld + jc + jr;
                    P::template run<1>(f, K, ar, panel + (size_t)jr * b, b, d,
                                       nj, load, xi, P::SUMS ? eta + jr : 0);
                    if (tick(ktick))
                        return true;
                }
            }
        }
        return false;
    }

    // Pivot rows r.. r + b - 1 = X times themselves, X = G or U, in m from
    // column cs on and in all of t. True if the caller must stop at once.
    bool transform(uint32_t r, const PT * X, uint32_t cs)
    {
        uint32_t rows[WIDE_KB_MAX];
        for (uint32_t j = 0; j < b; j++)
            rows[j] = r + j;
        return product(m.w, ldm, rows, b, X, lay.kb, rows, cs, nc, false) ||
               (t &&
                product(t->w, ldt, rows, b, X, lay.kb, rows, 0, tc, false));
    }

    // Every row in [lo, hi) but the pivot rows [r, r + b), z its raw
    // entries at the pivot columns, becomes row - z Q: its pivot columns
    // zero, then m from column cs on and all of t. True if the caller must
    // stop now.
    bool bulk(uint32_t lo, uint32_t hi, uint32_t r, uint32_t cs)
    {
        uint32_t src[WIDE_KB_MAX], rows[WIDE_ROWS_MAX];
        for (uint32_t j = 0; j < b; j++)
            src[j] = r + j;
        const uint64_t ztick = 1 + b / CPW;
        for (uint32_t i = lo; i < hi;) {
            uint32_t cnt = 0;
            for (; i < hi && cnt < lay.rows && !stop; i++) {
                if (i >= r && i - r < b)
                    continue;
                PT * z = coef + (size_t)cnt * lay.kb;
                bool any = false;
                for (uint32_t x = 0; x < b; x++) {
                    const uint64_t v = cell(i, c0 + x);
                    z[x] = (PT)(v ? f.n - v : 0);
                    any |= v != 0;
                }
                if (tick(ztick))
                    return true;
                if (!any)
                    continue;
                for (uint32_t x = 0; x < b; x++)
                    set_cell(i, c0 + x, 0);
                rows[cnt++] = i;
            }
            if (cnt && (product(m.w, ldm, rows, cnt, coef, lay.kb, src, cs,
                                nc, true) ||
                        (t && product(t->w, ldt, rows, cnt, coef, lay.kb, src,
                                      0, tc, true))))
                return true;
            if (stop)
                return true;
        }
        return false;
    }

    // The pivot rows at the pivot columns: row j of X, or the identity
    void set_pivot_columns(uint32_t r, const PT * X)
    {
        for (uint32_t j = 0; j < b; j++)
            for (uint32_t y = 0; y < b; y++)
                set_cell(r + j, c0 + y, X ? at(X, j, y) : j == y);
    }

    int echelon(unsigned   flags,
                uint32_t * pivots,
                uint32_t * rank,
                uint64_t * det)
    {
        const bool reduced = flags & PACKMAT_ECHELON_REDUCED;
        anywhere = flags & ECHELON_STOP_ANYWHERE;
        kb = wide_block_rule(nr < nc ? nr : nc, reduced);
        PACKMAT_ASSERT(kb <= lay.kb);
        // rank and determinant need neither R nor Q of the pivot rows
        const bool keep = !anywhere || t || pivots;
        uint32_t   r = 0;
        uint64_t   d = 1;
        bool       odd = false;
        for (uint32_t c = 0; c < nc && r < nr;) {
            c0 = c;
            W = nc - c0 < kb ? nc - c0 : kb;
            b = 0;
            bool gap = false;    // a column without pivot ends the block
            while (b < W && r + b < nr) {
                uint32_t i = r + b;
                uint64_t v = 0;
                for (; i < nr; i++) {
                    v = reduced_entry(i);
                    if (tick(1 + b / CPW))
                        return PACKMAT_INTERRUPTED;
                    if (v)
                        break;
                }
                if (stop)
                    return PACKMAT_INTERRUPTED;
                if (i == nr) {
                    if (flags & ECHELON_STOP_SINGULAR)
                        return PACKMAT_SINGULAR;
                    gap = true;
                    break;
                }
                if (i != r + b) {
                    swap(i, r + b);
                    odd = !odd;
                }
                d = mod_mul(f, d, v);
                if (pivots)
                    pivots[r + b] = c0 + b;
                add_pivot(r, v);
            }
            if (b > 0) {
                set_pivot_columns(r, 0);
                if (transform(r, G, c0 + b) || stop)
                    return PACKMAT_INTERRUPTED;
                if (bulk(reduced ? 0 : r + b, nr, r, c0 + b))
                    return PACKMAT_INTERRUPTED;
                if (!reduced && keep) {
                    set_pivot_columns(r, U);
                    if (transform(r, U, c0 + b) || stop)
                        return PACKMAT_INTERRUPTED;
                }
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

    // In-place Gauss-Jordan as generic_invert: pivot rows become A^-1 at
    // the pivot columns and A^-1 times themselves elsewhere, i.e. G P'
    // with P' the pivot rows with the identity at the pivot columns;
    // every other row i, z its raw entries there, becomes -z A^-1 there
    // and row i - z G P' elsewhere.
    int invert(uint32_t * perm)
    {
        anywhere = true;
        const uint32_t n = nr;
        kb = wide_block_rule(n, true);
        PACKMAT_ASSERT(kb <= lay.kb);
        for (uint32_t k = 0; k < n; k += b) {
            c0 = k;
            W = n - k < kb ? n - k : kb;
            b = 0;
            while (b < W) {
                uint32_t i = k + b;
                uint64_t v = 0;
                for (; i < n; i++) {
                    v = reduced_entry(i);
                    if (tick(1 + b / CPW))
                        return PACKMAT_INTERRUPTED;
                    if (v)
                        break;
                }
                if (i == n)
                    return PACKMAT_SINGULAR;
                perm[k + b] = i;
                if (i != k + b)
                    swap(i, k + b);
                add_pivot(k, v);
            }
            set_pivot_columns(k, 0);
            if (transform(k, G, 0) || bulk(0, n, k, 0))
                return PACKMAT_INTERRUPTED;
        }
        const Ops & op = ops(m.f);
        for (uint32_t k = n; k-- > 0;) {
            if (perm[k] == k)
                continue;
            op.swap_cols(m, k, perm[k]);
            if (tick(n))
                return PACKMAT_INTERRUPTED;
        }
        return PACKMAT_OK;
    }
};

template <class T, class P>
const uint32_t Wide<T, P>::CPW;

// Blocks of the echelon form: the larger of the two rules, so that the
// scratch does not depend on the flags
inline uint32_t wide_echelon_kb(uint32_t nrows, uint32_t ncols)
{
    const uint32_t d = nrows < ncols ? nrows : ncols;
    const uint32_t a = wide_block_rule(d, false),
                   b = wide_block_rule(d, true);
    return a > b ? a : b;
}

template <class P>
size_t wide_echelon_bytes(uint32_t nrows, uint32_t ncols)
{
    return WideLayout<P>(nrows, ncols, wide_echelon_kb(nrows, ncols)).bytes;
}

template <class P>
size_t wide_invert_bytes(uint32_t n)
{
    return WideLayout<P>(n, n, wide_block_rule(n, true)).bytes;
}

template <class T, class P>
int wide_echelon_with(packmat_mat   m,
                      packmat_mat * t,
                      unsigned      flags,
                      uint32_t *    pivots,
                      uint32_t *    rank,
                      uint64_t *    det,
                      void *        scratch,
                      packmat_poll  poll,
                      void *        data)
{
    const WideLayout<P> lay(m.nrows, m.ncols,
                            wide_echelon_kb(m.nrows, m.ncols));
    Wide<T, P>          e(m, t, lay, scratch, poll, data);
    return e.echelon(flags, pivots, rank, det);
}

template <class T, class P>
int wide_invert_with(packmat_mat  m,
                     uint32_t *   perm,
                     void *       scratch,
                     packmat_poll poll,
                     void *       data)
{
    const WideLayout<P> lay(m.nrows, m.nrows, wide_block_rule(m.nrows, true));
    Wide<T, P>          e(m, 0, lay, scratch, poll, data);
    return e.invert(perm);
}

// The panel P for cells of type T. 32-bit cells hold n <= 2^32, whose
// products take Panel1 or Panel1h; mapping the wider panels to Panel1h
// keeps them out of the 32-bit code.
template <class T, class P>
struct WidePanel {
    typedef P type;
};

template <class P>
struct WidePanel<uint32_t, P> {
    typedef Panel1h type;
};

}    // namespace

template <class T>
size_t
wide_echelon_scratch(const packmat_field * f, uint32_t nrows, uint32_t ncols)
{
    if (!wide_takes(nrows, ncols, false))
        return generic_echelon_scratch(f, nrows, ncols);
    switch (panel_kind(*f, mul_plan(*f))) {
    case PANEL1:
        return wide_echelon_bytes<Panel1>(nrows, ncols);
    case PANEL1H:
        return wide_echelon_bytes<Panel1h>(nrows, ncols);
    case PANELW:
        return wide_echelon_bytes<PanelW>(nrows, ncols);
    default:
        return wide_echelon_bytes<Panel3>(nrows, ncols);
    }
}

template <class T>
int wide_echelon(packmat_mat   m,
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
    if (!wide_takes(m.nrows, m.ncols, false))
        return generic_echelon(m, t, flags, pivots, rank, det, scratch, poll,
                               data);
    const PanelKind k = panel_kind(*m.f, mul_plan(*m.f));
    PACKMAT_ASSERT(sizeof(T) == 8 || k == PANEL1 || k == PANEL1H);
    switch (k) {
    case PANEL1:
        return wide_echelon_with<T, Panel1>(m, t, flags, pivots, rank, det,
                                            scratch, poll, data);
    case PANEL1H:
        return wide_echelon_with<T, Panel1h>(m, t, flags, pivots, rank, det,
                                             scratch, poll, data);
    case PANELW:
        return wide_echelon_with<T, typename WidePanel<T, PanelW>::type>(
            m, t, flags, pivots, rank, det, scratch, poll, data);
    default:
        return wide_echelon_with<T, typename WidePanel<T, Panel3>::type>(
            m, t, flags, pivots, rank, det, scratch, poll, data);
    }
}

template <class T>
size_t wide_invert_scratch(const packmat_field * f, uint32_t n)
{
    if (!wide_takes(n, n, true))
        return generic_invert_scratch(f, n);
    switch (panel_kind(*f, mul_plan(*f))) {
    case PANEL1:
        return wide_invert_bytes<Panel1>(n);
    case PANEL1H:
        return wide_invert_bytes<Panel1h>(n);
    case PANELW:
        return wide_invert_bytes<PanelW>(n);
    default:
        return wide_invert_bytes<Panel3>(n);
    }
}

template <class T>
int wide_invert(packmat_mat  m,
                uint32_t *   perm,
                void *       scratch,
                packmat_poll poll,
                void *       data)
{
    PACKMAT_ASSERT(m.f->prime);
    PACKMAT_ASSERT(m.nrows == m.ncols);
    if (!wide_takes(m.nrows, m.nrows, true))
        return generic_invert(m, perm, scratch, poll, data);
    const PanelKind k = panel_kind(*m.f, mul_plan(*m.f));
    PACKMAT_ASSERT(sizeof(T) == 8 || k == PANEL1 || k == PANEL1H);
    switch (k) {
    case PANEL1:
        return wide_invert_with<T, Panel1>(m, perm, scratch, poll, data);
    case PANEL1H:
        return wide_invert_with<T, Panel1h>(m, perm, scratch, poll, data);
    case PANELW:
        return wide_invert_with<T, typename WidePanel<T, PanelW>::type>(
            m, perm, scratch, poll, data);
    default:
        return wide_invert_with<T, typename WidePanel<T, Panel3>::type>(
            m, perm, scratch, poll, data);
    }
}

template <class T>
uint32_t wide_block_width(const packmat_field &, uint32_t d, bool inverse)
{
    return wide_block_rule(d, inverse);
}

template uint32_t
wide_block_width<uint32_t>(const packmat_field &, uint32_t, bool);
template uint32_t
wide_block_width<uint64_t>(const packmat_field &, uint32_t, bool);

// Word arithmetic for ops.h: a word is one residue. A scalar multiplies by
// Shoup's method if n < 2^63, else through the preinverse.
struct M64 : WordPasses<M64> {
    static const unsigned B = 64;

    struct Scalar {
        uint64_t s, sp;
        bool     shoup;
    };

    static Scalar scalar(const packmat_field & f, uint64_t s)
    {
        Scalar c;
        c.s = s;
        c.shoup = f.n >> 63 == 0;
        c.sp = c.shoup ? mod_shoup(f, s) : 0;
        return c;
    }

    static uint64_t add(const packmat_field & f, uint64_t x, uint64_t y)
    {
        return mod_add(f, x, y);
    }

    static uint64_t sub(const packmat_field & f, uint64_t x, uint64_t y)
    {
        return mod_sub(f, x, y);
    }

    static uint64_t neg(const packmat_field & f, uint64_t x)
    {
        return mod_neg(f, x);
    }

    static uint64_t mul(const packmat_field & f, uint64_t x, const Scalar & c)
    {
        return c.shoup ? mod_mul_shoup(f, x, c.s, c.sp) : mod_mul(f, x, c.s);
    }

    static uint64_t
    addmul(const packmat_field & f, uint64_t y, uint64_t x, const Scalar & c)
    {
        return mod_add(f, y, mul(f, x, c));
    }

    static int inverse(const packmat_field & f, uint64_t x, uint64_t * inv)
    {
        return mod_inv(f, x, inv);
    }

    static uint64_t dot(packmat_mat a, packmat_mat b)
    {
        DotAcc acc;
        for (uint32_t k = 0; k < a.ncols; k++)
            acc.add(a.w[k], b.w[k]);
        return acc.reduce(*a.f);
    }

    static size_t
    mul_scratch(const packmat_field * f, uint32_t m, uint32_t k, uint32_t n)
    {
        return mul_scratch_bytes(*f, m, k, n);
    }

    static int product(packmat_mat  d,
                       packmat_mat  a,
                       packmat_mat  b,
                       void *       scratch,
                       packmat_poll poll,
                       void *       data)
    {
        Generic<M64>::zero(d);
        Poll p(poll, data);
        if (p.tick(plain_words(d)))
            return PACKMAT_INTERRUPTED;
        const packmat_field f = *d.f;
        return product_views<WordView>(f, d, a, b, scratch, p);
    }

    static int mat_mul_vec(packmat_mat  d,
                           packmat_mat  m,
                           packmat_mat  v,
                           packmat_poll poll,
                           void *       data)
    {
        return Generic<M64>::mat_mul_vec_by_product(d, m, v, poll, data);
    }
};

const Ops m64_ops = make_ops<M64>(wide_echelon_scratch<uint64_t>,
                                  wide_echelon<uint64_t>,
                                  wide_invert_scratch<uint64_t>,
                                  wide_invert<uint64_t>);

/****************************************************************************
**
**  The narrow kinds M8, M16 and M32: residues mod n <= 2^B in cells of T,
**  B bits, with W twice as wide. Multiplications of cells take n, s and s'
**  as P: W for M8, so that clang computes in lanes of 16 bits; T for M16
**  and M32, so that every product is one of two cells (SIMD has no 64 x
**  64-bit product).
**
**  The word arithmetic of ops.h is SWAR: the even and the odd cells of a
**  word, each in a field of 2B bits, so that sums below 2n and products
**  below 2^(2B) stay in their field. Passes over whole words treat them
**  as arrays of T instead (with PACKMAT_PORTABLE, by the word arithmetic),
**  which compilers vectorise; the order of cells inside a word does not
**  matter there. A fixed scalar s multiplies by Shoup's method with s' =
**  floor(s 2^B / n) < 2^B: q = floor(x s' / 2^B) is the quotient of x s /
**  n or one less, for any n <= 2^B.
*/

// M32 takes the products above
template <>
size_t lane_mul_scratch<uint32_t>(const packmat_field & f,
                                  uint32_t              m,
                                  uint32_t              k,
                                  uint32_t              n)
{
    return mul_scratch_bytes(f, m, k, n);
}

template <>
int lane_product<uint32_t>(const packmat_field &,
                           packmat_mat,
                           packmat_mat,
                           packmat_mat,
                           void *,
                           Poll &)
{
    PACKMAT_ASSERT(0);
    return PACKMAT_OK;
}

template <class T, class W, class P>
struct Narrow : WordPasses<Narrow<T, W, P>> {
    static const unsigned B = 8 * sizeof(T);
    static const uint32_t CPW = 64 / B;
    typedef Cells<B>      C;

    struct Scalar {
        uint64_t s, sp;
    };

    static Scalar scalar(const packmat_field & f, uint64_t s)
    {
        PACKMAT_ASSERT(s < f.n);
        Scalar c;
        c.s = s;
        c.sp = (s << B) / f.n;
        return c;
    }

    /************************************************************************
    **
    **  SWAR on a word
    */

    // The even cells; bit 0 and bit 2B - 1 of each field
    static uint64_t even()
    {
        return ~(uint64_t)0 / (((uint64_t)1 << B) + 1);
    }
    static uint64_t low()
    {
        return even() / C::MASK;
    }
    static uint64_t top()
    {
        return low() << (2 * B - 1);
    }

    // Fields below 2n reduced: t has the top bit of a field set iff the
    // field is at least n, with no borrow, since 2n <= 2^(2B - 1)
    static uint64_t reduce_fields(const packmat_field & f, uint64_t s)
    {
        const uint64_t t = (s | top()) - low() * f.n;
        return s - ((t >> (2 * B - 1)) & low()) * f.n;
    }

    static uint64_t add(const packmat_field & f, uint64_t x, uint64_t y)
    {
        const uint64_t e = even();
        const uint64_t lo = (x & e) + (y & e);
        const uint64_t hi = ((x >> B) & e) + ((y >> B) & e);
        return reduce_fields(f, lo) | reduce_fields(f, hi) << B;
    }

    // x + n - y in each field
    static uint64_t sub(const packmat_field & f, uint64_t x, uint64_t y)
    {
        const uint64_t e = even(), n = low() * f.n;
        const uint64_t lo = (x & e) + n - (y & e);
        const uint64_t hi = ((x >> B) & e) + n - ((y >> B) & e);
        return reduce_fields(f, lo) | reduce_fields(f, hi) << B;
    }

    static uint64_t neg(const packmat_field & f, uint64_t x)
    {
        const uint64_t e = even(), n = low() * f.n;
        return reduce_fields(f, n - (x & e)) |
               reduce_fields(f, n - ((x >> B) & e)) << B;
    }

    // Shoup in the fields of v, which hold cells
    static uint64_t
    mul_fields(const packmat_field & f, uint64_t v, const Scalar & c)
    {
        const uint64_t q = ((v * c.sp) >> B) & even();
        return reduce_fields(f, v * c.s - q * f.n);
    }

    static uint64_t mul(const packmat_field & f, uint64_t x, const Scalar & c)
    {
        const uint64_t e = even();
        return mul_fields(f, x & e, c) | mul_fields(f, (x >> B) & e, c) << B;
    }

    static uint64_t
    addmul(const packmat_field & f, uint64_t y, uint64_t x, const Scalar & c)
    {
        return add(f, y, mul(f, x, c));
    }

    static int inverse(const packmat_field & f, uint64_t x, uint64_t * inv)
    {
        return mod_inv(f, x, inv);
    }

    /************************************************************************
    **
    **  Cells as T: n is W, which holds 2^B; in T, n - y wraps to the right
    **  value even for n = 2^B, so add, sub and neg stay in T
    */

    static T add_cell(T x, T y, T nt)
    {
        const T t = (T)(nt - y);
        return (T)(x >= t ? x - t : x + y);
    }

    static T sub_cell(T x, T y, T nt)
    {
        const T d = (T)(x - y);
        return x >= y ? d : (T)(d + nt);
    }

    static T neg_cell(T x, T nt)
    {
        return x ? (T)(nt - x) : 0;
    }

    // n < 2^B
    static T mul_cell(T x, P s, P sp, P n)
    {
        const P q = (P)((W)((W)x * sp) >> B);
        const W r = (W)((W)((W)x * s) - (W)((W)q * n));
        return (T)(r >= n ? r - n : r);
    }

#ifndef PACKMAT_PORTABLE
    // d[e] = op(a[e]) over `cells` cells; d may be a, which needs its own
    // loop for clang to vectorise it without overlap checks
    template <class Op>
    static void lanes(uint64_t * d, const uint64_t * a, size_t cells, Op op)
    {
        if (d == a) {
            for (size_t e = 0; e < cells; e++)
                lane_store<T>(d, e, op(lane_load<T>(d, e)));
            return;
        }
        PACKMAT_APART
        for (size_t e = 0; e < cells; e++)
            lane_store<T>(d, e, op(lane_load<T>(a, e)));
    }

    // d[e] = op(a[e], b[e]); d may be a or b
    template <class Op>
    static void lanes(uint64_t *       d,
                      const uint64_t * a,
                      const uint64_t * b,
                      size_t           cells,
                      Op               op)
    {
        if (d == a) {
            PACKMAT_APART
            for (size_t e = 0; e < cells; e++)
                lane_store<T>(d, e,
                              op(lane_load<T>(d, e), lane_load<T>(b, e)));
            return;
        }
        if (d == b) {
            PACKMAT_APART
            for (size_t e = 0; e < cells; e++)
                lane_store<T>(d, e,
                              op(lane_load<T>(a, e), lane_load<T>(d, e)));
            return;
        }
        PACKMAT_APART
        for (size_t e = 0; e < cells; e++)
            lane_store<T>(d, e, op(lane_load<T>(a, e), lane_load<T>(b, e)));
    }

    static void add_words(const packmat_field & f,
                          uint64_t *            d,
                          const uint64_t *      a,
                          const uint64_t *      b,
                          size_t                words)
    {
        const T nt = (T)f.n;
        lanes(d, a, b, words * CPW,
              [nt](T x, T y) { return add_cell(x, y, nt); });
    }

    static void sub_words(const packmat_field & f,
                          uint64_t *            d,
                          const uint64_t *      a,
                          const uint64_t *      b,
                          size_t                words)
    {
        const T nt = (T)f.n;
        lanes(d, a, b, words * CPW,
              [nt](T x, T y) { return sub_cell(x, y, nt); });
    }

    static void neg_words(const packmat_field & f,
                          uint64_t *            d,
                          const uint64_t *      a,
                          size_t                words)
    {
        const T nt = (T)f.n;
        lanes(d, a, words * CPW, [nt](T x) { return neg_cell(x, nt); });
    }

    // For n = 2^B the product wraps in T. The test is on n as P: after a
    // test of f.n, clang does not vectorise q * n for M32. M8 with n <=
    // 128 multiplies two words and more in bytes (ByteShoup).
    static void mul_words(const packmat_field & f,
                          uint64_t *            d,
                          const uint64_t *      a,
                          size_t                words,
                          const Scalar &        c)
    {
#ifdef PACKMAT_HAVE_VECTORS
        if (B == 8 && f.n <= 128 && words >= 2) {
            ByteShoup(c.s, c.sp, f.n).mul_words(d, a, words);
            return;
        }
#endif
        const P s = (P)c.s, sp = (P)c.sp, n = (P)f.n;
        if (n == 0)
            lanes(d, a, words * CPW, [s](T x) { return (T)((W)x * s); });
        else
            lanes(d, a, words * CPW,
                  [s, sp, n](T x) { return mul_cell(x, s, sp, n); });
    }

    // d += s * a; d may be a
    static void addmul_words(const packmat_field & f,
                             uint64_t *            d,
                             const uint64_t *      a,
                             size_t                words,
                             const Scalar &        c)
    {
#ifdef PACKMAT_HAVE_VECTORS
        if (B == 8 && f.n <= 128 && words >= 2) {
            ByteShoup(c.s, c.sp, f.n).addmul_words(d, a, words);
            return;
        }
#endif
        const P s = (P)c.s, sp = (P)c.sp, n = (P)f.n;
        const T nt = (T)f.n;
        if (n == 0)
            lanes(d, d, a, words * CPW,
                  [s](T y, T x) { return (T)(y + (W)x * s); });
        else
            lanes(d, d, a, words * CPW, [s, sp, n, nt](T y, T x) {
                return add_cell(y, mul_cell(x, s, sp, n), nt);
            });
    }
#endif

    /************************************************************************
    **
    **  Dot products and products
    */

    // Over all cells of the words, so that the order of cells inside a
    // word does not matter; unused cells are zero. Products below 2^(2B):
    // up to 2^32 + 3 of them fit a word for B <= 16; for B = 32, sums and
    // high halves as in Acc1h
    static uint64_t dot(packmat_mat a, packmat_mat b)
    {
        const packmat_field f = *a.f;
        const size_t        cells = plain_words(a) * CPW;
        uint64_t            c = 0, h = 0;
        for (size_t e = 0; e < cells; e++) {
            const uint64_t p =
                (uint64_t)lane_load<T>(a.w, e) * lane_load<T>(b.w, e);
            c += p;
            if (B == 32)
                h += p >> 32;
        }
        return B == 32 ? reduce_split(f, c, h) : mod_reduce(f, c);
    }

    // M8 and M16 in lanes.cc, M32 here
    static size_t
    mul_scratch(const packmat_field * f, uint32_t m, uint32_t k, uint32_t n)
    {
        return lane_mul_scratch<T>(*f, m, k, n);
    }

    // v * M for at most SPARSE nonzero entries x of v, at j: d += x row j
    // of b per entry, d zero; the lanes would cost more to set up and
    // reduce. Ticks the words of v either way, then of each row; -1 if v
    // has more.
    static const unsigned SPARSE = 4;

    static int
    sparse_vec_mul(packmat_mat d, packmat_mat v, packmat_mat b, Poll & p)
    {
        const uint32_t k = v.ncols;
        const size_t   vw = k / CPW + (k % CPW != 0);
        // a dense v stops the count early; zero words cost a test
        unsigned cnt = 0;
        for (size_t w = 0; w < vw && cnt <= SPARSE; w++)
            if (v.w[w] != 0)
                cnt += popcount64(C::nonzero_marks(v.w[w]));
        if (p.tick(vw))
            return PACKMAT_INTERRUPTED;
        if (cnt > SPARSE)
            return -1;
        const uint32_t n = b.ncols;
        const uint64_t rw =
            layout_rpw(CPW, n) > 1 ? 1 : layout_stride(CPW, n);
        for (size_t w = 0; w < vw; w++) {
            const uint64_t x = v.w[w];
            if (x == 0)
                continue;
            for (uint64_t g = C::nonzero_marks(x); g; g &= g - 1) {
                const unsigned c = ctz64(g) / B;
                Generic<Narrow>::addmul_row(d, 0, b, (uint32_t)(w * CPW + c),
                                            (x >> (c * B)) & C::MASK, 0, n);
                if (p.tick(rw))
                    return PACKMAT_INTERRUPTED;
            }
        }
        return PACKMAT_OK;
    }

    static int product(packmat_mat  d,
                       packmat_mat  a,
                       packmat_mat  b,
                       void *       scratch,
                       packmat_poll poll,
                       void *       data)
    {
        Generic<Narrow>::zero(d);
        Poll p(poll, data);
        if (p.tick(plain_words(d)))
            return PACKMAT_INTERRUPTED;
        if (a.nrows == 1 && a.ncols > 0 && b.ncols > 0) {
            const int st = sparse_vec_mul(d, a, b, p);
            if (st >= 0)
                return st;
        }
        const packmat_field f = *d.f;
        if (B < 32 && lane_takes(CPW, a.nrows, a.ncols, b.ncols))
            return lane_product<T>(f, d, a, b, scratch, p);
        if (lane_irregular<T>(a) || lane_irregular<T>(b) ||
            lane_irregular<T>(d))
            return product_views<LaneView<T, true>>(f, d, a, b, scratch, p);
        return product_views<LaneView<T, false>>(f, d, a, b, scratch, p);
    }

    // d[i] = row i of m times v, summed as in dot; ticks 1 + ncols per
    // row, as the product of m and v as a column, at most POLL_WORK cells
    // apart
    static int mat_mul_vec(packmat_mat  d,
                           packmat_mat  m,
                           packmat_mat  v,
                           packmat_poll poll,
                           void *       data)
    {
        // long rows in a loop of their own: with one loop for both, the
        // short rows spilled registers, 9-16% at 20 columns
        return m.ncols > POLL_WORK ? mul_rows<true>(d, m, v, poll, data)
                                   : mul_rows<false>(d, m, v, poll, data);
    }

    // the body of mat_mul_vec; with SPLIT it ticks every POLL_WORK cells
    // of a row
    template <bool SPLIT>
    static int mul_rows(packmat_mat  d,
                        packmat_mat  m,
                        packmat_mat  v,
                        packmat_poll poll,
                        void *       data)
    {
        Generic<Narrow>::zero(d);
        Poll p(poll, data);
        if (p.tick(plain_words(d)))
            return PACKMAT_INTERRUPTED;
        const packmat_field     f = *d.f;
        const LaneView<T, true> vm(m);
        const size_t            flip = lane_flip<T>();
        for (uint32_t i = 0; i < m.nrows; i++) {
            const size_t r = vm.row(i);
            uint64_t     c = 0, h = 0;
            auto         sum = [&](uint32_t j0, uint32_t j1) {
                if (B == 8) {
                    // at most 2^16 products below 2^16: 32-bit sums,
                    // which compilers form by dot-product instructions
                    uint32_t s = 0;
                    for (uint32_t j = j0; j < j1; j++)
                        s += (uint32_t)lane_load<T>(m.w, (r + j) ^ flip) *
                             lane_load<T>(v.w, j ^ flip);
                    c += s;
                    return;
                }
                for (uint32_t j = j0; j < j1; j++) {
                    const uint64_t x =
                        (uint64_t)lane_load<T>(m.w, (r + j) ^ flip) *
                        lane_load<T>(v.w, j ^ flip);
                    c += x;
                    if (B == 32)
                        h += x >> 32;
                }
            };

            uint32_t j0 = 0;
            for (; SPLIT && m.ncols - j0 > POLL_WORK;
                 j0 += (uint32_t)POLL_WORK) {
                sum(j0, j0 + (uint32_t)POLL_WORK);
                if (p.tick(POLL_WORK))
                    return PACKMAT_INTERRUPTED;
            }
            sum(j0, m.ncols);
            lane_store<T>(
                d.w, i ^ flip,
                (T)(B == 32 ? reduce_split(f, c, h) : mod_reduce(f, c)));
            if (p.tick(1 + (uint64_t)(m.ncols - j0)))
                return PACKMAT_INTERRUPTED;
        }
        return PACKMAT_OK;
    }
};

template <class T, class W, class P>
const unsigned Narrow<T, W, P>::B;
template <class T, class W, class P>
const uint32_t Narrow<T, W, P>::CPW;

namespace {

// d = the transpose of a, cell by cell as T, in strips of 32 columns of a:
// the cells of a strip are consecutive in a row of a, and in d at the
// same place of 32 rows
template <class T>
void lane_transpose(packmat_mat d, packmat_mat a)
{
    const uint32_t STRIP = 32;
    if (plain_words(d))
        memset(d.w, 0, plain_words(d) * sizeof(uint64_t));
    const LaneView<T, true> va(a), vd(d);
    const size_t            flip = lane_flip<T>();
    size_t                  dr[STRIP];
    for (uint32_t jb = 0; jb < a.ncols; jb += STRIP) {
        const uint32_t je = a.ncols - jb < STRIP ? a.ncols : jb + STRIP;
        for (uint32_t j = jb; j < je; j++)
            dr[j - jb] = vd.row(j);
        for (uint32_t i = 0; i < a.nrows; i++) {
            const size_t ar = va.row(i);
            for (uint32_t j = jb; j < je; j++)
                lane_store<T>(d.w, (dr[j - jb] + i) ^ flip,
                              lane_load<T>(a.w, (ar + j) ^ flip));
        }
    }
}

}    // namespace

template <>
void Generic<Narrow<uint8_t, uint16_t, uint16_t>>::transpose(packmat_mat d,
                                                             packmat_mat a)
{
    lane_transpose<uint8_t>(d, a);
}

template <>
void Generic<Narrow<uint16_t, uint32_t, uint16_t>>::transpose(packmat_mat d,
                                                              packmat_mat a)
{
    lane_transpose<uint16_t>(d, a);
}

template <>
void Generic<Narrow<uint32_t, uint64_t, uint32_t>>::transpose(packmat_mat d,
                                                              packmat_mat a)
{
    lane_transpose<uint32_t>(d, a);
}

const Ops m8_ops =
    make_ops<Narrow<uint8_t, uint16_t, uint16_t>>(generic_echelon_scratch,
                                                  lane_echelon<uint8_t>,
                                                  generic_invert_scratch,
                                                  lane_invert<uint8_t>);
const Ops m16_ops =
    make_ops<Narrow<uint16_t, uint32_t, uint16_t>>(generic_echelon_scratch,
                                                   lane_echelon<uint16_t>,
                                                   generic_invert_scratch,
                                                   lane_invert<uint16_t>);
const Ops m32_ops = make_ops<Narrow<uint32_t, uint64_t, uint32_t>>(
    wide_echelon_scratch<uint32_t>,
    wide_echelon<uint32_t>,
    wide_invert_scratch<uint32_t>,
    wide_invert<uint32_t>);

}    // namespace packmat


using namespace packmat;

extern "C" {

uint64_t packmat_mod_reduce(const packmat_field * f, uint64_t a)
{
    return mod_reduce(*f, a);
}

uint64_t
packmat_mod_reduce2(const packmat_field * f, uint64_t hi, uint64_t lo)
{
    return mod_reduce2(*f, hi, lo);
}

uint64_t packmat_mod_add(const packmat_field * f, uint64_t a, uint64_t b)
{
    return mod_add(*f, a, b);
}

uint64_t packmat_mod_sub(const packmat_field * f, uint64_t a, uint64_t b)
{
    return mod_sub(*f, a, b);
}

uint64_t packmat_mod_neg(const packmat_field * f, uint64_t a)
{
    return mod_neg(*f, a);
}

uint64_t packmat_mod_mul(const packmat_field * f, uint64_t a, uint64_t b)
{
    return mod_mul(*f, a, b);
}

uint64_t packmat_mod_shoup(const packmat_field * f, uint64_t s)
{
    return mod_shoup(*f, s);
}

uint64_t packmat_mod_mul_shoup(const packmat_field * f,
                               uint64_t              a,
                               uint64_t              s,
                               uint64_t              sp)
{
    return mod_mul_shoup(*f, a, s, sp);
}

int packmat_mod_inv(const packmat_field * f, uint64_t a, uint64_t * inv)
{
    return mod_inv(*f, a, inv);
}

}    // extern "C"
