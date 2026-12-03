/****************************************************************************
**
**  This file is part of GAP, a system for computational discrete algebra.
**
**  Copyright of GAP belongs to its developers, whose names are too numerous
**  to list here. Please refer to the COPYRIGHT file for details.
**
**  SPDX-License-Identifier: GPL-2.0-or-later
**
**  Products and v * M of the kinds M8 and M16 in SIMD lanes (lanes.h):
**  cells of type T, lane sums of type A, wider sums of type S.
**
**    lanes  M8 (T = uint8_t)        M16 (T = uint16_t)
**    16     A = 16, S = 32 bits     -
**    32     A = 32, S = 32 bits     A = 32, S = 64 bits
**    64     -                       A = 64, S = 64 bits
*/

#include "lanes.h"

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

// Sums that stay in the lanes
template <class T, class A, class S, int MR, int NV, class X>
inline void rows_lanes(const Arith<A, S> & ar,
                       const X * const *   x,
                       const T * const *   src,
                       uint32_t            cnt,
                       T * const *         dst,
                       size_t              dbase,
                       const T * const *   init,
                       size_t              e)
{
    typedef Vec<A>         VA;
    typedef typename VA::V V;
    typedef LaneMod<A>     LM;
    const int              L = VA::L;
    V                      c[MR][NV];
    for (int r = 0; r < MR; r++)
        for (int v = 0; v < NV; v++) {
            if (init)
                VA::load_mem(c[r][v], init[r] + e + v * L);
            else
                VA::zero(c[r][v]);
        }
    const ListRows<T> rows = { src, e };
    accumulate<A, MR, NV>(c, x, rows, 0, cnt);
    for (int r = 0; r < MR; r++)
        for (int v = 0; v < NV; v++) {
            LM::run(c[r][v], ar.n, ar.mu, ar.c32);
            VA::narrow_mem(dst[r] + (e - dbase) + v * L, c[r][v]);
        }
}

// Sums added into sums of S
template <class T, class A, class S, int MR, int NV, class X>
inline void rows_sums(const Arith<A, S> & ar,
                      const X * const *   x,
                      const T * const *   src,
                      uint32_t            cnt,
                      T * const *         dst,
                      size_t              dbase,
                      const T * const *   init,
                      size_t              e)
{
    const int CW = NV * Vec<A>::L;
    S         out[MR * CW];
    for (int r = 0; r < MR; r++)
        for (int q = 0; q < CW; q++)
            out[r * CW + q] = init ? mem_load(init[r] + e + q) : 0;
    const ListRows<T> rows = { src, e };
    combine<A, S, MR, NV>(x, rows, cnt, ar.K, out);
    for (int r = 0; r < MR; r++)
        for (int q = 0; q < CW; q++)
            mem_store(dst[r] + (e - dbase) + q, (T)ar.red(out[r * CW + q]));
}

template <class T, class A, class S, int MR, int NV, class X>
void rows_combine(const Arith<A, S> & ar,
                  const X * const *   x,
                  const T * const *   src,
                  uint32_t            cnt,
                  T * const *         dst,
                  size_t              dbase,
                  const T * const *   init,
                  size_t              e0,
                  size_t              e1)
{
    const int  L = Vec<A>::L, CW = NV * L;
    const bool fast = cnt <= ar.Kinit;
    size_t     e = e0;
    for (; e1 - e >= (size_t)CW; e += CW) {
        if (fast)
            rows_lanes<T, A, S, MR, NV>(ar, x, src, cnt, dst, dbase, init, e);
        else
            rows_sums<T, A, S, MR, NV>(ar, x, src, cnt, dst, dbase, init, e);
    }
    for (; e < e1; e += L) {
        if (fast)
            rows_lanes<T, A, S, MR, 1>(ar, x, src, cnt, dst, dbase, init, e);
        else
            rows_sums<T, A, S, MR, 1>(ar, x, src, cnt, dst, dbase, init, e);
    }
}

// Elements per slice of a combination of cnt > 0 rows into mr rows, at
// least POLL_WORK word operations, a multiple of cpw
inline size_t slice_cells(uint32_t cpw, uint32_t cnt, uint32_t mr)
{
    const uint64_t c = (uint64_t)cnt * mr;
    return (size_t)((POLL_WORK + c - 1) / c) * cpw;
}

// The lane types of a plan, and the shapes of their kernels: NV vectors
// per row of a combination; panels of KC rows and NC columns
template <class T, LaneBits BITS>
struct Lanes;

template <>
struct Lanes<uint8_t, LANES16> {
    typedef uint16_t A;
    typedef uint8_t  Y;    // panel cells
    typedef uint32_t S;
    enum { NV = 4, MR = 4, KC = 1024, NC = 128 };
};

template <>
struct Lanes<uint8_t, LANES32> {
    typedef uint32_t A;
    typedef uint16_t Y;
    typedef uint32_t S;
    enum { NV = 4, MR = 4, KC = 512, NC = 128 };
};

template <>
struct Lanes<uint16_t, LANES32> {
    typedef uint32_t A;
    typedef uint16_t Y;
    typedef uint64_t S;
    enum { NV = 4, MR = 4, KC = 512, NC = 128 };
};

template <>
struct Lanes<uint16_t, LANES64> {
    typedef uint64_t A;
    typedef uint32_t Y;
    typedef uint64_t S;
    enum { NV = 4, MR = 4, KC = 256, NC = 128 };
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
    typedef typename Ln::Y Y;
    typedef typename Ln::S S;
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
        typedef Vec<A>         VA;
        typedef typename VA::V V;
        const int              L = VA::L, NV = Ln::NV;
        const Y *              x[R];
        T *                    dr[R];
        for (int r = 0; r < R; r++) {
            Y * xr = abuf + (size_t)r * kc;
            copy_a(xr, a, i + r, pc, kc);
            x[r] = xr;
            dr[r] = reinterpret_cast<T *>(d.w) + d.row(i + r) + jc;
        }
        const uint64_t tick = (uint64_t)R * (NR / CPW) * (kc + 1);
        const bool     fast = slots && kc <= ar.Kinit;
        S              out[R * NR];
        for (uint32_t jr = 0; jr < nc; jr += NR) {
            const uint32_t       nr = nc - jr < (uint32_t)NR ? nc - jr : NR;
            const StridedRows<Y> rows = { panel + (size_t)jr * kc, NR };
            if (fast) {
                const int nv = (int)nr / L;
                V         c[R][NV];
                for (int r = 0; r < R; r++)
                    for (int v = 0; v < NV; v++) {
                        if (pc > 0 && v < nv)
                            VA::load_mem(c[r][v], dr[r] + jr + v * L);
                        else
                            VA::zero(c[r][v]);
                    }
                accumulate<A, R, NV>(c, x, rows, 0, kc);
                for (int r = 0; r < R; r++)
                    for (int v = 0; v < nv; v++) {
                        LaneMod<A>::run(c[r][v], ar.n, ar.mu, ar.c32);
                        VA::narrow_mem(dr[r] + jr + v * L, c[r][v]);
                    }
            }
            else {
                for (int r = 0; r < R; r++)
                    for (int e = 0; e < NR; e++)
                        out[r * NR + e] = pc == 0 || (uint32_t)e >= nr ? 0
                                          : slots ? mem_load(dr[r] + jr + e)
                                                  : d.get(i + r, jc + jr + e);
                combine<A, S, R, Ln::NV>(x, rows, kc, ar.K, out);
                for (int r = 0; r < R; r++)
                    for (uint32_t e = 0; e < nr; e++) {
                        const T y = (T)ar.red(out[r * NR + e]);
                        if (slots)
                            mem_store(dr[r] + jr + e, y);
                        else
                            d.set(i + r, jc + jr + e, y);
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
        const bool     slots = layout_rpw(CPW, b.ncols) == 1;
        const uint32_t n =
            slots ? layout_stride(CPW, b.ncols) * CPW : b.ncols;
        const Arith<A, S> ar(f, K);
        Y * const         panel = static_cast<Y *>(scratch);
        Y                 abuf[Ln::MR * KC];
        // steps by the panel just done: jc + NC may pass 2^32
        for (uint32_t jc = 0, nc = 0; jc < n; jc += nc) {
            nc = n - jc < NC ? n - jc : NC;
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
    for (uint32_t t0 = 0; t0 < k; t0 += VM_ROWS) {
        const uint32_t t1 = k - t0 < VM_ROWS ? k : t0 + VM_ROWS;
        uint32_t       cnt = 0;
        for (uint32_t t = t0; t < t1; t++) {
            const T c = vv.get(0, t);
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
            rows_combine<T, A, S, 1, Ln::NV>(ar, x, rows, cnt, dr, 0,
                                             t0 > 0 ? ir : 0, e, e2);
            if (p.tick((uint64_t)cnt * ((e2 - e) / CPW)))
                return PACKMAT_INTERRUPTED;
        }
    }
    return PACKMAT_OK;
}

/****************************************************************************
**
**  Thin products, not blocked. With fewer than LANE_BLOCKED_DIM columns of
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

}    // namespace

/****************************************************************************
**
**  Entries
*/

template <class T>
size_t
lane_mul_scratch(const packmat_field & f, uint32_t m, uint32_t k, uint32_t n)
{
    if (!lane_blocked(m, k, n))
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
    if (lane_blocked(m, k, n)) {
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
    if (n < LANE_BLOCKED_DIM)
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

template size_t lane_mul_scratch<uint8_t>(const packmat_field &,
                                          uint32_t,
                                          uint32_t,
                                          uint32_t);
template size_t lane_mul_scratch<uint16_t>(const packmat_field &,
                                           uint32_t,
                                           uint32_t,
                                           uint32_t);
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
}    // namespace packmat
