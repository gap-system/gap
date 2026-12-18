/****************************************************************************
**
**  This file is part of GAP, a system for computational discrete algebra.
**
**  Copyright of GAP belongs to its developers, whose names are too numerous
**  to list here. Please refer to the COPYRIGHT file for details.
**
**  SPDX-License-Identifier: GPL-2.0-or-later
**
**  Products, v * M and elimination of the kinds M8 and M16 in SIMD lanes
**  (lanes.h): cells of type T, lane sums of type A, wider sums of type S.
**
**    lanes  M8 (T = uint8_t)        M16 (T = uint16_t)
**    16     A = 16, S = 32 bits     -
**    32     A = 32, S = 32 bits     A = 32, S = 64 bits
**    64     -                       A = 64, S = 64 bits
*/

#include "lanes.h"
#include "pk.h"

namespace packmat {

namespace {

inline uint32_t round_up(uint32_t x, uint32_t r)
{
    return (x + r - 1) / r * r;
}

// Cells of a narrow matrix by row and column, in the layout of packmat.h;
// rows of M8 with 3 columns do not start at multiples of a stride
template <class T>
struct View {
    static const uint32_t CPW = 64 / (8 * sizeof(T));

    uint64_t * w;
    size_t     ld, flip;
    uint32_t   r, nc;
    bool       irr;

    explicit View(packmat_mat m)
        : w(m.w), flip(lane_flip<T>()), r(layout_rpw(CPW, m.ncols)),
          nc(m.ncols)
    {
        ld = r > 1 ? nc : (size_t)layout_stride(CPW, nc) * CPW;
        irr = r > 1 && CPW % nc != 0;
    }

    // first element of row i
    size_t row(uint32_t i) const
    {
        return irr ? (size_t)(i / r) * CPW + (i % r) * nc : (size_t)i * ld;
    }

    T get(uint32_t i, uint32_t j) const
    {
        return lane_load<T>(w, (row(i) + j) ^ flip);
    }

    void set(uint32_t i, uint32_t j, T x) const
    {
        lane_store<T>(w, (row(i) + j) ^ flip, x);
    }
};

template <class T>
const uint32_t View<T>::CPW;

/****************************************************************************
**
**  Rows as linear combinations of rows: for r < MR, elements [e0, e1) of
**  dst[r] = (those of init[r], or 0) + sum over t < cnt of x[r][t] times
**  those of src[t], reduced; dst[r] holds element e at e - dbase. Elements
**  are taken in memory order, so rows must start at words (lanes.h); e1 -
**  e0 is a multiple of CPW, so of L.
**
**  If the lanes of A hold an initial residue plus cnt products (cnt <=
**  Kinit), the sums stay in vector registers and are reduced there; else
**  they are added into sums of S every K products and reduced from there.
*/

template <class A, class S>
struct Arith {
    Reducer<S> red;
    uint32_t   K, Kinit;
    A          n;
    uint64_t   mu;     // floor(2^bits / n), bits = 32 for A of 64 bits
    uint32_t   c32;    // 2^32 mod n, for A of 64 bits

    // K from lane_plan; one division
    Arith(const packmat_field & f, uint32_t k)
        : red(f), K(k), Kinit(0), n((A)f.n), mu(0), c32(0)
    {
        const uint64_t s = f.n - 1;
        if (sizeof(A) == 8) {
            // (2^48 - n) / (n - 1)^2 >= 2^16 for n <= 2^16
            Kinit = 1u << 16;
            mu = ((uint64_t)1 << 32) / f.n;
            c32 = (uint32_t)(((uint64_t)1 << 32) - mu * f.n);
            return;
        }
        // (top - s) / s^2 is K or K - 1
        const uint64_t top = sizeof(A) == 2 ? 0xffffu : 0xffffffffu;
        Kinit = (uint64_t)K * s * s + s <= top ? K : K - 1;
        mu = (top + 1) / f.n;
    }
};

// The arithmetic of Ln, a Lanes below
template <class Ln>
using ArithOf = Arith<typename Ln::A, typename Ln::S>;

// Sums that stay in the lanes
template <class T, class Ln, int MR, int NV, class X>
inline void rows_lanes(const ArithOf<Ln> & ar,
                       const X * const *   x,
                       const T * const *   src,
                       uint32_t            cnt,
                       T * const *         dst,
                       size_t              dbase,
                       const T * const *   init,
                       size_t              e)
{
    typedef typename Ln::A A;
    typedef typename Ln::P P;
    typedef Vec<A>         VA;
    typedef typename VA::V V;
    typedef MemCells<A, P> MC;
    enum { H = sizeof(A) / sizeof(P) };
    const int L = VA::L;
    V         c[MR][NV];
    for (int r = 0; r < MR; r++)
        for (int v = 0; v < NV; v += H) {
            if (init)
                MC::load(&c[r][v], init[r] + e + v * L);
            else
                for (int h = 0; h < H; h++)
                    VA::zero(c[r][v + h]);
        }
    const ListRows<T> rows = { src, e };
    accumulate<A, P, MR, NV>(c, x, rows, 0, cnt);
    // reduced and stored H vectors at a time: reduced all first, the sums
    // of 64-bit lanes spill on x86
    for (int r = 0; r < MR; r++)
        for (int v = 0; v < NV; v += H) {
            for (int h = 0; h < H; h++)
                LaneMod<A>::run(c[r][v + h], ar.n, ar.mu, ar.c32);
            MC::store(dst[r] + (e - dbase) + v * L, &c[r][v]);
        }
}

// Sums added into sums of S
template <class T, class Ln, int MR, int NV, class X>
inline void rows_sums(const ArithOf<Ln> & ar,
                      const X * const *   x,
                      const T * const *   src,
                      uint32_t            cnt,
                      T * const *         dst,
                      size_t              dbase,
                      const T * const *   init,
                      size_t              e)
{
    typedef typename Ln::A A;
    typedef typename Ln::S S;
    const int              CW = NV * Vec<A>::L;
    S                      out[MR * CW];
    for (int r = 0; r < MR; r++)
        for (int q = 0; q < CW; q++)
            out[r * CW + q] = init ? mem_load(init[r] + e + q) : 0;
    const ListRows<T> rows = { src, e };
    combine<A, typename Ln::P, S, MR, NV>(x, rows, cnt, ar.K, out);
    for (int r = 0; r < MR; r++)
        for (int q = 0; q < CW; q++)
            mem_store(dst[r] + (e - dbase) + q, (T)ar.red(out[r * CW + q]));
}

template <class T, class Ln, int MR, int NV, class X>
void rows_combine(const ArithOf<Ln> & ar,
                  const X * const *   x,
                  const T * const *   src,
                  uint32_t            cnt,
                  T * const *         dst,
                  size_t              dbase,
                  const T * const *   init,
                  size_t              e0,
                  size_t              e1)
{
    typedef typename Ln::A A;
    typedef typename Ln::P P;
    enum { H = sizeof(A) / sizeof(P) };
    const int  CW = NV * Vec<A>::L, L1 = Vec<P>::L;
    const bool fast = cnt <= ar.Kinit;
    size_t     e = e0;
    for (; e1 - e >= (size_t)CW; e += CW) {
        if (fast)
            rows_lanes<T, Ln, MR, NV>(ar, x, src, cnt, dst, dbase, init, e);
        else
            rows_sums<T, Ln, MR, NV>(ar, x, src, cnt, dst, dbase, init, e);
    }
    // the tail by single vectors of products, H vectors of lanes
    for (; e < e1; e += L1) {
        if (fast)
            rows_lanes<T, Ln, MR, H>(ar, x, src, cnt, dst, dbase, init, e);
        else
            rows_sums<T, Ln, MR, H>(ar, x, src, cnt, dst, dbase, init, e);
    }
}

// Elements per slice of a combination of cnt > 0 rows into mr rows, at
// least POLL_WORK word operations, a multiple of cpw
inline size_t slice_cells(uint32_t cpw, uint32_t cnt, uint32_t mr)
{
    const uint64_t c = (uint64_t)cnt * mr;
    return (size_t)((POLL_WORK + c - 1) / c) * cpw;
}

// Products of M8 cells fit in 16 bits, and of M16 cells in 32 bits. Formed
// in lanes that narrow and then widened (MulAdd), they cost an instruction
// more per vector where the target multiplies and adds widening (arm64's
// umlal, which clang forms), but save where it does not: x86 multiplies
// 32-bit lanes only from SSE4.1 on, and gcc multiplies 64-bit lanes as 64
// x 64 bits. M16 in 32-bit lanes keeps its products there: they reach
// 2^28. The portable build forms them narrow too, so that its tests cover
// MulAdd everywhere.
#if defined(PACKMAT_PORTABLE) || defined(PACKMAT_LANES_X86) ||               \
    defined(PACKMAT_GCC)
#define PACKMAT_NARROW_M8
#endif
#if defined(PACKMAT_PORTABLE) || defined(PACKMAT_GCC)
#define PACKMAT_NARROW_M16
#endif

// The lane types of a plan, and the shapes of their kernels: NV vectors
// of A per row of a combination, MR rows per kernel; panels of KC rows and
// NC columns, at most 256 KiB. Fitted on Apple M1 (clang) and on x86-64
// (Zen 4, SSE2, gcc 14 and clang 19). With x86's 16 vector registers,
// kernels of 2 x 4 vectors of sums are fastest, but with gcc 4 x 4 where
// it forms the products in the lanes of the sums.
template <class T, LaneBits BITS>
struct Lanes;

template <>
struct Lanes<uint8_t, LANES16> {
    typedef uint16_t A;
    typedef uint16_t P;    // products
    typedef uint8_t  Y;    // panel cells
    typedef uint32_t S;
#if defined(PACKMAT_LANES_X86) && !defined(PACKMAT_GCC)
    enum { NV = 4, MR = 2, KC = 1024, NC = 128 };
#else
    enum { NV = 4, MR = 4, KC = 1024, NC = 128 };
#endif
};

template <>
struct Lanes<uint8_t, LANES32> {
    typedef uint32_t A;
#ifdef PACKMAT_NARROW_M8
    typedef uint16_t P;
#else
    typedef uint32_t P;
#endif
    typedef uint16_t Y;
    typedef uint32_t S;
#ifdef PACKMAT_LANES_X86
    enum { NV = 4, MR = 2, KC = 1024, NC = 128 };
#else
    enum { NV = 4, MR = 4, KC = 512, NC = 128 };
#endif
};

template <>
struct Lanes<uint16_t, LANES32> {
    typedef uint32_t A;
    typedef uint32_t P;
    typedef uint16_t Y;
    typedef uint64_t S;
#if defined(PACKMAT_LANES_X86) && !defined(PACKMAT_GCC)
    enum { NV = 4, MR = 2, KC = 1024, NC = 128 };
#elif defined(PACKMAT_LANES_X86)
    enum { NV = 4, MR = 4, KC = 1024, NC = 128 };
#else
    enum { NV = 4, MR = 4, KC = 512, NC = 128 };
#endif
};

template <>
struct Lanes<uint16_t, LANES64> {
    typedef uint64_t A;
#ifdef PACKMAT_NARROW_M16
    typedef uint32_t P;
#else
    typedef uint64_t P;
#endif
    typedef uint32_t Y;
    typedef uint64_t S;
#ifdef PACKMAT_LANES_X86
    enum { NV = 4, MR = 2, KC = 512, NC = 128 };
#else
    enum { NV = 4, MR = 4, KC = 256, NC = 128 };
#endif
};

/****************************************************************************
**
**  Blocked products. For each NC columns of b and each KC rows, the panel
**  holds b[pc.., jc..] as cells of Y, NR columns at a time, each a kc x NR
**  block, the last one zero padded. The cells of MR rows of a are copied
**  as Y, then accumulate() forms MR x NR entries of d in lanes of A. d
**  holds the residues between panels, so that it is valid at each poll.
**
**  Ticks: kc * ncp / CPW + 1 per panel; R * NR / CPW * (kc + 1) per R x NR
**  entries of d, words of d times the products per entry, as in modn.cc.
*/

template <class T, LaneBits BITS>
struct Panels {
    typedef Lanes<T, BITS> Ln;
    typedef typename Ln::A A;
    typedef typename Ln::P P;
    typedef typename Ln::Y Y;
    typedef typename Ln::S S;
    enum { H = sizeof(A) / sizeof(P) };
    static const uint32_t  CPW = 64 / (8 * sizeof(T));
    static const int       NR = Ln::NV * Vec<A>::L;
    static const uint32_t  KC = Ln::KC, NC = Ln::NC;

    static size_t bytes(uint32_t k, uint32_t n)
    {
        return (size_t)(k < KC ? k : KC) * round_up(n < NC ? n : NC, NR) *
               sizeof(Y);
    }

    // b[pc.., jc..] into the panel, NR columns at a time; with `slots`,
    // columns by memory order
    static void pack(Y *             panel,
                     const View<T> & b,
                     bool            slots,
                     uint32_t        pc,
                     uint32_t        kc,
                     uint32_t        jc,
                     uint32_t        nc)
    {
        const size_t flip = slots ? 0 : b.flip;
        const T *    w = reinterpret_cast<const T *>(b.w);
        for (uint32_t j0 = 0; j0 < nc; j0 += NR) {
            Y * pq = panel + (size_t)j0 * kc;
            for (uint32_t t = 0; t < kc; t++) {
                Y *          pt = pq + (size_t)t * NR;
                const size_t row = b.row(pc + t) + jc + j0;
                if (slots && nc - j0 >= (uint32_t)NR) {
                    for (int e = 0; e < NR; e++)
                        pt[e] = mem_load(w + row + e);
                    continue;
                }
                for (uint32_t e = 0; e < (uint32_t)NR; e++)
                    pt[e] = j0 + e < nc
                                ? (Y)lane_load<T>(b.w, (row + e) ^ flip)
                                : 0;
            }
        }
    }

    // Cells [pc, pc + kc) of row i of a into x
    static void
    copy_a(Y * x, const View<T> & a, uint32_t i, uint32_t pc, uint32_t kc)
    {
        const size_t row = a.row(i) + pc;
        if (a.flip == 0) {
            const T * w = reinterpret_cast<const T *>(a.w) + row;
            for (uint32_t t = 0; t < kc; t++)
                x[t] = mem_load(w + t);
            return;
        }
        for (uint32_t t = 0; t < kc; t++)
            x[t] = lane_load<T>(a.w, (row + t) ^ a.flip);
    }

    // Rows [i, i + R) of d, columns [jc, jc + nc), from the panel. With
    // `slots`, columns by memory order and nc a multiple of CPW; then, if
    // the lanes hold kc products on a residue, the entries are reduced in
    // vector registers.
    template <int R>
    static bool rows(const Arith<A, S> & ar,
                     const View<T> &     a,
                     const View<T> &     d,
                     bool                slots,
                     const Y *           panel,
                     Y *                 abuf,
                     uint32_t            i,
                     uint32_t            pc,
                     uint32_t            kc,
                     uint32_t            jc,
                     uint32_t            nc,
                     Poll &              p)
    {
        const Y * x[R];
        T *       dr[R];
        for (int r = 0; r < R; r++) {
            Y * xr = abuf + (size_t)r * kc;
            copy_a(xr, a, i + r, pc, kc);
            x[r] = xr;
            dr[r] = reinterpret_cast<T *>(d.w) + d.row(i + r) + jc;
        }
        return combine_rows<R>(ar, x, dr, d, slots, panel, i, pc, kc, jc, nc,
                               p);
    }

    // The body of rows: the cells [pc, pc + kc) of row i + r of a in x[r],
    // columns [jc, jc + nc) of that row of d at dr[r] if `slots`, else
    // through dv
    template <int R, class DV>
    static bool combine_rows(const Arith<A, S> & ar,
                             const Y * const *   x,
                             T * const *         dr,
                             const DV &          dv,
                             bool                slots,
                             const Y *           panel,
                             uint32_t            i,
                             uint32_t            pc,
                             uint32_t            kc,
                             uint32_t            jc,
                             uint32_t            nc,
                             Poll &              p)
    {
        typedef Vec<A>         VA;
        typedef typename VA::V V;
        const int              L = VA::L, NV = Ln::NV;
        const uint64_t tick = (uint64_t)R * (NR / CPW) * (kc + 1);
        const bool     fast = slots && kc <= ar.Kinit;
        S              out[R * NR];
        for (uint32_t jr = 0; jr < nc; jr += NR) {
            const uint32_t       nr = nc - jr < (uint32_t)NR ? nc - jr : NR;
            const StridedRows<Y> rows = { panel + (size_t)jr * kc, NR };
            if (fast) {
                // nr is a multiple of CPW, so nv of H
                typedef MemCells<A, P> MC;
                const int              nv = (int)nr / L;
                V                      c[R][NV];
                for (int r = 0; r < R; r++)
                    for (int v = 0; v < NV; v += H) {
                        if (pc > 0 && v < nv)
                            MC::load(&c[r][v], dr[r] + jr + v * L);
                        else
                            for (int h = 0; h < H; h++)
                                VA::zero(c[r][v + h]);
                    }
                accumulate<A, P, R, NV>(c, x, rows, 0, kc);
                for (int r = 0; r < R; r++)
                    for (int v = 0; v < nv; v += H) {
                        for (int h = 0; h < H; h++)
                            LaneMod<A>::run(c[r][v + h], ar.n, ar.mu, ar.c32);
                        MC::store(dr[r] + jr + v * L, &c[r][v]);
                    }
            }
            else {
                for (int r = 0; r < R; r++)
                    for (int e = 0; e < NR; e++)
                        out[r * NR + e] = pc == 0 || (uint32_t)e >= nr ? 0
                                          : slots
                                              ? mem_load(dr[r] + jr + e)
                                              : dv.get(i + r, jc + jr + e);
                combine<A, P, S, R, Ln::NV>(x, rows, kc, ar.K, out);
                for (int r = 0; r < R; r++)
                    for (uint32_t e = 0; e < nr; e++) {
                        const T y = (T)ar.red(out[r * NR + e]);
                        if (slots)
                            mem_store(dr[r] + jr + e, y);
                        else
                            dv.set(i + r, jc + jr + e, y);
                    }
            }
            if (p.tick(tick))
                return true;
        }
        return false;
    }

    // Columns by memory order if the rows of b and d start at words: the
    // product permutes its columns as b does, and slot j of a row holds the
    // same column in b and d
    static int run(const packmat_field & f,
                   uint32_t              K,
                   packmat_mat           d,
                   packmat_mat           a,
                   packmat_mat           b,
                   void *                scratch,
                   Poll &                p)
    {
        const uint32_t m = a.nrows, k = a.ncols;
        const View<T>  va(a), vb(b), vd(d);
        const bool        slots = layout_rpw(CPW, b.ncols) == 1;
        const uint64_t    n = lane_panel_cols(CPW, b.ncols);
        const Arith<A, S> ar(f, K);
        Y * const         panel = static_cast<Y *>(scratch);
        Y                 abuf[Ln::MR * KC];
        for (uint64_t j = 0; j < n; j += NC) {
            const uint32_t jc = (uint32_t)j;    // j < n <= 2^32
            const uint32_t nc = n - j < NC ? (uint32_t)(n - j) : NC;
            for (uint32_t pc = 0, kc = 0; pc < k; pc += kc) {
                kc = k - pc < KC ? k - pc : KC;
                pack(panel, vb, slots, pc, kc, jc, nc);
                if (p.tick((uint64_t)kc * round_up(nc, NR) / CPW + 1))
                    return PACKMAT_INTERRUPTED;
                uint32_t i = 0;
                for (; m - i >= (uint32_t)Ln::MR; i += Ln::MR)
                    if (rows<Ln::MR>(ar, va, vd, slots, panel, abuf, i, pc,
                                     kc, jc, nc, p))
                        return PACKMAT_INTERRUPTED;
                for (; i < m; i++)
                    if (rows<1>(ar, va, vd, slots, panel, abuf, i, pc, kc, jc,
                                nc, p))
                        return PACKMAT_INTERRUPTED;
            }
        }
        return PACKMAT_OK;
    }
};

/****************************************************************************
**
**  PK products by M8's panels: the cells of b's panel and of a's rows come
**  from PK words, and the entries of d for R rows of a stay in M8 words in
**  a buffer while a panel lasts. The panel columns are b's columns padded
**  to whole PK words, by memory order as with M8's slots, so that buffer
**  and panel agree on any byte order. A panel ticks its PK words, kc times
**  its padded columns / 16 + 1; the R x NR blocks tick as M8's.
*/

struct PkPanels {
    typedef Panels<uint8_t, LANES16> Pn;
    typedef Pn::Ln                   Ln;
    typedef Pn::A                    A;
    typedef Pn::S                    S;
    typedef Pn::Y                    Y;
    static const uint32_t            CPW = Pk::CPW;
    static const int                 NR = Pn::NR;
    static const uint32_t            KC = Pn::KC, NC = Pn::NC;
    static_assert(NR % CPW == 0 && KC % CPW == 0 && NC % CPW == 0,
                  "PK panels need whole PK words");

    // d's entries are never read or written through a view
    struct NoView {
        uint8_t get(uint32_t, uint32_t) const
        {
            PACKMAT_ASSERT(0);
            return 0;
        }
        void set(uint32_t, uint32_t, uint8_t) const
        {
            PACKMAT_ASSERT(0);
        }
    };

    static uint64_t cols(uint32_t ncols)
    {
        return (uint64_t)pk_words(CPW, ncols) * CPW;
    }

    static size_t bytes(uint32_t k, uint32_t n)
    {
        const uint64_t c = cols(n);
        return Pn::bytes(k, c < NC ? (uint32_t)c : NC);
    }

    // Cells [j, j + 16) of row i of m, as a PK word; j is a multiple of 16
    static uint64_t word(packmat_mat m, uint32_t i, uint64_t j)
    {
        if (layout_rpw(CPW, m.ncols) > 1)
            return j == 0 ? Pk::shared_row(m, i) : 0;
        const size_t s = layout_stride(CPW, m.ncols);
        return j / CPW < s ? m.w[(size_t)i * s + j / CPW] : 0;
    }

    // b[pc.., jc..] into the panel, NR columns at a time, as Panels::pack;
    // the columns past nc are past b's rows
    static void pack(Y *         panel,
                     packmat_mat b,
                     uint32_t    pc,
                     uint32_t    kc,
                     uint64_t    jc,
                     uint32_t    nc)
    {
        for (uint32_t j0 = 0; j0 < nc; j0 += NR) {
            Y * pq = panel + (size_t)j0 * kc;
            for (uint32_t t = 0; t < kc; t++) {
                uint64_t m8[NR / 8];
                for (uint32_t h = 0; h < NR / CPW; h++) {
                    const uint64_t w = word(b, pc + t, jc + j0 + h * CPW);
                    m8[2 * h] = Pk::to_bytes(w);
                    m8[2 * h + 1] = Pk::to_bytes(w >> 32);
                }
                Y * pt = pq + (size_t)t * NR;
                for (int e = 0; e < NR; e++)
                    pt[e] = lane_load<uint8_t>(m8, e);
            }
        }
    }

    // Cells [pc, pc + kc) of row i of a into x, in cell order
    static void
    copy_a(Y * x, packmat_mat a, uint32_t i, uint32_t pc, uint32_t kc)
    {
        const bool le = little_endian();
        for (uint32_t t = 0; t < kc; t += CPW) {
            const uint64_t w = word(a, i, pc + t);
            const uint64_t y[2] = { Pk::to_bytes(w), Pk::to_bytes(w >> 32) };
            if (le && kc - t >= CPW) {
                memcpy(x + t, y, CPW);
                continue;
            }
            for (uint32_t e = 0; e < CPW && t + e < kc; e++)
                x[t + e] = (Y)(y[e / 8] >> (8 * (e % 8)));
        }
    }

    // Columns [jc, jc + nc) of row i of d to M8 words and back
    static void load_d(
        uint64_t * buf, packmat_mat d, uint32_t i, uint64_t jc, uint32_t nc)
    {
        for (uint32_t h = 0; h < nc / CPW; h++) {
            const uint64_t w = word(d, i, jc + h * CPW);
            buf[2 * h] = Pk::to_bytes(w);
            buf[2 * h + 1] = Pk::to_bytes(w >> 32);
        }
    }

    // The padding columns of the panel are zero, so are those of buf; nc /
    // 16 words of the row are from jc on
    static void store_d(packmat_mat      d,
                        uint32_t         i,
                        uint64_t         jc,
                        uint32_t         nc,
                        const uint64_t * buf)
    {
        const uint32_t r = layout_rpw(CPW, d.ncols);
        if (r > 1) {
            const unsigned sh = i % r * d.ncols * Pk::B;
            const uint64_t mask = (((uint64_t)1 << (d.ncols * Pk::B)) - 1)
                                  << sh;
            uint64_t & w = d.w[i / r];
            w = (w & ~mask) | Pk::from_bytes(buf[0]) << sh;
            return;
        }
        const size_t s = layout_stride(CPW, d.ncols);
        uint64_t *   row = d.w + (size_t)i * s + jc / CPW;
        for (uint32_t h = 0; h < nc / CPW; h++)
            row[h] = Pk::from_bytes(buf[2 * h]) |
                     Pk::from_bytes(buf[2 * h + 1]) << 32;
    }

    template <int R>
    static bool rows(const Arith<A, S> & ar,
                     packmat_mat         a,
                     packmat_mat         d,
                     const Y *           panel,
                     Y *                 abuf,
                     uint64_t (*dbuf)[NC / 8],
                     uint32_t i,
                     uint32_t pc,
                     uint32_t kc,
                     uint64_t jc,
                     uint32_t nc,
                     Poll &   p)
    {
        const Y * x[R];
        uint8_t * dr[R];
        for (int r = 0; r < R; r++) {
            Y * xr = abuf + (size_t)r * kc;
            copy_a(xr, a, i + r, pc, kc);
            x[r] = xr;
            if (pc > 0)
                load_d(dbuf[r], d, i + r, jc, nc);
            dr[r] = reinterpret_cast<uint8_t *>(dbuf[r]);
        }
        if (Pn::combine_rows<R>(ar, x, dr, NoView(), true, panel, i, pc, kc,
                                (uint32_t)jc, nc, p))
            return true;
        for (int r = 0; r < R; r++)
            store_d(d, i + r, jc, nc, dbuf[r]);
        return false;
    }

    static int run(const packmat_field & f8,
                   uint32_t              K,
                   packmat_mat           d,
                   packmat_mat           a,
                   packmat_mat           b,
                   void *                scratch,
                   Poll &                p)
    {
        const uint32_t    m = a.nrows, k = a.ncols;
        const uint64_t    n = cols(b.ncols);
        const Arith<A, S> ar(f8, K);
        Y * const         panel = static_cast<Y *>(scratch);
        Y                 abuf[Ln::MR * KC];
        uint64_t          dbuf[Ln::MR][NC / 8];
        for (uint64_t jc = 0; jc < n; jc += NC) {
            const uint32_t nc = n - jc < NC ? (uint32_t)(n - jc) : NC;
            for (uint32_t pc = 0, kc = 0; pc < k; pc += kc) {
                kc = k - pc < KC ? k - pc : KC;
                pack(panel, b, pc, kc, jc, nc);
                if (p.tick((uint64_t)kc * round_up(nc, NR) / CPW + 1))
                    return PACKMAT_INTERRUPTED;
                uint32_t i = 0;
                for (; m - i >= (uint32_t)Ln::MR; i += Ln::MR)
                    if (rows<Ln::MR>(ar, a, d, panel, abuf, dbuf, i, pc, kc,
                                     jc, nc, p))
                        return PACKMAT_INTERRUPTED;
                for (; i < m; i++)
                    if (rows<1>(ar, a, d, panel, abuf, dbuf, i, pc, kc, jc,
                                nc, p))
                        return PACKMAT_INTERRUPTED;
            }
        }
        return PACKMAT_OK;
    }
};

const uint32_t PkPanels::CPW;
const uint32_t PkPanels::KC;
const uint32_t PkPanels::NC;

/****************************************************************************
**
**  v * M, for rows of M that start at words: the rows times the entries of
**  v, VM_ROWS rows at a time, zero entries skipped, NV vectors of lanes
**  per pass; d holds the residues in between. Ticks: rows read / cpw + 1
**  per pass, and the words of d times the nonzero entries of v, by slices
**  of at least POLL_WORK.
*/

const uint32_t VM_ROWS = 1024;

template <class T, LaneBits BITS>
int vec_mul(const packmat_field & f,
            uint32_t              K,
            packmat_mat           d,
            packmat_mat           v,
            packmat_mat           m,
            Poll &                p)
{
    typedef Lanes<T, BITS> Ln;
    typedef typename Ln::A A;
    typedef typename Ln::Y Y;
    typedef typename Ln::S S;
    const uint32_t         CPW = 64 / (8 * sizeof(T));
    const uint32_t         k = m.nrows;
    const size_t           cells = (size_t)layout_stride(CPW, m.ncols) * CPW;
    const T * const        base = reinterpret_cast<const T *>(m.w);
    T * const              dst = reinterpret_cast<T *>(d.w);
    const View<T>          vv(v);
    const Arith<A, S>      ar(f, K);
    Y                      xs[VM_ROWS];
    const T *              rows[VM_ROWS];
    const Y * const        x[1] = { xs };
    T * const              dr[1] = { dst };
    const T * const        ir[1] = { dst };
    for (uint64_t t0 = 0; t0 < k; t0 += VM_ROWS) {
        const uint64_t t1 = k - t0 < VM_ROWS ? k : t0 + VM_ROWS;
        uint32_t       cnt = 0;
        for (uint64_t t = t0; t < t1; t++) {
            const T c = vv.get(0, (uint32_t)t);
            if (c == 0)
                continue;
            xs[cnt] = c;
            rows[cnt++] = base + (size_t)t * cells;
        }
        if (p.tick((t1 - t0) / CPW + 1))
            return PACKMAT_INTERRUPTED;
        if (cnt == 0)
            continue;
        const size_t sl = slice_cells(CPW, cnt, 1);
        for (size_t e = 0; e < cells; e += sl) {
            const size_t e2 = cells - e < sl ? cells : e + sl;
            rows_combine<T, Ln, 1, Ln::NV>(ar, x, rows, cnt, dr, 0,
                                           t0 > 0 ? ir : 0, e, e2);
            if (p.tick((uint64_t)cnt * ((e2 - e) / CPW)))
                return PACKMAT_INTERRUPTED;
        }
    }
    return PACKMAT_OK;
}

/****************************************************************************
**
**  Thin products, not blocked. With fewer than BLOCKED_DIM columns of
**  b, each column is copied into a buffer, THIN_CELLS cells at a time, and
**  multiplied with each row of a as in M * v (32-bit sums for M8, which
**  compilers form by dot-product instructions); d holds the residues
**  between chunks. Ticks: the words of a row of the chunk + 1, per row.
**  Other products that are not blocked take each row of a as v * M.
*/

const uint32_t THIN_CELLS = 4096;

template <class T>
int thin_columns(const packmat_field & f,
                 packmat_mat           d,
                 packmat_mat           a,
                 packmat_mat           b,
                 Poll &                p)
{
    const uint32_t CPW = 64 / (8 * sizeof(T));
    const View<T>  va(a), vb(b), vd(d);
    T              buf[THIN_CELLS];
    for (uint32_t j = 0; j < b.ncols; j++)
        for (uint32_t t0 = 0, kc = 0; t0 < a.ncols; t0 += kc) {
            kc = a.ncols - t0 < THIN_CELLS ? a.ncols - t0 : THIN_CELLS;
            for (uint32_t t = 0; t < kc; t++)
                buf[t] = vb.get(t0 + t, j);
            for (uint32_t i = 0; i < a.nrows; i++) {
                const size_t r = va.row(i) + t0;
                uint64_t     s = t0 > 0 ? vd.get(i, j) : 0;
                if (sizeof(T) == 1) {
                    // at most THIN_CELLS products below 2^16
                    uint32_t s32 = 0;
                    for (uint32_t t = 0; t < kc; t++)
                        s32 +=
                            (uint32_t)lane_load<T>(a.w, (r + t) ^ va.flip) *
                            buf[t];
                    s += s32;
                }
                else {
                    for (uint32_t t = 0; t < kc; t++)
                        s += (uint64_t)lane_load<T>(a.w, (r + t) ^ va.flip) *
                             buf[t];
                }
                vd.set(i, j, (T)mod_reduce(f, s));
                if (p.tick(kc / CPW + 1))
                    return PACKMAT_INTERRUPTED;
            }
        }
    return PACKMAT_OK;
}

/****************************************************************************
**
**  Elimination by blocks of pivots, with the outputs of echelon.cc's
**  generic code: the same pivots, row swaps and rows, word for word.
**
**  A block starts at column c0 with rank r so far. Its window is columns
**  [c0, c0 + W). The search finds the pivot of column c0 + j as the
**  generic code does, without changing rows other than by swaps: a row's
**  entry there, reduced by the block's pivots so far, is its raw entry
**  minus its raw entries at the earlier pivot columns times the column of
**  Q, the windows of the pivot rows reduced among themselves (identity at
**  the pivot columns). G holds Q in terms of the raw pivot rows, so that
**  G = A^-1 for the b x b block A of the raw pivot rows at the pivot
**  columns, and U the windows of the generic code's pivot rows, R = U Q.
**  The block ends at a column without pivot (skipped), after W pivots, or
**  at the last row.
**
**  Then the pivot rows become G P = Q (in place, by chunks of columns),
**  and every other row that the generic code would clear, row i with raw
**  entries z at the pivot columns, becomes row i - z Q, a combination
**  of b rows in lanes reduced once. Without PACKMAT_ECHELON_REDUCED the
**  pivot rows then become U Q = R, as the generic code leaves them.
**
**  Polls: a search ticks 1 + j / CPW per row it reads; a transform b^2
**  times the words of each chunk of 64 elements; a combination its rows
**  times its nonzero coefficients times the words, by slices of about
**  POLL_WORK, or 1 + b / CPW per row without one. A stop lands between
**  whole row operations: after a search step, or after a row of the bulk;
**  transforms of the pivot rows complete first. With ECHELON_STOP_ANYWHERE
**  the routine stops at once.
*/

const uint32_t KB_MAX = 64;

}    // namespace

uint32_t lane_block_override = 0;

namespace {

inline uint32_t isqrt(uint32_t x)
{
    uint32_t r = 0;
    for (uint32_t bit = 1u << 15; bit; bit >>= 1)
        if ((uint64_t)(r | bit) * (r | bit) <= x)
            r |= bit;
    return r;
}

// Pivots per block, about c sqrt(d), d the smaller dimension of the
// matrix, c per lane width, larger for the inverse, whose blocks update all
// rows. A block costs about block^3 for its window and block^2 d for its
// transform, and passes once over all rows. c fitted on the Mac (M1 Max,
// clang), which also suits clang on x86-64 (Zen 4); gcc there combines
// rows slower and wants wider blocks.
inline uint32_t block_width(uint32_t d, LaneBits bits, bool inverse)
{
    if (lane_block_override)
        return lane_block_override < KB_MAX ? lane_block_override : KB_MAX;
#if defined(PACKMAT_LANES_X86) && defined(PACKMAT_GCC)
    static const uint32_t QUARTERS[2][3] = { { 7, 7, 7 }, { 9, 12, 12 } };
#else
    static const uint32_t QUARTERS[2][3] = { { 5, 6, 8 }, { 7, 9, 12 } };
#endif
    const uint32_t kb = (QUARTERS[inverse][bits] * isqrt(d) + 8) / 16 * 4;
    return kb < 8 ? 8 : kb > KB_MAX ? KB_MAX : kb;
}

template <class T, LaneBits BITS>
struct Elim {
    typedef Lanes<T, BITS> Ln;
    typedef typename Ln::A A;
    typedef typename Ln::Y Y;    // coefficients, which compilers broadcast
    typedef typename Ln::S S;
    static const uint32_t  CPW = 64 / (8 * sizeof(T));

    const packmat_field f;
    const Arith<A, S>   ar;
    packmat_mat         m;
    packmat_mat *       t;
    const uint32_t      nr, nc, tc;
    const size_t        ldm, ldt, flip;
    const uint32_t      n32, mu, c32;    // n, floor(2^32 / n), 2^32 mod n
    Poll                p;
    bool                anywhere, stop;
    size_t              mstart;    // first element of m's rows to change

    // the window: Q and U as rows of W cells, G as rows of b cells
    uint32_t c0, W, b, kb;
    T        Q[KB_MAX][KB_MAX], U[KB_MAX][KB_MAX], G[KB_MAX][KB_MAX];

    Elim(packmat_mat mm, packmat_mat * tt, packmat_poll poll, void * data)
        : f(*mm.f), ar(f, lane_plan<T>(f).K), m(mm), t(tt), nr(mm.nrows),
          nc(mm.ncols), tc(tt ? tt->ncols : 0),
          ldm((size_t)layout_stride(CPW, nc) * CPW),
          ldt((size_t)layout_stride(CPW, tc) * CPW), flip(lane_flip<T>()),
          n32((uint32_t)f.n), mu(reduce32_mu(f.n)),
          c32((uint32_t)((((uint64_t)1 << 32) - f.n) % f.n)), p(poll, data),
          anywhere(false), stop(false), mstart(0), c0(0), W(0), b(0), kb(0)
    {
    }

    T cell(uint32_t i, uint32_t j) const
    {
        return lane_load<T>(m.w, ((size_t)i * ldm + j) ^ flip);
    }

    void set_cell(uint32_t i, uint32_t j, T x)
    {
        lane_store<T>(m.w, ((size_t)i * ldm + j) ^ flip, x);
    }

    T * mrow(uint32_t i) const
    {
        return reinterpret_cast<T *>(m.w) + (size_t)i * ldm;
    }

    T * trow(uint32_t i) const
    {
        return reinterpret_cast<T *>(t->w) + (size_t)i * ldt;
    }

    // x mod n for x < 2^32, and for any x
    uint32_t r32(uint64_t x) const
    {
        return reduce32((uint32_t)x, n32, mu);
    }
    uint32_t r64(uint64_t x) const
    {
        return r32(r32(x & 0xffffffffu) + (uint64_t)r32(x >> 32) * c32);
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
    uint32_t reduced_entry(uint32_t i) const
    {
        uint64_t acc = cell(i, c0 + b);
        for (uint32_t x = 0; x < b; x++) {
            const uint64_t z = cell(i, c0 + x);
            acc += z * (n32 - Q[x][b]);
        }
        return r64(acc);
    }

    // Row r + b, with entry v at column c0 + b reduced, becomes pivot b
    void add_pivot(uint32_t r, uint32_t v)
    {
        const uint32_t j = b;
        uint32_t       raw[KB_MAX], q[KB_MAX], g[KB_MAX];
        uint64_t       acc[KB_MAX];
        uint64_t       inv = 0;
        const int      unit = mod_inv(f, v, &inv);
        PACKMAT_ASSERT(unit == PACKMAT_OK);
        (void)unit;
        for (uint32_t x = 0; x < W; x++)
            raw[x] = cell(r + j, c0 + x);

        // q = (raw - raw[0..j) Q) / v from column j on, g = (e_j - raw[0..j)
        // G) / v
        for (uint32_t x = 0; x < W; x++)
            acc[x] = x < j ? 0 : raw[x];
        for (uint32_t y = 0; y < j; y++) {
            const uint64_t s = raw[y];
            if (s == 0)
                continue;
            for (uint32_t x = j; x < W; x++)
                acc[x] += s * (n32 - Q[y][x]);
            for (uint32_t x = 0; x < j; x++)
                acc[x] += s * (n32 - G[y][x]);
        }
        for (uint32_t x = 0; x < W; x++) {
            const uint32_t y = r32((uint64_t)r64(acc[x]) * inv);
            q[x] = x < j ? 0 : y;
            g[x] = y;
        }
        g[j] = (uint32_t)inv;

        // the earlier rows of Q and G lose their entries at column j
        for (uint32_t y = 0; y < j; y++) {
            const uint64_t s = n32 - Q[y][j];
            G[y][j] = 0;
            if (s == n32)
                continue;
            for (uint32_t x = j; x < W; x++)
                Q[y][x] = (T)r32(Q[y][x] + s * q[x]);
            for (uint32_t x = 0; x <= j; x++)
                G[y][x] = (T)r32(G[y][x] + s * g[x]);
        }
        for (uint32_t x = 0; x < W; x++)
            Q[j][x] = U[j][x] = (T)q[x];
        for (uint32_t x = 0; x <= j; x++)
            G[j][x] = (T)g[x];
        b++;
    }

    // Pivot rows r.. r + b - 1 = X times themselves, in m from mstart on
    // and in all of t; X is G or U. False if the caller must stop at once.
    bool transform(uint32_t r, const T (*X)[KB_MAX])
    {
        Y         coef[KB_MAX][KB_MAX];
        const Y * x[KB_MAX];
        T *       src[KB_MAX];
        T *       tsrc[KB_MAX];
        for (uint32_t j = 0; j < b; j++) {
            for (uint32_t y = 0; y < b; y++)
                coef[j][y] = X[j][y];
            x[j] = coef[j];
            src[j] = mrow(r + j);
            tsrc[j] = t ? trow(r + j) : 0;
        }
        return transform_rows(x, src, mstart, ldm) ||
               (t && transform_rows(x, tsrc, 0, ldt));
    }

    // rows[j] = sum over y of x[j][y] rows[y], for elements [e0, e1), by
    // chunks through a buffer, each ticking b^2 times its words
    bool transform_rows(const Y * const * x,
                        T * const *       rows,
                        size_t            e0,
                        size_t            e1)
    {
        // rows of whole words, so that narrow_mem may treat them as such
        const size_t CHUNK = 64;
        alignas(8) T buf[KB_MAX][CHUNK];
        T *          dst[KB_MAX];
        for (uint32_t j = 0; j < b; j++)
            dst[j] = buf[j];
        for (size_t e = e0; e < e1; e += CHUNK) {
            const size_t e2 = e1 - e < CHUNK ? e1 : e + CHUNK;
            uint32_t     j = 0;
            for (; j + 2 <= b; j += 2)
                rows_combine<T, Ln, 2, Ln::NV>(ar, x + j, rows, b, dst + j, e,
                                               0, e, e2);
            for (; j < b; j++)
                rows_combine<T, Ln, 1, Ln::NV>(ar, x + j, rows, b, dst + j, e,
                                               0, e, e2);
            for (uint32_t y = 0; y < b; y++)
                memcpy(rows[y] + e, buf[y], (e2 - e) * sizeof(T));
            if (tick((uint64_t)b * b * ((e2 - e) / CPW)))
                return true;
        }
        return false;
    }

    // The rows dst += x times src for elements [e0, e1), by slices of
    // at least POLL_WORK word operations; true if the caller must stop at
    // once
    template <int MR>
    bool sliced(const Y * const * x,
                const T * const * src,
                uint32_t          cnt,
                T * const *       dst,
                size_t            e0,
                size_t            e1)
    {
        const size_t sl = slice_cells(CPW, cnt, MR);
        for (size_t e = e0; e < e1; e += sl) {
            const size_t e2 = e1 - e < sl ? e1 : e + sl;
            rows_combine<T, Ln, MR, Ln::NV>(ar, x, src, cnt, dst, 0, dst, e,
                                            e2);
            if (tick((uint64_t)MR * cnt * ((e2 - e) / CPW)))
                return true;
        }
        return false;
    }

    // Row i -= z Q, z its raw entries at the pivot columns, in m from
    // mstart on and in all of t; with `zero`, the entries at the pivot
    // columns are zeroed first (inverse). Pivot rows from r on.
    bool combine_row(uint32_t i, uint32_t r, bool zero)
    {
        Y         xs[KB_MAX];
        const T * src[KB_MAX];
        const T * tsrc[KB_MAX];
        uint32_t  cnt = 0;
        for (uint32_t j = 0; j < b; j++) {
            const T z = cell(i, c0 + j);
            if (z == 0)
                continue;
            if (zero)
                set_cell(i, c0 + j, 0);
            xs[cnt] = (Y)(f.n - z);
            src[cnt] = mrow(r + j);
            tsrc[cnt++] = t ? trow(r + j) : 0;
        }
        if (cnt == 0) {
            tick(1 + b / CPW);
            return stop;
        }
        const Y * const x[1] = { xs };
        T * const       dm[1] = { mrow(i) };
        if (sliced<1>(x, src, cnt, dm, mstart, ldm))
            return true;
        if (t) {
            T * const dt[1] = { trow(i) };
            if (sliced<1>(x, tsrc, cnt, dt, 0, ldt))
                return true;
        }
        return stop;
    }

    // Rows i and i2 as combine_row, in one pass over the pivot rows
    bool combine_rows(uint32_t i, uint32_t i2, uint32_t r, bool zero)
    {
        Y         xs[2][KB_MAX];
        const T * src[KB_MAX];
        const T * tsrc[KB_MAX];
        uint32_t  cnt = 0;
        for (uint32_t j = 0; j < b; j++) {
            const T z = cell(i, c0 + j), z2 = cell(i2, c0 + j);
            if (z == 0 && z2 == 0)
                continue;
            if (zero) {
                set_cell(i, c0 + j, 0);
                set_cell(i2, c0 + j, 0);
            }
            xs[0][cnt] = (Y)(z ? f.n - z : 0);
            xs[1][cnt] = (Y)(z2 ? f.n - z2 : 0);
            src[cnt] = mrow(r + j);
            tsrc[cnt++] = t ? trow(r + j) : 0;
        }
        if (cnt == 0) {
            tick(2 * (1 + b / CPW));
            return stop;
        }
        const Y * const x[2] = { xs[0], xs[1] };
        T * const       dm[2] = { mrow(i), mrow(i2) };
        if (sliced<2>(x, src, cnt, dm, mstart, ldm))
            return true;
        if (t) {
            T * const dt[2] = { trow(i), trow(i2) };
            if (sliced<2>(x, tsrc, cnt, dt, 0, ldt))
                return true;
        }
        return stop;
    }

    // The bulk: rows [lo, hi) but the pivot rows [r, r + b), two at a time
    bool combine_all(uint32_t lo, uint32_t hi, uint32_t r, bool zero)
    {
        uint32_t held = ~0u;
        for (uint32_t i = lo; i < hi; i++) {
            if (i == r)
                i += b;
            if (i >= hi)
                break;
            if (held == ~0u) {
                held = i;
                continue;
            }
            if (combine_rows(held, i, r, zero))
                return true;
            held = ~0u;
        }
        return held != ~0u && combine_row(held, r, zero);
    }

    int echelon(unsigned   flags,
                uint32_t * pivots,
                uint32_t * rank,
                uint64_t * det)
    {
        const bool reduced = flags & PACKMAT_ECHELON_REDUCED;
        anywhere = flags & ECHELON_STOP_ANYWHERE;
        kb = block_width(nr < nc ? nr : nc, BITS, reduced);
        // rank and determinant need neither R nor Q of the pivot rows
        const bool keep = !anywhere || t || pivots;
        uint32_t   r = 0;
        uint64_t   d = 1;
        bool       odd = false;
        for (uint32_t c = 0; c < nc && r < nr;) {
            c0 = c;
            mstart = (size_t)c0 / CPW * CPW;
            W = nc - c0 < kb ? nc - c0 : kb;
            b = 0;
            bool gap = false;    // a column without pivot ends the block
            while (b < W && r + b < nr) {
                uint32_t i = r + b, v = 0;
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
                d = r32(d * v);
                if (pivots)
                    pivots[r + b] = c0 + b;
                add_pivot(r, v);
            }
            if (b > 0) {
                if (transform(r, G) || stop)
                    return PACKMAT_INTERRUPTED;
                if (combine_all(reduced ? 0 : r + b, nr, r, false))
                    return PACKMAT_INTERRUPTED;
                if ((!reduced && keep && transform(r, U)) || stop)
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

    // In-place Gauss-Jordan as generic_invert: pivot rows become A^-1 at
    // the pivot columns and A^-1 times themselves elsewhere, i.e. G P'
    // with P' the pivot rows with the identity at the pivot columns;
    // every other row i, z its raw entries there, becomes -z A^-1 there
    // and row i - z G P' elsewhere.
    int invert(uint32_t * perm)
    {
        anywhere = true;
        const uint32_t n = nr;
        kb = block_width(n, BITS, true);
        for (uint32_t k = 0; k < n; k += b) {
            c0 = k;
            W = n - k < kb ? n - k : kb;
            b = 0;
            while (b < W) {
                uint32_t i = k + b, v = 0;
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
            for (uint32_t j = 0; j < b; j++)
                for (uint32_t y = 0; y < b; y++)
                    set_cell(k + j, k + y, j == y ? 1 : 0);
            if (transform(k, G))
                return PACKMAT_INTERRUPTED;
            if (combine_all(0, n, k, true))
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

template <class T, LaneBits BITS>
const uint32_t Elim<T, BITS>::CPW;

// Rows of m (and t) start at words, and m is not small
template <class T>
bool lane_rows(packmat_mat m, const packmat_mat * t)
{
    const uint32_t CPW = 64 / (8 * sizeof(T));
    return m.nrows >= LANE_ELIM_MIN && m.ncols >= LANE_ELIM_MIN &&
           layout_rpw(CPW, m.ncols) == 1 &&
           (!t || t->ncols == 0 || layout_rpw(CPW, t->ncols) == 1);
}

// Out of line: the window of Elim takes kilobytes of stack, which the
// callers' small cases should not set up
#if defined(__GNUC__)
#define LANE_NOINLINE __attribute__((noinline))
#else
#define LANE_NOINLINE
#endif

template <class T, LaneBits BITS>
LANE_NOINLINE int echelon_bits(packmat_mat   m,
                               packmat_mat * t,
                               unsigned      flags,
                               uint32_t *    pivots,
                               uint32_t *    rank,
                               uint64_t *    det,
                               packmat_poll  poll,
                               void *        data)
{
    Elim<T, BITS> e(m, t, poll, data);
    return e.echelon(flags, pivots, rank, det);
}

template <class T, LaneBits BITS>
LANE_NOINLINE int
invert_bits(packmat_mat m, uint32_t * perm, packmat_poll poll, void * data)
{
    Elim<T, BITS> e(m, 0, poll, data);
    return e.invert(perm);
}

}    // namespace

/****************************************************************************
**
**  Entries
*/

template <class T>
size_t
lane_mul_scratch(const packmat_field & f, uint32_t m, uint32_t k, uint32_t n)
{
    if (!blocked(m, k, n))
        return 0;
    switch (lane_plan<T>(f).bits) {
    case LANES16:
        return Panels<uint8_t, LANES16>::bytes(k, n);
    case LANES32:
        return Panels<T, LANES32>::bytes(k, n);
    default:
        return Panels<uint16_t, LANES64>::bytes(k, n);
    }
}

template <class T, LaneBits BITS>
LaneShape shape_of()
{
    typedef Panels<T, BITS> Pn;
    const LaneShape         sh = { Pn::Ln::MR, Pn::NR, Pn::KC, Pn::NC,
                                   sizeof(typename Pn::Ln::P) };
    return sh;
}

template <class T>
LaneShape lane_shape(const packmat_field & f)
{
    switch (lane_plan<T>(f).bits) {
    case LANES16:
        return shape_of<uint8_t, LANES16>();
    case LANES32:
        return shape_of<T, LANES32>();
    default:
        return shape_of<uint16_t, LANES64>();
    }
}

template <class T>
uint32_t lane_block_width(const packmat_field & f, uint32_t d, bool inverse)
{
    return block_width(d, lane_plan<T>(f).bits, inverse);
}

// v * M by the plan
template <class T>
int vec_mul_plan(const packmat_field & f,
                 const LanePlan &      plan,
                 packmat_mat           d,
                 packmat_mat           v,
                 packmat_mat           m,
                 Poll &                p)
{
    switch (plan.bits) {
    case LANES16:
        return vec_mul<uint8_t, LANES16>(f, plan.K, d, v, m, p);
    case LANES32:
        return vec_mul<T, LANES32>(f, plan.K, d, v, m, p);
    default:
        return vec_mul<uint16_t, LANES64>(f, plan.K, d, v, m, p);
    }
}

template <class T>
int lane_product(const packmat_field & f,
                 packmat_mat           d,
                 packmat_mat           a,
                 packmat_mat           b,
                 void *                scratch,
                 Poll &                p)
{
    const uint32_t CPW = 64 / (8 * sizeof(T));
    const uint32_t m = a.nrows, k = a.ncols, n = b.ncols;
    const LanePlan plan = lane_plan<T>(f);
    PACKMAT_ASSERT(lane_takes(CPW, m, k, n));
    if (blocked(m, k, n)) {
        switch (plan.bits) {
        case LANES16:
            return Panels<uint8_t, LANES16>::run(f, plan.K, d, a, b, scratch,
                                                 p);
        case LANES32:
            return Panels<T, LANES32>::run(f, plan.K, d, a, b, scratch, p);
        default:
            return Panels<uint16_t, LANES64>::run(f, plan.K, d, a, b, scratch,
                                                  p);
        }
    }
    if (n < BLOCKED_DIM)
        return thin_columns<T>(f, d, a, b, p);
    if (m == 1)
        return vec_mul_plan<T>(f, plan, d, a, b, p);
    const size_t sa = layout_stride(CPW, k), sd = layout_stride(CPW, n);
    for (uint32_t i = 0; i < m; i++) {
        const int res = vec_mul_plan<T>(
            f, plan, packmat_mat_view(d.f, d.w + i * sd, 1, n),
            packmat_mat_view(a.f, a.w + i * sa, 1, k), b, p);
        if (res != PACKMAT_OK)
            return res;
    }
    return PACKMAT_OK;
}

template <class T>
int lane_echelon(packmat_mat   m,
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
    if (!lane_rows<T>(m, t))
        return generic_echelon(m, t, flags, pivots, rank, det, scratch, poll,
                               data);
    switch (lane_plan<T>(*m.f).bits) {
    case LANES16:
        return echelon_bits<uint8_t, LANES16>(m, t, flags, pivots, rank, det,
                                              poll, data);
    case LANES32:
        return echelon_bits<T, LANES32>(m, t, flags, pivots, rank, det, poll,
                                        data);
    default:
        return echelon_bits<uint16_t, LANES64>(m, t, flags, pivots, rank, det,
                                               poll, data);
    }
}

template <class T>
int lane_invert(packmat_mat  m,
                uint32_t *   perm,
                void *       scratch,
                packmat_poll poll,
                void *       data)
{
    PACKMAT_ASSERT(m.f->prime);
    PACKMAT_ASSERT(m.nrows == m.ncols);
    if (!lane_rows<T>(m, 0))
        return generic_invert(m, perm, scratch, poll, data);
    switch (lane_plan<T>(*m.f).bits) {
    case LANES16:
        return invert_bits<uint8_t, LANES16>(m, perm, poll, data);
    case LANES32:
        return invert_bits<T, LANES32>(m, perm, poll, data);
    default:
        return invert_bits<uint16_t, LANES64>(m, perm, poll, data);
    }
}

size_t pk_lane_mul_scratch(uint32_t k, uint32_t n)
{
    return PkPanels::bytes(k, n);
}

int pk_lane_product(const packmat_field & f8,
                    packmat_mat           d,
                    packmat_mat           a,
                    packmat_mat           b,
                    void *                scratch,
                    Poll &                p)
{
    const LanePlan plan = lane_plan<uint8_t>(f8);
    PACKMAT_ASSERT(plan.bits == LANES16);
    PACKMAT_ASSERT(a.nrows > 0 && a.ncols > 0 && b.ncols > 0);
    return PkPanels::run(f8, plan.K, d, a, b, scratch, p);
}

template size_t lane_mul_scratch<uint8_t>(const packmat_field &,
                                          uint32_t,
                                          uint32_t,
                                          uint32_t);
template size_t lane_mul_scratch<uint16_t>(const packmat_field &,
                                           uint32_t,
                                           uint32_t,
                                           uint32_t);
template LaneShape lane_shape<uint8_t>(const packmat_field &);
template LaneShape lane_shape<uint16_t>(const packmat_field &);
template uint32_t
lane_block_width<uint8_t>(const packmat_field &, uint32_t, bool);
template uint32_t
lane_block_width<uint16_t>(const packmat_field &, uint32_t, bool);
template int    lane_product<uint8_t>(const packmat_field &,
                                      packmat_mat,
                                      packmat_mat,
                                      packmat_mat,
                                      void *,
                                      Poll &);
template int    lane_product<uint16_t>(const packmat_field &,
                                       packmat_mat,
                                       packmat_mat,
                                       packmat_mat,
                                       void *,
                                       Poll &);
template int    lane_echelon<uint8_t>(packmat_mat,
                                      packmat_mat *,
                                      unsigned,
                                      uint32_t *,
                                      uint32_t *,
                                      uint64_t *,
                                      void *,
                                      packmat_poll,
                                      void *);
template int    lane_echelon<uint16_t>(packmat_mat,
                                       packmat_mat *,
                                       unsigned,
                                       uint32_t *,
                                       uint32_t *,
                                       uint64_t *,
                                       void *,
                                       packmat_poll,
                                       void *);
template int
lane_invert<uint8_t>(packmat_mat, uint32_t *, void *, packmat_poll, void *);
template int
lane_invert<uint16_t>(packmat_mat, uint32_t *, void *, packmat_poll, void *);

}    // namespace packmat
