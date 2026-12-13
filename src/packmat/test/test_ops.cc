/****************************************************************************
**
**  This file is part of GAP, a system for computational discrete algebra.
**
**  Copyright of GAP belongs to its developers, whose names are too numerous
**  to list here. Please refer to the COPYRIGHT file for details.
**
**  SPDX-License-Identifier: GPL-2.0-or-later
**
**  Unit tests of the arithmetic, row, column, copy and product functions
**  of packmat.h (from packmat_add on) against ref.h. Destinations start as
**  guard-word garbage wherever the functions do not read them.
*/

#include "common.h"

#include "../gf3.h"
#include "../lanes.h"

#include <new>
#include <string>

// Views of 32 GiB of mapped zeros for test_m64_huge_k, in the release
// build only: 2^21 page faults take about 10 s
#if (defined(__unix__) || defined(__APPLE__)) &&                             \
    UINTPTR_MAX > 0xffffffffu && !defined(PACKMAT_DEBUG)
#define PACKMAT_TEST_HUGE_VIEWS
#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>
#endif

using std::vector;

static size_t words(const packmat_field * f, uint32_t nrows, uint32_t ncols)
{
    return (size_t)packmat_matrix_words(f, nrows, ncols);
}

static packmat_mat load(const packmat_field * f, Buf & b, const ref::Mat & m)
{
    fill(f, b, m);
    return b.view(f, m.nrows, m.ncols);
}

// b holds exactly m, its guard words are intact, and invariants hold
static bool holds(const packmat_field * f, Buf & b, const ref::Mat & m)
{
    return b.same(pack_for(f, m)) && b.guards_ok() &&
           packmat_check_invariants(b.view(f, m.nrows, m.ncols));
}

// Random words in place of the guard pattern
static void scramble(Buf & b)
{
    for (size_t k = 0; k < b.words; k++)
        b.data()[k] = rnd();
}

// Rows often zero, at most two nonzero entries otherwise
static ref::Mat sparse_mat(uint64_t n, uint32_t nrows, uint32_t ncols)
{
    ref::Mat m(nrows, ncols);
    for (uint32_t i = 0; i < nrows && ncols > 0; i++) {
        const unsigned k = (unsigned)(rnd() % 3);
        for (unsigned t = 0; t < k; t++) {
            const uint32_t j = (uint32_t)(rnd() % ncols);
            m.at(i, j) = 1 + rnd() % (n - 1);
        }
    }
    return m;
}

// 0, 1, n - 1, a random residue, and non-units: small prime factors of
// n, and one with a larger common factor if a random search finds it
static vector<uint64_t> scalars(uint64_t n)
{
    vector<uint64_t> v;
    v.push_back(0);
    v.push_back(1);
    if (n == 2)
        return v;
    v.push_back(n - 1);
    v.push_back(2 + rnd() % (n - 2));
    const uint64_t small[] = { 2, 3, 5 };
    for (size_t k = 0; k < 3; k++)
        if (small[k] < n && n % small[k] == 0)
            v.push_back(small[k]);
    for (int t = 0; t < 32; t++) {
        const uint64_t s = 2 + rnd() % (n - 2);
        if (ref::gcd(n, s) > 5) {
            v.push_back(s);
            break;
        }
    }
    return v;
}

/****************************************************************************
**
**  Index lists
*/

struct Indices {
    vector<uint32_t> v;
    bool             range;

    packmat_index ix() const
    {
        const uint32_t len = (uint32_t)v.size();
        if (range)
            return packmat_range(len ? v[0] : 0, len);
        return packmat_indices(len ? &v[0] : 0, len);
    }
};

// len indices below bound. kind 0: a range; 1: a list of consecutive
// indices; 2: a random list, with repeats. Starts near word boundaries
// are preferred. Needs len <= bound for kinds 0 and 1, bound > 0 for 2.
static Indices choose(uint32_t bound, uint32_t len, int kind)
{
    Indices r;
    r.range = kind == 0;
    if (kind == 2) {
        for (uint32_t k = 0; k < len; k++)
            r.v.push_back((uint32_t)(rnd() % bound));
        return r;
    }
    const uint32_t room = bound - len;
    const uint32_t starts[] = { 0, 1, 31, 32, 33, 63, 64, 65, room };
    uint32_t       start = starts[rnd() % 9];
    if (start > room)
        start = (uint32_t)(rnd() % (room + 1));
    for (uint32_t k = 0; k < len; k++)
        r.v.push_back(start + k);
    return r;
}

static bool can_choose(uint32_t bound, uint32_t len, int kind)
{
    return kind == 2 ? (bound > 0 || len == 0) : len <= bound;
}

// choose(bound, len, kind), shifted by off
static Indices choose_in(uint32_t off, uint32_t bound, uint32_t len, int kind)
{
    Indices r = choose(bound, len, kind);
    for (size_t k = 0; k < r.v.size(); k++)
        r.v[k] += off;
    return r;
}

// Two disjoint parts of [0, total), total >= 2: [s0, s0 + sn) and
// [t0, t0 + tn), in random order
struct Split {
    uint32_t s0, sn, t0, tn;

    explicit Split(uint32_t total)
    {
        const uint32_t h = 1 + (uint32_t)(rnd() % (total - 1));
        const bool     low = rnd() % 2;
        s0 = low ? 0 : h;
        sn = low ? h : total - h;
        t0 = low ? h : 0;
        tn = low ? total - h : h;
    }
};

/****************************************************************************
**
**  Whole objects
*/

static void
test_whole(const packmat_field * f, uint32_t nrows, uint32_t ncols)
{
    const uint64_t    n = f->n;
    const ref::Mat    A = random_mat(n, nrows, ncols);
    const ref::Mat    B = random_mat(n, nrows, ncols);
    const ref::Mat    Z(nrows, ncols);
    const size_t      w = words(f, nrows, ncols);
    Buf               a(w), b(w), d(w);
    const packmat_mat va = load(f, a, A), vb = load(f, b, B);
    const packmat_mat vd = d.view(f, nrows, ncols);

    packmat_add(vd, va, vb);
    CHECK(holds(f, d, ref::sum(n, A, B)));
    packmat_sub(vd, va, vb);
    CHECK(holds(f, d, ref::difference(n, A, B)));
    packmat_neg(vd, va);
    CHECK(holds(f, d, ref::difference(n, Z, A)));
    CHECK(holds(f, a, A) && holds(f, b, B));

    // dst is an operand
    load(f, d, A);
    packmat_add(vd, vd, vb);
    CHECK(holds(f, d, ref::sum(n, A, B)));
    load(f, d, B);
    packmat_add(vd, va, vd);
    CHECK(holds(f, d, ref::sum(n, A, B)));
    load(f, d, B);
    packmat_sub(vd, va, vd);
    CHECK(holds(f, d, ref::difference(n, A, B)));
    load(f, d, A);
    packmat_sub(vd, vd, vd);
    CHECK(holds(f, d, Z));
    load(f, d, A);
    packmat_neg(vd, vd);
    CHECK(holds(f, d, ref::difference(n, Z, A)));

    const vector<uint64_t> sc = scalars(n);
    for (size_t k = 0; k < sc.size(); k++) {
        const uint64_t s = sc[k];
        packmat_scale(vd, va, s);
        CHECK(holds(f, d, ref::scaled(n, A, s)));
        load(f, d, A);
        packmat_scale(vd, vd, s);
        CHECK(holds(f, d, ref::scaled(n, A, s)));
        load(f, d, A);
        packmat_addmul(vd, vb, s);
        CHECK(holds(f, d, ref::sum(n, A, ref::scaled(n, B, s))));
        load(f, d, A);
        packmat_addmul(vd, vd, s);
        CHECK(holds(f, d, ref::sum(n, A, ref::scaled(n, A, s))));
    }

    CHECK(packmat_weight(va) == ref::weight(A));
    CHECK(packmat_distance(va, vb) == ref::distance(A, B));
    CHECK(packmat_distance(va, va) == 0);
    const ref::Mat S = sparse_mat(n, nrows, ncols);
    load(f, d, S);
    CHECK(packmat_weight(vd) == ref::weight(S));
    CHECK(packmat_distance(vd, va) == ref::distance(S, A));
}

/****************************************************************************
**
**  Rows and columns
*/

static void test_rows(const packmat_field * f, uint32_t nrows, uint32_t ncols)
{
    if (nrows == 0)
        return;
    const uint64_t    n = f->n;
    const ref::Mat    A = random_mat(n, nrows, ncols);
    Buf               d(words(f, nrows, ncols));
    const packmat_mat vd = d.view(f, nrows, ncols);
    const uint32_t    r = packmat_rows_per_word(f, ncols);

    const vector<uint64_t> sc = scalars(n);
    for (int t = 0; t < 6; t++) {
        const uint32_t i = (uint32_t)(rnd() % nrows);
        uint32_t       j;
        switch (t) {
        case 0:    // the same row
            j = i;
            break;
        case 1:    // in the same word if rows share words
            j = i / r * r + (uint32_t)(rnd() % r);
            break;
        case 2:    // in the next word
            j = (i + r) % nrows;
            break;
        default:
            j = (uint32_t)(rnd() % nrows);
        }
        if (j >= nrows)
            j = i;
        snprintf(where, sizeof(where),
                 "rows: kind %u, n = %llu, %u x %u, %u, %u", f->kind,
                 (unsigned long long)n, nrows, ncols, i, j);

        ref::Mat R = A;
        ref::swap_rows(R, i, j);
        load(f, d, A);
        packmat_swap_rows(vd, i, j);
        CHECK(holds(f, d, R));

        for (size_t k = 0; k < sc.size(); k++) {
            const uint64_t s = sc[k];
            R = A;
            for (uint32_t c = 0; c < ncols; c++)
                R.at(i, c) = ref::mul(n, s, A.at(i, c));
            load(f, d, A);
            packmat_mult_row(vd, i, s);
            CHECK(holds(f, d, R));

            R = A;
            for (uint32_t c = 0; c < ncols; c++)
                R.at(i, c) =
                    ref::add(n, A.at(i, c), ref::mul(n, s, A.at(j, c)));
            load(f, d, A);
            packmat_add_rows(vd, i, j, s);
            CHECK(holds(f, d, R));
        }
    }

    // pivot search, on a matrix with many zero rows
    snprintf(where, sizeof(where), "pivots: kind %u, n = %llu, %u x %u",
             f->kind, (unsigned long long)n, nrows, ncols);
    const ref::Mat S = sparse_mat(n, nrows, ncols);
    load(f, d, S);
    const uint32_t froms[] = { 0,     1,         2,  ncols / 2, ncols - 1,
                               ncols, ncols + 1, 63, 64,        ~0u };
    for (uint32_t i = 0; i < nrows; i++) {
        for (size_t k = 0; k < sizeof(froms) / sizeof(froms[0]); k++)
            CHECK(packmat_position_nonzero_in_row(vd, i, froms[k]) ==
                  ref::position_nonzero(S, i, froms[k]));
    }
}

static void test_cols(const packmat_field * f, uint32_t nrows, uint32_t ncols)
{
    if (ncols == 0)
        return;
    const uint64_t    n = f->n;
    const ref::Mat    A = random_mat(n, nrows, ncols);
    Buf               d(words(f, nrows, ncols));
    const packmat_mat vd = d.view(f, nrows, ncols);

    const vector<uint64_t> sc = scalars(n);
    for (int t = 0; t < 4; t++) {
        const uint32_t i = (uint32_t)(rnd() % ncols);
        const uint32_t j = t == 0   ? i
                           : t == 1 ? (i + 1) % ncols
                                    : (uint32_t)(rnd() % ncols);
        snprintf(where, sizeof(where),
                 "cols: kind %u, n = %llu, %u x %u, %u, %u", f->kind,
                 (unsigned long long)n, nrows, ncols, i, j);

        ref::Mat R = A;
        ref::swap_cols(R, i, j);
        load(f, d, A);
        packmat_swap_cols(vd, i, j);
        CHECK(holds(f, d, R));

        for (size_t k = 0; k < sc.size(); k++) {
            const uint64_t s = sc[k];
            R = A;
            for (uint32_t c = 0; c < nrows; c++)
                R.at(c, i) = ref::mul(n, s, A.at(c, i));
            load(f, d, A);
            packmat_mult_col(vd, i, s);
            CHECK(holds(f, d, R));

            R = A;
            for (uint32_t c = 0; c < nrows; c++)
                R.at(c, i) =
                    ref::add(n, A.at(c, i), ref::mul(n, s, A.at(c, j)));
            load(f, d, A);
            packmat_add_cols(vd, i, j, s);
            CHECK(holds(f, d, R));
        }
    }
}

/****************************************************************************
**
**  Copies and transposition
*/

static ref::Mat row_of(const ref::Mat & a, uint32_t i)
{
    ref::Mat r(1, a.ncols);
    for (uint32_t j = 0; j < a.ncols; j++)
        r.at(0, j) = a.at(i, j);
    return r;
}

static void
test_copies(const packmat_field * f, uint32_t nrows, uint32_t ncols)
{
    snprintf(where, sizeof(where), "copies: kind %u, n = %llu, %u x %u",
             f->kind, (unsigned long long)f->n, nrows, ncols);
    const uint64_t    n = f->n;
    const ref::Mat    A = random_mat(n, nrows, ncols);
    Buf               a(words(f, nrows, ncols)), d(words(f, nrows, ncols));
    const packmat_mat va = load(f, a, A);
    const packmat_mat vd = d.view(f, nrows, ncols);

    // rows to vectors and back
    const size_t vw = (size_t)packmat_vector_words(f, ncols);
    for (int t = 0; t < 3 && nrows > 0; t++) {
        const uint32_t i = t == 0   ? 0
                           : t == 1 ? nrows - 1
                                    : (uint32_t)(rnd() % nrows);
        Buf            v(vw);
        packmat_copy_row_to_vector(v.view(f, 1, ncols), va, i);
        CHECK(holds(f, v, row_of(A, i)));

        const ref::Mat V = random_mat(n, 1, ncols);
        ref::Mat       R = A;
        for (uint32_t j = 0; j < ncols; j++)
            R.at(i, j) = V.at(0, j);
        load(f, d, A);
        packmat_copy_vector_to_row(vd, i, load(f, v, V));
        CHECK(holds(f, d, R) && holds(f, v, V));
    }

    // row 0 of a matrix, seen as a vector, into another row
    if (nrows >= 2) {
        const uint32_t i = 1 + (uint32_t)(rnd() % (nrows - 1));
        ref::Mat       R = A;
        for (uint32_t j = 0; j < ncols; j++)
            R.at(i, j) = A.at(0, j);
        load(f, d, A);
        packmat_copy_vector_to_row(vd, i,
                                   packmat_vec_view(f, d.data(), ncols));
        CHECK(holds(f, d, R));
    }

    // sub-matrices: columns by every kind of index list, and lengths
    // around word boundaries
    const uint32_t lens[] = {
        0, 1, 2, 33, 64, 65, ncols / 2, ncols - 1, ncols
    };
    for (int kind = 0; kind < 3; kind++) {
        for (size_t l = 0; l < sizeof(lens) / sizeof(lens[0]); l++) {
            if (!can_choose(ncols, lens[l], kind))
                continue;
            const Indices  cols = choose(ncols, lens[l], kind);
            const int      rkind = (int)(rnd() % 3);
            const uint32_t rlen = rkind == 2
                                      ? (uint32_t)(rnd() % 5)
                                      : (uint32_t)(rnd() % (nrows + 1));
            if (!can_choose(nrows, rlen, rkind))
                continue;
            const Indices  rows = choose(nrows, rlen, rkind);
            const uint32_t er = rlen, ec = lens[l];

            Buf e(words(f, er, ec));
            packmat_extract_submatrix(e.view(f, er, ec), va, rows.ix(),
                                      cols.ix());
            CHECK(holds(f, e, ref::submatrix(A, rows.v, cols.v)));

            // into a matrix of other dimensions, maybe another layout
            const uint32_t dr = nrows + (uint32_t)(rnd() % 3);
            const uint32_t dc = ncols + (rnd() % 2 ? 0 : 37);
            const int      dkind = (int)(rnd() % 3);
            if (!can_choose(dr, er, rkind) || !can_choose(dc, ec, dkind))
                continue;
            const Indices  drows = choose(dr, er, rkind);
            const Indices  dcols = choose(dc, ec, dkind);
            const ref::Mat D = random_mat(n, dr, dc);
            ref::Mat       R = D;
            for (uint32_t i = 0; i < er; i++)
                for (uint32_t j = 0; j < ec; j++)
                    R.at(drows.v[i], dcols.v[j]) = A.at(rows.v[i], cols.v[j]);
            Buf g(words(f, dr, dc));
            packmat_copy_submatrix(load(f, g, D), va, drows.ix(), rows.ix(),
                                   dcols.ix(), cols.ix());
            CHECK(holds(f, g, R));
        }
    }

    // within one matrix: rows or columns split into a part read and a
    // part written, any indices in the other dimension
    for (int t = 0; t < 8; t++) {
        const bool     by_rows = t % 2 == 0;
        const uint32_t total = by_rows ? nrows : ncols;
        const uint32_t other = by_rows ? ncols : nrows;
        if (total < 2)
            continue;
        const Split    sp(total);
        const uint32_t len =
            (uint32_t)(rnd() % ((sp.sn < sp.tn ? sp.sn : sp.tn) + 1));
        const Indices  src = choose_in(sp.s0, sp.sn, len, (int)(rnd() % 3));
        const Indices  dst = choose_in(sp.t0, sp.tn, len, (int)(rnd() % 3));
        const int      k1 = (int)(rnd() % 3), k2 = (int)(rnd() % 3);
        const uint32_t olen = (uint32_t)(rnd() % (other + 1));
        if (!can_choose(other, olen, k1) || !can_choose(other, olen, k2))
            continue;
        const Indices   osrc = choose(other, olen, k1);
        const Indices   odst = choose(other, olen, k2);
        const Indices & srows = by_rows ? src : osrc;
        const Indices & scols = by_rows ? osrc : src;
        const Indices & drows = by_rows ? dst : odst;
        const Indices & dcols = by_rows ? odst : dst;
        ref::Mat        R = A;
        for (uint32_t i = 0; i < srows.v.size(); i++)
            for (uint32_t j = 0; j < scols.v.size(); j++)
                R.at(drows.v[i], dcols.v[j]) = A.at(srows.v[i], scols.v[j]);
        load(f, d, A);
        packmat_copy_submatrix(vd, vd, drows.ix(), srows.ix(), dcols.ix(),
                               scols.ix());
        CHECK(holds(f, d, R));
    }

    Buf t(words(f, ncols, nrows));
    packmat_transpose(t.view(f, ncols, nrows), va);
    CHECK(holds(f, t, ref::transpose(A)));
    CHECK(holds(f, a, A));
}

/****************************************************************************
**
**  Vectors
*/

static void test_vectors(const packmat_field * f, uint32_t len)
{
    snprintf(where, sizeof(where), "vectors: kind %u, n = %llu, length %u",
             f->kind, (unsigned long long)f->n, len);
    const uint64_t    n = f->n;
    const ref::Mat    U = random_mat(n, 1, len), V = random_mat(n, 1, len);
    const size_t      vw = (size_t)packmat_vector_words(f, len);
    Buf               u(vw), v(vw), d(vw);
    const packmat_mat vu = load(f, u, U), vv = load(f, v, V);
    const packmat_mat vd = d.view(f, 1, len);

    // ranges [from, to), including empty ones and from > len
    const uint32_t edges[] = { 0,  1,  2,       31,      32,  33,     63,
                               64, 65, len / 2, len - 1, len, len + 1 };
    const size_t   ne = sizeof(edges) / sizeof(edges[0]);
    const vector<uint64_t> sc = scalars(n);
    for (size_t x = 0; x < ne; x++) {
        const uint32_t from = edges[x];
        if (from > len + 1)
            continue;
        for (size_t y = 0; y < ne; y++) {
            const uint32_t to = edges[y];
            if (to > len)
                continue;
            for (size_t k = 0; k < sc.size(); k++) {
                const uint64_t s = sc[k];
                ref::Mat       R = U, Q = U, P = U;
                for (uint32_t i = from; i < to; i++) {
                    R.at(0, i) =
                        ref::add(n, U.at(0, i), ref::mul(n, s, V.at(0, i)));
                    Q.at(0, i) =
                        ref::add(n, U.at(0, i), ref::mul(n, s, U.at(0, i)));
                    P.at(0, i) = ref::mul(n, s, U.at(0, i));
                }
                load(f, d, U);
                packmat_vec_addmul(vd, vv, s, from, to);
                CHECK(holds(f, d, R));
                load(f, d, U);
                packmat_vec_addmul(vd, vd, s, from, to);
                CHECK(holds(f, d, Q));
                load(f, d, U);
                packmat_vec_scale(vd, s, from, to);
                CHECK(holds(f, d, P));
            }
        }
    }

    // scalar products; all entries n - 1 give len mod n with 2^128-sized
    // products, so the carries of the accumulator take part
    uint64_t dot = 0, sq = 0;
    for (uint32_t i = 0; i < len; i++) {
        dot = ref::add(n, dot, ref::mul(n, U.at(0, i), V.at(0, i)));
        sq = ref::add(n, sq, ref::mul(n, U.at(0, i), U.at(0, i)));
    }
    CHECK(packmat_vec_dot(vu, vv) == dot);
    CHECK(packmat_vec_dot(vu, vu) == sq);
    ref::Mat M(1, len);
    for (uint32_t i = 0; i < len; i++)
        M.at(0, i) = n - 1;
    Buf               m2(vw);
    const packmat_mat vm = load(f, m2, M);
    load(f, d, M);
    CHECK(packmat_vec_dot(vm, vd) == len % n);

    // positions, also beyond the length
    const ref::Mat S = sparse_mat(n, 1, len);
    const ref::Mat Ms[3] = { S, U, ref::Mat(1, len) };
    for (int t = 0; t < 3; t++) {
        const packmat_mat vs = load(f, d, Ms[t]);
        for (size_t x = 0; x < ne; x++)
            CHECK(packmat_vec_position_nonzero(vs, edges[x]) ==
                  ref::position_nonzero(Ms[t], 0, edges[x]));
        CHECK(packmat_vec_position_nonzero(vs, ~0u) == len);
        CHECK(packmat_vec_position_last_nonzero(vs) ==
              ref::position_last_nonzero(Ms[t], 0));
    }

    // normalize: zero, a random vector, and one led by a non-unit
    ref::Mat L = S;
    for (uint32_t i = 0; i < len / 2; i++)
        L.at(0, i) = 0;
    if (len > 0)
        L.at(0, len / 2) = sc.back();
    const ref::Mat Ns[4] = { ref::Mat(1, len), U, S, L };
    for (int t = 0; t < 4; t++) {
        const ref::Mat & X = Ns[t];
        const uint32_t   p = ref::position_nonzero(X, 0, 0);
        const int        st = packmat_vec_normalize(load(f, d, X));
        if (p == len) {
            CHECK(st == PACKMAT_ZERO && holds(f, d, X));
            continue;
        }
        if (ref::gcd(n, X.at(0, p)) != 1) {
            CHECK(st == PACKMAT_NOT_UNIT && holds(f, d, X));
            continue;
        }
        // d = X / X[p]: d[p] = 1, and d[i] * X[p] = X[i]
        CHECK(st == PACKMAT_OK);
        CHECK(packmat_check_invariants(vd) && d.guards_ok());
        CHECK(packmat_vec_get(vd, p) == 1);
        bool ok = true;
        for (uint32_t i = 0; i < len; i++)
            ok &=
                ref::mul(n, packmat_vec_get(vd, i), X.at(0, p)) == X.at(0, i);
        CHECK(ok);
    }

    // sub-vectors, into a vector of another length
    for (int kind = 0; kind < 3; kind++) {
        const uint32_t k = len ? (uint32_t)(rnd() % (len + 1)) : 0;
        const uint32_t dlen = len + (rnd() % 2 ? 0 : 37);
        const int      dkind = (int)(rnd() % 3);
        if (!can_choose(len, k, kind) || !can_choose(dlen, k, dkind))
            continue;
        const Indices  scols = choose(len, k, kind);
        const Indices  dcols = choose(dlen, k, dkind);
        const ref::Mat D = random_mat(n, 1, dlen);
        ref::Mat       R = D;
        for (uint32_t j = 0; j < k; j++)
            R.at(0, dcols.v[j]) = U.at(0, scols.v[j]);
        Buf g((size_t)packmat_vector_words(f, dlen));
        packmat_copy_subvector(load(f, g, D), vu, dcols.ix(), scols.ix());
        CHECK(holds(f, g, R));

        Buf e((size_t)packmat_vector_words(f, k));
        packmat_extract_submatrix(e.view(f, 1, k), vu, packmat_range(0, 1),
                                  scols.ix());
        vector<uint32_t> zero(1, 0);
        CHECK(holds(f, e, ref::submatrix(U, zero, scols.v)));
    }

    // within one vector, between disjoint parts
    for (int t = 0; t < 3 && len >= 2; t++) {
        const Split    sp(len);
        const uint32_t k =
            (uint32_t)(rnd() % ((sp.sn < sp.tn ? sp.sn : sp.tn) + 1));
        const Indices scols = choose_in(sp.s0, sp.sn, k, (int)(rnd() % 3));
        const Indices dcols = choose_in(sp.t0, sp.tn, k, (int)(rnd() % 3));
        ref::Mat      R = U;
        for (uint32_t j = 0; j < k; j++)
            R.at(0, dcols.v[j]) = U.at(0, scols.v[j]);
        load(f, d, U);
        packmat_copy_subvector(vd, vd, dcols.ix(), scols.ix());
        CHECK(holds(f, d, R));
    }
}

/****************************************************************************
**
**  Products
*/

// Counts calls; asks to stop from call number `stop` on (0: never)
struct Poller {
    unsigned calls, stop;
};

static int count_poll(void * data)
{
    Poller * p = static_cast<Poller *>(data);
    p->calls++;
    return p->stop && p->calls >= p->stop;
}

static ref::Mat column(const ref::Mat & v)
{
    return ref::transpose(v);
}

static void
test_product(const packmat_field * f, uint32_t m, uint32_t k, uint32_t nc)
{
    snprintf(where, sizeof(where), "product: kind %u, n = %llu, %u x %u x %u",
             f->kind, (unsigned long long)f->n, m, k, nc);
    const uint64_t    n = f->n;
    const ref::Mat    A = random_mat(n, m, k), B = random_mat(n, k, nc);
    Buf               a(words(f, m, k)), b(words(f, k, nc));
    const packmat_mat va = load(f, a, A), vb = load(f, b, B);

    const ref::Mat AB = ref::product(n, A, B);
    Buf            d(words(f, m, nc));
    scramble(d);
    CHECK(mul_checked(d.view(f, m, nc), va, vb, 0, 0) == PACKMAT_OK);
    CHECK(holds(f, d, AB));
    Poller p = { 0, 0 };
    Buf    e(words(f, m, nc));
    scramble(e);
    CHECK(mul_checked(e.view(f, m, nc), va, vb, count_poll, &p) ==
          PACKMAT_OK);
    CHECK(holds(f, e, AB));
    if (m == k && k == nc) {
        Buf s(words(f, m, m));
        CHECK(mul_checked(s.view(f, m, m), va, va, 0, 0) == PACKMAT_OK);
        CHECK(holds(f, s, ref::product(n, A, A)));
    }
    CHECK(holds(f, a, A) && holds(f, b, B));

    // v*B for v of length k, and A*w for w of length k
    const ref::Mat    V = random_mat(n, 1, k);
    Buf               v((size_t)packmat_vector_words(f, k));
    const packmat_mat vv = load(f, v, V);
    Buf               x((size_t)packmat_vector_words(f, nc));
    CHECK(vec_mul_mat_checked(x.view(f, 1, nc), vv, vb, 0, 0) == PACKMAT_OK);
    CHECK(holds(f, x, ref::product(n, V, B)));
    Buf y((size_t)packmat_vector_words(f, m));
    CHECK(packmat_mat_mul_vec(y.view(f, 1, m), va, vv, 0, 0) == PACKMAT_OK);
    CHECK(holds(f, y, ref::transpose(ref::product(n, A, column(V)))));
}

static void test_kronecker(const packmat_field * f,
                           uint32_t              ar,
                           uint32_t              ac,
                           uint32_t              br,
                           uint32_t              bc)
{
    snprintf(where, sizeof(where),
             "kronecker: kind %u, n = %llu, %u x %u by %u x %u", f->kind,
             (unsigned long long)f->n, ar, ac, br, bc);
    const uint64_t    n = f->n;
    const ref::Mat    A = random_mat(n, ar, ac), B = random_mat(n, br, bc);
    Buf               a(words(f, ar, ac)), b(words(f, br, bc));
    const packmat_mat va = load(f, a, A), vb = load(f, b, B);
    Buf               d(words(f, ar * br, ac * bc));
    CHECK(packmat_kronecker(d.view(f, ar * br, ac * bc), va, vb, 0, 0) ==
          PACKMAT_OK);
    CHECK(holds(f, d, ref::kronecker(n, A, B)));
    if (ar == br && ac == bc) {
        Buf s(words(f, ar * ar, ac * ac));
        CHECK(packmat_kronecker(s.view(f, ar * ar, ac * ac), va, va, 0, 0) ==
              PACKMAT_OK);
        CHECK(holds(f, s, ref::kronecker(n, A, A)));
    }
}

/****************************************************************************
**
**  Interruption: each product big enough for several polls. Never
**  stopping gives the right result; stopping at any poll leaves a valid
**  object.
*/

enum { MUL, VEC_MUL_MAT, MAT_MUL_VEC, KRONECKER };

// want_polls: the exact number of polls, if it does not depend on the
// entries; 0 if it does
// Entries in [1, n), no zero; with `odd_zero`, the odd rows zero
static ref::Mat
nonzero_mat(uint64_t n, uint32_t nrows, uint32_t ncols, bool odd_zero = false)
{
    ref::Mat m(nrows, ncols);
    for (size_t k = 0; k < m.e.size(); k++)
        m.e[k] = odd_zero && k / ncols % 2 ? 0 : 1 + rnd() % (n - 1);
    return m;
}

// With `nonzero`, the factors have no zero entry; with `odd_zero` also, but
// the odd rows of the first are zero; with `zero_a` the first is zero
static void test_interrupt(const packmat_field * f,
                           int                   op,
                           uint32_t              ar,
                           uint32_t              ac,
                           uint32_t              br,
                           uint32_t              bc,
                           unsigned              want_polls = 0,
                           bool                  nonzero = false,
                           bool                  odd_zero = false,
                           bool                  zero_a = false)
{
    snprintf(where, sizeof(where),
             "interrupt: kind %u, n = %llu, op %d, %u x %u, %u x %u", f->kind,
             (unsigned long long)f->n, op, ar, ac, br, bc);
    const uint64_t n = f->n;
    const ref::Mat A = zero_a    ? ref::Mat(ar, ac)
                       : nonzero ? nonzero_mat(n, ar, ac, odd_zero)
                                 : random_mat(n, ar, ac),
                   B = nonzero ? nonzero_mat(n, br, bc)
                               : random_mat(n, br, bc);
    Buf               a(words(f, ar, ac)), b(words(f, br, bc));
    const packmat_mat va = load(f, a, A), vb = load(f, b, B);

    ref::Mat want(0, 0);
    switch (op) {
    case MUL:
    case VEC_MUL_MAT:
        want = ref::product(n, A, B);
        break;
    case MAT_MUL_VEC:
        want = ref::transpose(ref::product(n, A, column(B)));
        break;
    default:
        want = ref::kronecker(n, A, B);
    }
    const uint32_t dr = want.nrows, dc = want.ncols;

    unsigned polls = 0;
    for (unsigned stop = 0; stop == 0 || stop <= polls; stop++) {
        Buf               d(words(f, dr, dc));
        const packmat_mat vd = d.view(f, dr, dc);
        Poller            p = { 0, stop };
        int               st;
        switch (op) {
        case MUL:
            st = mul_checked(vd, va, vb, count_poll, &p);
            break;
        case VEC_MUL_MAT:
            st = vec_mul_mat_checked(vd, va, vb, count_poll, &p);
            break;
        case MAT_MUL_VEC:
            st = packmat_mat_mul_vec(vd, va, vb, count_poll, &p);
            break;
        default:
            st = packmat_kronecker(vd, va, vb, count_poll, &p);
        }
        if (stop == 0) {
            polls = p.calls;
            // two polls at least, unless one is wanted
            CHECK(st == PACKMAT_OK && polls >= (want_polls == 1 ? 1u : 2u));
            CHECK(want_polls == 0 || polls == want_polls);
            CHECK(holds(f, d, want));
        }
        else {
            CHECK(st == PACKMAT_INTERRUPTED && p.calls == stop);
            CHECK(packmat_check_invariants(vd) && d.guards_ok());
        }
    }
}

// Polls of a blocked product of M8 or M16 matrices in lanes, m x k times k
// x n with rows of b and d at words: the words of d, then over columns by
// memory order, kc * ncp / cpw + 1 per panel (ncp: nc rounded up to NR),
// R * NR / cpw * (kc + 1) per R x NR entries of d, R = MR or 1
static unsigned
lane_mul_polls(const packmat_field * f, uint32_t m, uint32_t k, uint32_t n)
{
    const packmat::LaneShape sh = f->kind == PACKMAT_M8
                                      ? packmat::lane_shape<uint8_t>(*f)
                                      : packmat::lane_shape<uint16_t>(*f);
    const uint32_t           cpw = f->cpw, cols = (n + cpw - 1) / cpw * cpw;
    uint64_t                 work = 0;
    unsigned                 polls = 0;
    struct {
        uint64_t * work;
        unsigned * polls;
        void       operator()(uint64_t w) const
        {
            *work += w;
            if (*work >= (1ull << 16)) {
                *work = 0;
                ++*polls;
            }
        }
    } tick = { &work, &polls };
    tick(packmat_matrix_words(f, m, n));
    for (uint32_t j = 0; j < cols; j += sh.nc) {
        const uint32_t nc = cols - j < sh.nc ? cols - j : sh.nc;
        const uint32_t ncp = (nc + sh.nr - 1) / sh.nr * sh.nr;
        for (uint32_t pc = 0, kc = 0; pc < k; pc += kc) {
            kc = k - pc < sh.kc ? k - pc : sh.kc;
            tick((uint64_t)kc * ncp / cpw + 1);
            for (uint32_t i = 0; i < m;) {
                const uint32_t r = m - i >= sh.mr ? sh.mr : 1;
                for (uint32_t jr = 0; jr < nc; jr += sh.nr)
                    tick((uint64_t)r * (sh.nr / cpw) * (kc + 1));
                i += r;
            }
        }
    }
    return polls;
}

/****************************************************************************
**
**  Poll counts of PK products, from the ticks of pk.cc and lanes.cc, for
**  factors without zero entries (so that every entry of v, and every digit
**  of a row of a, adds), or with `odd_zero`, whose odd rows of a are zero
*/

struct PollModel {
    uint64_t work;
    unsigned polls;
    void     tick(uint64_t w)
    {
        work += w;
        if (work >= (1ull << 16)) {
            work = 0;
            polls++;
        }
    }
};

static uint64_t pk_cells_words(uint32_t cells)
{
    return cells / 16 + (cells % 16 != 0);
}

// The words of an m x n PK matrix
static uint64_t pk_mat_words(uint32_t m, uint32_t n)
{
    return n > 0 && n <= 8 ? (m + 16 / n - 1) / (16 / n)
                           : (uint64_t)m * pk_cells_words(n);
}

// v * M by vec_mul, v of k entries whose first `entries` are nonzero, M
// of n columns, into q: the scan of v, then a row for each of at most 4
// entries, else the sums; the lanes tick every row of M
static void
pk_vec_mul_ticks(PollModel & q, uint32_t k, uint32_t n, uint32_t entries)
{
    q.tick(pk_cells_words(k));
    if (entries <= 4) {
        for (uint32_t t = 0; t < entries; t++)
            q.tick(n <= 8 ? 1 : pk_cells_words(n));
        return;
    }
    if (n <= 8) {
        for (uint32_t t = 0; t < entries; t++)
            q.tick(1);
        q.tick(1);
        return;
    }
    const uint64_t s = pk_cells_words(n);
    if (s == 2 || s == 3) {
        for (uint32_t t = 0; t < k; t++)
            q.tick(s);
        return;
    }
    for (uint64_t w0 = 0; w0 < s; w0 += 128) {
        const uint64_t cw = s - w0 < 128 ? s - w0 : 128;
        for (uint32_t t = 0; t < entries; t++)
            q.tick(cw);
        q.tick(cw);
    }
}

// M * v, M m x k
static unsigned pk_mat_mul_vec_polls(uint32_t m, uint32_t k)
{
    PollModel q = { 0, 0 };
    q.tick(pk_mat_words(1, m));
    if (k == 0)
        return q.polls;
    if (k <= 8) {
        for (uint32_t i = 0; i < m; i++)
            q.tick(2);
        return q.polls;
    }
    const uint64_t s = pk_cells_words(k);
    for (uint64_t k0 = 0; k0 < s; k0 += 64)
        for (uint32_t i = 0; i < m; i++)
            q.tick(1 + (s - k0 < 64 ? s - k0 : 64));
    return q.polls;
}

// m x k times k x n: rows (fewer than 4 rows of a or columns of b), panels
// or greasing, as pk_mul_route takes them
static unsigned pk_mul_polls(const packmat_field * f,
                             uint32_t              m,
                             uint32_t              k,
                             uint32_t              n,
                             bool                  odd_zero = false)
{
    PollModel q = { 0, 0 };
    q.tick(pk_mat_words(m, n));
    const uint64_t p = f->n, mkn = (uint64_t)m * k * n;
    if (m < 4 || n < 4) {
        for (uint32_t i = 0; i < m; i++)
            pk_vec_mul_ticks(q, k, n, odd_zero && i % 2 ? 0 : k);
        return q.polls;
    }
    if (k > 8 && n > 8 && mkn >= (p == 5 ? 64000000ull : 27000000ull)) {
        // tables of l rows of b, g a pass, slices of the words of b's rows
        const unsigned l = p == 5 ? 3 : 2;
        const uint64_t e = p == 5 ? 125 : 49;
        const uint32_t groups = (k + l - 1) / l;
        uint64_t       g = p == 7 && m >= 800 ? 3 : 2;
        while (g > 1 && (g > groups || 2 * g * e > 32768))
            g--;
        const uint64_t width = pk_cells_words(n);
        uint64_t       slice = 32768 / (g * e);
        slice = slice < width ? slice : width;
        for (uint64_t o = 0; o < width; o += slice) {
            const uint64_t w = width - o < slice ? width - o : slice;
            for (uint32_t g0 = 0; g0 < groups; g0 += (uint32_t)g) {
                const uint64_t cnt = groups - g0 < g ? groups - g0 : g;
                q.tick(cnt * e * w);
                for (uint32_t i = 0; i < m; i++)
                    q.tick(odd_zero && i % 2 ? 1 : cnt * w);
            }
        }
        return q.polls;
    }
    // M8's panels over b's columns padded to PK words; panels tick in PK
    // words, R x NR blocks in M8 words
    Field                    M8(PACKMAT_M8, p, 0);
    const packmat::LaneShape sh = packmat::lane_shape<uint8_t>(*M8.f);
    const uint64_t           cols = pk_cells_words(n) * 16;
    for (uint64_t j = 0; j < cols; j += sh.nc) {
        const uint64_t nc = cols - j < sh.nc ? cols - j : sh.nc;
        const uint64_t ncp = (nc + sh.nr - 1) / sh.nr * sh.nr;
        for (uint32_t pc = 0, kc = 0; pc < k; pc += kc) {
            kc = k - pc < sh.kc ? k - pc : sh.kc;
            q.tick((uint64_t)kc * ncp / 16 + 1);
            for (uint32_t i = 0; i < m;) {
                const uint32_t r = m - i >= sh.mr ? sh.mr : 1;
                for (uint64_t jr = 0; jr < nc; jr += sh.nr)
                    q.tick((uint64_t)r * (sh.nr / 8) * (kc + 1));
                i += r;
            }
        }
    }
    return q.polls;
}

// The polls of PK products by every route, against pk_mul_polls and
// pk_mat_mul_vec_polls, with a stop at every poll
static void test_pk_polls()
{
    for (uint64_t p = 5; p <= 7; p += 2) {
        Field                 F(PACKMAT_PK, p, 0);
        const packmat_field * f = F.f;
        // rows: v * M with rows that share words, of 1, 2, 3, 4 and more
        // words; two rows of a
        const uint32_t vm[][2] = { { 200000, 5 },  { 200000, 16 },
                                   { 100000, 20 }, { 100000, 40 },
                                   { 40000, 64 },  { 3000, 2001 },
                                   { 1000, 5000 } };
        for (const uint32_t * x : vm) {
            CHECK(pk_mul_polls(f, 1, x[0], x[1]) >= 2);
            test_interrupt(f, VEC_MUL_MAT, 1, x[0], x[0], x[1],
                           pk_mul_polls(f, 1, x[0], x[1]), true);
        }
        test_interrupt(f, MUL, 2, 50000, 50000, 37,
                       pk_mul_polls(f, 2, 50000, 37), true);
        test_interrupt(f, MUL, 30000, 40, 40, 3,
                       pk_mul_polls(f, 30000, 40, 3), true);
        // zero rows of a: the lanes tick every row of b, the others d only
        test_interrupt(f, MUL, 30000, 40, 40, 3,
                       pk_mul_polls(f, 30000, 40, 3, true), true, true);
        test_interrupt(f, MUL, 3, 50000, 50000, 37,
                       pk_mul_polls(f, 3, 50000, 37, true), true, true);
        test_interrupt(f, MUL, 3, 3000, 3000, 2001,
                       pk_mul_polls(f, 3, 3000, 2001, true), true, true);
        // d's word in v * M on rows that share words, half the work at k =
        // 1, and zeroing d, all of it at k = 0 (one tick, one poll)
        test_interrupt(f, MUL, 100000, 1, 1, 3, pk_mul_polls(f, 100000, 1, 3),
                       true);
        test_interrupt(f, MUL, 2000, 0, 0, 2000,
                       pk_mul_polls(f, 2000, 0, 2000), true);
        // panels, also with rows of d that share words, and greasing
        test_interrupt(f, MUL, 200, 200, 200, 200,
                       pk_mul_polls(f, 200, 200, 200), true);
        test_interrupt(f, MUL, 3000, 40, 40, 6, pk_mul_polls(f, 3000, 40, 6),
                       true);
        test_interrupt(f, MUL, 400, 400, 400, 400,
                       pk_mul_polls(f, 400, 400, 400), true);
        test_interrupt(f, MUL, 900, 300, 300, 300,
                       pk_mul_polls(f, 900, 300, 300), true);
        // panels at 4 rows of a, where packing b is a large share of the
        // work; greasing with zero rows of a, rows of d of one word
        test_interrupt(f, MUL, 4, 2000, 2000, 2000,
                       pk_mul_polls(f, 4, 2000, 2000), true);
        test_interrupt(f, MUL, 20000, 300, 300, 16,
                       pk_mul_polls(f, 20000, 300, 16, true), true, true);
        // M * v, rows that share words and not
        test_interrupt(f, MAT_MUL_VEC, 10000, 200, 1, 200,
                       pk_mat_mul_vec_polls(10000, 200), true);
        test_interrupt(f, MAT_MUL_VEC, 200000, 5, 1, 5,
                       pk_mat_mul_vec_polls(200000, 5), true);
        test_interrupt(f, MAT_MUL_VEC, 1, 1 << 22, 1, 1 << 22,
                       pk_mat_mul_vec_polls(1, 1 << 22), true);
    }
}

static uint64_t gf3_cell_units(uint32_t cells)
{
    return cells / 64 + (cells % 64 != 0);
}

// The words of an m x n GF3 matrix
static uint64_t gf3_mat_words(uint32_t m, uint32_t n)
{
    return n > 0 && n <= 32 ? 2 * (((uint64_t)m + 64 / n - 1) / (64 / n))
                            : 2 * (uint64_t)m * gf3_cell_units(n);
}

// v * M by vec_mul, v of k entries whose first `entries` are nonzero, M of
// n columns, into q; rows that share units tick each unit of v, a zero v
// on wide rows its scan
static void
gf3_vec_mul_ticks(PollModel & q, uint32_t k, uint32_t n, uint32_t entries)
{
    const uint64_t scan = 2 * gf3_cell_units(k);
    if (n <= 32) {
        for (uint32_t t0 = 0; t0 < entries; t0 += 64)
            q.tick(2 * (entries - t0 < 64 ? entries - t0 : 64));
        q.tick(2 + scan);
        return;
    }
    const uint64_t s = gf3_cell_units(n);
    if (s <= 4) {
        for (uint32_t t = 0; t < entries; t++)
            q.tick(2 * s);
        q.tick(2 * s + scan);
        return;
    }
    if (entries == 0) {
        q.tick(scan);
        return;
    }
    for (uint64_t w0 = 0; w0 < s; w0 += 64) {
        const uint64_t cw = s - w0 < 64 ? s - w0 : 64;
        for (uint32_t t = 0; t < entries; t++)
            q.tick(2 * cw);
        q.tick(2 * cw + scan);
    }
}

// m x k times k x n by the route gf3_mul_route takes; `zero_a` as for
// test_interrupt
static unsigned gf3_mul_polls(uint32_t m,
                              uint32_t k,
                              uint32_t n,
                              bool     odd_zero = false,
                              bool     zero_a = false)
{
    PollModel q = { 0, 0 };
    q.tick(gf3_mat_words(m, n));
    if (m == 0 || k == 0 || n == 0)
        return q.polls;
    if (m > 1 && k <= 32 && n <= 32) {
        // tiny: g rows of a a unit of lanes, a step for each column of a
        const uint32_t w = k > n ? k : n, g = 64 / w;
        for (uint32_t i0 = 0; i0 < m; i0 += g) {
            const uint32_t rows = m - i0 < g ? m - i0 : g;
            q.tick(2 * (1 + k + (k == n ? 0 : rows)));
        }
        return q.polls;
    }
    if (k > 32 && n > 32 && m >= 24) {
        // greasing: tables of l rows of b, g a pass, slices of units
        const unsigned l = m >= 128 ? 4 : 3;
        const uint64_t e = l == 4 ? 81 : 27;
        const uint32_t groups = (k + l - 1) / l;
        uint64_t       g = 4;
        while (g > 1 && (g > groups || 2 * g * e > 32768))
            g--;
        const uint64_t width = gf3_cell_units(n);
        uint64_t       slice = 32768 / (2 * g * e);
        slice = slice < width ? slice : width;
        for (uint64_t o = 0; o < width; o += slice) {
            const uint64_t w = width - o < slice ? width - o : slice;
            for (uint32_t g0 = 0; g0 < groups; g0 += (uint32_t)g) {
                const uint64_t cnt = groups - g0 < g ? groups - g0 : g;
                q.tick(cnt * e * 2 * w);
                for (uint32_t i = 0; i < m; i++)
                    q.tick(zero_a || (odd_zero && i % 2) ? 1 : 2 * cnt * w);
            }
        }
        return q.polls;
    }
    for (uint32_t i = 0; i < m; i++)
        gf3_vec_mul_ticks(q, k, n, zero_a || (odd_zero && i % 2) ? 0 : k);
    return q.polls;
}

// M * v, M m x k
static unsigned gf3_mat_mul_vec_polls(uint32_t m, uint32_t k)
{
    PollModel q = { 0, 0 };
    q.tick(gf3_mat_words(1, m));
    if (k == 0)
        return q.polls;
    for (uint32_t i = 0; i < m; i++)
        q.tick(1 + 2 * (k <= 32 ? 1 : gf3_cell_units(k)));
    return q.polls;
}

// The Kronecker product of a, ma x na, by b, mb x nb
static unsigned gf3_kron_polls(uint32_t ma,
                               uint32_t na,
                               uint32_t mb,
                               uint32_t nb,
                               bool     odd_zero = false,
                               bool     zero_a = false)
{
    PollModel q = { 0, 0 };
    q.tick(gf3_mat_words(ma * mb, na * nb));
    for (uint32_t i = 0; i < ma; i++) {
        if (!zero_a && !(odd_zero && i % 2))
            for (uint64_t t = 0; t < (uint64_t)na * mb; t++)
                q.tick(2 * (1 + nb / 64));
        q.tick(2 * (1 + na / 64));
    }
    return q.polls;
}

// The polls of GF3 products by every route, against the models above,
// with a stop at every poll
static void test_gf3_polls()
{
    Field                 F(PACKMAT_GF3, 3, 0);
    const packmat_field * f = F.f;
    // rows: v * M on rows that share units, of 1 to 4 units and more, over
    // chunks; two and four rows of a; d's unit on rows that share units
    const uint32_t vm[][2] = {
        { 200000, 5 },  { 200000, 32 }, { 100000, 33 },
        { 20000, 256 }, { 20000, 400 }, { 3000, 5000 }
    };
    for (const uint32_t * x : vm)
        test_interrupt(f, VEC_MUL_MAT, 1, x[0], x[0], x[1],
                       gf3_mul_polls(1, x[0], x[1]), true);
    test_interrupt(f, MUL, 2, 30000, 30000, 200, gf3_mul_polls(2, 30000, 200),
                   true);
    test_interrupt(f, MUL, 4, 2000, 2000, 2000, gf3_mul_polls(4, 2000, 2000),
                   true);
    test_interrupt(f, MUL, 30000, 40, 40, 3, gf3_mul_polls(30000, 40, 3),
                   true);
    test_interrupt(f, MUL, 100000, 1, 1, 40, gf3_mul_polls(100000, 1, 40),
                   true);
    // zero rows of a: the scan of v, all of the work if a is zero
    test_interrupt(f, MUL, 23, 3000, 3000, 200,
                   gf3_mul_polls(23, 3000, 200, true), true, true);
    test_interrupt(f, MUL, 3000, 20000, 20000, 1,
                   gf3_mul_polls(3000, 20000, 1, false, true), true, false,
                   true);
    test_interrupt(f, MUL, 30000, 20, 20, 200,
                   gf3_mul_polls(30000, 20, 200, false, true), true, false,
                   true);
    test_interrupt(f, MUL, 30000, 200, 200, 300,
                   gf3_mul_polls(30000, 200, 300, false, true), true, false,
                   true);
    // zero rows of a on rows of b of more than 4 units, by the rows route:
    // the scan of each row
    packmat::gf3_mul_route_override = 1;    // rows
    {
        PollModel q = { 0, 0 };
        q.tick(gf3_mat_words(10000, 300));
        for (uint32_t i = 0; i < 10000; i++)
            gf3_vec_mul_ticks(q, 300, 300, 0);
        test_interrupt(f, MUL, 10000, 300, 300, 300, q.polls, true, false,
                       true);
    }
    packmat::gf3_mul_route_override = 0;
    // zeroing d, all of the work at k = 0 (one tick, one poll)
    test_interrupt(f, MUL, 2000, 0, 0, 2000, gf3_mul_polls(2000, 0, 2000),
                   true);
    // tiny, with lanes of either factor's width and of one column of a
    test_interrupt(f, MUL, 100000, 20, 20, 20, gf3_mul_polls(100000, 20, 20),
                   true);
    test_interrupt(f, MUL, 100000, 7, 7, 30, gf3_mul_polls(100000, 7, 30),
                   true);
    test_interrupt(f, MUL, 100000, 30, 30, 7, gf3_mul_polls(100000, 30, 7),
                   true);
    test_interrupt(f, MUL, 100000, 1, 1, 3, gf3_mul_polls(100000, 1, 3),
                   true);
    // greasing: tables of 3 and 4 rows, one slice and several, zero rows
    test_interrupt(f, MUL, 24, 2000, 2000, 2000,
                   gf3_mul_polls(24, 2000, 2000), true);
    test_interrupt(f, MUL, 400, 400, 400, 400, gf3_mul_polls(400, 400, 400),
                   true);
    test_interrupt(f, MUL, 200, 300, 300, 4000, gf3_mul_polls(200, 300, 4000),
                   true);
    test_interrupt(f, MUL, 3000, 300, 300, 40,
                   gf3_mul_polls(3000, 300, 40, true), true, true);
    // M * v, rows that share units and not
    test_interrupt(f, MAT_MUL_VEC, 100000, 20, 1, 20,
                   gf3_mat_mul_vec_polls(100000, 20), true);
    test_interrupt(f, MAT_MUL_VEC, 30000, 200, 1, 200,
                   gf3_mat_mul_vec_polls(30000, 200), true);
    test_interrupt(f, MAT_MUL_VEC, 4, 1 << 20, 1, 1 << 20,
                   gf3_mat_mul_vec_polls(4, 1 << 20), true);
    // zeroing d, all of the work at k = 0
    test_interrupt(f, MAT_MUL_VEC, 4200000, 0, 1, 0,
                   gf3_mat_mul_vec_polls(4200000, 0), true);
    // Kronecker: block rows of one unit and more, zero rows of a
    test_interrupt(f, KRONECKER, 200, 100, 3, 200,
                   gf3_kron_polls(200, 100, 3, 200), true);
    test_interrupt(f, KRONECKER, 64, 64, 64, 3, gf3_kron_polls(64, 64, 64, 3),
                   true);
    test_interrupt(f, KRONECKER, 300, 300, 2, 70,
                   gf3_kron_polls(300, 300, 2, 70, true), true, true);
    // zero a: zeroing d and the scan of a, half each
    test_interrupt(f, KRONECKER, 1000, 6400, 1, 1,
                   gf3_kron_polls(1000, 6400, 1, 1, false, true), true, false,
                   true);
}

// The polls of blocked M8 and M16 products at this build's panel and tile
// edges, against lane_mul_polls
static void test_lane_polls()
{
    const KindModulus plans[] = { { PACKMAT_M8, 7 },
                                  { PACKMAT_M8, 251 },
                                  { PACKMAT_M16, 4093 },
                                  { PACKMAT_M16, 65521 } };
    for (const KindModulus & q : plans) {
        Field                    F(q.kind, q.n, 0);
        const packmat_field *    f = F.f;
        const packmat::LaneShape sh = q.kind == PACKMAT_M8
                                          ? packmat::lane_shape<uint8_t>(*f)
                                          : packmat::lane_shape<uint16_t>(*f);
        const uint32_t           ms[] = { 4, 5, 7, 11 };
        const uint32_t ks[] = { sh.kc - 1, sh.kc, sh.kc + 1, 2 * sh.kc + 3 };
        const uint32_t ns[] = { sh.nr - 1, sh.nr + 1, sh.nc, sh.nc + 1,
                                2 * sh.nc + sh.nr + 3 };
        for (uint32_t m : ms)
            for (uint32_t k : ks)
                for (uint32_t nc : ns) {
                    if (!packmat::blocked(m, k, nc))
                        continue;
                    snprintf(where, sizeof(where),
                             "lane polls: kind %u, n = %llu, %u x %u x %u",
                             f->kind, (unsigned long long)f->n, m, k, nc);
                    const ref::Mat A = random_mat(q.n, m, k),
                                   B = random_mat(q.n, k, nc);
                    Buf a(words(f, m, k)), b(words(f, k, nc)),
                        d(words(f, m, nc));
                    Poller p = { 0, 0 };
                    CHECK(mul_checked(d.view(f, m, nc), load(f, a, A),
                                      load(f, b, B), count_poll,
                                      &p) == PACKMAT_OK);
                    CHECK(p.calls == lane_mul_polls(f, m, k, nc));
                }
    }
}

static void test_interrupts()
{
    Field G(PACKMAT_GF2, 2, 0), M(PACKMAT_M64, (1ull << 61) - 1, 0);
    // few rows of a: no tables
    CHECK(packmat_mul_scratch(G.f, 2, 3000, 3000) == 0);
    test_interrupt(G.f, MUL, 2, 3000, 3000, 3000);
    test_interrupt(G.f, VEC_MUL_MAT, 1, 5000, 5000, 5000);
    test_interrupt(G.f, MAT_MUL_VEC, 100000, 64, 1, 64);
    test_interrupt(G.f, KRONECKER, 64, 64, 100, 1);
    // both factors' rows share words, with lanes of either factor's width:
    // a fixed number of polls, which also shows that this kernel ran
    test_interrupt(G.f, MUL, 100000, 20, 20, 20, 10);
    test_interrupt(G.f, MUL, 40000, 30, 30, 7, 10);
    test_interrupt(G.f, MUL, 40000, 7, 7, 30, 3);
    test_interrupt(G.f, MUL, 80000, 17, 17, 3, 8);
    test_interrupt(M.f, MUL, 64, 64, 64, 64);

    // with and without Shoup, prime and composite
    const uint64_t moduli[] = { ~0ull - 58,       ~0ull, TWO63 + 29,
                                (1ull << 61) - 1, 65521, 6 };
    for (size_t k = 0; k < sizeof(moduli) / sizeof(moduli[0]); k++) {
        Field F(PACKMAT_M64, moduli[k], 0);
        test_interrupt(F.f, MUL, 40, 128, 128, 40);
        test_interrupt(F.f, VEC_MUL_MAT, 1, 2000, 2000, 100);
        test_interrupt(F.f, MAT_MUL_VEC, 1000, 200, 1, 200);
        test_interrupt(F.f, KRONECKER, 10, 10, 64, 32);
    }

    // M64 products, one modulus per kind of sum: blocked, MR x NR = 4 x 4,
    // 3 x 4, 3 x 2 with pair sums, 3 x 2; in place, 2 x 4 or 3 x 2, and one
    // row. Ticks: m*n for zeroing d; kc * ncp per panel, with ncp = nc
    // rounded up to NR, and kc/2 * ncp for its pair sums; MR*NR*(kc + 1) per
    // micro-kernel, NR*(kc + 1) for a single row, MR * kc/2 for the pair
    // sums of MR rows; in place, columns past the last NR take kc + 1 per
    // row.
    const uint64_t kinds[] = { 7, 2147483659ull, 2305843009213693967ull,
                               ~0ull - 58 };
    const unsigned pins[] = { 31, 30, 33, 30 };
    for (size_t k = 0; k < 4; k++) {
        Field F(PACKMAT_M64, kinds[k], 0);
        CHECK(packmat_mul_scratch(F.f, 7, 2000, 130) > 0);
        test_interrupt(F.f, MUL, 7, 2000, 2000, 130, pins[k]);
        test_interrupt(F.f, MUL, 2, 5000, 5000, 37, 5);
        test_interrupt(F.f, VEC_MUL_MAT, 1, 3000, 3000, 301, 13);
    }
    // narrow kinds; rows of b, d and the vectors share words. M32 takes
    // the M64 kernels and ticks, so the same counts. M8 and M16 take the
    // lanes of lanes.cc: blocked, as lane_mul_polls simulates them (4 and 8
    // polls with every build's shapes); three columns of b, the
    // words of d, then kc / cpw + 1 per row and column. v * M polls about
    // every 2^16 words of d times nonzero entries of v (test_lanes.cc pins
    // that), and so does each row of a 2-row a, here as observed.
    // M8 and M16 in each lane plan: 16, 32, 32, 64 bits
    const KindModulus narrow[] = {
        { PACKMAT_M8, 7 },     { PACKMAT_M8, 251 },
        { PACKMAT_M16, 4093 }, { PACKMAT_M16, 65521 },
        { PACKMAT_M32, 7 },    { PACKMAT_M32, 2147483659ull }
    };
    const unsigned m32pins[] = { 31, 30 };
    const unsigned rowpins[] = { 6, 6, 12, 12 };
    for (size_t k = 0; k < 6; k++) {
        Field F(narrow[k].kind, narrow[k].n, 0);
        if (k < 4)
            CHECK(lane_mul_polls(F.f, 7, 2000, 130) == (k < 2 ? 4u : 8u));
        test_interrupt(F.f, MUL, 7, 2000, 2000, 130,
                       k < 4 ? lane_mul_polls(F.f, 7, 2000, 130)
                             : m32pins[k - 4]);
        if (narrow[k].kind == PACKMAT_M32) {
            test_interrupt(F.f, MUL, 2, 5000, 5000, 37, 5);
            test_interrupt(F.f, VEC_MUL_MAT, 1, 3000, 3000, 301, 13);
            test_interrupt(F.f, MUL, 3000, 40, 40, 3);
        }
        else {
            const bool m8 = narrow[k].kind == PACKMAT_M8;
            test_interrupt(F.f, MUL, 2, 50000, 50000, 37, rowpins[k]);
            test_interrupt(F.f, VEC_MUL_MAT, 1, 3000, 3000, 2001);
            test_interrupt(F.f, MUL, 30000, 40, 40, 3, m8 ? 8 : 15);
        }
        test_interrupt(F.f, MUL, 2000, 3, 3, 300);
        test_interrupt(F.f, MAT_MUL_VEC, 1000, 200, 1, 200);
        // a poll every 2^16 cells of a row
        test_interrupt(F.f, MAT_MUL_VEC, 1, 1 << 18, 1, 1 << 18, 4);
        test_interrupt(F.f, KRONECKER, 64, 64, 64, 3);
    }

    // PK: products by rows, M8's panels (whose panels tick PK words) or
    // greasing, v * M and M * v on PK words; their poll counts are pinned
    // by test_pk_polls
    for (uint64_t p = 5; p <= 7; p += 2) {
        Field F(PACKMAT_PK, p, 0);
        test_interrupt(F.f, MUL, 200, 200, 200, 200);
        test_interrupt(F.f, VEC_MUL_MAT, 1, 3000, 3000, 2001);
        test_interrupt(F.f, MAT_MUL_VEC, 10000, 200, 1, 200);
        test_interrupt(F.f, KRONECKER, 64, 64, 64, 3);
    }
    test_pk_polls();

    // GF3: products by greasing (400^3), lanes (100000 x 20 x 20) and rows;
    // v * M by sums in chunks of 64 units; their poll counts are pinned by
    // test_gf3_polls
    {
        Field F(PACKMAT_GF3, 3, 0);
        test_interrupt(F.f, MUL, 400, 400, 400, 400);
        test_interrupt(F.f, MUL, 100000, 20, 20, 20);
        test_interrupt(F.f, VEC_MUL_MAT, 1, 3000, 3000, 5001);
        test_interrupt(F.f, MAT_MUL_VEC, 30000, 200, 1, 200);
        test_interrupt(F.f, MAT_MUL_VEC, 100000, 20, 1, 20);
        test_interrupt(F.f, KRONECKER, 64, 64, 64, 3);
    }
    test_gf3_polls();

    // ticks that the shapes above do not show: the pair sums of row blocks
    // (9 polls without them), and zeroing d (2 without it)
    Field P61(PACKMAT_M64, 2305843009213693967ull, 0), F7(PACKMAT_M64, 7, 0);
    test_interrupt(P61.f, MUL, 300, 512, 512, 4, 10);
    test_interrupt(F7.f, MUL, 5000, 1, 1, 16, 3);
}

/****************************************************************************
**
**  Long sums and huge dimensions
*/

// Sums of 2^16 + 3 products: with all entries n - 1 the products are near
// 2^128 and the sum is the length mod n
static void test_long_sums(const packmat_field * f)
{
    snprintf(where, sizeof(where), "long sums: n = %llu",
             (unsigned long long)f->n);
    const uint64_t    n = f->n;
    const uint32_t    k = (1u << 16) + 3;
    const ref::Mat    A = random_mat(n, 1, k), B = random_mat(n, 1, k);
    ref::Mat          M(1, k);
    const size_t      vw = (size_t)packmat_vector_words(f, k);
    Buf               a(vw), b(vw), m(vw);
    const packmat_mat va = load(f, a, A), vb = load(f, b, B);
    for (uint32_t i = 0; i < k; i++)
        M.at(0, i) = n - 1;
    const packmat_mat vm = load(f, m, M);
    uint64_t          dot = 0;
    for (uint32_t i = 0; i < k; i++)
        dot = ref::add(n, dot, ref::mul(n, A.at(0, i), B.at(0, i)));

    CHECK(packmat_vec_dot(vm, vm) == k % n);
    CHECK(packmat_vec_dot(va, vb) == dot);
    // a 1 x 1 matrix is a word, a unit of two for GF3
    uint64_t          x[2] = { n, n };
    const packmat_mat vx = packmat_vec_view(f, x, 1);
    CHECK(mul_checked(packmat_mat_view(f, x, 1, 1), vm,
                      packmat_mat_view(f, m.data(), k, 1), 0,
                      0) == PACKMAT_OK &&
          packmat_vec_get(vx, 0) == k % n && packmat_check_invariants(vx));
    CHECK(packmat_mat_mul_vec(vx, va, vb, 0, 0) == PACKMAT_OK &&
          packmat_vec_get(vx, 0) == dot && packmat_check_invariants(vx));
}

// A vector of 2^26 + 5 residues, 512 MiB, has bit positions beyond 2^32.
// Skipped if the memory is not available.
static void test_huge_vector()
{
    snprintf(where, sizeof(where), "huge vector");
    Field          M(PACKMAT_M64, (1ull << 61) - 1, 0);
    const uint32_t L = (1u << 26) + 5;
    uint64_t *     w = new (std::nothrow) uint64_t[L];
    if (!w) {
        printf("packmat: no memory for the huge vector, skipped\n");
        return;
    }
    const packmat_mat v = packmat_vec_view(M.f, w, L);
    packmat_zero(v);
    packmat_vec_set(v, L - 1, 3);
    packmat_vec_set(v, L - 4, 7);
    CHECK(packmat_vec_position_nonzero(v, 7) == L - 4);
    CHECK(packmat_vec_position_nonzero(v, L - 3) == L - 1);
    CHECK(packmat_vec_position_last_nonzero(v) == L);
    CHECK(packmat_weight(v) == 2);

    packmat_vec_addmul(v, v, 5, L - 2, L);    // v[L - 1] = 3 + 5 * 3
    packmat_copy_subvector(v, v, packmat_range(L - 3, 1),
                           packmat_range(L - 1, 1));
    uint64_t e[8];
    packmat_extract_submatrix(packmat_vec_view(M.f, e, 8), v,
                              packmat_range(0, 1), packmat_range(L - 8, 8));
    CHECK(e[3] == 0 && e[4] == 7 && e[5] == 18 && e[6] == 0 && e[7] == 18);

    CHECK(packmat_vec_normalize(v) == PACKMAT_OK);    // divides by 7
    CHECK(packmat_vec_get(v, L - 4) == 1);
    CHECK(packmat_mod_mul(M.f, packmat_vec_get(v, L - 1), 7) == 18);
    packmat_vec_scale(v, 0, L - 3, L);
    CHECK(packmat_vec_position_last_nonzero(v) == L - 3);
    CHECK(packmat_check_invariants(v));
    delete[] w;
}

// Products that move many words but compute little still poll about every
// 2^16 word operations (packmat.h): zeroing the destination and scanning
// a zero factor count too.
static const uint64_t POLL_WORDS = 1 << 16;

static void test_poll_spacing()
{
    snprintf(where, sizeof(where), "poll spacing");
    Field G(PACKMAT_GF2, 2, 0), M(PACKMAT_M64, (1ull << 61) - 1, 0);
    const packmat_field * fs[2] = { G.f, M.f };
    const uint32_t        ns[2] = { 4096, 600 };

    // identity (x) [1] and zero (x) [1] are copies of the left factor
    for (int t = 0; t < 4; t++) {
        const packmat_field * f = fs[t / 2];
        const uint32_t        N = ns[t / 2];
        const size_t          w = words(f, N, N);
        vector<uint64_t>      a(w), d(w, ~0ull);
        uint64_t              one = 1;
        const packmat_mat     va = packmat_mat_view(f, &a[0], N, N);
        if (t % 2)
            packmat_identity(va);
        Poller p = { 0, 0 };
        CHECK(packmat_kronecker(packmat_mat_view(f, &d[0], N, N), va,
                                packmat_mat_view(f, &one, 1, 1), count_poll,
                                &p) == PACKMAT_OK);
        CHECK(d == a);
        CHECK(p.calls >= w / POLL_WORDS);
    }

    // a zero 16 x 2^19 matrix over GF(2) times a 2^19 x 64 one
    const uint32_t   m = 16, k = 1 << 19, nc = 64;
    vector<uint64_t> a(words(G.f, m, k)), b(words(G.f, k, nc));
    vector<uint64_t> d(words(G.f, m, nc), ~0ull);
    Poller           p = { 0, 0 };
    CHECK(mul_checked(packmat_mat_view(G.f, &d[0], m, nc),
                      packmat_mat_view(G.f, &a[0], m, k),
                      packmat_mat_view(G.f, &b[0], k, nc), count_poll,
                      &p) == PACKMAT_OK);
    CHECK(d == vector<uint64_t>(d.size(), 0));
    CHECK(p.calls >= a.size() / POLL_WORDS);

    // a zero 2^22 x 1 matrix over GF(2) times [1]: 64 rows per word
    const uint32_t   tall = 1 << 22;
    vector<uint64_t> z(words(G.f, tall, 1)), e(z.size(), ~0ull);
    uint64_t         one = 1;
    Poller           q = { 0, 0 };
    CHECK(mul_checked(packmat_mat_view(G.f, &e[0], tall, 1),
                      packmat_mat_view(G.f, &z[0], tall, 1),
                      packmat_mat_view(G.f, &one, 1, 1), count_poll,
                      &q) == PACKMAT_OK);
    CHECK(e == z);
    CHECK(q.calls >= z.size() / POLL_WORDS);
}

/****************************************************************************
**
**  GF2 transposition, and products of factors whose rows share words
*/

// 0..70 and 127..129: every number of rows per word, on both sides of
// each change, and rows of one to three words
static vector<uint32_t> gf2_dims()
{
    vector<uint32_t> d;
    for (uint32_t x = 0; x <= 70; x++)
        d.push_back(x);
    for (uint32_t x = 127; x <= 129; x++)
        d.push_back(x);
    return d;
}

static void test_gf2_transpose(uint32_t nrows, uint32_t ncols)
{
    snprintf(where, sizeof(where), "GF2 transpose: %u x %u", nrows, ncols);
    Field          G(PACKMAT_GF2, 2, 0);
    const ref::Mat A = random_mat(2, nrows, ncols);
    Buf            a(words(G.f, nrows, ncols)), t(words(G.f, ncols, nrows));
    const packmat_mat va = load(G.f, a, A);
    scramble(t);
    packmat_transpose(t.view(G.f, ncols, nrows), va);
    CHECK(holds(G.f, t, ref::transpose(A)));
    CHECK(holds(G.f, a, A));
}

static void test_gf2_transposes()
{
    const vector<uint32_t> dims = gf2_dims();
    for (size_t r = 0; r < dims.size(); r++)
        for (size_t c = 0; c < dims.size(); c++)
            test_gf2_transpose(dims[r], dims[c]);
    for (int t = 0; t < 12; t++) {
        const uint32_t x = (uint32_t)(rnd() % 1200),
                       y = (uint32_t)(rnd() % 1200);
        const uint32_t s = 1 + (uint32_t)(rnd() % 32),
                       l = (uint32_t)(rnd() % 3000);
        test_gf2_transpose(x, y);
        test_gf2_transpose(t % 2 ? s : l, t % 2 ? l : s);
    }
}

// a.ncols and b.ncols up to 34, any rows
static void test_gf2_products()
{
    const vector<uint32_t> dims = gf2_dims();
    Field                  G(PACKMAT_GF2, 2, 0);
    for (uint32_t k = 0; k <= 34; k++)
        for (uint32_t n = 0; n <= 34; n++)
            test_product(G.f, dims[rnd() % dims.size()], k, n);
    const uint32_t shapes[][2] = { { 1, 1 },   { 1, 32 },  { 32, 1 },
                                   { 8, 8 },   { 20, 20 }, { 21, 22 },
                                   { 22, 21 }, { 32, 32 }, { 3, 17 },
                                   { 17, 3 },  { 33, 20 }, { 20, 33 } };
    for (size_t x = 0; x < sizeof(shapes) / sizeof(shapes[0]); x++)
        for (size_t m = 0; m < dims.size(); m++)
            test_product(G.f, dims[m], shapes[x][0], shapes[x][1]);
    for (int t = 0; t < 8; t++) {
        const uint32_t m = (uint32_t)(rnd() % 2000),
                       k = 1 + (uint32_t)(rnd() % 32),
                       n = 1 + (uint32_t)(rnd() % 32);
        test_product(G.f, m, k, n);
    }
}

/****************************************************************************
**
**  GF2 products with M4RM tables in scratch, against ref.h for small
**  shapes and against products row by row for large ones: a product with
**  one row of a takes no tables.
*/

// Random GF(2) matrix, row by row: entries 1 with probability 0, 1, 1/2
// or 1/8 for dens 0, 1, 2, 3
static vector<uint64_t>
random_gf2(const packmat_field * f, uint32_t nrows, uint32_t ncols, int dens)
{
    vector<uint64_t>  w(words(f, nrows, ncols) + 1);
    const packmat_mat m = packmat_mat_view(f, &w[0], nrows, ncols);
    const size_t      vw = (size_t)packmat_vector_words(f, ncols);
    vector<uint64_t>  v(vw + 1);
    packmat_zero(m);
    for (uint32_t i = 0; i < nrows && ncols > 0; i++) {
        for (size_t t = 0; t < vw; t++)
            v[t] = dens == 0   ? 0
                   : dens == 1 ? ~0ull
                   : dens == 2 ? rnd()
                               : rnd() & rnd() & rnd();
        if (ncols % 64)
            v[vw - 1] &= ~0ull >> (64 - ncols % 64);
        packmat_copy_vector_to_row(m, i, packmat_vec_view(f, &v[0], ncols));
    }
    CHECK(packmat_check_invariants(m));
    return w;
}

// d = a * b, one row at a time; d is zero on entry
static void rowwise_product(packmat_mat d, packmat_mat a, packmat_mat b)
{
    const packmat_field * f = d.f;
    vector<uint64_t>      v((size_t)packmat_vector_words(f, a.ncols) + 1);
    vector<uint64_t>      x((size_t)packmat_vector_words(f, b.ncols) + 1);
    const packmat_mat     vv = packmat_vec_view(f, &v[0], a.ncols);
    const packmat_mat     vx = packmat_vec_view(f, &x[0], b.ncols);
    CHECK(packmat_mul_scratch(f, 1, a.ncols, b.ncols) == 0);
    for (uint32_t i = 0; i < a.nrows; i++) {
        packmat_copy_row_to_vector(vv, a, i);
        CHECK(packmat_vec_mul_mat(vx, vv, b, 0, 0, 0) == PACKMAT_OK);
        packmat_copy_vector_to_row(d, i, vx);
    }
}

// m x k times k x n, which must take tables
static void test_m4rm(uint32_t m, uint32_t k, uint32_t n, int da, int db)
{
    snprintf(where, sizeof(where), "M4RM: %u x %u x %u, density %d, %d", m, k,
             n, da, db);
    Field                 G(PACKMAT_GF2, 2, 0);
    const packmat_field * f = G.f;
    CHECK(packmat_mul_scratch(f, m, k, n) > 0);
    vector<uint64_t> a = random_gf2(f, m, k, da), b = random_gf2(f, k, n, db);
    const packmat_mat va = packmat_mat_view(f, &a[0], m, k);
    const packmat_mat vb = packmat_mat_view(f, &b[0], k, n);
    vector<uint64_t>  want(words(f, m, n) + 1);
    const packmat_mat vw = packmat_mat_view(f, &want[0], m, n);
    packmat_zero(vw);
    rowwise_product(vw, va, vb);
    want.pop_back();

    Buf d(words(f, m, n));
    scramble(d);
    CHECK(mul_checked(d.view(f, m, n), va, vb, 0, 0) == PACKMAT_OK);
    CHECK(d.same(want) && d.guards_ok());
    Poller p = { 0, 0 };
    Buf    e(words(f, m, n));
    scramble(e);
    CHECK(mul_checked(e.view(f, m, n), va, vb, count_poll, &p) == PACKMAT_OK);
    CHECK(e.same(want) && e.guards_ok());

    // the query is exact: the last word of the scratch is written
    Scratch        s(packmat_mul_scratch(f, m, k, n));
    const size_t   last = s.bytes / 8 - 1;
    const uint64_t before = s.mem[last];
    CHECK(packmat_mul(e.view(f, m, n), va, vb, s.data(), 0, 0) == PACKMAT_OK);
    CHECK(s.ok() && s.mem[last] != before);
}

// Every plan the row count selects, for a few widths: the scratch size
// changes with the table width or count
static void test_m4rm_plans(uint32_t k, uint32_t n)
{
    Field  G(PACKMAT_GF2, 2, 0);
    size_t last = 0;
    for (uint32_t m = 2; m <= 3000; m++) {
        const size_t bytes = packmat_mul_scratch(G.f, m, k, n);
        if (bytes == last)
            continue;
        last = bytes;
        if (bytes > 0)
            test_m4rm(m, k, n, 2, 2);
    }
}

static void test_m4rm_products()
{
    // chunk and group boundaries in k, and slices in n
    const uint32_t ks[] = {
        33, 40, 63, 64, 65, 127, 128, 129, 191, 193, 257
    };
    const uint32_t ns[] = { 33, 64, 65, 100, 1023, 1024, 1025 };
    const uint32_t ms[] = { 64, 257 };
    for (size_t x = 0; x < sizeof(ks) / sizeof(ks[0]); x++)
        for (size_t y = 0; y < sizeof(ns) / sizeof(ns[0]); y++)
            for (size_t z = 0; z < sizeof(ms) / sizeof(ms[0]); z++)
                test_m4rm(ms[z], ks[x], ns[y], (int)(x + y + z) % 4,
                          (int)(x + 2 * y) % 4 ? 2 : 3);

    // slices: 16 words, partial last slices
    const uint32_t wide[] = { 2047, 2048, 2049, 3071, 3072, 3073 };
    for (size_t y = 0; y < sizeof(wide) / sizeof(wide[0]); y++)
        test_m4rm(100, y % 2 ? 64 : 200, wide[y], 2, 2);

    // rows of b and d share words; rows of a share words (with at least 5
    // columns, else no tables)
    const uint32_t narrow[] = { 1, 2, 3, 20, 21, 22, 31, 32 };
    for (size_t y = 0; y < sizeof(narrow) / sizeof(narrow[0]); y++) {
        test_m4rm(1000, 33 + (uint32_t)y * 37, narrow[y], 2, 2);
        test_m4rm(300, 1000, narrow[y], 3, 2);
        test_m4rm(1000, narrow[y] + 4, y % 2 ? 33 : 1100, 2, 2);
    }

    // each plan
    test_m4rm_plans(64 * 3 + 5, 100);
    test_m4rm_plans(1000, 20);
    test_m4rm_plans(20, 1000);
    test_m4rm_plans(40, 2000);

    // small shapes against ref.h, and random large ones
    Field G(PACKMAT_GF2, 2, 0);
    for (int t = 0; t < 30; t++) {
        const uint32_t m = 2 + (uint32_t)(rnd() % 120),
                       k = 1 + (uint32_t)(rnd() % 200),
                       n = 1 + (uint32_t)(rnd() % 200);
        test_product(G.f, m, k, n);
    }
    for (int t = 0; t < 8; t++) {
        const uint32_t m = 2 + (uint32_t)(rnd() % 2000),
                       k = 33 + (uint32_t)(rnd() % 2000),
                       n = 1 + (uint32_t)(rnd() % 3000);
        if (packmat_mul_scratch(G.f, m, k, n) > 0)
            test_m4rm(m, k, n, 2, (int)(rnd() % 4));
    }
}

// Stopped at each poll of an m x k times k x n product with tables: a
// valid object; never stopped: the product, after want_polls polls,
// which depend on the shapes only
static void
test_m4rm_interrupt(uint32_t m, uint32_t k, uint32_t n, unsigned want_polls)
{
    snprintf(where, sizeof(where), "M4RM interrupt: %u x %u x %u", m, k, n);
    Field                 G(PACKMAT_GF2, 2, 0);
    const packmat_field * f = G.f;
    CHECK(packmat_mul_scratch(f, m, k, n) > 0);
    vector<uint64_t>  a = random_gf2(f, m, k, 2), b = random_gf2(f, k, n, 2);
    const packmat_mat va = packmat_mat_view(f, &a[0], m, k);
    const packmat_mat vb = packmat_mat_view(f, &b[0], k, n);
    vector<uint64_t>  want(words(f, m, n) + 1);
    packmat_zero(packmat_mat_view(f, &want[0], m, n));
    rowwise_product(packmat_mat_view(f, &want[0], m, n), va, vb);
    want.pop_back();

    unsigned polls = 0;
    for (unsigned stop = 0; stop == 0 || stop <= polls; stop++) {
        Buf d(words(f, m, n));
        scramble(d);
        Poller    p = { 0, stop };
        const int st = mul_checked(d.view(f, m, n), va, vb, count_poll, &p);
        if (stop == 0) {
            polls = p.calls;
            CHECK(st == PACKMAT_OK && polls == want_polls);
            CHECK(d.same(want) && d.guards_ok());
        }
        else {
            CHECK(st == PACKMAT_INTERRUPTED && p.calls == stop);
            CHECK(packmat_check_invariants(d.view(f, m, n)) && d.guards_ok());
        }
    }
}

// One slice, several, rows of b or of a sharing words. The poll counts
// follow from the plans and the ticks, e.g. for 3000 x 1000 x 20, with
// 8-bit tables of one word: 1000 words of d, then 15 groups of 64 bits of
// 8 tables of 256 entries and 3000 rows of 1 + 8 lookups, and one of 40
// bits with 5 tables and 1 + 5 lookups: 456000 ticks, 6 polls.
static void test_m4rm_interrupts()
{
    test_m4rm_interrupt(1000, 1000, 1000, 44);
    test_m4rm_interrupt(300, 300, 2100, 9);
    test_m4rm_interrupt(3000, 1000, 20, 6);
    test_m4rm_interrupt(30000, 20, 1000, 23);
    // one-word entries, where the 1 + of each row's tick shows
    test_m4rm_interrupt(100000, 40, 40, 10);
    test_m4rm_interrupt(200000, 40, 20, 19);
    // few rows, so that the narrow tables are most of the ticks
    test_m4rm_interrupt(8, 100000, 20, 9);
}

// Dimensions of every size: rnd() shifted right by 0 to 63 bits
static uint32_t random_dim()
{
    const uint64_t x = rnd();
    return (uint32_t)(x >> (rnd() % 64));
}

// Scratch sizes: none for the tiny kernel, one row of a, few rows or
// columns, or small M64 products; at most 256 KiB
static void test_mul_scratch()
{
    snprintf(where, sizeof(where), "product scratch sizes");
    Field G(PACKMAT_GF2, 2, 0), M(PACKMAT_M64, 7, 0);
    CHECK(packmat_mul_scratch(G.f, 8, 8, 8) == 0);
    CHECK(packmat_mul_scratch(G.f, 1000, 20, 20) == 0);
    CHECK(packmat_mul_scratch(G.f, 1, 2000, 2000) == 0);
    CHECK(packmat_mul_scratch(G.f, 1000, 0, 1000) == 0);
    CHECK(packmat_mul_scratch(G.f, 1000, 1000, 0) == 0);
    CHECK(packmat_mul_scratch(G.f, 1000, 1000, 1000) > 0);

    // M64, for m, n >= 4 and m*k*n >= 2^15: a panel of min(k, 256) rows and
    // min(n, 124) columns rounded up to NR, of 32-bit cells with NR = 4 for
    // n <= 2^32, else of 64-bit cells with NR = 2, then for 2^32 < n < 2^63
    // (Winograd's form) a word of pair sums per column
    Field H(PACKMAT_M64, 2147483659ull, 0),
        W(PACKMAT_M64, 2305843009213693967ull, 0),
        T(PACKMAT_M64, ~0ull - 58, 0);
    CHECK(packmat_mul_scratch(M.f, 8, 8, 8) == 0);
    CHECK(packmat_mul_scratch(M.f, 20, 20, 20) == 0);
    CHECK(packmat_mul_scratch(M.f, 1, 2000, 2000) == 0);
    CHECK(packmat_mul_scratch(M.f, 2000, 2000, 1) == 0);
    CHECK(packmat_mul_scratch(W.f, 2000, 2000, 1) == 0);
    CHECK(packmat_mul_scratch(M.f, 3, 2000, 2000) == 0);
    CHECK(packmat_mul_scratch(M.f, 2000, 2000, 3) == 0);
    CHECK(packmat_mul_scratch(M.f, 2000, 0, 2000) == 0);
    CHECK(packmat_mul_scratch(M.f, 4, 64, 127) == 0);
    CHECK(packmat_mul_scratch(M.f, 4, 64, 128) == 64 * 124 * 4);
    CHECK(packmat_mul_scratch(M.f, 4, 1, 8192) == 1 * 124 * 4);
    CHECK(packmat_mul_scratch(M.f, 30, 300, 5) == 256 * 8 * 4);
    CHECK(packmat_mul_scratch(M.f, 1000, 1000, 1000) == 256 * 124 * 4);
    CHECK(packmat_mul_scratch(H.f, 1000, 1000, 1000) == 256 * 124 * 4);
    CHECK(packmat_mul_scratch(W.f, 4, 1, 8192) == (1 + 1) * 124 * 8);
    CHECK(packmat_mul_scratch(W.f, 30, 300, 5) == (256 + 1) * 6 * 8);
    CHECK(packmat_mul_scratch(W.f, 1000, 1000, 1000) == (256 + 1) * 124 * 8);
    CHECK(packmat_mul_scratch(T.f, 30, 300, 5) == 256 * 6 * 8);
    CHECK(packmat_mul_scratch(T.f, 1000, 1000, 1000) == 256 * 124 * 8);
    // m*k*n = 2^64
    CHECK(packmat_mul_scratch(M.f, 1u << 22, 1u << 21, 1u << 21) ==
          256 * 124 * 4);

    // narrow kinds: M8 and M16 in lanes (lanes.cc), of 16 bits for M8 with
    // (n - 1)^2 < 2^12, of 32 bits for the other M8 and for M16 with (n -
    // 1)^2 < 2^28, else of 64 bits: a panel of min(k, KC) rows and min(n,
    // NC) columns rounded up to NR, of cells of 1, 2, 2, 4 bytes (KC, NC,
    // NR from lane_shape; on arm64 KC = 1024, 512, 512, 256, NR = 32, 16,
    // 16, 8, NC = 128); M32 takes the M64 panels of its n. Blocked shapes
    // as for M64.
    size_t most = 0;
    for (size_t q = 0; q < NUM_NARROW; q++) {
        Field N(NARROW[q].kind, NARROW[q].n, 0),
            W64(PACKMAT_M64, NARROW[q].n, 0);
        const uint64_t s = NARROW[q].n - 1;
        uint32_t       kc = 0, nr = 0, ncmax = 0, cell = 0;
        if (NARROW[q].kind == PACKMAT_PK) {
            // M8's panels of bytes, b's columns padded to PK words, from 4
            // rows of a and columns of b on, or greasing tables of at most
            // 256 KiB from 64e6 (p = 5) or 27e6 (p = 7) cell products on;
            // fewer rows or columns take none
            Field                    M8(PACKMAT_M8, NARROW[q].n, 0);
            const packmat::LaneShape sh = packmat::lane_shape<uint8_t>(*M8.f);
            const uint64_t big = NARROW[q].n == 5 ? 64000000 : 27000000;
            for (int t = 0; t < 200; t++) {
                const uint32_t m = random_dim(), k = random_dim(),
                               n = random_dim();
                const uint64_t n16 = ((uint64_t)n + 15) / 16 * 16;
                const uint64_t nc = n16 < sh.nc ? n16 : sh.nc;
                const size_t   bytes = packmat_mul_scratch(N.f, m, k, n);
                const bool     grease =
                    k > 8 && n > 8 && (uint64_t)m * k * n >= big;
                most = bytes > most ? bytes : most;
                if (m < 4 || n < 4 || k == 0)
                    CHECK(bytes == 0);
                else if (grease)
                    CHECK(bytes > 0 && bytes <= ((size_t)256 << 10));
                else
                    CHECK(bytes == (size_t)(k < sh.kc ? k : sh.kc) *
                                       ((nc + sh.nr - 1) / sh.nr * sh.nr));
            }
            // 2 tables of 5^3 entries of 63 words; 3 of 7^2
            CHECK(packmat_mul_scratch(N.f, 1000, 1000, 1000) ==
                  (NARROW[q].n == 5 ? 2 * 125 * 63 * 8 : 3 * 49 * 63 * 8));
            CHECK(packmat_mul_scratch(N.f, 1000, 40, 4) == 40 * sh.nr);
            const uint64_t nc128 = 128 < sh.nc ? 128 : sh.nc;
            CHECK(packmat_mul_scratch(N.f, 4, 64, 127) ==
                  (size_t)64 * ((nc128 + sh.nr - 1) / sh.nr * sh.nr));
            CHECK(packmat_mul_scratch(N.f, 1000, 40, 3) == 0);
            CHECK(packmat_mul_scratch(N.f, 3, 4000, 4000) == 0);
            CHECK(packmat_mul_scratch(N.f, 1, 4000, 4000) == 0);
            continue;
        }
        if (NARROW[q].kind == PACKMAT_M8 || NARROW[q].kind == PACKMAT_M16) {
            const packmat::LaneShape sh =
                NARROW[q].kind == PACKMAT_M8
                    ? packmat::lane_shape<uint8_t>(*N.f)
                    : packmat::lane_shape<uint16_t>(*N.f);
            kc = sh.kc, nr = sh.nr, ncmax = sh.nc;
            cell = NARROW[q].kind == PACKMAT_M8 && s * s < (1u << 12)   ? 1
                   : NARROW[q].kind == PACKMAT_M8 || s * s < (1u << 28) ? 2
                                                                        : 4;
        }
        for (int t = 0; t < 200; t++) {
            const uint32_t m = random_dim(), k = random_dim(),
                           n = random_dim();
            const size_t   m64 = packmat_mul_scratch(W64.f, m, k, n);
            const uint32_t nc = n < ncmax ? n : ncmax;
            const size_t   bytes = packmat_mul_scratch(N.f, m, k, n);
            most = bytes > most ? bytes : most;
            CHECK(bytes == (kc == 0 || m64 == 0
                                ? m64
                                : (size_t)(k < kc ? k : kc) *
                                      ((nc + nr - 1) / nr * nr) * cell));
        }
        if (kc == 0)
            continue;
        const size_t bytes = packmat_mul_scratch(N.f, 4, 1u << 20, 1u << 20);
        most = bytes > most ? bytes : most;
        CHECK(packmat_mul_scratch(N.f, 1000, 1000, 1000) ==
              (size_t)(1000 < kc ? 1000 : kc) * 128 * cell);
        CHECK(packmat_mul_scratch(N.f, 1000, 3, 1000) == 3 * 128 * cell);
        CHECK(packmat_mul_scratch(N.f, 1000, 40, 4) == 40 * nr * cell);
        CHECK(packmat_mul_scratch(N.f, 1000, 40, 3) == 0);
        CHECK(packmat_mul_scratch(N.f, 1, 4000, 4000) == 0);
    }

    for (int t = 0; t < 20000; t++) {
        const uint32_t m = random_dim(), k = random_dim(), n = random_dim();
        const size_t s = packmat_mul_scratch(G.f, m, k, n);
        const size_t r = packmat_mul_scratch(W.f, m, k, n);
        most = s > most ? s : most;
        most = r > most ? r : most;
        if (n == 1)
            CHECK(r == 0);
    }
    CHECK(most <= 256 * 1024);
}

/****************************************************************************
**
**  M64 products with delayed reduction (modn.cc): each kind of sum, the
**  moduli at the edges between them, shapes at the edges of the blocking
*/

// The largest n of a kind of sum, and the next n; s = n - 1. "K = x": the
// largest n whose two-word sums take x products, with no room for x + 1
// on top of a residue (s + x s^2 < 2^128 <= s + (x + 1) s^2). "Tight":
// also no room for x + 1, past an edge, with mulhi(s, s) odd, where
// (2^64 - 1) / mulhi(s, s) would give x + 1.
// clang-format off
static const uint64_t EDGE_MODULI[] = {
    1ull << 28,                // one word, 256 products
    (1ull << 28) + 1,          // sums and high halves
    1ull << 32,                // sums and high halves, s = 2^32 - 1
    (1ull << 32) + 1,          // two words
    583337266871351579ull,     // K = 1000
    1152921504606846968ull,    // K = 256
    1155179923038794656ull,    // K = 255
    1155179923038794657ull,    // K = 254, tight
    2719824030916492246ull,    // K = 45, tight
    2305843009213693948ull,    // K = 64
    2305843009213693967ull,    // NextPrimeInt(2^61), K = 63
    2324071300851905376ull,    // K = 63
    4473992603802417235ull,    // K = 16, tight
    4611686018427387902ull,    // K = 16, the last with two words
    4611686018427387903ull,    // three words
    (1ull << 63) - 1,          // three words, the last with Winograd
};
// clang-format on
static const size_t NUM_EDGE_MODULI =
    sizeof(EDGE_MODULI) / sizeof(EDGE_MODULI[0]);

// a*b from packmat_vec_dot of the rows of a and the rows of b's transpose:
// sums of three words, reduced once
static ref::Mat
dot_product(const packmat_field * f, packmat_mat a, packmat_mat b)
{
    Buf bt(words(f, b.ncols, b.nrows));
    packmat_transpose(bt.view(f, b.ncols, b.nrows), b);
    const size_t sa = packmat_stride(f, a.ncols),
                 sb = packmat_stride(f, b.nrows);
    ref::Mat d(a.nrows, b.ncols);
    for (uint32_t i = 0; i < a.nrows; i++)
        for (uint32_t j = 0; j < b.ncols; j++)
            d.at(i, j) = packmat_vec_dot(
                packmat_vec_view(f, a.w + i * sa, a.ncols),
                packmat_vec_view(f, bt.data() + j * sb, b.nrows));
    return d;
}

// Against ref.h for small products, else against dot_product. worst: all
// entries n - 1, the largest sums.
static void test_m64_product(
    const packmat_field * f, uint32_t m, uint32_t k, uint32_t nc, bool worst)
{
    snprintf(where, sizeof(where), "M64 product: n = %llu, %u x %u x %u%s",
             (unsigned long long)f->n, m, k, nc, worst ? ", n - 1" : "");
    const uint64_t n = f->n;
    ref::Mat       A = random_mat(n, m, k), B = random_mat(n, k, nc);
    if (worst) {
        A.e.assign(A.e.size(), n - 1);
        B.e.assign(B.e.size(), n - 1);
    }
    Buf               a(words(f, m, k)), b(words(f, k, nc));
    const packmat_mat va = load(f, a, A), vb = load(f, b, B);
    Buf               d(words(f, m, nc));
    scramble(d);
    CHECK(mul_checked(d.view(f, m, nc), va, vb, 0, 0) == PACKMAT_OK);
    const bool small = (uint64_t)m * k * nc <= 4096;
    CHECK(
        holds(f, d, small ? ref::product(n, A, B) : dot_product(f, va, vb)));
    if (worst) {
        // (n - 1)^2 = 1 mod n
        bool ok = true;
        for (size_t x = 0; x < (size_t)m * nc; x++)
            ok = ok && d.data()[x] == k % n;
        CHECK(ok);
    }
    CHECK(holds(f, a, A) && holds(f, b, B));
}

static void test_m64_products()
{
    // 0 and 1 in every dimension, few rows or columns, both sides of
    // BLOCKED_MIN = 2^15, MR in 2..4, NR in 2..4, KC = 256, NC = 124
    // clang-format off
    static const uint32_t shapes[][3] = {
        { 0, 5, 5 }, { 5, 0, 5 }, { 5, 5, 0 }, { 1, 1, 1 }, { 1, 7, 1 },
        { 7, 1, 7 }, { 2, 3, 5 }, { 8, 8, 8 }, { 1, 300, 9 }, { 9, 300, 1 },
        { 3, 40, 300 }, { 300, 40, 3 }, { 20, 20, 20 },
        { 4, 64, 127 }, { 4, 64, 128 }, { 8, 32, 127 }, { 8, 32, 128 },
        { 4, 1, 8192 }, { 5, 255, 125 }, { 7, 256, 124 }, { 9, 257, 131 },
        { 13, 513, 4 }, { 6, 100, 249 }, { 300, 7, 600 }, { 4, 600, 5 },
        { 129, 300, 130 },
    };
    static const uint32_t worst[][3] = {
        { 1, 600, 9 }, { 5, 600, 3 }, { 9, 600, 131 }, { 4, 256, 33 },
    };
    // clang-format on
    vector<uint64_t> moduli(MODULI, MODULI + NUM_MODULI);
    for (size_t q = 0; q < NUM_EDGE_MODULI; q++)
        moduli.push_back(EDGE_MODULI[q]);
    moduli.push_back(7);
    moduli.push_back(2147483659ull);    // NextPrimeInt(2^31)
    for (size_t q = 0; q < moduli.size(); q++) {
        Field F(PACKMAT_M64, moduli[q], 0);
        for (size_t s = 0; s < sizeof(shapes) / sizeof(shapes[0]); s++)
            test_m64_product(F.f, shapes[s][0], shapes[s][1], shapes[s][2],
                             false);
        for (size_t s = 0; s < sizeof(worst) / sizeof(worst[0]); s++)
            test_m64_product(F.f, worst[s][0], worst[s][1], worst[s][2],
                             true);
    }
}

// Sums of products below 2^64 kept as their sum mod 2^64 and the sum of
// their high halves: here the high halves sum to 2^32 - 1 and the low
// halves to 3 * 2^32 - 8, so recombining them carries into the third word.
// n = 2^32 - 1 does not divide 2^64, so a lost carry changes the result.
static void test_m64_split_carry()
{
    snprintf(where, sizeof(where), "M64 split sums: carry");
    const uint64_t n = (1ull << 32) - 1;
    Field          F(PACKMAT_M64, n, 0);
    const uint32_t k = 2048;    // 4 x 2048 x 4 is blocked
    const uint64_t x[4] = { 1, 2, n - 1, 3 };
    ref::Mat       A(4, k), B(k, 4);
    for (uint32_t i = 0; i < 4; i++)
        for (uint32_t t = 0; t < 4; t++) {
            A.at(i, t) = x[t];
            B.at(t, i) = n - 1;
        }
    // (n - 1) * (1 + 2 + (n - 1) + 3) = -5 mod n
    for (uint32_t m = 1; m <= 4; m += 3) {
        Buf a(words(F.f, m, k)), b(words(F.f, k, 4)), d(words(F.f, m, 4));
        ref::Mat          Am(m, k);
        for (uint32_t t = 0; t < 4; t++)
            Am.at(0, t) = x[t];
        const packmat_mat va = load(F.f, a, m == 4 ? A : Am),
                          vb = load(F.f, b, B);
        CHECK((packmat_mul_scratch(F.f, m, k, 4) > 0) == (m == 4));
        CHECK(mul_checked(d.view(F.f, m, 4), va, vb, 0, 0) == PACKMAT_OK);
        bool ok = true;
        for (size_t e = 0; e < (size_t)m * 4; e++)
            ok = ok && d.data()[e] == n - 5;
        CHECK(ok);
    }
}

// k = 2^32 - 1 in steps of 256: the last step starts at 2^32 - 256, past
// which a loop adding 256 wraps and starts over. a = 1 x k and b = k x 1
// view one read-only region of 32 GiB, a 64 MiB file of zeros mapped 512
// times; one pass takes 65536 polls. Skipped where that cannot be mapped.
static void test_m64_huge_k()
{
#ifdef PACKMAT_TEST_HUGE_VIEWS
    snprintf(where, sizeof(where), "M64 product, k = 2^32 - 1");
    const size_t chunk = (size_t)64 << 20, total = (size_t)32 << 30;
    const char * dir = getenv("TMPDIR");
    std::string  name =
        std::string(dir && *dir ? dir : "/tmp") + "/packmat-zeros-XXXXXX";
    vector<char> path(name.begin(), name.end());
    path.push_back(0);
    const int fd = mkstemp(&path[0]);
    if (fd < 0 || ftruncate(fd, (off_t)chunk) != 0) {
        printf("packmat: no file for the huge views, skipped\n");
        if (fd >= 0) {
            unlink(&path[0]);
            close(fd);
        }
        return;
    }
    unlink(&path[0]);
    char * base =
        (char *)mmap(0, total, PROT_NONE, MAP_PRIVATE | MAP_ANON, -1, 0);
    bool mapped = base != (char *)MAP_FAILED;
    for (size_t off = 0; mapped && off < total; off += chunk)
        mapped = mmap(base + off, chunk, PROT_READ, MAP_SHARED | MAP_FIXED,
                      fd, 0) != MAP_FAILED;
    close(fd);
    if (!mapped) {
        printf("packmat: no address space for the huge views, skipped\n");
        if (base != (char *)MAP_FAILED)
            munmap(base, total);
        return;
    }

    Field          F(PACKMAT_M64, 7, 0);
    const uint32_t k = 0xffffffffu;
    uint64_t *     w = (uint64_t *)base;
    uint64_t       d = 5;
    Poller         p = { 0, 70000 };
    CHECK(packmat_mul_scratch(F.f, 1, k, 1) == 0);
    CHECK(packmat_mul(packmat_mat_view(F.f, &d, 1, 1),
                      packmat_mat_view(F.f, w, 1, k),
                      packmat_mat_view(F.f, w, k, 1), 0, count_poll,
                      &p) == PACKMAT_OK);
    CHECK(d == 0 && p.calls == 65536);
    munmap(base, total);
#endif
}

// The scratch is exactly the panel, and the pair sums with Winograd's
// form: the last cell of each is written. Panel widths 5, 6 and 124 are 1,
// 2 and 0 mod 4; those of M8 and M16 are padded to multiples of NR.
static void test_m64_scratch_used()
{
    const KindModulus moduli[] = { { PACKMAT_M64, 7 },
                                   { PACKMAT_M64, 2147483659ull },
                                   { PACKMAT_M64, (1ull << 32) + 1 },
                                   { PACKMAT_M64, 2305843009213693967ull },
                                   { PACKMAT_M64, ~0ull - 58 },
                                   { PACKMAT_M8, 7 },
                                   { PACKMAT_M16, 65521 },
                                   { PACKMAT_M32, 2147483659ull } };
    const uint32_t    widths[] = { 5, 6, 130 };
    for (size_t q = 0; q < sizeof(moduli) / sizeof(moduli[0]); q++)
        for (size_t w = 0; w < 3; w++) {
            const uint64_t n = moduli[q].n;
            Field          F(moduli[q].kind, n, 0);
            const uint32_t m = 30, k = 300, nc = widths[w];
            snprintf(where, sizeof(where),
                     "scratch use: kind %d, n = %llu, %u", moduli[q].kind,
                     (unsigned long long)n, nc);
            const packmat_field * f = F.f;
            const ref::Mat A = random_mat(n, m, k), B = random_mat(n, k, nc);
            Buf a(words(f, m, k)), b(words(f, k, nc)), d(words(f, m, nc));
            const packmat_mat va = load(f, a, A), vb = load(f, b, B);

            // M8 and M16: lanes of 16 bits (n = 7) and 64 bits (n = 65521),
            // panels of lane_shape (on arm64 1024 rows, 128 columns, NR =
            // 32 and 256, 128, 8)
            const bool     narrow = n - 1 < (1ull << 32);
            const bool     m8 = moduli[q].kind == PACKMAT_M8;
            const bool     m16 = moduli[q].kind == PACKMAT_M16;
            const packmat::LaneShape sh =
                m8    ? packmat::lane_shape<uint8_t>(*f)
                : m16 ? packmat::lane_shape<uint16_t>(*f)
                      : packmat::LaneShape();
            const uint32_t nr = m8 || m16 ? sh.nr : narrow ? 4 : 2;
            const uint32_t cell = m8 ? 1 : narrow ? 4 : 8;
            const uint32_t maxc = m8 || m16 ? sh.nc : 124;
            const uint32_t kc = m8 || m16 ? (k < sh.kc ? k : sh.kc) : 256;
            const uint32_t ncp = ((nc < maxc ? nc : maxc) + nr - 1) / nr * nr;
            const size_t   panel = (size_t)kc * ncp * cell;
            const size_t   sums = !narrow && n >> 63 == 0 ? ncp * 8 : 0;
            const size_t   bytes = packmat_mul_scratch(f, m, k, nc);
            CHECK(bytes == panel + sums);

            // the last 4 bytes of the panel and of the scratch
            Scratch       s(bytes);
            unsigned char p0[4], s0[4], p1[4], s1[4];
            memcpy(p0, (char *)s.data() + panel - 4, 4);
            memcpy(s0, (char *)s.data() + bytes - 4, 4);
            CHECK(packmat_mul(d.view(f, m, nc), va, vb, s.data(), 0, 0) ==
                  PACKMAT_OK);
            memcpy(p1, (char *)s.data() + panel - 4, 4);
            memcpy(s1, (char *)s.data() + bytes - 4, 4);
            CHECK(s.ok() && memcmp(p0, p1, 4) != 0 && memcmp(s0, s1, 4) != 0);
            CHECK(holds(f, d, dot_product(f, va, vb)));
        }
}

/****************************************************************************
**
**  Products of the narrow kinds (modn.cc): the M64 kernels reading and
**  writing narrow cells. Against ref.h for small products, else against
**  the M64 product of the same entries.
*/

static void test_narrow_product(
    const packmat_field * f, uint32_t m, uint32_t k, uint32_t nc, bool worst)
{
    snprintf(where, sizeof(where),
             "narrow product: kind %u, n = %llu, %u x %u x %u%s", f->kind,
             (unsigned long long)f->n, m, k, nc, worst ? ", n - 1" : "");
    const uint64_t n = f->n;
    ref::Mat       A = random_mat(n, m, k), B = random_mat(n, k, nc);
    if (worst) {
        A.e.assign(A.e.size(), n - 1);
        B.e.assign(B.e.size(), n - 1);
    }
    Buf               a(words(f, m, k)), b(words(f, k, nc));
    const packmat_mat va = load(f, a, A), vb = load(f, b, B);
    Buf               d(words(f, m, nc));
    scramble(d);
    CHECK(mul_checked(d.view(f, m, nc), va, vb, 0, 0) == PACKMAT_OK);
    CHECK(holds(f, a, A) && holds(f, b, B));
    if ((uint64_t)m * k * nc <= 4096) {
        CHECK(holds(f, d, ref::product(n, A, B)));
        return;
    }
    Field             W(PACKMAT_M64, n, 0);
    Buf               a64(words(W.f, m, k)), b64(words(W.f, k, nc));
    Buf               d64(words(W.f, m, nc));
    const packmat_mat wa = load(W.f, a64, A), wb = load(W.f, b64, B);
    CHECK(mul_checked(d64.view(W.f, m, nc), wa, wb, 0, 0) == PACKMAT_OK);
    ref::Mat D(m, nc);
    for (uint32_t i = 0; i < m; i++)
        for (uint32_t j = 0; j < nc; j++)
            D.at(i, j) = d64.data()[(size_t)i * nc + j];
    CHECK(holds(f, d, D));
    if (worst) {
        // (n - 1)^2 = 1 mod n
        bool ok = true;
        for (size_t x = 0; x < D.e.size(); x++)
            ok = ok && D.e[x] == k % n;
        CHECK(ok);
    }
}

// Transposition by strips of 32 columns, into garbage
static void test_narrow_transposes()
{
    const uint32_t    dims[] = { 0, 1, 2, 3, 4, 5, 9, 31, 32, 33, 65, 100 };
    const size_t      nd = sizeof(dims) / sizeof(dims[0]);
    const KindModulus kinds[] = { { PACKMAT_M8, 251 },
                                  { PACKMAT_M16, 65521 },
                                  { PACKMAT_M32, 4294967291ull },
                                  { PACKMAT_PK, 7 } };
    for (size_t q = 0; q < 4; q++) {
        Field                 F(kinds[q].kind, kinds[q].n, 0);
        const packmat_field * f = F.f;
        for (size_t x = 0; x < nd; x++)
            for (size_t y = 0; y < nd; y++) {
                const uint32_t m = dims[x], k = dims[y];
                snprintf(where, sizeof(where),
                         "narrow transpose: kind %u, %u x %u", f->kind, m, k);
                const ref::Mat    A = random_mat(f->n, m, k);
                Buf               a(words(f, m, k)), t(words(f, k, m));
                const packmat_mat va = load(f, a, A);
                scramble(t);
                packmat_transpose(t.view(f, k, m), va);
                CHECK(holds(f, t, ref::transpose(A)) && holds(f, a, A));
            }
    }
}

static void test_narrow_products()
{
    // as for M64, and shapes whose rows share words: k or n up to 5, M8
    // with 3 columns (cells 6 and 7 of each word unused), blocked with n =
    // 4 (two rows of b and d a word in M8) or k = 3
    // clang-format off
    static const uint32_t shapes[][3] = {
        { 0, 5, 5 }, { 5, 0, 5 }, { 5, 5, 0 }, { 1, 1, 1 }, { 7, 1, 7 },
        { 9, 2, 5 }, { 5, 3, 9 }, { 9, 4, 3 }, { 33, 5, 4 }, { 2, 3, 5 },
        { 8, 8, 8 }, { 1, 300, 9 }, { 9, 300, 1 }, { 3, 40, 300 },
        { 300, 40, 3 }, { 20, 20, 20 }, { 4, 64, 128 }, { 4, 1, 8192 },
        { 5, 255, 125 }, { 9, 257, 131 }, { 13, 513, 4 }, { 300, 3, 300 },
        { 1000, 40, 4 }, { 64, 2, 600 }, { 129, 300, 130 }, { 300, 7, 600 },
    };
    static const uint32_t worst[][3] = {
        { 1, 600, 9 }, { 9, 600, 131 }, { 4, 256, 33 }, { 300, 3, 300 },
    };
    // clang-format on
    for (size_t q = 0; q < NUM_NARROW; q++) {
        Field F(NARROW[q].kind, NARROW[q].n, 0);
        for (size_t t = 0; t < sizeof(shapes) / sizeof(shapes[0]); t++)
            test_narrow_product(F.f, shapes[t][0], shapes[t][1], shapes[t][2],
                                false);
        for (size_t t = 0; t < sizeof(worst) / sizeof(worst[0]); t++)
            test_narrow_product(F.f, worst[t][0], worst[t][1], worst[t][2],
                                true);
    }
}

/****************************************************************************
**
**  Driver
*/

/****************************************************************************
**
**  v * M on sparse v: every kind against the cell reference, for v of
**  weight 0 to 5, a single entry at each edge of a word or unit, and dense
**  v, at the thresholds of the routes; the polls of zero and sparse v; M8's
**  multiples by a fixed scalar
*/

static void
vec_mul_check(const packmat_field * f, const ref::Mat & V, const ref::Mat & M)
{
    Buf v(words(f, 1, V.ncols)), m(words(f, M.nrows, M.ncols)),
        d(words(f, 1, M.ncols));
    const packmat_mat vv = load(f, v, V), vm = load(f, m, M);
    scramble(d);
    CHECK(vec_mul_mat_checked(d.view(f, 1, M.ncols), vv, vm, 0, 0) ==
          PACKMAT_OK);
    CHECK(holds(f, d, ref::product(f->n, V, M)));
}

static void
test_sparse_vec_mul(const packmat_field * f, uint32_t k, uint32_t n)
{
    snprintf(where, sizeof(where), "sparse v * M: kind %u, n = %llu, %u x %u",
             f->kind, (unsigned long long)f->n, k, n);
    const uint64_t p = f->n;
    const ref::Mat M = random_mat(p, k, n);
    // weights 0 to 5 at random positions
    for (uint32_t w = 0; w <= 5 && w <= k; w++) {
        ref::Mat V(1, k);
        for (uint32_t t = 0; t < w;) {
            const uint32_t j = (uint32_t)(rnd() % k);
            if (V.at(0, j))
                continue;
            V.at(0, j) = 1 + rnd() % (p - 1);
            t++;
        }
        vec_mul_check(f, V, M);
    }
    // a single entry at the edges of the words or units of v
    const uint32_t u = f->kind == PACKMAT_GF3 ? 64 : f->cpw;
    const uint32_t pos[] = { 0, u - 1, u, 2 * u - 1, 2 * u, k - 1 };
    for (uint32_t j : pos) {
        if (j >= k)
            continue;
        ref::Mat V(1, k);
        V.at(0, j) = 1 + rnd() % (p - 1);
        vec_mul_check(f, V, M);
    }
    // dense: every entry p - 1, and random
    ref::Mat V(1, k);
    for (uint32_t j = 0; j < k; j++)
        V.at(0, j) = p - 1;
    vec_mul_check(f, V, M);
    vec_mul_check(f, random_mat(p, 1, k), M);
}

static void test_sparse_vec_muls()
{
    struct Dims {
        int                   kind;
        uint64_t              n;
        std::vector<uint32_t> ks, ns;
    };
    // GF3: rows of b share units up to 32 columns, rows of 1 to 4 units in
    // registers up to 256, chunks beyond; PK: shared rows up to 8 columns,
    // 1 word, lanes for 2 and 3, 4 words, chunks beyond; the narrow kinds:
    // rows that share words up to cpw / 2 columns, M8's lanes from k n >=
    // 256 on (8 x 32), direct products below
    const Dims dims[] = {
        { PACKMAT_GF2, 2, { 1, 5, 63, 64, 65, 129 }, { 1, 20, 64, 65, 200 } },
        { PACKMAT_GF3,
          3,
          { 1, 5, 63, 64, 65, 129 },
          { 1, 8, 20, 32, 33, 64, 200, 256, 257 } },
        { PACKMAT_PK,
          5,
          { 1, 4, 5, 15, 16, 17, 33 },
          { 1, 8, 9, 16, 17, 20, 48, 49, 64, 65, 200 } },
        { PACKMAT_PK,
          7,
          { 1, 4, 5, 15, 16, 17, 33 },
          { 1, 8, 9, 16, 17, 20, 48, 49, 64, 65, 200 } },
        { PACKMAT_M8,
          11,
          { 1, 4, 5, 7, 8, 9, 31, 32, 33 },
          { 1, 4, 5, 8, 20, 32, 33, 200 } },
        { PACKMAT_M8,
          128,
          { 1, 4, 5, 7, 8, 9, 31, 32, 33 },
          { 1, 4, 5, 8, 20, 32, 33 } },
        { PACKMAT_M8,
          251,
          { 1, 4, 5, 7, 8, 9, 31, 32, 33 },
          { 1, 4, 5, 8, 20, 32, 33, 200 } },
        { PACKMAT_M16, 65521, { 1, 4, 5, 9, 20 }, { 1, 2, 3, 5, 20 } },
        { PACKMAT_M32, 5, { 1, 2, 3, 5, 20 }, { 1, 2, 3, 5, 20 } },
        { PACKMAT_M64, (1ull << 61) - 1, { 1, 5, 20 }, { 1, 5, 20 } },
    };
    for (const Dims & x : dims) {
        Field F(x.kind, x.n, 0);
        for (uint32_t k : x.ks)
            for (uint32_t n : x.ns)
                test_sparse_vec_mul(F.f, k, n);
        test_sparse_vec_mul(F.f, 200, x.kind == PACKMAT_M64 ? 20 : 200);
    }
    // GF3 at every width whose rows share units, r = 64 / n to a unit: v
    // of r + 2 units and a part, so that a unit of v starts at every row
    // of a unit of b
    Field F3(PACKMAT_GF3, 3, 0);
    for (uint32_t n = 1; n <= 32; n++)
        test_sparse_vec_mul(F3.f, 64 * (64 / n + 2) + 21, n);
}

// v = 1 in its first w entries times a k x n M without zero entries: the
// polls against want, with a stop at every poll
static void test_sparse_vec_polls(const packmat_field * f,
                                  uint32_t              k,
                                  uint32_t              n,
                                  uint32_t              w,
                                  unsigned              want)
{
    snprintf(where, sizeof(where),
             "sparse v * M polls: kind %u, n = %llu, %u x %u, weight %u",
             f->kind, (unsigned long long)f->n, k, n, w);
    ref::Mat V(1, k);
    for (uint32_t j = 0; j < w; j++)
        V.at(0, j) = 1;
    const ref::Mat    M = nonzero_mat(f->n, k, n);
    Buf               v(words(f, 1, k)), m(words(f, k, n));
    const packmat_mat vv = load(f, v, V), vm = load(f, m, M);
    unsigned          polls = 0;
    for (unsigned stop = 0; stop == 0 || stop <= polls; stop++) {
        Buf               d(words(f, 1, n));
        const packmat_mat vd = d.view(f, 1, n);
        Poller            p = { 0, stop };
        const int st = vec_mul_mat_checked(vd, vv, vm, count_poll, &p);
        if (stop == 0) {
            polls = p.calls;
            CHECK(st == PACKMAT_OK && polls == want && polls >= 1);
            CHECK(holds(f, d, ref::product(f->n, V, M)));
        }
        else {
            CHECK(st == PACKMAT_INTERRUPTED && p.calls == stop);
            CHECK(packmat_check_invariants(vd) && d.guards_ok());
        }
    }
}

// Polls of v * M for v = 1 in its first w entries, by kind: GF3 and PK as
// their models; the narrow kinds: d, the scan of v, then a row for each of
// at most 4 entries, else, for M8 and M16 with n < 4 and k >= 16, the
// thin columns of lanes.cc: per column, the words of each chunk of 4096
// cells of v + 1
static unsigned
sparse_vec_polls(const packmat_field * f, uint32_t k, uint32_t n, uint32_t w)
{
    PollModel q = { 0, 0 };
    if (f->kind == PACKMAT_GF3) {
        q.tick(gf3_mat_words(1, n));
        gf3_vec_mul_ticks(q, k, n, w);
    }
    else if (f->kind == PACKMAT_PK) {
        q.tick(pk_mat_words(1, n));
        pk_vec_mul_ticks(q, k, n, w);
    }
    else {
        const uint32_t cpw = f->cpw;
        q.tick(packmat_matrix_words(f, 1, n));
        q.tick(k / cpw + (k % cpw != 0));
        if (w <= 4) {
            for (uint32_t j = 0; j < w; j++)
                q.tick(n <= cpw / 2 ? 1 : n / cpw + (n % cpw != 0));
            return q.polls;
        }
        for (uint32_t j = 0; j < n; j++)
            for (uint32_t t0 = 0; t0 < k; t0 += 4096)
                q.tick((k - t0 < 4096 ? k - t0 : 4096) / cpw + 1);
    }
    return q.polls;
}

static void test_sparse_polls()
{
    const KindModulus kinds[] = {
        { PACKMAT_GF3, 3 }, { PACKMAT_PK, 5 },   { PACKMAT_PK, 7 },
        { PACKMAT_M8, 11 }, { PACKMAT_M8, 251 }, { PACKMAT_M16, 65521 }
    };
    for (const KindModulus & x : kinds) {
        Field F(x.kind, x.n, 0);
        // a zero v: its scan, of rows that share words and not
        for (uint32_t n : { 1u, 40u })
            test_sparse_vec_polls(F.f, 1u << 21, n, 0,
                                  sparse_vec_polls(F.f, 1u << 21, n, 0));
        // at most 4 entries on long rows: d, then each entry polls
        for (uint32_t w = 1; w <= 4; w++)
            test_sparse_vec_polls(F.f, 4, 1u << 20, w,
                                  sparse_vec_polls(F.f, 4, 1u << 20, w));
        // short rows, sparse v over many; 5 entries: the scan, then the
        // routes
        for (uint32_t w = 3; w <= 5; w += 2)
            test_sparse_vec_polls(F.f, 1u << 21, 3, w,
                                  sparse_vec_polls(F.f, 1u << 21, 3, w));
    }
}

// The count of the nonzero entries of v, which picks the route, reads all
// of v: 5 entries in the last word of v poll as often as in the first, on
// rows long enough that the routes' polls differ. M is random, filled
// cell by cell, without a reference.
static void test_sparse_route_polls()
{
    const KindModulus kinds[] = { { PACKMAT_PK, 5 }, { PACKMAT_M8, 11 } };
    for (const KindModulus & x : kinds) {
        Field                 F(x.kind, x.n, 0);
        const packmat_field * f = F.f;
        const uint32_t        k = 2 * f->cpw, n = 1u << 20;
        snprintf(where, sizeof(where),
                 "sparse v * M route polls: kind %u, n = %llu", f->kind,
                 (unsigned long long)f->n);
        Buf               m(words(f, k, n));
        const packmat_mat vm = m.view(f, k, n);
        packmat_zero(vm);
        for (uint32_t i = 0; i < k; i++)
            for (uint32_t j = 0; j < n; j++)
                packmat_mat_set(vm, i, j, rnd() % f->n);
        unsigned polls[2];
        for (int last = 0; last < 2; last++) {
            Buf               v(words(f, 1, k)), d(words(f, 1, n));
            const packmat_mat vv = v.view(f, 1, k);
            packmat_zero(vv);
            for (uint32_t j = 0; j < 5; j++)
                packmat_vec_set(vv, (last ? f->cpw : 0) + j, 1);
            Poller p = { 0, 0 };
            CHECK(vec_mul_mat_checked(d.view(f, 1, n), vv, vm, count_poll,
                                      &p) == PACKMAT_OK);
            polls[last] = p.calls;
        }
        CHECK(polls[0] == polls[1] && polls[0] >= 2);
    }
}

// M8's multiples by a fixed scalar, which multiply in bytes for n <= 128:
// every scalar, on whole vectors of 0 to 17 cells and around the edges of
// words and of steps of two words, in place and not, and on ranges
static void test_m8_scalars()
{
    const uint64_t   ns[] = { 2, 3, 11, 13, 64, 127, 128, 129, 251, 256 };
    vector<uint32_t> lens;
    for (uint32_t len = 0; len <= 17; len++)
        lens.push_back(len);
    for (uint32_t len : { 23u, 24u, 25u, 31u, 32u, 33u, 47u, 48u, 49u, 200u })
        lens.push_back(len);
    for (uint64_t n : ns) {
        Field                 F(PACKMAT_M8, n, 0);
        const packmat_field * f = F.f;
        for (uint32_t len : lens) {
            snprintf(where, sizeof(where), "M8 scalars: n = %llu, length %u",
                     (unsigned long long)n, len);
            const ref::Mat U = random_mat(n, 1, len),
                           V = random_mat(n, 1, len);
            const size_t      vw = (size_t)packmat_vector_words(f, len);
            Buf               u(vw), v(vw), d(vw);
            const packmat_mat vu = load(f, u, U), vv = load(f, v, V);
            const packmat_mat vd = d.view(f, 1, len);
            const uint32_t edges[] = { 0, 1, 7, 8, 9, 15, 16, 17, 24, len };
            for (uint64_t s = 0; s < n; s++) {
                ref::Mat P(1, len), Q(1, len), R(1, len);
                for (uint32_t i = 0; i < len; i++) {
                    P.at(0, i) = ref::mul(n, s, U.at(0, i));
                    Q.at(0, i) =
                        ref::add(n, U.at(0, i), ref::mul(n, s, V.at(0, i)));
                    R.at(0, i) = ref::add(n, U.at(0, i), P.at(0, i));
                }
                scramble(d);
                packmat_scale(vd, vu, s);
                CHECK(holds(f, d, P));
                load(f, d, U);
                packmat_scale(vd, vd, s);
                CHECK(holds(f, d, P));
                load(f, d, U);
                packmat_addmul(vd, vv, s);
                CHECK(holds(f, d, Q));
                load(f, d, U);
                packmat_addmul(vd, vd, s);
                CHECK(holds(f, d, R));
                for (uint32_t from : edges)
                    for (uint32_t to : edges) {
                        if (from > to || to > len)
                            continue;
                        ref::Mat A = U, B = U;
                        for (uint32_t i = from; i < to; i++) {
                            A.at(0, i) = P.at(0, i);
                            B.at(0, i) = Q.at(0, i);
                        }
                        load(f, d, U);
                        packmat_vec_scale(vd, s, from, to);
                        CHECK(holds(f, d, A));
                        load(f, d, U);
                        packmat_vec_addmul(vd, vv, s, from, to);
                        CHECK(holds(f, d, B));
                    }
            }
        }
    }
}

void test_ops()
{
    // GF2: rows per word change at ncols 21/22 and 32/33
    const uint32_t gf2_rows[] = { 0, 1, 2, 3, 4, 63, 64, 65, 129 };
    const uint32_t gf2_cols[] = { 0,  1,  2,  3,  21,  22,  31, 32,
                                  33, 63, 64, 65, 127, 128, 129 };
    const size_t   nr = sizeof(gf2_rows) / sizeof(gf2_rows[0]);
    const size_t   nc = sizeof(gf2_cols) / sizeof(gf2_cols[0]);
    Field          G(PACKMAT_GF2, 2, 0);
    for (size_t r = 0; r < nr; r++)
        for (size_t c = 0; c < nc; c++) {
            snprintf(where, sizeof(where), "whole: GF2, %u x %u", gf2_rows[r],
                     gf2_cols[c]);
            test_whole(G.f, gf2_rows[r], gf2_cols[c]);
            test_rows(G.f, gf2_rows[r], gf2_cols[c]);
            test_cols(G.f, gf2_rows[r], gf2_cols[c]);
            test_copies(G.f, gf2_rows[r], gf2_cols[c]);
        }
    for (size_t c = 0; c < nc; c++)
        test_vectors(G.f, gf2_cols[c]);
    test_vectors(G.f, 200);

    const uint32_t gf2_m[] = { 0, 1, 2, 5, 65 };
    const uint32_t gf2_k[] = { 0, 1, 21, 33, 64, 65, 129 };
    for (size_t x = 0; x < sizeof(gf2_m) / sizeof(gf2_m[0]); x++)
        for (size_t y = 0; y < sizeof(gf2_k) / sizeof(gf2_k[0]); y++)
            for (size_t c = 0; c < nc; c++)
                test_product(G.f, gf2_m[x], gf2_k[y], gf2_cols[c]);
    test_product(G.f, 64, 64, 64);
    const uint32_t ka[] = { 0, 1, 2, 3 };
    const uint32_t kb[] = { 0, 1, 2, 5, 21, 22, 33, 65 };
    for (size_t w = 0; w < 4; w++)
        for (size_t x = 0; x < 4; x++)
            for (size_t y = 0; y < 8; y++)
                for (size_t z = 0; z < 8; z++)
                    test_kronecker(G.f, ka[w], ka[x], kb[y], kb[z]);

    // M64
    const uint32_t m64_dims[] = { 0, 1, 2, 3, 5 };
    const size_t   nd = sizeof(m64_dims) / sizeof(m64_dims[0]);
    const uint32_t m64_lens[] = { 0, 1, 2, 3, 5, 17, 70 };
    for (size_t k = 0; k < NUM_MODULI; k++) {
        Field F(PACKMAT_M64, MODULI[k], 0);
        for (size_t r = 0; r < nd; r++)
            for (size_t c = 0; c < nd; c++) {
                snprintf(where, sizeof(where), "whole: n = %llu, %u x %u",
                         (unsigned long long)MODULI[k], m64_dims[r],
                         m64_dims[c]);
                test_whole(F.f, m64_dims[r], m64_dims[c]);
                test_rows(F.f, m64_dims[r], m64_dims[c]);
                test_cols(F.f, m64_dims[r], m64_dims[c]);
                test_copies(F.f, m64_dims[r], m64_dims[c]);
            }
        for (size_t l = 0; l < sizeof(m64_lens) / sizeof(m64_lens[0]); l++)
            test_vectors(F.f, m64_lens[l]);
        for (size_t x = 0; x < nd; x++)
            for (size_t y = 0; y < nd; y++)
                for (size_t z = 0; z < nd; z++)
                    test_product(F.f, m64_dims[x], m64_dims[y], m64_dims[z]);
        for (size_t w = 0; w < 4; w++)
            for (size_t x = 0; x < 4; x++)
                for (size_t y = 0; y < 4; y++)
                    for (size_t z = 0; z < 4; z++)
                        test_kronecker(F.f, ka[w], ka[x], ka[y], ka[z]);
        test_long_sums(F.f);
    }

    // narrow kinds: rows per word change at ncols cpw/2 and cpw/2 + 1
    const uint32_t narrow_rows[] = { 0, 1, 2, 3, 5 };
    const uint32_t narrow_cols[] = { 0, 1, 2, 3, 4, 5, 8, 9, 17 };
    const uint32_t narrow_lens[] = { 0, 1, 2, 3, 5, 7, 8, 9, 17, 70 };
    const uint32_t narrow_dims[] = { 0, 1, 2, 3, 5, 9 };
    for (size_t k = 0; k < NUM_NARROW; k++) {
        Field F(NARROW[k].kind, NARROW[k].n, 0);
        for (size_t r = 0; r < sizeof(narrow_rows) / sizeof(narrow_rows[0]);
             r++)
            for (size_t c = 0;
                 c < sizeof(narrow_cols) / sizeof(narrow_cols[0]); c++) {
                snprintf(where, sizeof(where),
                         "whole: kind %d, n = %llu, %u x %u", NARROW[k].kind,
                         (unsigned long long)NARROW[k].n, narrow_rows[r],
                         narrow_cols[c]);
                test_whole(F.f, narrow_rows[r], narrow_cols[c]);
                test_rows(F.f, narrow_rows[r], narrow_cols[c]);
                test_cols(F.f, narrow_rows[r], narrow_cols[c]);
                test_copies(F.f, narrow_rows[r], narrow_cols[c]);
            }
        for (size_t l = 0; l < sizeof(narrow_lens) / sizeof(narrow_lens[0]);
             l++)
            test_vectors(F.f, narrow_lens[l]);
        const size_t nnd = sizeof(narrow_dims) / sizeof(narrow_dims[0]);
        for (size_t x = 0; x < nnd; x++)
            for (size_t y = 0; y < nnd; y++)
                for (size_t z = 0; z < nnd; z++)
                    test_product(F.f, narrow_dims[x], narrow_dims[y],
                                 narrow_dims[z]);
        for (size_t w = 0; w < 4; w++)
            for (size_t x = 0; x < 4; x++)
                for (size_t y = 0; y < 4; y++)
                    for (size_t z = 0; z < 4; z++)
                        test_kronecker(F.f, ka[w], ka[x], ka[y], ka[z]);
        test_long_sums(F.f);
    }

    // PK: words change at 16/17 and 32/33 columns; products from 12 rows
    // and columns on take M8's lanes
    const uint32_t pk_cols[] = { 6, 15, 16, 31, 32, 33 };
    const uint32_t pk_lens[] = { 15, 16, 31, 32, 33, 200, 1000 };
    const uint32_t pk_dims[] = { 0, 1, 2, 9, 12, 16, 17, 33 };
    for (uint64_t p = 5; p <= 7; p += 2) {
        Field F(PACKMAT_PK, p, 0);
        for (uint32_t r : narrow_rows)
            for (uint32_t c : pk_cols) {
                snprintf(where, sizeof(where), "whole: PK, n = %llu, %u x %u",
                         (unsigned long long)p, r, c);
                test_whole(F.f, r, c);
                test_rows(F.f, r, c);
                test_cols(F.f, r, c);
                test_copies(F.f, r, c);
            }
        for (uint32_t l : pk_lens)
            test_vectors(F.f, l);
        for (uint32_t x : pk_dims)
            for (uint32_t y : pk_dims)
                for (uint32_t z : pk_dims)
                    test_product(F.f, x, y, z);
        test_product(F.f, 200, 201, 202);
    }

    // GF3: rows per unit change at ncols 32/33, units at 64/65
    const uint32_t gf3_cols[] = { 0,  1,  2,  3,  5,  8,  9,  21,
                                  22, 31, 32, 33, 63, 64, 65, 129 };
    const uint32_t gf3_lens[] = { 0,  1,  2,  3,   5,   31,   32,  33,
                                  63, 64, 65, 129, 200, 1000, 5000 };
    const uint32_t gf3_dims[] = { 0, 1, 2, 5, 9, 32, 33, 64, 65 };
    {
        Field F(PACKMAT_GF3, 3, 0);
        for (uint32_t r : narrow_rows)
            for (uint32_t c : gf3_cols) {
                snprintf(where, sizeof(where), "whole: GF3, %u x %u", r, c);
                test_whole(F.f, r, c);
                test_rows(F.f, r, c);
                test_cols(F.f, r, c);
                test_copies(F.f, r, c);
            }
        for (uint32_t r : { 64u, 65u, 129u })
            for (uint32_t c : { 7u, 33u, 64u, 130u }) {
                snprintf(where, sizeof(where), "whole: GF3, %u x %u", r, c);
                test_whole(F.f, r, c);
                test_rows(F.f, r, c);
                test_cols(F.f, r, c);
                test_copies(F.f, r, c);
            }
        for (uint32_t l : gf3_lens)
            test_vectors(F.f, l);
        for (uint32_t x : gf3_dims)
            for (uint32_t y : gf3_dims)
                for (uint32_t z : gf3_dims)
                    test_product(F.f, x, y, z);
        test_product(F.f, 200, 201, 202);
        test_product(F.f, 3, 9000, 70);
        for (size_t w = 0; w < 4; w++)
            for (size_t x = 0; x < 4; x++)
                for (size_t y = 0; y < 8; y++)
                    for (size_t z = 0; z < 8; z++)
                        test_kronecker(F.f, ka[w], ka[x], kb[y], kb[z]);
        test_long_sums(F.f);
    }

    test_gf2_transposes();
    test_gf2_products();
    test_narrow_transposes();
    test_narrow_products();
    test_sparse_vec_muls();
    test_sparse_polls();
    test_sparse_route_polls();
    test_m8_scalars();
    test_m4rm_products();
    test_mul_scratch();
    test_m64_products();
    test_m64_split_carry();
    test_m64_scratch_used();
    test_m64_huge_k();
    test_interrupts();
    test_lane_polls();
    test_m4rm_interrupts();
    test_poll_spacing();
    test_huge_vector();
}
