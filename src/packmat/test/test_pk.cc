/****************************************************************************
**
**  This file is part of GAP, a system for computational discrete algebra.
**
**  Copyright of GAP belongs to its developers, whose names are too numerous
**  to list here. Please refer to the COPYRIGHT file for details.
**
**  SPDX-License-Identifier: GPL-2.0-or-later
**
**  Unit tests of the PK word arithmetic (pk.h, pk.cc) for p = 5 and 7:
**  each pass word for word against M8 over the same p, with every cell
**  value (and pair, and scalar) at every cell position, and random cells;
**  rows ending inside a word; operands aliased; guard bits; the word
**  primitives against cells; the M8 words of PkPanels.
*/

#include "common.h"

#include "../pk.h"

using namespace packmat;
using std::vector;

namespace {

const uint64_t PRIMES[] = { 5, 7 };

// The cell map of plan §3.6, written out: cell j at word j / 16, bits from
// (j mod 16) 4 on
vector<uint64_t> ref_pack(const vector<uint64_t> & x)
{
    vector<uint64_t> w((x.size() + 15) / 16 + 1, 0);    // one spare
    for (size_t j = 0; j < x.size(); j++)
        w[j / 16] += x[j] << (j % 16 * 4);
    w.pop_back();
    return w;
}

// No guard bit set, every cell below p
bool canonical(uint64_t p, const uint64_t * w, size_t words)
{
    for (size_t k = 0; k < words; k++) {
        uint64_t x = w[k];
        for (uint32_t c = 0; c < 16; c++, x >>= 4) {
            if ((x & 15) >= p)
                return false;
        }
    }
    return true;
}

/****************************************************************************
**
**  One prime: an M8 context for the reference, and the PK context, which
**  is the M8 one with the cell width of PK (Pk reads only n)
*/

struct Prime {
    typedef Pk            K;
    typedef K::Scalar     Scalar;
    static const unsigned B = K::B;
    static const uint32_t CPW = K::CPW;

    uint64_t      p;
    Field         m8;
    packmat_field f;

    explicit Prime(uint64_t q) : p(q), m8(PACKMAT_M8, q, 0)
    {
        f = *m8.f;
        f.bits = B;
        f.cpw = CPW;
    }

    // A row of cells in M8 words and in PK words
    struct Row {
        vector<uint64_t> x;
        Buf              m;    // M8
        Buf              w;    // PK

        Row(const Prime & P, const vector<uint64_t> & cells)
            : x(cells),
              m(packmat_vector_words(P.m8.f, (uint32_t)cells.size())),
              w(pk_words(CPW, (uint32_t)cells.size()))
        {
            const packmat_mat v = vec(P);
            packmat_zero(v);
            for (uint32_t j = 0; j < cells.size(); j++)
                packmat_vec_set(v, j, cells[j]);
            const vector<uint64_t> r = ref_pack(cells);
            for (size_t k = 0; k < r.size(); k++)
                w.data()[k] = r[k];
        }

        packmat_mat vec(const Prime & P)
        {
            return packmat_vec_view(P.m8.f, m.data(), (uint32_t)x.size());
        }

        uint32_t len() const
        {
            return (uint32_t)x.size();
        }

        // PK words are those of the M8 row, and canonical; guards intact
        bool agrees(const Prime & P)
        {
            const packmat_mat v = vec(P);
            vector<uint64_t>  c(len());
            for (uint32_t j = 0; j < len(); j++)
                c[j] = packmat_vec_get(v, j);
            return w.same(ref_pack(c)) && canonical(P.p, w.data(), w.words) &&
                   w.guards_ok() && m.guards_ok();
        }
    };

    /************************************************************************
    **
    **  Passes against M8
    */

    // a op b for each binary pass, with d, a and b distinct, d = a, d = b,
    // a = b and d = a = b
    void binary(const vector<uint64_t> & xa, const vector<uint64_t> & xb)
    {
        for (int op = 0; op < 2; op++) {
            for (int alias = 0; alias < 5; alias++) {
                Row   a(*this, xa), b(*this, xb), d(*this, xa);
                Row & dm = alias == 1 || alias == 4 ? a : alias == 2 ? b : d;
                Row & bm = alias >= 3 ? a : b;
                uint64_t * dw = dm.w.data();
                if (op == 0) {
                    K::add_words(f, dw, a.w.data(), bm.w.data(), a.w.words);
                    packmat_add(dm.vec(*this), a.vec(*this), bm.vec(*this));
                }
                else {
                    K::sub_words(f, dw, a.w.data(), bm.w.data(), a.w.words);
                    packmat_sub(dm.vec(*this), a.vec(*this), bm.vec(*this));
                }
                CHECK(dm.agrees(*this));
            }
        }
    }

    void unary(const vector<uint64_t> & xa)
    {
        for (int alias = 0; alias < 2; alias++) {
            Row   a(*this, xa), d(*this, xa);
            Row & dm = alias ? a : d;
            K::neg_words(f, dm.w.data(), a.w.data(), a.w.words);
            packmat_neg(dm.vec(*this), a.vec(*this));
            CHECK(dm.agrees(*this));
        }

        // a PK word is the two M8 words of its cells, which PkPanels reads
        Row a(*this, xa);
        for (size_t k = 0; k < a.w.words; k++) {
            const uint64_t w = a.w.data()[k];
            const uint64_t lo = Pk::to_bytes(w), hi = Pk::to_bytes(w >> 32);
            CHECK(lo == a.m.data()[2 * k]);
            CHECK(2 * k + 1 >= a.m.words || hi == a.m.data()[2 * k + 1]);
            CHECK((Pk::from_bytes(lo) | Pk::from_bytes(hi) << 32) == w);
        }
    }

    // s a and d + s a, d = a aliased too
    void scaled(const vector<uint64_t> & xd,
                const vector<uint64_t> & xa,
                uint64_t                 s)
    {
        const Scalar c = K::scalar(f, s);
        for (int alias = 0; alias < 2; alias++) {
            Row   a(*this, xa), d(*this, xd);
            Row & dm = alias ? a : d;
            K::mul_words(f, dm.w.data(), a.w.data(), a.w.words, c);
            packmat_scale(dm.vec(*this), a.vec(*this), s);
            CHECK(dm.agrees(*this));
        }
        for (int alias = 0; alias < 2; alias++) {
            Row   a(*this, xa), d(*this, xd);
            Row & dm = alias ? a : d;
            K::addmul_words(f, dm.w.data(), a.w.data(), a.w.words, c);
            packmat_addmul(dm.vec(*this), a.vec(*this), s);
            CHECK(dm.agrees(*this));
        }
        // 0, 1 and p - 1 special, else doubling by t = min(s, p - s)
        const uint64_t t = 2 * s > p ? p - s : s;
        const K::How   how = s == 0       ? K::ZERO
                             : s == 1     ? K::ONE
                             : s == p - 1 ? K::MINUS_ONE
                                          : K::DOUBLING;
        CHECK(c.how == how);
        CHECK(how != K::DOUBLING || (c.t == t && c.minus == (t != s)));
    }

    /************************************************************************
    **
    **  Word primitives against cells, for each method
    */

    uint64_t cell(uint64_t w, uint32_t c) const
    {
        return (w >> (c * B)) & K::MASK;
    }

    // Each cell of r is op of the cells of x and y
    template <class Op>
    bool cellwise(uint64_t r, uint64_t x, uint64_t y, Op op) const
    {
        for (uint32_t c = 0; c < CPW; c++) {
            if (cell(r, c) != op(cell(x, c), cell(y, c)))
                return false;
        }
        return canonical(p, &r, 1);
    }

    void words(uint64_t x, uint64_t y)
    {
        const uint64_t n = p;
        CHECK(cellwise(K::add(f, x, y), x, y,
                       [n](uint64_t a, uint64_t b) { return (a + b) % n; }));
        CHECK(cellwise(K::sub(f, x, y), x, y, [n](uint64_t a, uint64_t b) {
            return (a + n - b) % n;
        }));
        CHECK(cellwise(K::neg(f, x), x, y,
                       [n](uint64_t a, uint64_t) { return (n - a) % n; }));
        uint64_t nz = K::nonzero_guards(x), want = 0;
        for (uint32_t c = 0; c < CPW; c++)
            want |= (uint64_t)(cell(x, c) != 0) << (c * B + B - 1);
        CHECK(nz == want);

        for (uint64_t s = 0; s < n; s++) {
            const Scalar c = K::scalar(f, s);
            CHECK(
                cellwise(K::mul(f, x, c), x, y,
                         [n, s](uint64_t a, uint64_t) { return a * s % n; }));
            CHECK(cellwise(
                K::addmul(f, y, x, c), x, y,
                [n, s](uint64_t a, uint64_t b) { return (b + a * s) % n; }));
        }
    }

    uint64_t random_word()
    {
        uint64_t w = 0;
        for (uint32_t c = 0; c < CPW; c++)
            w |= rnd_residue(p) << (c * B);
        return w;
    }

    /************************************************************************
    **
    **  Cases
    */

    // Lengths: a word and one cell short of it, row ends inside the
    // second and later words
    vector<uint32_t> lengths() const
    {
        const uint32_t l[] = { 0,       1,           CPW - 1, CPW, CPW + 1,
                               2 * CPW, 3 * CPW - 1, 20,      200, 1000 };
        return vector<uint32_t>(l, l + sizeof(l) / sizeof(l[0]));
    }

    vector<uint64_t> random_cells(uint32_t len)
    {
        vector<uint64_t> x(len);
        for (uint32_t j = 0; j < len; j++)
            x[j] = rnd_residue(p);
        return x;
    }

    void run()
    {
        snprintf(where, sizeof(where), "PK p = %llu", (unsigned long long)p);

        // every pair (x, y), every value x with every s, at every position:
        // cell c of word k holds pair (k + c) mod p^2
        const uint32_t   np = (uint32_t)(p * p);
        vector<uint64_t> pa(np * CPW), pb(np * CPW);
        for (uint32_t j = 0; j < np * CPW; j++) {
            const uint32_t pair = (j / CPW + j % CPW) % np;
            pa[j] = pair / p;
            pb[j] = pair % p;
        }
        binary(pa, pb);
        unary(pa);
        for (uint64_t s = 0; s < p; s++)
            scaled(pb, pa, s);
        for (uint32_t k = 0; k < np; k++) {
            uint64_t x = 0, y = 0;
            for (uint32_t c = 0; c < CPW; c++) {
                x |= pa[k * CPW + c] << (c * B);
                y |= pb[k * CPW + c] << (c * B);
            }
            words(x, y);
        }

        const uint64_t ss[] = { 0, 1, 2, 3, p - 3, p - 2, p - 1, rnd() % p };
        vector<uint32_t> ls = lengths();
        for (size_t t = 0; t < ls.size(); t++) {
            const vector<uint64_t> xa = random_cells(ls[t]);
            const vector<uint64_t> xb = random_cells(ls[t]);
            binary(xa, xb);
            unary(xa);
            for (size_t k = 0; k < sizeof(ss) / sizeof(ss[0]); k++)
                scaled(xb, xa, ss[k] % p);

            // a single nonzero cell, at each position up to 3 CPW
            for (uint32_t j = 0; j < ls[t] && j < 3 * CPW; j++) {
                vector<uint64_t> z(ls[t], 0);
                z[j] = 1 + rnd() % (p - 1);
                unary(z);
            }
        }
        for (int k = 0; k < 2000; k++)
            words(random_word(), random_word());
    }
};

/****************************************************************************
**
**  The kind against M8: every operation of packmat.h on PK and on M8
**  objects of the same entries; the PK words must be those of M8's result,
**  packed by ref::pack
*/

struct Twin {
    Buf         b4, b8;
    packmat_mat v4, v8;

    Twin(const packmat_field * f4,
         const packmat_field * f8,
         const ref::Mat &      m)
        : b4(packmat_matrix_words(f4, m.nrows, m.ncols)),
          b8(packmat_matrix_words(f8, m.nrows, m.ncols))
    {
        fill(f4, b4, m);
        fill(f8, b8, m);
        v4 = b4.view(f4, m.nrows, m.ncols);
        v8 = b8.view(f8, m.nrows, m.ncols);
    }

    // a garbage-filled pair of the given dimensions
    Twin(const packmat_field * f4,
         const packmat_field * f8,
         uint32_t              nrows,
         uint32_t              ncols)
        : b4(packmat_matrix_words(f4, nrows, ncols)),
          b8(packmat_matrix_words(f8, nrows, ncols))
    {
        for (size_t k = 0; k < b4.words; k++)
            b4.data()[k] = rnd();
        for (size_t k = 0; k < b8.words; k++)
            b8.data()[k] = rnd();
        v4 = b4.view(f4, nrows, ncols);
        v8 = b8.view(f8, nrows, ncols);
    }

    // The PK words are those of the M8 entries, canonical, guards intact
    bool agree()
    {
        ref::Mat e(v8.nrows, v8.ncols);
        for (uint32_t i = 0; i < v8.nrows; i++)
            for (uint32_t j = 0; j < v8.ncols; j++)
                e.at(i, j) = packmat_mat_get(v8, i, j);
        return b4.same(ref::pack(e, 4)) && b4.guards_ok() && b8.guards_ok() &&
               packmat_check_invariants(v4);
    }

  private:
    Twin(const Twin &);
    Twin & operator=(const Twin &);
};

void kind_shape(const packmat_field * f4,
                const packmat_field * f8,
                uint32_t              nr,
                uint32_t              nc)
{
    snprintf(where, sizeof(where), "PK against M8: p = %llu, %u x %u",
             (unsigned long long)f4->n, nr, nc);
    const uint64_t p = f4->n, s = rnd() % p;
    const ref::Mat A = random_mat(p, nr, nc), B = random_mat(p, nr, nc);

    // whole objects
    {
        Twin a(f4, f8, A), b(f4, f8, B), d(f4, f8, nr, nc);
        packmat_add(d.v4, a.v4, b.v4);
        packmat_add(d.v8, a.v8, b.v8);
        CHECK(d.agree());
        packmat_sub(d.v4, a.v4, b.v4);
        packmat_sub(d.v8, a.v8, b.v8);
        CHECK(d.agree());
        packmat_neg(d.v4, a.v4);
        packmat_neg(d.v8, a.v8);
        CHECK(d.agree());
        packmat_scale(d.v4, a.v4, s);
        packmat_scale(d.v8, a.v8, s);
        CHECK(d.agree());
        packmat_addmul(d.v4, b.v4, s);
        packmat_addmul(d.v8, b.v8, s);
        CHECK(d.agree());
        packmat_addmul(a.v4, a.v4, s);
        packmat_addmul(a.v8, a.v8, s);
        CHECK(a.agree());
        CHECK(packmat_weight(b.v4) == packmat_weight(b.v8));
        CHECK(packmat_distance(a.v4, b.v4) == packmat_distance(a.v8, b.v8));
        CHECK(packmat_equal(a.v4, b.v4) == packmat_equal(a.v8, b.v8));
        CHECK(packmat_compare(a.v4, b.v4) == packmat_compare(a.v8, b.v8));
        CHECK(packmat_is_zero(a.v4) == packmat_is_zero(a.v8));
        packmat_identity(d.v4);
        packmat_identity(d.v8);
        CHECK(d.agree());
        CHECK(packmat_is_identity(d.v4) == packmat_is_identity(d.v8));
    }

    // rows, columns, copies
    if (nr > 0 && nc > 0) {
        Twin           a(f4, f8, A);
        const uint32_t i = (uint32_t)(rnd() % nr), j = (uint32_t)(rnd() % nr);
        const uint32_t c = (uint32_t)(rnd() % nc), e = (uint32_t)(rnd() % nc);
        packmat_add_rows(a.v4, i, j, s);
        packmat_add_rows(a.v8, i, j, s);
        CHECK(a.agree());
        packmat_mult_row(a.v4, j, s);
        packmat_mult_row(a.v8, j, s);
        CHECK(a.agree());
        packmat_swap_rows(a.v4, i, j);
        packmat_swap_rows(a.v8, i, j);
        CHECK(a.agree());
        packmat_add_cols(a.v4, c, e, s);
        packmat_add_cols(a.v8, c, e, s);
        CHECK(a.agree());
        packmat_mult_col(a.v4, e, s);
        packmat_mult_col(a.v8, e, s);
        CHECK(a.agree());
        packmat_swap_cols(a.v4, c, e);
        packmat_swap_cols(a.v8, c, e);
        CHECK(a.agree());
        CHECK(packmat_position_nonzero_in_row(a.v4, i, c) ==
              packmat_position_nonzero_in_row(a.v8, i, c));

        Twin t(f4, f8, nc, nr);
        packmat_transpose(t.v4, a.v4);
        packmat_transpose(t.v8, a.v8);
        CHECK(t.agree());

        const uint32_t   sr = 1 + (uint32_t)(rnd() % nr);
        const uint32_t   sc = 1 + (uint32_t)(rnd() % nc);
        vector<uint32_t> ri(sr), ci(sc);
        for (uint32_t k = 0; k < sr; k++)
            ri[k] = (uint32_t)(rnd() % nr);
        for (uint32_t k = 0; k < sc; k++)
            ci[k] = (uint32_t)(rnd() % nc);
        Twin x(f4, f8, sr, sc);
        packmat_extract_submatrix(x.v4, a.v4, packmat_indices(&ri[0], sr),
                                  packmat_indices(&ci[0], sc));
        packmat_extract_submatrix(x.v8, a.v8, packmat_indices(&ri[0], sr),
                                  packmat_indices(&ci[0], sc));
        CHECK(x.agree());
        Twin           b(f4, f8, B);
        const uint32_t off = (uint32_t)(rnd() % (nc - sc + 1));
        packmat_copy_submatrix(b.v4, x.v4, packmat_range(0, sr),
                               packmat_range(0, sr), packmat_range(off, sc),
                               packmat_range(0, sc));
        packmat_copy_submatrix(b.v8, x.v8, packmat_range(0, sr),
                               packmat_range(0, sr), packmat_range(off, sc),
                               packmat_range(0, sc));
        CHECK(b.agree());

        // row 0 as a vector
        Twin v(f4, f8, 1, nc);
        packmat_copy_row_to_vector(v.v4, a.v4, i);
        packmat_copy_row_to_vector(v.v8, a.v8, i);
        CHECK(v.agree());
        Twin w(f4, f8, random_mat(p, 1, nc));
        packmat_vec_addmul(w.v4, v.v4, s, c < e ? c : e, c < e ? e : c);
        packmat_vec_addmul(w.v8, v.v8, s, c < e ? c : e, c < e ? e : c);
        CHECK(w.agree());
        packmat_vec_scale(w.v4, s, c, nc);
        packmat_vec_scale(w.v8, s, c, nc);
        CHECK(w.agree());
        CHECK(packmat_vec_dot(v.v4, w.v4) == packmat_vec_dot(v.v8, w.v8));
        CHECK(packmat_vec_position_nonzero(w.v4, c) ==
              packmat_vec_position_nonzero(w.v8, c));
        CHECK(packmat_vec_position_last_nonzero(w.v4) ==
              packmat_vec_position_last_nonzero(w.v8));
        CHECK(packmat_vec_normalize(w.v4) == packmat_vec_normalize(w.v8));
        CHECK(w.agree());
        packmat_copy_vector_to_row(a.v4, j, w.v4);
        packmat_copy_vector_to_row(a.v8, j, w.v8);
        CHECK(a.agree());
    }

    // products: A B^T, v A, A v; Kronecker of small ones
    {
        Twin a(f4, f8, A), b(f4, f8, B), bt(f4, f8, nc, nr);
        packmat_transpose(bt.v4, b.v4);
        packmat_transpose(bt.v8, b.v8);
        Twin d(f4, f8, nr, nr);
        CHECK(mul_checked(d.v4, a.v4, bt.v4, 0, 0) == PACKMAT_OK);
        CHECK(mul_checked(d.v8, a.v8, bt.v8, 0, 0) == PACKMAT_OK);
        CHECK(d.agree());
        Twin v(f4, f8, random_mat(p, 1, nr)), x(f4, f8, 1, nc);
        CHECK(vec_mul_mat_checked(x.v4, v.v4, a.v4, 0, 0) == PACKMAT_OK);
        CHECK(vec_mul_mat_checked(x.v8, v.v8, a.v8, 0, 0) == PACKMAT_OK);
        CHECK(x.agree());
        Twin w(f4, f8, random_mat(p, 1, nc)), y(f4, f8, 1, nr);
        CHECK(packmat_mat_mul_vec(y.v4, a.v4, w.v4, 0, 0) == PACKMAT_OK);
        CHECK(packmat_mat_mul_vec(y.v8, a.v8, w.v8, 0, 0) == PACKMAT_OK);
        CHECK(y.agree());
        if (nr <= 5 && nc <= 9) {
            Twin k(f4, f8, nr * nr, nc * nc);
            CHECK(packmat_kronecker(k.v4, a.v4, b.v4, 0, 0) == PACKMAT_OK);
            CHECK(packmat_kronecker(k.v8, a.v8, b.v8, 0, 0) == PACKMAT_OK);
            CHECK(k.agree());
        }
    }

    // elimination on PK words with tables of at most 256 KiB: rank and
    // determinant in a copy of rows of a word or more (rank of a^T if a's
    // rows share words and a^T's do not), the inverse in dst or, if its
    // rows share words, in such a copy beside n indices; packmat_echelon on
    // shared rows without scratch
    const size_t tables = (size_t)256 << 10;
    const size_t copy = (size_t)nr * packmat::pk_words(16, nc) * 8;
    const size_t rcopy = nc > 0 && nc <= 8 && nr > 8
                             ? (size_t)nc * packmat::pk_words(16, nr) * 8
                             : copy;
    const size_t perm = ((size_t)nr * 4 + 7) / 8 * 8;
    CHECK(packmat_echelon_scratch(f4, nr, nc) <=
          (nc <= 8 && nc > 0 ? 0 : tables));
    CHECK(packmat_rank_scratch(f4, nr, nc) >= rcopy &&
          packmat_rank_scratch(f4, nr, nc) <= rcopy + tables);
    if (nr == nc) {
        CHECK(packmat_determinant_scratch(f4, nr) ==
              packmat_rank_scratch(f4, nr, nr));
        const size_t icopy = nr > 0 && nr <= 8 ? copy : 0;
        CHECK(packmat_inverse_scratch(f4, nr) >= perm + icopy &&
              packmat_inverse_scratch(f4, nr) <= perm + icopy + tables);
    }
    {
        const uint32_t   dmin = nr < nc ? nr : nc;
        Twin             a(f4, f8, A);
        Scratch          s4(packmat_echelon_scratch(f4, nr, nc));
        Scratch          s8(packmat_echelon_scratch(f8, nr, nc));
        vector<uint32_t> p4(dmin + 1), p8(dmin + 1);
        uint32_t         r4 = 0, r8 = 1;
        CHECK(packmat_echelon(a.v4, 0, PACKMAT_ECHELON_REDUCED, &p4[0], &r4,
                              0, s4.data(), 0, 0) == PACKMAT_OK);
        CHECK(packmat_echelon(a.v8, 0, PACKMAT_ECHELON_REDUCED, &p8[0], &r8,
                              0, s8.data(), 0, 0) == PACKMAT_OK);
        CHECK(a.agree() && r4 == r8 && s4.ok() && s8.ok());
        CHECK(memcmp(&p4[0], &p8[0], r4 * sizeof(uint32_t)) == 0);
        if (nr != nc)
            return;
        Twin     b(f4, f8, A);
        Scratch  d4(packmat_determinant_scratch(f4, nr));
        Scratch  d8(packmat_determinant_scratch(f8, nr));
        uint64_t det4 = ~0ull, det8 = 0;
        CHECK(packmat_determinant(b.v4, &det4, d4.data(), 0, 0) ==
              PACKMAT_OK);
        CHECK(packmat_determinant(b.v8, &det8, d8.data(), 0, 0) ==
              PACKMAT_OK);
        CHECK(det4 == det8 && d4.ok() && d8.ok() && b.agree());
        Scratch   i4(packmat_inverse_scratch(f4, nr));
        Scratch   i8(packmat_inverse_scratch(f8, nr));
        Twin      d(f4, f8, nr, nr);
        const int st4 = packmat_inverse(d.v4, b.v4, i4.data(), 0, 0);
        const int st8 = packmat_inverse(d.v8, b.v8, i8.data(), 0, 0);
        CHECK(st4 == st8 && i4.ok() && i8.ok());
        CHECK(st4 != PACKMAT_OK || d.agree());
    }
}

void test_kind()
{
    // 6, 7 and 8 rows: the transposes share words two a word
    const uint32_t rows[] = { 0, 1, 2, 3, 5, 6, 7, 8, 9, 12, 17 };
    const uint32_t cols[] = { 0, 1,  2,  3,  4,  5,  6,  7, 8,
                              9, 12, 15, 16, 17, 31, 32, 33 };
    for (uint64_t p = 5; p <= 7; p += 2) {
        Field F4(PACKMAT_PK, p, 1), F8(PACKMAT_M8, p, 1);
        for (uint32_t r : rows)
            for (uint32_t c : cols)
                kind_shape(F4.f, F8.f, r, c);
        kind_shape(F4.f, F8.f, 40, 40);
        kind_shape(F4.f, F8.f, 100, 300);
        // A B^T from panels of more than one block of rows of B^T, also
        // with rows of the result that share words
        kind_shape(F4.f, F8.f, 40, 2100);
        kind_shape(F4.f, F8.f, 5, 2100);
        // v * M and M * v over chunks of columns
        kind_shape(F4.f, F8.f, 2, 4500);
        kind_shape(F4.f, F8.f, 3, 8193);
    }
}

/****************************************************************************
**
**  Products against the cell reference, not M8: every route and greasing
**  plan, with d garbage, exact scratch and guards; entries all p - 1 in a
**  third of the cases, so that sums are largest
*/

bool same_cells(const packmat_field * f, Buf & b, const ref::Mat & m)
{
    return b.same(ref::pack(m, 4)) && b.guards_ok() &&
           packmat_check_invariants(b.view(f, m.nrows, m.ncols));
}

void product_case(const packmat_field * f, uint32_t m, uint32_t k, uint32_t n)
{
    const uint64_t p = f->n;
    ref::Mat       A = random_mat(p, m, k), B = random_mat(p, k, n);
    if (rnd() % 3 == 0) {
        for (size_t t = 0; t < A.e.size(); t++)
            A.e[t] = p - 1;
        for (size_t t = 0; t < B.e.size(); t++)
            B.e[t] = p - 1;
    }
    const ref::Mat want = ref::product(p, A, B);
    Buf a(packmat_matrix_words(f, m, k)), b(packmat_matrix_words(f, k, n)),
        d(packmat_matrix_words(f, m, n));
    fill(f, a, A);
    fill(f, b, B);
    for (size_t t = 0; t < d.words; t++)
        d.data()[t] = rnd();
    CHECK(packmat_mul_scratch(f, m, k, n) <= ((size_t)256 << 10));
    CHECK(mul_checked(d.view(f, m, n), a.view(f, m, k), b.view(f, k, n), 0,
                      0) == PACKMAT_OK);
    CHECK(same_cells(f, d, want));
    CHECK(same_cells(f, a, A) && same_cells(f, b, B));
}

void test_products()
{
    // dimensions 0..9, around 16 and 32, and some large ones
    const uint32_t dims[] = { 0, 1,  2,  3,  4,  5,  7, 8,
                              9, 15, 16, 17, 31, 33, 64 };
    // greasing plans: rows of b per table, tables per pass, slice words
    const uint32_t plans[][3] = { { 0, 0, 0 }, { 1, 1, 0 }, { 2, 2, 1 },
                                  { 3, 1, 2 }, { 3, 4, 3 }, { 6, 1, 0 },
                                  { 4, 3, 1 }, { 1, 5, 1 } };
    for (uint64_t p = 5; p <= 7; p += 2) {
        Field F(PACKMAT_PK, p, 0);
        for (uint32_t route : { 0u, 1u, 3u, 4u }) {
            packmat::pk_mul_route_override = route;
            for (const uint32_t * q : plans) {
                if (route != 3 && q[0])
                    continue;
                for (int t = 0; t < 3; t++)
                    pk_grease_override[t] = q[t];
                snprintf(where, sizeof(where),
                         "PK products: p = %llu, route %u, plan %u %u %u",
                         (unsigned long long)p, route, q[0], q[1], q[2]);
                for (uint32_t m : dims)
                    for (uint32_t k : dims)
                        for (uint32_t n : dims)
                            if ((m * 7 + k * 3 + n) % 4 == 0 || route == 0)
                                product_case(F.f, m, k, n);
                product_case(F.f, 100, 129, 300);
                product_case(F.f, 300, 50, 17);
                product_case(F.f, 9, 1000, 33);
                product_case(F.f, 70, 8, 70);
            }
        }
        packmat::pk_mul_route_override = 0;
        for (int t = 0; t < 3; t++)
            pk_grease_override[t] = 0;
        snprintf(where, sizeof(where), "PK products: p = %llu, large",
                 (unsigned long long)p);
        product_case(F.f, 400, 400, 400);
        product_case(F.f, 1000, 33, 1100);
        product_case(F.f, 5, 2100, 40);
    }
}

// v * M against the cell reference
void vec_mul_case(const packmat_field * f,
                  const ref::Mat &      V,
                  const ref::Mat &      M)
{
    Buf v(packmat_matrix_words(f, 1, V.ncols)),
        m(packmat_matrix_words(f, M.nrows, M.ncols)),
        d(packmat_matrix_words(f, 1, M.ncols));
    fill(f, v, V);
    fill(f, m, M);
    CHECK(vec_mul_mat_checked(d.view(f, 1, M.ncols), v.view(f, 1, V.ncols),
                              m.view(f, M.nrows, M.ncols), 0,
                              0) == PACKMAT_OK);
    CHECK(same_cells(f, d, ref::product(f->n, V, M)));
}

// v * M at the bounds of its sums. Lanes of 16 bits (rows of 2 and 3
// words): all products (p - 1)^2 but the last, whose entry of v is c, so
// that each lane reaches the most for its residue; for p = 7 the floor by
// m18 holds below 1214 rows, the lanes below 1821. Wider rows over GF(7):
// a sum of 7 in every cell for t = 1, 2, 3 and none for 7 - t, where sums
// not in excess form leave cells of 7.
void test_vec_mul_bounds()
{
    for (uint64_t p = 5; p <= 7; p += 2) {
        Field                 F(PACKMAT_PK, p, 0);
        const packmat_field * f = F.f;
        vector<uint32_t>      ks;
        for (uint32_t k = 1200; k <= 1300; k++)
            ks.push_back(k);
        for (uint32_t k : { 1820u, 1821u, 1822u, 2047u, 2048u, 2049u, 4095u,
                            4096u, 4097u })
            ks.push_back(k);
        for (uint32_t n : { 17u, 40u })
            for (uint32_t k : ks)
                for (uint64_t c = 0; c < p; c++) {
                    snprintf(where, sizeof(where),
                             "PK v * M bounds: p = %llu, %u x %u, c = %llu",
                             (unsigned long long)p, k, n,
                             (unsigned long long)c);
                    ref::Mat V(1, k), M(k, n);
                    for (uint32_t j = 0; j < k; j++)
                        V.at(0, j) = p - 1;
                    V.at(0, k - 1) = c;
                    for (size_t t = 0; t < M.e.size(); t++)
                        M.e[t] = p - 1;
                    vec_mul_case(f, V, M);
                }
    }
    Field          F(PACKMAT_PK, 7, 0);
    const uint64_t v[] = { 1, 1, 2, 2, 3, 3 };
    ref::Mat       V(1, 6), M(6, 65);
    for (uint32_t j = 0; j < 6; j++) {
        V.at(0, j) = v[j];
        for (uint32_t c = 0; c < 65; c++)
            M.at(j, c) = j % 2 ? 4 : 3;
    }
    snprintf(where, sizeof(where), "PK v * M bounds: excess form");
    vec_mul_case(F.f, V, M);
}

// Random, but unit lower triangular in the leading min(m, n) square, so
// that the pivots are the first columns
ref::Mat leading(uint64_t p, uint32_t m, uint32_t n)
{
    ref::Mat A = random_mat(p, m, n);
    for (uint32_t i = 0; i < m && i < n; i++)
        for (uint32_t j = i; j < m && j < n; j++)
            A.at(i, j) = i == j;
    return A;
}

// The queries ask for no more than inputs whose pivots are the first
// columns use: such a call writes the last word of its scratch, for rank and
// determinant (a copy, then tables), the inverse (indices, a copy for rows
// that share words, then tables or M8's inverse), packmat_echelon and the
// products (panels or greasing)
void test_scratch_used()
{
    enum { RANK, DET, INV, ECH, MUL };
    struct Case {
        int      op;
        uint32_t m, k, n;
    };
    const Case cases[] = {
        { RANK, 1, 65, 0 },      { RANK, 2, 65, 0 },
        { RANK, 10, 65, 0 },     { RANK, 1, 100000, 0 },
        { RANK, 30000, 8, 0 },   { RANK, 300, 300, 0 },
        { RANK, 500, 3000, 0 },  { DET, 1, 0, 0 },
        { DET, 8, 0, 0 },        { DET, 65, 0, 0 },
        { DET, 300, 0, 0 },      { INV, 1, 0, 0 },
        { INV, 8, 0, 0 },        { INV, 9, 0, 0 },
        { INV, 63, 0, 0 },       { INV, 65, 0, 0 },
        { INV, 175, 0, 0 },      { INV, 176, 0, 0 },
        { INV, 300, 0, 0 },      { ECH, 1, 65, 0 },
        { ECH, 300, 64, 0 },     { ECH, 200, 3000, 0 },
        { MUL, 4, 4, 4 },        { MUL, 8, 8, 8 },
        { MUL, 20, 20, 20 },     { MUL, 4, 64, 127 },
        { MUL, 200, 200, 200 },  { MUL, 400, 400, 400 },
        { MUL, 800, 300, 300 },  { MUL, 1000, 33, 1100 },
        { MUL, 100, 301, 2200 },
    };
    for (uint64_t p = 5; p <= 7; p += 2) {
        Field                 F(PACKMAT_PK, p, 0);
        const packmat_field * f = F.f;
        for (const Case & c : cases) {
            snprintf(where, sizeof(where),
                     "PK scratch used: p = %llu, op %d, %u %u %u",
                     (unsigned long long)p, c.op, c.m, c.k, c.n);
            const bool     square = c.op == DET || c.op == INV;
            const uint32_t ac = square ? c.m : c.k;
            const ref::Mat A =
                c.op == MUL ? random_mat(p, c.m, ac) : leading(p, c.m, ac);
            const ref::Mat B = random_mat(p, c.k, c.n);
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
}

// The routes by the scratch they take: the narrow elimination (a copy, no
// tables) up to 4 words a row; tables of 1, 2 and 3 pivot rows from 0, 20
// and 400 rows for p = 5, from 0, 40 and 2000 for p = 7, at most 256 KiB;
// the inverse through M8 cells from 65 to 175 rows; greasing products from
// 400^3 (p = 5) and 300^3 (p = 7) cell products, for p = 7 with 3 tables a
// pass from 800 rows of a
void test_routes()
{
    snprintf(where, sizeof(where), "PK routes");
    for (uint64_t p = 5; p <= 7; p += 2) {
        Field                 F(PACKMAT_PK, p, 0);
        const packmat_field * f = F.f;
        const uint64_t        e2 = p * p, e3 = p * p * p;
        CHECK(packmat_rank_scratch(f, 10, 64) == 10 * 4 * 8);
        CHECK(packmat_rank_scratch(f, 10, 65) == 10 * 5 * 8 + 2 * p * 5 * 8);
        CHECK(packmat_inverse_scratch(f, 64) == 64 * 4);
        CHECK(packmat_inverse_scratch(f, 65) == 33 * 8 + 65 * 9 * 8);
        CHECK(packmat_inverse_scratch(f, 175) == 88 * 8 + 175 * 22 * 8);
        CHECK(packmat_inverse_scratch(f, 176) ==
              88 * 8 + (p == 5 ? 2 * e2 : 2 * e2) * 11 * 8);
        CHECK(packmat_echelon_scratch(f, 399, 1000) == 2 * e2 * 63 * 8);
        CHECK(packmat_echelon_scratch(f, 1000, 1000) ==
              (p == 5 ? 2 * e3 : 2 * e2) * 63 * 8);
        const size_t panels =
            packmat_mul_scratch(f, 4, 350, 350);    // panels at any size
        CHECK(packmat_mul_scratch(f, 350, 350, 350) ==
              (p == 5 ? panels : 2 * e2 * 22 * 8));
        CHECK(packmat_mul_scratch(f, 400, 400, 400) ==
              (p == 5 ? 2 * e3 * 25 * 8 : 2 * e2 * 25 * 8));
        const uint32_t edge[] = { p == 5 ? 20u : 40u, p == 5 ? 400u : 2000u };
        for (uint32_t x : edge)
            for (uint32_t r : { x - 1, x }) {
                const uint64_t e = 2 * (r < edge[0]   ? p
                                        : r < edge[1] ? e2
                                                      : e3);
                const uint64_t w = e * 63 <= 32768 ? e * 63 : 32768 / e * e;
                CHECK(packmat_echelon_scratch(f, r, 1000) == w * 8);
            }
        for (uint32_t m : { 799u, 800u })
            CHECK(packmat_mul_scratch(f, m, 300, 300) == (p == 5 ? 2 * e3
                                                          : m < 800
                                                              ? 2 * e2
                                                              : 3 * e2) *
                                                             19 * 8);
    }
}

}    // namespace

void test_pk()
{
    for (size_t t = 0; t < sizeof(PRIMES) / sizeof(PRIMES[0]); t++) {
        Prime P(PRIMES[t]);
        P.run();
    }
    test_kind();
    test_products();
    test_vec_mul_bounds();
    test_routes();
    test_scratch_used();
}
