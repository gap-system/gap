/****************************************************************************
**
**  This file is part of GAP, a system for computational discrete algebra.
**
**  Copyright of GAP belongs to its developers, whose names are too numerous
**  to list here. Please refer to the COPYRIGHT file for details.
**
**  SPDX-License-Identifier: GPL-2.0-or-later
**
**  Kernels of the residue kind M64, and the C API of residue arithmetic.
*/

#include "ops.h"

namespace packmat {

const Kernels m64_kernels = cell_kernels<64>();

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
**  the micro-kernel into SIMD multiply-accumulates.
*/

enum AccKind { ACC1, ACC1H, ACC2, ACC3 };

const uint32_t KC = 256;
const uint32_t NC = 124;
const uint32_t BLOCKED_DIM = 4;    // the largest MR and NR
const uint64_t BLOCKED_MIN = (uint64_t)1 << 15;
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

// m*k*n may pass 2^64; m*k does not
inline bool blocked(uint32_t m, uint32_t k, uint32_t n)
{
    const uint64_t mk = (uint64_t)m * k;
    return m >= BLOCKED_DIM && n >= BLOCKED_DIM &&
           (mk >= BLOCKED_MIN || mk * n >= BLOCKED_MIN);
}

inline uint32_t round_up(uint32_t x, uint32_t r)
{
    return (x + r - 1) / r * r;
}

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

// Three words; top counts carries, fewer than 2^32 <= n. In words rather
// than an __int128 sum, which compilers keep in fewer registers.
struct Acc3 {
    uint64_t lo, hi, top;

    void init(uint64_t r)
    {
        lo = r;
        hi = top = 0;
    }
#ifdef PACKMAT_HAVE_INT128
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

// d[0..MR, 0..nr) = (d if load) + a[0..MR, 0..kc) * b[0..kc, 0..NR), with
// row strides lda, ldb, ldd; nr <= NR. The sums are reduced every K
// products.
template <class A, int MR, int NR>
void kernel(const packmat_field & f,
            uint32_t              K,
            const uint64_t *      a,
            size_t                lda,
            const uint64_t *      b,
            size_t                ldb,
            uint32_t              kc,
            uint64_t *            d,
            size_t                ldd,
            uint32_t              nr,
            bool                  load)
{
    A acc[MR][NR];
    for (int i = 0; i < MR; i++)
        for (int j = 0; j < NR; j++)
            acc[i][j].init(load && (uint32_t)j < nr ? d[i * ldd + j] : 0);
    uint32_t t = 0;
    for (;;) {
        const uint32_t end = kc - t > K ? t + K : kc;
        for (; t < end; t++) {
            uint64_t x[MR], y[NR];
            for (int i = 0; i < MR; i++)
                x[i] = a[i * lda + t];
            for (int j = 0; j < NR; j++)
                y[j] = b[t * ldb + j];
            for (int i = 0; i < MR; i++)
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
                d[i * ldd + j] = acc[i][j].reduce(f);
}

// As kernel<Acc1>, over a panel of 32-bit residues with NR columns; kc <=
// K1, so the sums need no reduction inside
template <int MR, int NR>
void kernel1(const packmat_field & f,
             const uint64_t *      a,
             size_t                lda,
             const uint32_t *      b,
             uint32_t              kc,
             uint64_t *            d,
             size_t                ldd,
             uint32_t              nr,
             bool                  load)
{
    uint64_t c[MR][NR];
    for (int i = 0; i < MR; i++)
        for (int j = 0; j < NR; j++)
            c[i][j] = load && (uint32_t)j < nr ? d[i * ldd + j] : 0;
    for (uint32_t t = 0; t < kc; t++) {
        const uint32_t * y = b + (size_t)t * NR;
        for (int i = 0; i < MR; i++) {
            const uint64_t x = (uint32_t)a[i * lda + t];
            for (int j = 0; j < NR; j++)
                c[i][j] += x * y[j];
        }
    }
    for (int i = 0; i < MR; i++)
        for (int j = 0; j < NR; j++)
            if ((uint32_t)j < nr)
                d[i * ldd + j] = mod_reduce(f, c[i][j]);
}

// As kernel<Acc1h>, over a panel of 32-bit residues with NR columns
template <int MR, int NR>
void kernel1h(const packmat_field & f,
              const uint64_t *      a,
              size_t                lda,
              const uint32_t *      b,
              uint32_t              kc,
              uint64_t *            d,
              size_t                ldd,
              uint32_t              nr,
              bool                  load)
{
    uint64_t c[MR][NR], h[MR][NR];
    for (int i = 0; i < MR; i++)
        for (int j = 0; j < NR; j++) {
            c[i][j] = load && (uint32_t)j < nr ? d[i * ldd + j] : 0;
            h[i][j] = 0;
        }
    for (uint32_t t = 0; t < kc; t++) {
        const uint32_t * y = b + (size_t)t * NR;
        for (int i = 0; i < MR; i++) {
            const uint64_t x = (uint32_t)a[i * lda + t];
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
                d[i * ldd + j] = reduce_split(f, c[i][j], h[i][j]);
}

// Winograd's inner product: x0 y0 + x1 y1 = (x0 + y1)(x1 + y0) - x0 x1 -
// y0 y1, one multiplication for two. The start value subtracts xi[i], the
// sum of x0 x1 over row i of a, and eta[j], that of y0 y1 over column j of
// the panel. Needs n < 2^63, so that x + y < 2^64; the products of sums
// take three words. (For n >= 2^63, reducing x + y costs more than the
// multiplication saved.)
template <int MR, int NR>
void kernelw(const packmat_field & f,
             const uint64_t *      a,
             size_t                lda,
             const uint64_t *      b,
             uint32_t              kc,
             uint64_t *            d,
             size_t                ldd,
             uint32_t              nr,
             bool                  load,
             const uint64_t *      xi,
             const uint64_t *      eta)
{
    Acc3 acc[MR][NR];
    for (int i = 0; i < MR; i++)
        for (int j = 0; j < NR; j++) {
            const uint64_t r = load && (uint32_t)j < nr ? d[i * ldd + j] : 0;
            acc[i][j].init(mod_sub(f, mod_sub(f, r, xi[i]), eta[j]));
        }
    for (uint32_t t = 0; t + 1 < kc; t += 2) {
        const uint64_t * y = b + (size_t)t * NR;
        uint64_t         x0[MR], x1[MR];
        for (int i = 0; i < MR; i++) {
            x0[i] = a[i * lda + t];
            x1[i] = a[i * lda + t + 1];
        }
        for (int i = 0; i < MR; i++)
            for (int j = 0; j < NR; j++)
                acc[i][j].add(x0[i] + y[NR + j], x1[i] + y[j]);
    }
    if (kc % 2) {
        const uint64_t * y = b + (size_t)(kc - 1) * NR;
        for (int i = 0; i < MR; i++)
            for (int j = 0; j < NR; j++)
                acc[i][j].add(a[i * lda + kc - 1], y[j]);
    }
    for (int i = 0; i < MR; i++)
        for (int j = 0; j < NR; j++)
            if ((uint32_t)j < nr)
                d[i * ldd + j] = acc[i][j].reduce(f);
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
    static void row_sums(const packmat_field &,
                         const uint64_t *,
                         size_t,
                         uint32_t,
                         uint32_t,
                         uint64_t *)
    {
    }
};

struct Panel1 : NoSums {
    typedef uint32_t T;
    enum { MR = 4, NR = 4 };
    template <int R>
    static void run(const packmat_field & f,
                    uint32_t,
                    const uint64_t * a,
                    size_t           lda,
                    const T *        b,
                    uint32_t         kc,
                    uint64_t *       d,
                    size_t           ldd,
                    uint32_t         nr,
                    bool             load,
                    const uint64_t *,
                    const uint64_t *)
    {
        kernel1<R, NR>(f, a, lda, b, kc, d, ldd, nr, load);
    }
};

struct Panel1h : NoSums {
    typedef uint32_t T;
    enum { MR = 3, NR = 4 };
    template <int R>
    static void run(const packmat_field & f,
                    uint32_t,
                    const uint64_t * a,
                    size_t           lda,
                    const T *        b,
                    uint32_t         kc,
                    uint64_t *       d,
                    size_t           ldd,
                    uint32_t         nr,
                    bool             load,
                    const uint64_t *,
                    const uint64_t *)
    {
        kernel1h<R, NR>(f, a, lda, b, kc, d, ldd, nr, load);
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
    // xi[r] for rows r < R of a, from ar on
    static void row_sums(const packmat_field & f,
                         const uint64_t *      ar,
                         size_t                lda,
                         uint32_t              kc,
                         uint32_t              R,
                         uint64_t *            xi)
    {
        for (uint32_t r = 0; r < R; r++)
            xi[r] = pair_sum(f, ar + r * lda, 1, kc);
    }
    template <int R>
    static void run(const packmat_field & f,
                    uint32_t,
                    const uint64_t * a,
                    size_t           lda,
                    const T *        b,
                    uint32_t         kc,
                    uint64_t *       d,
                    size_t           ldd,
                    uint32_t         nr,
                    bool             load,
                    const uint64_t * xi,
                    const uint64_t * eta)
    {
        kernelw<R, NR>(f, a, lda, b, kc, d, ldd, nr, load, xi, eta);
    }
};

struct Panel3 : NoSums {
    typedef uint64_t T;
    enum { MR = 3, NR = 2 };
    template <int R>
    static void run(const packmat_field & f,
                    uint32_t              K,
                    const uint64_t *      a,
                    size_t                lda,
                    const T *             b,
                    uint32_t              kc,
                    uint64_t *            d,
                    size_t                ldd,
                    uint32_t              nr,
                    bool                  load,
                    const uint64_t *,
                    const uint64_t *)
    {
        kernel<Acc3, R, NR>(f, K, a, lda, b, NR, kc, d, ldd, nr, load);
    }
};

// Columns [jc, jc + nc) of rows [pc, pc + kc) of b into the panel p: NR
// columns at a time, each a kc x NR block, the last one zero padded
template <class T, int NR>
void pack(
    T * p, packmat_mat b, uint32_t pc, uint32_t kc, uint32_t jc, uint32_t nc)
{
    const uint32_t full = nc / NR * NR;
    for (uint32_t t = 0; t < kc; t++) {
        const uint64_t * br = b.w + (size_t)(pc + t) * b.ncols + jc;
        T *              pt = p + (size_t)t * NR;
        for (uint32_t j = 0; j < full; j += NR)
            for (int x = 0; x < NR; x++)
                pt[(size_t)j * kc + x] = (T)br[j + x];
        if (full < nc)
            for (int x = 0; x < NR; x++)
                pt[(size_t)full * kc + x] =
                    full + x < nc ? (T)br[full + x] : 0;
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

// Ticks: each entry of a micro-kernel counts 1 + kc, as in a dot product;
// a pair sum counts 1 per pair. The column pair sums follow the panel in
// the scratch.
template <class P>
int product_blocked(const packmat_field & f,
                    uint32_t              K,
                    packmat_mat           d,
                    packmat_mat           a,
                    packmat_mat           b,
                    void *                scratch,
                    Poll &                poll)
{
    typedef typename P::T T;
    const uint32_t        MR = P::MR, NR = P::NR;
    const uint32_t        m = a.nrows, k = a.ncols, n = b.ncols;
    T *                   panel = static_cast<T *>(scratch);
    uint64_t * const      eta =
        P::SUMS ? reinterpret_cast<uint64_t *>(panel + panel_cells<P>(k, n))
                     : 0;
    uint64_t xi[MR];
    // steps by the panel just done: jc + NC may pass 2^32
    for (uint32_t jc = 0, nc = 0; jc < n; jc += nc) {
        nc = n - jc < NC ? n - jc : NC;
        const uint32_t ncp = round_up(nc, NR);
        for (uint32_t pc = 0, kc = 0; pc < k; pc += kc) {
            kc = k - pc < KC ? k - pc : KC;
            pack<T, P::NR>(panel, b, pc, kc, jc, nc);
            P::col_sums(f, panel, kc, ncp, eta);
            if (poll.tick((uint64_t)kc * ncp + (P::SUMS ? kc / 2 * ncp : 0)))
                return PACKMAT_INTERRUPTED;
            const uint64_t tick = (uint64_t)MR * NR * (kc + 1);
            uint32_t       i = 0;
            for (; m - i >= MR; i += MR) {
                const uint64_t * ar = a.w + (size_t)i * k + pc;
                P::row_sums(f, ar, k, kc, MR, xi);
                if (P::SUMS && poll.tick((uint64_t)MR * (kc / 2)))
                    return PACKMAT_INTERRUPTED;
                for (uint32_t jr = 0; jr < nc; jr += NR) {
                    P::template run<P::MR>(
                        f, K, ar, k, panel + (size_t)jr * kc, kc,
                        d.w + (size_t)i * n + jc + jr, n,
                        nc - jr < NR ? nc - jr : NR, pc > 0, xi,
                        P::SUMS ? eta + jr : 0);
                    if (poll.tick(tick))
                        return PACKMAT_INTERRUPTED;
                }
            }
            for (; i < m; i++) {
                const uint64_t * ar = a.w + (size_t)i * k + pc;
                P::row_sums(f, ar, k, kc, 1, xi);
                for (uint32_t jr = 0; jr < nc; jr += NR) {
                    P::template run<1>(f, K, ar, k, panel + (size_t)jr * kc,
                                       kc, d.w + (size_t)i * n + jc + jr, n,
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
template <class A, int R, int NR>
bool direct_rows(const packmat_field & f,
                 uint32_t              K,
                 packmat_mat           d,
                 packmat_mat           a,
                 packmat_mat           b,
                 uint32_t              i,
                 uint32_t              pc,
                 uint32_t              kc,
                 Poll &                poll)
{
    const uint32_t   k = a.ncols, n = b.ncols;
    const uint64_t * ar = a.w + (size_t)i * k + pc;
    const uint64_t * bt = b.w + (size_t)pc * n;
    uint64_t *       dr = d.w + (size_t)i * n;
    uint32_t         j = 0;
    for (; n - j >= (uint32_t)NR; j += NR) {
        kernel<A, R, NR>(f, K, ar, k, bt + j, n, kc, dr + j, n, NR, pc > 0);
        if (poll.tick((uint64_t)R * NR * (kc + 1)))
            return true;
    }
    for (; j < n; j++) {
        kernel<A, R, 1>(f, K, ar, k, bt + j, n, kc, dr + j, n, 1, pc > 0);
        if (poll.tick((uint64_t)R * (kc + 1)))
            return true;
    }
    return false;
}

template <class A, int MR, int NR>
int product_direct(const packmat_field & f,
                   uint32_t              K,
                   packmat_mat           d,
                   packmat_mat           a,
                   packmat_mat           b,
                   Poll &                poll)
{
    const uint32_t m = a.nrows, k = a.ncols;
    for (uint32_t pc = 0, kc = 0; pc < k; pc += kc) {
        kc = k - pc < KC ? k - pc : KC;
        uint32_t       i = 0;
        for (; m - i >= (uint32_t)MR; i += MR)
            if (direct_rows<A, MR, NR>(f, K, d, a, b, i, pc, kc, poll))
                return PACKMAT_INTERRUPTED;
        for (; i < m; i++)
            if (direct_rows<A, 1, NR>(f, K, d, a, b, i, pc, kc, poll))
                return PACKMAT_INTERRUPTED;
    }
    return PACKMAT_OK;
}

}    // namespace

// Word arithmetic for ops.h: a word is one residue. A scalar multiplies by
// Shoup's method if n < 2^63, else through the preinverse.
struct M64 {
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
        if (!blocked(m, k, n))
            return 0;
        switch (panel_kind(*f, mul_plan(*f))) {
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

    static int product(packmat_mat  d,
                       packmat_mat  a,
                       packmat_mat  b,
                       void *       scratch,
                       packmat_poll poll,
                       void *       data)
    {
        Generic<M64>::zero(d);
        Poll p(poll, data);
        if (p.tick(num_words(d)))
            return PACKMAT_INTERRUPTED;
        const packmat_field f = *d.f;
        const MulPlan       plan = mul_plan(f);
        if (blocked(a.nrows, a.ncols, b.ncols)) {
            switch (panel_kind(f, plan)) {
            case PANEL1:
                return product_blocked<Panel1>(f, plan.K, d, a, b, scratch,
                                               p);
            case PANEL1H:
                return product_blocked<Panel1h>(f, plan.K, d, a, b, scratch,
                                                p);
            case PANELW:
                return product_blocked<PanelW>(f, plan.K, d, a, b, scratch,
                                               p);
            default:
                return product_blocked<Panel3>(f, plan.K, d, a, b, scratch,
                                               p);
            }
        }
        switch (plan.kind) {
        case ACC1:
            return product_direct<Acc1, 4, 4>(f, plan.K, d, a, b, p);
        case ACC1H:
            return product_direct<Acc1h, 2, 4>(f, plan.K, d, a, b, p);
        case ACC2:
            return product_direct<Acc2, 2, 4>(f, plan.K, d, a, b, p);
        default:
            return product_direct<Acc3, 3, 2>(f, plan.K, d, a, b, p);
        }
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

const Ops m64_ops = make_ops<M64>();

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
