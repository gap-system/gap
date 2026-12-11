/****************************************************************************
**
**  This file is part of GAP, a system for computational discrete algebra.
**
**  Copyright of GAP belongs to its developers, whose names are too numerous
**  to list here. Please refer to the COPYRIGHT file for details.
**
**  SPDX-License-Identifier: GPL-2.0-or-later
**
**  Unit tests of the kind GF3 (gf3.h, gf3.cc) beyond the reference tests
**  of test_ops.cc and test_echelon.cc: the unit arithmetic on every pair
**  of cells at every position, operands aliased; every operation of
**  packmat.h against M8 and M64 over GF(3), word for word with the planes
**  of M64's entries; the hash against its formula; products by every route
**  and greasing plan; the scratch and routes of elimination and products.
*/

#include "common.h"

#include "../gf3.h"

using namespace packmat;
using std::vector;

namespace {

/****************************************************************************
**
**  Unit arithmetic: the cells of units of a and b run through all pairs of
**  residues at every bit
*/

uint64_t cell_of(const uint64_t * u, unsigned c)
{
    return ((u[0] >> c) & 1) | (((u[1] >> c) & 1) << 1);
}

void put(uint64_t * u, unsigned c, uint64_t x)
{
    u[0] |= (x & 1) << c;
    u[1] |= (x >> 1) << c;
}

void test_unit_arith()
{
    snprintf(where, sizeof(where), "GF3 unit arithmetic");
    // unit 3x + y holds x in a and y in b at every cell
    const size_t units = 9;
    uint64_t     a[2 * units] = {}, b[2 * units] = {};
    for (size_t k = 0; k < units; k++)
        for (unsigned c = 0; c < 64; c++) {
            put(a + 2 * k, c, (k / 3 + c) % 3);
            put(b + 2 * k, c, (k % 3 + 2 * c) % 3);
        }
    // op: d = x + y, x - y, -x, d += y, d += 2 y; d is a buffer of its own
    // (holding a), x, or y
    for (int op = 0; op < 5; op++)
        for (int alias = 0; alias < 3; alias++) {
            uint64_t d[2 * units], x[2 * units], y[2 * units];
            memcpy(x, a, sizeof x);
            memcpy(y, b, sizeof y);
            memcpy(d, a, sizeof d);
            uint64_t * dst = alias == 0 ? d : alias == 1 ? x : y;
            // -x with d = y negates y; d += y with d = y adds d
            const uint64_t * x0 = op == 2 && alias == 2 ? b : a;
            const uint64_t * d0 = op >= 3 ? dst : a;
            const uint64_t * y0 = op >= 3 && alias == 2 ? dst : b;
            uint64_t         want[2 * units] = {};
            for (size_t k = 0; k < units; k++)
                for (unsigned c = 0; c < 64; c++) {
                    const uint64_t p = cell_of(x0 + 2 * k, c);
                    const uint64_t q = cell_of(b + 2 * k, c);
                    const uint64_t r = cell_of(d0 + 2 * k, c);
                    const uint64_t t = cell_of(y0 + 2 * k, c);
                    put(want + 2 * k, c,
                        op == 0   ? (p + q) % 3
                        : op == 1 ? (p + 3 - q) % 3
                        : op == 2 ? (3 - p) % 3
                        : op == 3 ? (r + t) % 3
                                  : (r + 2 * t) % 3);
                }
            switch (op) {
            case 0:
                Gf3::add_units(dst, x, y, units);
                break;
            case 1:
                Gf3::sub_units(dst, x, y, units);
                break;
            case 2:
                Gf3::neg_units(dst, alias == 2 ? y : x, units);
                break;
            case 3:
                Gf3::addmul_units(dst, alias == 2 ? dst : y, units, 1);
                break;
            default:
                Gf3::addmul_units(dst, alias == 2 ? dst : y, units, 2);
            }
            CHECK(memcmp(dst, want, sizeof want) == 0);
        }
}

/****************************************************************************
**
**  The kind against M8 and M64 over GF(3): every operation of packmat.h on
**  all three; GF3's words must be the planes of M64's entries, and M8's
**  entries M64's. The checks name the side that differs: the big-endian
**  emulation runs break M8 and leave M64 correct.
*/

enum { ON_GF3, ON_M8, ON_M64, SIDES };

ref::Mat entries(packmat_mat v)
{
    ref::Mat e(v.nrows, v.ncols);
    for (uint32_t i = 0; i < v.nrows; i++)
        for (uint32_t j = 0; j < v.ncols; j++)
            e.at(i, j) = packmat_mat_get(v, i, j);
    return e;
}

struct Trio {
    Buf         b3, b8, b64;
    packmat_mat v[SIDES];

    Trio(const packmat_field * const * f, const ref::Mat & m)
        : b3(packmat_matrix_words(f[ON_GF3], m.nrows, m.ncols)),
          b8(packmat_matrix_words(f[ON_M8], m.nrows, m.ncols)),
          b64(packmat_matrix_words(f[ON_M64], m.nrows, m.ncols))
    {
        for (int k = 0; k < SIDES; k++) {
            fill(f[k], buf(k), m);
            v[k] = buf(k).view(f[k], m.nrows, m.ncols);
        }
    }

    // garbage of the given dimensions
    Trio(const packmat_field * const * f, uint32_t nrows, uint32_t ncols)
        : b3(packmat_matrix_words(f[ON_GF3], nrows, ncols)),
          b8(packmat_matrix_words(f[ON_M8], nrows, ncols)),
          b64(packmat_matrix_words(f[ON_M64], nrows, ncols))
    {
        for (int k = 0; k < SIDES; k++) {
            Buf & b = buf(k);
            for (size_t t = 0; t < b.words; t++)
                b.data()[t] = rnd();
            v[k] = b.view(f[k], nrows, ncols);
        }
    }

    Buf & buf(int k)
    {
        return k == ON_GF3 ? b3 : k == ON_M8 ? b8 : b64;
    }

    bool gf3_ok()
    {
        return b3.same(ref::pack_planes(entries(v[ON_M64]))) &&
               b3.guards_ok() && b64.guards_ok() &&
               packmat_check_invariants(v[ON_GF3]);
    }

    bool m8_ok()
    {
        return entries(v[ON_M8]).e == entries(v[ON_M64]).e && b8.guards_ok();
    }

  private:
    Trio(const Trio &);
    Trio & operator=(const Trio &);
};

// stmt on each side k
#define EACH(stmt)                                                           \
    do {                                                                     \
        for (int k = 0; k < SIDES; k++) {                                    \
            stmt;                                                            \
        }                                                                    \
    } while (0)

#define AGREE(t)                                                             \
    do {                                                                     \
        CHECK((t).gf3_ok());                                                 \
        CHECK((t).m8_ok());                                                  \
    } while (0)

// The value of e, an expression in the side k, is the same on all sides
#define SAME(e)                                                              \
    do {                                                                     \
        uint64_t x_[SIDES];                                                  \
        for (int k = 0; k < SIDES; k++)                                      \
            x_[k] = (uint64_t)(e);                                           \
        CHECK(x_[ON_GF3] == x_[ON_M64]);                                     \
        CHECK(x_[ON_M8] == x_[ON_M64]);                                      \
    } while (0)

void kind_shape(const packmat_field * const * f, uint32_t nr, uint32_t nc)
{
    snprintf(where, sizeof(where), "GF3 against M8 and M64: %u x %u", nr, nc);
    const uint64_t s = rnd() % 3;
    const ref::Mat A = random_mat(3, nr, nc), B = random_mat(3, nr, nc);

    // whole objects
    {
        Trio a(f, A), b(f, B), d(f, nr, nc);
        EACH(packmat_add(d.v[k], a.v[k], b.v[k]));
        AGREE(d);
        EACH(packmat_sub(d.v[k], a.v[k], b.v[k]));
        AGREE(d);
        EACH(packmat_neg(d.v[k], a.v[k]));
        AGREE(d);
        for (uint64_t t = 0; t < 3; t++) {
            EACH(packmat_scale(d.v[k], a.v[k], t));
            AGREE(d);
            EACH(packmat_addmul(d.v[k], b.v[k], t));
            AGREE(d);
        }
        EACH(packmat_addmul(a.v[k], a.v[k], s));
        AGREE(a);
        EACH(packmat_sub(a.v[k], a.v[k], a.v[k]));
        AGREE(a);
        CHECK(packmat_is_zero(a.v[ON_GF3]));
        SAME(packmat_weight(b.v[k]));
        SAME(packmat_distance(d.v[k], b.v[k]));
        SAME(packmat_equal(d.v[k], b.v[k]));
        SAME(packmat_compare(d.v[k], b.v[k]));
        SAME(packmat_is_zero(d.v[k]));
        EACH(packmat_identity(d.v[k]));
        AGREE(d);
        SAME(packmat_is_identity(d.v[k]));
    }

    // rows, columns, copies
    if (nr > 0 && nc > 0) {
        Trio           a(f, A);
        const uint32_t i = (uint32_t)(rnd() % nr), j = (uint32_t)(rnd() % nr);
        const uint32_t c = (uint32_t)(rnd() % nc), e = (uint32_t)(rnd() % nc);
        for (uint64_t t = 0; t < 3; t++) {
            EACH(packmat_add_rows(a.v[k], i, j, t));
            AGREE(a);
            EACH(packmat_add_rows(a.v[k], j, j, t));
            AGREE(a);
            EACH(packmat_add_cols(a.v[k], c, e, t));
            AGREE(a);
        }
        EACH(packmat_mult_row(a.v[k], j, s));
        AGREE(a);
        EACH(packmat_swap_rows(a.v[k], i, j));
        AGREE(a);
        EACH(packmat_mult_col(a.v[k], e, s));
        AGREE(a);
        EACH(packmat_swap_cols(a.v[k], c, e));
        AGREE(a);
        SAME(packmat_position_nonzero_in_row(a.v[k], i, c));

        Trio t(f, nc, nr);
        EACH(packmat_transpose(t.v[k], a.v[k]));
        AGREE(t);

        const uint32_t   sr = 1 + (uint32_t)(rnd() % nr);
        const uint32_t   sc = 1 + (uint32_t)(rnd() % nc);
        vector<uint32_t> ri(sr), ci(sc);
        for (uint32_t q = 0; q < sr; q++)
            ri[q] = (uint32_t)(rnd() % nr);
        for (uint32_t q = 0; q < sc; q++)
            ci[q] = (uint32_t)(rnd() % nc);
        Trio x(f, sr, sc);
        EACH(packmat_extract_submatrix(x.v[k], a.v[k],
                                       packmat_indices(&ri[0], sr),
                                       packmat_indices(&ci[0], sc)));
        AGREE(x);
        Trio           b(f, B);
        const uint32_t off = (uint32_t)(rnd() % (nc - sc + 1));
        EACH(packmat_copy_submatrix(
            b.v[k], x.v[k], packmat_range(0, sr), packmat_range(0, sr),
            packmat_range(off, sc), packmat_range(0, sc)));
        AGREE(b);

        Trio v(f, 1, nc);
        EACH(packmat_copy_row_to_vector(v.v[k], a.v[k], i));
        AGREE(v);
        Trio           w(f, random_mat(3, 1, nc));
        const uint32_t lo = c < e ? c : e, hi = c < e ? e : c;
        EACH(packmat_vec_addmul(w.v[k], v.v[k], s, lo, hi));
        AGREE(w);
        EACH(packmat_vec_scale(w.v[k], s, c, nc));
        AGREE(w);
        SAME(packmat_vec_dot(v.v[k], w.v[k]));
        SAME(packmat_vec_position_nonzero(w.v[k], c));
        SAME(packmat_vec_position_last_nonzero(w.v[k]));
        SAME(packmat_vec_normalize(w.v[k]));
        AGREE(w);
        EACH(packmat_copy_vector_to_row(a.v[k], j, w.v[k]));
        AGREE(a);
    }

    // products: A B^T, v A, A v; Kronecker of small ones
    {
        Trio a(f, A), b(f, B), bt(f, nc, nr);
        EACH(packmat_transpose(bt.v[k], b.v[k]));
        Trio d(f, nr, nr);
        EACH(CHECK(mul_checked(d.v[k], a.v[k], bt.v[k], 0, 0) == PACKMAT_OK));
        AGREE(d);
        Trio v(f, random_mat(3, 1, nr)), x(f, 1, nc);
        EACH(CHECK(vec_mul_mat_checked(x.v[k], v.v[k], a.v[k], 0, 0) ==
                   PACKMAT_OK));
        AGREE(x);
        Trio w(f, random_mat(3, 1, nc)), y(f, 1, nr);
        EACH(CHECK(packmat_mat_mul_vec(y.v[k], a.v[k], w.v[k], 0, 0) ==
                   PACKMAT_OK));
        AGREE(y);
        if (nr <= 5 && nc <= 9) {
            Trio t(f, nr * nr, nc * nc);
            EACH(CHECK(packmat_kronecker(t.v[k], a.v[k], b.v[k], 0, 0) ==
                       PACKMAT_OK));
            AGREE(t);
        }
    }

    // elimination, with exact scratch
    {
        const uint32_t   dmin = nr < nc ? nr : nc;
        Trio             a(f, A), t(f, ref::identity(nr, nr));
        const unsigned   fl = rnd() % 2 ? PACKMAT_ECHELON_REDUCED : 0;
        vector<uint32_t> piv[SIDES];
        uint32_t         rank[SIDES];
        for (int k = 0; k < SIDES; k++) {
            Scratch sc(packmat_echelon_scratch(f[k], nr, nc));
            piv[k].assign(dmin + 1, 0);
            rank[k] = ~0u;
            CHECK(packmat_echelon(a.v[k], &t.v[k], fl, &piv[k][0], &rank[k],
                                  0, sc.data(), 0, 0) == PACKMAT_OK &&
                  sc.ok());
            piv[k].resize(rank[k] <= dmin ? rank[k] : 0);
        }
        AGREE(a);
        AGREE(t);
        SAME(rank[k]);
        CHECK(piv[ON_GF3] == piv[ON_M64]);
        CHECK(piv[ON_M8] == piv[ON_M64]);

        Trio c(f, A);
        for (int k = 0; k < SIDES; k++) {
            Scratch  sc(packmat_rank_scratch(f[k], nr, nc));
            uint32_t q = ~0u;
            CHECK(packmat_rank(c.v[k], &q, sc.data(), 0, 0) == PACKMAT_OK &&
                  q == rank[k] && sc.ok());
        }
        AGREE(c);
        if (nr != nc)
            return;
        uint64_t det[SIDES];
        for (int k = 0; k < SIDES; k++) {
            Scratch sc(packmat_determinant_scratch(f[k], nr));
            det[k] = ~0ull;
            CHECK(packmat_determinant(c.v[k], &det[k], sc.data(), 0, 0) ==
                      PACKMAT_OK &&
                  sc.ok());
        }
        SAME(det[k]);
        AGREE(c);
        Trio d(f, nr, nr);
        int  st[SIDES];
        for (int k = 0; k < SIDES; k++) {
            Scratch sc(packmat_inverse_scratch(f[k], nr));
            st[k] = packmat_inverse(d.v[k], c.v[k], sc.data(), 0, 0);
            CHECK(sc.ok());
        }
        SAME(st[k]);
        if (st[ON_M64] == PACKMAT_OK)
            AGREE(d);
        CHECK(packmat_check_invariants(d.v[ON_GF3]));
    }
}

void test_kind()
{
    // rows share units up to 32 columns; 64, 65 columns end and start a
    // unit
    const uint32_t rows[] = { 0, 1, 2, 3, 5, 8, 9, 31, 32, 33, 64, 65 };
    const uint32_t cols[] = { 0,  1,  2,  3,  4,  5,  6,  7,  8,   9,
                              21, 22, 31, 32, 33, 63, 64, 65, 127, 129 };
    Field F3(PACKMAT_GF3, 3, 1), F8(PACKMAT_M8, 3, 1), F64(PACKMAT_M64, 3, 1);
    const packmat_field * f[SIDES] = { F3.f, F8.f, F64.f };
    for (uint32_t r : rows)
        for (uint32_t c : cols)
            kind_shape(f, r, c);
    kind_shape(f, 100, 300);
    kind_shape(f, 200, 200);
    kind_shape(f, 2, 4500);
    kind_shape(f, 3, 8193);
}

/****************************************************************************
**
**  The hash is the formula of matrix.cc on (dimensions, words), written
**  out again here
*/

// The 128-bit product of a and b, by 32-bit halves, halves xored
uint64_t mix(uint64_t a, uint64_t b)
{
    const uint64_t a0 = a & 0xffffffff, a1 = a >> 32;
    const uint64_t b0 = b & 0xffffffff, b1 = b >> 32;
    const uint64_t p00 = a0 * b0, p01 = a0 * b1, p10 = a1 * b0;
    const uint64_t mid =
        (p00 >> 32) + (p01 & 0xffffffff) + (p10 & 0xffffffff);
    const uint64_t lo = (p00 & 0xffffffff) | mid << 32;
    const uint64_t hi = a1 * b1 + (p01 >> 32) + (p10 >> 32) + (mid >> 32);
    return hi ^ lo ^ a ^ b;
}

uint64_t
ref_hash(uint32_t nrows, uint32_t ncols, const uint64_t * w, size_t k)
{
    const uint64_t S[4] = { 0x2d358dccaa6c78a5ull, 0x8bb84b93962eacc9ull,
                            0x4b33a62ed433d4a3ull, 0x4d5a2da51de1aa47ull };
    const uint64_t SEED = 0x9e3779b97f4a7c15ull;
    uint64_t h = mix((((uint64_t)nrows << 32) | ncols) ^ S[0], SEED ^ S[1]);
    if (k >= 8) {
        uint64_t l[4] = { h, h, h, h };
        for (; k >= 8; k -= 8, w += 8)
            for (int j = 0; j < 4; j++)
                l[j] = mix(w[2 * j] ^ S[j], w[2 * j + 1] ^ l[j]);
        h = mix(l[0] ^ S[0], l[1] ^ S[1]) ^ mix(l[2] ^ S[2], l[3] ^ S[3]);
    }
    for (; k >= 2; k -= 2, w += 2)
        h = mix(w[0] ^ S[0], w[1] ^ h);
    if (k)
        h = mix(w[0] ^ S[0], h ^ S[1]);
    return mix(h ^ S[2], S[3]);
}

void test_hash()
{
    snprintf(where, sizeof(where), "GF3 hash");
    Field          F(PACKMAT_GF3, 3, 0);
    const uint32_t dims[][2] = { { 0, 0 },  { 1, 1 },  { 3, 20 }, { 20, 20 },
                                 { 5, 64 }, { 7, 65 }, { 1, 700 } };
    for (const uint32_t * d : dims) {
        Buf b(packmat_matrix_words(F.f, d[0], d[1]));
        fill(F.f, b, random_mat(3, d[0], d[1]));
        CHECK(packmat_hash(b.view(F.f, d[0], d[1])) ==
              ref_hash(d[0], d[1], b.data(), b.words));
    }
}

/****************************************************************************
**
**  Products against the cell reference, not M8: every route and greasing
**  plan, with d garbage, exact scratch and guards; entries all 2 in a third
**  of the cases, the most cells that add
*/

bool same_cells(const packmat_field * f, Buf & b, const ref::Mat & m)
{
    return b.same(ref::pack_planes(m)) && b.guards_ok() &&
           packmat_check_invariants(b.view(f, m.nrows, m.ncols));
}

ref::Mat twos_or_random(uint32_t m, uint32_t n)
{
    ref::Mat A = random_mat(3, m, n);
    if (rnd() % 3 == 0)
        for (uint64_t & x : A.e)
            x = 2;
    return A;
}

void product_case(const packmat_field * f, uint32_t m, uint32_t k, uint32_t n)
{
    snprintf(where, sizeof(where),
             "GF3 product: %u x %u x %u, route %u, plan %u %u %u", m, k, n,
             gf3_mul_route_override, gf3_grease_override[0],
             gf3_grease_override[1], gf3_grease_override[2]);
    const ref::Mat A = twos_or_random(m, k), B = twos_or_random(k, n);
    Buf a(packmat_matrix_words(f, m, k)), b(packmat_matrix_words(f, k, n)),
        d(packmat_matrix_words(f, m, n));
    fill(f, a, A);
    fill(f, b, B);
    for (size_t q = 0; q < d.words; q++)
        d.data()[q] = rnd();
    CHECK(mul_checked(d.view(f, m, n), a.view(f, m, k), b.view(f, k, n), 0,
                      0) == PACKMAT_OK);
    CHECK(same_cells(f, d, ref::product(3, A, B)));
    CHECK(same_cells(f, a, A) && same_cells(f, b, B));
}

void test_products()
{
    Field                 F(PACKMAT_GF3, 3, 0);
    const packmat_field * f = F.f;
    // the rule's routes: tiny at most 32 columns, greasing from GREASE_MIN
    // rows of a, rows otherwise
    const uint32_t dims[] = {
        1, 2, 3, 5, 15, 16, 17, 31, 32, 33, 64, 65, 100
    };
    for (uint32_t m : dims)
        for (uint32_t k : dims)
            for (uint32_t n : dims)
                product_case(f, m, k, n);
    product_case(f, 300, 301, 302);
    product_case(f, 7, 9000, 70);
    product_case(f, 2000, 40, 700);
    // each route where it takes the shape
    const uint32_t rdims[] = { 2, 9, 32, 33, 65, 130 };
    for (unsigned route = 1; route <= 3; route++) {
        gf3_mul_route_override = route;
        for (uint32_t m : rdims)
            for (uint32_t k : rdims)
                for (uint32_t n : rdims)
                    product_case(f, m, k, n);
    }
    // greasing plans: rows per table, tables per pass, slices of units,
    // also slices that leave a short last one and tables of one row
    gf3_mul_route_override = 3;
    const unsigned plans[][3] = { { 1, 1, 0 }, { 1, 4, 1 }, { 2, 3, 2 },
                                  { 3, 2, 0 }, { 4, 1, 3 }, { 5, 2, 0 },
                                  { 6, 1, 1 }, { 6, 4, 0 }, { 5, 3, 5 } };
    const uint32_t gdims[][3] = { { 40, 33, 33 },   { 100, 100, 100 },
                                  { 7, 129, 450 },  { 200, 61, 400 },
                                  { 64, 640, 129 }, { 33, 1000, 65 } };
    for (const unsigned * q : plans)
        for (const uint32_t * x : gdims) {
            gf3_grease_override[0] = q[0];
            gf3_grease_override[1] = q[1];
            gf3_grease_override[2] = q[2];
            product_case(f, x[0], x[1], x[2]);
        }
    gf3_grease_override[0] = gf3_grease_override[1] = 0;
    gf3_grease_override[2] = 0;
    gf3_mul_route_override = 0;
}

// Random, but unit lower triangular in the leading min(m, n) square, so
// that the pivots are the first columns
ref::Mat leading(uint32_t m, uint32_t n)
{
    ref::Mat A = random_mat(3, m, n);
    for (uint32_t i = 0; i < m && i < n; i++)
        for (uint32_t j = i; j < m && j < n; j++)
            A.at(i, j) = i == j;
    return A;
}

// The queries ask for no more than inputs whose pivots are the first
// columns use: such a call writes the last word of its scratch, for rank and
// determinant (a copy, then tables), the inverse (indices, a copy for rows
// that share units, then tables), packmat_echelon and greasing products
void test_scratch_used()
{
    enum { RANK, DET, INV, ECH, MUL };
    struct Case {
        int      op;
        uint32_t m, k, n;
    };
    const Case cases[] = {
        { RANK, 1, 129, 0 },     { RANK, 2, 129, 0 },
        { RANK, 10, 300, 0 },    { RANK, 1, 100000, 0 },
        { RANK, 30000, 20, 0 },  { RANK, 300, 300, 0 },
        { RANK, 500, 3000, 0 },  { DET, 1, 0, 0 },
        { DET, 20, 0, 0 },       { DET, 129, 0, 0 },
        { DET, 300, 0, 0 },      { INV, 1, 0, 0 },
        { INV, 20, 0, 0 },       { INV, 32, 0, 0 },
        { INV, 33, 0, 0 },       { INV, 129, 0, 0 },
        { INV, 300, 0, 0 },      { ECH, 1, 129, 0 },
        { ECH, 300, 129, 0 },    { ECH, 200, 3000, 0 },
        { MUL, 24, 33, 33 },     { MUL, 200, 200, 200 },
        { MUL, 1000, 33, 1100 }, { MUL, 100, 301, 2200 },
    };
    Field                 F(PACKMAT_GF3, 3, 0);
    const packmat_field * f = F.f;
    for (const Case & c : cases) {
        snprintf(where, sizeof(where), "GF3 scratch used: op %d, %u %u %u",
                 c.op, c.m, c.k, c.n);
        const bool     square = c.op == DET || c.op == INV;
        const uint32_t ac = square ? c.m : c.k;
        const ref::Mat A =
            c.op == MUL ? random_mat(3, c.m, ac) : leading(c.m, ac);
        const ref::Mat B = random_mat(3, c.k, c.n);
        Buf            a(packmat_matrix_words(f, c.m, ac)),
            b(packmat_matrix_words(f, c.k, c.n)),
            d(packmat_matrix_words(f, c.m, c.op == MUL ? c.n : ac));
        fill(f, a, A);
        fill(f, b, B);
        const packmat_mat va = a.view(f, c.m, ac);
        const size_t      bytes =
            c.op == RANK  ? packmat_rank_scratch(f, c.m, ac)
                 : c.op == DET ? packmat_determinant_scratch(f, c.m)
                 : c.op == INV ? packmat_inverse_scratch(f, c.m)
                 : c.op == ECH ? packmat_echelon_scratch(f, c.m, ac)
                               : packmat_mul_scratch(f, c.m, c.k, c.n);
        CHECK(bytes >= 8);
        if (bytes < 8)
            continue;
        Scratch       s(bytes);
        unsigned char before[8], after[8];
        memcpy(before, (char *)s.data() + bytes - 8, 8);
        uint32_t rank = 0;
        uint64_t det = 0;
        int      st;
        if (c.op == RANK)
            st = packmat_rank(va, &rank, s.data(), 0, 0);
        else if (c.op == DET)
            st = packmat_determinant(va, &det, s.data(), 0, 0);
        else if (c.op == INV)
            st = packmat_inverse(d.view(f, c.m, c.m), va, s.data(), 0, 0);
        else if (c.op == ECH)
            st = packmat_echelon(va, 0, 0, 0, &rank, 0, s.data(), 0, 0);
        else
            st = packmat_mul(d.view(f, c.m, c.n), va, b.view(f, c.k, c.n),
                             s.data(), 0, 0);
        memcpy(after, (char *)s.data() + bytes - 8, 8);
        CHECK(st == PACKMAT_OK && s.ok());
        CHECK(c.op == DET || c.op == INV || c.op == MUL ||
              rank == (c.m < ac ? c.m : ac));
        CHECK(memcmp(before, after, 8) != 0);
    }
}

// The routes by the scratch they take: the narrow code (a copy, no tables)
// for rows of one unit below 56 rows, the inverse below 48; tables of 1, 2,
// 3 and 4 pivot rows from 0, 20, 100 and 450 rows, 3 a block, for the
// inverse 1 a block below 300 rows; at most 256 KiB
void test_routes()
{
    snprintf(where, sizeof(where), "GF3 routes");
    Field                 F(PACKMAT_GF3, 3, 0);
    const packmat_field * f = F.f;
    const uint64_t        most = 32768;
    // the narrow code: the copy of a unit a row, or the inverse's indices;
    // tables beside them
    CHECK(packmat_rank_scratch(f, 55, 64) == 55 * 2 * 8);
    CHECK(packmat_rank_scratch(f, 56, 64) > 56 * 2 * 8);
    CHECK(packmat_rank_scratch(f, 10, 65) > 10 * 4 * 8);
    CHECK(packmat_inverse_scratch(f, 47) == 24 * 8);    // the indices
    CHECK(packmat_inverse_scratch(f, 48) > 24 * 8);
    // tables of l pivot rows, g a block, on rows of 1000 columns (32
    // words), by the rows to update
    const uint32_t edge[] = { 20, 100, 450 };
    for (uint32_t x : edge)
        for (uint32_t r : { x - 1, x }) {
            const unsigned l = r < 20 ? 1 : r < 100 ? 2 : r < 450 ? 3 : 4;
            uint64_t       e = 3;
            for (unsigned t = 1; t < l; t++)
                e *= 3;
            e *= 3;    // tables a block
            const uint64_t w = e * 32 <= most ? e * 32 : most / e / 2 * 2 * e;
            CHECK(packmat_echelon_scratch(f, r, 1000) == w * 8);
        }
    // the inverse: one table a block below 300 rows, 3 from there on
    const size_t perm299 = (299 * 4 + 7) / 8 * 8, perm300 = 300 * 4;
    CHECK(packmat_inverse_scratch(f, 299) == perm299 + 27 * 10 * 8);
    CHECK(packmat_inverse_scratch(f, 300) == perm300 + 3 * 27 * 10 * 8);
}

// Products: greasing from 24 rows of a on, with tables of 3 rows of b
// below 128 rows and of 4 from there on, 4 tables a pass; tiny and rows
// take none
void test_product_routes()
{
    snprintf(where, sizeof(where), "GF3 product routes");
    Field                 F(PACKMAT_GF3, 3, 0);
    const packmat_field * f = F.f;
    // the rule at its edges: tiny from 2 rows of a with k, n <= 32;
    // greasing from 24 rows of a with k, n > 32; rows otherwise
    enum { ROWS = 1, TINY = 2, GREASE = 3 };
    const uint32_t rule[][4] = {
        { 2, 32, 32, TINY },       { 2, 1, 1, TINY },
        { 1, 32, 32, ROWS },       { 2, 33, 32, ROWS },
        { 2, 32, 33, ROWS },       { 100000, 33, 1, ROWS },
        { 24, 33, 33, GREASE },    { 23, 33, 33, ROWS },
        { 24, 32, 33, ROWS },      { 24, 33, 32, ROWS },
        { 1000, 1000, 33, GREASE }
    };
    for (const uint32_t * x : rule)
        CHECK(gf3_mul_route_of(x[0], x[1], x[2]) == x[3]);
    CHECK(packmat_mul_scratch(f, 1000, 32, 32) == 0);
    CHECK(packmat_mul_scratch(f, 23, 1000, 1000) == 0);
    CHECK(packmat_mul_scratch(f, 1000, 1000, 1) == 0);
    // 16 units a row of b; slices of 32768 / (2 * 4 * e) units
    CHECK(packmat_mul_scratch(f, 24, 1000, 1000) == 2 * 4 * 27 * 16 * 8);
    CHECK(packmat_mul_scratch(f, 127, 1000, 1000) == 2 * 4 * 27 * 16 * 8);
    CHECK(packmat_mul_scratch(f, 128, 1000, 1000) == 2 * 4 * 81 * 16 * 8);
    CHECK(packmat_mul_scratch(f, 128, 1000, 5000) == 2 * 4 * 81 * 50 * 8);
}

}    // namespace

void test_gf3()
{
    test_unit_arith();
    test_kind();
    test_hash();
    test_products();
    test_scratch_used();
    test_routes();
    test_product_routes();
}
