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
**    plane, in place by the Gauss-Jordan steps of M_s. Vectors and rows of
**    at most 64 cells read M_s at e = E from its columns in exp.
**  - v * M and M * v on all planes at once where that pays (rows that
**    share units; v * M on wide rows over GF2 planes, e >= 4): sums of
**    products of planes a and b at x^(a+b), reduced by the polynomial, or
**    M * v as products of plane a of M with plane c of v x^a.
**  - GF2 planes of at most 8 x 8: transposition and products in words.
**  - Inverse of at most 32 rows over GF(2^e) or GF(q), q <= 256, on cells.
**  - Elimination from 32 rows and columns (80 for e > 4) by blocks of
**    pivots, whose rows update the others by products.
**
**  Products of matrices are e^2 products of planes, or from 20 rows and
**  columns (32 for e > 8) Karatsuba's: the product of x^i A_i and x^j B_j
**  goes to plane i + j if i + j < e, else into a sum that is reduced by the
**  coefficients of x^(i+j).
*/

#include "ext.h"
#include "gf3.h"
#include "pk.h"

namespace packmat {

uint32_t ext_block_override[2] = { 0, 0 };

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
    static const bool     TWO = true;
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
    static const bool     TWO = false;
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
    static const bool     TWO = false;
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
        if (e <= 8) {
            const uint64_t x = ext_rows(f)[s];
            if (e < 8) {
                for (uint32_t k = 0; k < e; k++) {
                    row[k] = (uint32_t)(x >> (8 * k)) & 0xff;
                    for (uint32_t j = 0; j < e && masks; j++)
                        mask[k][j] = 0 - (uint64_t)((row[k] >> j) & 1);
                }
                return;
            }
            for (unsigned k = 0; k < 8; k++)
                row[k] = (uint32_t)(x >> (8 * k)) & 0xff;
            // bit 8 k + j of x, as all ones or zero; in unsigned
            // arithmetic, as the shift of a negative int64_t and the
            // conversion to it are implementation-defined in C++11
            for (unsigned k = 0; k < 8 && masks; k++)
                for (unsigned j = 0; j < 8; j++)
                    mask[k][j] = 0 - ((x >> (8 * k + j)) & 1);
            return;
        }
        for (uint32_t k = 0; k < e; k++)
            row[k] = 0;
        uint32_t l = ar.log[s];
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

/****************************************************************************
**
**  Multipliers over GF(C^E), for vectors and rows of few units: M_s from
**  its columns s x^j = exp[log s + j], a load each, where BitMul, Sparse
**  and PkMul take 60-200 instructions to set up
*/

// C^E
template <unsigned C, unsigned E>
struct Power {
    static const uint32_t Q = C * Power<C, E - 1>::Q;
};
template <unsigned C>
struct Power<C, 0> {
    static const uint32_t Q = 1;
};

// The tables of a context of order Q, at constant offsets
template <uint32_t Q>
struct ExtTables {
    static const size_t BYTES = (Q * sizeof(uint16_t) + 7) & ~(size_t)7;
    static const size_t INFO = sizeof(packmat_field) + BYTES;
    static const size_t LOG = INFO + sizeof(ExtInfo);

    static const ExtInfo & info(const packmat_field * f)
    {
        return *reinterpret_cast<const ExtInfo *>(
            reinterpret_cast<const char *>(f) + INFO);
    }
    static const uint16_t * log(const packmat_field * f)
    {
        PACKMAT_ASSERT(f->n == Q);
        return reinterpret_cast<const uint16_t *>(
            reinterpret_cast<const char *>(f) + LOG);
    }
    static const uint16_t * exp(const packmat_field * f)
    {
        return log(f) + BYTES / sizeof(uint16_t);
    }
    static const uint64_t * rows(const packmat_field * f)
    {
        return reinterpret_cast<const uint64_t *>(
            log(f) + 2 * BYTES / sizeof(uint16_t));
    }
};

// The index of s x^j for j < E; s != 0
template <unsigned C, unsigned E>
EXT_INLINE void mul_columns(const packmat_field * f, uint64_t s, uint32_t * c)
{
    typedef ExtTables<Power<C, E>::Q> X;
    const uint16_t *                  ex = X::exp(f);
    const uint32_t q1 = Power<C, E>::Q - 1, l = X::log(f)[s];
    for (unsigned j = 0; j < E; j++) {
        const uint32_t t = l + j;
        c[j] = ex[t >= q1 ? t - q1 : t];
    }
}

// The digits d[k][j] = M_s[k][j], from the columns
template <unsigned C, unsigned E>
EXT_INLINE void
mul_digits(const packmat_field * f, uint64_t s, uint32_t (*d)[E])
{
    const uint32_t mu = ExtTables<Power<C, E>::Q>::info(f).mu;
    uint32_t       c[E];
    mul_columns<C, E>(f, s, c);
    for (unsigned j = 0; j < E; j++) {
        uint32_t v = c[j];
        for (unsigned k = 0; k < E; k++) {
            const uint32_t t = (uint32_t)(((uint64_t)v * mu) >> 32);
            d[k][j] = v - t * C;
            v = t;
        }
    }
}

// GF2 planes: y_k is the sum of the x_j with M_s[k][j] = 1; E <= 3 by
// masks in registers, else by tables of the sums of 4 planes indexed by
// the rows of M_s, as BitMul
template <unsigned E, bool MASKS = (E <= 3)>
struct Gf2Mul;

template <unsigned E>
struct Gf2Mul<E, true> {
    typedef Unit1         U;
    static const uint32_t e = E;
    uint64_t              m[E][E];    // all ones iff M_s[k][j] = 1

    EXT_INLINE Gf2Mul(const packmat_field * f, uint64_t s)
    {
        uint32_t c[E];
        mul_columns<2, E>(f, s, c);
        for (unsigned k = 0; k < E; k++)
            for (unsigned j = 0; j < E; j++)
                m[k][j] = 0 - (uint64_t)((c[j] >> k) & 1);
    }

    EXT_INLINE void apply(const U::T * x, U::T * y) const
    {
        for (unsigned k = 0; k < E; k++) {
            uint64_t z = x[0].a & m[k][0];
            for (unsigned j = 1; j < E; j++)
                z ^= x[j].a & m[k][j];
            y[k].a = z;
        }
    }

    static void add(uint64_t * p, const U::T & y)
    {
        U::add(p, y);
    }
};

// t[i] the sum of the x_j for the bits j of i, filled in Gray code order,
// each entry the last one plus one plane, so that none is read back
EXT_INLINE void
gray16(uint64_t * t, uint64_t x0, uint64_t x1, uint64_t x2, uint64_t x3)
{
    uint64_t v = x0;
    t[0] = 0;
    t[1] = v;
    t[3] = v ^= x1;
    t[2] = v ^= x0;
    t[6] = v ^= x2;
    t[7] = v ^= x0;
    t[5] = v ^= x1;
    t[4] = v ^= x0;
    t[12] = v ^= x3;
    t[13] = v ^= x0;
    t[15] = v ^= x1;
    t[14] = v ^= x0;
    t[10] = v ^= x2;
    t[11] = v ^= x0;
    t[9] = v ^= x1;
    t[8] = v ^= x0;
}

template <unsigned E>
struct Gf2Mul<E, false> {
    typedef Unit1         U;
    static const uint32_t e = E;
    static const unsigned G = (E + 3) / 4;
    uint64_t              rows;    // row k of M_s in byte k

    EXT_INLINE Gf2Mul(const packmat_field * f, uint64_t s)
        : rows(ExtTables<(1u << E)>::rows(f)[s])
    {
    }

    EXT_INLINE void apply(const U::T * x, U::T * y) const
    {
        uint64_t t[G][16];
        for (unsigned g = 0; g < G; g++)
            gray16(t[g], x[4 * g].a, 4 * g + 1 < E ? x[4 * g + 1].a : 0,
                   4 * g + 2 < E ? x[4 * g + 2].a : 0,
                   4 * g + 3 < E ? x[4 * g + 3].a : 0);
        for (unsigned k = 0; k < E; k++) {
            uint64_t z = t[0][(rows >> (8 * k)) & 15];
            for (unsigned g = 1; g < G; g++)
                z ^= t[g][(rows >> (8 * k + 4 * g)) & 15];
            y[k].a = z;
        }
    }

    static void add(uint64_t * p, const U::T & y)
    {
        U::add(p, y);
    }
};

// GF3 planes: masks of the nonzero entries of M_s and of those that are 2,
// which swap the planes
template <unsigned E>
struct Gf3Mul {
    typedef Unit3         U;
    static const uint32_t e = E;
    uint64_t              nz[E][E], two[E][E];

    EXT_INLINE Gf3Mul(const packmat_field * f, uint64_t s)
    {
        uint32_t d[E][E];
        mul_digits<3, E>(f, s, d);
        for (unsigned k = 0; k < E; k++)
            for (unsigned j = 0; j < E; j++) {
                nz[k][j] = 0 - (uint64_t)(d[k][j] != 0);
                two[k][j] = 0 - (uint64_t)(d[k][j] >> 1);
            }
    }

    EXT_INLINE void apply(const U::T * x, U::T * y) const
    {
        for (unsigned k = 0; k < E; k++) {
            uint64_t a = 0, b = 0;
            for (unsigned j = 0; j < E; j++) {
                const uint64_t t = two[k][j], n = nz[k][j];
                const uint64_t u = ((x[j].a & ~t) | (x[j].b & t)) & n;
                const uint64_t v = ((x[j].b & ~t) | (x[j].a & t)) & n;
                if (j == 0) {
                    a = u;
                    b = v;
                }
                else {
                    Gf3::add(a, b, a, b, u, v);
                }
            }
            y[k].a = a;
            y[k].b = b;
        }
    }

    static void add(uint64_t * p, const U::T & y)
    {
        U::add(p, y);
    }
};

// PK planes: PkMul at p = C, e = E
template <unsigned C, unsigned E>
struct PkMulE {
    typedef UnitPk        U;
    static const uint32_t e = E;
    static const uint64_t P = C * Pk::LOW;
    uint32_t              a[E][E];

    EXT_INLINE PkMulE(const packmat_field * f, uint64_t s)
    {
        mul_digits<C, E>(f, s, a);
    }

    EXT_INLINE void apply(const U::T * x, U::T * y) const
    {
        uint64_t mul[E][8];
        for (unsigned j = 0; j < E; j++) {
            mul[j][0] = 0;
            mul[j][1] = x[j].a;
            for (uint32_t c = 2; c < C; c++)
                mul[j][c] = Pk::reduce(mul[j][c - 1] + x[j].a, P);
        }
        for (unsigned k = 0; k < E; k++) {
            uint64_t z = mul[0][a[k][0]];
            for (unsigned j = 1; j < E; j++)
                z = Pk::reduce(z + mul[j][a[k][j]], P);
            y[k].a = z;
        }
    }

    static void add(uint64_t * w, const U::T & y)
    {
        w[0] = Pk::reduce(w[0] + y.a, P);
    }
};

template <unsigned E>
const uint32_t Gf2Mul<E, true>::e;
template <unsigned E>
const uint32_t Gf2Mul<E, false>::e;
template <unsigned E>
const uint32_t Gf3Mul<E>::e;
template <unsigned C, unsigned E>
const uint32_t PkMulE<C, E>::e;
template <unsigned C, unsigned E>
const uint64_t PkMulE<C, E>::P;

// Rows of at most SHORT_UNITS units take these multipliers
const uint32_t SHORT_UNITS = 4;

// op.template run<Mul>(f, s) for the multiplier of s, f->short_ops != 0,
// in the order of ext_short_ops; each run out of line, so that it has its
// own frame and this switch none
template <class Op>
EXT_INLINE void with_short_mul(const packmat_field * f, uint64_t s, Op op)
{
    switch (f->short_ops) {
    case 1:
        return op.template run<Gf2Mul<2>>(f, s);
    case 2:
        return op.template run<Gf2Mul<3>>(f, s);
    case 3:
        return op.template run<Gf2Mul<4>>(f, s);
    case 4:
        return op.template run<Gf2Mul<5>>(f, s);
    case 5:
        return op.template run<Gf2Mul<6>>(f, s);
    case 6:
        return op.template run<Gf2Mul<7>>(f, s);
    case 7:
        return op.template run<Gf2Mul<8>>(f, s);
    case 8:
        return op.template run<Gf3Mul<2>>(f, s);
    case 9:
        return op.template run<Gf3Mul<3>>(f, s);
    case 10:
        return op.template run<Gf3Mul<4>>(f, s);
    case 11:
        return op.template run<PkMulE<5, 2>>(f, s);
    case 12:
        return op.template run<PkMulE<5, 3>>(f, s);
    case 13:
        return op.template run<PkMulE<7, 2>>(f, s);
    default:
        return op.template run<PkMulE<7, 3>>(f, s);
    }
}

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

// d = M a, or d += M a if ADD, over vectors of `words` words a plane; d
// may be a
template <bool ADD, class Mul>
EXT_INLINE void
short_vec_pass(uint64_t * d, const uint64_t * a, size_t words, const Mul & M)
{
    typedef typename Mul::U U;
    for (size_t w = 0; w < words; w += U::UW) {
        typename U::T x[Mul::e], y[Mul::e];
        for (uint32_t j = 0; j < Mul::e; j++)
            x[j] = U::load(a + j * words + w, ~(uint64_t)0);
        M.apply(x, y);
        for (uint32_t k = 0; k < Mul::e; k++) {
            if (ADD)
                M.add(d + k * words + w, y[k]);
            else
                U::put(d + k * words + w, y[k], ~(uint64_t)0);
        }
    }
}

// Words of a plane of a vector of len cells, 0 < len <= PACKMAT_SHORT_LEN:
// one unit but for PK
template <class U>
EXT_INLINE size_t short_words(uint32_t len)
{
    return U::CPW >= PACKMAT_SHORT_LEN ? U::UW
                                       : ((len - 1) / U::CPW + 1) * U::UW;
}

// The functions of PACKMAT_SHORT_OPS
template <bool ADD, class Mul>
void short_mul_vec(const packmat_field * f,
                   uint64_t *            d,
                   const uint64_t *      a,
                   uint32_t              len,
                   uint64_t              s)
{
    short_vec_pass<ADD>(d, a, short_words<typename Mul::U>(len), Mul(f, s));
}

template <class Mul>
void short_add_vec(uint64_t *       d,
                   const uint64_t * a,
                   const uint64_t * b,
                   uint32_t         len)
{
    typedef typename Mul::U U;
    const size_t            words = Mul::e * short_words<U>(len);
    for (size_t w = 0; w < words; w += U::UW) {
        uint64_t            t[U::UW];
        const typename U::T y = U::load(b + w, ~(uint64_t)0);
        for (unsigned h = 0; h < U::UW; h++)
            t[h] = a[w + h];
        Mul::add(t, y);
        for (unsigned h = 0; h < U::UW; h++)
            d[w + h] = t[h];
    }
}

// Rows [from, to) of one unit on GF2 and GF3 planes, at most SHORT_UNITS
// on PK planes; from < to
inline bool short_row(const packmat_field * f, uint32_t from, uint32_t to)
{
    if (!f->short_ops)
        return false;
    return ext_plane(f)->kind == PACKMAT_PK
               ? (to - 1) / UnitPk::CPW - from / UnitPk::CPW < SHORT_UNITS
               : (to - 1) / 64 == from / 64;
}

// Row operations by the multiplier of s: Op's operator()(Mul) out of line
template <class Op, class Mul>
EXT_NOINLINE void
short_row_run(const Op & op, const packmat_field * f, uint64_t s)
{
    op(Mul(f, s));
}

template <class Op>
struct ShortRow {
    const Op & op;
    template <class Mul>
    EXT_INLINE void run(const packmat_field * f, uint64_t s) const
    {
        short_row_run<Op, Mul>(op, f, s);
    }
};

template <class Op>
EXT_INLINE void short_mul(const packmat_field * f, uint64_t s, const Op & op)
{
    with_short_mul(f, s, ShortRow<Op>{ op });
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
void addmul(packmat_mat d, packmat_mat a, uint64_t s);

// d += s a; d may be a
EXT_NOINLINE void
addmul_planes(const packmat_mat & d, const packmat_mat & a, uint64_t s)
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

EXT_NOINLINE void
scale_planes(const packmat_mat & d, const packmat_mat & a, uint64_t s)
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
        // each row of M_s has a nonzero entry, whose product starts plane k
        MulMat M;
        mul_matrix(d.f, s, M);
        const Ops & op = ops(D.pf);
        for (uint32_t k = 0; k < D.e; k++) {
            bool first = true;
            for (uint32_t j = 0; j < D.e; j++) {
                if (!M.a[k][j])
                    continue;
                if (first)
                    op.scale(D[k], A[j], M.a[k][j]);
                else
                    op.addmul(D[k], A[j], M.a[k][j]);
                first = false;
            }
        }
        return;
    }
    InPlace ip;
    in_place_plan(d.f, s, ip);
    apply_whole(D, ip);
}

// The short vectors first, in functions without the frames of the routes
// above (a stack guard and six register pairs, about 27 instructions); the
// views go on by reference, so that those take no copy
void addmul(packmat_mat d, packmat_mat a, uint64_t s)
{
    if (d.nrows == 1 && s != 0) {
        const packmat_short_ops * so = packmat_short_vec(d.f, d.ncols);
        if (so)
            return so->addmul(d.f, d.w, a.w, d.ncols, s);
    }
    addmul_planes(d, a, s);
}

void scale(packmat_mat d, packmat_mat a, uint64_t s)
{
    if (d.nrows == 1 && s != 0) {
        const packmat_short_ops * so = packmat_short_vec(d.f, d.ncols);
        if (so)
            return so->scale(d.f, d.w, a.w, d.ncols, s);
    }
    scale_planes(d, a, s);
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
    // the short rows first, before the frame of the others
    if (to - from - 1 < 64 && s >= char_of(m.f) && short_row(m.f, from, to))
        return short_mul(
            m.f, s, UnitsScaleRow{ Planes(m, Planes::Row()), i, from, to });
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
    // the short rows first, before the frame of the others
    if (to - from - 1 < 64 && s >= char_of(d.f) && (d.w != a.w || i != j) &&
        short_row(d.f, from, to))
        return short_mul(d.f, s,
                         UnitsAddmulRow{ Planes(d, Planes::Row()),
                                         Planes(a, Planes::Row()), i, j, from,
                                         to });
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

// GF2 planes of 1 to 8 rows and columns: a word a plane

inline bool small_gf2(packmat_mat m)
{
    return m.nrows - 1 < 8 && m.ncols - 1 < 8 &&
           ext_plane(m.f)->kind == PACKMAT_GF2;
}

// The rows of an n x m plane word as bytes, and back
inline uint64_t rows_to_bytes(uint64_t w, uint32_t n, uint32_t m)
{
    if (m == 8)
        return w;
    uint64_t x = 0;
    for (uint32_t i = 0; i < n; i++)
        x |= ((w >> (i * m)) & bit_range(0, m)) << (8 * i);
    return x;
}

inline uint64_t bytes_to_rows(uint64_t x, uint32_t n, uint32_t m)
{
    if (m == 8)
        return x;
    uint64_t w = 0;
    for (uint32_t i = 0; i < n; i++)
        w |= ((x >> (8 * i)) & bit_range(0, m)) << (i * m);
    return w;
}

EXT_NOINLINE void transpose_small(packmat_mat d, packmat_mat a)
{
    const uint32_t n = a.nrows, m = a.ncols, e = a.f->degree;
    for (uint32_t t = 0; t < e; t++)
        d.w[t] = bytes_to_rows(transpose8(rows_to_bytes(a.w[t], n, m)), m, n);
}

void transpose(packmat_mat d, packmat_mat a)
{
    if (small_gf2(a))
        return transpose_small(d, a);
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

inline bool kara_shape(uint32_t e, uint32_t m, uint32_t k, uint32_t n);
size_t
kara_scratch(const packmat_field * f, uint32_t m, uint32_t k, uint32_t n);

// Two planes of the result, a product and a sum, or what Karatsuba takes,
// then the scratch of a product of planes; none for v * M on all planes at
// once
size_t
mul_scratch(const packmat_field * f, uint32_t m, uint32_t k, uint32_t n)
{
    const packmat_field * pf = ext_plane(f);
    if (m == 0 || k == 0 || n == 0 || (m == 1 && vec_mul_fused(f, n)))
        return 0;
    size_t own = words_bytes(2 * field_words(pf, m, n));
    if (kara_shape(f->degree, m, k, n)) {
        const size_t x = kara_scratch(f, m, k, n);
        own = x > own ? x : own;
    }
    return add_bytes(own, ops(pf).mul_scratch(pf, m, k, n));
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
    EXT_INLINE void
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
    EXT_INLINE void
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
EXT_NOINLINE int
vec_mul_planes(packmat_mat d, packmat_mat v, packmat_mat m, Poll & pl)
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

// GF2 planes, 5 <= e <= 8, rows of M of at most 8 cells: row i of M as the
// polynomial Q_i whose coefficient of x^a, byte a, is plane a of row i;
// T = sum_i v_i Q_i over bytes in two words, a shift of Q_i for each bit
// of v_i; then the bytes T_t, t >= e, reduced by the polynomial
template <unsigned E>
EXT_NOINLINE int
vec_mul_bytes(packmat_mat d, packmat_mat v, packmat_mat m, Poll & pl)
{
    const Planes    D(d), A(v), M(m);
    const ExtInfo & xi = ext_info(d.f);
    const uint32_t  e = E ? E : D.e, n = m.ncols, rpw = layout_rpw(64, n);
    const uint64_t  k = m.nrows, lane = bit_range(0, n);
    PACKMAT_ASSERT(e >= 5 && e <= 8 && n <= 8);
    uint64_t lo = 0, hi = 0;
    // v by groups of 8 cells, their indices as bytes
    for (uint64_t i0 = 0; i0 < k; i0 += 8) {
        const size_t   vu = (size_t)(i0 / 64);
        const unsigned g = (unsigned)(i0 % 64);
        uint64_t       x = 0;
        for (uint32_t b = 0; b < e; b++)
            x |= ((A.m.w[b * A.words + vu] >> g) & 0xff) << (8 * b);
        if (x == 0)
            continue;
        x = transpose8(x);
        for (unsigned c = 0; c < 8; c++) {
            const uint64_t vi = (x >> (8 * c)) & 0xff;
            if (vi == 0)
                continue;
            const uint64_t   i = i0 + c;
            const uint64_t * u = M.m.w + (size_t)(i / rpw);
            const unsigned   sh = (unsigned)(i % rpw) * n;
            uint64_t         q = 0;
            for (uint32_t a = 0; a < e; a++)
                q |= ((u[a * M.words] >> sh) & lane) << (8 * a);
            lo ^= q & (0 - (vi & 1));
            for (uint32_t b = 1; b < e; b++) {
                const uint64_t mb = 0 - ((vi >> b) & 1);
                lo ^= (q << (8 * b)) & mb;
                hi ^= (q >> (64 - 8 * b)) & mb;
            }
            // the row's e planes, e coefficients of v_i
            if (pl.tick(2 * (uint64_t)e))
                return PACKMAT_INTERRUPTED;
        }
    }
    // x^t = x^(t - e) sum conway[j] x^j, from the top byte down
    for (uint32_t t = 2 * e - 1; t-- > e;) {
        uint64_t &     wt = t < 8 ? lo : hi;
        const uint64_t x = (wt >> (8 * (t % 8))) & 0xff;
        wt ^= x << (8 * (t % 8));
        for (uint32_t j = 0; j < e; j++) {
            if (!xi.conway[j])
                continue;
            const uint32_t s = t - e + j;
            (s < 8 ? lo : hi) ^= x << (8 * (s % 8));
        }
    }
    for (uint32_t a = 0; a < e; a++)
        D.m.w[a * D.words] = (lo >> (8 * a)) & lane;
    return PACKMAT_OK;
}

// Rows that share units
template <class V>
EXT_NOINLINE int
vec_mul_by(packmat_mat d, packmat_mat v, packmat_mat m, Poll & pl)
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

// Writes all of d, unless interrupted. The routes stay out of line: their
// frames take pages.
int vec_mul(packmat_mat d, packmat_mat v, packmat_mat m, Poll & pl)
{
    switch (ext_plane(d.f)->kind) {
    case PACKMAT_GF2:
        if (m.ncols > 32)
            return vec_mul_planes(d, v, m, pl);
        // e <= 4: few enough planes for the lanes
        if (m.ncols <= 8 && d.f->degree >= 5 && d.f->degree <= 8)
            return d.f->degree == 8 ? vec_mul_bytes<8>(d, v, m, pl)
                                    : vec_mul_bytes<0>(d, v, m, pl);
        return vec_mul_by<VGf2>(d, v, m, pl);
    case PACKMAT_GF3:
        return vec_mul_by<VGf3>(d, v, m, pl);
    default:
        return vec_mul_by<VPk>(d, v, m, pl);
    }
}

// d = a b for GF2 planes of at most 8 x 8, E = e or 0 for any e: rows as
// bytes, T_t = sum_(i+j=t) a_i b_j by the columns l of a_i as masks of the
// rows times row l of b_j in every byte, then T_t, t >= e, reduced
template <unsigned E>
EXT_NOINLINE void mul_small(packmat_mat d, packmat_mat a, packmat_mat b)
{
    const ExtInfo & xi = ext_info(d.f);
    const uint32_t  e = E ? E : d.f->degree, T = 2 * e - 1;
    const uint32_t  n = a.nrows, k = a.ncols, m = b.ncols;
    const uint64_t  B1 = 0x0101010101010101ull;
    uint64_t        x[E ? E : EXT_MAX_DEGREE], y[E ? E : EXT_MAX_DEGREE];
    for (uint32_t t = 0; t < e; t++) {
        x[t] = rows_to_bytes(a.w[t], n, k);
        y[t] = rows_to_bytes(b.w[t], k, m);
    }
    uint64_t acc[2 * (E ? E : EXT_MAX_DEGREE)] = { 0 };
    for (uint32_t l = 0; l < k; l++) {
        uint64_t r[E ? E : EXT_MAX_DEGREE];
        for (uint32_t j = 0; j < e; j++)
            r[j] = ((y[j] >> (8 * l)) & 0xff) * B1;
        for (uint32_t i = 0; i < e; i++) {
            const uint64_t c = ((x[i] >> l) & B1) * 0xff;
            for (uint32_t j = 0; j < e; j++)
                acc[i + j] ^= c & r[j];
        }
    }
    // x^e = sum conway[j] x^j
    uint64_t cm[E ? E : EXT_MAX_DEGREE];
    for (uint32_t j = 0; j < e; j++)
        cm[j] = 0 - (uint64_t)(xi.conway[j] != 0);
    for (uint32_t t = T; t-- > e;)
        for (uint32_t j = 0; j < e; j++)
            acc[t - e + j] ^= acc[t] & cm[j];
    for (uint32_t t = 0; t < e; t++)
        d.w[t] = bytes_to_rows(acc[t], n, m);
}

/****************************************************************************
**
**  Karatsuba: (sum_i x^i A_i)(sum_j x^j B_j) by K(e) products of sums of
**  planes, K(1) = 1, K(3) = 6, K(m) = 2 K(ceil(m/2)) + K(floor(m/2)): 3
**  for e = 2, 6 for 3, 9 for 4, 27 for 8, 81 for 16, against e^2. Each
**  product goes into the planes of d at once, times the coefficients of
**  its terms reduced by the polynomial, so the terms x^t, t >= e, are
**  never stored.
*/

const uint32_t KARA_MAX = 81;

struct KaraPlan {
    uint32_t n;                                      // products
    uint16_t a[KARA_MAX], b[KARA_MAX];               // planes summed
    int8_t   g[2 * EXT_MAX_DEGREE - 1][KARA_MAX];    // coefficient of x^t
};

// Appends the products of (sum_{i<m} x^i A_i)(sum_{j<m} x^j B_j), A_i the
// sum of the planes in ma[i], B_j of those in mb[j], with their terms at
// x^(off + t)
void kara_plan(KaraPlan &       K,
               const uint16_t * ma,
               const uint16_t * mb,
               uint32_t         m,
               uint32_t         off)
{
    if (m == 1) {
        const uint32_t k = K.n++;
        K.a[k] = ma[0];
        K.b[k] = mb[0];
        for (uint32_t t = 0; t < 2 * EXT_MAX_DEGREE - 1; t++)
            K.g[t][k] = 0;
        K.g[off][k] = 1;
        return;
    }
    if (m == 3) {
        // six products: A_i B_i and (A_i + A_j)(B_i + B_j), i < j < 3,
        // whose terms are x^(i + j) less those of A_i B_i and A_j B_j, and
        // x^2 has A_1 B_1 again
        static const int8_t G[6][5] = {
            { 1, -1, -1, 0, 0 }, { 0, -1, 1, -1, 0 }, { 0, 0, -1, -1, 1 },
            { 0, 1, 0, 0, 0 },   { 0, 0, 1, 0, 0 },   { 0, 0, 0, 1, 0 },
        };
        static const uint8_t I[6] = { 0, 1, 2, 0, 0, 1 },
                             J[6] = { 0, 1, 2, 1, 2, 2 };
        for (unsigned r = 0; r < 6; r++) {
            const uint32_t k = K.n++;
            K.a[k] = (uint16_t)(ma[I[r]] | ma[J[r]]);
            K.b[k] = (uint16_t)(mb[I[r]] | mb[J[r]]);
            for (uint32_t t = 0; t < 2 * EXT_MAX_DEGREE - 1; t++)
                K.g[t][k] = 0;
            for (unsigned t = 0; t < 5; t++)
                K.g[off + t][k] = G[r][t];
        }
        return;
    }
    // low h coefficients and high l <= h: L + x^h (M - L - H) + x^2h H,
    // with M = (A_L + A_H)(B_L + B_H)
    const uint32_t h = (m + 1) / 2, l = m - h;
    const uint32_t k0 = K.n;
    kara_plan(K, ma, mb, h, off);
    const uint32_t k1 = K.n;
    kara_plan(K, ma + h, mb + h, l, off + 2 * h);
    const uint32_t k2 = K.n;
    uint16_t       sa[EXT_MAX_DEGREE], sb[EXT_MAX_DEGREE];
    for (uint32_t i = 0; i < h; i++) {
        sa[i] = ma[i] | (i < l ? ma[h + i] : 0);
        sb[i] = mb[i] | (i < l ? mb[h + i] : 0);
    }
    kara_plan(K, sa, sb, h, off + h);
    // the terms of L and H, which have none elsewhere yet, at x^h less
    for (uint32_t k = k0; k < k2; k++) {
        const uint32_t from = k < k1 ? off : off + 2 * h;
        const uint32_t len = k < k1 ? 2 * h - 1 : 2 * l - 1;
        int8_t         x[2 * EXT_MAX_DEGREE - 1];
        for (uint32_t t = 0; t < len; t++)
            x[t] = K.g[from + t][k];
        for (uint32_t t = 0; t < len; t++)
            K.g[off + h + t][k] = (int8_t)(K.g[off + h + t][k] - x[t]);
    }
}

// d += a on planes: GF2's add vectorises only for distinct operands, its
// addmul by 1 does (1,719 against 4,874 instructions at 200 x 200), M8's
// addmul costs 3 adds
inline void acc_add(const Ops & op, packmat_mat d, packmat_mat a)
{
    if (d.f->kind == PACKMAT_GF2)
        op.addmul(d, a, 1);
    else
        op.add(d, d, a);
}

// Products of the plan for e whose sums have a nonzero plane of a and of
// b, ma and mb masks of them
inline uint32_t kara_count(uint32_t e, uint32_t ma, uint32_t mb)
{
    KaraPlan K;
    uint16_t m[EXT_MAX_DEGREE];
    for (uint32_t i = 0; i < EXT_MAX_DEGREE; i++)
        m[i] = (uint16_t)(1u << i);
    K.n = 0;
    kara_plan(K, m, m, e, 0);
    uint32_t n = 0;
    for (uint32_t k = 0; k < K.n; k++)
        n += (K.a[k] & ma) && (K.b[k] & mb);
    return n;
}

// Karatsuba where its products are fewer than those of nonzero planes,
// for factors whose products cost more than its plan and sums: from 20
// rows and columns, from 32 for e > 8 (kb23 on the Mac: GF(1024) at 16
// 1.35 the instructions of the plain products, at 32 0.64)
inline bool kara_shape(uint32_t e, uint32_t m, uint32_t k, uint32_t n)
{
    const uint32_t lo = e > 8 ? 32 : 20;
    return m >= lo && k >= lo && n >= lo;
}

// Scratch for kara_product: a sum of planes of a and of b and a product;
// for e = 2 one plane for the sum of a and later a product, one for b's
size_t
kara_scratch(const packmat_field * f, uint32_t m, uint32_t k, uint32_t n)
{
    const packmat_field * pf = ext_plane(f);
    const size_t          wa = (size_t)field_words(pf, m, k),
                 wb = (size_t)field_words(pf, k, n),
                 wd = (size_t)field_words(pf, m, n);
    const size_t words =
        f->degree == 2 ? (wa > wd ? wa : wd) + wb : wa + wb + wd;
    return words_bytes(words);
}

// The plan for e, with delta[c][k] the coefficient of plane c of d for
// product k: the terms of product k reduced by the polynomial
struct KaraReduced {
    KaraPlan K;
    uint32_t delta[EXT_MAX_DEGREE][KARA_MAX];

    explicit KaraReduced(const packmat_field * f)
    {
        const ExtArith ar(f);
        const uint32_t e = ar.e, p = ar.p;
        uint16_t       m[EXT_MAX_DEGREE];
        for (uint32_t i = 0; i < EXT_MAX_DEGREE; i++)
            m[i] = (uint16_t)(1u << i);
        K.n = 0;
        kara_plan(K, m, m, e, 0);
        // the digits of x^t
        uint32_t r[2 * EXT_MAX_DEGREE - 1][EXT_MAX_DEGREE];
        for (uint32_t t = 0; t + 1 < 2 * e; t++) {
            if (t < e)
                for (uint32_t c = 0; c < e; c++)
                    r[t][c] = c == t;
            else
                ar.digits(ar.exp[t], r[t]);
        }
        for (uint32_t c = 0; c < e; c++)
            for (uint32_t k = 0; k < K.n; k++) {
                int64_t x = 0;
                for (uint32_t t = 0; t + 1 < 2 * e; t++)
                    x += (int64_t)K.g[t][k] * r[t][c];
                x %= (int64_t)p;
                delta[c][k] = (uint32_t)(x < 0 ? x + p : x);
            }
    }
};

// d = a b by the Karatsuba plan, nza and nzb the masks of the nonzero
// planes. d is zero on entry. Out of line, as kara_product2: inlined, its
// locals took product_planes past 4 KiB of frame, whose pages a stack probe
// then touched on every call (M * N over GF(4) at 20 1.27x).
EXT_NOINLINE int kara_product(packmat_mat  d,
                              packmat_mat  a,
                              packmat_mat  b,
                              uint32_t     nza,
                              uint32_t     nzb,
                              void *       scratch,
                              Poll &       pl,
                              packmat_poll poll,
                              void *       data)
{
    const Planes      D(d), A(a), B(b);
    const Ops &       op = ops(D.pf);
    const KaraReduced R(d.f);
    const KaraPlan &  K = R.K;
    const uint32_t    e = D.e;
    uint64_t *        s = static_cast<uint64_t *>(scratch);
    const packmat_mat sa = packmat_mat_view(D.pf, s, a.nrows, a.ncols);
    const packmat_mat sb =
        packmat_mat_view(D.pf, s + A.words, b.nrows, b.ncols);
    const packmat_mat pr =
        packmat_mat_view(D.pf, s + A.words + B.words, d.nrows, d.ncols);
    void * ps = s + A.words + B.words + D.words;
    // the sum of the planes in mask x of P into t, or the plane itself
    auto sum = [&](const Planes & P, uint32_t x, packmat_mat t,
                   packmat_mat & out) {
        const unsigned i = ctz64(x);
        x &= x - 1;
        if (x == 0) {
            out = P[i];
            return;
        }
        const unsigned j = ctz64(x);
        x &= x - 1;
        op.add(t, P[i], P[j]);
        while (x) {
            acc_add(op, t, P[ctz64(x)]);
            x &= x - 1;
        }
        out = t;
    };
    for (uint32_t k = 0; k < K.n; k++) {
        const uint32_t xa = K.a[k] & nza, xb = K.b[k] & nzb;
        if (xa == 0 || xb == 0)
            continue;
        packmat_mat fa, fb;
        sum(A, xa, sa, fa);
        sum(B, xb, sb, fb);
        const int st = op.mul(pr, fa, fb, ps, poll, data);
        if (st != PACKMAT_OK)
            return st;
        uint32_t adds = 0;
        for (uint32_t c = 0; c < e; c++) {
            const uint32_t x = R.delta[c][k];
            if (x == 1)
                acc_add(op, D[c], pr);
            else if (x)
                op.addmul(D[c], pr, x);
            adds += x != 0;
        }
        // the sums and the additions to d
        if (pl.tick((uint64_t)popcount64(xa) * A.words +
                    (uint64_t)popcount64(xb) * B.words +
                    (uint64_t)adds * D.words))
            return PACKMAT_INTERRUPTED;
    }
    return PACKMAT_OK;
}

// e = 2 in two planes of scratch: x^2 = -c1 x - c0, so with P0 = A0 B0,
// P1 = A1 B1 and P2 = (A0 + A1)(B0 + B1), d0 = P0 - c0 P1 and d1 = P2 - P0
// - (1 + c1) P1
EXT_NOINLINE int kara_product2(packmat_mat  d,
                               packmat_mat  a,
                               packmat_mat  b,
                               void *       scratch,
                               Poll &       pl,
                               packmat_poll poll,
                               void *       data)
{
    const Planes      D(d), A(a), B(b);
    const Ops &       op = ops(D.pf);
    const ExtInfo &   xi = ext_info(d.f);
    const uint32_t    p = xi.p;
    uint64_t *        s = static_cast<uint64_t *>(scratch);
    const size_t      w1 = A.words > D.words ? A.words : D.words;
    const packmat_mat t1a = packmat_mat_view(D.pf, s, a.nrows, a.ncols);
    const packmat_mat t1d = packmat_mat_view(D.pf, s, d.nrows, d.ncols);
    const packmat_mat t2 = packmat_mat_view(D.pf, s + w1, b.nrows, b.ncols);
    void *            ps = s + w1 + B.words;
    op.add(t1a, A[0], A[1]);
    op.add(t2, B[0], B[1]);
    int st = op.mul(D[1], t1a, t2, ps, poll, data);
    if (st != PACKMAT_OK)
        return st;
    if (pl.tick(A.words + B.words))
        return PACKMAT_INTERRUPTED;
    st = op.mul(D[0], A[0], B[0], ps, poll, data);
    if (st != PACKMAT_OK)
        return st;
    if (p == 2)
        acc_add(op, D[1], D[0]);
    else
        op.sub(D[1], D[1], D[0]);
    st = op.mul(t1d, A[1], B[1], ps, poll, data);
    if (st != PACKMAT_OK)
        return st;
    const uint32_t c0 = (p - xi.conway[0]) % p,
                   c1 = (2 * p - 1 - xi.conway[1]) % p;
    if (c0)
        op.addmul(D[0], t1d, c0);
    if (c1)
        op.addmul(D[1], t1d, c1);
    if (pl.tick(3 * D.words))
        return PACKMAT_INTERRUPTED;
    return PACKMAT_OK;
}

EXT_NOINLINE int product_planes(packmat_mat  d,
                                packmat_mat  a,
                                packmat_mat  b,
                                void *       scratch,
                                packmat_poll poll,
                                void *       data)
{
    const Planes D(d), A(a), B(b);
    const Ops &  op = ops(D.pf);
    bool         nza[EXT_MAX_DEGREE], nzb[EXT_MAX_DEGREE];
    nonzero_planes(A, nza);
    nonzero_planes(B, nzb);
    Poll pl(poll, data);
    if (pl.tick(num_words(d) + num_words(a) + num_words(b)))
        return PACKMAT_INTERRUPTED;
    if (kara_shape(D.e, a.nrows, a.ncols, b.ncols)) {
        // Karatsuba if it needs fewer products than the nonzero planes
        uint32_t ma = 0, mb = 0;
        for (uint32_t i = 0; i < D.e; i++) {
            ma |= (uint32_t)nza[i] << i;
            mb |= (uint32_t)nzb[i] << i;
        }
        const uint32_t school = popcount64(ma) * popcount64(mb);
        if (ma == (1u << D.e) - 1 && mb == ma && D.e == 2)
            return kara_product2(d, a, b, scratch, pl, poll, data);
        if (D.e > 2 && kara_count(D.e, ma, mb) < school)
            return kara_product(d, a, b, ma, mb, scratch, pl, poll, data);
    }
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

// v * M and small products first, in a function without the frame of the
// others
int product(packmat_mat  d,
            packmat_mat  a,
            packmat_mat  b,
            void *       scratch,
            packmat_poll poll,
            void *       data)
{
    if (a.nrows == 1 && a.ncols > 0 && b.ncols > 0 &&
        vec_mul_fused(d.f, b.ncols)) {
        Poll      pl(poll, data);
        const int st = vec_mul(d, a, b, pl);
        if (st != PACKMAT_OK)
            packmat_zero(d);
        return st;
    }
    packmat_zero(d);
    if (a.nrows == 0 || a.ncols == 0 || b.ncols == 0)
        return PACKMAT_OK;
    if (small_gf2(a) && small_gf2(b)) {
        switch (d.f->degree) {
        case 2:
            mul_small<2>(d, a, b);
            break;
        case 3:
            mul_small<3>(d, a, b);
            break;
        case 4:
            mul_small<4>(d, a, b);
            break;
        case 8:
            mul_small<8>(d, a, b);
            break;
        default:
            mul_small<0>(d, a, b);
        }
        return PACKMAT_OK;
    }
    return product_planes(d, a, b, scratch, poll, data);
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
**  of e bits. Rows that share a unit: lanes of k bits, with v x^a in
**  every lane and parities of lanes. Wider rows bit-sliced: the 2e - 1
**  parities of the ANDs of plane a of a row with plane b of v, summed over
**  a + b, then the reduction. The bits of d gather in words of 64 rows.
*/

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

// Bit l k of x_c becomes the parity of lane l of x_c, bits [l k, l k + k),
// for c < e: windows of 1, 2, 4, ... bits, those of the binary expansion
// of k added at their offsets
template <unsigned E>
EXT_INLINE void lane_parities(uint64_t * x, uint32_t e, uint32_t k)
{
    uint64_t r[E ? E : EXT_MAX_DEGREE];
    for (uint32_t c = 0; c < (E ? E : e); c++)
        r[c] = 0;
    unsigned off = 0;
    for (uint32_t w = 1;; w <<= 1) {
        if (k & w) {
            for (uint32_t c = 0; c < (E ? E : e); c++)
                r[c] ^= x[c] >> off;
            off += w;
        }
        if (2 * w > k)
            break;
        for (uint32_t c = 0; c < (E ? E : e); c++)
            x[c] ^= x[c] >> w;
    }
    for (uint32_t c = 0; c < (E ? E : e); c++)
        x[c] = r[c];
}

// Bits l k of x, l < rpw, gathered to bits l; for k >= 8 by one product,
// whose terms meet at no position since rpw <= k
struct LaneGather {
    uint32_t k, rpw, top;
    uint64_t magic;

    LaneGather(uint32_t ncols, uint32_t r)
        : k(ncols), rpw(r), top(0), magic(0)
    {
        if (k < 8)
            return;
        // bits (k - 1) j, j < rpw, moved up to top - (k - 1) l
        top = (rpw - 1) * k;
        for (uint32_t l = 0; l < rpw; l++)
            magic = magic << (k - 1) | 1;
        magic <<= rpw - 1;
    }

    EXT_INLINE uint64_t operator()(uint64_t x) const
    {
        if (magic)
            return ((x * magic) >> top) & bit_range(0, rpw);
        // a running shift: loops over l k get hoisted and vectorised
        uint64_t r = 0;
        uint32_t sh = (rpw - 1) * k;
        for (uint32_t l = rpw; l-- > 0; sh -= k)
            r = r << 1 | ((x >> sh) & 1);
        return r;
    }
};

// Rows of at most 32 cells, E = e or 0 for any e. Word u of plane a of M
// holds rows u rpw + l, l < rpw, in lanes of k bits. With W_a = x^a v, the
// coefficient of x^c of d_i is the parity of lane i of R_c = sum_a M_a AND
// (plane c of W_a), whose planes stand in every lane: the reduction by the
// polynomial is done once, on W.
template <unsigned E>
EXT_NOINLINE int mat_mul_vec_lanes(const Planes & D,
                                   const Planes & M,
                                   const Planes & V,
                                   Poll &         pl)
{
    const ExtInfo & xi = ext_info(D.m.f);
    const uint32_t  e = E ? E : D.e, k = M.m.ncols;
    const uint64_t  nr = M.m.nrows;
    const uint32_t  rpw = layout_rpw(64, k);
    PACKMAT_ASSERT(k >= 1 && k <= 32);
    // bits l k, l < rpw, by doubling
    uint64_t low = 1;
    for (uint32_t have = 1; have < rpw; have *= 2)
        low |= low << (have * k);
    low &= bit_range(0, (rpw - 1) * k + 1);
    const LaneGather gather(k, rpw);
    // W[a][c]: x^(a + 1) = x x^a, x^e = sum conway[j] x^j
    uint64_t W[E ? E : EXT_MAX_DEGREE][E ? E : EXT_MAX_DEGREE];
    for (uint32_t c = 0; c < e; c++)
        W[0][c] = (V.m.w[c * V.words] & bit_range(0, k)) * low;
    for (uint32_t a = 1; a < e; a++) {
        const uint64_t top = W[a - 1][e - 1];
        for (uint32_t c = 0; c < e; c++)
            W[a][c] = (c ? W[a - 1][c - 1] : 0) ^ (xi.conway[c] ? top : 0);
    }
    const uint64_t * m = M.m.w;
    uint64_t *       d = D.m.w;
    const size_t     mw = M.words, dwords = D.words;
    for (uint64_t u = 0, i0 = 0; i0 < nr; u++, i0 += rpw) {
        uint64_t r[E ? E : EXT_MAX_DEGREE];
        for (uint32_t c = 0; c < e; c++)
            r[c] = 0;
        for (uint32_t a = 0; a < e; a++) {
            const uint64_t w = m[a * mw + u];
            for (uint32_t c = 0; c < e; c++)
                r[c] ^= w & W[a][c];
        }
        lane_parities<E>(r, e, k);
        const unsigned sh = (unsigned)(i0 % 64);
        const size_t   dw = (size_t)(i0 / 64);
        for (uint32_t c = 0; c < e; c++) {
            const uint64_t bits = gather(r[c] & low);
            d[c * dwords + dw] |= bits << sh;
            // rows past word dw, if any; the bits of absent rows are zero
            if (sh + rpw > 64 && (bits >> (64 - sh)) != 0)
                d[c * dwords + dw + 1] |= bits >> (64 - sh);
        }
        // e^2 ANDs of a word of M, e parities
        if (pl.tick((uint64_t)e * (e + 1)))
            return PACKMAT_INTERRUPTED;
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
            return mat_mul_vec_lanes<2>(D, M, V, pl);
        case 3:
            return mat_mul_vec_lanes<3>(D, M, V, pl);
        case 4:
            return mat_mul_vec_lanes<4>(D, M, V, pl);
        case 8:
            return mat_mul_vec_lanes<8>(D, M, V, pl);
        default:
            return mat_mul_vec_lanes<0>(D, M, V, pl);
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

// Ones in each byte of x
inline uint64_t byte_counts(uint64_t x)
{
    x -= (x >> 1) & 0x5555555555555555ull;
    x = (x & 0x3333333333333333ull) + ((x >> 2) & 0x3333333333333333ull);
    return (x + (x >> 4)) & 0x0f0f0f0f0f0f0f0full;
}

// Bit 0 of byte l of x to bit l; x has no other bits. The partial products
// meet at no position below 64.
inline uint64_t gather_bytes(uint64_t x)
{
    return (x * 0x0102040810204080ull) >> 56;
}

// True if the word of 8 rows from row i0 on fills the last of 64 rows or
// holds the last row
inline bool sh_last(uint64_t i0, uint64_t nr)
{
    return i0 % 64 == 56 || i0 + 8 >= nr;
}

// Rows of 8 cells, a byte each, 8 rows a word: the products of
// mat_mul_vec_gf3 for all 8, with counts and residues mod 3 by bytes
template <unsigned E>
EXT_NOINLINE int
mat_mul_vec_gf3_bytes(const Planes & D,
                      const Planes & M,
                      const uint64_t (*w1)[E ? E : EXT_MAX_DEGREE],
                      const uint64_t (*w2)[E ? E : EXT_MAX_DEGREE],
                      Poll & pl)
{
    const uint32_t e = E ? E : D.e;
    const uint64_t nr = M.m.nrows;
    const uint64_t B1 = 0x0101010101010101ull;
    // W in every byte
    uint64_t x1[E ? E : EXT_MAX_DEGREE][E ? E : EXT_MAX_DEGREE],
        x2[E ? E : EXT_MAX_DEGREE][E ? E : EXT_MAX_DEGREE];
    for (uint32_t a = 0; a < e; a++)
        for (uint32_t c = 0; c < e; c++) {
            x1[a][c] = (w1[a][c] & 0xff) * B1;
            x2[a][c] = (w2[a][c] & 0xff) * B1;
        }
    uint64_t o1[E ? E : EXT_MAX_DEGREE], o2[E ? E : EXT_MAX_DEGREE];
    for (uint32_t c = 0; c < e; c++)
        o1[c] = o2[c] = 0;
    for (uint64_t u = 0, i0 = 0; i0 < nr; u++, i0 += 8) {
        for (uint32_t c = 0; c < e; c++) {
            uint64_t p1 = 0, p2 = 0;
            for (uint32_t a = 0; a < e; a++) {
                const uint64_t * w = M.m.w + a * M.words + 2 * u;
                const uint64_t   z1 = (w[0] & x1[a][c]) | (w[1] & x2[a][c]);
                const uint64_t   z2 = (w[0] & x2[a][c]) | (w[1] & x1[a][c]);
                Gf3::add(p1, p2, p1, p2, z1, z2);
            }
            // per byte p1 + 2 p2 <= 24, then mod 3 as 4 = 1 mod 3
            uint64_t t = byte_counts(p1) + 2 * byte_counts(p2);
            t = (t & 3 * B1) + ((t >> 2) & 0x3f * B1);
            t = (t & 3 * B1) + ((t >> 2) & 0x3f * B1);
            t = (t & 3 * B1) + ((t >> 2) & 0x3f * B1);
            t -= 3 * (((t + 0x7d * B1) >> 7) & B1);
            const unsigned sh = (unsigned)(i0 % 64);
            o1[c] |= gather_bytes(t & B1) << sh;
            o2[c] |= gather_bytes((t >> 1) & B1) << sh;
        }
        if (sh_last(i0, nr)) {
            uint64_t * dw = D.m.w + 2 * (i0 / 64);
            for (uint32_t c = 0; c < e; c++) {
                dw[c * D.words] = o1[c];
                dw[c * D.words + 1] = o2[c];
                o1[c] = o2[c] = 0;
            }
        }
        // e^2 products of words, e counts
        if (pl.tick((uint64_t)e * (1 + e)))
            return PACKMAT_INTERRUPTED;
    }
    return PACKMAT_OK;
}

// With W_a = x^a v, the coefficient of x^c of d_i is the sum over a of the
// dot products of plane a of row i with plane c of W_a: no reduction per
// row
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
    // the ones and the twos of W[a][c]; x^e = -sum conway[j] x^j
    uint64_t w1[E ? E : EXT_MAX_DEGREE][E ? E : EXT_MAX_DEGREE],
        w2[E ? E : EXT_MAX_DEGREE][E ? E : EXT_MAX_DEGREE];
    for (uint32_t c = 0; c < e; c++) {
        w1[0][c] = V.m.w[c * V.words];
        w2[0][c] = V.m.w[c * V.words + 1];
    }
    for (uint32_t a = 1; a < e; a++) {
        const uint64_t t1 = w1[a - 1][e - 1], t2 = w2[a - 1][e - 1];
        for (uint32_t c = 0; c < e; c++) {
            uint64_t x1 = c ? w1[a - 1][c - 1] : 0,
                     x2 = c ? w2[a - 1][c - 1] : 0;
            // + (3 - conway[c]) top: 2 top is -top, the planes swapped
            if (xi.conway[c] == 2)
                Gf3::add(x1, x2, x1, x2, t1, t2);
            else if (xi.conway[c] == 1)
                Gf3::add(x1, x2, x1, x2, t2, t1);
            w1[a][c] = x1;
            w2[a][c] = x2;
        }
    }
    if (k == 8)
        return mat_mul_vec_gf3_bytes<E>(D, M, w1, w2, pl);
    uint64_t wn[E ? E : EXT_MAX_DEGREE][E ? E : EXT_MAX_DEGREE];
    for (uint32_t a = 0; a < e; a++)
        for (uint32_t c = 0; c < e; c++)
            wn[a][c] = w1[a][c] | w2[a][c];
    // the bits of d for 64 rows, stored at the 64th row and the last
    uint64_t o1[E ? E : EXT_MAX_DEGREE], o2[E ? E : EXT_MAX_DEGREE];
    for (uint32_t c = 0; c < e; c++)
        o1[c] = o2[c] = 0;
    uint64_t i = 0;
    for (size_t u = 0; i < nr; u++) {
        for (uint32_t l = 0; l < rpw && i < nr; l++, i++) {
            uint64_t r1[E ? E : EXT_MAX_DEGREE], rn[E ? E : EXT_MAX_DEGREE];
            for (uint32_t a = 0; a < e; a++) {
                const uint64_t * w = M.m.w + a * M.words + 2 * u;
                r1[a] = (w[0] >> (l * k)) & lane;
                rn[a] = r1[a] | ((w[1] >> (l * k)) & lane);
            }
            for (uint32_t c = 0; c < e; c++) {
                // cells nonzero in both count 1 if equal, 2 if not
                uint32_t s = 0;
                for (uint32_t a = 0; a < e; a++) {
                    const uint64_t nz = rn[a] & wn[a][c];
                    s += popcount64(nz) + popcount64(nz & (r1[a] ^ w1[a][c]));
                }
                s %= 3;
                o1[c] |= (uint64_t)(s & 1) << (i % 64);
                o2[c] |= (uint64_t)(s >> 1) << (i % 64);
            }
            if (i % 64 == 63 || i + 1 == nr) {
                uint64_t * dw = D.m.w + 2 * (i / 64);
                for (uint32_t c = 0; c < e; c++) {
                    dw[c * D.words] = o1[c];
                    dw[c * D.words + 1] = o2[c];
                    o1[c] = o2[c] = 0;
                }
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
// buffers on the stack; d is zero
EXT_NOINLINE int mat_mul_vec_planes(packmat_mat  d,
                                    packmat_mat  m,
                                    packmat_mat  v,
                                    packmat_poll poll,
                                    void *       data)
{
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

// m * v on all planes at once first, in a function without the frame of
// the others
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
    return mat_mul_vec_planes(d, m, v, poll, data);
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

/****************************************************************************
**
**  Elimination by blocks of pivots, for rows of whole units, with the
**  outputs of echelon.cc's code: the same pivots, row swaps and rows.
**
**  A block starts at column c0 with rank r so far and takes the pivots of
**  the consecutive columns c0, c0 + 1, ..., at most B of them; it ends at a
**  column without pivot, which is skipped, or at the last row. The search
**  finds the pivot of column c0 + j as echelon.cc does, changing rows only
**  by swaps: a row's entry there, reduced by the block's pivots so far, is
**  its raw entry minus its raw entries at the earlier pivot columns times
**  column j of Q, the pivot rows' windows [c0, c0 + B) reduced among
**  themselves (the identity at the pivot columns). Vector x of QG is [Q_x |
**  G_x], G = A^-1 for the block A of the raw pivot rows at the pivot
**  columns, so that Q is G times their windows.
**
**  Then every other row that echelon.cc clears, of raw entries z at the
**  pivot columns, loses z G R, R the raw pivot rows: a pass over at most rc
**  rows gathers their Z, forms A = Z G, and subtracts the product A R a
**  chunk of columns at a time, by Karatsuba where it pays. The pivot rows
**  become X G R in the last pass, as the first rows of its A: X = I for the
**  reduced form and the inverse, X = U without PACKMAT_ECHELON_REDUCED, row
**  j of U that of Q when j became a pivot, as echelon.cc leaves them. Rank
**  and determinant leave them as they are. The inverse is Gauss-Jordan in
**  place: R holds the identity at the pivot columns, so that the pivot rows
**  get G there, and the other rows, zeroed there first, -z G.
**
**  A product whose scratch, which the plane kinds' routes size by shape,
**  does not fit in the plan's goes by halves of the columns, then by rows.
**
**  Polls: a search ticks the cells it reads (GF2 planes: words and
**  parities), swaps, operations of QG, copies and subtractions their words,
**  a product its words times k / 8; products of more than one row also
**  poll by themselves. Without ECHELON_STOP_ANYWHERE a stop returns at the
**  end of the search or pivot it comes in, or of the block's bulk.
*/

// The cells of a matrix of planes of `words` words, rows of `stride` words
template <class C>
struct RowCells {
    uint64_t * w;
    size_t     words, stride;
    uint32_t   e, p, cpw;

    RowCells(const Planes & P, uint32_t cells)
        : w(P.m.w), words(P.words),
          stride((size_t)layout_stride(cells, P.m.ncols) * C::UW), e(P.e),
          p(ext_info(P.m.f).p), cpw(cells)
    {
    }

    EXT_INLINE uint64_t get(uint32_t i, uint32_t j) const
    {
        return get_at(i * stride + j / cpw * C::UW, j % cpw);
    }

    // the cell c of the units at word u of the planes
    EXT_INLINE uint64_t get_at(size_t u, unsigned c) const
    {
        uint64_t x = 0;
        if (C::TWO) {
            for (uint32_t t = 0; t < e; t++)
                x |= ((w[u + t * words] >> c) & 1) << t;
            return x;
        }
        for (uint32_t t = e; t-- > 0;)
            x = x * p + C::get(w + u + t * words, c);
        return x;
    }
};

// Most pivots per block
const uint32_t BLOCK_MAX = 128;

// The block elimination's buffers, for B pivots a block, chunks of cc
// columns (whole units) and passes of at most rc rows: QG (B vectors of 2B
// cells); G, U's rows as recorded, and U or I (B x B); R (B x cc); Z and A
// (rc x B); T (rc x cc); a vector of B and one of cc cells; and the
// products' scratch for rc x B by B x B and by B x cc. Words.
struct BlockPlan {
    uint32_t B, cc, rc;
    size_t   qg, g, r, z, t, v, prod;

    size_t words() const
    {
        return qg + 3 * g + r + 2 * z + t + v + prod;
    }
};

const size_t BLOCK_WORDS = ((size_t)256 << 10) / sizeof(uint64_t);

BlockPlan
block_size(const packmat_field * f, uint32_t B, uint32_t units, uint32_t rc)
{
    BlockPlan P;
    P.B = B;
    P.cc = units * ext_plane(f)->cpw;
    P.rc = rc;
    P.qg = (size_t)B * field_words(f, 1, 2 * B);
    P.g = field_words(f, B, B);
    P.r = field_words(f, B, P.cc);
    P.z = field_words(f, rc, B);
    P.t = field_words(f, rc, P.cc);
    P.v = field_words(f, 1, B) + field_words(f, 1, B > P.cc ? B : P.cc);
    // the plane kinds' routes change with the rows of a (PK, GF3): the
    // most over rows 2^k and rc
    size_t m = 0;
    for (uint64_t h = 1;; h = 2 * h < rc ? 2 * h : rc) {
        const size_t a = mul_scratch(f, (uint32_t)h, B, B),
                     b = mul_scratch(f, (uint32_t)h, B, P.cc);
        m = a > m ? a : m;
        m = b > m ? b : m;
        if (h == rc)
            break;
    }
    if (ext_block_override[1]) {
        const size_t a = mul_scratch(f, 1, B, B), b = mul_scratch(f, 1, B, P.cc);
        m = a > b ? a : b;
    }
    P.prod = m == SIZE_MAX ? BLOCK_WORDS : (m + 7) / 8;
    return P;
}

// Pivots per block: the panel costs about n B row operations of 2B cells,
// the bulk n^3 / B for its products' tables and copies; on the Mac (kb24),
// 2 sqrt(d) for the smaller dimension d, 2.5 sqrt(d) for the inverse,
// whose blocks update all rows, at most 64
inline uint32_t block_width(uint32_t d, bool inverse)
{
    uint32_t r = 0;
    for (uint32_t bit = 1u << 15; bit; bit >>= 1)
        if ((uint64_t)(r | bit) * (r | bit) <= d)
            r |= bit;
    const uint32_t B = inverse ? (5 * r + 1) / 2 : 2 * r;
    return B < 8 ? 8 : B > 64 ? 64 : B;
}

// The plan for nrows x ncols, ncols > cpw / 2, and a t of nrows columns.
// A pass works on the matrix A of its rows, a chunk on the pivot rows' R
// at its columns: each product repeats the work of one on A and of the
// other on R (copies, tables, panels), rows * width * (1/cc + 1/rc) in
// all. So of rc = all rows and its halves down to B + 1, with the widest
// cc that then fits in 256 KiB as bisection finds it, the one that
// minimises 1/cc + 1/rc. The products' scratch changes with their route,
// so a wider cc may fit as well (GF(4), B 64, rc 733: 5 and 7 units fit,
// 6 do not); scanning for it costs more than it gains.
BlockPlan block_plan(const packmat_field * f,
                     uint32_t              nrows,
                     uint32_t              ncols,
                     bool                  inverse)
{
    const uint32_t cpw = ext_plane(f)->cpw;
    const uint32_t d = nrows < ncols ? nrows : ncols;
    const uint32_t bmax = ext_block_override[0] ? ext_block_override[0]
                                                : block_width(d, inverse);
    const uint32_t B = d < bmax ? d : bmax;
    const uint32_t width = ncols > nrows ? ncols : nrows;
    // a chunk fits in at most BLOCK_WORDS units (R takes a word a unit), so
    // units * cpw stays below 2^32
    const uint32_t units = (width - 1) / cpw + 1 < BLOCK_WORDS
                               ? (width - 1) / cpw + 1
                               : (uint32_t)BLOCK_WORDS;
    BlockPlan      best = block_size(f, B, 1, B + 1);
    uint64_t       score = ~(uint64_t)0;    // 2^40 (1/cc + 1/rc)
    // the last pass takes the B pivot rows too
    const uint64_t all = (uint64_t)nrows + B;
    for (uint32_t rc = all >> 32 ? ~(uint32_t)0 : (uint32_t)all;;) {
        uint32_t lo = 1, hi = units;
        if (block_size(f, B, 1, rc).words() <= BLOCK_WORDS) {
            while (lo < hi) {
                const uint32_t mid = lo + (hi - lo + 1) / 2;
                if (block_size(f, B, mid, rc).words() <= BLOCK_WORDS)
                    lo = mid;
                else
                    hi = mid - 1;
            }
            const uint64_t x = ((uint64_t)1 << 40) / ((uint64_t)lo * cpw) +
                               ((uint64_t)1 << 40) / rc;
            if (x < score) {
                score = x;
                best = block_size(f, B, lo, rc);
            }
        }
        if (rc <= B + 1)
            break;
        // rc / 2 rounded up; rc + 1 wraps at the clamped start
        const uint32_t half = rc / 2 + (rc & 1);
        rc = half > B + 1 ? half : B + 1;
    }
    return best;
}

// d -= a on n words of the plane kind pf, whole units
void plane_sub(const packmat_field * pf,
               uint64_t *            d,
               const uint64_t *      a,
               size_t                n)
{
    switch (pf->kind) {
    case PACKMAT_GF2:
        for (size_t k = 0; k < n; k++)
            d[k] ^= a[k];
        return;
    case PACKMAT_GF3:
        Gf3::sub_units(d, d, a, n / 2);
        return;
    case PACKMAT_PK:
        Pk::sub_words(*pf, d, d, a, n);
        return;
    default: {
        const packmat_mat v =
            packmat_mat_view(pf, d, 1, (uint32_t)n * pf->cpw);
        ops(pf).sub(v, v,
                    packmat_mat_view(pf, const_cast<uint64_t *>(a), 1,
                                     (uint32_t)n * pf->cpw));
    }
    }
}

// Cells [c, c + len) of a plane row zeroed, cells of `bits` bits, `uw`
// words a unit
void plane_clear(uint64_t * row,
                 unsigned   uw,
                 uint32_t   cpw,
                 unsigned   bits,
                 uint32_t   c,
                 uint32_t   len)
{
    while (len > 0) {
        const uint32_t k = c % cpw, l = cpw - k < len ? cpw - k : len;
        const uint64_t mask =
            (l * bits == 64 ? ~(uint64_t)0
                            : (((uint64_t)1 << (l * bits)) - 1))
            << (k * bits);
        uint64_t * u = row + (size_t)(c / cpw) * uw;
        for (unsigned w = 0; w < uw; w++)
            u[w] &= ~mask;
        c += l;
        len -= l;
    }
}

// QG's row operations for a new pivot b, on rows of e planes of `words`
// words, vw apart: row b += zs[x] row x for x < b, then times inv; then
// row x += ys[x] row b
typedef void QgPivot(const packmat_field * f,
                     uint64_t *            qg,
                     size_t                vw,
                     size_t                words,
                     uint32_t              b,
                     const uint64_t *      zs,
                     const uint64_t *      ys,
                     uint64_t              inv);

template <class Mul>
EXT_NOINLINE void qg_pivot(const packmat_field * f,
                           uint64_t *            qg,
                           size_t                vw,
                           size_t                words,
                           uint32_t              b,
                           const uint64_t *      zs,
                           const uint64_t *      ys,
                           uint64_t              inv)
{
    uint64_t * rb = qg + b * vw;
    for (uint32_t x = 0; x < b; x++)
        if (zs[x])
            short_vec_pass<true>(rb, qg + x * vw, words, Mul(f, zs[x]));
    if (inv != 1)
        short_vec_pass<false>(rb, rb, words, Mul(f, inv));
    for (uint32_t x = 0; x < b; x++)
        if (ys[x])
            short_vec_pass<true>(qg + x * vw, rb, words, Mul(f, ys[x]));
}

// Any field, by the kind's vector operations
void qg_pivot_any(const packmat_field * f,
                  uint64_t *            qg,
                  size_t                vw,
                  size_t                words,
                  uint32_t              b,
                  const uint64_t *      zs,
                  const uint64_t *      ys,
                  uint64_t              inv)
{
    const Ops &    op = ops(f);
    const uint32_t n = (uint32_t)(words / unit_words(ext_plane(f))) *
                       ext_plane(f)->cpw;
    auto row = [&](uint32_t x) {
        return packmat_mat_view(f, qg + x * vw, 1, n);
    };
    for (uint32_t x = 0; x < b; x++)
        if (zs[x])
            op.addmul(row(b), row(x), zs[x]);
    if (inv != 1)
        op.scale(row(b), row(b), inv);
    for (uint32_t x = 0; x < b; x++)
        if (ys[x])
            op.addmul(row(x), row(b), ys[x]);
}

struct QgPick {
    QgPivot ** out;
    template <class Mul>
    void run(const packmat_field *, uint64_t) const
    {
        *out = qg_pivot<Mul>;
    }
};

QgPivot * qg_pivot_of(const packmat_field * f)
{
    QgPivot * fn = qg_pivot_any;
    if (f->short_ops)
        with_short_mul(f, 1, QgPick{ &fn });
    return fn;
}

// Rows [t, t + n) of a pass's A and T belong to rows [x, x + n) of the
// matrix
struct Run {
    uint32_t t, x, n;
};

template <class C>
struct BlockElim {
    const packmat_field * const f;
    const packmat_field * const pf;
    const Ops &                 op;
    const ExtArith              ar;
    const uint32_t              e, cpw;
    const packmat_mat           m;
    packmat_mat * const         t;
    const uint32_t              nr, nc;
    const RowCells<C>           at;
    const BlockPlan             plan;
    QgPivot * const             qg_op;
    uint64_t *                  qw;    // QG: B vectors, vw words apart
    size_t                      vw, vwords;       // words a vector, a plane
    uint64_t                    ys[BLOCK_MAX];    // -Q[x][b]
    packmat_mat                 G, X;             // X: U or I
    uint64_t *                  uw;               // U's rows as recorded
    uint64_t *                  rw;
    uint64_t *                  zw;
    uint64_t *                  aw;
    uint64_t *                  tw;
    uint64_t *                  vv;    // a vector of B cells, then of cc
    void *                      ps;
    Poll                        pl;
    bool                        anywhere, stop, keep, reduced, inverse;
    uint32_t                    r, c0, b, W;
    uint64_t                    det;
    bool                        odd;

    BlockElim(packmat_mat   mm,
              packmat_mat * tt,
              bool          inv,
              void *        scratch,
              packmat_poll  poll,
              void *        data)
        : f(mm.f), pf(ext_plane(mm.f)), op(ops(mm.f)), ar(mm.f),
          e(mm.f->degree), cpw(ext_plane(mm.f)->cpw), m(mm), t(tt),
          nr(mm.nrows), nc(mm.ncols), at(Planes(mm), ext_plane(mm.f)->cpw),
          plan(block_plan(mm.f, mm.nrows, mm.ncols, inv)),
          qg_op(qg_pivot_of(mm.f)), pl(poll, data), anywhere(false),
          stop(false), keep(true), reduced(false), inverse(false), r(0),
          c0(0), b(0), W(0), det(1), odd(false)
    {
        const uint32_t B = plan.B;
        uint64_t *     s = static_cast<uint64_t *>(scratch);
        qw = s;
        vw = field_words(f, 1, 2 * B);
        vwords = field_words(pf, 1, 2 * B);
        s += plan.qg;
        G = packmat_mat_view(f, s, B, B);
        s += plan.g;
        X = packmat_mat_view(f, s, B, B);
        s += plan.g;
        uw = s;
        s += plan.g;
        rw = s;
        s += plan.r;
        zw = s;
        s += plan.z;
        aw = s;
        s += plan.z;
        tw = s;
        s += plan.t;
        vv = s;
        s += plan.v;
        ps = s;
    }

    // Count w word operations; true if the caller must stop now. Without
    // `anywhere` the caller checks `stop` where it may return, and there
    // are no further polls.
    bool tick(uint64_t w)
    {
        if (!stop && pl.tick(w))
            stop = true;
        return stop && anywhere;
    }

    // Vector x of QG, and its cell c
    packmat_mat qrow(uint32_t x) const
    {
        return packmat_mat_view(f, qw + x * vw, 1, 2 * plan.B);
    }

    uint64_t qcell(uint32_t x, uint32_t c) const
    {
        const uint64_t * u = qw + x * vw + c / cpw * C::UW;
        const unsigned   k = c % cpw;
        uint64_t         y = 0;
        if (C::TWO) {
            for (uint32_t s = 0; s < e; s++)
                y |= ((u[s * vwords] >> k) & 1) << s;
            return y;
        }
        for (uint32_t s = e; s-- > 0;)
            y = y * ar.p + C::get(u + s * vwords, k);
        return y;
    }

    // The poll of the products: the caller's, until it asks to stop
    static int poll_fwd(void * data)
    {
        BlockElim * E = static_cast<BlockElim *>(data);
        if (!E->stop && E->pl.poll(E->pl.data))
            E->stop = true;
        return E->stop && E->anywhere;
    }

    bool fits(uint32_t rows, uint32_t k, uint32_t cols) const
    {
        return mul_scratch(f, rows, k, cols) <= plan.prod * sizeof(uint64_t);
    }

    // d = a x, by rows if the product's scratch does not fit. The products
    // poll by themselves, and tick their words times k / 8 here, so that
    // many small ones poll too. By rows, x has at most max(B, cpw) columns
    // (apply halves wider ones): such products of one row do not poll, so
    // each row ticks its share.
    int mul(packmat_mat d, packmat_mat a, packmat_mat x)
    {
        const uint64_t work = (uint64_t)num_words(d) * (a.ncols / 8 + 1) +
                              num_words(a) + num_words(x);
        if (fits(a.nrows, a.ncols, x.ncols)) {
            if (tick(work))
                return PACKMAT_INTERRUPTED;
            const int st = op.mul(d, a, x, ps, pl.poll ? poll_fwd : 0, this);
            PACKMAT_ASSERT(st != PACKMAT_OK || packmat_check_invariants(d));
            return st;
        }
        const packmat_mat v = packmat_mat_view(f, vv, 1, a.ncols);
        const packmat_mat w =
            packmat_mat_view(f, vv + field_words(f, 1, plan.B), 1, x.ncols);
        PACKMAT_ASSERT(fits(1, a.ncols, x.ncols));
        // the row copies leave d's unused cells as they were
        packmat_zero(d);
        packmat_zero(v);
        for (uint32_t i = 0; i < a.nrows; i++) {
            op.copy_submatrix(v, a, packmat_range(0, 1), packmat_range(i, 1),
                              packmat_range(0, a.ncols),
                              packmat_range(0, a.ncols));
            const int st = op.mul(w, v, x, ps, 0, 0);
            PACKMAT_ASSERT(st == PACKMAT_OK);
            (void)st;
            op.copy_submatrix(d, w, packmat_range(i, 1), packmat_range(0, 1),
                              packmat_range(0, x.ncols),
                              packmat_range(0, x.ncols));
            if (tick(work / a.nrows + 1))
                return PACKMAT_INTERRUPTED;
        }
        PACKMAT_ASSERT(packmat_check_invariants(d));
        return PACKMAT_OK;
    }

    // The first row from r + b on whose entry at c0 + b, reduced by the
    // block's pivots, is nonzero, and that entry in *v; nr if none, -1 if
    // the caller must stop now
    int64_t search(uint64_t * v)
    {
        if (C::TWO && b > 0 && b <= 64)
            return search_bits(v);
        const uint32_t c = c0 + b;
        uint64_t *     q = ys;
        for (uint32_t x = 0; x < b; x++)
            q[x] = ar.neg(qcell(x, b));
        for (uint32_t i = r + b; i < nr; i++) {
            uint64_t s = at.get(i, c);
            for (uint32_t x = 0; x < b; x++) {
                if (q[x] == 0)
                    continue;
                const uint64_t z = at.get(i, c0 + x);
                if (z)
                    s = ar.add(s, ar.mul(z, q[x]));
            }
            // b + 1 cells of e planes
            if (tick((uint64_t)(b + 1) * e))
                return -1;
            if (s) {
                *v = s;
                return i;
            }
        }
        return nr;
    }

    // search for GF2 planes and b <= 64: the reduced entry from words, z
    // the row's bits at the pivot columns in each plane, q those of column
    // b of Q: sum over planes a, c of the parity of z_a AND q_c times x^(a+c)
    int64_t search_bits(uint64_t * v)
    {
        const uint32_t c = c0 + b;
        uint64_t       q[EXT_MAX_DEGREE] = { 0 };
        const size_t   qo = b / 64;
        const unsigned qs = b % 64;
        for (uint32_t x = 0; x < b; x++) {
            const uint64_t * u = qw + x * vw + qo;
            uint64_t         y = 0;
            for (uint32_t s = 0; s < e; s++) {
                const uint64_t bit = (u[s * vwords] >> qs) & 1;
                q[s] |= bit << x;
                y |= bit << s;
            }
            ys[x] = y;
        }
        const size_t   k = c0 / 64, ck = c / 64;
        const unsigned s0 = c0 % 64, cs = c % 64;
        const uint64_t mask = bit_range(0, b);
        for (uint32_t i = r + b; i < nr; i++) {
            const uint64_t * row = at.w + i * at.stride;
            uint64_t         z[EXT_MAX_DEGREE], cell = 0, par = 0;
            for (uint32_t s = 0; s < e; s++) {
                const uint64_t * w = row + s * at.words;
                uint64_t         x = w[k] >> s0;
                if (s0 + b > 64)
                    x |= w[k + 1] << (64 - s0);
                z[s] = x & mask;
                cell |= ((w[ck] >> cs) & 1) << s;
            }
            for (uint32_t a = 0; a < e; a++)
                for (uint32_t d = 0; d < e; d++)
                    par ^= (uint64_t)(popcount64(z[a] & q[d]) & 1) << (a + d);
            for (uint32_t k2 = 0; par; k2++, par >>= 1)
                if (par & 1)
                    cell ^= ar.exp[k2];
            // e words, e^2 parities
            if (tick((uint64_t)e * (e + 1)))
                return -1;
            if (cell) {
                *v = cell;
                return i;
            }
        }
        return nr;
    }

    // Row i, of reduced entry v at column c0 + b, becomes pivot b: swapped
    // to row r + b, its window and e_b into vector b of QG, reduced by the
    // vectors before it, normed, and they by it. True if the caller must
    // stop now.
    bool add_pivot(uint32_t i, uint64_t v)
    {
        const uint32_t R = r + b, B = plan.B;
        if (i != R) {
            op.swap_rows(m, i, R);
            if (t)
                op.swap_rows(*t, i, R);
            odd = !odd;
            if (tick(num_words(m) / nr + (t ? num_words(*t) / nr : 0)))
                return true;
        }
        det = ar.mul(det, v);
        const packmat_mat u = qrow(b);
        op.copy_submatrix(u, m, packmat_range(0, 1), packmat_range(R, 1),
                          packmat_range(0, W), packmat_range(c0, W));
        ext_mat_set(u, 0, B + b, 1);
        // ys, from the search, are the vectors' entries at column b, negated
        uint64_t zs[BLOCK_MAX];
        for (uint32_t x = 0; x < b; x++)
            zs[x] = ar.neg(at.get(R, c0 + x));
        qg_op(f, qw, vw, vwords, b, zs, ys, ar.inv(v));
        if (keep && !reduced && !inverse)
            op.copy_submatrix(packmat_mat_view(f, uw, B, B), u,
                              packmat_range(b, 1), packmat_range(0, 1),
                              packmat_range(0, B), packmat_range(0, B));
        b++;
        return tick((uint64_t)(2 * b + 1) * vw);
    }

    // Rows [s, s + n) of x -= rows [i, i + n) of T, the first `used`
    // columns of T at columns cA on, whole units
    bool subtract(packmat_mat x,
                  uint32_t    s,
                  uint32_t    cA,
                  packmat_mat T,
                  uint32_t    i,
                  uint32_t    n,
                  uint32_t    used)
    {
        const size_t uwp = unit_words(pf);
        const size_t xs = (size_t)layout_stride(cpw, x.ncols) * uwp;
        const size_t xp = (size_t)field_words(pf, x.nrows, x.ncols);
        const size_t ts = (size_t)layout_stride(cpw, T.ncols) * uwp;
        const size_t tp = (size_t)field_words(pf, T.nrows, T.ncols);
        const size_t off = (size_t)(cA / cpw) * uwp;
        const size_t w = (size_t)(used / cpw) * uwp;
        for (uint32_t j = 0; j < e; j++)
            for (uint32_t k = 0; k < n; k++)
                plane_sub(pf, x.w + j * xp + (s + k) * xs + off,
                          T.w + j * tp + (i + k) * ts, w);
        return tick((uint64_t)e * n * w);
    }

    // Columns [cA, cB) of x (m or t), cA at a unit: T = A R for the raw
    // pivot rows R there, with the identity at the pivot columns if
    // `ident`; with xb > 0 its first b rows become the pivot rows, the
    // runs lose theirs. Halves of the columns while the product's scratch
    // does not fit. Not OK only if the caller must stop now.
    int apply(packmat_mat x,
              uint32_t    cA,
              uint32_t    cB,
              bool        ident,
              packmat_mat A,
              uint32_t    xb,
              const Run * runs,
              unsigned    nruns)
    {
        const uint32_t B = plan.B;
        const uint32_t width = cB - cA;
        const uint32_t used = (width + cpw - 1) / cpw * cpw;
        if (used > cpw && !fits(A.nrows, B, used)) {
            const uint32_t mid = cA + used / cpw / 2 * cpw;
            const int st = apply(x, cA, mid, ident, A, xb, runs, nruns);
            return st != PACKMAT_OK
                       ? st
                       : apply(x, mid, cB, ident, A, xb, runs, nruns);
        }
        const packmat_mat R = packmat_mat_view(f, rw, B, used);
        packmat_zero(R);
        op.copy_submatrix(R, x, packmat_range(0, b), packmat_range(r, b),
                          packmat_range(0, width), packmat_range(cA, width));
        if (ident) {
            const uint32_t lo = c0 > cA ? c0 : cA;
            const uint32_t hi = c0 + b < cB ? c0 + b : cB;
            if (lo < hi)
                op.copy_submatrix(R, X, packmat_range(0, b),
                                  packmat_range(0, b),
                                  packmat_range(lo - cA, hi - lo),
                                  packmat_range(lo - c0, hi - lo));
        }
        if (tick((uint64_t)num_words(R)))
            return PACKMAT_INTERRUPTED;
        const packmat_mat T = packmat_mat_view(f, tw, A.nrows, used);
        const int         st = mul(T, A, R);
        if (st != PACKMAT_OK)
            return st;
        if (xb) {
            op.copy_submatrix(x, T, packmat_range(r, b), packmat_range(0, b),
                              packmat_range(cA, width),
                              packmat_range(0, width));
            if (tick((uint64_t)num_words(T) / A.nrows * b))
                return PACKMAT_INTERRUPTED;
        }
        for (unsigned k = 0; k < nruns; k++)
            if (subtract(x, runs[k].x, cA, T, runs[k].t, runs[k].n, used))
                return PACKMAT_INTERRUPTED;
        return PACKMAT_OK;
    }

    // A pass: the runs' rows at the pivot columns, after xb rows of X, into
    // Z, then A = Z G; their cells at the pivot columns zeroed for the
    // inverse; then the chunks of t and of m from column lo
    int pass(uint32_t xb, const Run * runs, unsigned nruns, uint32_t rows)
    {
        const uint32_t    B = plan.B;
        const packmat_mat Z = packmat_mat_view(f, zw, rows, B);
        const packmat_mat A = packmat_mat_view(f, aw, rows, B);
        // the copies write whole words only if b = B fills them
        if (b < B || B % cpw)
            packmat_zero(Z);
        if (xb)
            op.copy_submatrix(Z, X, packmat_range(0, b), packmat_range(0, b),
                              packmat_range(0, b), packmat_range(0, b));
        for (unsigned k = 0; k < nruns; k++)
            op.copy_submatrix(Z, m, packmat_range(runs[k].t, runs[k].n),
                              packmat_range(runs[k].x, runs[k].n),
                              packmat_range(0, b), packmat_range(c0, b));
        if (tick((uint64_t)num_words(Z)))
            return PACKMAT_INTERRUPTED;
        int st = mul(A, Z, G);
        if (st != PACKMAT_OK)
            return st;
        if (inverse) {
            const Planes M(m);
            const size_t s =
                (size_t)layout_stride(cpw, nc) * unit_words(pf);
            for (unsigned k = 0; k < nruns; k++)
                for (uint32_t j = 0; j < e; j++)
                    for (uint32_t i = 0; i < runs[k].n; i++)
                        plane_clear(m.w + j * M.words + (runs[k].x + i) * s,
                                    unit_words(pf), cpw,
                                    pf->kind == PACKMAT_GF3 ? 1 : pf->bits,
                                    c0, b);
        }
        if (t && st == PACKMAT_OK)
            st =
                ext_chunks(0, t->ncols, plan.cc, [&](uint32_t c, uint32_t d) {
                    return apply(*t, c, d, false, A, xb, runs, nruns);
                });
        if (st != PACKMAT_OK)
            return st;
        return ext_chunks(inverse ? 0 : c0 / cpw * cpw, nc, plan.cc,
                          [&](uint32_t c, uint32_t d) {
                              return apply(m, c, d, inverse, A, xb, runs,
                                           nruns);
                          });
    }

    // The block's pivot rows and the rows that echelon.cc clears, in
    // passes of at most rc rows, the pivot rows' in the last
    int bulk()
    {
        const uint32_t B = plan.B;
        packmat_zero(G);
        packmat_zero(X);
        for (uint32_t x = 0; x < b; x++)
            op.copy_submatrix(G, qrow(x), packmat_range(x, 1),
                              packmat_range(0, 1), packmat_range(0, b),
                              packmat_range(B, b));
        if (inverse || (keep && reduced)) {
            for (uint32_t y = 0; y < b; y++)
                ext_mat_set(X, y, y, 1);
        }
        else if (keep)
            op.copy_submatrix(X, packmat_mat_view(f, uw, B, B),
                              packmat_range(0, b), packmat_range(0, b),
                              packmat_range(0, b), packmat_range(0, b));
        uint32_t seg[2][2];
        unsigned nseg = 0;
        if ((reduced || inverse) && r > 0) {
            seg[nseg][0] = 0;
            seg[nseg++][1] = r;
        }
        if (r + b < nr) {
            seg[nseg][0] = r + b;
            seg[nseg++][1] = nr;
        }
        const uint32_t xb = keep ? b : 0;
        // rows of the passes: the last takes xb more
        uint64_t rest = xb;
        for (unsigned k = 0; k < nseg; k++)
            rest += seg[k][1] - seg[k][0];
        unsigned g = 0;
        uint32_t s = nseg ? seg[0][0] : 0;
        while (rest > 0) {
            const uint32_t room = plan.rc;
            const bool     last = rest <= room;
            Run            runs[2];
            unsigned       nruns = 0;
            uint32_t       rows = last ? xb : 0;
            while (g < nseg && rows < room) {
                const uint32_t n = seg[g][1] - s < room - rows
                                       ? seg[g][1] - s
                                       : room - rows;
                runs[nruns++] = Run{ rows, s, n };
                rows += n;
                s += n;
                if (s == seg[g][1] && ++g < nseg)
                    s = seg[g][0];
            }
            const int st = pass(last ? xb : 0, runs, nruns, rows);
            if (st != PACKMAT_OK)
                return st;
            rest -= rows;
        }
        return PACKMAT_OK;
    }

    int echelon(unsigned   flags,
                uint32_t * pivots,
                uint32_t * rank,
                uint64_t * detp)
    {
        reduced = flags & PACKMAT_ECHELON_REDUCED;
        anywhere = flags & ECHELON_STOP_ANYWHERE;
        // ops.h: only the non-reduced form's pivot rows may stay unfinished
        keep = !anywhere || t || pivots || reduced;
        for (uint32_t c = 0; c < nc && r < nr;) {
            c0 = c;
            b = 0;
            W = nc - c0 < plan.B ? nc - c0 : plan.B;
            memset(qw, 0, plan.qg * sizeof(uint64_t));
            bool gap = false;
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
                if (pivots)
                    pivots[r + b] = c0 + b;
                if (add_pivot((uint32_t)i, v) || stop)
                    return PACKMAT_INTERRUPTED;
            }
            if (b > 0) {
                const int st = bulk();
                if (st != PACKMAT_OK)
                    return st;
                if (stop)
                    return PACKMAT_INTERRUPTED;
            }
            r += b;
            c = c0 + b + (gap ? 1 : 0);
        }
        if (rank)
            *rank = r;
        if (detp)
            *detp = r < nr ? 0 : odd ? ar.neg(det) : det;
        return PACKMAT_OK;
    }

    // In place, as row_invert; the column swaps are the caller's
    int invert(uint32_t * perm)
    {
        inverse = true;
        anywhere = true;
        for (uint32_t k = 0; k < nr; k += b) {
            r = c0 = k;
            b = 0;
            W = nr - k < plan.B ? nr - k : plan.B;
            memset(qw, 0, plan.qg * sizeof(uint64_t));
            while (b < W) {
                uint64_t      v = 0;
                const int64_t i = search(&v);
                if (i < 0)
                    return PACKMAT_INTERRUPTED;
                if (i == nr)
                    return PACKMAT_SINGULAR;
                perm[k + b] = (uint32_t)i;
                if (add_pivot((uint32_t)i, v))
                    return PACKMAT_INTERRUPTED;
            }
            const int st = bulk();
            if (st != PACKMAT_OK)
                return st;
        }
        return PACKMAT_OK;
    }
};

// Blocks for rows of whole units in m and t, from 32 rows and columns for
// e <= 4, whose QG takes the short multipliers, else from 80; smaller
// matrices row by row are faster (kb24 on the Mac: GF(25) at 20 1.14 the
// cycles of echelon.cc's code for packmat_echelon with t, GF(256) at 64
// 1.24 for the rank)
inline bool block_shape(const packmat_field * f, uint32_t nrows, uint32_t ncols)
{
    const uint32_t d = nrows < ncols ? nrows : ncols;
    const uint32_t lo = ext_block_override[0] ? 1 : f->degree > 4 ? 80 : 32;
    return ncols > ext_plane(f)->cpw / 2 && d >= lo;
}

template <class C>
EXT_NOINLINE int block_echelon(packmat_mat   m,
                               packmat_mat * t,
                               unsigned      flags,
                               uint32_t *    pivots,
                               uint32_t *    rank,
                               uint64_t *    det,
                               void *        scratch,
                               packmat_poll  poll,
                               void *        data)
{
    return BlockElim<C>(m, t, false, scratch, poll, data)
        .echelon(flags, pivots, rank, det);
}

template <class C>
EXT_NOINLINE int
block_invert(packmat_mat m, uint32_t * perm, void * scratch, Poll & pl)
{
    BlockElim<C> E(m, 0, true, scratch, pl.poll, pl.data);
    const int    st = E.invert(perm);
    if (st != PACKMAT_OK)
        return st;
    return ext_unswap_columns(m, perm, scratch, E.pl);
}

}    // namespace

// As row swaps between transpositions of each plane, if more than n / 16
// cells a word of the plane kind (transposing a plane costs about 0.14
// cycles a cell of GF2 at 1000 x 1000 on the Mac, swapping a cell 5)
int ext_unswap_columns(packmat_mat      m,
                       const uint32_t * perm,
                       void *           scratch,
                       Poll &           pl)
{
    const uint32_t n = m.nrows;
    uint32_t       moved = 0;
    for (uint32_t k = 0; k < n; k++)
        moved += perm[k] != k;
    const packmat_field * pf = ext_plane(m.f);
    const Ops &           op = ops(m.f);
    if ((uint64_t)moved * 16 >= (uint64_t)n * pf->bits) {
        // by blocks of h rows of a plane, about POLL_WORK words each, so
        // that every transposition ticks
        const Ops &    pop = ops(pf);
        const Planes   M(m);
        const uint64_t rw = field_words(pf, 1, n);
        uint32_t       R = n;
        if (layout_rpw(pf->cpw, n) == 1 && POLL_WORK / rw < n)
            R = POLL_WORK / rw > 0 ? (uint32_t)(POLL_WORK / rw) : 1;
        for (uint32_t j = 0; j < M.e; j++)
            for (uint32_t r0 = 0; r0 < n; r0 += R) {
                const uint32_t    h = n - r0 < R ? n - r0 : R;
                const packmat_mat b =
                    R == n ? M[j]
                           : packmat_mat_view(pf, M[j].w + r0 * rw, h, n);
                const packmat_mat s = packmat_mat_view(
                    pf, static_cast<uint64_t *>(scratch), n, h);
                const uint64_t bw = field_words(pf, h, n),
                               sw = (field_words(pf, n, h) + n - 1) / n;
                pop.transpose(s, b);
                if (pl.tick(bw))
                    return PACKMAT_INTERRUPTED;
                for (uint32_t k = n; k-- > 0;)
                    if (perm[k] != k) {
                        pop.swap_rows(s, k, perm[k]);
                        if (pl.tick(sw))
                            return PACKMAT_INTERRUPTED;
                    }
                pop.transpose(b, s);
                if (pl.tick(bw))
                    return PACKMAT_INTERRUPTED;
            }
        return PACKMAT_OK;
    }
    // a column swap touches a cell of each plane in every row
    for (uint32_t k = n; k-- > 0;)
        if (perm[k] != k) {
            op.swap_cols(m, k, perm[k]);
            if (pl.tick((uint64_t)m.f->degree * n))
                return PACKMAT_INTERRUPTED;
        }
    return PACKMAT_OK;
}

void ext_block_plan(const packmat_field * f,
                    uint32_t              nrows,
                    uint32_t              ncols,
                    bool                  inverse,
                    uint32_t *            B,
                    uint32_t *            rc,
                    uint32_t *            cc)
{
    const BlockPlan P = block_plan(f, nrows, ncols, inverse);
    *B = P.B;
    *rc = P.rc;
    *cc = P.cc;
}

size_t ext_echelon_scratch(const packmat_field * f,
                           uint32_t              nrows,
                           uint32_t              ncols)
{
    if (!block_shape(f, nrows, ncols))
        return 0;
    return words_bytes(block_plan(f, nrows, ncols, false).words());
}

int ext_echelon(packmat_mat   m,
                packmat_mat * t,
                unsigned      flags,
                uint32_t *    pivots,
                uint32_t *    rank,
                uint64_t *    det,
                void *        scratch,
                packmat_poll  poll,
                void *        data)
{
    if (!block_shape(m.f, m.nrows, m.ncols) ||
        (t && t->ncols <= ext_plane(m.f)->cpw / 2))
        return ext_row_echelon(m, t, flags, pivots, rank, det, scratch, poll,
                               data);
    switch (ext_plane(m.f)->kind) {
    case PACKMAT_GF2:
        return block_echelon<Cells1>(m, t, flags, pivots, rank, det, scratch,
                                     poll, data);
    case PACKMAT_GF3:
        return block_echelon<Cells3>(m, t, flags, pivots, rank, det, scratch,
                                     poll, data);
    case PACKMAT_PK:
        return block_echelon<CellsB<4>>(m, t, flags, pivots, rank, det,
                                        scratch, poll, data);
    default:
        return block_echelon<CellsB<8>>(m, t, flags, pivots, rank, det,
                                        scratch, poll, data);
    }
}

size_t ext_invert_scratch(const packmat_field * f, uint32_t n)
{
    if (!cell_invert(f, n)) {
        if (!block_shape(f, n, n))
            return 0;
        // the blocks, then a plane for the column swaps
        const size_t b = block_plan(f, n, n, true).words(),
                     p = field_words(ext_plane(f), n, n);
        return words_bytes(b > p ? b : p);
    }
    return ((size_t)n * n + (ext_info(f).p == 2 ? 0 : f->n)) *
           sizeof(uint64_t);
}

int ext_invert(packmat_mat  m,
               uint32_t *   perm,
               void *       scratch,
               packmat_poll poll,
               void *       data)
{
    if (!cell_invert(m.f, m.nrows)) {
        if (!block_shape(m.f, m.nrows, m.nrows))
            return ext_row_invert(m, perm, scratch, poll, data);
        Poll pl(poll, data);
        switch (ext_plane(m.f)->kind) {
        case PACKMAT_GF2:
            return block_invert<Cells1>(m, perm, scratch, pl);
        case PACKMAT_GF3:
            return block_invert<Cells3>(m, perm, scratch, pl);
        case PACKMAT_PK:
            return block_invert<CellsB<4>>(m, perm, scratch, pl);
        default:
            return block_invert<CellsB<8>>(m, perm, scratch, pl);
        }
    }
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
                      ext_echelon_scratch,
                      ext_echelon,
                      ext_invert_scratch,
                      ext_invert,
                      0 };

}    // namespace packmat

using namespace packmat;

#define SHORT_OPS(...)                                                       \
    { short_mul_vec<true, __VA_ARGS__>, short_mul_vec<false, __VA_ARGS__>,   \
      short_add_vec<__VA_ARGS__> }

// In the order of ext_short_ops
const packmat_short_ops PACKMAT_SHORT_OPS[] = {
    { 0, 0, 0 },
    SHORT_OPS(Gf2Mul<2>),
    SHORT_OPS(Gf2Mul<3>),
    SHORT_OPS(Gf2Mul<4>),
    SHORT_OPS(Gf2Mul<5>),
    SHORT_OPS(Gf2Mul<6>),
    SHORT_OPS(Gf2Mul<7>),
    SHORT_OPS(Gf2Mul<8>),
    SHORT_OPS(Gf3Mul<2>),
    SHORT_OPS(Gf3Mul<3>),
    SHORT_OPS(Gf3Mul<4>),
    SHORT_OPS(PkMulE<5, 2>),
    SHORT_OPS(PkMulE<5, 3>),
    SHORT_OPS(PkMulE<7, 2>),
    SHORT_OPS(PkMulE<7, 3>),
};
