/****************************************************************************
**
**  This file is part of GAP, a system for computational discrete algebra.
**
**  Copyright of GAP belongs to its developers, whose names are too numerous
**  to list here. Please refer to the COPYRIGHT file for details.
**
**  SPDX-License-Identifier: GPL-2.0-or-later
**
**  The kind EXT (ext.h): every operation through the kernels of the plane
**  kind, on views of the planes.
**
**  A scalar s outside GF(p) multiplies the vector of planes (v_0, ...,
**  v_{e-1}) by M_s, the matrix of multiplication by s over GF(p), whose
**  column j holds the coefficients of s x^j. Into other words (addmul,
**  addmul_row) that is d_k += sum_j M_s[k][j] v_j; in place (scale,
**  scale_row) a sequence of v_k += c v_j and v_k *= c that Gauss-Jordan
**  elimination of M_s yields, so that no plane needs a copy.
**
**  Products are e^2 products of planes: the product of x^i A_i and x^j
**  B_j goes to plane i + j if i + j < e, else into a sum that is reduced
**  by the coefficients of x^(i+j).
*/

#include "ext.h"
#include "gf3.h"

namespace packmat {

namespace {

/****************************************************************************
**
**  Planes
*/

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

    packmat_mat operator[](uint32_t j) const
    {
        return packmat_mat_view(pf, m.w + j * words, m.nrows, m.ncols);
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
**  GF2 and GF3 planes unit by unit: a scalar outside GF(p) combines the
**  units at one place of all planes in registers, without a call per
**  plane. A unit is a word (GF2) or a pair of plane words (GF3); mask m
**  selects the cells an operation touches, and a T is zero outside it.
*/

struct Unit1 {    // GF2: multiples 0 and 1
    static const unsigned UW = 1;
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
    static const unsigned UW = 2;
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

// Units of cells [from, to) of row i of a plane with ncols columns, 64
// cells a unit: unit u0 with mask m0 to unit u1 with mask m1; a single unit
// at cell shift if rows share units
struct RowUnits {
    size_t   u0, u1;
    uint64_t m0, m1;
    unsigned shift;
    bool     shared;

    RowUnits(uint32_t ncols, uint32_t i, uint32_t from, uint32_t to)
    {
        const uint32_t r = layout_rpw(64, ncols);
        shared = r > 1;
        if (shared) {
            u0 = u1 = i / r;
            shift = (i % r) * ncols;
            m0 = m1 = bit_range(shift + from, shift + to);
            return;
        }
        const size_t base = (size_t)i * layout_stride(64, ncols);
        shift = 0;
        u0 = base + from / 64;
        u1 = base + (to - 1) / 64;
        m0 = ~(uint64_t)0 << (from % 64);
        m1 = ~(uint64_t)0 >> (63 - (to - 1) % 64);
        if (u0 == u1)
            m0 = m1 = m0 & m1;
    }

    uint64_t mask(size_t u) const
    {
        return u == u0 ? m0 : u == u1 ? m1 : ~(uint64_t)0;
    }
};

// The nonzero entries of M by row: M[k][j[k][t]] = c[k][t] for t < n[k]
struct Sparse {
    uint8_t n[EXT_MAX_DEGREE];
    uint8_t j[EXT_MAX_DEGREE][EXT_MAX_DEGREE];
    uint8_t c[EXT_MAX_DEGREE][EXT_MAX_DEGREE];

    // without a branch on the entries, which are random in elimination
    Sparse(const MulMat & M, uint32_t e)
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
void unit_set(uint64_t *       d,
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
void unit_add(uint64_t *            d,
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
void units_scale(const Planes & D, const Planes & A, const Sparse & M)
{
    for (size_t w = 0; w < D.words; w += U::UW)
        unit_set<U>(D.m.w, A.m.w, D.words, D.e, M, w, ~(uint64_t)0);
}

// d += M a over whole objects; d is not a
template <class U>
void units_addmul(const Planes & D, const Planes & A, const Sparse & M)
{
    typename U::T x[EXT_MAX_DEGREE];
    for (size_t w = 0; w < D.words; w += U::UW) {
        for (uint32_t j = 0; j < D.e; j++)
            x[j] = U::load(A.m.w + j * A.words + w, ~(uint64_t)0);
        unit_add<U>(D.m.w, D.words, D.e, M, w, x);
    }
}

// Cells [from, to) of row i of m = M times them
template <class U>
void units_scale_row(const Planes & P,
                     uint32_t       i,
                     const Sparse & M,
                     uint32_t       from,
                     uint32_t       to)
{
    const RowUnits r(P.m.ncols, i, from, to);
    for (size_t u = r.u0; u <= r.u1; u++)
        unit_set<U>(P.m.w, P.m.w, P.words, P.e, M, u * U::UW, r.mask(u));
}

// Cells [from, to) of row i of d += M times those of row j of a; the rows
// differ if d is a
template <class U>
void units_addmul_row(const Planes & D,
                      uint32_t       i,
                      const Planes & A,
                      uint32_t       j,
                      const Sparse & M,
                      uint32_t       from,
                      uint32_t       to)
{
    typename U::T  x[EXT_MAX_DEGREE];
    const RowUnits rd(D.m.ncols, i, from, to);
    if (rd.shared) {
        const RowUnits ra(A.m.ncols, j, from, to);
        const uint64_t m = bit_range(from, to);
        for (uint32_t t = 0; t < A.e; t++)
            x[t] = U::move(A.m.w + t * A.words + ra.u0 * U::UW, ra.shift, m,
                           rd.shift);
        unit_add<U>(D.m.w, D.words, D.e, M, rd.u0 * U::UW, x);
        return;
    }
    const RowUnits ra(A.m.ncols, j, from, to);
    for (size_t u = rd.u0; u <= rd.u1; u++) {
        const uint64_t m = rd.mask(u);
        for (uint32_t t = 0; t < A.e; t++)
            x[t] = U::load(
                A.m.w + t * A.words + (ra.u0 + (u - rd.u0)) * U::UW, m);
        unit_add<U>(D.m.w, D.words, D.e, M, u * U::UW, x);
    }
}

// The unit kernels serve the planes of GF2 and GF3
inline bool unit_planes(const Planes & P)
{
    return P.pf->kind == PACKMAT_GF2 || P.pf->kind == PACKMAT_GF3;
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

void add(packmat_mat d, packmat_mat a, packmat_mat b)
{
    const Planes D(d), A(a), B(b);
    const Ops &  op = ops(D.pf);
    for (uint32_t j = 0; j < D.e; j++)
        op.add(D[j], A[j], B[j]);
}

void sub(packmat_mat d, packmat_mat a, packmat_mat b)
{
    const Planes D(d), A(a), B(b);
    const Ops &  op = ops(D.pf);
    for (uint32_t j = 0; j < D.e; j++)
        op.sub(D[j], A[j], B[j]);
}

void neg(packmat_mat d, packmat_mat a)
{
    const Planes D(d), A(a);
    const Ops &  op = ops(D.pf);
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
    const Planes D(d), A(a);
    const Ops &  op = ops(D.pf);
    if (s < char_of(d.f)) {
        for (uint32_t j = 0; j < D.e; j++)
            op.addmul(D[j], A[j], s);
        return;
    }
    MulMat M;
    mul_matrix(d.f, s, M);
    if (unit_planes(D)) {
        const Sparse S(M, D.e);
        if (D.pf->kind == PACKMAT_GF2)
            units_addmul<Unit1>(D, A, S);
        else
            units_addmul<Unit3>(D, A, S);
        return;
    }
    for (uint32_t k = 0; k < D.e; k++)
        for (uint32_t j = 0; j < D.e; j++)
            if (M.a[k][j])
                op.addmul(D[k], A[j], M.a[k][j]);
}

void scale(packmat_mat d, packmat_mat a, uint64_t s)
{
    const Planes D(d), A(a);
    if (s < char_of(d.f)) {
        const Ops & op = ops(D.pf);
        for (uint32_t j = 0; j < D.e; j++)
            op.scale(D[j], A[j], s);
        return;
    }
    if (unit_planes(D)) {
        MulMat M;
        mul_matrix(d.f, s, M);
        const Sparse S(M, D.e);
        if (D.pf->kind == PACKMAT_GF2)
            units_scale<Unit1>(D, A, S);
        else
            units_scale<Unit3>(D, A, S);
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

void scale_row(
    packmat_mat m, uint32_t i, uint64_t s, uint32_t from, uint32_t to)
{
    if (from >= to || s == 1)
        return;
    const Planes P(m);
    if (s < char_of(m.f)) {
        const Ops & op = ops(P.pf);
        for (uint32_t j = 0; j < P.e; j++)
            op.scale_row(P[j], i, s, from, to);
        return;
    }
    if (unit_planes(P)) {
        MulMat M;
        mul_matrix(m.f, s, M);
        const Sparse S(M, P.e);
        if (P.pf->kind == PACKMAT_GF2)
            units_scale_row<Unit1>(P, i, S, from, to);
        else
            units_scale_row<Unit3>(P, i, S, from, to);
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
    const Planes D(d), A(a);
    const Ops &  op = ops(D.pf);
    if (s < char_of(d.f)) {
        for (uint32_t t = 0; t < D.e; t++)
            op.addmul_row(D[t], i, A[t], j, s, from, to);
        return;
    }
    MulMat M;
    mul_matrix(d.f, s, M);
    if (unit_planes(D)) {
        const Sparse S(M, D.e);
        if (D.pf->kind == PACKMAT_GF2)
            units_addmul_row<Unit1>(D, i, A, j, S, from, to);
        else
            units_addmul_row<Unit3>(D, i, A, j, S, from, to);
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

// Two planes of the result, a product and a sum, then the scratch of a
// product of planes
size_t
mul_scratch(const packmat_field * f, uint32_t m, uint32_t k, uint32_t n)
{
    if (m == 0 || k == 0 || n == 0)
        return 0;
    const packmat_field * pf = ext_plane(f);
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
            InPlace ip;
            MulMat  M;
            if (s >= p && unit_planes(D))
                mul_matrix(d.f, s, M);
            else if (s >= p)
                in_place_plan(d.f, s, ip);
            const Sparse S(M, s >= p && unit_planes(D) ? D.e : 0);
            for (uint32_t r = i * br; r < (i + 1) * br; r++) {
                if (s >= p && D.pf->kind == PACKMAT_GF2)
                    units_scale_row<Unit1>(D, r, S, j * bc, (j + 1) * bc);
                else if (s >= p && D.pf->kind == PACKMAT_GF3)
                    units_scale_row<Unit3>(D, r, S, j * bc, (j + 1) * bc);
                else if (s >= p)
                    apply_row(D, r, ip, j * bc, (j + 1) * bc);
                else if (s != 1)
                    for (uint32_t t = 0; t < D.e; t++)
                        op.scale_row(D[t], r, s, j * bc, (j + 1) * bc);
                if (pl.tick(row))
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

namespace {

// Cell (i, j) of every plane: cell c of the unit at word w
struct CellAt {
    size_t   w;
    unsigned c;

    CellAt(const packmat_field * pf, uint32_t ncols, uint32_t i, uint32_t j)
    {
        const uint32_t cpw = pf->cpw, r = layout_rpw(cpw, ncols);
        if (r > 1) {
            w = (size_t)(i / r) * unit_words(pf);
            c = (i % r) * ncols + j;
        }
        else {
            w = ((size_t)i * layout_stride(cpw, ncols) + j / cpw) *
                unit_words(pf);
            c = j % cpw;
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
    const Planes     P(m);
    const CellAt     a(P.pf, m.ncols, i, j);
    const uint64_t * w = m.w + a.w;
    switch (P.pf->kind) {
    case PACKMAT_GF2: {
        uint64_t x = 0;
        for (uint32_t t = P.e; t-- > 0;)
            x = x << 1 | Cells1::get(w + t * P.words, a.c);
        return x;
    }
    case PACKMAT_GF3:
        return get_cell<Cells3>(w, P.words, P.e, 3, a.c);
    case PACKMAT_PK:
        return get_cell<CellsB<4>>(w, P.words, P.e, P.pf->n, a.c);
    default:
        return get_cell<CellsB<8>>(w, P.words, P.e, P.pf->n, a.c);
    }
}

void ext_mat_set(packmat_mat m, uint32_t i, uint32_t j, uint64_t x)
{
    PACKMAT_ASSERT(x < m.f->n);
    const Planes P(m);
    const CellAt a(P.pf, m.ncols, i, j);
    uint64_t *   w = m.w + a.w;
    switch (P.pf->kind) {
    case PACKMAT_GF2:
        for (uint32_t t = 0; t < P.e; t++, x >>= 1)
            Cells1::put(w + t * P.words, a.c, x & 1);
        return;
    case PACKMAT_GF3:
        put_cell<Cells3>(w, P.words, P.e, 3, a.c, x);
        return;
    case PACKMAT_PK:
        put_cell<CellsB<4>>(w, P.words, P.e, P.pf->n, a.c, x);
        return;
    default:
        put_cell<CellsB<8>>(w, P.words, P.e, P.pf->n, a.c, x);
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
                      generic_invert_scratch,
                      ext_invert,
                      0 };

}    // namespace packmat
