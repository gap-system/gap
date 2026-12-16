/****************************************************************************
**
**  This file is part of GAP, a system for computational discrete algebra.
**
**  Copyright of GAP belongs to its developers, whose names are too numerous
**  to list here. Please refer to the COPYRIGHT file for details.
**
**  SPDX-License-Identifier: GPL-2.0-or-later
**
**  The kind EXT (ext.h): GF(p^e) as e planes of the kind of GF(p), each
**  plane a view of that kind. Additions and scalars of GF(p) make one
**  pass of the plane kind over all planes. Most other operations call
**  the plane kind's kernels plane by plane; these do not:
**
**  - Scalars s outside GF(p) multiply the vector of planes (v_0, ...,
**    v_{e-1}) by M_s, the matrix of multiplication by s over GF(p), whose
**    column j holds the coefficients of s x^j. GF2 and GF3 planes, and PK
**    planes of one unit, combine the units at one place of all planes in
**    registers, d_k = sum_j M_s[k][j] v_j; other planes go plane by
**    plane, in place by the Gauss-Jordan steps of M_s.
**  - v * M and M * v sum the products of planes a and b into the
**    coefficient of x^(a+b) on all planes at once where that pays (rows
**    that share units; v * M on wide rows over GF2 planes, e >= 4), then
**    reduce those of x^t, t >= e, by the polynomial.
**  - Inverse of at most 32 rows over GF(2^e) or GF(q), q <= 256, on cells.
**
**  Products of matrices are e^2 products of planes: the product of x^i A_i
**  and x^j B_j goes to plane i + j if i + j < e, else into a sum that is
**  reduced by the coefficients of x^(i+j).
*/

#include "ext.h"
#include "gf3.h"
#include "pk.h"

namespace packmat {

namespace {

/****************************************************************************
**
**  Planes
*/

// field_words of the plane kind, whose cpw is a power of two: a division
// only if rows share units
inline size_t
plane_words(const packmat_field * pf, uint32_t nrows, uint32_t ncols)
{
    const uint32_t cpw = pf->cpw;
    PACKMAT_ASSERT((cpw & (cpw - 1)) == 0);
    size_t units;
    if (ncols > cpw / 2)
        units = (size_t)nrows *
                ((ncols >> ctz64(cpw)) + ((ncols & (cpw - 1)) != 0));
    else if (ncols == 0 || nrows <= 1)
        units = ncols == 0 ? 0 : nrows;
    else {
        const uint32_t r = cpw / ncols;
        units = (size_t)(((uint64_t)nrows + r - 1) / r);
    }
    const size_t words = units * (pf->kind == PACKMAT_GF3 ? 2 : 1);
    PACKMAT_ASSERT(words == field_words(pf, nrows, ncols));
    return words;
}

struct Planes {
    const packmat_field * pf;    // the plane kind
    uint32_t              e;
    size_t                words;    // of a plane
    packmat_mat           m;

    explicit Planes(packmat_mat v)
        : pf(ext_plane(v.f)), e(v.f->degree),
          words((size_t)field_words(pf, v.nrows, v.ncols)), m(v)
    {
    }

    // For row operations: words by plane_words. The loops over whole
    // objects compile to fewer instructions with field_words.
    struct Row {};
    Planes(packmat_mat v, Row)
        : pf(ext_plane(v.f)), e(v.f->degree),
          words(plane_words(pf, v.nrows, v.ncols)), m(v)
    {
    }

    // v of the shape of P
    Planes(packmat_mat v, const Planes & P)
        : pf(P.pf), e(P.e), words(P.words), m(v)
    {
        PACKMAT_ASSERT(v.nrows == P.m.nrows && v.ncols == P.m.ncols);
    }

    packmat_mat operator[](uint32_t j) const
    {
        return packmat_mat_view(pf, m.w + j * words, m.nrows, m.ncols);
    }

    // All planes as one row of the plane kind, for passes over words; its
    // unused cells are those of the planes. False if it would have 2^32
    // cells or more.
    bool flat(packmat_mat & v) const
    {
        const uint64_t units =
            ((uint64_t)e * words) >> (pf->kind == PACKMAT_GF3 ? 1 : 0);
        if (units >= ((uint64_t)1 << 32) / pf->cpw)
            return false;
        v = packmat_mat_view(pf, m.w, 1, (uint32_t)(units * pf->cpw));
        return true;
    }
};

/****************************************************************************
**
**  Multiplication by a scalar outside GF(p)
*/

struct MulMat {
    uint32_t a[EXT_MAX_DEGREE][EXT_MAX_DEGREE];    // a[k][j]
};

void mul_matrix(const packmat_field * f, uint64_t s, MulMat & m)
{
    const ExtArith ar(f);
    uint32_t       d[EXT_MAX_DEGREE];
    for (uint32_t j = 0; j < ar.e; j++) {
        ar.digits(ar.mul_pow(s, j), d);
        for (uint32_t k = 0; k < ar.e; k++)
            m.a[k][j] = d[k];
    }
}

// v_k += c v_j if j != k, else v_k *= c
struct Step {
    uint8_t  k, j;
    uint32_t c;
};

struct InPlace {
    Step     step[EXT_MAX_DEGREE * (EXT_MAX_DEGREE + 1)];
    unsigned n;
};

// Gauss-Jordan elimination takes M_s to the identity by row operations
// G_1, ..., G_t, so M_s = G_1^-1 ... G_t^-1: v takes G_t^-1 first. Each
// column needs at most one row added for its pivot, one scaling and e - 1
// eliminations. s != 0.
void in_place_plan(const packmat_field * f, uint64_t s, InPlace & ip)
{
    const ExtInfo &       x = ext_info(f);
    const packmat_field & pf = x.plane;
    const uint32_t        p = x.p, e = x.e;
    MulMat                M;
    mul_matrix(f, s, M);
    Step     g[EXT_MAX_DEGREE * (EXT_MAX_DEGREE + 1)];
    unsigned t = 0;

    // row k += c row j, recorded
    auto add_row = [&](uint32_t k, uint32_t j, uint32_t c) {
        for (uint32_t col = 0; col < e; col++)
            M.a[k][col] = (M.a[k][col] + c * M.a[j][col]) % p;
        g[t].k = (uint8_t)k;
        g[t].j = (uint8_t)j;
        g[t].c = c;
        t++;
    };
    for (uint32_t c = 0; c < e; c++) {
        if (M.a[c][c] == 0) {
            uint32_t r = c + 1;
            while (M.a[r][c] == 0)
                r++;
            PACKMAT_ASSERT(r < e);
            add_row(c, r, 1);
        }
        if (M.a[c][c] != 1) {
            uint64_t inv = 0;
            mod_inv(pf, M.a[c][c], &inv);
            for (uint32_t col = 0; col < e; col++)
                M.a[c][col] = (uint32_t)(M.a[c][col] * inv % p);
            g[t].k = g[t].j = (uint8_t)c;
            g[t].c = (uint32_t)inv;
            t++;
        }
        for (uint32_t k = 0; k < e; k++)
            if (k != c && M.a[k][c] != 0)
                add_row(k, c, p - M.a[k][c]);
    }

    ip.n = 0;
    while (t-- > 0) {
        Step & h = ip.step[ip.n++];
        h = g[t];
        if (h.k == h.j) {
            uint64_t inv = 0;
            mod_inv(pf, h.c, &inv);
            h.c = (uint32_t)inv;
        }
        else {
            h.c = p - h.c;
        }
    }
}

void apply_whole(const Planes & P, const InPlace & ip)
{
    const Ops & op = ops(P.pf);
    for (unsigned t = 0; t < ip.n; t++) {
        const Step & h = ip.step[t];
        if (h.k == h.j)
            op.scale(P[h.k], P[h.k], h.c);
        else
            op.addmul(P[h.k], P[h.j], h.c);
    }
}

void apply_row(const Planes &  P,
               uint32_t        i,
               const InPlace & ip,
               uint32_t        from,
               uint32_t        to)
{
    const Ops & op = ops(P.pf);
    for (unsigned t = 0; t < ip.n; t++) {
        const Step & h = ip.step[t];
        if (h.k == h.j)
            op.scale_row(P[h.k], i, h.c, from, to);
        else
            op.addmul_row(P[h.k], i, P[h.j], i, h.c, from, to);
    }
}

inline uint32_t char_of(const packmat_field * f)
{
    return ext_info(f).p;
}

/****************************************************************************
**
**  Cells of a plane's unit, by plane kind: UW words, marks with a bit set
**  in each nonzero cell, the cell of a set bit, and cell c to get or put
*/

struct Cells1 {    // GF2
    static const unsigned UW = 1;
    static uint64_t       marks(const uint64_t * u)
    {
        return u[0];
    }
    static uint64_t diff(const uint64_t * a, const uint64_t * b)
    {
        return a[0] ^ b[0];
    }
    static unsigned cell(unsigned bit)
    {
        return bit;
    }
    static uint64_t get(const uint64_t * u, unsigned c)
    {
        return (u[0] >> c) & 1;
    }
    static void put(uint64_t * u, unsigned c, uint64_t x)
    {
        u[0] = (u[0] & ~((uint64_t)1 << c)) | x << c;
    }
};

struct Cells3 {    // GF3
    static const unsigned UW = 2;
    static uint64_t       marks(const uint64_t * u)
    {
        return u[0] | u[1];
    }
    static uint64_t diff(const uint64_t * a, const uint64_t * b)
    {
        return (a[0] ^ b[0]) | (a[1] ^ b[1]);
    }
    static unsigned cell(unsigned bit)
    {
        return bit;
    }
    static uint64_t get(const uint64_t * u, unsigned c)
    {
        return ((u[0] >> c) & 1) | (((u[1] >> c) & 1) << 1);
    }
    static void put(uint64_t * u, unsigned c, uint64_t x)
    {
        const uint64_t bit = (uint64_t)1 << c;
        u[0] = (u[0] & ~bit) | (x & 1) << c;
        u[1] = (u[1] & ~bit) | (x >> 1) << c;
    }
};

template <unsigned B>    // PK (4), M8 (8)
struct CellsB {
    static const unsigned UW = 1;
    static uint64_t       marks(const uint64_t * u)
    {
        return Cells<B>::nonzero_marks(u[0]);
    }
    static uint64_t diff(const uint64_t * a, const uint64_t * b)
    {
        return Cells<B>::nonzero_marks(a[0] ^ b[0]);
    }
    static unsigned cell(unsigned bit)
    {
        return bit / B;
    }
    static uint64_t get(const uint64_t * u, unsigned c)
    {
        return (u[0] >> (c * B)) & Cells<B>::MASK;
    }
    static void put(uint64_t * u, unsigned c, uint64_t x)
    {
        u[0] = (u[0] & ~(Cells<B>::MASK << (c * B))) | x << (c * B);
    }
};

// Cells of a nonzero in some plane (b == 0), or differing from b in some
// plane
template <class C>
uint64_t
count_cells(const uint64_t * a, const uint64_t * b, size_t words, uint32_t e)
{
    uint64_t n = 0;
    for (size_t u = 0; u < words; u += C::UW) {
        uint64_t x = 0;
        for (uint32_t j = 0; j < e; j++)
            x |= b ? C::diff(a + j * words + u, b + j * words + u)
                   : C::marks(a + j * words + u);
        n += popcount64(x);
    }
    return n;
}

uint64_t count_by_kind(packmat_mat a, const uint64_t * b)
{
    const Planes P(a);
    switch (P.pf->kind) {
    case PACKMAT_GF2:
        return count_cells<Cells1>(a.w, b, P.words, P.e);
    case PACKMAT_GF3:
        return count_cells<Cells3>(a.w, b, P.words, P.e);
    case PACKMAT_PK:
        return count_cells<CellsB<4>>(a.w, b, P.words, P.e);
    default:
        return count_cells<CellsB<8>>(a.w, b, P.words, P.e);
    }
}

// The first differing word holds the first differing cell in every
// plane, since the planes share the layout
template <class C>
int compare_cells(const packmat_field * f,
                  const uint64_t *      a,
                  const uint64_t *      b,
                  size_t                words)
{
    const uint32_t e = f->degree, p = char_of(f);
    const size_t   W = words / e;
    for (size_t u = 0; u < W; u += C::UW) {
        uint64_t x = 0;
        for (uint32_t j = 0; j < e; j++)
            x |= C::diff(a + j * W + u, b + j * W + u);
        if (x == 0)
            continue;
        const unsigned c = C::cell(ctz64(x));
        uint64_t       ca = 0, cb = 0;
        for (uint32_t j = e; j-- > 0;) {
            ca = ca * p + C::get(a + j * W + u, c);
            cb = cb * p + C::get(b + j * W + u, c);
        }
        const uint16_t * rank = rank_table(f);
        return rank[ca] < rank[cb] ? -1 : 1;
    }
    return 0;
}

/****************************************************************************
**
**  GF2, GF3 and PK planes unit by unit: a scalar combines the units at one
**  place of all planes in registers, without a call per plane. A unit is
**  a word (GF2, PK) or a pair of plane words (GF3) of CPW cells of B bits
**  in a plane word; mask m selects the bits an operation touches, and a T
**  is zero outside it.
*/

struct Unit1 {    // GF2: multiples 0 and 1
    static const unsigned UW = 1, CPW = 64, B = 1;
    struct T {
        uint64_t a;
    };
    static T load(const uint64_t * p, uint64_t m)
    {
        T x = { p[0] & m };
        return x;
    }
    // cells [lo, lo + len) of p at cell to
    static T move(const uint64_t * p, unsigned lo, uint64_t m, unsigned to)
    {
        T x = { ((p[0] >> lo) & m) << to };
        return x;
    }
    static T zero()
    {
        T x = { 0 };
        return x;
    }
    // c != 0
    static void addmul(T & y, const T & x, uint32_t)
    {
        y.a ^= x.a;
    }
    static void put(uint64_t * p, const T & y, uint64_t m)
    {
        p[0] = (p[0] & ~m) | y.a;
    }
    static void add(uint64_t * p, const T & y)
    {
        p[0] ^= y.a;
    }
};

struct Unit3 {    // GF3: multiples 0, 1 and 2 = -1, which swaps the planes
    static const unsigned UW = 2, CPW = 64, B = 1;
    struct T {
        uint64_t a, b;
    };
    static T load(const uint64_t * p, uint64_t m)
    {
        T x = { p[0] & m, p[1] & m };
        return x;
    }
    static T move(const uint64_t * p, unsigned lo, uint64_t m, unsigned to)
    {
        T x = { ((p[0] >> lo) & m) << to, ((p[1] >> lo) & m) << to };
        return x;
    }
    static T zero()
    {
        T x = { 0, 0 };
        return x;
    }
    // c = 1 or 2, without a branch: an unpredictable one costs more
    static void addmul(T & y, const T & x, uint32_t c)
    {
        const uint64_t s = (uint64_t)0 - (c >> 1);
        Gf3::add(y.a, y.b, y.a, y.b, (x.a & ~s) | (x.b & s),
                 (x.b & ~s) | (x.a & s));
    }
    static void put(uint64_t * p, const T & y, uint64_t m)
    {
        p[0] = (p[0] & ~m) | y.a;
        p[1] = (p[1] & ~m) | y.b;
    }
    static void add(uint64_t * p, const T & y)
    {
        Gf3::add(p[0], p[1], p[0], p[1], y.a, y.b);
    }
};

struct UnitPk {    // PK: the cells of a T are below p; Mul adds them
    static const unsigned UW = 1, CPW = 16, B = 4;
    struct T {
        uint64_t a;
    };
    static T load(const uint64_t * p, uint64_t m)
    {
        T x = { p[0] & m };
        return x;
    }
    static T move(const uint64_t * p, unsigned lo, uint64_t m, unsigned to)
    {
        T x = { ((p[0] >> lo) & m) << to };
        return x;
    }
    static T zero()
    {
        T x = { 0 };
        return x;
    }
    static void put(uint64_t * p, const T & y, uint64_t m)
    {
        p[0] = (p[0] & ~m) | y.a;
    }
};

// Units of cells [from, to) of row i of a plane with ncols columns, U::CPW
// cells a unit: unit u0 with mask m0 to unit u1 with mask m1; a single unit
// at bit shift if rows share units
template <class U>
struct RowUnits {
    size_t   u0, u1;
    uint64_t m0, m1;
    unsigned shift;
    bool     shared;

    RowUnits(uint32_t ncols, uint32_t i, uint32_t from, uint32_t to)
    {
        const unsigned CPW = U::CPW, B = U::B;
        const uint32_t r = layout_rpw(CPW, ncols);
        shared = r > 1;
        if (shared) {
            u0 = u1 = i / r;
            shift = (i % r) * ncols * B;
            m0 = m1 = bit_range(shift + from * B, shift + to * B);
            return;
        }
        const size_t base = (size_t)i * layout_stride(CPW, ncols);
        shift = 0;
        u0 = base + from / CPW;
        u1 = base + (to - 1) / CPW;
        m0 = ~(uint64_t)0 << (from % CPW * B);
        m1 = ~(uint64_t)0 >> (64 - ((to - 1) % CPW + 1) * B);
        if (u0 == u1)
            m0 = m1 = m0 & m1;
    }

    uint64_t mask(size_t u) const
    {
        return u == u0 ? m0 : u == u1 ? m1 : ~(uint64_t)0;
    }
};

// The 8 x 8 bit matrix with row r in byte r, transposed
inline uint64_t transpose8(uint64_t x)
{
    uint64_t t = (x ^ (x >> 7)) & 0x00AA00AA00AA00AAull;
    x ^= t ^ (t << 7);
    t = (x ^ (x >> 14)) & 0x0000CCCC0000CCCCull;
    x ^= t ^ (t << 14);
    t = (x ^ (x >> 28)) & 0x00000000F0F0F0F0ull;
    return x ^ t ^ (t << 28);
}

// The unit kernels inline into their loops, where a call per unit costs
// as much as the unit
#if defined(__GNUC__)
#define EXT_INLINE inline __attribute__((always_inline))
#define EXT_NOINLINE __attribute__((noinline))
#else
#define EXT_INLINE inline
#define EXT_NOINLINE
#endif

// Multiplication by s on GF2 planes: plane k of s v is the sum of the
// planes j of v that row[k] has bit j for. Column j of M_s is s x^j =
// exp[log s + j]. s != 0; s = 1 gives the identity.
struct BitMul {
    typedef Unit1 U;
    uint32_t      e;
    uint32_t      row[EXT_MAX_DEGREE];
    // with masks: mask[k][j] all ones iff row k has bit j
    bool     masks;
    uint64_t mask[8][8];

    // with masks if wanted, for e <= 3 and e = 8
    BitMul(const packmat_field * f, uint64_t s, bool want_masks)
    {
        const ExtArith ar(f);
        e = ar.e;
        masks = want_masks && (e <= 3 || e == 8);
        uint32_t l = ar.log[s];
        if (e <= 8) {
            // column j in byte j, transposed
            uint64_t x = 0;
            for (uint32_t j = 0; j < e; j++) {
                x |= (uint64_t)ar.exp[l] << (8 * j);
                l = l + 1 == ar.q1 ? 0 : l + 1;
            }
            x = transpose8(x);
            for (uint32_t k = 0; k < e; k++) {
                row[k] = (uint32_t)(x >> (8 * k)) & 0xff;
                for (uint32_t j = 0; j < e && masks; j++)
                    mask[k][j] = 0 - (uint64_t)((row[k] >> j) & 1);
            }
            return;
        }
        for (uint32_t k = 0; k < e; k++)
            row[k] = 0;
        for (uint32_t j = 0; j < e; j++) {
            const uint32_t c = ar.exp[l];
            for (uint32_t k = 0; k < e; k++)
                row[k] |= ((c >> k) & 1) << j;
            l = l + 1 == ar.q1 ? 0 : l + 1;
        }
    }

    // y_k = sum of the x_j of row k, through tables of all sums of the
    // planes NB g, ..., NB g + NB - 1, those from e on zero; FULL if e is
    // G NB. The tables are filled in Gray code order, each entry the last
    // one plus one plane, so that no entry is read back while filling.
    template <unsigned G, unsigned NB, bool FULL>
    EXT_INLINE void apply_t(const U::T * x, U::T * y) const
    {
        uint64_t t[G][1 << NB];
        for (unsigned g = 0; g < G; g++) {
            uint64_t v = 0;
            t[g][0] = 0;
            for (unsigned i = 1; i < (1u << NB); i++) {
                const unsigned j = NB * g + ctz64(i);
                v ^= FULL || j < e ? x[j].a : 0;
                t[g][i ^ (i >> 1)] = v;
            }
        }
        for (uint32_t k = 0; k < e; k++) {
            uint64_t z = 0;
            for (unsigned g = 0; g < G; g++)
                z ^= t[g][(row[k] >> (NB * g)) & ((1u << NB) - 1)];
            y[k].a = z;
        }
    }

    // e = E without masks: each row's bits as masks, in registers; no
    // table, whose entries a lookup would read back at once
    template <unsigned E>
    EXT_INLINE void apply_r(const U::T * x, U::T * y) const
    {
        for (uint32_t k = 0; k < E; k++) {
            uint64_t z = 0;
            for (uint32_t j = 0; j < E; j++)
                z ^= x[j].a & (0 - (uint64_t)((row[k] >> j) & 1));
            y[k].a = z;
        }
    }

    // e = E: through the masks, in registers. A table per unit is fewer
    // operations, but each unit rewrites it, and its loads may wait: over
    // more than one unit the masks pay.
    template <unsigned E>
    EXT_INLINE void apply_m(const U::T * x, U::T * y) const
    {
        for (uint32_t k = 0; k < E; k++) {
            uint64_t z = 0;
            for (uint32_t j = 0; j < E; j++)
                z ^= x[j].a & mask[k][j];
            y[k].a = z;
        }
    }

    EXT_INLINE void apply(const U::T * x, U::T * y) const
    {
        switch (e) {
        case 2:
            if (masks)
                apply_m<2>(x, y);
            else
                apply_r<2>(x, y);
            return;
        case 3:
            if (masks)
                apply_m<3>(x, y);
            else
                apply_r<3>(x, y);
            return;
        case 4:
            apply_t<1, 4, true>(x, y);
            return;
        case 8:
            if (masks)
                apply_m<8>(x, y);
            else
                apply_t<2, 4, true>(x, y);
            return;
        default:
            if (e < 8)
                apply_t<2, 4, false>(x, y);
            else if (e <= 12)
                apply_t<3, 4, false>(x, y);
            else
                apply_t<4, 4, false>(x, y);
        }
    }

    static void add(uint64_t * p, const U::T & y)
    {
        U::add(p, y);
    }
};

// BitMul through its masks at e = E, for loops over units: the masks are
// locals and the loop has no switch on e
template <unsigned E>
struct BitMasks {
    typedef Unit1         U;
    static const uint32_t e = E;
    uint64_t              mask[E][E];

    explicit BitMasks(const BitMul & B)
    {
        for (uint32_t k = 0; k < E; k++)
            for (uint32_t j = 0; j < E; j++)
                mask[k][j] = B.mask[k][j];
    }

    EXT_INLINE void apply(const U::T * x, U::T * y) const
    {
        for (uint32_t k = 0; k < E; k++) {
            uint64_t z = 0;
            for (uint32_t j = 0; j < E; j++)
                z ^= x[j].a & mask[k][j];
            y[k].a = z;
        }
    }

    static void add(uint64_t * p, const U::T & y)
    {
        U::add(p, y);
    }
};

template <unsigned E>
const uint32_t BitMasks<E>::e;

// op of B's masks at e = 2, 3, 8; out of line, so that the callers keep
// their frames for the paths without masks
template <class Op>
EXT_NOINLINE void with_bit_masks(const BitMul & B, const Op & op)
{
    switch (B.e) {
    case 2:
        op(BitMasks<2>(B));
        return;
    case 3:
        op(BitMasks<3>(B));
        return;
    default:
        op(BitMasks<8>(B));
    }
}


// PK planes: the multiples 0, ..., p - 1 of each x_j, then each y_k the
// sum of the multiples M_s[k][j] of the x_j, without a branch
struct PkMul {
    typedef UnitPk U;
    uint32_t       e, p;
    uint64_t       P;    // p in each cell
    uint8_t        a[EXT_MAX_DEGREE][EXT_MAX_DEGREE];

    PkMul(const packmat_field * f, uint64_t s)
        : e(f->degree), p(ext_info(f).p), P(Pk::ps(*ext_plane(f)))
    {
        MulMat M;
        mul_matrix(f, s, M);
        init(M);
    }

    // M = M_s
    PkMul(const packmat_field * f, const MulMat & M)
        : e(f->degree), p(ext_info(f).p), P(Pk::ps(*ext_plane(f)))
    {
        init(M);
    }

    void init(const MulMat & M)
    {
        for (uint32_t k = 0; k < e; k++)
            for (uint32_t j = 0; j < e; j++)
                a[k][j] = (uint8_t)M.a[k][j];
    }

    EXT_INLINE void apply(const U::T * x, U::T * y) const
    {
        uint64_t mul[EXT_MAX_DEGREE][8];
        for (uint32_t j = 0; j < e; j++) {
            mul[j][0] = 0;
            mul[j][1] = x[j].a;
            for (uint32_t c = 2; c < p; c++)
                mul[j][c] = Pk::reduce(mul[j][c - 1] + x[j].a, P);
        }
        for (uint32_t k = 0; k < e; k++) {
            uint64_t z = mul[0][a[k][0]];
            for (uint32_t j = 1; j < e; j++)
                z = Pk::reduce(z + mul[j][a[k][j]], P);
            y[k].a = z;
        }
    }

    void add(uint64_t * w, const U::T & y) const
    {
        w[0] = Pk::reduce(w[0] + y.a, P);
    }
};

// PK planes take their units for rows of one unit, and for objects of one
// unit; wider ones are faster plane by plane
inline bool pk_units(const Planes & P)
{
    return P.pf->kind == PACKMAT_PK && P.m.ncols <= UnitPk::CPW;
}

inline bool pk_unit(const Planes & P)
{
    return P.pf->kind == PACKMAT_PK && P.words == 1;
}

// Units at word w of planes of `words` words: d = M a in the cells of m;
// d may be a
template <class Mul>
EXT_INLINE void unit_set(uint64_t *       d,
                         const uint64_t * a,
                         size_t           words,
                         const Mul &      M,
                         size_t           w,
                         uint64_t         m)
{
    typedef typename Mul::U U;
    typename U::T           x[EXT_MAX_DEGREE], y[EXT_MAX_DEGREE];
    for (uint32_t j = 0; j < M.e; j++)
        x[j] = U::load(a + j * words + w, m);
    M.apply(x, y);
    for (uint32_t k = 0; k < M.e; k++)
        U::put(d + k * words + w, y[k], m);
}

// Units at word w of planes of `words` words: d += M x
template <class Mul>
EXT_INLINE void unit_add(uint64_t *                 d,
                         size_t                     words,
                         const Mul &                M,
                         size_t                     w,
                         const typename Mul::U::T * x)
{
    typedef typename Mul::U U;
    typename U::T           y[EXT_MAX_DEGREE];
    M.apply(x, y);
    for (uint32_t k = 0; k < M.e; k++)
        M.add(d + k * words + w, y[k]);
}

// d = M a over whole objects; d may be a
template <class Mul>
void units_scale(const Planes & D, const Planes & A, const Mul & M)
{
    uint64_t * const       d = D.m.w;
    const uint64_t * const a = A.m.w;
    const size_t           words = D.words;
    for (size_t w = 0; w < words; w += Mul::U::UW)
        unit_set(d, a, words, M, w, ~(uint64_t)0);
}

// d += M a over whole objects; d is not a
template <class Mul>
void units_addmul(const Planes & D, const Planes & A, const Mul & M)
{
    typedef typename Mul::U U;
    typename U::T           x[EXT_MAX_DEGREE];
    uint64_t * const        d = D.m.w;
    const uint64_t * const  a = A.m.w;
    const size_t            words = D.words;
    for (size_t w = 0; w < words; w += U::UW) {
        for (uint32_t j = 0; j < M.e; j++)
            x[j] = U::load(a + j * words + w, ~(uint64_t)0);
        unit_add(d, words, M, w, x);
    }
}

// Cells [from, to) of row i of m = M times them
template <class Mul>
void units_scale_row(
    const Planes & P, uint32_t i, const Mul & M, uint32_t from, uint32_t to)
{
    const RowUnits<typename Mul::U> r(P.m.ncols, i, from, to);
    uint64_t * const                p = P.m.w;
    const size_t                    words = P.words;
    for (size_t u = r.u0; u <= r.u1; u++)
        unit_set(p, p, words, M, u * Mul::U::UW, r.mask(u));
}

// Cells [from, to) of row i of d += M times those of row j of a; the rows
// differ if d is a
template <class Mul>
void units_addmul_row(const Planes & D,
                      uint32_t       i,
                      const Planes & A,
                      uint32_t       j,
                      const Mul &    M,
                      uint32_t       from,
                      uint32_t       to)
{
    typedef typename Mul::U U;
    typename U::T           x[EXT_MAX_DEGREE];
    const RowUnits<U>       rd(D.m.ncols, i, from, to);
    if (rd.shared) {
        const RowUnits<U> ra(A.m.ncols, j, from, to);
        const uint64_t    m = bit_range(from * U::B, to * U::B);
        for (uint32_t t = 0; t < M.e; t++)
            x[t] = U::move(A.m.w + t * A.words + ra.u0 * U::UW, ra.shift, m,
                           rd.shift);
        unit_add(D.m.w, D.words, M, rd.u0 * U::UW, x);
        return;
    }
    const RowUnits<U>      ra(A.m.ncols, j, from, to);
    uint64_t * const       d = D.m.w;
    const uint64_t * const a = A.m.w;
    const size_t           dwords = D.words, awords = A.words;
    for (size_t u = rd.u0, v = ra.u0; u <= rd.u1; u++, v++) {
        const uint64_t m = rd.mask(u);
        for (uint32_t t = 0; t < M.e; t++)
            x[t] = U::load(a + t * awords + v * U::UW, m);
        unit_add(d, dwords, M, u * U::UW, x);
    }
}

// The loops above as operands of with_bit_masks. They copy the planes: a
// reference would let the callers' planes escape, and GAP builds with
// -fno-strict-aliasing, so every store would make them reload them.
struct UnitsScale {
    const Planes D, A;
    template <class Mul>
    void operator()(const Mul & M) const
    {
        units_scale(D, A, M);
    }
};

struct UnitsAddmul {
    const Planes D, A;
    template <class Mul>
    void operator()(const Mul & M) const
    {
        units_addmul(D, A, M);
    }
};

struct UnitsScaleRow {
    const Planes P;
    uint32_t     i, from, to;
    template <class Mul>
    void operator()(const Mul & M) const
    {
        units_scale_row(P, i, M, from, to);
    }
};

struct UnitsAddmulRow {
    const Planes D, A;
    uint32_t     i, j, from, to;
    template <class Mul>
    void operator()(const Mul & M) const
    {
        units_addmul_row(D, i, A, j, M, from, to);
    }
};

/****************************************************************************
**
**  GF3 planes, and GF2 planes that bit_mul leaves: the nonzero entries of
**  M_s by row, M[k][j[k][t]] = c[k][t] for t < n[k], each row of the
**  result summed and stored in turn
*/

struct Sparse {
    uint8_t n[EXT_MAX_DEGREE];
    uint8_t j[EXT_MAX_DEGREE][EXT_MAX_DEGREE];
    uint8_t c[EXT_MAX_DEGREE][EXT_MAX_DEGREE];

    // without a branch on the entries, which are random in elimination
    Sparse(const packmat_field * f, uint64_t s)
    {
        MulMat M;
        mul_matrix(f, s, M);
        init(M, f->degree);
    }

    Sparse(const MulMat & M, uint32_t e)
    {
        init(M, e);
    }

    void init(const MulMat & M, uint32_t e)
    {
        for (uint32_t k = 0; k < e; k++) {
            unsigned t = 0;
            for (uint32_t i = 0; i < e; i++) {
                j[k][t] = (uint8_t)i;
                c[k][t] = (uint8_t)M.a[k][i];
                t += M.a[k][i] != 0;
            }
            n[k] = (uint8_t)t;
        }
    }
};

// Units at word w of planes of `words` words: d_k = sum_j M[k][j] a_j in
// the cells of m; d may be a
template <class U>
void sparse_set(uint64_t *       d,
                const uint64_t * a,
                size_t           words,
                uint32_t         e,
                const Sparse &   M,
                size_t           w,
                uint64_t         m)
{
    typename U::T x[EXT_MAX_DEGREE];
    for (uint32_t j = 0; j < e; j++)
        x[j] = U::load(a + j * words + w, m);
    for (uint32_t k = 0; k < e; k++) {
        typename U::T y = U::zero();
        for (uint32_t t = 0; t < M.n[k]; t++)
            U::addmul(y, x[M.j[k][t]], M.c[k][t]);
        U::put(d + k * words + w, y, m);
    }
}

// Units at word w of planes of `words` words: d_k += sum_j M[k][j] x_j
template <class U>
void sparse_add(uint64_t *            d,
                size_t                words,
                uint32_t              e,
                const Sparse &        M,
                size_t                w,
                const typename U::T * x)
{
    for (uint32_t k = 0; k < e; k++) {
        if (M.n[k] == 0)
            continue;
        typename U::T y = U::zero();
        for (uint32_t t = 0; t < M.n[k]; t++)
            U::addmul(y, x[M.j[k][t]], M.c[k][t]);
        U::add(d + k * words + w, y);
    }
}

// d = M a over whole objects; d may be a
template <class U>
void sparse_scale(const Planes & D, const Planes & A, const Sparse & M)
{
    uint64_t * const       d = D.m.w;
    const uint64_t * const a = A.m.w;
    const size_t           words = D.words;
    const uint32_t         e = D.e;
    for (size_t w = 0; w < words; w += U::UW)
        sparse_set<U>(d, a, words, e, M, w, ~(uint64_t)0);
}

// d += M a over whole objects; d is not a
template <class U>
void sparse_addmul(const Planes & D, const Planes & A, const Sparse & M)
{
    typename U::T          x[EXT_MAX_DEGREE];
    uint64_t * const       d = D.m.w;
    const uint64_t * const a = A.m.w;
    const size_t           words = D.words;
    const uint32_t         e = D.e;
    for (size_t w = 0; w < words; w += U::UW) {
        for (uint32_t j = 0; j < e; j++)
            x[j] = U::load(a + j * words + w, ~(uint64_t)0);
        sparse_add<U>(d, words, e, M, w, x);
    }
}

// Cells [from, to) of row i of m = M times them
template <class U>
void sparse_scale_row(const Planes & P,
                      uint32_t       i,
                      const Sparse & M,
                      uint32_t       from,
                      uint32_t       to)
{
    const RowUnits<U> r(P.m.ncols, i, from, to);
    uint64_t * const  p = P.m.w;
    const size_t      words = P.words;
    const uint32_t    e = P.e;
    for (size_t u = r.u0; u <= r.u1; u++)
        sparse_set<U>(p, p, words, e, M, u * U::UW, r.mask(u));
}

// Cells [from, to) of row i of d += M times those of row j of a; the rows
// differ if d is a
template <class U>
void sparse_addmul_row(const Planes & D,
                       uint32_t       i,
                       const Planes & A,
                       uint32_t       j,
                       const Sparse & M,
                       uint32_t       from,
                       uint32_t       to)
{
    typename U::T     x[EXT_MAX_DEGREE];
    const RowUnits<U> rd(D.m.ncols, i, from, to);
    if (rd.shared) {
        const RowUnits<U> ra(A.m.ncols, j, from, to);
        const uint64_t    m = bit_range(from, to);
        for (uint32_t t = 0; t < A.e; t++)
            x[t] = U::move(A.m.w + t * A.words + ra.u0 * U::UW, ra.shift, m,
                           rd.shift);
        sparse_add<U>(D.m.w, D.words, D.e, M, rd.u0 * U::UW, x);
        return;
    }
    const RowUnits<U>      ra(A.m.ncols, j, from, to);
    uint64_t * const       d = D.m.w;
    const uint64_t * const a = A.m.w;
    const size_t           dwords = D.words, awords = A.words;
    const uint32_t         e = D.e;
    for (size_t u = rd.u0, v = ra.u0; u <= rd.u1; u++, v++) {
        const uint64_t m = rd.mask(u);
        for (uint32_t t = 0; t < e; t++)
            x[t] = U::load(a + t * awords + v * U::UW, m);
        sparse_add<U>(d, dwords, e, M, u * U::UW, x);
    }
}

// GF2 planes over `units` units take BitMul for e <= 3, for e = 4 and 8
// up to 16 units (rows of up to 1024 cells), for other e on one unit;
// else the sparse rows, whose setup costs more and whose units less
inline bool bit_mul(uint32_t e, uint64_t units)
{
    return e <= 3 || units <= 1 || ((e == 4 || e == 8) && units <= 16);
}

// Units of 64 cells that cells [from, to) of a row touch, from < to
inline uint32_t row_units(uint32_t from, uint32_t to)
{
    return (to - 1) / 64 - from / 64 + 1;
}

/****************************************************************************
**
**  Kernels
*/

// matrix.cc calls ext_mat_get and ext_mat_set instead, with dimensions
uint64_t
no_get(const packmat_field *, const uint64_t *, uint32_t, uint32_t, uint32_t)
{
    PACKMAT_ASSERT(0);
    return 0;
}

void no_set(
    const packmat_field *, uint64_t *, uint32_t, uint32_t, uint32_t, uint64_t)
{
    PACKMAT_ASSERT(0);
}

uint64_t no_vec_get(const packmat_field *, const uint64_t *, uint32_t)
{
    PACKMAT_ASSERT(0);
    return 0;
}

void no_vec_set(const packmat_field *, uint64_t *, uint32_t, uint64_t)
{
    PACKMAT_ASSERT(0);
}

void identity(const packmat_field * f,
              uint64_t *            m,
              uint32_t              nrows,
              uint32_t              ncols)
{
    const Planes P(packmat_mat_view(f, m, nrows, ncols));
    packmat_zero(P.m);
    packmat_identity(P[0]);
}

int is_identity(const packmat_field * f,
                const uint64_t *      m,
                uint32_t              nrows,
                uint32_t              ncols)
{
    const Planes P(
        packmat_mat_view(f, const_cast<uint64_t *>(m), nrows, ncols));
    if (!packmat_is_identity(P[0]))
        return 0;
    for (uint32_t j = 1; j < P.e; j++)
        if (!packmat_is_zero(P[j]))
            return 0;
    return 1;
}

int compare(const packmat_field * f,
            const uint64_t *      a,
            const uint64_t *      b,
            size_t                words)
{
    switch (ext_plane(f)->kind) {
    case PACKMAT_GF2:
        return compare_cells<Cells1>(f, a, b, words);
    case PACKMAT_GF3:
        return compare_cells<Cells3>(f, a, b, words);
    case PACKMAT_PK:
        return compare_cells<CellsB<4>>(f, a, b, words);
    default:
        return compare_cells<CellsB<8>>(f, a, b, words);
    }
}

int check(const packmat_field * f,
          const uint64_t *      m,
          uint32_t              nrows,
          uint32_t              ncols)
{
    const Planes P(
        packmat_mat_view(f, const_cast<uint64_t *>(m), nrows, ncols));
    for (uint32_t j = 0; j < P.e; j++)
        if (!packmat_check_invariants(P[j]))
            return 0;
    return 1;
}

/****************************************************************************
**
**  Whole objects
*/

// Additive operations and scalars of GF(p) act on the words of all planes
// alike: one pass of the plane kind over them, or a pass per plane if they
// are too many for one row
void add(packmat_mat d, packmat_mat a, packmat_mat b)
{
    const Planes D(d), A(a, D), B(b, D);
    const Ops &  op = ops(D.pf);
    packmat_mat  fd, fa, fb;
    if (D.flat(fd) && A.flat(fa) && B.flat(fb)) {
        op.add(fd, fa, fb);
        return;
    }
    for (uint32_t j = 0; j < D.e; j++)
        op.add(D[j], A[j], B[j]);
}

void sub(packmat_mat d, packmat_mat a, packmat_mat b)
{
    const Planes D(d), A(a, D), B(b, D);
    const Ops &  op = ops(D.pf);
    packmat_mat  fd, fa, fb;
    if (D.flat(fd) && A.flat(fa) && B.flat(fb)) {
        op.sub(fd, fa, fb);
        return;
    }
    for (uint32_t j = 0; j < D.e; j++)
        op.sub(D[j], A[j], B[j]);
}

void neg(packmat_mat d, packmat_mat a)
{
    const Planes D(d), A(a, D);
    const Ops &  op = ops(D.pf);
    packmat_mat  fd, fa;
    if (D.flat(fd) && A.flat(fa)) {
        op.neg(fd, fa);
        return;
    }
    for (uint32_t j = 0; j < D.e; j++)
        op.neg(D[j], A[j]);
}

void scale(packmat_mat d, packmat_mat a, uint64_t s);

// d += s a; d may be a
void addmul(packmat_mat d, packmat_mat a, uint64_t s)
{
    if (s == 0)
        return;
    if (d.w == a.w) {
        scale(d, d, ExtArith(d.f).add(1, s));
        return;
    }
    const Planes D(d), A(a, D);
    const Ops &  op = ops(D.pf);
    if (s < char_of(d.f)) {
        packmat_mat fd, fa;
        if (D.flat(fd) && A.flat(fa)) {
            op.addmul(fd, fa, s);
            return;
        }
        for (uint32_t j = 0; j < D.e; j++)
            op.addmul(D[j], A[j], s);
        return;
    }
    if (D.pf->kind == PACKMAT_GF2 && bit_mul(D.e, D.words)) {
        const BitMul B(d.f, s, D.words > 1);
        if (B.masks)
            with_bit_masks(B, UnitsAddmul{ D, A });
        else
            units_addmul(D, A, B);
        return;
    }
    if (D.pf->kind == PACKMAT_GF2) {
        sparse_addmul<Unit1>(D, A, Sparse(d.f, s));
        return;
    }
    if (D.pf->kind == PACKMAT_GF3) {
        sparse_addmul<Unit3>(D, A, Sparse(d.f, s));
        return;
    }
    if (pk_unit(D)) {
        units_addmul(D, A, PkMul(d.f, s));
        return;
    }
    MulMat M;
    mul_matrix(d.f, s, M);
    for (uint32_t k = 0; k < D.e; k++)
        for (uint32_t j = 0; j < D.e; j++)
            if (M.a[k][j])
                op.addmul(D[k], A[j], M.a[k][j]);
}

void scale(packmat_mat d, packmat_mat a, uint64_t s)
{
    const Planes D(d), A(a, D);
    if (s < char_of(d.f)) {
        const Ops & op = ops(D.pf);
        packmat_mat fd, fa;
        if (D.flat(fd) && A.flat(fa)) {
            op.scale(fd, fa, s);
            return;
        }
        for (uint32_t j = 0; j < D.e; j++)
            op.scale(D[j], A[j], s);
        return;
    }
    if (D.pf->kind == PACKMAT_GF2 && bit_mul(D.e, D.words)) {
        const BitMul B(d.f, s, D.e <= 3 || D.words > 1);
        if (B.masks)
            with_bit_masks(B, UnitsScale{ D, A });
        else
            units_scale(D, A, B);
        return;
    }
    if (D.pf->kind == PACKMAT_GF2) {
        sparse_scale<Unit1>(D, A, Sparse(d.f, s));
        return;
    }
    if (D.pf->kind == PACKMAT_GF3) {
        sparse_scale<Unit3>(D, A, Sparse(d.f, s));
        return;
    }
    if (pk_unit(D)) {
        units_scale(D, A, PkMul(d.f, s));
        return;
    }
    if (d.w != a.w) {
        packmat_zero(d);
        addmul(d, a, s);
        return;
    }
    InPlace ip;
    in_place_plan(d.f, s, ip);
    apply_whole(D, ip);
}

uint64_t weight(packmat_mat m)
{
    return count_by_kind(m, 0);
}

uint64_t distance(packmat_mat a, packmat_mat b)
{
    return count_by_kind(a, b.w);
}

// sum over t of (sum over i + j = t of a_i . b_j) x^t
uint64_t dot(packmat_mat a, packmat_mat b)
{
    const Planes   A(a), B(b);
    const Ops &    op = ops(A.pf);
    const ExtArith ar(a.f);
    const uint32_t e = A.e, p = ar.p;
    uint64_t       coef[EXT_MAX_DEGREE] = { 0 };
    for (uint32_t t = 0; t + 1 < 2 * e; t++) {
        uint64_t s = 0;
        for (uint32_t i = t < e ? 0 : t - e + 1; i <= t && i < e; i++)
            s += op.dot(A[i], B[t - i]);
        s %= p;
        if (s == 0)
            continue;
        if (t < e) {
            coef[t] += s;
            continue;
        }
        uint32_t r[EXT_MAX_DEGREE];
        ar.digits(ar.exp[t], r);
        for (uint32_t k = 0; k < e; k++)
            coef[k] = (coef[k] + s * r[k]) % p;
    }
    uint32_t d[EXT_MAX_DEGREE];
    for (uint32_t k = 0; k < e; k++)
        d[k] = (uint32_t)(coef[k] % p);
    return ar.index(d);
}

/****************************************************************************
**
**  Rows and columns
*/

// Out of line: PkMul's frame would cost the other routes of scale_row and
// addmul_row instructions
EXT_NOINLINE void pk_scale_row(
    const Planes & P, uint32_t i, uint64_t s, uint32_t from, uint32_t to)
{
    units_scale_row(P, i, PkMul(P.m.f, s), from, to);
}

// M = M_s
EXT_NOINLINE void pk_addmul_row(const Planes & D,
                                uint32_t       i,
                                const Planes & A,
                                uint32_t       j,
                                const MulMat & M,
                                uint32_t       from,
                                uint32_t       to)
{
    units_addmul_row(D, i, A, j, PkMul(D.m.f, M), from, to);
}

// GF2 planes through BitMul where bit_mul says so; else scalars of GF(p)
// plane by plane, others through the sparse rows of GF2 and GF3 planes and
// the units of PK planes of short rows, else plane by plane, in place by
// the Gauss-Jordan steps of M_s
void scale_row(
    packmat_mat m, uint32_t i, uint64_t s, uint32_t from, uint32_t to)
{
    if (from >= to || s == 1)
        return;
    const Planes P(m, Planes::Row());
    if (s != 0 && P.pf->kind == PACKMAT_GF2 &&
        bit_mul(P.e, row_units(from, to))) {
        const BitMul B(m.f, s, to - from > 64);
        if (B.masks)
            with_bit_masks(B, UnitsScaleRow{ P, i, from, to });
        else
            units_scale_row(P, i, B, from, to);
        return;
    }
    if (s < char_of(m.f)) {
        const Ops & op = ops(P.pf);
        for (uint32_t j = 0; j < P.e; j++)
            op.scale_row(P[j], i, s, from, to);
        return;
    }
    if (P.pf->kind == PACKMAT_GF2 || P.pf->kind == PACKMAT_GF3) {
        MulMat M;
        mul_matrix(m.f, s, M);
        const Sparse S(M, P.e);
        if (P.pf->kind == PACKMAT_GF2)
            sparse_scale_row<Unit1>(P, i, S, from, to);
        else
            sparse_scale_row<Unit3>(P, i, S, from, to);
        return;
    }
    if (pk_units(P)) {
        pk_scale_row(P, i, s, from, to);
        return;
    }
    InPlace ip;
    in_place_plan(m.f, s, ip);
    apply_row(P, i, ip, from, to);
}

// Row j of a is read only, unless it is row i of d
void addmul_row(packmat_mat d,
                uint32_t    i,
                packmat_mat a,
                uint32_t    j,
                uint64_t    s,
                uint32_t    from,
                uint32_t    to)
{
    if (from >= to || s == 0)
        return;
    if (d.w == a.w && i == j) {
        scale_row(d, i, ExtArith(d.f).add(1, s), from, to);
        return;
    }
    const Planes D(d, Planes::Row()), A(a, Planes::Row());
    if (D.pf->kind == PACKMAT_GF2 && bit_mul(D.e, row_units(from, to))) {
        const BitMul B(d.f, s, to - from > 64);
        if (B.masks)
            with_bit_masks(B, UnitsAddmulRow{ D, A, i, j, from, to });
        else
            units_addmul_row(D, i, A, j, B, from, to);
        return;
    }
    const Ops & op = ops(D.pf);
    if (s < char_of(d.f)) {
        for (uint32_t t = 0; t < D.e; t++)
            op.addmul_row(D[t], i, A[t], j, s, from, to);
        return;
    }
    MulMat M;
    mul_matrix(d.f, s, M);
    if (D.pf->kind == PACKMAT_GF2) {
        const Sparse S(M, D.e);
        sparse_addmul_row<Unit1>(D, i, A, j, S, from, to);
        return;
    }
    if (D.pf->kind == PACKMAT_GF3) {
        const Sparse S(M, D.e);
        sparse_addmul_row<Unit3>(D, i, A, j, S, from, to);
        return;
    }
    if (pk_units(D)) {
        pk_addmul_row(D, i, A, j, M, from, to);
        return;
    }
    for (uint32_t k = 0; k < D.e; k++)
        for (uint32_t t = 0; t < D.e; t++)
            if (M.a[k][t])
                op.addmul_row(D[k], i, A[t], j, M.a[k][t], from, to);
}

int normalize(packmat_mat v);

uint32_t position_nonzero_in_row(packmat_mat m, uint32_t i, uint32_t from)
{
    const Planes P(m);
    const Ops &  op = ops(P.pf);
    uint32_t     pos = m.ncols;
    for (uint32_t j = 0; j < P.e; j++) {
        const uint32_t x = op.position_nonzero_in_row(P[j], i, from);
        pos = x < pos ? x : pos;
    }
    return pos;
}

uint32_t position_last_nonzero_in_row(packmat_mat m, uint32_t i)
{
    const Planes P(m);
    const Ops &  op = ops(P.pf);
    uint32_t     end = 0;
    for (uint32_t j = 0; j < P.e; j++) {
        const uint32_t x = op.position_last_nonzero_in_row(P[j], i);
        end = x > end ? x : end;
    }
    return end;
}

int normalize(packmat_mat v)
{
    const uint32_t pos = position_nonzero_in_row(v, 0, 0);
    if (pos == v.ncols)
        return PACKMAT_ZERO;
    const uint64_t inv = ExtArith(v.f).inv(ext_mat_get(v, 0, pos));
    scale_row(v, 0, inv, pos, v.ncols);
    return PACKMAT_OK;
}

void swap_rows(packmat_mat m, uint32_t i, uint32_t j)
{
    const Planes P(m);
    const Ops &  op = ops(P.pf);
    for (uint32_t t = 0; t < P.e; t++)
        op.swap_rows(P[t], i, j);
}

void swap_cols(packmat_mat m, uint32_t i, uint32_t j)
{
    const Planes P(m);
    const Ops &  op = ops(P.pf);
    for (uint32_t t = 0; t < P.e; t++)
        op.swap_cols(P[t], i, j);
}

// Outside GF(p) cell by cell, as the plane kinds do
void mult_col(packmat_mat m, uint32_t i, uint64_t s)
{
    if (s == 1)
        return;
    const Planes P(m);
    if (s < char_of(m.f)) {
        const Ops & op = ops(P.pf);
        for (uint32_t t = 0; t < P.e; t++)
            op.mult_col(P[t], i, s);
        return;
    }
    const ExtArith ar(m.f);
    for (uint32_t r = 0; r < m.nrows; r++)
        ext_mat_set(m, r, i, ar.mul(ext_mat_get(m, r, i), s));
}

void add_cols(packmat_mat m, uint32_t i, uint32_t j, uint64_t s)
{
    if (s == 0)
        return;
    const ExtArith ar(m.f);
    if (i == j) {
        mult_col(m, i, ar.add(1, s));
        return;
    }
    const Planes P(m);
    if (s < ar.p) {
        const Ops & op = ops(P.pf);
        for (uint32_t t = 0; t < P.e; t++)
            op.add_cols(P[t], i, j, s);
        return;
    }
    for (uint32_t r = 0; r < m.nrows; r++)
        ext_mat_set(
            m, r, i,
            ar.add(ext_mat_get(m, r, i), ar.mul(ext_mat_get(m, r, j), s)));
}

/****************************************************************************
**
**  Copies
*/

void copy_row(packmat_mat d, uint32_t i, packmat_mat a, uint32_t j)
{
    const Planes D(d), A(a);
    const Ops &  op = ops(D.pf);
    for (uint32_t t = 0; t < D.e; t++)
        op.copy_row(D[t], i, A[t], j);
}

void copy_submatrix(packmat_mat   d,
                    packmat_mat   a,
                    packmat_index drows,
                    packmat_index srows,
                    packmat_index dcols,
                    packmat_index scols)
{
    const Planes D(d), A(a);
    const Ops &  op = ops(D.pf);
    for (uint32_t t = 0; t < D.e; t++)
        op.copy_submatrix(D[t], A[t], drows, srows, dcols, scols);
}

void transpose(packmat_mat d, packmat_mat a)
{
    const Planes D(d), A(a);
    const Ops &  op = ops(D.pf);
    for (uint32_t t = 0; t < D.e; t++)
        op.transpose(D[t], A[t]);
}

/****************************************************************************
**
**  Products
*/

// a + b, or SIZE_MAX if that overflows
size_t add_bytes(size_t a, size_t b)
{
    return a > SIZE_MAX - b ? SIZE_MAX : a + b;
}

// v * M on all planes at once, for an n-column M: GF2, GF3 and PK planes
// if rows of M share units; else GF2 planes with e >= 4, the others are
// faster by products of planes
inline bool vec_mul_fused(const packmat_field * f, uint32_t n)
{
    const packmat_field * pf = ext_plane(f);
    if (pf->kind == PACKMAT_M8)
        return false;
    return n <= pf->cpw / 2 || (pf->kind == PACKMAT_GF2 && f->degree >= 4);
}

// Two planes of the result, a product and a sum, then the scratch of a
// product of planes; none for v * M on all planes at once
size_t
mul_scratch(const packmat_field * f, uint32_t m, uint32_t k, uint32_t n)
{
    const packmat_field * pf = ext_plane(f);
    if (m == 0 || k == 0 || n == 0 || (m == 1 && vec_mul_fused(f, n)))
        return 0;
    return add_bytes(words_bytes(2 * field_words(pf, m, n)),
                     ops(pf).mul_scratch(pf, m, k, n));
}

// Which planes of m are nonzero; the caller counts the scan as work
void nonzero_planes(const Planes & P, bool * nz)
{
    for (uint32_t j = 0; j < P.e; j++)
        nz[j] = !packmat_is_zero(P[j]);
}

// The products of planes for d = a * b, or the rows of d of a chunk:
// prod(dst, i, j) = a_i * b_j into dst, plane(t) plane t of d, and tmp and
// acc views of the shape of a plane of d. d is zero on entry.
template <class Prod, class Plane>
int sum_products(const packmat_field * f,
                 Prod                  prod,
                 Plane                 plane,
                 const bool *          nza,
                 const bool *          nzb,
                 packmat_mat           tmp,
                 packmat_mat           acc,
                 Poll &                pl,
                 uint64_t              work)
{
    const ExtArith ar(f);
    const uint32_t e = ar.e;
    const Ops &    op = ops(tmp.f);
    const uint64_t words = field_words(tmp.f, tmp.nrows, tmp.ncols);
    for (uint32_t t = 0; t + 1 < 2 * e; t++) {
        const packmat_mat sum = t < e ? plane(t) : acc;
        bool              any = false;
        for (uint32_t i = t < e ? 0 : t - e + 1; i <= t && i < e; i++) {
            const uint32_t j = t - i;
            if (!nza[i] || !nzb[j])
                continue;
            const int st = prod(any ? tmp : sum, i, j);
            if (st != PACKMAT_OK)
                return st;
            if (any)
                op.add(sum, sum, tmp);
            any = true;
            if (pl.tick(work + words))
                return PACKMAT_INTERRUPTED;
        }
        if (t < e || !any)
            continue;
        uint32_t r[EXT_MAX_DEGREE];
        ar.digits(ar.exp[t], r);
        for (uint32_t k = 0; k < e; k++)
            if (r[k])
                op.addmul(plane(k), acc, r[k]);
        if (pl.tick(e * words))
            return PACKMAT_INTERRUPTED;
    }
    return PACKMAT_OK;
}

/****************************************************************************
**
**  v * M on all planes at once, for GF2, GF3 and PK planes: v M = sum_t
**  x^t T_t, where T_t sums c_b(v_i) times plane a of row i of M over the
**  rows i and a + b = t, c_b(v_i) the coefficient of x^b in v_i. The T_t
**  with t >= e are then reduced by the polynomial. By blocks of columns,
**  the T_t on the stack. V gives a plane kind's units of UW words, its
**  cells of B bits in a plane word, and adds multiples of words.
*/

struct VGf2 {
    static const unsigned UW = 1, B = 1;
    explicit VGf2(const packmat_field *)
    {
    }
    static uint32_t cell(const uint64_t * u, unsigned c)
    {
        return (u[0] >> c) & 1;
    }
    static uint64_t marks(const uint64_t * u)
    {
        return u[0];
    }
    // a += c b over `words` words; c is 1
    void
    addmul(uint64_t * a, const uint64_t * b, size_t words, uint32_t) const
    {
        for (size_t k = 0; k < words; k++)
            a[k] ^= b[k];
    }
};

struct VGf3 {
    static const unsigned UW = 2, B = 1;
    explicit VGf3(const packmat_field *)
    {
    }
    static uint32_t cell(const uint64_t * u, unsigned c)
    {
        return ((u[0] >> c) & 1) | (((u[1] >> c) & 1) << 1);
    }
    static uint64_t marks(const uint64_t * u)
    {
        return u[0] | u[1];
    }
    // c = 2 = -1 swaps the planes of b
    void
    addmul(uint64_t * a, const uint64_t * b, size_t words, uint32_t c) const
    {
        const size_t s = c >> 1;
        for (size_t k = 0; k < words; k += 2)
            Gf3::add(a[k], a[k + 1], a[k], a[k + 1], b[k + s], b[k + 1 - s]);
    }
};

struct VPk {
    static const unsigned UW = 1, B = 4;
    packmat_field         f;
    Pk::Scalar            sc[8];
    explicit VPk(const packmat_field * pf) : f(*pf)
    {
        for (uint32_t c = 0; c < f.n; c++)
            sc[c] = Pk::scalar(f, c);
    }
    static uint32_t cell(const uint64_t * u, unsigned c)
    {
        return (u[0] >> (4 * c)) & 15;
    }
    static uint64_t marks(const uint64_t * u)
    {
        return Cells<4>::nonzero_marks(u[0]);
    }
    // the multiple's case outside the loop
    void
    addmul(uint64_t * a, const uint64_t * b, size_t words, uint32_t c) const
    {
        const Pk::Scalar & x = sc[c];
        const uint64_t     P = Pk::ps(f);
        if (x.how == Pk::ONE) {
            for (size_t k = 0; k < words; k++)
                a[k] = Pk::reduce(a[k] + b[k], P);
        }
        else if (x.how == Pk::MINUS_ONE) {
            for (size_t k = 0; k < words; k++)
                a[k] = Pk::reduce(a[k] + (P - b[k]), P);
        }
        else if (x.minus) {
            for (size_t k = 0; k < words; k++)
                a[k] = Pk::reduce(a[k] + (P - Pk::times(b[k], x.t, P)), P);
        }
        else {
            for (size_t k = 0; k < words; k++)
                a[k] = Pk::reduce(a[k] + Pk::times(b[k], x.t, P), P);
        }
    }
};

// Words of the T_t of a block
const size_t ACC_WORDS = 512;

// Wide rows (n > 32) on GF2 planes, by blocks of columns
int vec_mul_planes(packmat_mat d, packmat_mat v, packmat_mat m, Poll & pl)
{
    typedef VGf2    V;
    const Planes    D(d), A(v), M(m);
    const uint32_t  e = D.e, n = m.ncols, k = m.nrows;
    const ExtInfo & xi = ext_info(d.f);
    const V         op(D.pf);
    const unsigned  UW = V::UW;
    const uint32_t  cpw = D.pf->cpw;
    // units of a row of M, of d and of a block
    const size_t   ru = layout_stride(cpw, n);
    const uint32_t T = 2 * e - 1;
    const size_t   bu = ACC_WORDS / (T * UW);
    PACKMAT_ASSERT(D.pf->kind == PACKMAT_GF2 && n > cpw / 2 && bu > 0);
    // acc holds T_t at t w; for each b, the T_(a+b), a < e, are the e w
    // words from b w on, and row i's planes are copied to rb alike
    uint64_t acc[ACC_WORDS], rb[ACC_WORDS];
    for (size_t u0 = 0; u0 < ru; u0 += bu) {
        const size_t nu = ru - u0 < bu ? ru - u0 : bu, w = nu * UW;
        memset(acc, 0, T * w * sizeof(uint64_t));
        // the nonzero v_i by units of v's cells
        for (uint64_t i0 = 0, vu = 0; i0 < k; i0 += cpw, vu++) {
            const uint64_t * vw = A.m.w + vu * UW;
            uint64_t         nz = 0;
            for (uint32_t b = 0; b < e; b++)
                nz |= V::marks(vw + b * A.words);
            while (nz) {
                const unsigned c = ctz64(nz) / V::B;
                nz &= nz - 1;
                const uint64_t   i = i0 + c;
                const uint64_t * u = M.m.w + (i * ru + u0) * UW;
                for (uint32_t a = 0; a < e; a++)
                    memcpy(rb + a * w, u + a * M.words, w * sizeof(uint64_t));
                // the copy, and a pass over e w words per coefficient
                uint64_t ops = (uint64_t)e * w;
                for (uint32_t b = 0; b < e; b++) {
                    const uint32_t cb = V::cell(vw + b * A.words, c);
                    if (cb == 0)
                        continue;
                    op.addmul(acc + b * w, rb, e * w, cb);
                    ops += (uint64_t)e * w;
                }
                if (pl.tick(ops))
                    return PACKMAT_INTERRUPTED;
            }
        }
        // x^e = -sum conway[j] x^j
        for (uint32_t t = T; t-- > e;)
            for (uint32_t j = 0; j < e; j++)
                if (xi.conway[j])
                    op.addmul(acc + (t - e + j) * w, acc + t * w, w,
                              xi.p - xi.conway[j]);
        for (uint32_t a = 0; a < e; a++)
            memcpy(D.m.w + a * D.words + u0 * UW, acc + a * w,
                   w * sizeof(uint64_t));
        if (pl.tick((uint64_t)T * w))
            return PACKMAT_INTERRUPTED;
    }
    return PACKMAT_OK;
}

// Rows of M in one unit each (n <= cpw / 2), E = e or 0 for any e: the
// T_t in registers
template <class V, unsigned E>
int vec_mul_shared(packmat_mat d, packmat_mat v, packmat_mat m, Poll & pl)
{
    const Planes    D(d), A(v), M(m);
    const uint32_t  e = E ? E : D.e, n = m.ncols, k = m.nrows;
    const ExtInfo & xi = ext_info(d.f);
    const V         op(D.pf);
    const unsigned  UW = V::UW;
    const uint32_t  cpw = D.pf->cpw, rpw = layout_rpw(cpw, n);
    const uint64_t  lane = bit_range(0, n * V::B);
    const uint32_t  T = 2 * e - 1;
    uint64_t        acc[2 * (E ? E : EXT_MAX_DEGREE)][UW];
    for (uint32_t t = 0; t < T; t++)
        for (unsigned h = 0; h < UW; h++)
            acc[t][h] = 0;
    for (uint64_t i0 = 0, vu = 0; i0 < k; i0 += cpw, vu++) {
        const uint64_t * vw = A.m.w + vu * UW;
        uint64_t         nz = 0;
        for (uint32_t b = 0; b < e; b++)
            nz |= V::marks(vw + b * A.words);
        while (nz) {
            const unsigned c = ctz64(nz) / V::B;
            nz &= nz - 1;
            const uint64_t   i = i0 + c;
            const uint64_t * u = M.m.w + (size_t)(i / rpw) * UW;
            const unsigned   sh = (unsigned)(i % rpw) * n * V::B;
            uint64_t         r[E ? E : EXT_MAX_DEGREE][UW];
            for (uint32_t a = 0; a < e; a++)
                for (unsigned h = 0; h < UW; h++)
                    r[a][h] = (u[a * M.words + h] >> sh) & lane;
            // the lanes, and e units per coefficient
            uint64_t ops = (uint64_t)e * UW;
            for (uint32_t b = 0; b < e; b++) {
                const uint32_t cb = V::cell(vw + b * A.words, c);
                if (cb == 0)
                    continue;
                for (uint32_t a = 0; a < e; a++)
                    op.addmul(acc[a + b], r[a], UW, cb);
                ops += (uint64_t)e * UW;
            }
            if (pl.tick(ops))
                return PACKMAT_INTERRUPTED;
        }
    }
    // x^e = -sum conway[j] x^j
    for (uint32_t t = T; t-- > e;)
        for (uint32_t j = 0; j < e; j++)
            if (xi.conway[j])
                op.addmul(acc[t - e + j], acc[t], UW, xi.p - xi.conway[j]);
    for (uint32_t a = 0; a < e; a++)
        for (unsigned h = 0; h < UW; h++)
            D.m.w[a * D.words + h] = acc[a][h];
    return PACKMAT_OK;
}

// Rows that share units
template <class V>
int vec_mul_by(packmat_mat d, packmat_mat v, packmat_mat m, Poll & pl)
{
    PACKMAT_ASSERT(m.ncols <= ext_plane(d.f)->cpw / 2);
    switch (d.f->degree) {
    case 2:
        return vec_mul_shared<V, 2>(d, v, m, pl);
    case 3:
        return vec_mul_shared<V, 3>(d, v, m, pl);
    case 4:
        return vec_mul_shared<V, 4>(d, v, m, pl);
    case 8:
        return vec_mul_shared<V, 8>(d, v, m, pl);
    default:
        return vec_mul_shared<V, 0>(d, v, m, pl);
    }
}

int vec_mul(packmat_mat d, packmat_mat v, packmat_mat m, Poll & pl)
{
    switch (ext_plane(d.f)->kind) {
    case PACKMAT_GF2:
        if (m.ncols > 32)
            return vec_mul_planes(d, v, m, pl);
        return vec_mul_by<VGf2>(d, v, m, pl);
    case PACKMAT_GF3:
        return vec_mul_by<VGf3>(d, v, m, pl);
    default:
        return vec_mul_by<VPk>(d, v, m, pl);
    }
}

int product(packmat_mat  d,
            packmat_mat  a,
            packmat_mat  b,
            void *       scratch,
            packmat_poll poll,
            void *       data)
{
    packmat_zero(d);
    if (a.nrows == 0 || a.ncols == 0 || b.ncols == 0)
        return PACKMAT_OK;
    if (a.nrows == 1 && vec_mul_fused(d.f, b.ncols)) {
        Poll pl(poll, data);
        return vec_mul(d, a, b, pl);
    }
    const Planes D(d), A(a), B(b);
    const Ops &  op = ops(D.pf);
    bool         nza[EXT_MAX_DEGREE], nzb[EXT_MAX_DEGREE];
    nonzero_planes(A, nza);
    nonzero_planes(B, nzb);
    Poll pl(poll, data);
    if (pl.tick(num_words(d) + num_words(a) + num_words(b)))
        return PACKMAT_INTERRUPTED;
    uint64_t *        s = static_cast<uint64_t *>(scratch);
    const packmat_mat tmp = packmat_mat_view(D.pf, s, d.nrows, d.ncols);
    const packmat_mat acc =
        packmat_mat_view(D.pf, s + D.words, d.nrows, d.ncols);
    void * ps = s + 2 * D.words;
    return sum_products(
        d.f,
        [&](packmat_mat dst, uint32_t i, uint32_t j) {
            return op.mul(dst, A[i], B[j], ps, poll, data);
        },
        [&](uint32_t t) { return D[t]; }, nza, nzb, tmp, acc, pl,
        A.words + B.words);
}

uint64_t gcd(uint64_t a, uint64_t b)
{
    while (b) {
        const uint64_t t = a % b;
        a = b;
        b = t;
    }
    return a;
}

/****************************************************************************
**
**  M * v on GF2 planes: d_i = sum_a x^a (row i of plane a) . v, where the
**  dot product of a row of GF(2) with v is the sum of some v_j, an index
**  of e bits. Rows that share a unit: tables of the sums of 4 consecutive
**  v_j, a lookup per 4 cells of a plane row, and Horner's rule over a.
**  Wider rows bit-sliced: the 2e - 1 parities of the ANDs of plane a of a
**  row with plane b of v, summed over a + b, then the reduction. The bits
**  of d gather in words of 64 rows.
*/

// Index c times x, for p = 2: the polynomial's low terms if bit e - 1 of
// c falls off
struct MulX2 {
    uint32_t top, mask, low;
    explicit MulX2(const ExtInfo & x)
        : top(x.e - 1), mask((1u << x.e) - 1), low(0)
    {
        for (uint32_t j = 0; j < x.e; j++)
            low |= (uint32_t)x.conway[j] << j;
    }
    uint32_t operator()(uint32_t c) const
    {
        return ((c << 1) & mask) ^ ((0 - (c >> top)) & low);
    }
};

// Row i's bits r of d into the words dw of 64 rows, stored at the 64th
// row and the last; E = e or 0 for any e
template <unsigned E>
struct RowBits {
    const Planes & D;
    uint32_t       e;
    uint64_t       dw[E ? E : EXT_MAX_DEGREE];

    explicit RowBits(const Planes & P) : D(P), e(E ? E : P.e)
    {
        for (uint32_t b = 0; b < e; b++)
            dw[b] = 0;
    }

    void put(uint64_t i, uint32_t r, uint64_t rows)
    {
        for (uint32_t b = 0; b < e; b++)
            dw[b] |= (uint64_t)((r >> b) & 1) << (i % 64);
        if (i % 64 != 63 && i + 1 != rows)
            return;
        for (uint32_t b = 0; b < e; b++) {
            D.m.w[b * D.words + i / 64] = dw[b];
            dw[b] = 0;
        }
    }
};

// The v_j as indices, j < k <= 32: for e <= 8 by transposing bytes of the
// planes
template <unsigned E>
void cell_indices(const Planes & V, uint32_t k, uint32_t * vj)
{
    const uint32_t e = E ? E : V.e;
    if (e <= 8) {
        for (uint32_t j0 = 0; j0 < k; j0 += 8) {
            uint64_t x = 0;
            for (uint32_t b = 0; b < e; b++)
                x |= ((V.m.w[b * V.words] >> j0) & 0xff) << (8 * b);
            x = transpose8(x);
            for (uint32_t j = 0; j < 8; j++)
                vj[j0 + j] = (uint32_t)(x >> (8 * j)) & 0xff;
        }
        return;
    }
    for (uint32_t j = 0; j < k; j++) {
        uint32_t c = 0;
        for (uint32_t b = 0; b < e; b++)
            c |= (uint32_t)((V.m.w[b * V.words] >> j) & 1) << b;
        vj[j] = c;
    }
}

// Rows of at most 32 cells, E = e or 0 for any e: per row the lanes of
// all planes, then per 4 cells a lookup for each plane
template <unsigned E>
int mat_mul_vec_shared(const Planes & D,
                       const Planes & M,
                       const Planes & V,
                       Poll &         pl)
{
    const uint32_t e = E ? E : D.e, k = M.m.ncols;
    const uint64_t nr = M.m.nrows;
    const MulX2    mulx(ext_info(D.m.f));
    // the tables of the sums of the v_j, 4c <= j < 4c + 4; v_j = 0 for
    // j >= k
    uint32_t vj[32] = { 0 };
    cell_indices<E>(V, k, vj);
    const uint32_t C = (k + 3) / 4;
    uint32_t       t[8][16];
    for (uint32_t c = 0; c < C; c++) {
        const uint32_t * x = vj + 4 * c;
        uint32_t *       y = t[c];
        y[0] = 0;
        y[1] = x[0];
        y[2] = x[1];
        y[3] = x[0] ^ x[1];
        for (unsigned m = 0; m < 4; m++)
            y[4 + m] = x[2] ^ y[m];
        for (unsigned m = 0; m < 8; m++)
            y[8 + m] = x[3] ^ y[m];
    }
    const uint32_t rpw = layout_rpw(64, k);
    const uint64_t lane = bit_range(0, k);
    RowBits<E>     out(D);
    // e <= 8: the indices of 8 rows as bytes, transposed into plane bits
    uint64_t rows8 = 0;
    uint64_t i = 0;
    for (size_t u = 0; i < nr; u++) {
        uint64_t w[E ? E : EXT_MAX_DEGREE];
        for (uint32_t a = 0; a < e; a++)
            w[a] = M.m.w[a * M.words + u];
        for (uint32_t l = 0; l < rpw && i < nr; l++, i++) {
            uint64_t x[E ? E : EXT_MAX_DEGREE];
            uint32_t s[E ? E : EXT_MAX_DEGREE];
            for (uint32_t a = 0; a < e; a++) {
                x[a] = (w[a] >> (l * k)) & lane;
                s[a] = 0;
            }
            for (uint32_t c = 0; c < C; c++)
                for (uint32_t a = 0; a < e; a++)
                    s[a] ^= t[c][(x[a] >> (4 * c)) & 15];
            uint32_t r = s[e - 1];
            for (uint32_t a = e - 1; a-- > 0;)
                r = mulx(r) ^ s[a];
            if (E == 0 || E > 8) {
                out.put(i, r, nr);
            }
            else {
                rows8 |= (uint64_t)r << (8 * (i % 8));
                if (i % 8 == 7 || i + 1 == nr) {
                    const uint64_t y = transpose8(rows8);
                    for (uint32_t a = 0; a < e; a++)
                        D.m.w[a * D.words + i / 64] |= ((y >> (8 * a)) & 0xff)
                                                       << (i / 8 % 8 * 8);
                    rows8 = 0;
                }
            }
            // the lanes and a lookup per 4 cells of each
            if (pl.tick((uint64_t)e * (1 + C)))
                return PACKMAT_INTERRUPTED;
        }
    }
    return PACKMAT_OK;
}

// Rows of more than 32 cells, E = e or 0 for any e
template <unsigned E>
int mat_mul_vec_sliced(const Planes & D,
                       const Planes & M,
                       const Planes & V,
                       Poll &         pl)
{
    const uint32_t e = E ? E : D.e, T = 2 * e - 1;
    const uint64_t nr = M.m.nrows;
    const size_t   sw = layout_stride(64, M.m.ncols);
    const ExtArith ar(D.m.f);
    // the index of x^t
    uint32_t xt[2 * EXT_MAX_DEGREE];
    for (uint32_t t = 0; t < T; t++)
        xt[t] = t < e ? 1u << t : (uint32_t)ar.exp[t];
    RowBits<E> out(D);
    for (uint64_t i = 0; i < nr; i++) {
        const uint64_t * row = M.m.w + i * sw;
        uint64_t         acc[2 * (E ? E : EXT_MAX_DEGREE)];
        for (uint32_t t = 0; t < T; t++)
            acc[t] = 0;
        for (size_t w = 0; w < sw; w++) {
            uint64_t vb[E ? E : EXT_MAX_DEGREE], ra[E ? E : EXT_MAX_DEGREE];
            for (uint32_t b = 0; b < e; b++)
                vb[b] = V.m.w[b * V.words + w];
            for (uint32_t a = 0; a < e; a++)
                ra[a] = row[a * M.words + w];
            for (uint32_t a = 0; a < e; a++)
                for (uint32_t b = 0; b < e; b++)
                    acc[a + b] ^= ra[a] & vb[b];
        }
        uint32_t r = 0;
        for (uint32_t t = 0; t < T; t++)
            r ^= (0 - (uint32_t)(popcount64(acc[t]) & 1)) & xt[t];
        out.put(i, r, nr);
        // each word of the row's e planes ANDed with e planes of v
        if (pl.tick((uint64_t)e * e * sw))
            return PACKMAT_INTERRUPTED;
    }
    return PACKMAT_OK;
}

int mat_mul_vec_gf2(packmat_mat d, packmat_mat m, packmat_mat v, Poll & pl)
{
    const Planes D(d), M(m), V(v);
    if (m.ncols <= 32) {
        switch (D.e) {
        case 2:
            return mat_mul_vec_shared<2>(D, M, V, pl);
        case 3:
            return mat_mul_vec_shared<3>(D, M, V, pl);
        case 4:
            return mat_mul_vec_shared<4>(D, M, V, pl);
        case 8:
            return mat_mul_vec_shared<8>(D, M, V, pl);
        default:
            return mat_mul_vec_shared<0>(D, M, V, pl);
        }
    }
    switch (D.e) {
    case 2:
        return mat_mul_vec_sliced<2>(D, M, V, pl);
    case 3:
        return mat_mul_vec_sliced<3>(D, M, V, pl);
    case 4:
        return mat_mul_vec_sliced<4>(D, M, V, pl);
    case 8:
        return mat_mul_vec_sliced<8>(D, M, V, pl);
    default:
        return mat_mul_vec_sliced<0>(D, M, V, pl);
    }
}

/****************************************************************************
**
**  M * v on GF3 and PK planes whose rows share units: row i of d is
**  sum_t x^t s_t, s_t the sum of the dot products of plane a of row i with
**  plane b of v over a + b = t, as integers; then the digits mod p, and the
**  reduction of the t >= e by the polynomial.
*/

// The digits mod p of x^t-coefficients s_t < 2^16, t < 2e - 1, reduced
// into d[0..e); E = e or 0 for any e
template <unsigned E>
inline void reduce_digits(const ExtInfo & xi, uint32_t * s, uint32_t * d)
{
    const uint32_t e = E ? E : xi.e, p = xi.p, mu = xi.mu;
    for (uint32_t t = 2 * e - 1; t-- > 0;) {
        // c / p is c * mu >> 32 for c < 2^16
        s[t] -= (uint32_t)(((uint64_t)s[t] * mu) >> 32) * p;
        if (t < e || s[t] == 0)
            continue;
        // x^t = x^(t - e) (-sum conway[j] x^j)
        for (uint32_t j = 0; j < e; j++)
            s[t - e + j] += (p - xi.conway[j]) * s[t];
    }
    for (uint32_t k = 0; k < e; k++)
        d[k] = s[k];
}

template <unsigned E>
int mat_mul_vec_gf3(const Planes & D,
                    const Planes & M,
                    const Planes & V,
                    Poll &         pl)
{
    const ExtInfo & xi = ext_info(D.m.f);
    const uint32_t  e = E ? E : D.e, k = M.m.ncols;
    const uint64_t  nr = M.m.nrows;
    const uint32_t  rpw = layout_rpw(64, k);
    const uint64_t  lane = bit_range(0, k);
    uint64_t        v0[EXT_MAX_DEGREE], vn[EXT_MAX_DEGREE];
    for (uint32_t b = 0; b < e; b++) {
        v0[b] = V.m.w[b * V.words];
        vn[b] = v0[b] | V.m.w[b * V.words + 1];
    }
    uint64_t i = 0;
    for (size_t u = 0; i < nr; u++) {
        for (uint32_t l = 0; l < rpw && i < nr; l++, i++) {
            uint64_t r0[EXT_MAX_DEGREE], rn[EXT_MAX_DEGREE];
            for (uint32_t a = 0; a < e; a++) {
                const uint64_t * w = M.m.w + a * M.words + 2 * u;
                r0[a] = (w[0] >> (l * k)) & lane;
                rn[a] = r0[a] | ((w[1] >> (l * k)) & lane);
            }
            uint32_t s[2 * (E ? E : EXT_MAX_DEGREE)];
            for (uint32_t t = 0; t + 1 < 2 * e; t++)
                s[t] = 0;
            for (uint32_t a = 0; a < e; a++)
                for (uint32_t b = 0; b < e; b++) {
                    const uint64_t nz = rn[a] & vn[b];
                    s[a + b] +=
                        popcount64(nz) + popcount64(nz & (r0[a] ^ v0[b]));
                }
            uint32_t dg[EXT_MAX_DEGREE];
            reduce_digits<E>(xi, s, dg);
            uint64_t * dw = D.m.w + 2 * (i / 64);
            for (uint32_t c = 0; c < e; c++) {
                dw[c * D.words] |= (uint64_t)(dg[c] & 1) << (i % 64);
                dw[c * D.words + 1] |= (uint64_t)(dg[c] >> 1) << (i % 64);
            }
            // the lanes and e^2 dot products of units
            if (pl.tick((uint64_t)e * (1 + e)))
                return PACKMAT_INTERRUPTED;
        }
    }
    return PACKMAT_OK;
}

// Dot products of rows of at most 8 cells of 4 bits with a vector: their
// even and odd cells as bytes, times those of the vector in reversed byte
// order, sum to byte 3, as no byte of a product passes 4 * 36 < 256
struct SwarDot {
    uint64_t ev, od;

    static uint64_t reversed(uint64_t x)
    {
        return (x & 0xff) << 24 | (x & 0xff00) << 8 | (x >> 8 & 0xff00) |
               x >> 24;
    }

    SwarDot() : ev(0), od(0)
    {
    }

    explicit SwarDot(uint64_t v)
        : ev(reversed(v & 0x0f0f0f0f)), od(reversed(v >> 4 & 0x0f0f0f0f))
    {
    }

    uint32_t operator()(uint64_t x) const
    {
        return (uint32_t)(((x & 0x0f0f0f0f) * ev >> 24 & 0xff) +
                          ((x >> 4 & 0x0f0f0f0f) * od >> 24 & 0xff));
    }
};

template <unsigned E>
int mat_mul_vec_pk(const Planes & D,
                   const Planes & M,
                   const Planes & V,
                   Poll &         pl)
{
    const ExtInfo & xi = ext_info(D.m.f);
    const uint32_t  e = E ? E : D.e, k = M.m.ncols;
    const uint64_t  nr = M.m.nrows;
    const uint32_t  rpw = layout_rpw(16, k);
    const uint64_t  lane = bit_range(0, 4 * k);
    SwarDot         vd[EXT_MAX_DEGREE];
    for (uint32_t b = 0; b < e; b++)
        vd[b] = SwarDot(V.m.w[b * V.words]);
    uint64_t i = 0;
    for (size_t u = 0; i < nr; u++) {
        for (uint32_t l = 0; l < rpw && i < nr; l++, i++) {
            uint64_t r[EXT_MAX_DEGREE];
            for (uint32_t a = 0; a < e; a++)
                r[a] = (M.m.w[a * M.words + u] >> (4 * l * k)) & lane;
            uint32_t s[2 * (E ? E : EXT_MAX_DEGREE)];
            for (uint32_t t = 0; t + 1 < 2 * e; t++)
                s[t] = 0;
            for (uint32_t a = 0; a < e; a++)
                for (uint32_t b = 0; b < e; b++)
                    s[a + b] += vd[b](r[a]);
            uint32_t dg[EXT_MAX_DEGREE];
            reduce_digits<E>(xi, s, dg);
            for (uint32_t c = 0; c < e; c++)
                D.m.w[c * D.words + i / 16] |= (uint64_t)dg[c]
                                               << (4 * (i % 16));
            // the lanes and e^2 dot products of words
            if (pl.tick((uint64_t)e * (1 + e)))
                return PACKMAT_INTERRUPTED;
        }
    }
    return PACKMAT_OK;
}

// Units of the plane buffers of a chunk of m * v
const uint32_t CHUNK_UNITS = 32;

// m * v by chunks of rows that start units of m and of d, with plane
// buffers on the stack
int mat_mul_vec(packmat_mat  d,
                packmat_mat  m,
                packmat_mat  v,
                packmat_poll poll,
                void *       data)
{
    packmat_zero(d);
    if (m.nrows == 0 || m.ncols == 0)
        return PACKMAT_OK;
    const packmat_field * pk = ext_plane(d.f);
    if (pk->kind == PACKMAT_GF2 ||
        ((pk->kind == PACKMAT_GF3 || pk->kind == PACKMAT_PK) &&
         m.ncols <= pk->cpw / 2)) {
        Poll pl(poll, data);
        if (pl.tick(d.f->degree * (((uint64_t)d.ncols + 63) / 64)))
            return PACKMAT_INTERRUPTED;
        if (pk->kind == PACKMAT_GF2)
            return mat_mul_vec_gf2(d, m, v, pl);
        const Planes D(d), M(m), V(v);
        if (pk->kind == PACKMAT_GF3)
            return D.e == 2 ? mat_mul_vec_gf3<2>(D, M, V, pl)
                            : mat_mul_vec_gf3<0>(D, M, V, pl);
        return D.e == 2 ? mat_mul_vec_pk<2>(D, M, V, pl)
                        : mat_mul_vec_pk<0>(D, M, V, pl);
    }
    const Planes          D(d), M(m), V(v);
    const packmat_field * pf = D.pf;
    const Ops &           op = ops(pf);
    const uint32_t        cpw = pf->cpw, uw = unit_words(pf);
    const uint32_t        nc = m.ncols, rpw = layout_rpw(cpw, nc);
    const uint64_t        lcm = (uint64_t)rpw / gcd(rpw, cpw) * cpw;
    const uint64_t        R =
        lcm *
        (lcm < (uint64_t)CHUNK_UNITS * cpw ? CHUNK_UNITS * cpw / lcm : 1);
    PACKMAT_ASSERT(R / cpw <= CHUNK_UNITS);
    bool nzm[EXT_MAX_DEGREE], nzv[EXT_MAX_DEGREE];
    nonzero_planes(M, nzm);
    nonzero_planes(V, nzv);
    Poll pl(poll, data);
    if (pl.tick(num_words(d) + num_words(m) + num_words(v)))
        return PACKMAT_INTERRUPTED;
    uint64_t tbuf[2 * CHUNK_UNITS], abuf[2 * CHUNK_UNITS];
    for (uint64_t r0 = 0; r0 < m.nrows; r0 += R) {
        const uint32_t rows = (uint32_t)(m.nrows - r0 < R ? m.nrows - r0 : R);
        const size_t   moff =
            (size_t)(rpw > 1 ? r0 / rpw : r0 * layout_stride(cpw, nc)) * uw;
        const size_t doff = (size_t)(r0 / cpw) * uw;
        const int    st = sum_products(
            d.f,
            [&](packmat_mat dst, uint32_t i, uint32_t j) {
                return op.mat_mul_vec(
                    dst, packmat_mat_view(pf, M[i].w + moff, rows, nc), V[j],
                    poll, data);
            },
            [&](uint32_t t) {
                return packmat_vec_view(pf, D[t].w + doff, rows);
            },
            nzm, nzv, packmat_vec_view(pf, tbuf, rows),
            packmat_vec_view(pf, abuf, rows), pl,
            field_words(pf, rows, nc) + V.words);
        if (st != PACKMAT_OK)
            return st;
    }
    return PACKMAT_OK;
}

// Rows [r0, r0 + rows) of D, cells [c0, c1), times M; a poll tick of
// `row` words per row. True if interrupted.
template <class Mul>
bool scale_block(const Planes & D,
                 uint32_t       r0,
                 uint32_t       rows,
                 const Mul &    M,
                 uint32_t       c0,
                 uint32_t       c1,
                 Poll &         pl,
                 uint64_t       row)
{
    for (uint32_t r = r0; r < r0 + rows; r++) {
        units_scale_row(D, r, M, c0, c1);
        if (pl.tick(row))
            return true;
    }
    return false;
}

// The same by the sparse rows of M_s, units U
template <class U>
bool sparse_block(const Planes & D,
                  uint32_t       r0,
                  uint32_t       rows,
                  const Sparse & M,
                  uint32_t       c0,
                  uint32_t       c1,
                  Poll &         pl,
                  uint64_t       row)
{
    for (uint32_t r = r0; r < r0 + rows; r++) {
        sparse_scale_row<U>(D, r, M, c0, c1);
        if (pl.tick(row))
            return true;
    }
    return false;
}

// Each nonzero a[i,j] gives a block: copies of the planes of b, then
// scaled
int kronecker(packmat_mat  d,
              packmat_mat  a,
              packmat_mat  b,
              packmat_poll poll,
              void *       data)
{
    packmat_zero(d);
    // the row operations below need a nonempty range of columns
    if (b.nrows == 0 || b.ncols == 0)
        return PACKMAT_OK;
    const Planes D(d), B(b);
    const Ops &  op = ops(D.pf);
    Poll         pl(poll, data);
    if (pl.tick(num_words(d)))
        return PACKMAT_INTERRUPTED;
    const uint32_t br = b.nrows, bc = b.ncols;
    const uint64_t row = 1 + (uint64_t)bc * d.f->bits / 64;
    const uint32_t p = char_of(d.f);
    for (uint32_t i = 0; i < a.nrows; i++)
        for (uint32_t j = 0; j < a.ncols; j++) {
            const uint64_t s = ext_mat_get(a, i, j);
            if (pl.tick(1))
                return PACKMAT_INTERRUPTED;
            if (s == 0)
                continue;
            for (uint32_t t = 0; t < D.e; t++)
                op.copy_submatrix(D[t], B[t], packmat_range(i * br, br),
                                  packmat_range(0, br),
                                  packmat_range(j * bc, bc),
                                  packmat_range(0, bc));
            const uint32_t r0 = i * br, c0 = j * bc, c1 = (j + 1) * bc;
            bool           stop;
            if (s >= p && D.pf->kind == PACKMAT_GF2 &&
                bit_mul(D.e, row_units(c0, c1)))
                stop = scale_block(D, r0, br, BitMul(d.f, s, bc > 64), c0, c1,
                                   pl, row);
            else if (s >= p && D.pf->kind == PACKMAT_GF2)
                stop = sparse_block<Unit1>(D, r0, br, Sparse(d.f, s), c0, c1,
                                           pl, row);
            else if (s >= p && D.pf->kind == PACKMAT_GF3)
                stop = sparse_block<Unit3>(D, r0, br, Sparse(d.f, s), c0, c1,
                                           pl, row);
            else if (s >= p && pk_units(D))
                stop = scale_block(D, r0, br, PkMul(d.f, s), c0, c1, pl, row);
            else {
                InPlace ip;
                if (s >= p)
                    in_place_plan(d.f, s, ip);
                stop = false;
                for (uint32_t r = r0; r < r0 + br && !stop; r++) {
                    if (s >= p)
                        apply_row(D, r, ip, c0, c1);
                    else if (s != 1)
                        for (uint32_t t = 0; t < D.e; t++)
                            op.scale_row(D[t], r, s, c0, c1);
                    stop = pl.tick(row);
                }
            }
            if (stop)
                return PACKMAT_INTERRUPTED;
        }
    return PACKMAT_OK;
}

/****************************************************************************
**
**  The inverse of a small matrix on cells: the planes unpacked into an
**  n x n array, the steps of echelon.cc's row_invert with products by
**  log/exp, packed back. A cell holds the coefficients of an entry in
**  fields of 1 bit (p = 2, so the cell is the index) or of 8 bits (odd p,
**  q <= 256): a sum is an XOR, or a sum of fields reduced by p.
*/

const uint32_t CELL_INVERT_MAX = 32;

inline bool cell_invert(const packmat_field * f, uint32_t n)
{
    return n <= CELL_INVERT_MAX && (ext_info(f).p == 2 || f->n <= 256);
}

// Cells as fields of the coefficients; TWO for p = 2
template <bool TWO>
struct CellArith {
    uint32_t         p, e, q1;
    uint64_t         P, G;    // p and bit 7 in each field
    const uint16_t * log;
    const uint16_t * exp;
    const uint64_t * cell_of;    // index -> cell, odd p

    CellArith(const packmat_field * f, const uint64_t * table)
        : p(ext_info(f).p), e(f->degree), q1((uint32_t)f->n - 1), P(0), G(0),
          log(ext_log(f)), exp(ext_exp(f)), cell_of(table)
    {
        for (uint32_t k = 0; k < e && !TWO; k++) {
            P |= (uint64_t)p << (8 * k);
            G |= (uint64_t)0x80 << (8 * k);
        }
    }

    // fields below 2p; the sum of two cells
    uint64_t add(uint64_t a, uint64_t b) const
    {
        if (TWO)
            return a ^ b;
        const uint64_t s = a + b;
        const uint64_t g = (s + (G - P)) & G;
        return s - ((g - (g >> 7)) & P);
    }

    uint32_t index(uint64_t c) const
    {
        if (TWO)
            return (uint32_t)c;
        uint32_t x = 0;
        for (uint32_t k = e; k-- > 0;)
            x = x * p + (uint32_t)((c >> (8 * k)) & 0xff);
        return x;
    }

    uint64_t cell(uint32_t x) const
    {
        return TWO ? x : cell_of[x];
    }

    // log of -c, for c != 0: -1 = x^((q - 1) / 2) for odd p
    uint32_t neg_log(uint64_t c) const
    {
        const uint32_t l = log[index(c)];
        if (TWO)
            return l;
        const uint32_t h = l + q1 / 2;
        return h >= q1 ? h - q1 : h;
    }
};

// Cell (i, j) of the planes of m, by plane kind C: digits in fields of
// FB bits
template <class C, unsigned FB>
struct PlaneCells {
    const Planes & P;
    uint32_t       rpw, stride, cpw, n;

    explicit PlaneCells(const Planes & M)
        : P(M), rpw(layout_rpw(M.pf->cpw, M.m.ncols)),
          stride(layout_stride(M.pf->cpw, M.m.ncols)), cpw(M.pf->cpw),
          n(M.m.ncols)
    {
    }

    // the unit and the cell in it
    void at(uint32_t i, uint32_t j, size_t & u, unsigned & c) const
    {
        if (rpw > 1) {
            u = i / rpw;
            c = (i % rpw) * n + j;
        }
        else {
            u = (size_t)i * stride + j / cpw;
            c = j % cpw;
        }
        u *= C::UW;
    }

    uint64_t get(uint32_t i, uint32_t j) const
    {
        size_t   u;
        unsigned c;
        at(i, j, u, c);
        uint64_t x = 0;
        for (uint32_t a = 0; a < P.e; a++)
            x |= C::get(P.m.w + a * P.words + u, c) << (FB * a);
        return x;
    }

    // into zero cells
    void put(uint32_t i, uint32_t j, uint64_t x) const
    {
        size_t   u;
        unsigned c;
        at(i, j, u, c);
        const uint64_t mask = ((uint64_t)1 << FB) - 1;
        for (uint32_t a = 0; a < P.e; a++)
            C::put(P.m.w + a * P.words + u, c, (x >> (FB * a)) & mask);
    }
};

template <class C, bool TWO>
int invert_cells(packmat_mat  m,
                 uint32_t *   perm,
                 void *       scratch,
                 packmat_poll poll,
                 void *       data)
{
    const uint32_t n = m.nrows;
    const unsigned FB = TWO ? 1 : 8;
    const Planes   M(m);
    uint64_t *     c = static_cast<uint64_t *>(scratch);
    uint64_t *     table = c + (size_t)n * n;
    const ExtArith ar(m.f);
    if (!TWO) {
        for (uint32_t x = 0; x <= ar.q1; x++) {
            uint32_t d[EXT_MAX_DEGREE];
            ar.digits(x, d);
            uint64_t y = 0;
            for (uint32_t k = 0; k < ar.e; k++)
                y |= (uint64_t)d[k] << (8 * k);
            table[x] = y;
        }
    }
    const CellArith<TWO>    A(m.f, table);
    const PlaneCells<C, FB> pc(M);
    for (uint32_t i = 0; i < n; i++)
        for (uint32_t j = 0; j < n; j++)
            c[(size_t)i * n + j] = pc.get(i, j);

    const uint64_t words = 1 + (uint64_t)n * m.f->bits / 64;
    Poll           pl(poll, data);
    uint32_t       nz[CELL_INVERT_MAX], plog[CELL_INVERT_MAX];
    for (uint32_t k = 0; k < n; k++) {
        uint32_t i = k;
        while (i < n && c[(size_t)i * n + k] == 0)
            i++;
        if (pl.tick(1 + n - k))
            return PACKMAT_INTERRUPTED;
        if (i == n)
            return PACKMAT_SINGULAR;
        perm[k] = i;
        uint64_t * rk = c + (size_t)k * n;
        if (i != k) {
            uint64_t * ri = c + (size_t)i * n;
            for (uint32_t j = 0; j < n; j++) {
                const uint64_t t = ri[j];
                ri[j] = rk[j];
                rk[j] = t;
            }
        }

        // row k times the inverse of its pivot, whose place takes 1; the
        // logs of its nonzero cells
        const uint32_t li = ar.q1 - A.log[A.index(rk[k])];
        rk[k] = A.cell(1);
        uint32_t nn = 0;
        for (uint32_t j = 0; j < n; j++) {
            if (rk[j] == 0)
                continue;
            uint32_t l = A.log[A.index(rk[j])] + li;
            l = l >= ar.q1 ? l - ar.q1 : l;
            rk[j] = A.cell(A.exp[l]);
            nz[nn] = j;
            plog[nn++] = l;
        }

        // row r -= y row k, with y taken out of column k first
        for (uint32_t r = 0; r < n; r++) {
            uint64_t * rr = c + (size_t)r * n;
            if (r == k || rr[k] == 0)
                continue;
            const uint32_t ly = A.neg_log(rr[k]);
            rr[k] = 0;
            for (uint32_t t = 0; t < nn; t++) {
                uint32_t l = plog[t] + ly;
                l = l >= ar.q1 ? l - ar.q1 : l;
                rr[nz[t]] = A.add(rr[nz[t]], A.cell(A.exp[l]));
            }
            if (pl.tick(words))
                return PACKMAT_INTERRUPTED;
        }
    }

    // column swaps of the row swaps, in reverse order
    for (uint32_t k = n; k-- > 0;) {
        if (perm[k] == k)
            continue;
        for (uint32_t r = 0; r < n; r++) {
            uint64_t *     rr = c + (size_t)r * n;
            const uint64_t t = rr[k];
            rr[k] = rr[perm[k]];
            rr[perm[k]] = t;
        }
    }
    packmat_zero(m);
    for (uint32_t i = 0; i < n; i++)
        for (uint32_t j = 0; j < n; j++)
            if (c[(size_t)i * n + j])
                pc.put(i, j, c[(size_t)i * n + j]);
    return PACKMAT_OK;
}

}    // namespace

size_t ext_invert_scratch(const packmat_field * f, uint32_t n)
{
    if (!cell_invert(f, n))
        return 0;
    return ((size_t)n * n + (ext_info(f).p == 2 ? 0 : f->n)) *
           sizeof(uint64_t);
}

int ext_invert(packmat_mat  m,
               uint32_t *   perm,
               void *       scratch,
               packmat_poll poll,
               void *       data)
{
    if (!cell_invert(m.f, m.nrows))
        return ext_row_invert(m, perm, scratch, poll, data);
    switch (ext_plane(m.f)->kind) {
    case PACKMAT_GF2:
        return invert_cells<Cells1, true>(m, perm, scratch, poll, data);
    case PACKMAT_GF3:
        return invert_cells<Cells3, false>(m, perm, scratch, poll, data);
    case PACKMAT_PK:
        return invert_cells<CellsB<4>, false>(m, perm, scratch, poll, data);
    default:
        return invert_cells<CellsB<8>, false>(m, perm, scratch, poll, data);
    }
}

/****************************************************************************
**
**  Entries
*/

namespace {

// Cell (i, j) of every plane: cell c of the unit at word w, and the words
// of a plane, for planes of CPW cells a unit of UW words
template <unsigned CPW, unsigned UW>
struct CellAt {
    size_t   w, words;
    unsigned c;

    CellAt(uint32_t nrows, uint32_t ncols, uint32_t i, uint32_t j)
    {
        if (ncols <= CPW / 2) {
            const uint32_t r = CPW / ncols;
            w = (size_t)(i / r) * UW;
            c = (i % r) * ncols + j;
            words = (size_t)(((uint64_t)nrows + r - 1) / r) * UW;
        }
        else {
            const size_t stride = ncols / CPW + (ncols % CPW != 0);
            w = ((size_t)i * stride + j / CPW) * UW;
            c = j % CPW;
            words = (size_t)nrows * stride * UW;
        }
    }
};

template <class C>
uint64_t
get_cell(const uint64_t * w, size_t words, uint32_t e, uint32_t p, unsigned c)
{
    uint64_t x = 0;
    for (uint32_t t = e; t-- > 0;)
        x = x * p + C::get(w + t * words, c);
    return x;
}

template <class C>
void put_cell(uint64_t * w,
              size_t     words,
              uint32_t   e,
              uint32_t   p,
              unsigned   c,
              uint64_t   x)
{
    for (uint32_t t = 0; t < e; t++) {
        C::put(w + t * words, c, x % p);
        x /= p;
    }
}

}    // namespace

uint64_t ext_mat_get(packmat_mat m, uint32_t i, uint32_t j)
{
    const packmat_field * pf = ext_plane(m.f);
    const uint32_t        e = m.f->degree, nr = m.nrows, nc = m.ncols;
    switch (pf->kind) {
    case PACKMAT_GF2: {
        const CellAt<64, 1> a(nr, nc, i, j);
        const uint64_t *    w = m.w + a.w;
        uint64_t            x = 0;
        for (uint32_t t = e; t-- > 0;)
            x = x << 1 | Cells1::get(w + t * a.words, a.c);
        return x;
    }
    case PACKMAT_GF3: {
        const CellAt<64, 2> a(nr, nc, i, j);
        return get_cell<Cells3>(m.w + a.w, a.words, e, 3, a.c);
    }
    case PACKMAT_PK: {
        const CellAt<16, 1> a(nr, nc, i, j);
        return get_cell<CellsB<4>>(m.w + a.w, a.words, e, pf->n, a.c);
    }
    default: {
        const CellAt<8, 1> a(nr, nc, i, j);
        return get_cell<CellsB<8>>(m.w + a.w, a.words, e, pf->n, a.c);
    }
    }
}

void ext_mat_set(packmat_mat m, uint32_t i, uint32_t j, uint64_t x)
{
    PACKMAT_ASSERT(x < m.f->n);
    const packmat_field * pf = ext_plane(m.f);
    const uint32_t        e = m.f->degree, nr = m.nrows, nc = m.ncols;
    switch (pf->kind) {
    case PACKMAT_GF2: {
        const CellAt<64, 1> a(nr, nc, i, j);
        uint64_t *          w = m.w + a.w;
        for (uint32_t t = 0; t < e; t++, x >>= 1)
            Cells1::put(w + t * a.words, a.c, x & 1);
        return;
    }
    case PACKMAT_GF3: {
        const CellAt<64, 2> a(nr, nc, i, j);
        put_cell<Cells3>(m.w + a.w, a.words, e, 3, a.c, x);
        return;
    }
    case PACKMAT_PK: {
        const CellAt<16, 1> a(nr, nc, i, j);
        put_cell<CellsB<4>>(m.w + a.w, a.words, e, pf->n, a.c, x);
        return;
    }
    default: {
        const CellAt<8, 1> a(nr, nc, i, j);
        put_cell<CellsB<8>>(m.w + a.w, a.words, e, pf->n, a.c, x);
    }
    }
}

const Kernels ext_kernels = { no_get,   no_set,      no_vec_get, no_vec_set,
                              identity, is_identity, compare,    check };

const Ops ext_ops = { add,
                      sub,
                      neg,
                      scale,
                      addmul,
                      weight,
                      distance,
                      dot,
                      normalize,
                      scale_row,
                      addmul_row,
                      position_nonzero_in_row,
                      position_last_nonzero_in_row,
                      swap_rows,
                      swap_cols,
                      mult_col,
                      add_cols,
                      copy_row,
                      copy_submatrix,
                      transpose,
                      mul_scratch,
                      product,
                      mat_mul_vec,
                      kronecker,
                      generic_echelon_scratch,
                      ext_echelon,
                      ext_invert_scratch,
                      ext_invert,
                      0 };

}    // namespace packmat
