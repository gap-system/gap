/****************************************************************************
**
**  This file is part of GAP, a system for computational discrete algebra.
**
**  Copyright of GAP belongs to its developers, whose names are too numerous
**  to list here. Please refer to the COPYRIGHT file for details.
**
**  SPDX-License-Identifier: GPL-2.0-or-later
**
**  Internal to the packed matrix core: cells of the narrow kinds as arrays,
**  and sums of products of them in SIMD lanes, for the products, v * M and
**  elimination of M8 and M16 (lanes.cc).
**
**  A lane of A bits holds the sum of K = (2^A - 1) / (n - 1)^2 products of
**  residues. combine() adds its lanes into wider sums every K products, so
**  that a sum is reduced mod n once per many products. Lanes are GNU
**  vector types where the compiler has them, so that clang and gcc keep
**  the sums in vector registers (with plain arrays, clang's choices of
**  the vectorised axis vary with the shape, and gcc 16 keeps the sums in
**  memory); elsewhere, and with PACKMAT_PORTABLE, plain arrays of the same
**  lanes.
*/

#ifndef PACKMAT_LANES_H
#define PACKMAT_LANES_H

#include "ops.h"

// GNU vector types, where the compiler converts between them (gcc 10 on,
// clang); no intrinsics, no target flags
#if !defined(PACKMAT_PORTABLE) && defined(__has_builtin)
#if __has_builtin(__builtin_convertvector)
#define PACKMAT_HAVE_VECTORS
#endif
#endif

// x86, whose shapes and products differ (lanes.cc)
#if defined(__x86_64__) || defined(__i386__) || defined(_M_X64) ||           \
    defined(_M_IX86)
#define PACKMAT_LANES_X86
#endif

// gcc, whose shapes, products and block widths differ (lanes.cc); clang
// defines __GNUC__ too. Other compilers take clang's.
#if defined(__GNUC__) && !defined(__clang__)
#define PACKMAT_GCC
#endif

// gcc keeps the lanes of a loop of constant trip count in memory unless it
// unrolls the loop, which it does at -O2 only if told
#ifdef PACKMAT_GCC
#define PACKMAT_UNROLL _Pragma("GCC unroll 16")
#else
#define PACKMAT_UNROLL
#endif

namespace packmat {

/****************************************************************************
**
**  Cells of the narrow kinds as an array of T: cell j of word k is element
**  k*CPW + j, which in memory is element (k*CPW + j) ^ flip, with flip =
**  CPW - 1 on big-endian targets. Loads and stores go through memcpy,
**  which compilers turn into plain accesses within the aliasing rules.
**
**  A pass that treats every element of a row alike, and whose rows start
**  at words, may ignore the flip: element e of every operand then holds
**  the same column.
*/

inline bool little_endian()
{
    const uint16_t one = 1;
    unsigned char  c;
    memcpy(&c, &one, 1);
    return c == 1;
}

template <class T>
inline size_t lane_flip()
{
    return little_endian() ? 0 : 64 / (8 * sizeof(T)) - 1;
}

template <class T>
inline T lane_load(const uint64_t * w, size_t e)
{
    T x;
    memcpy(&x, reinterpret_cast<const unsigned char *>(w) + e * sizeof(T),
           sizeof(T));
    return x;
}

template <class T>
inline void lane_store(uint64_t * w, size_t e, T x)
{
    memcpy(reinterpret_cast<unsigned char *>(w) + e * sizeof(T), &x,
           sizeof(T));
}

// Element p of matrix words, by memory order. Passes that ignore the flip
// reach matrix words only through these and Vec's load_mem and
// narrow_mem, so that an emulation of a big-endian target can replace
// them; ByteShoup copies words of bytes, whose order it does not use.
template <class T>
inline T mem_load(const T * p)
{
    T x;
    memcpy(&x, p, sizeof x);
    return x;
}

template <class T>
inline void mem_store(T * p, T x)
{
    memcpy(p, &x, sizeof x);
}

/****************************************************************************
**
**  16 bytes of lanes of type A. Vectors are passed by reference: i686
**  without SSE returns them by value in another way than with it, which
**  gcc warns about.
*/

template <class A>
struct Vec {
    enum { L = 16 / sizeof(A) };
#ifdef PACKMAT_HAVE_VECTORS
    typedef A V __attribute__((vector_size(16)));
#else
    struct V {
        A x[L];
    };
#endif

    static void zero(V & v)
    {
        memset(&v, 0, sizeof v);
    }

    // v = the L cells of type Y at p, widened
    template <class Y>
    static void load(V & v, const Y * p)
    {
#ifdef PACKMAT_HAVE_VECTORS
        typedef Y W __attribute__((vector_size(L * sizeof(Y))));
        W         y;
        memcpy(&y, p, sizeof y);
        v = __builtin_convertvector(y, V);
#else
        for (int e = 0; e < L; e++) {
            Y y;
            memcpy(&y, p + e, sizeof y);
            v.x[e] = y;
        }
#endif
    }

    // load and narrow on matrix words, by memory order
    template <class T>
    static void load_mem(V & v, const T * p)
    {
        load(v, p);
    }

    template <class T>
    static void narrow_mem(T * p, const V & v)
    {
        narrow(p, v);
    }

    // c += y * x, wrapping in A
    static void madd(V & c, const V & y, A x)
    {
#ifdef PACKMAT_HAVE_VECTORS
        c += y * x;
#else
        for (int e = 0; e < L; e++)
            c.x[e] = (A)(c.x[e] + (A)(y.x[e] * x));
#endif
    }

    // q = y * x, wrapping in A
    static void mul(V & q, const V & y, A x)
    {
#ifdef PACKMAT_HAVE_VECTORS
        q = y * x;
#else
        for (int e = 0; e < L; e++)
            q.x[e] = (A)(y.x[e] * x);
#endif
    }

    // lo += the low L lanes of q, hi += its high L lanes, q of lanes of P
    // half as wide as A
    template <class P>
    static void add_wide(V & lo, V & hi, const typename Vec<P>::V & q)
    {
#ifdef PACKMAT_HAVE_VECTORS
        // all of q in one conversion: by halves, gcc for x86 shuffles lane
        // by lane
        typedef A W2 __attribute__((vector_size(32)));
        const W2  w = __builtin_convertvector(q, W2);
        V         w0, w1;
        memcpy(&w0, &w, sizeof w0);
        memcpy(&w1, reinterpret_cast<const char *>(&w) + sizeof w0,
               sizeof w1);
        lo += w0;
        hi += w1;
#else
        for (int e = 0; e < L; e++) {
            lo.x[e] = (A)(lo.x[e] + q.x[e]);
            hi.x[e] = (A)(hi.x[e] + q.x[L + e]);
        }
#endif
    }

    // q = lo and hi narrowed to lanes of P half as wide as A
    template <class P>
    static void pack(typename Vec<P>::V & q, const V & lo, const V & hi)
    {
#ifdef PACKMAT_HAVE_VECTORS
        typedef A W2 __attribute__((vector_size(32)));
        W2        w;
        memcpy(&w, &lo, sizeof lo);
        memcpy(reinterpret_cast<char *>(&w) + sizeof lo, &hi, sizeof hi);
        q = __builtin_convertvector(w, typename Vec<P>::V);
#else
        for (int e = 0; e < L; e++) {
            q.x[e] = (P)lo.x[e];
            q.x[L + e] = (P)hi.x[e];
        }
#endif
    }

    static void store(A * p, const V & v)
    {
        memcpy(p, &v, sizeof v);
    }

    // The L cells of type T at p = v, narrowed
    template <class T>
    static void narrow(T * p, const V & v)
    {
#ifdef PACKMAT_HAVE_VECTORS
        typedef T W __attribute__((vector_size(L * sizeof(T))));
        const W   y = __builtin_convertvector(v, W);
        memcpy(p, &y, sizeof y);
#else
        for (int e = 0; e < L; e++) {
            const T y = (T)v.x[e];
            memcpy(p + e, &y, sizeof y);
        }
#endif
    }
};

// Lanes of A mod n, for n <= 2^(bits of A - 1) and mu = floor(2^bits / n),
// bits those of A: q = floor(x mu / 2^bits) is the quotient of x / n or one
// less, since x / 2^bits < 1. Products in lanes of W, twice as wide. A of
// 64 bits takes x < 2^48 and n <= 2^16, with mu = floor(2^32 / n) and c =
// 2^32 mod n: x = 2^32 h + l and x = h c + l mod n, each reduced as above.
template <class A>
struct LaneMod;

template <class A, class W>
struct LaneModOf {
    typedef typename Vec<A>::V V;
    enum { L = Vec<A>::L, BITS = 8 * sizeof(A) };

    static void run(V & x, A n, uint64_t mu, uint32_t)
    {
#ifdef PACKMAT_HAVE_VECTORS
        typedef W WV __attribute__((vector_size(L * sizeof(W))));
        const WV  w = __builtin_convertvector(x, WV);
        const V   q = __builtin_convertvector((w * (W)mu) >> (W)BITS, V);
        V         r = x - q * n;
        r -= (V)(r >= n) & n;
        x = r;
#else
        for (int e = 0; e < L; e++) {
            const A q = (A)(((W)x.x[e] * (W)mu) >> BITS);
            const A r = (A)(x.x[e] - q * n);
            x.x[e] = r >= n ? (A)(r - n) : r;
        }
#endif
    }
};

template <>
struct LaneMod<uint16_t> : LaneModOf<uint16_t, uint32_t> {};

template <>
struct LaneMod<uint32_t> : LaneModOf<uint32_t, uint64_t> {};

template <>
struct LaneMod<uint64_t> {
    typedef Vec<uint64_t>::V V;

#ifdef PACKMAT_HAVE_VECTORS
    typedef uint32_t H __attribute__((vector_size(8)));

    // x = the zero-extended low halves of y, so that compilers multiply
    // 32 x 32 bits
    static void low(V & x, const V & y)
    {
        x = __builtin_convertvector(__builtin_convertvector(y, H), V);
    }

    // the lanes of x < 2^32 mod n
    static void mod32(V & x, const V & n, const V & mu)
    {
        const V q = (x * mu) >> 32;
        x -= q * n;
        x -= (V)(x >= n) & n;
    }
#endif

    static void run(V & x, uint64_t n, uint64_t mu, uint32_t c)
    {
#ifdef PACKMAT_HAVE_VECTORS
        const V n2 = { n, n }, mu2 = { mu, mu }, c2 = { c, c };
        V       nv, mv, cv, l, h;
        low(nv, n2);
        low(mv, mu2);
        low(cv, c2);
        low(l, x);
        mod32(l, nv, mv);
        low(h, x >> 32);
        x = h * cv + l;
        mod32(x, nv, mv);
#else
        for (int e = 0; e < 2; e++) {
            const uint64_t h = x.x[e] >> 32, l = x.x[e] & 0xffffffffu;
            uint64_t       r = l - ((l * mu) >> 32) * n;
            r = r >= n ? r - n : r;
            r += h * c;
            r -= ((r * mu) >> 32) * n;
            x.x[e] = r >= n ? r - n : r;
        }
#endif
    }
};

#ifdef PACKMAT_HAVE_VECTORS
/****************************************************************************
**
**  Bytes times a fixed scalar s mod n <= 128, for the passes of M8 (its
**  cells are bytes, in any order). Shoup: with sp = floor(s 2^8 / n), as in
**  Narrow's scalar, q = floor(x sp / 2^8) is the quotient of x s / n or one
**  less, so x s - q n lies in [0, 2n), below 2^8, and is exact mod 2^8.
**  arm64 multiplies bytes: x s - q n in bytes, q from 16-bit lanes, twice
**  the cells of a step of M8's 16-bit lanes (munk: s * v at 1000 cells 91
**  to 52 ns). SSE2 does not, and gcc splats a scalar into a vector of 32
**  bytes through memory: on x86 the even and the odd bytes of 16 take
**  16-bit lanes of one vector each (tutulla, gcc 14: 440 to 119 ns). Steps
**  of two words; d may be a. Vectors by reference, as in Vec.
*/
struct ByteShoup {
    typedef uint8_t  V __attribute__((vector_size(16)));
    typedef uint16_t U __attribute__((vector_size(16)));
    typedef uint16_t VW __attribute__((vector_size(32)));

    uint16_t s, n, sp;
    uint8_t  s8, n8;

    ByteShoup(uint64_t s_, uint64_t sp_, uint64_t n_)
        : s((uint16_t)s_), n((uint16_t)n_), sp((uint16_t)sp_),
          s8((uint8_t)s_), n8((uint8_t)n_)
    {
        PACKMAT_ASSERT(n_ <= 128 && s_ < n_ && sp_ == (s_ << 8) / n_);
    }

    // r = r mod n for bytes r < 2n: the smaller of r and r - n, as a mask
    void reduce(V & r) const
    {
        const V t = r - n8;
        const V m = (V)(t < r);
        r = (t & m) | (r & ~m);
    }

#ifdef PACKMAT_LANES_X86
    // x = x s - q n for lanes x < 2^8
    void part(U & x) const
    {
        const U q = (x * sp) >> 8;
        x = x * s - q * n;
    }

    // x = x s mod n
    void mul(V & x) const
    {
        U e = (U)x & 0xff, o = (U)x >> 8;
        part(e);
        part(o);
        x = (V)(e | o << 8);
        reduce(x);
    }
#else
    void mul(V & x) const
    {
        const VW w = __builtin_convertvector(x, VW);
        const V  q = __builtin_convertvector((VW)((w * sp) >> 8), V);
        x = x * s8 - q * n8;
        reduce(x);
    }
#endif

    // y = y + x s mod n
    void addmul(V & y, const V & x) const
    {
        V t = x;
        mul(t);
        y += t;
        reduce(y);
    }

    static void load(V & x, const uint64_t * p)
    {
        memcpy(&x, p, sizeof x);
    }

    static void store(uint64_t * p, const V & x)
    {
        memcpy(p, &x, sizeof x);
    }

    // words >= 2; an odd number takes a last step over the last two words,
    // from their cells as they were. A step of one word in 8 bytes of a
    // vector cost gcc for x86 more than the step (tutulla: 8 cells 39
    // against 9 ns), so Narrow's cell loop takes single words.
    void mul_words(uint64_t * d, const uint64_t * a, size_t words) const
    {
        PACKMAT_ASSERT(words >= 2);
        V last, x;
        load(last, a + words - 2);
        size_t k = 0;
        for (; k + 2 <= words; k += 2) {
            load(x, a + k);
            mul(x);
            store(d + k, x);
        }
        if (k < words) {
            mul(last);
            store(d + words - 2, last);
        }
    }

    // d += s a
    void addmul_words(uint64_t * d, const uint64_t * a, size_t words) const
    {
        PACKMAT_ASSERT(words >= 2);
        V ld, la, y, x;
        load(ld, d + words - 2);
        load(la, a + words - 2);
        size_t k = 0;
        for (; k + 2 <= words; k += 2) {
            load(y, d + k);
            load(x, a + k);
            addmul(y, x);
            store(d + k, y);
        }
        if (k < words) {
            addmul(ld, la);
            store(d + words - 2, ld);
        }
    }
};
#endif

/****************************************************************************
**
**  Rows of cells of type Y, as combine() reads them
*/

// Rows at a fixed stride, of a buffer
template <class Y>
struct StridedRows {
    typedef Y Cell;
    enum { MEM = 0 };
    const Y * p;
    size_t    ld;

    const Y * row(uint32_t t) const
    {
        return p + (size_t)t * ld;
    }
};

// Rows of matrix words by pointer, each from element `off` on
template <class Y>
struct ListRows {
    typedef Y Cell;
    enum { MEM = 1 };
    const Y * const * p;
    size_t            off;

    const Y * row(uint32_t t) const
    {
        return p[t] + off;
    }
};

// c += y * x in lanes of A, the products formed in lanes of P: P = A, or
// P half as wide, with c two vectors that take the low and high halves
template <class A, class P>
struct MulAdd {
    static void run(typename Vec<A>::V * c, const typename Vec<P>::V & y, P x)
    {
        typename Vec<P>::V q;
        Vec<P>::mul(q, y, x);
        Vec<A>::template add_wide<P>(c[0], c[1], q);
    }
};

template <class A>
struct MulAdd<A, A> {
    static void run(typename Vec<A>::V * c, const typename Vec<A>::V & y, A x)
    {
        Vec<A>::madd(c[0], y, x);
    }
};

// The cells of matrix words at p, by memory order, as lanes of A: c[0] and
// c[1] the 2 L of them, converted through lanes of P half as wide as A
// (which gcc converts by vectors where it would convert bytes to 32-bit
// lanes one by one), or c[0] the L of them if P = A
template <class A, class P>
struct MemCells {
    template <class T>
    static void load(typename Vec<A>::V * c, const T * p)
    {
        typename Vec<P>::V w;
        Vec<P>::load_mem(w, p);
        Vec<A>::zero(c[0]);
        Vec<A>::zero(c[1]);
        Vec<A>::template add_wide<P>(c[0], c[1], w);
    }

    template <class T>
    static void store(T * p, const typename Vec<A>::V * c)
    {
        typename Vec<P>::V q;
        Vec<A>::template pack<P>(q, c[0], c[1]);
        Vec<P>::narrow_mem(p, q);
    }
};

template <class A>
struct MemCells<A, A> {
    template <class T>
    static void load(typename Vec<A>::V * c, const T * p)
    {
        Vec<A>::load_mem(c[0], p);
    }

    template <class T>
    static void store(T * p, const typename Vec<A>::V * c)
    {
        Vec<A>::narrow_mem(p, c[0]);
    }
};

// c[r][v] += the sum over t in [t0, t1) of x[r][t] times the cells v * L
// to (v + 1) * L - 1 of y.row(t), wrapping in A, L the lanes of A. The
// products are formed in lanes of P (MulAdd), so NV is a multiple of
// sizeof(A) / sizeof(P).
template <class A, class P, int MR, int NV, class X, class Rows>
inline void accumulate(typename Vec<A>::V (&c)[MR][NV],
                       const X * const * x,
                       const Rows &      y,
                       uint32_t          t0,
                       uint32_t          t1)
{
    typedef Vec<P> VP;
    enum { H = sizeof(A) / sizeof(P), NP = NV / H };
    static_assert(NV % H == 0, "NV is a multiple of H");
    for (uint32_t t = t0; t < t1; t++) {
        const typename Rows::Cell * p = y.row(t);
        typename VP::V              w[NP];
        PACKMAT_UNROLL
        for (int u = 0; u < NP; u++) {
            if (Rows::MEM)
                VP::load_mem(w[u], p + u * VP::L);
            else
                VP::load(w[u], p + u * VP::L);
        }
        PACKMAT_UNROLL
        for (int r = 0; r < MR; r++) {
            const P s = (P)x[r][t];
            PACKMAT_UNROLL
            for (int u = 0; u < NP; u++)
                MulAdd<A, P>::run(&c[r][u * H], w[u], s);
        }
    }
}

// For r < MR and e < NV * L: out[r * NV * L + e] += the sum over t < k of
// x[r][t] times element e of y.row(t). The sums run in lanes of A, which
// are added into out every K products.
template <class A, class P, class S, int MR, int NV, class X, class Rows>
inline void
combine(const X * const * x, const Rows & y, uint32_t k, uint32_t K, S * out)
{
    typedef Vec<A>         VA;
    typedef typename VA::V V;
    const int              L = VA::L, CW = NV * L;
    for (uint32_t t0 = 0; t0 < k;) {
        const uint32_t t1 = k - t0 > K ? t0 + K : k;
        V              c[MR][NV];
        PACKMAT_UNROLL
        for (int r = 0; r < MR; r++) {
            PACKMAT_UNROLL
            for (int v = 0; v < NV; v++)
                VA::zero(c[r][v]);
        }
        accumulate<A, P, MR, NV>(c, x, y, t0, t1);
        for (int r = 0; r < MR; r++)
            for (int v = 0; v < NV; v++) {
                A tmp[L];
                VA::store(tmp, c[r][v]);
                S * o = out + r * CW + v * L;
                for (int e = 0; e < L; e++)
                    o[e] += tmp[e];
            }
        t0 = t1;
    }
}

/****************************************************************************
**
**  Residues of lane sums
*/

// x mod n for x < 2^32 and n <= 2^16, with mu = floor(2^32 / n): the
// quotient estimate is at most one too small, as x / 2^32 < 1
inline uint32_t reduce32(uint32_t x, uint32_t n, uint32_t mu)
{
    const uint32_t q = (uint32_t)(((uint64_t)x * mu) >> 32);
    const uint32_t r = x - q * n;
    return r >= n ? r - n : r;
}

inline uint32_t reduce32_mu(uint64_t n)
{
    return (uint32_t)(((uint64_t)1 << 32) / n);
}

// Reduction of sums of type S mod n: S = uint32_t, below 2^32 and n <=
// 2^16; S = uint64_t, any
template <class S>
struct Reducer;

template <>
struct Reducer<uint32_t> {
    uint32_t n, mu;

    explicit Reducer(const packmat_field & f)
        : n((uint32_t)f.n), mu(reduce32_mu(f.n))
    {
    }
    uint32_t operator()(uint32_t x) const
    {
        return reduce32(x, n, mu);
    }
};

template <>
struct Reducer<uint64_t> {
    packmat_field f;

    explicit Reducer(const packmat_field & g) : f(g)
    {
    }
    uint64_t operator()(uint64_t x) const
    {
        return mod_reduce(f, x);
    }
};

/****************************************************************************
**
**  Lane plans. A product of M8 cells sums in 16-bit lanes if they hold at
**  least 16 products, (n - 1)^2 < 2^12, else in 32-bit lanes (at least
**  66051); one of M16 cells in 32-bit lanes if they hold at least 16,
**  (n - 1)^2 < 2^28, else in 64-bit lanes.
**
**  A call puts at most 1024 products in a lane (KC, VM_ROWS, KB_MAX of
**  lanes.cc), so the bounds of M8's 32-bit and of 64-bit lanes never bind:
**  64-bit lane sums stay below 1024 (2^16 - 1)^2 + 2^16 < 2^42.
*/

enum LaneBits { LANES16, LANES32, LANES64 };

struct LanePlan {
    LaneBits bits;
    uint32_t K;    // products per lane sum
};


// One division at most: 32-bit lanes of M8 hold at least 66051 products
// (n <= 256), 64-bit lanes of M16 more than 2^32
template <class T>
inline LanePlan lane_plan(const packmat_field & f)
{
    const uint64_t s = f.n - 1, s2 = s * s;
    LanePlan       p;
    if (sizeof(T) == 1) {
        if (s2 < 4096) {    // 0xffff / s2 >= K16_MIN
            p.bits = LANES16;
            p.K = (uint32_t)(0xffffu / s2);
        }
        else {
            p.bits = LANES32;
            p.K = 66051;
        }
        return p;
    }
    if (s2 < ((uint64_t)1 << 28)) {    // 0xffffffff / s2 >= K32_MIN
        p.bits = LANES32;
        p.K = (uint32_t)(0xffffffffu / s2);
    }
    else {
        p.bits = LANES64;
        p.K = 0xffffffffu;
    }
    return p;
}

/****************************************************************************
**
**  Entries for M8 (T = uint8_t) and M16 (T = uint16_t), in lanes.cc
*/

// Shapes of products, m x k times k x n
const uint32_t BLOCKED_DIM = 4;    // the largest MR and NR of modn.cc
const uint64_t BLOCKED_MIN = (uint64_t)1 << 15;
const uint32_t LANE_THIN_MIN = 16;
const uint64_t LANE_VM_MIN_CELLS = 256;

// Blocked products, by panels of b in the scratch. One rule for modn.cc
// and lanes.cc: modn.cc's code runs the narrow products lane_product does
// not take, with the scratch of lane_mul_scratch, which has no panel
// unless blocked. m*k*n may pass 2^64; m*k does not.
inline bool blocked(uint32_t m, uint32_t k, uint32_t n)
{
    const uint64_t mk = (uint64_t)m * k;
    return m >= BLOCKED_DIM && n >= BLOCKED_DIM &&
           (mk >= BLOCKED_MIN || mk * n >= BLOCKED_MIN);
}

// The products lane_product takes; below these sizes modn.cc's are faster
// (Mac). Not blocked: fewer than BLOCKED_DIM columns of b from
// LANE_THIN_MIN columns of a on; else each row of a as v * M from
// LANE_VM_MIN_CELLS cells of b on, if the rows of b, and of a for m > 1,
// start at words.
inline bool lane_takes(uint32_t cpw, uint32_t m, uint32_t k, uint32_t n)
{
    if (blocked(m, k, n))
        return true;
    if (m == 0 || k == 0)
        return false;
    if (n < BLOCKED_DIM)
        return k >= LANE_THIN_MIN;
    return (uint64_t)k * n >= LANE_VM_MIN_CELLS && layout_rpw(cpw, n) == 1 &&
           (m == 1 || layout_rpw(cpw, k) == 1);
}

// Columns the panels of a blocked product cover: all cells of b's rows if
// they start at words (up to 2^32), else b's columns
inline uint64_t lane_panel_cols(uint32_t cpw, uint32_t ncols)
{
    return layout_rpw(cpw, ncols) == 1
               ? (uint64_t)layout_stride(cpw, ncols) * cpw
               : ncols;
}

// Pivots per block of elimination if nonzero, else lanes.cc's rule; for
// tests and tuning only (not thread-safe)
extern uint32_t lane_block_override;

// The shape of the blocked products of f's lane plan, for tests: kernels
// of MR rows of a by NR columns of b, panels of KC rows by NC columns of b,
// products formed in lanes of p bytes
struct LaneShape {
    uint32_t mr, nr, kc, nc, p;
};

template <class T>
LaneShape lane_shape(const packmat_field & f);

// Pivots per block of the lane elimination over f of a matrix whose
// smaller dimension is d, for tests
template <class T>
uint32_t lane_block_width(const packmat_field & f, uint32_t d, bool inverse);

template <class T>
size_t
lane_mul_scratch(const packmat_field & f, uint32_t m, uint32_t k, uint32_t n);

// d = a * b, d zeroed, for the shapes of lane_takes
template <class T>
int lane_product(const packmat_field & f,
                 packmat_mat           d,
                 packmat_mat           a,
                 packmat_mat           b,
                 void *                scratch,
                 Poll &                p);

// PK products d = a * b by M8's panels, d zeroed; the panel takes
// pk_lane_mul_scratch(k, n) bytes of scratch. f8 is the M8 context of p.
size_t pk_lane_mul_scratch(uint32_t k, uint32_t n);
int    pk_lane_product(const packmat_field & f8,
                       packmat_mat           d,
                       packmat_mat           a,
                       packmat_mat           b,
                       void *                scratch,
                       Poll &                p);

// lane_echelon and lane_invert take the generic code below this many rows
// or columns, where it is faster (Mac)
const uint32_t LANE_ELIM_MIN = 12;

template <class T>
int lane_echelon(packmat_mat   m,
                 packmat_mat * t,
                 unsigned      flags,
                 uint32_t *    pivots,
                 uint32_t *    rank,
                 uint64_t *    det,
                 void *        scratch,
                 packmat_poll  poll,
                 void *        data);

template <class T>
int lane_invert(packmat_mat  m,
                uint32_t *   perm,
                void *       scratch,
                packmat_poll poll,
                void *       data);

}    // namespace packmat

#endif    // PACKMAT_LANES_H
