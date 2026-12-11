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
**  packmat.h against M8 over GF(3), word for word with the planes of M8's
**  entries; the hash against its formula.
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
**  The kind against M8 over GF(3): every operation of packmat.h on both;
**  the GF3 words must be the planes of M8's entries
*/

struct Twin {
    Buf         b3, b8;
    packmat_mat v3, v8;

    Twin(const packmat_field * f3,
         const packmat_field * f8,
         const ref::Mat &      m)
        : b3(packmat_matrix_words(f3, m.nrows, m.ncols)),
          b8(packmat_matrix_words(f8, m.nrows, m.ncols))
    {
        fill(f3, b3, m);
        fill(f8, b8, m);
        v3 = b3.view(f3, m.nrows, m.ncols);
        v8 = b8.view(f8, m.nrows, m.ncols);
    }

    // a garbage-filled pair of the given dimensions
    Twin(const packmat_field * f3,
         const packmat_field * f8,
         uint32_t              nrows,
         uint32_t              ncols)
        : b3(packmat_matrix_words(f3, nrows, ncols)),
          b8(packmat_matrix_words(f8, nrows, ncols))
    {
        for (size_t k = 0; k < b3.words; k++)
            b3.data()[k] = rnd();
        for (size_t k = 0; k < b8.words; k++)
            b8.data()[k] = rnd();
        v3 = b3.view(f3, nrows, ncols);
        v8 = b8.view(f8, nrows, ncols);
    }

    bool agree()
    {
        ref::Mat e(v8.nrows, v8.ncols);
        for (uint32_t i = 0; i < v8.nrows; i++)
            for (uint32_t j = 0; j < v8.ncols; j++)
                e.at(i, j) = packmat_mat_get(v8, i, j);
        return b3.same(ref::pack_planes(e)) && b3.guards_ok() &&
               b8.guards_ok() && packmat_check_invariants(v3);
    }

  private:
    Twin(const Twin &);
    Twin & operator=(const Twin &);
};

void kind_shape(const packmat_field * f3,
                const packmat_field * f8,
                uint32_t              nr,
                uint32_t              nc)
{
    snprintf(where, sizeof(where), "GF3 against M8: %u x %u", nr, nc);
    const uint64_t s = rnd() % 3;
    const ref::Mat A = random_mat(3, nr, nc), B = random_mat(3, nr, nc);

    // whole objects
    {
        Twin a(f3, f8, A), b(f3, f8, B), d(f3, f8, nr, nc);
        packmat_add(d.v3, a.v3, b.v3);
        packmat_add(d.v8, a.v8, b.v8);
        CHECK(d.agree());
        packmat_sub(d.v3, a.v3, b.v3);
        packmat_sub(d.v8, a.v8, b.v8);
        CHECK(d.agree());
        packmat_neg(d.v3, a.v3);
        packmat_neg(d.v8, a.v8);
        CHECK(d.agree());
        for (uint64_t t = 0; t < 3; t++) {
            packmat_scale(d.v3, a.v3, t);
            packmat_scale(d.v8, a.v8, t);
            CHECK(d.agree());
            packmat_addmul(d.v3, b.v3, t);
            packmat_addmul(d.v8, b.v8, t);
            CHECK(d.agree());
        }
        packmat_addmul(a.v3, a.v3, s);
        packmat_addmul(a.v8, a.v8, s);
        CHECK(a.agree());
        packmat_sub(a.v3, a.v3, a.v3);
        packmat_sub(a.v8, a.v8, a.v8);
        CHECK(a.agree() && packmat_is_zero(a.v3));
        CHECK(packmat_weight(b.v3) == packmat_weight(b.v8));
        CHECK(packmat_distance(d.v3, b.v3) == packmat_distance(d.v8, b.v8));
        CHECK(packmat_equal(d.v3, b.v3) == packmat_equal(d.v8, b.v8));
        CHECK(packmat_compare(d.v3, b.v3) == packmat_compare(d.v8, b.v8));
        CHECK(packmat_is_zero(d.v3) == packmat_is_zero(d.v8));
        packmat_identity(d.v3);
        packmat_identity(d.v8);
        CHECK(d.agree());
        CHECK(packmat_is_identity(d.v3) == packmat_is_identity(d.v8));
    }

    // rows, columns, copies
    if (nr > 0 && nc > 0) {
        Twin           a(f3, f8, A);
        const uint32_t i = (uint32_t)(rnd() % nr), j = (uint32_t)(rnd() % nr);
        const uint32_t c = (uint32_t)(rnd() % nc), e = (uint32_t)(rnd() % nc);
        for (uint64_t t = 0; t < 3; t++) {
            packmat_add_rows(a.v3, i, j, t);
            packmat_add_rows(a.v8, i, j, t);
            CHECK(a.agree());
            packmat_add_rows(a.v3, j, j, t);
            packmat_add_rows(a.v8, j, j, t);
            CHECK(a.agree());
            packmat_add_cols(a.v3, c, e, t);
            packmat_add_cols(a.v8, c, e, t);
            CHECK(a.agree());
        }
        packmat_mult_row(a.v3, j, s);
        packmat_mult_row(a.v8, j, s);
        CHECK(a.agree());
        packmat_swap_rows(a.v3, i, j);
        packmat_swap_rows(a.v8, i, j);
        CHECK(a.agree());
        packmat_mult_col(a.v3, e, s);
        packmat_mult_col(a.v8, e, s);
        CHECK(a.agree());
        packmat_swap_cols(a.v3, c, e);
        packmat_swap_cols(a.v8, c, e);
        CHECK(a.agree());
        CHECK(packmat_position_nonzero_in_row(a.v3, i, c) ==
              packmat_position_nonzero_in_row(a.v8, i, c));

        Twin t(f3, f8, nc, nr);
        packmat_transpose(t.v3, a.v3);
        packmat_transpose(t.v8, a.v8);
        CHECK(t.agree());

        const uint32_t   sr = 1 + (uint32_t)(rnd() % nr);
        const uint32_t   sc = 1 + (uint32_t)(rnd() % nc);
        vector<uint32_t> ri(sr), ci(sc);
        for (uint32_t k = 0; k < sr; k++)
            ri[k] = (uint32_t)(rnd() % nr);
        for (uint32_t k = 0; k < sc; k++)
            ci[k] = (uint32_t)(rnd() % nc);
        Twin x(f3, f8, sr, sc);
        packmat_extract_submatrix(x.v3, a.v3, packmat_indices(&ri[0], sr),
                                  packmat_indices(&ci[0], sc));
        packmat_extract_submatrix(x.v8, a.v8, packmat_indices(&ri[0], sr),
                                  packmat_indices(&ci[0], sc));
        CHECK(x.agree());
        Twin           b(f3, f8, B);
        const uint32_t off = (uint32_t)(rnd() % (nc - sc + 1));
        packmat_copy_submatrix(b.v3, x.v3, packmat_range(0, sr),
                               packmat_range(0, sr), packmat_range(off, sc),
                               packmat_range(0, sc));
        packmat_copy_submatrix(b.v8, x.v8, packmat_range(0, sr),
                               packmat_range(0, sr), packmat_range(off, sc),
                               packmat_range(0, sc));
        CHECK(b.agree());

        Twin v(f3, f8, 1, nc);
        packmat_copy_row_to_vector(v.v3, a.v3, i);
        packmat_copy_row_to_vector(v.v8, a.v8, i);
        CHECK(v.agree());
        Twin w(f3, f8, random_mat(3, 1, nc));
        packmat_vec_addmul(w.v3, v.v3, s, c < e ? c : e, c < e ? e : c);
        packmat_vec_addmul(w.v8, v.v8, s, c < e ? c : e, c < e ? e : c);
        CHECK(w.agree());
        packmat_vec_scale(w.v3, s, c, nc);
        packmat_vec_scale(w.v8, s, c, nc);
        CHECK(w.agree());
        CHECK(packmat_vec_dot(v.v3, w.v3) == packmat_vec_dot(v.v8, w.v8));
        CHECK(packmat_vec_position_nonzero(w.v3, c) ==
              packmat_vec_position_nonzero(w.v8, c));
        CHECK(packmat_vec_position_last_nonzero(w.v3) ==
              packmat_vec_position_last_nonzero(w.v8));
        CHECK(packmat_vec_normalize(w.v3) == packmat_vec_normalize(w.v8));
        CHECK(w.agree());
        packmat_copy_vector_to_row(a.v3, j, w.v3);
        packmat_copy_vector_to_row(a.v8, j, w.v8);
        CHECK(a.agree());
    }

    // products: A B^T, v A, A v; Kronecker of small ones
    {
        Twin a(f3, f8, A), b(f3, f8, B), bt(f3, f8, nc, nr);
        packmat_transpose(bt.v3, b.v3);
        packmat_transpose(bt.v8, b.v8);
        Twin d(f3, f8, nr, nr);
        CHECK(mul_checked(d.v3, a.v3, bt.v3, 0, 0) == PACKMAT_OK);
        CHECK(mul_checked(d.v8, a.v8, bt.v8, 0, 0) == PACKMAT_OK);
        CHECK(d.agree());
        Twin v(f3, f8, random_mat(3, 1, nr)), x(f3, f8, 1, nc);
        CHECK(vec_mul_mat_checked(x.v3, v.v3, a.v3, 0, 0) == PACKMAT_OK);
        CHECK(vec_mul_mat_checked(x.v8, v.v8, a.v8, 0, 0) == PACKMAT_OK);
        CHECK(x.agree());
        Twin w(f3, f8, random_mat(3, 1, nc)), y(f3, f8, 1, nr);
        CHECK(packmat_mat_mul_vec(y.v3, a.v3, w.v3, 0, 0) == PACKMAT_OK);
        CHECK(packmat_mat_mul_vec(y.v8, a.v8, w.v8, 0, 0) == PACKMAT_OK);
        CHECK(y.agree());
        if (nr <= 5 && nc <= 9) {
            Twin k(f3, f8, nr * nr, nc * nc);
            CHECK(packmat_kronecker(k.v3, a.v3, b.v3, 0, 0) == PACKMAT_OK);
            CHECK(packmat_kronecker(k.v8, a.v8, b.v8, 0, 0) == PACKMAT_OK);
            CHECK(k.agree());
        }
    }

    // elimination, with exact scratch
    {
        const uint32_t   dmin = nr < nc ? nr : nc;
        Twin             a(f3, f8, A), t(f3, f8, ref::identity(nr, nr));
        Scratch          s3(packmat_echelon_scratch(f3, nr, nc));
        Scratch          s8(packmat_echelon_scratch(f8, nr, nc));
        vector<uint32_t> p3(dmin + 1), p8(dmin + 1);
        uint32_t         r3 = 0, r8 = 1;
        const unsigned   fl = rnd() % 2 ? PACKMAT_ECHELON_REDUCED : 0;
        CHECK(packmat_echelon(a.v3, &t.v3, fl, &p3[0], &r3, 0, s3.data(), 0,
                              0) == PACKMAT_OK);
        CHECK(packmat_echelon(a.v8, &t.v8, fl, &p8[0], &r8, 0, s8.data(), 0,
                              0) == PACKMAT_OK);
        CHECK(a.agree() && t.agree() && r3 == r8 && s3.ok() && s8.ok());
        CHECK(memcmp(&p3[0], &p8[0], r3 * sizeof(uint32_t)) == 0);
        Twin     c(f3, f8, A);
        Scratch  k3(packmat_rank_scratch(f3, nr, nc));
        Scratch  k8(packmat_rank_scratch(f8, nr, nc));
        uint32_t q3 = 0, q8 = 1;
        CHECK(packmat_rank(c.v3, &q3, k3.data(), 0, 0) == PACKMAT_OK);
        CHECK(packmat_rank(c.v8, &q8, k8.data(), 0, 0) == PACKMAT_OK);
        CHECK(q3 == q8 && q3 == r3 && k3.ok() && k8.ok() && c.agree());
        if (nr != nc)
            return;
        Scratch  d3(packmat_determinant_scratch(f3, nr));
        Scratch  d8(packmat_determinant_scratch(f8, nr));
        uint64_t det3 = ~0ull, det8 = 0;
        CHECK(packmat_determinant(c.v3, &det3, d3.data(), 0, 0) ==
              PACKMAT_OK);
        CHECK(packmat_determinant(c.v8, &det8, d8.data(), 0, 0) ==
              PACKMAT_OK);
        CHECK(det3 == det8 && d3.ok() && d8.ok() && c.agree());
        Scratch   i3(packmat_inverse_scratch(f3, nr));
        Scratch   i8(packmat_inverse_scratch(f8, nr));
        Twin      d(f3, f8, nr, nr);
        const int st3 = packmat_inverse(d.v3, c.v3, i3.data(), 0, 0);
        const int st8 = packmat_inverse(d.v8, c.v8, i8.data(), 0, 0);
        CHECK(st3 == st8 && i3.ok() && i8.ok());
        CHECK(st3 != PACKMAT_OK || d.agree());
        CHECK(packmat_check_invariants(d.v3));
    }
}

void test_kind()
{
    // rows share units up to 32 columns; 64, 65 columns end and start a
    // unit
    const uint32_t rows[] = { 0, 1, 2, 3, 5, 8, 9, 31, 32, 33, 64, 65 };
    const uint32_t cols[] = { 0,  1,  2,  3,  4,  5,  6,  7,  8,   9,
                              21, 22, 31, 32, 33, 63, 64, 65, 127, 129 };
    Field          F3(PACKMAT_GF3, 3, 1), F8(PACKMAT_M8, 3, 1);
    for (uint32_t r : rows)
        for (uint32_t c : cols)
            kind_shape(F3.f, F8.f, r, c);
    kind_shape(F3.f, F8.f, 100, 300);
    kind_shape(F3.f, F8.f, 200, 200);
    kind_shape(F3.f, F8.f, 2, 4500);
    kind_shape(F3.f, F8.f, 3, 8193);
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

}    // namespace

void test_gf3()
{
    test_unit_arith();
    test_kind();
    test_hash();
}
