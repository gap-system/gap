/****************************************************************************
**
**  This file is part of GAP, a system for computational discrete algebra.
**
**  Copyright of GAP belongs to its developers, whose names are too numerous
**  to list here. Please refer to the COPYRIGHT file for details.
**
**  SPDX-License-Identifier: GPL-2.0-or-later
**
**  Unit tests of the elimination routines of packmat.h and of the prime
**  flag of contexts, against a reference elimination with the core's pivot
**  rule. Inverses by Fermat, determinants of small matrices by Laplace
**  expansion, and T * A = M by ref::product check it independently. The
**  GF2 elimination of gf2.cc is also compared with the generic code of
**  echelon.cc, which ops.h declares, word for word.
*/

#include "common.h"

#include <stdlib.h>

#include "../ops.h"
#include "../pk.h"

using std::vector;

namespace {

// 13 primes from 2 to 2^64 - 59, at the boundaries of the M64 code paths
// clang-format off
const uint64_t PRIMES[] = {
    2, 3, 5, 7, 257, 65521, 65537,
    (1ull << 31) - 1,
    (1ull << 32) + 15,
    (1ull << 61) - 1,
    TWO63 - 25,          // largest prime below 2^63: Shoup
    TWO63 + 29,          // no Shoup
    ~0ull - 58,          // 2^64 - 59
};
// clang-format on
const size_t NUM_PRIMES = sizeof(PRIMES) / sizeof(PRIMES[0]);

size_t words(const packmat_field * f, uint32_t nrows, uint32_t ncols)
{
    return (size_t)packmat_matrix_words(f, nrows, ncols);
}

packmat_mat load(const packmat_field * f, Buf & b, const ref::Mat & m)
{
    fill(f, b, m);
    return b.view(f, m.nrows, m.ncols);
}

// b holds exactly m, its guard words are intact, and invariants hold
bool holds(const packmat_field * f, Buf & b, const ref::Mat & m)
{
    return b.same(pack_for(f, m)) && b.guards_ok() &&
           packmat_check_invariants(b.view(f, m.nrows, m.ncols));
}

/****************************************************************************
**
**  Reference
*/

uint64_t ref_pow(uint64_t n, uint64_t a, uint64_t e)
{
    uint64_t r = 1 % n;
    for (; e; e >>= 1) {
        if (e & 1)
            r = ref::mul(n, r, a);
        a = ref::mul(n, a, a);
    }
    return r;
}

// a^-1 for prime n
uint64_t ref_inv(uint64_t n, uint64_t a)
{
    return ref_pow(n, a, n - 2);
}

bool ref_is_prime(uint64_t n)
{
    if (n < 2)
        return false;
    for (uint64_t d = 2; d * d <= n; d++)
        if (n % d == 0)
            return false;
    return true;
}

struct Echelon {
    ref::Mat         m, t;
    vector<uint32_t> pivots;
    uint64_t         det;    // for square m

    Echelon(const ref::Mat & a)
        : m(a), t(ref::identity(a.nrows, a.nrows)), det(0)
    {
    }
};

void add_row(uint64_t n, ref::Mat & m, uint32_t k, uint32_t r, uint64_t s)
{
    for (uint32_t j = 0; j < m.ncols; j++)
        m.at(k, j) = ref::add(n, m.at(k, j), ref::mul(n, s, m.at(r, j)));
}

void scale_row(uint64_t n, ref::Mat & m, uint32_t r, uint64_t s)
{
    for (uint32_t j = 0; j < m.ncols; j++)
        m.at(r, j) = ref::mul(n, s, m.at(r, j));
}

// The core's rule, entry by entry
Echelon ref_echelon(uint64_t n, const ref::Mat & a, bool reduced)
{
    Echelon        e(a);
    const uint32_t nr = a.nrows, nc = a.ncols;
    uint32_t       r = 0;
    uint64_t       d = 1;
    bool           odd = false;
    for (uint32_t c = 0; c < nc && r < nr; c++) {
        uint32_t i = r;
        while (i < nr && e.m.at(i, c) == 0)
            i++;
        if (i == nr)
            continue;
        if (i != r) {
            ref::swap_rows(e.m, i, r);
            ref::swap_rows(e.t, i, r);
            odd = !odd;
        }
        const uint64_t x = e.m.at(r, c), inv = ref_inv(n, x);
        d = ref::mul(n, d, x);
        scale_row(n, e.m, r, inv);
        scale_row(n, e.t, r, inv);
        for (uint32_t k = reduced ? 0 : r + 1; k < nr; k++) {
            if (k == r || e.m.at(k, c) == 0)
                continue;
            const uint64_t s = ref::neg(n, e.m.at(k, c));
            add_row(n, e.m, k, r, s);
            add_row(n, e.t, k, r, s);
        }
        e.pivots.push_back(c);
        r++;
    }
    e.det = r < nr ? 0 : odd ? ref::neg(n, d) : d;
    return e;
}

// Laplace expansion along row 0, for small square matrices
uint64_t laplace(uint64_t n, const ref::Mat & a)
{
    const uint32_t k = a.nrows;
    if (k == 0)
        return 1 % n;
    uint64_t det = 0;
    for (uint32_t j = 0; j < k; j++) {
        if (a.at(0, j) == 0)
            continue;
        ref::Mat minor(k - 1, k - 1);
        for (uint32_t i = 1; i < k; i++)
            for (uint32_t c = 0, cc = 0; c < k; c++)
                if (c != j)
                    minor.at(i - 1, cc++) = a.at(i, c);
        const uint64_t x = ref::mul(n, a.at(0, j), laplace(n, minor));
        det = j % 2 ? ref::sub(n, det, x) : ref::add(n, det, x);
    }
    return det;
}

// Row echelon shape with the given pivots: normed pivots, zeros left of
// them and below them (with `reduced`, also above), zero rows after
bool echelon_shape(const ref::Mat &         m,
                   const vector<uint32_t> & pivots,
                   bool                     reduced)
{
    for (size_t r = 0; r < pivots.size(); r++) {
        if (r > 0 && pivots[r] <= pivots[r - 1])
            return false;
        if (m.at((uint32_t)r, pivots[r]) != 1)
            return false;
        for (uint32_t j = 0; j < pivots[r]; j++)
            if (m.at((uint32_t)r, j) != 0)
                return false;
        for (uint32_t k = 0; k < m.nrows; k++)
            if (k != r && (k > r || reduced) && m.at(k, pivots[r]) != 0)
                return false;
    }
    for (uint32_t k = (uint32_t)pivots.size(); k < m.nrows; k++)
        for (uint32_t j = 0; j < m.ncols; j++)
            if (m.at(k, j) != 0)
                return false;
    return true;
}

ref::Mat unpack(packmat_mat v)
{
    ref::Mat m(v.nrows, v.ncols);
    for (uint32_t i = 0; i < v.nrows; i++)
        for (uint32_t j = 0; j < v.ncols; j++)
            m.at(i, j) = packmat_mat_get(v, i, j);
    return m;
}

/****************************************************************************
**
**  Inputs
*/

enum {
    RANDOM,
    LOW_RANK,
    ZERO,
    IDENTITY,
    PERMUTATION,    // square only
    DEPENDENT,      // square, last row the sum of the first two
    TRIANGULAR,     // square, upper triangular
    NUM_INPUTS
};

ref::Mat input(uint64_t n, int kind, uint32_t nr, uint32_t nc)
{
    switch (kind) {
    case RANDOM:
        return random_mat(n, nr, nc);
    case LOW_RANK: {
        const uint32_t k = (nr < nc ? nr : nc) / 2;
        const ref::Mat X = random_mat(n, nr, k), Y = random_mat(n, k, nc);
        return ref::product(n, X, Y);
    }
    case ZERO:
        return ref::Mat(nr, nc);
    case IDENTITY:
        return ref::identity(nr, nc);
    case PERMUTATION: {
        vector<uint32_t> p(nr);
        for (uint32_t i = 0; i < nr; i++)
            p[i] = i;
        for (uint32_t i = nr; i > 1; i--) {
            const uint32_t j = (uint32_t)(rnd() % i);
            const uint32_t x = p[i - 1];
            p[i - 1] = p[j];
            p[j] = x;
        }
        ref::Mat m(nr, nc);
        for (uint32_t i = 0; i < nr; i++)
            m.at(i, p[i]) = 1;
        return m;
    }
    case DEPENDENT: {
        ref::Mat m = random_mat(n, nr, nc);
        if (nr >= 3)
            for (uint32_t j = 0; j < nc; j++)
                m.at(nr - 1, j) = ref::add(n, m.at(0, j), m.at(1, j));
        return m;
    }
    default: {
        ref::Mat m = random_mat(n, nr, nc);
        for (uint32_t i = 0; i < nr; i++)
            for (uint32_t j = 0; j < i && j < nc; j++)
                m.at(i, j) = 0;
        return m;
    }
    }
}

/****************************************************************************
**
**  One input: every routine against the reference
*/

void test_echelon_on(const packmat_field * f, const ref::Mat & A, int kind)
{
    const uint64_t n = f->n;
    const uint32_t nr = A.nrows, nc = A.ncols;
    snprintf(where, sizeof(where), "echelon: kind %u, n = %llu, %u x %u, %d",
             f->kind, (unsigned long long)n, nr, nc, kind);
    const bool     square = nr == nc;
    const uint32_t dmin = nr < nc ? nr : nc;

    for (int reduced = 0; reduced < 2; reduced++) {
        const Echelon e = ref_echelon(n, A, reduced);
        CHECK(echelon_shape(e.m, e.pivots, reduced));
        CHECK(ref::product(n, e.t, A).e == e.m.e);

        // with transformation, pivots, rank and determinant
        Buf              m(words(f, nr, nc)), t(words(f, nr, nr));
        packmat_mat      vm = load(f, m, A);
        packmat_mat      vt = load(f, t, ref::identity(nr, nr));
        vector<uint32_t> piv(dmin + 1, ~0u);
        uint32_t         rank = ~0u;
        uint64_t         det = ~0ull;
        const unsigned   flags = reduced ? PACKMAT_ECHELON_REDUCED : 0;
        Scratch          s(packmat_echelon_scratch(f, nr, nc));
        CHECK(packmat_echelon(vm, &vt, flags, &piv[0], &rank,
                              square ? &det : 0, s.data(), 0,
                              0) == PACKMAT_OK);
        CHECK(holds(f, m, e.m) && holds(f, t, e.t) && s.ok());
        CHECK(rank == e.pivots.size());
        CHECK(piv[dmin] == ~0u);
        for (size_t r = 0; r < e.pivots.size() && r < dmin; r++)
            CHECK(piv[r] == e.pivots[r]);
        if (square)
            CHECK(det == e.det);

        // without outputs
        Buf m2(words(f, nr, nc));
        CHECK(packmat_echelon(load(f, m2, A), 0, flags, 0, 0, 0, s.data(), 0,
                              0) == PACKMAT_OK);
        CHECK(holds(f, m2, e.m) && s.ok());

        // a transformation of other widths gets the same operations
        const uint32_t widths[] = { 1, 5, 33 };
        for (uint32_t w : widths) {
            const ref::Mat X = random_mat(n, nr, w);
            Buf            m3(words(f, nr, nc)), x(words(f, nr, w));
            packmat_mat    vx = load(f, x, X);
            CHECK(packmat_echelon(load(f, m3, A), &vx, flags, 0, 0, 0,
                                  s.data(), 0, 0) == PACKMAT_OK);
            CHECK(holds(f, m3, e.m) && holds(f, x, ref::product(n, e.t, X)));
            CHECK(s.ok());
        }

        if (!reduced)
            continue;

        // the wrappers leave a unchanged
        Buf               a(words(f, nr, nc));
        const packmat_mat va = load(f, a, A);
        Scratch           rs(packmat_rank_scratch(f, nr, nc));
        rank = ~0u;
        CHECK(packmat_rank(va, &rank, rs.data(), 0, 0) == PACKMAT_OK);
        CHECK(rank == e.pivots.size() && holds(f, a, A) && rs.ok());
        if (!square)
            continue;

        Scratch ds(packmat_determinant_scratch(f, nr));
        det = ~0ull;
        CHECK(packmat_determinant(va, &det, ds.data(), 0, 0) == PACKMAT_OK);
        CHECK(det == e.det && holds(f, a, A) && ds.ok());
        if (nr <= 5)
            CHECK(det == laplace(n, A));
        if (kind == TRIANGULAR) {
            uint64_t p = 1 % n;
            for (uint32_t i = 0; i < nr; i++)
                p = ref::mul(n, p, A.at(i, i));
            CHECK(det == p);
        }

        Scratch   is(packmat_inverse_scratch(f, nr));
        Buf       d(words(f, nr, nr));
        const int st =
            packmat_inverse(d.view(f, nr, nr), va, is.data(), 0, 0);
        CHECK(holds(f, a, A) && is.ok());
        if (rank < nr) {
            CHECK(st == PACKMAT_SINGULAR && det == 0);
            CHECK(packmat_check_invariants(d.view(f, nr, nr)) &&
                  d.guards_ok());
            continue;
        }
        CHECK(st == PACKMAT_OK && holds(f, d, e.t));
        CHECK(ref::is_identity(ref::product(n, e.t, A)));
    }
}

void test_shapes(const packmat_field * f,
                 const uint32_t *      rows,
                 size_t                nrows,
                 const uint32_t *      cols,
                 size_t                ncols)
{
    for (size_t r = 0; r < nrows; r++)
        for (size_t c = 0; c < ncols; c++)
            for (int kind = 0; kind < NUM_INPUTS; kind++) {
                if (kind >= PERMUTATION && rows[r] != cols[c])
                    continue;
                test_echelon_on(f, input(f->n, kind, rows[r], cols[c]), kind);
            }
}

/****************************************************************************
**
**  Prime flag
*/

void test_prime_flag()
{
    // composites that fool Miller-Rabin to the first bases: 3215031751 to
    // 2, 3, 5, 7; 3825123056546413051 to the primes up to 31
    // clang-format off
    const uint64_t composite[] = {
        4, 6, 9, 25, 561, 1373653, 3215031751ull, 3825123056546413051ull,
        65537ull * 65537, 4294967291ull * 4294967291ull,
        ~0ull, TWO63, (1ull << 61) + 1, 37 * 41,
    };
    const uint64_t prime[] = {
        2, 3, 37, 41, 65537, 4294967291ull, (1ull << 61) - 1,
    };
    // clang-format on
    for (uint64_t n : composite) {
        snprintf(where, sizeof(where), "prime flag, n = %llu",
                 (unsigned long long)n);
        Field F(PACKMAT_M64, n, 0);
        CHECK(F.f->prime == 0 && packmat_field_check(F.f));
    }
    for (uint64_t n : prime) {
        snprintf(where, sizeof(where), "prime flag, n = %llu",
                 (unsigned long long)n);
        Field F(PACKMAT_M64, n, 0);
        CHECK(F.f->prime == 1 && packmat_field_check(F.f));
    }
    for (size_t k = 0; k < NUM_PRIMES; k++) {
        snprintf(where, sizeof(where), "prime flag, n = %llu",
                 (unsigned long long)PRIMES[k]);
        Field F(PACKMAT_M64, PRIMES[k], 0);
        CHECK(F.f->prime == 1);
    }
    for (size_t k = 0; k < NUM_MODULI; k++) {
        const uint64_t n = MODULI[k];
        snprintf(where, sizeof(where), "prime flag, n = %llu",
                 (unsigned long long)n);
        Field F(PACKMAT_M64, n, 0);
        if (n < (1ull << 32))
            CHECK(F.f->prime == ref_is_prime(n));
    }
    for (uint64_t n = 2; n < 3000; n++) {
        snprintf(where, sizeof(where), "prime flag, n = %llu",
                 (unsigned long long)n);
        Field F(PACKMAT_M64, n, 0);
        CHECK(F.f->prime == ref_is_prime(n));
        if (n > 2) {
            Field N(packmat_choose_kind(n, 1), n, 0);
            CHECK(N.f->prime == ref_is_prime(n));
        }
    }
    for (size_t k = 0; k < NUM_NARROW; k++) {
        Field N(NARROW[k].kind, NARROW[k].n, 0);
        CHECK(N.f->prime == ref_is_prime(NARROW[k].n) &&
              packmat_field_check(N.f));
    }
    Field G(PACKMAT_GF2, 2, 0);
    CHECK(G.f->prime == 1);

    // corrupted flags
    packmat_field h = *G.f;
    h.prime = 0;
    CHECK(!packmat_field_check(&h));
    h.prime = 1;
    h.short_ops = 1;
    CHECK(!packmat_field_check(&h));
}

/****************************************************************************
**
**  Interruption: stopping at poll 1, 2, half way and the last poll
*/

struct Poller {
    unsigned calls, stop;
};

int count_poll(void * data)
{
    Poller * p = static_cast<Poller *>(data);
    p->calls++;
    return p->stop && p->calls >= p->stop;
}

enum { ECHELON, RANK, DETERMINANT, INVERSE };

// T * A = M, by the core's product
bool transforms(const packmat_field * f, Buf & t, const ref::Mat & A, Buf & m)
{
    const uint32_t nr = A.nrows, nc = A.ncols;
    Buf            a(words(f, nr, nc)), p(words(f, nr, nc));
    CHECK(mul_checked(p.view(f, nr, nc), t.view(f, nr, nr), load(f, a, A), 0,
                      0) == PACKMAT_OK);
    return packmat_equal(p.view(f, nr, nc), m.view(f, nr, nc));
}

// T * A = M for packed T, A and M
bool transforms_packed(const packmat_field * f,
                       packmat_mat           T,
                       packmat_mat           A,
                       packmat_mat           M)
{
    Buf p(words(f, A.nrows, A.ncols));
    CHECK(mul_checked(p.view(f, A.nrows, A.ncols), T, A, 0, 0) == PACKMAT_OK);
    return packmat_equal(p.view(f, A.nrows, A.ncols), M);
}

// L * U for random unitriangular L and U, by the core's product
ref::Mat nonsingular_mat(const packmat_field * f, uint32_t k)
{
    ref::Mat L = random_mat(f->n, k, k), U = random_mat(f->n, k, k);
    for (uint32_t i = 0; i < k; i++)
        for (uint32_t j = 0; j < k; j++) {
            if (j >= i)
                L.at(i, j) = i == j;
            if (j <= i)
                U.at(i, j) = i == j;
        }
    Buf l(words(f, k, k)), u(words(f, k, k)), p(words(f, k, k));
    CHECK(mul_checked(p.view(f, k, k), load(f, l, L), load(f, u, U), 0, 0) ==
          PACKMAT_OK);
    return unpack(p.view(f, k, k));
}

// Stops at polls 1, 2, half way and the last, or at every poll; with
// `low`, on an input of that rank (RANK, ECHELON), most of whose columns
// have no pivot
void test_interrupt(const packmat_field * f,
                    int                   op,
                    uint32_t              k,
                    bool                  every = false,
                    uint32_t              low = 0)
{
    snprintf(where, sizeof(where),
             "echelon interrupt: kind %u, n = %llu, "
             "op %d, %u x %u, rank %u",
             f->kind, (unsigned long long)f->n, op, k, k, low);
    ref::Mat A(0, 0);
    if (low) {
        const ref::Mat X = random_mat(f->n, k, low),
                       Y = random_mat(f->n, low, k);
        A = ref::product(f->n, X, Y);
    }
    else
        A = op == RANK || op == ECHELON ? random_mat(f->n, k, k)
                                        : nonsingular_mat(f, k);
    Buf               a(words(f, k, k)), m(words(f, k, k)), t(words(f, k, k));
    const packmat_mat va = load(f, a, A);
    size_t            bytes = packmat_rank_scratch(f, k, k);
    if (bytes < packmat_determinant_scratch(f, k))
        bytes = packmat_determinant_scratch(f, k);
    if (bytes < packmat_inverse_scratch(f, k))
        bytes = packmat_inverse_scratch(f, k);
    Scratch s(bytes);

    unsigned polls = 0;
    uint32_t rank0 = 0;
    uint64_t det0 = 0;
    const unsigned rounds = 5;
    for (unsigned round = 0; round < (every && round ? polls + 1 : rounds);
         round++) {
        const unsigned stops[] = { 0, 1, 2, polls / 2, polls };
        const unsigned stop = every ? round : stops[round];
        Poller         p = { 0, stop };
        packmat_mat    vm = load(f, m, A);
        packmat_mat    vt = load(f, t, ref::identity(k, k));
        uint32_t       rank = 0;
        uint64_t       det = 0;
        int            st;
        switch (op) {
        case ECHELON:
            st = packmat_echelon(vm, &vt, PACKMAT_ECHELON_REDUCED, 0, &rank,
                                 &det, s.data(), count_poll, &p);
            break;
        case RANK:
            st = packmat_rank(va, &rank, s.data(), count_poll, &p);
            break;
        case DETERMINANT:
            st = packmat_determinant(va, &det, s.data(), count_poll, &p);
            break;
        default:
            st = packmat_inverse(vt, va, s.data(), count_poll, &p);
        }
        CHECK(holds(f, a, A) && m.guards_ok() && t.guards_ok() && s.ok());
        CHECK(packmat_check_invariants(vm) && packmat_check_invariants(vt));
        if (op == ECHELON)
            CHECK(transforms(f, t, A, m));
        if (round == 0) {
            polls = p.calls;
            rank0 = rank;
            det0 = det;
            CHECK(st == PACKMAT_OK && polls >= 4);
            if (op == INVERSE) {
                Buf q(words(f, k, k));
                CHECK(mul_checked(q.view(f, k, k), vt, va, 0, 0) ==
                      PACKMAT_OK);
                CHECK(packmat_is_identity(q.view(f, k, k)));
            }
            continue;
        }
        CHECK(st == PACKMAT_INTERRUPTED && p.calls == stop);
    }

    // the results without polls
    uint32_t rank = 0;
    uint64_t det = 0;
    CHECK(packmat_rank(va, &rank, s.data(), 0, 0) == PACKMAT_OK);
    CHECK(packmat_determinant(va, &det, s.data(), 0, 0) == PACKMAT_OK);
    if (op == ECHELON || op == RANK)
        CHECK(rank == rank0);
    if (op == ECHELON || op == DETERMINANT)
        CHECK(det == det0);
}

/****************************************************************************
**
**  Poll counts. The core counts the words of each row operation and the
**  entries each pivot search reads, 1 + the rows searched, and polls after
**  every 2^16 of them; inputs without row operations pin the searches.
*/

// Polls after work items of `ticks` words each
unsigned polls_of(const vector<uint64_t> & ticks)
{
    const uint64_t POLL_WORK = 1ull << 16;
    uint64_t       work = 0;
    unsigned       polls = 0;
    for (uint64_t w : ticks) {
        work += w;
        if (work >= POLL_WORK) {
            work = 0;
            polls++;
        }
    }
    return polls;
}

// Words of a row operation on ncols cells
uint64_t row_words(const packmat_field * f, uint32_t ncols)
{
    return 1 + (uint64_t)ncols * f->bits / 64;
}

// packmat_rank, packmat_determinant and packmat_inverse, or with
// `generic` the generic code of echelon.cc on a copy, as they call it
int rank_of(bool         generic,
            packmat_mat  a,
            uint32_t *   rank,
            void *       scratch,
            packmat_poll poll,
            void *       data)
{
    if (!generic)
        return packmat_rank(a, rank, scratch, poll, data);
    Buf c(words(a.f, a.nrows, a.ncols));
    packmat_copy(c.view(a.f, a.nrows, a.ncols), a);
    return packmat::generic_echelon(c.view(a.f, a.nrows, a.ncols), 0, 0, 0,
                                    rank, 0, 0, poll, data);
}

int det_of(bool         generic,
           packmat_mat  a,
           uint64_t *   det,
           void *       scratch,
           packmat_poll poll,
           void *       data)
{
    if (!generic)
        return packmat_determinant(a, det, scratch, poll, data);
    Buf c(words(a.f, a.nrows, a.ncols));
    packmat_copy(c.view(a.f, a.nrows, a.ncols), a);
    const int st = packmat::generic_echelon(c.view(a.f, a.nrows, a.ncols), 0,
                                            packmat::ECHELON_STOP_SINGULAR, 0,
                                            0, det, 0, poll, data);
    if (st != PACKMAT_SINGULAR)
        return st;
    *det = 0;
    return PACKMAT_OK;
}

int inverse_of(bool         generic,
               packmat_mat  d,
               packmat_mat  a,
               void *       scratch,
               packmat_poll poll,
               void *       data)
{
    if (!generic)
        return packmat_inverse(d, a, scratch, poll, data);
    vector<uint32_t> perm(a.nrows + 1);
    packmat_copy(d, a);
    return packmat::generic_invert(d, &perm[0], 0, poll, data);
}

int echelon_of(bool          generic,
               packmat_mat   m,
               packmat_mat * t,
               unsigned      flags,
               uint32_t *    pivots,
               uint32_t *    rank,
               uint64_t *    det,
               void *        scratch,
               packmat_poll  poll,
               void *        data)
{
    return generic ? packmat::generic_echelon(m, t, flags, pivots, rank, det,
                                              0, poll, data)
                   : packmat_echelon(m, t, flags, pivots, rank, det, scratch,
                                     poll, data);
}

// The generic code's poll counts, called directly if `generic`, else
// through packmat.h, whose kinds count their own from some size on
// (test_lanes.cc, test_wide.cc, test_gf2_poll_counts)
void test_poll_counts(const packmat_field * f, uint32_t n, bool generic)
{
    snprintf(where, sizeof(where),
             "echelon poll counts: kind %u, n = %llu, %u x %u", f->kind,
             (unsigned long long)f->n, n, n);
    Buf     a(words(f, n, n)), t(words(f, n, n)), d(words(f, n, n));
    Scratch s(packmat_rank_scratch(f, n, n));
    Poller  p = { 0, 0 };

    // zero: n searches of n rows each; the determinant stops after the
    // first
    const ref::Mat   Z(n, n);
    vector<uint64_t> ticks(n, 1 + n);
    uint32_t         rank = ~0u;
    uint64_t         det = ~0ull;
    CHECK(rank_of(generic, load(f, a, Z), &rank, s.data(), count_poll, &p) ==
          PACKMAT_OK);
    CHECK(rank == 0 && p.calls == polls_of(ticks) && p.calls > 0);
    p.calls = 0;
    CHECK(det_of(generic, load(f, a, Z), &det, s.data(), count_poll, &p) ==
          PACKMAT_OK);
    CHECK(det == 0 && p.calls == 0);

    // identity: the search for pivot k reads one entry of n - k rows, and
    // no row operations follow
    const ref::Mat I = ref::identity(n, n);
    ticks.clear();
    for (uint32_t k = 0; k < n; k++)
        ticks.push_back(1 + n - k);
    p.calls = 0;
    CHECK(rank_of(generic, load(f, a, I), &rank, s.data(), count_poll, &p) ==
          PACKMAT_OK);
    CHECK(rank == n && p.calls == polls_of(ticks) && p.calls > 0);
    p.calls = 0;
    CHECK(inverse_of(generic, d.view(f, n, n), load(f, a, I), s.data(),
                     count_poll, &p) == PACKMAT_OK);
    CHECK(holds(f, d, I) && p.calls == polls_of(ticks));

    // ones in column 0: n - 1 row operations, on t too if given, then
    // n - 1 searches of n - 1 rows
    ref::Mat C(n, n);
    for (uint32_t i = 0; i < n; i++)
        C.at(i, 0) = 1;
    for (int witht = 0; witht < 2; witht++) {
        const uint64_t w = row_words(f, n) + (witht ? row_words(f, n) : 0);
        ticks.assign(1, 1 + n);
        ticks.insert(ticks.end(), n - 1, w);
        ticks.insert(ticks.end(), n - 1, n);
        packmat_mat vt = load(f, t, I);
        p.calls = 0;
        CHECK(echelon_of(generic, load(f, a, C), witht ? &vt : 0,
                         PACKMAT_ECHELON_REDUCED, 0, &rank, 0, s.data(),
                         count_poll, &p) == PACKMAT_OK);
        CHECK(rank == 1 && p.calls == polls_of(ticks) && p.calls > 0);
    }
}

/****************************************************************************
**
**  GF2: the elimination of gf2.cc against the generic code of echelon.cc,
**  on the same inputs, word for word
*/

enum {
    G_RANDOM,
    G_LOW_RANK,
    G_ZERO,
    G_IDENTITY,
    G_PERMUTATION,    // rows of the identity, permuted
    G_TRIANGULAR,     // random, zero below the diagonal
    G_GAPS,           // random, a third of the columns copy the previous one
    G_LEADING,        // random right of 70 zero columns
    G_SPARSE,         // entries 1 with probability 1/64
    G_DUPLICATES,     // random, a third of the rows copy an earlier one
    NUM_GF2_INPUTS
};

// m = a GF2 input of the given kind
void gf2_input(packmat_mat m, int kind)
{
    const uint32_t nr = m.nrows, nc = m.ncols;
    packmat_zero(m);
    switch (kind) {
    case G_ZERO:
        return;
    case G_IDENTITY:
        packmat_identity(m);
        return;
    case G_PERMUTATION:
        packmat_identity(m);
        for (uint32_t i = nr; i > 1; i--)
            packmat_swap_rows(m, i - 1, (uint32_t)(rnd() % i));
        return;
    case G_LOW_RANK: {
        const uint32_t k = (nr < nc ? nr : nc) / 3;
        Buf            x(words(m.f, nr, k)), y(words(m.f, k, nc));
        gf2_input(x.view(m.f, nr, k), G_RANDOM);
        gf2_input(y.view(m.f, k, nc), G_RANDOM);
        CHECK(mul_checked(m, x.view(m.f, nr, k), y.view(m.f, k, nc), 0, 0) ==
              PACKMAT_OK);
        return;
    }
    default:
        break;
    }
    for (uint32_t i = 0; i < nr; i++)
        for (uint32_t j = 0; j < nc; j += 64) {
            uint64_t x = rnd();
            if (kind == G_SPARSE)
                x &= rnd() & rnd() & rnd() & rnd() & rnd();
            for (uint32_t b = 0; b < 64 && j + b < nc; b++) {
                const uint32_t c = j + b;
                if ((kind == G_TRIANGULAR && c < i) ||
                    (kind == G_LEADING && c < 70))
                    continue;
                packmat_mat_set(m, i, c, (x >> b) & 1);
            }
        }
    if (kind == G_GAPS)
        for (uint32_t c = 1; c < nc; c++)
            if (rnd() % 3 == 0)
                for (uint32_t i = 0; i < nr; i++)
                    packmat_mat_set(m, i, c, packmat_mat_get(m, i, c - 1));
    if (kind == G_DUPLICATES)
        for (uint32_t i = 1; i < nr; i++)
            if (rnd() % 3 == 0) {
                const uint32_t src = (uint32_t)(rnd() % i);
                for (uint32_t c = 0; c < nc; c++)
                    packmat_mat_set(m, i, c, packmat_mat_get(m, src, c));
            }
}

// Transformations: none, the identity, or random of width 1, 5, 33, 1100
const uint32_t T_WIDTHS[] = { 0, ~0u, 1, 5, 33, 1100 };
const size_t   NUM_T = sizeof(T_WIDTHS) / sizeof(T_WIDTHS[0]);

void gf2_against_generic(
    const packmat_field * f, uint32_t nr, uint32_t nc, int kind, size_t tvar)
{
    snprintf(where, sizeof(where),
             "GF2 against generic: %u x %u, input %d, transformation %zu", nr,
             nc, kind, tvar);
    Buf a(words(f, nr, nc));
    gf2_input(a.view(f, nr, nc), kind);
    const packmat_mat va = a.view(f, nr, nc);
    const bool        square = nr == nc;
    const uint32_t    dmin = nr < nc ? nr : nc;
    const uint32_t    tw = T_WIDTHS[tvar] == ~0u ? nr : T_WIDTHS[tvar];
    Buf               x(words(f, nr, tw));
    if (T_WIDTHS[tvar] == ~0u)
        packmat_identity(x.view(f, nr, tw));
    else
        gf2_input(x.view(f, nr, tw), G_RANDOM);

    uint32_t rank = ~0u;
    uint64_t det = ~0ull;
    for (int reduced = 0; reduced < 2; reduced++) {
        const unsigned flags = reduced ? PACKMAT_ECHELON_REDUCED : 0;
        Buf            m1(words(f, nr, nc)), m2(words(f, nr, nc));
        Buf            t1(words(f, nr, tw)), t2(words(f, nr, tw));
        packmat_mat    v1 = m1.view(f, nr, nc), v2 = m2.view(f, nr, nc);
        packmat_mat    u1 = t1.view(f, nr, tw), u2 = t2.view(f, nr, tw);
        packmat_copy(v1, va);
        packmat_copy(v2, va);
        packmat_copy(u1, x.view(f, nr, tw));
        packmat_copy(u2, x.view(f, nr, tw));
        vector<uint32_t> p1(dmin + 1, ~0u), p2(dmin + 1, ~0u);
        uint32_t         r1 = ~0u, r2 = ~0u;
        uint64_t         d1 = ~0ull, d2 = ~0ull;
        Scratch          s(packmat_echelon_scratch(f, nr, nc));
        CHECK(packmat_echelon(v1, tvar ? &u1 : 0, flags, &p1[0], &r1,
                              square ? &d1 : 0, s.data(), 0,
                              0) == PACKMAT_OK);
        CHECK(packmat::generic_echelon(v2, tvar ? &u2 : 0, flags, &p2[0], &r2,
                                       square ? &d2 : 0, 0, 0,
                                       0) == PACKMAT_OK);
        CHECK(m1.same(vector<uint64_t>(m2.data(), m2.data() + m2.words)));
        CHECK(t1.same(vector<uint64_t>(t2.data(), t2.data() + t2.words)));
        CHECK(r1 == r2 && p1 == p2 && d1 == d2);
        CHECK(s.ok() && m1.guards_ok() && t1.guards_ok());
        CHECK(packmat_check_invariants(v1) && packmat_check_invariants(u1));
        rank = r2;
        det = d2;
    }

    // rank, determinant and inverse, which leave a unchanged
    Buf      a0(words(f, nr, nc));
    uint32_t r = ~0u;
    packmat_copy(a0.view(f, nr, nc), va);
    Scratch rs(packmat_rank_scratch(f, nr, nc));
    CHECK(packmat_rank(va, &r, rs.data(), 0, 0) == PACKMAT_OK);
    CHECK(r == rank && rs.ok());
    CHECK(a.same(vector<uint64_t>(a0.data(), a0.data() + a0.words)));
    if (!square)
        return;
    uint64_t d = ~0ull;
    Scratch  ds(packmat_determinant_scratch(f, nr));
    CHECK(packmat_determinant(va, &d, ds.data(), 0, 0) == PACKMAT_OK);
    CHECK(d == det && ds.ok());
    Buf       i1(words(f, nr, nr)), i2(words(f, nr, nr));
    Scratch   is(packmat_inverse_scratch(f, nr));
    const int st1 = packmat_inverse(i1.view(f, nr, nr), va, is.data(), 0, 0);
    const int st2 = inverse_of(true, i2.view(f, nr, nr), va, 0, 0, 0);
    CHECK(st1 == st2 && st1 == (det ? PACKMAT_OK : PACKMAT_SINGULAR));
    CHECK(is.ok() && i1.guards_ok());
    CHECK(packmat_check_invariants(i1.view(f, nr, nr)));
    CHECK(a.same(vector<uint64_t>(a0.data(), a0.data() + a0.words)));
    if (st1 == PACKMAT_OK)
        CHECK(i1.same(vector<uint64_t>(i2.data(), i2.data() + i2.words)));
}

void test_gf2_against_generic()
{
    Field G(PACKMAT_GF2, 2, 0);
    // word and table boundaries; 0 and 1 in both dimensions
    const uint32_t rows[] = { 0,  1,  2,  3,  5,  8,   9,   16,  17,
                              31, 32, 33, 64, 65, 100, 129, 257, 300 };
    const uint32_t cols[] = { 0,   1,   32,  33,  34,  63,  64,
                              65,  66,  100, 127, 128, 129, 191,
                              192, 193, 255, 256, 257, 300, 1100 };
    size_t         v = 0;
    for (uint32_t nr : rows)
        for (uint32_t nc : cols)
            for (int kind = 0; kind < NUM_GF2_INPUTS; kind++)
                gf2_against_generic(G.f, nr, nc, kind, v++ % NUM_T);

    // larger, thin and wide shapes
    const uint32_t big[][2] = {
        { 1000, 1000 }, { 600, 1300 }, { 1300, 600 },
        { 3000, 40 },   { 40, 3000 },  { 2049, 2049 }
    };
    for (const uint32_t * sh : big)
        for (int kind = 0; kind < NUM_GF2_INPUTS; kind++)
            gf2_against_generic(G.f, sh[0], sh[1], kind,
                                kind % 2 ? 1 : v++ % NUM_T);
}

/****************************************************************************
**
**  GF2: interrupts at every poll
*/

// Checks the state after the elimination of nonsingular A into M and X,
// with X0 the transformation before: X = M A^-1 X0
bool transforms_x(const packmat_field * f,
                  packmat_mat           A,
                  packmat_mat           M,
                  packmat_mat           X0,
                  packmat_mat           X)
{
    const uint32_t n = A.nrows, w = X0.ncols;
    Buf            inv(words(f, n, n)), e(words(f, n, n)), y(words(f, n, w));
    Scratch        is(packmat_inverse_scratch(f, n));
    CHECK(packmat_inverse(inv.view(f, n, n), A, is.data(), 0, 0) ==
          PACKMAT_OK);
    CHECK(mul_checked(e.view(f, n, n), M, inv.view(f, n, n), 0, 0) ==
          PACKMAT_OK);
    CHECK(mul_checked(y.view(f, n, w), e.view(f, n, n), X0, 0, 0) ==
          PACKMAT_OK);
    return packmat_equal(y.view(f, n, w), X);
}

// Stops op at every poll: the status, exactly that many polls, valid
// results, and the transformation for packmat_echelon: T A = M if T starts
// as the identity (tw = ~0), else X = M A^-1 X0 for nonsingular A
void gf2_every_poll(const packmat_field * f,
                    int                   op,
                    uint32_t              nr,
                    uint32_t              nc,
                    uint32_t              tw,
                    int                   reduced,
                    int                   kind)
{
    snprintf(where, sizeof(where),
             "GF2 every poll: op %d, %u x %u, transformation %u, reduced %d, "
             "input %d",
             op, nr, nc, tw, reduced, kind);
    Buf a(words(f, nr, nc));
    if (kind < 0) {
        load(f, a, nonsingular_mat(f, nr));
    }
    else
        gf2_input(a.view(f, nr, nc), kind);
    const packmat_mat va = a.view(f, nr, nc);
    const bool        ident = tw == ~0u;
    const uint32_t    w = ident ? nr : tw;
    Buf x0(words(f, nr, w)), m(words(f, nr, nc)), t(words(f, nr, w));
    if (ident)
        packmat_identity(x0.view(f, nr, w));
    else
        gf2_input(x0.view(f, nr, w), G_RANDOM);
    size_t bytes = packmat_echelon_scratch(f, nr, nc);
    if (bytes < packmat_rank_scratch(f, nr, nc))
        bytes = packmat_rank_scratch(f, nr, nc);
    if (nr == nc && bytes < packmat_determinant_scratch(f, nr))
        bytes = packmat_determinant_scratch(f, nr);
    if (nr == nc && bytes < packmat_inverse_scratch(f, nr))
        bytes = packmat_inverse_scratch(f, nr);
    Scratch s(bytes);

    unsigned polls = 0;
    for (unsigned stop = 0; stop == 0 || stop <= polls; stop++) {
        Poller      p = { 0, stop };
        packmat_mat vm = m.view(f, nr, nc), vt = t.view(f, nr, w);
        packmat_copy(vm, va);
        packmat_copy(vt, x0.view(f, nr, w));
        uint32_t rank = 0;
        uint64_t det = 0;
        int      st;
        switch (op) {
        case ECHELON:
            st = packmat_echelon(vm, &vt,
                                 reduced ? PACKMAT_ECHELON_REDUCED : 0, 0,
                                 &rank, 0, s.data(), count_poll, &p);
            CHECK(ident ? transforms_packed(f, vt, va, vm)
                        : transforms_x(f, va, vm, x0.view(f, nr, w), vt));
            break;
        case RANK:
            st = packmat_rank(va, &rank, s.data(), count_poll, &p);
            break;
        case DETERMINANT:
            st = packmat_determinant(va, &det, s.data(), count_poll, &p);
            break;
        default:
            st = packmat_inverse(vm, va, s.data(), count_poll, &p);
        }
        CHECK(s.ok() && m.guards_ok() && t.guards_ok() && a.guards_ok());
        CHECK(packmat_check_invariants(vm) && packmat_check_invariants(vt));
        if (stop == 0) {
            polls = p.calls;
            // these runs poll at most 68 times; a broken kernel may poll
            // thousands, each a rerun here
            CHECK(st == PACKMAT_OK && polls >= 3 && polls <= 200);
            if (polls > 200)
                break;
            continue;
        }
        CHECK(st == PACKMAT_INTERRUPTED && p.calls == stop);
    }
}

/****************************************************************************
**
**  GF2 poll counts. gf2.cc counts 1 for each window it reads, plus 1 for
**  each pivot of the block that a search reduces it by; the words of each
**  row operation; kb * W for copying the q rows of a slice, and again for
**  writing them back in the reduced form; W << bits per table, 1 + tables
**  * W per row it updates, and 1 per row that needs no table, W words per
**  slice.
*/

// Words per slice of the rows from word lo of a row of `stride` words,
// with the slice of word lo last
vector<uint32_t> slices(uint32_t stride, uint32_t lo, uint32_t W)
{
    vector<uint32_t> s;
    for (uint32_t s0 = lo + W; s0 < stride; s0 += W)
        s.push_back(stride - s0 < W ? stride - s0 : W);
    s.push_back(stride - lo < W ? stride - lo : W);
    return s;
}

void test_gf2_poll_counts()
{
    // the plan for 4000 rows: 7 bits, 56 pivots per block, 16 words
    const uint32_t        n = 4000, block = 56, W = 16;
    const uint32_t        sw = (n + 63) / 64;
    Field                 G(PACKMAT_GF2, 2, 0);
    const packmat_field * f = G.f;
    snprintf(where, sizeof(where), "GF2 poll counts, %u x %u", n, n);
    Buf      a(words(f, n, n)), t(words(f, n, n)), d(words(f, n, n));
    Scratch  s(packmat_rank_scratch(f, n, n) > packmat_inverse_scratch(f, n)
                   ? packmat_rank_scratch(f, n, n)
                   : packmat_inverse_scratch(f, n));
    Poller   p = { 0, 0 };
    uint32_t rank = ~0u;
    uint64_t det = ~0ull;
    vector<uint64_t> ticks;
    // the copy of rank, determinant and inverse: a poll per 2^16 words, on
    // a count of its own
    const unsigned cp = (unsigned)(words(f, n, n) >> 16);
    CHECK(cp == 3);

    // zero: one search of n rows per window of 64 columns; the
    // determinant stops after the first
    const packmat_mat z = a.view(f, n, n);
    packmat_zero(z);
    CHECK(packmat_rank(z, &rank, s.data(), count_poll, &p) == PACKMAT_OK);
    ticks.assign((size_t)sw * n, 1);
    CHECK(rank == 0 && p.calls == cp + polls_of(ticks) && p.calls == 6);
    p.calls = 0;
    CHECK(packmat_determinant(z, &det, s.data(), count_poll, &p) ==
          PACKMAT_OK);
    CHECK(det == 0 && p.calls == cp);

    // identity: block r finds pivot j in the first window it reads, reduced
    // by j pivots, and then reads those of the rows below for its tables,
    // which none needs; the inverse also those of the rows above
    const packmat_mat id = a.view(f, n, n);
    packmat_identity(id);
    ticks.clear();
    for (uint32_t r = 0; r < n; r += block) {
        const uint32_t kb = n - r < block ? n - r : block;
        for (uint32_t j = 0; j < kb; j++)
            ticks.push_back(j == 0 ? 1 : 1 + j);
        ticks.insert(ticks.end(), n - r - kb, 1);
    }
    p.calls = 0;
    CHECK(packmat_rank(id, &rank, s.data(), count_poll, &p) == PACKMAT_OK);
    CHECK(rank == n && p.calls == cp + polls_of(ticks) && p.calls == 6);
    ticks.clear();
    for (uint32_t r = 0; r < n; r += block) {
        const uint32_t kb = n - r < block ? n - r : block;
        for (uint32_t j = 0; j < kb; j++)
            ticks.push_back(1 + j);
        ticks.insert(ticks.end(), n - kb, 1);
    }
    p.calls = 0;
    CHECK(packmat_inverse(d.view(f, n, n), id, s.data(), count_poll, &p) ==
          PACKMAT_OK);
    CHECK(holds(f, d, ref::identity(n, n)) &&
          p.calls == cp + polls_of(ticks) && p.calls == 9);

    // ones in column 0, reduced: the first pivot, the search for one in
    // column 1 over n - 1 rows, one window that needs the table; then per
    // slice, t first, the q row copied out and back, the table of one bit
    // and n - 1 rows; then a search of n - 1 rows per window from column 2
    // on
    ref::Mat C(n, n);
    for (uint32_t i = 0; i < n; i++)
        C.at(i, 0) = 1;
    for (int witht = 0; witht < 2; witht++) {
        ticks.assign(1, 1);
        ticks.insert(ticks.end(), n - 1, 2);
        ticks.push_back(1);
        vector<uint32_t> ws = slices(sw, 0, W);
        if (witht) {
            const vector<uint32_t> tw = { 16, 16, 16, 15 };
            ws.insert(ws.begin(), tw.begin(), tw.end());
        }
        for (uint32_t w : ws) {
            ticks.insert(ticks.end(), 2, w);
            ticks.push_back(2 * w);
            ticks.insert(ticks.end(), n - 1, 1 + w);
        }
        ticks.insert(ticks.end(), (size_t)((n - 2 + 63) / 64) * (n - 1), 1);
        packmat_mat vt = load(f, t, ref::identity(n, n));
        p.calls = 0;
        CHECK(packmat_echelon(load(f, a, C), witht ? &vt : 0,
                              PACKMAT_ECHELON_REDUCED, 0, &rank, 0, s.data(),
                              count_poll, &p) == PACKMAT_OK);
        CHECK(rank == 1 && p.calls == polls_of(ticks));
        CHECK(p.calls == (witht ? 12u : 8u));
    }

    // the permutation that swaps rows 2j and 2j + 1, its own inverse: the
    // pivot of column c + l is row c + l + 1, two windows reduced by l
    // pivots and a swap, that of column c + l + 1 the next row; no row needs
    // a table; then the swaps, between two transpositions of 63 x 64 / 2
    // pairs of blocks
    const packmat_mat sw2 = a.view(f, n, n);
    packmat_zero(sw2);
    for (uint32_t i = 0; i < n; i++)
        packmat_mat_set(sw2, i, i ^ 1, 1);
    ticks.clear();
    for (uint32_t c = 0; c < n; c += block) {
        const uint32_t kb = n - c < block ? n - c : block;
        for (uint32_t l = 0; l < kb; l += 2) {
            ticks.insert(ticks.end(), 2, 1 + l);
            ticks.push_back(sw);
            ticks.push_back(2 + l);
        }
        ticks.insert(ticks.end(), n - kb, 1);
    }
    ticks.insert(ticks.end(), sw * (sw + 1) / 2, 128);
    ticks.insert(ticks.end(), n / 2, sw);
    ticks.insert(ticks.end(), sw * (sw + 1) / 2, 128);
    p.calls = 0;
    CHECK(packmat_inverse(d.view(f, n, n), sw2, s.data(), count_poll, &p) ==
          PACKMAT_OK);
    CHECK(packmat_equal(d.view(f, n, n), sw2));
    CHECK(p.calls == cp + polls_of(ticks) && p.calls == 21);

    // columns 2j and 2j + 1 equal e_j, for 1000 x 1000: a block per pivot
    // row j, which reads its own window, those of the rows below for the
    // next column, reduced by the pivot, which has no pivot and is skipped,
    // and again for the tables, which no row needs; the determinant stops
    // at column 1
    const uint32_t    m = 1000;
    const packmat_mat pairs = a.view(f, m, m);
    packmat_zero(pairs);
    for (uint32_t j = 0; j < m / 2; j++) {
        packmat_mat_set(pairs, j, 2 * j, 1);
        packmat_mat_set(pairs, j, 2 * j + 1, 1);
    }
    ticks.clear();
    for (uint32_t j = 0; j < m / 2; j++) {
        ticks.push_back(1);
        ticks.insert(ticks.end(), m - j - 1, 2);
        ticks.insert(ticks.end(), m - j - 1, 1);
    }
    p.calls = 0;
    CHECK(packmat_rank(pairs, &rank, s.data(), count_poll, &p) == PACKMAT_OK);
    CHECK(rank == m / 2 && p.calls == polls_of(ticks) && p.calls == 17);
    p.calls = 0;
    CHECK(packmat_determinant(pairs, &det, s.data(), count_poll, &p) ==
          PACKMAT_OK);
    CHECK(det == 0 && p.calls == 0);
}

// Fixed GF2 inputs, from a PRNG of their own so that other tests do not
// shift them: rows [0, dense) random, the others zero
void fixed_input(packmat_mat m, uint32_t dense, uint64_t seed)
{
    uint64_t x = seed;
    packmat_zero(m);
    for (uint32_t i = 0; i < dense; i++)
        for (uint32_t j = 0; j < m.ncols; j++) {
            x = x * 6364136223846793005ull + 1442695040888963407ull;
            packmat_mat_set(m, i, j, x >> 63);
        }
}

// Poll counts of inputs whose ticks have no simple formula, as gf2.cc
// counts them: they pin the ticks of swaps, row additions, back
// substitution, tables, rows that skip a table, lanes, Gauss-Jordan in the
// pivot rows of an inverse, and transposition, and the skips over columns
// without pivot and over rows whose window misses a block
void test_gf2_poll_literals()
{
    Field                 G(PACKMAT_GF2, 2, 0);
    const packmat_field * f = G.f;
    Poller                p = { 0, 0 };
    uint32_t              rank = 0;

    // rank 200 of 3000 rows, 2800 of them zero: the tables of 8000
    // columns, and rows that skip them
    {
        snprintf(where, sizeof(where), "GF2 poll literals, sparse rows");
        Buf     a(words(f, 3000, 8000));
        Scratch s(packmat_rank_scratch(f, 3000, 8000));
        fixed_input(a.view(f, 3000, 8000), 200, 1);
        CHECK(packmat_rank(a.view(f, 3000, 8000), &rank, s.data(), count_poll,
                           &p) == PACKMAT_OK);
        // 5 of them in the copy of 375,000 words
        CHECK(rank == 200 && p.calls == 34);
    }

    // the reversed identity of 4000: a swap per pivot
    {
        snprintf(where, sizeof(where), "GF2 poll literals, reversal");
        const uint32_t n = 4000;
        Buf            a(words(f, n, n));
        Scratch        s(packmat_echelon_scratch(f, n, n));
        packmat_mat    v = a.view(f, n, n);
        packmat_zero(v);
        for (uint32_t i = 0; i < n; i++)
            packmat_mat_set(v, i, n - 1 - i, 1);
        p.calls = 0;
        CHECK(packmat_echelon(v, 0, 0, 0, &rank, 0, s.data(), count_poll,
                              &p) == PACKMAT_OK);
        CHECK(rank == n && p.calls == 1728);
    }

    // reduced echelon forms of a random 1000 x 1000 matrix, with a
    // transformation of 5 columns (lanes) and of 1000
    for (uint32_t tw : { 5u, 1000u }) {
        snprintf(where, sizeof(where), "GF2 poll literals, reduced, t %u",
                 tw);
        const uint32_t n = 1000;
        Buf            a(words(f, n, n)), t(words(f, n, tw));
        Scratch        s(packmat_echelon_scratch(f, n, n));
        fixed_input(a.view(f, n, n), n, 2);
        fixed_input(t.view(f, n, tw), n, 3);
        packmat_mat vt = t.view(f, n, tw);
        p.calls = 0;
        CHECK(packmat_echelon(a.view(f, n, n), &vt, PACKMAT_ECHELON_REDUCED,
                              0, &rank, 0, s.data(), count_poll,
                              &p) == PACKMAT_OK);
        CHECK(rank == n && p.calls == (tw == 5 ? 27u : 66u));
    }

    // entries only in every 40th column, 4000 x 4000: the windows at a
    // block's start skip the columns without pivot up to the next
    // nonzero one
    {
        snprintf(where, sizeof(where), "GF2 poll literals, sparse columns");
        const uint32_t n = 4000;
        Buf            a(words(f, n, n));
        Scratch        s(packmat_rank_scratch(f, n, n));
        packmat_mat    v = a.view(f, n, n);
        uint64_t       x = 5;
        packmat_zero(v);
        for (uint32_t i = 0; i < n; i++)
            for (uint32_t j = 0; j < n; j += 40) {
                x = x * 6364136223846793005ull + 1442695040888963407ull;
                packmat_mat_set(v, i, j, x >> 63);
            }
        p.calls = 0;
        CHECK(packmat_rank(v, &rank, s.data(), count_poll, &p) == PACKMAT_OK);
        // 3 of them in the copy of 252,000 words
        CHECK(rank == 100 && p.calls == 134);
    }

    // a staircase of 4000 x 4000: row i leads in the i-th column that is
    // not 7 mod 8, random right of it but in those columns; the last row
    // random. Rows with bits right of a block but none in it skip the
    // tables.
    {
        snprintf(where, sizeof(where), "GF2 poll literals, staircase");
        const uint32_t n = 4000;
        Buf            a(words(f, n, n));
        Scratch        s(packmat_rank_scratch(f, n, n));
        packmat_mat    v = a.view(f, n, n);
        uint64_t       x = 6;
        packmat_zero(v);
        for (uint32_t i = 0, c = 0; i < n; i++, c++) {
            if (c % 8 == 7)
                c++;
            const bool last = i + 1 == n || c >= n;
            if (!last)
                packmat_mat_set(v, i, c, 1);
            for (uint32_t j = last ? 0 : c + 1; j < n; j++) {
                x = x * 6364136223846793005ull + 1442695040888963407ull;
                if (j % 8 != 7)
                    packmat_mat_set(v, last ? n - 1 : i, j, x >> 63);
            }
            if (last)
                break;
        }
        p.calls = 0;
        CHECK(packmat_rank(v, &rank, s.data(), count_poll, &p) == PACKMAT_OK);
        // 3 of them in the copy
        CHECK(rank == 3500 && p.calls == 242);
    }

    // the identity of 4000 with a last row of ones, and a transformation of
    // 5 columns, whose tables are one word per entry
    {
        snprintf(where, sizeof(where), "GF2 poll literals, lanes");
        const uint32_t n = 4000, tw = 5;
        Buf            a(words(f, n, n)), t(words(f, n, tw));
        Scratch        s(packmat_echelon_scratch(f, n, n));
        packmat_mat    v = a.view(f, n, n), vt = t.view(f, n, tw);
        uint64_t       x = 7;
        packmat_identity(v);
        for (uint32_t j = 0; j + 1 < n; j++)
            packmat_mat_set(v, n - 1, j, 1);
        for (uint32_t i = 0; i < n; i++)
            for (uint32_t j = 0; j < tw; j++) {
                x = x * 6364136223846793005ull + 1442695040888963407ull;
                packmat_mat_set(vt, i, j, x >> 63);
            }
        p.calls = 0;
        CHECK(packmat_echelon(v, &vt, 0, 0, &rank, 0, s.data(), count_poll,
                              &p) == PACKMAT_OK);
        CHECK(rank == n && p.calls == 52);
    }

    // reduced form of 4000 x 4000, block diagonal with random upper
    // unitriangular blocks of 56: no row needs a table, but the pivot rows
    // of each block are back substituted and written back
    {
        snprintf(where, sizeof(where), "GF2 poll literals, diagonal blocks");
        const uint32_t n = 4000;
        Buf            a(words(f, n, n));
        Scratch        s(packmat_echelon_scratch(f, n, n));
        packmat_mat    v = a.view(f, n, n);
        uint64_t       x = 8;
        packmat_identity(v);
        for (uint32_t i = 0; i < n; i++)
            for (uint32_t j = i + 1; j < n && j / 56 == i / 56; j++) {
                x = x * 6364136223846793005ull + 1442695040888963407ull;
                packmat_mat_set(v, i, j, x >> 63);
            }
        p.calls = 0;
        CHECK(packmat_echelon(v, 0, PACKMAT_ECHELON_REDUCED, 0, &rank, 0,
                              s.data(), count_poll, &p) == PACKMAT_OK);
        CHECK(rank == n && packmat_is_identity(v) && p.calls == 37);
    }

    // the inverse of a random 1000 x 1000 matrix
    {
        snprintf(where, sizeof(where), "GF2 poll literals, inverse");
        const uint32_t n = 1000;
        Buf            a(words(f, n, n)), d(words(f, n, n));
        Scratch        s(packmat_inverse_scratch(f, n));
        uint32_t       seed = 4;
        uint64_t       det = 0;
        Scratch        ds(packmat_determinant_scratch(f, n));
        do {
            fixed_input(a.view(f, n, n), n, seed++);
            CHECK(packmat_determinant(a.view(f, n, n), &det, ds.data(), 0,
                                      0) == PACKMAT_OK);
        } while (det == 0 && seed < 20);
        p.calls = 0;
        CHECK(packmat_inverse(d.view(f, n, n), a.view(f, n, n), s.data(),
                              count_poll, &p) == PACKMAT_OK);
        CHECK(seed == 5 && p.calls == 44);
    }
}

void test_gf2_interrupts()
{
    Field                 G(PACKMAT_GF2, 2, 0);
    const packmat_field * f = G.f;
    for (int reduced = 0; reduced < 2; reduced++) {
        gf2_every_poll(f, ECHELON, 700, 700, ~0u, reduced, G_RANDOM);
        gf2_every_poll(f, ECHELON, 400, 1200, ~0u, reduced, G_GAPS);
        gf2_every_poll(f, ECHELON, 1500, 300, ~0u, reduced, G_LOW_RANK);
        gf2_every_poll(f, ECHELON, 600, 600, 5, reduced, -1);
        gf2_every_poll(f, ECHELON, 600, 600, 1100, reduced, -1);
    }
    gf2_every_poll(f, RANK, 1000, 1000, 0, 0, G_RANDOM);
    gf2_every_poll(f, RANK, 2000, 500, 0, 0, G_DUPLICATES);
    gf2_every_poll(f, DETERMINANT, 1000, 1000, 0, 0, -1);
    gf2_every_poll(f, INVERSE, 1000, 1000, 0, 0, -1);
    gf2_every_poll(f, INVERSE, 1000, 1000, 0, 0, G_PERMUTATION);
}

}    // namespace

// packmat.h's bounds on the scratch: packmat_echelon at most 256 KiB,
// rank and determinant a copy plus that, the inverse n indices plus that
// The bytes of the copy that rank takes: PK and GF3 copy rows a word or
// unit each, but a^T when a's rows share words or units and a^T's do not
static uint64_t
rank_copy(int kind, const packmat_field * f, uint32_t r, uint32_t c)
{
    if (kind != PACKMAT_PK && kind != PACKMAT_GF3)
        return packmat_matrix_words(f, r, c) * 8;
    const uint32_t cpw = kind == PACKMAT_PK ? 16 : 64;
    if (c > 0 && c <= cpw / 2 && r > cpw / 2) {
        const uint32_t t = r;
        r = c;
        c = t;
    }
    const uint64_t unit = kind == PACKMAT_PK ? 8 : 16;
    return (uint64_t)r * ((c + (uint64_t)cpw - 1) / cpw) * unit;
}

// Queries where 32-bit size_t wraps: the copy in 64 bits, or SIZE_MAX
static void test_scratch_wrap()
{
    const KindModulus kinds[] = { { PACKMAT_PK, 5 }, { PACKMAT_GF3, 3 } };
    const uint32_t    rows[] = { 1u << 28, 1u << 29, 0xffffffffu };
    const uint32_t    cols[] = { 1, 8, 20, 32, 33, 1000 };
    const uint64_t    most = (uint64_t)256 << 10;
    for (const KindModulus & q : kinds) {
        Field F(q.kind, q.n, 0);
        snprintf(where, sizeof(where), "scratch wrap: kind %d", q.kind);
        for (uint32_t r : rows)
            for (uint32_t c : cols) {
                const uint64_t copy = rank_copy(q.kind, F.f, r, c);
                const uint64_t got = packmat_rank_scratch(F.f, r, c);
                CHECK(copy > SIZE_MAX ? got == SIZE_MAX
                                      : got >= copy && got <= copy + most);
            }
        // 2^32 - 1 indices of 4 bytes, rounded to words
        const uint64_t perm = 0x400000000ull;
        CHECK(packmat_inverse_scratch(F.f, 0xffffffffu) >=
              (perm > SIZE_MAX ? SIZE_MAX : perm));
    }
}

void test_scratch_bounds()
{
    const KindModulus kinds[] = { { PACKMAT_GF2, 2 },
                                  { PACKMAT_M8, 3 },
                                  { PACKMAT_M8, 251 },
                                  { PACKMAT_M16, 65521 },
                                  { PACKMAT_M32, 2147483659ull },
                                  { PACKMAT_M64, (1ull << 61) - 1 },
                                  { PACKMAT_M64, ~0ull - 58 },
                                  { PACKMAT_PK, 5 },
                                  { PACKMAT_PK, 7 },
                                  { PACKMAT_GF3, 3 } };
    const uint32_t    dims[] = { 0,    1,    2,     8,        9,      12,
                                 16,   17,   20,    32,       33,     40,
                                 64,   100,  128,   200,      509,    1000,
                                 2000, 5000, 10000, 1u << 17, 1000000 };
    const size_t      most = (size_t)256 << 10;
    for (const KindModulus & q : kinds) {
        Field F(q.kind, q.n, 0);
        snprintf(where, sizeof(where), "scratch bounds: kind %d, n = %llu",
                 q.kind, (unsigned long long)q.n);
        for (uint32_t r : dims)
            for (uint32_t c : dims) {
                // beyond size_t on 32-bit builds: test_scratch_wrap
                const uint64_t copy = rank_copy(q.kind, F.f, r, c);
                if (copy + most > SIZE_MAX)
                    continue;
                CHECK(packmat_echelon_scratch(F.f, r, c) <= most);
                CHECK(packmat_rank_scratch(F.f, r, c) <= copy + most);
                CHECK(packmat_rank_scratch(F.f, r, c) >= copy);
                if (r != c)
                    continue;
                CHECK(packmat_determinant_scratch(F.f, r) <= copy + most);
                const size_t perm = ((size_t)r * 4 + 7) / 8 * 8;
                const size_t ic =
                    q.kind == PACKMAT_PK && r <= 8     ? (size_t)r * 8
                    : q.kind == PACKMAT_GF3 && r <= 32 ? (size_t)r * 16
                                                       : 0;
                CHECK(packmat_inverse_scratch(F.f, r) <= perm + ic + most);
            }
    }
}

// A fixed input over p, from a generator of its own: rank r < min, or
// random (r = 0)
void pk_fixed(packmat_mat m, uint64_t seed, uint32_t r)
{
    uint64_t       x = seed;
    const uint64_t p = m.f->n;
    packmat_zero(m);
    for (uint32_t i = 0; i < m.nrows; i++)
        for (uint32_t j = 0; j < m.ncols; j++) {
            x = x * 6364136223846793005ull + 1442695040888963407ull;
            if (r == 0 || i < r)
                packmat_mat_set(m, i, j, (x >> 33) % p);
        }
    // rows from r on are sums of two earlier ones
    for (uint32_t i = r ? r : m.nrows; i < m.nrows; i++)
        for (uint32_t j = 0; j < m.ncols; j++)
            packmat_mat_set(m, i, j,
                            (packmat_mat_get(m, i % r, j) +
                             packmat_mat_get(m, (i * 7 + 3) % r, j)) %
                                p);
}

// Polls after ticks of words, as Poll counts them
struct PollCount {
    uint64_t work;
    unsigned polls;

    void tick(uint64_t w)
    {
        work += w;
        if (work >= (1ull << 16)) {
            work = 0;
            polls++;
        }
    }

    // n ticks of 1 word
    void ones(uint64_t n)
    {
        work += n;
        polls += (unsigned)(work >> 16);
        work &= 0xffff;
    }

    // a copy of w words, ticked by 2^16 words
    void copy(uint64_t w)
    {
        for (; w > (1u << 16); w -= 1u << 16)
            tick(1u << 16);
        tick(w);
    }
};

// Pivot rows per table of the PK elimination, by the rows to update
unsigned pk_table_bits(uint64_t p, uint64_t rows)
{
    if (p == 5)
        return rows < 20 ? 1 : rows < 400 ? 2 : 3;
    return rows < 40 ? 1 : rows < 2000 ? 2 : 3;
}

// Pivot rows per table of the GF3 elimination, by the rows to update
unsigned gf3_table_bits(uint64_t, uint64_t rows)
{
    return rows < 20 ? 1 : rows < 100 ? 2 : rows < 450 ? 3 : 4;
}

// The kind's parameters of pkelim.cc for rank: cells per unit, words per
// unit, tables per block, the most words and rows the narrow code takes,
// pivot rows per table
struct ElimKind {
    uint64_t p;
    uint32_t cpw, unit, tables;
    uint64_t narrow_words, narrow_rows;
    unsigned (*bits)(uint64_t p, uint64_t rows);
};

ElimKind pk_kind(uint64_t p)
{
    return ElimKind{ p, 16, 1, 2, 4, ~0ull, pk_table_bits };
}

const ElimKind GF3_KIND = { 3, 64, 2, 3, 2, 56, gf3_table_bits };

// Polls of packmat_rank over PK or GF3 on [D; 0], D = diag(1 + c mod (p -
// 1)) of nc columns, nr >= nc rows, from the ticks of pkelim.cc: the copy;
// per pivot its search (1 row), its scaling unless d = 1, and in the
// narrow code its table and 1 for each row below; per block of the tables
// code its tables and 1 for each row below in each slice, the window's last
unsigned diag_rank_polls(const ElimKind & K, uint32_t nr, uint32_t nc)
{
    const uint64_t p = K.p;
    const uint64_t s = K.unit * ((nc + K.cpw - 1) / K.cpw);
    PollCount      q = { 0, 0 };
    q.copy(nr * s);
    if (s <= K.narrow_words && nr < K.narrow_rows) {
        for (uint32_t c = 0; c < nc; c++) {
            const uint64_t lo = K.unit * (c / K.cpw);
            q.tick(1);
            if (c % (p - 1) != 0)
                q.tick(s - lo);
            q.tick(p * (s - lo));
            q.ones(nr - c - 1);
        }
        return q.polls;
    }
    const unsigned L = K.bits(p, nr), g = K.tables;
    uint64_t       pL = 1;
    for (unsigned t = 0; t < L; t++)
        pL *= p;
    const uint64_t most = (256 << 10) / 8, e = g * pL;
    const uint64_t tab =
        e * s <= most ? e * s : most / e / K.unit * K.unit * e;
    for (uint32_t c0 = 0; c0 < nc;) {
        unsigned l = K.bits(p, nr - c0);
        l = l < L ? l : L;
        const uint32_t b = nc - c0 < g * l ? nc - c0 : g * l;
        const uint64_t lo = K.unit * (c0 / K.cpw);
        for (uint32_t x = 0; x < b; x++) {
            q.tick(1);
            if ((c0 + x) % (p - 1) != 0)
                q.tick(s - lo);
        }
        uint64_t pl = 1;
        for (unsigned t = 0; t < l; t++)
            pl *= p;
        const uint64_t cnt = (b + l - 1) / l;
        const uint64_t sl = tab / (cnt * pl) / K.unit * K.unit;
        const uint64_t ww = s - lo < sl ? s - lo : sl;
        // the slices after the window, then the window
        for (uint64_t o = lo + ww; o < s; o += sl) {
            q.tick(cnt * pl * (s - o < sl ? s - o : sl));
            q.ones(nr - c0 - b);
        }
        q.tick(cnt * pl * ww);
        q.ones(nr - c0 - b);
        c0 += b;
    }
    return q.polls;
}

// Poll counts of the PK elimination on fixed inputs, by every route: rank
// of rows that share words on the transpose, the narrow code on rows of
// one and of two words, the tables, the inverse through M8 cells,
// packmat_echelon with a transformation; the copies' ticks carry into the
// elimination. Then a stop at the first poll, which for copies of 2^16
// words or more is the copy's (1100000 x 1: the transpose's).
void test_pk_poll_literals()
{
    struct Case {
        int      op;
        uint32_t nr, nc, rank;
        unsigned polls[2];    // p = 5, 7
    };
    const Case cases[] = {
        { RANK, 30000, 8, 0, { 2, 2 } },
        { RANK, 20000, 20, 0, { 10, 10 } },
        { DETERMINANT, 300, 300, 0, { 5, 5 } },
        { RANK, 300, 300, 200, { 4, 4 } },
        { INVERSE, 170, 170, 0, { 9, 9 } },
        { INVERSE, 299, 299, 0, { 14, 15 } },
        { ECHELON, 200, 300, 0, { 9, 10 } },
        { ECHELON, 300, 200, 150, { 9, 9 } },
        { RANK, 1100000, 1, 0, { 5, 7 } },
        { RANK, 33000, 17, 0, { 16, 16 } },
        { RANK, 4100, 257, 0, { 52, 54 } },
        { RANK, 3800, 257, 0, { 49, 51 } },
        { DETERMINANT, 1024, 1024, 0, { 138, 186 } },
        { INVERSE, 1024, 1024, 0, { 384, 536 } },
    };
    for (uint64_t p = 5; p <= 7; p += 2) {
        Field                 F(PACKMAT_PK, p, 0);
        const packmat_field * f = F.f;
        for (const Case & c : cases) {
            snprintf(where, sizeof(where),
                     "PK poll literals: p = %llu, op %d, %u x %u, rank %u",
                     (unsigned long long)p, c.op, c.nr, c.nc, c.rank);
            // m and t only where the case uses them: t of 1100000 x 1100000
            // would take 605 GB
            Buf a(words(f, c.nr, c.nc)),
                m(c.op == ECHELON ? words(f, c.nr, c.nc) : 0),
                t(c.op == ECHELON || c.op == INVERSE ? words(f, c.nr, c.nr)
                                                     : 0);
            const packmat_mat va = a.view(f, c.nr, c.nc);
            pk_fixed(va, 18 + c.nr + c.nc, c.rank);
            if (c.op == INVERSE) {
                // L U, unitriangular factors from the fixed entries
                Buf         l(words(f, c.nr, c.nr)), u(words(f, c.nr, c.nr));
                packmat_mat vl = l.view(f, c.nr, c.nr),
                            vu = u.view(f, c.nr, c.nr);
                packmat_zero(vl);
                packmat_zero(vu);
                for (uint32_t i = 0; i < c.nr; i++)
                    for (uint32_t j = 0; j < c.nr; j++) {
                        const uint64_t x = packmat_mat_get(va, i, j);
                        packmat_mat_set(vl, i, j, i == j ? 1 : i > j ? x : 0);
                        packmat_mat_set(vu, i, j, i == j ? 1 : i < j ? x : 0);
                    }
                CHECK(mul_checked(va, vl, vu, 0, 0) == PACKMAT_OK);
            }
            size_t bytes =
                c.op == RANK          ? packmat_rank_scratch(f, c.nr, c.nc)
                : c.op == DETERMINANT ? packmat_determinant_scratch(f, c.nr)
                : c.op == INVERSE     ? packmat_inverse_scratch(f, c.nr)
                                  : packmat_echelon_scratch(f, c.nr, c.nc);
            for (unsigned stop = 0; stop < 2; stop++) {
                Scratch  s(bytes);
                Poller   pl = { 0, stop };
                uint32_t rank = 0;
                uint64_t det = 0;
                int      st;
                if (c.op == RANK)
                    st = packmat_rank(va, &rank, s.data(), count_poll, &pl);
                else if (c.op == DETERMINANT)
                    st = packmat_determinant(va, &det, s.data(), count_poll,
                                             &pl);
                else if (c.op == INVERSE)
                    st = packmat_inverse(t.view(f, c.nr, c.nr), va, s.data(),
                                         count_poll, &pl);
                else {
                    packmat_mat vm = m.view(f, c.nr, c.nc),
                                vt = t.view(f, c.nr, c.nr);
                    packmat_copy(vm, va);
                    packmat_identity(vt);
                    st = packmat_echelon(vm, &vt, PACKMAT_ECHELON_REDUCED, 0,
                                         &rank, 0, s.data(), count_poll, &pl);
                }
                CHECK(s.ok());
                if (stop == 0) {
                    CHECK(st == PACKMAT_OK);
                    CHECK(pl.calls == c.polls[p == 7]);
                }
                else
                    CHECK(st == PACKMAT_INTERRUPTED && pl.calls == 1);
            }
        }
    }
}

// Poll counts of the PK rank on [D; 0], against pk_diag_rank_polls: rows
// that add nothing tick 1, so the zero rows are most of the work; in the
// narrow code at 985 rows a poll falls within the pivots' tables
void test_pk_sparse_polls()
{
    const uint32_t shapes[][2] = { { 985, 64 },
                                   { 20000, 100 },
                                   { 3000, 2200 } };
    for (uint64_t p = 5; p <= 7; p += 2) {
        Field                 F(PACKMAT_PK, p, 0);
        const packmat_field * f = F.f;
        for (const uint32_t * x : shapes) {
            const uint32_t nr = x[0], nc = x[1];
            snprintf(where, sizeof(where),
                     "PK sparse polls: p = %llu, %u x %u",
                     (unsigned long long)p, nr, nc);
            Buf               a(words(f, nr, nc));
            const packmat_mat va = a.view(f, nr, nc);
            packmat_zero(va);
            for (uint32_t c = 0; c < nc; c++)
                packmat_mat_set(va, c, c, 1 + c % (p - 1));
            Scratch  s(packmat_rank_scratch(f, nr, nc));
            Poller   pl = { 0, 0 };
            uint32_t rank = 0;
            CHECK(packmat_rank(va, &rank, s.data(), count_poll, &pl) ==
                  PACKMAT_OK);
            CHECK(rank == nc && s.ok());
            CHECK(pl.calls == diag_rank_polls(pk_kind(p), nr, nc));
        }
    }
}

// Poll counts of the GF3 elimination on fixed inputs: rank of rows that
// share units on the transpose, the tables on rows of one unit and of
// more, the narrow code on many rows of one unit (by pk_elim_override), the
// inverse, packmat_echelon with a transformation; then a stop at the first
// poll, which for copies of 2^16 words or more is the copy's (2200000 x 1:
// the transpose's)
void test_gf3_poll_literals()
{
    struct Case {
        int      op;
        uint32_t nr, nc, rank;
        unsigned polls;
        bool     narrow;
    };
    const Case cases[] = {
        { RANK, 40000, 20, 0, 4, false },
        { RANK, 40000, 64, 0, 66, true },
        { RANK, 300, 300, 200, 1, false },
        { DETERMINANT, 600, 600, 0, 13, false },
        { INVERSE, 299, 299, 0, 4, false },
        { INVERSE, 1500, 1500, 0, 438, false },
        { ECHELON, 200, 300, 0, 3, false },
        { ECHELON, 300, 200, 150, 3, false },
        { RANK, 70000, 20, 0, 8, false },
        { RANK, 33000, 65, 0, 36, false },
        { RANK, 2200000, 1, 0, 3, false },
        { DETERMINANT, 1500, 1500, 0, 160, false },
    };
    Field                 F(PACKMAT_GF3, 3, 0);
    const packmat_field * f = F.f;
    for (const Case & c : cases) {
        snprintf(where, sizeof(where),
                 "GF3 poll literals: op %d, %u x %u, rank %u, narrow %d",
                 c.op, c.nr, c.nc, c.rank, c.narrow);
        packmat::pk_elim_override[2] = c.narrow ? 3 : 0;
        Buf a(words(f, c.nr, c.nc)),
            m(c.op == ECHELON ? words(f, c.nr, c.nc) : 0),
            t(c.op == ECHELON || c.op == INVERSE ? words(f, c.nr, c.nr) : 0);
        const packmat_mat va = a.view(f, c.nr, c.nc);
        pk_fixed(va, 19 + c.nr + c.nc, c.rank);
        if (c.op == INVERSE) {
            Buf         l(words(f, c.nr, c.nr)), u(words(f, c.nr, c.nr));
            packmat_mat vl = l.view(f, c.nr, c.nr),
                        vu = u.view(f, c.nr, c.nr);
            packmat_zero(vl);
            packmat_zero(vu);
            for (uint32_t i = 0; i < c.nr; i++)
                for (uint32_t j = 0; j < c.nr; j++) {
                    const uint64_t x = packmat_mat_get(va, i, j);
                    packmat_mat_set(vl, i, j, i == j ? 1 : i > j ? x : 0);
                    packmat_mat_set(vu, i, j, i == j ? 1 : i < j ? x : 0);
                }
            CHECK(mul_checked(va, vl, vu, 0, 0) == PACKMAT_OK);
        }
        size_t bytes =
            c.op == RANK          ? packmat_rank_scratch(f, c.nr, c.nc)
            : c.op == DETERMINANT ? packmat_determinant_scratch(f, c.nr)
            : c.op == INVERSE     ? packmat_inverse_scratch(f, c.nr)
                                  : packmat_echelon_scratch(f, c.nr, c.nc);
        for (unsigned stop = 0; stop < 2; stop++) {
            Scratch  s(bytes);
            Poller   pl = { 0, stop };
            uint32_t rank = 0;
            uint64_t det = 0;
            int      st;
            if (c.op == RANK)
                st = packmat_rank(va, &rank, s.data(), count_poll, &pl);
            else if (c.op == DETERMINANT)
                st = packmat_determinant(va, &det, s.data(), count_poll, &pl);
            else if (c.op == INVERSE)
                st = packmat_inverse(t.view(f, c.nr, c.nr), va, s.data(),
                                     count_poll, &pl);
            else {
                packmat_mat vm = m.view(f, c.nr, c.nc),
                            vt = t.view(f, c.nr, c.nr);
                packmat_copy(vm, va);
                packmat_identity(vt);
                st = packmat_echelon(vm, &vt, PACKMAT_ECHELON_REDUCED, 0,
                                     &rank, 0, s.data(), count_poll, &pl);
            }
            CHECK(s.ok());
            if (stop == 0) {
                CHECK(st == PACKMAT_OK);
                if (getenv("GF3_POLLS"))
                    fprintf(stderr, "%s: %u polls\n", where, pl.calls);
                CHECK(pl.calls == c.polls);
            }
            else
                CHECK(st == PACKMAT_INTERRUPTED && pl.calls == 1);
        }
    }
    packmat::pk_elim_override[2] = 0;
}

// The same for GF3: the narrow code on 55 rows of one unit, the tables on
// 56; then one slice and several
void test_gf3_sparse_polls()
{
    const uint32_t        shapes[][2] = { { 55, 50 },    { 56, 50 },
                                          { 20000, 64 }, { 20000, 129 },
                                          { 4000, 600 }, { 2500, 2200 } };
    Field                 F(PACKMAT_GF3, 3, 0);
    const packmat_field * f = F.f;
    for (const uint32_t * x : shapes) {
        const uint32_t nr = x[0], nc = x[1];
        snprintf(where, sizeof(where), "GF3 sparse polls: %u x %u", nr, nc);
        Buf               a(words(f, nr, nc));
        const packmat_mat va = a.view(f, nr, nc);
        packmat_zero(va);
        for (uint32_t c = 0; c < nc; c++)
            packmat_mat_set(va, c, c, 1 + c % 2);
        Scratch  s(packmat_rank_scratch(f, nr, nc));
        Poller   pl = { 0, 0 };
        uint32_t rank = 0;
        CHECK(packmat_rank(va, &rank, s.data(), count_poll, &pl) ==
              PACKMAT_OK);
        CHECK(rank == nc && s.ok());
        CHECK(pl.calls == diag_rank_polls(GF3_KIND, nr, nc));
    }
}

/****************************************************************************
**
**  Polls of copies and column swaps. A copy of W words polls about W / 2^16
**  times, and so do the inverse's column swaps by the cells they move.
**  The inputs make the phases visible to the poll callback: the rank of
**  the identity changes no row of its working copy, so a poll that sees
**  less than the whole copy there comes from the copy; the inverse of the
**  involution J that swaps columns 2j and 2j + 1 copies J, eliminates it to
**  the identity and swaps the columns back to J; the elimination only adds
**  diagonal pairs, so a poll that sees fewer than an earlier one comes from
**  the swaps.
*/

namespace {

struct Watch {
    packmat_mat      m;         // the copy's target
    const uint64_t * src;       // the copy's source, of m's layout
    vector<uint64_t> before;    // the target before the call
    bool             pairs;     // watch the inverse of J
    unsigned         calls, stop;
    bool             copied;    // a poll saw more than a partial copy
    uint32_t         most;      // most diagonal pairs a poll saw
    vector<unsigned> copy_polls, swap_polls;

    Watch(packmat_mat t, const uint64_t * a, bool p)
        : m(t), src(a),
          before(t.w, t.w + packmat_matrix_words(t.f, t.nrows, t.ncols)),
          pairs(p), calls(0), stop(0), copied(false), most(0)
    {
    }
};

// Pairs 2j, 2j + 1 of m with ones at both diagonal places
uint32_t diagonal_pairs(packmat_mat m)
{
    uint32_t c = 0;
    for (uint32_t i = 0; i + 1 < m.nrows; i += 2)
        c += packmat_mat_get(m, i, i) == 1 &&
             packmat_mat_get(m, i + 1, i + 1) == 1;
    return c;
}

// A poll is in the copy while the target is a prefix of the source and
// its old content
int watch_poll(void * data)
{
    Watch * w = static_cast<Watch *>(data);
    w->calls++;
    if (!w->copied) {
        const size_t W = w->before.size();
        size_t       k = 0;
        while (k < W && w->m.w[k] == w->src[k])
            k++;
        if (k < W && memcmp(w->m.w + k, &w->before[k],
                            (W - k) * sizeof(uint64_t)) == 0)
            w->copy_polls.push_back(w->calls);
        else
            w->copied = true;
    }
    if (w->pairs && w->copied) {
        const uint32_t d = diagonal_pairs(w->m);
        if (d < w->most)
            w->swap_polls.push_back(w->calls);
        if (d > w->most)
            w->most = d;
    }
    return w->stop && w->calls >= w->stop;
}

}    // namespace

void test_copy_swap_polls(const packmat_field * f,
                          uint32_t              nr,
                          uint32_t              ni,
                          unsigned              min_swaps)
{
    snprintf(where, sizeof(where),
             "copy and swap polls: kind %u, n = %llu, rank %u, inverse %u",
             f->kind, (unsigned long long)f->n, nr, ni);

    // rank of the identity: the copy is the scratch's first words
    {
        const size_t      W = words(f, nr, nr);
        Buf               a(W);
        const packmat_mat va = a.view(f, nr, nr);
        packmat_identity(va);
        Scratch s(packmat_rank_scratch(f, nr, nr));
        Watch   w(
            packmat_mat_view(f, static_cast<uint64_t *>(s.data()), nr, nr),
            a.data(), false);
        uint32_t rank = 0;
        CHECK(packmat_rank(va, &rank, s.data(), watch_poll, &w) ==
              PACKMAT_OK);
        CHECK(rank == nr && s.ok() && w.copied);
        if (w.copy_polls.size() + 1 < W >> 16)
            fprintf(stderr, "%s: rank: %u polls in the copy of %u words\n",
                    where, (unsigned)w.copy_polls.size(), (unsigned)W);
        CHECK(w.copy_polls.size() + 1 >= W >> 16);
        for (unsigned k : w.copy_polls) {
            Watch q(w.m, a.data(), false);
            q.stop = k;
            q.copied = true;
            CHECK(packmat_rank(va, &rank, s.data(), watch_poll, &q) ==
                  PACKMAT_INTERRUPTED);
            CHECK(q.calls == k && s.ok());
        }

        // the determinant copies as rank does
        Scratch sd(packmat_determinant_scratch(f, nr));
        Watch   wd(
            packmat_mat_view(f, static_cast<uint64_t *>(sd.data()), nr, nr),
            a.data(), false);
        uint64_t det = 0;
        CHECK(packmat_determinant(va, &det, sd.data(), watch_poll, &wd) ==
              PACKMAT_OK);
        CHECK(det == 1 && sd.ok() && wd.copy_polls.size() + 1 >= W >> 16);
        for (unsigned k : wd.copy_polls) {
            Watch q(wd.m, a.data(), false);
            q.stop = k;
            q.copied = true;
            CHECK(packmat_determinant(va, &det, sd.data(), watch_poll, &q) ==
                  PACKMAT_INTERRUPTED);
            CHECK(q.calls == k && sd.ok());
        }
    }

    // inverse of J: the copy into dst, then the column swaps of ni / 2
    // pairs
    {
        const size_t      W = words(f, ni, ni);
        Buf               a(W), d(W);
        const packmat_mat va = a.view(f, ni, ni), vd = d.view(f, ni, ni);
        packmat_zero(va);
        for (uint32_t j = 0; j + 1 < ni; j += 2) {
            packmat_mat_set(va, j, j + 1, 1);
            packmat_mat_set(va, j + 1, j, 1);
        }
        Scratch s(packmat_inverse_scratch(f, ni));
        Watch   w(vd, a.data(), true);
        CHECK(packmat_inverse(vd, va, s.data(), watch_poll, &w) ==
              PACKMAT_OK);
        CHECK(packmat_equal(vd, va) && s.ok() && d.guards_ok());
        if (w.copy_polls.size() + 1 < W >> 16 ||
            w.swap_polls.size() < min_swaps)
            fprintf(stderr,
                    "%s: inverse: %u polls in the copy of %u words, %u in "
                    "the swaps (expected %u)\n",
                    where, (unsigned)w.copy_polls.size(), (unsigned)W,
                    (unsigned)w.swap_polls.size(), min_swaps);
        CHECK(w.copy_polls.size() + 1 >= W >> 16);
        CHECK(w.swap_polls.size() >= min_swaps);
        vector<unsigned> stops = w.copy_polls;
        stops.insert(stops.end(), w.swap_polls.begin(), w.swap_polls.end());
        for (unsigned k : stops) {
            // dst need not be initialised: a stopped copy leaves no garbage
            for (size_t x = 0; x < W; x++)
                d.data()[x] = SENTINEL;
            Watch q(vd, a.data(), false);
            q.stop = k;
            q.copied = true;
            CHECK(packmat_inverse(vd, va, s.data(), watch_poll, &q) ==
                  PACKMAT_INTERRUPTED);
            CHECK(q.calls == k && s.ok() && d.guards_ok());
            CHECK(packmat_check_invariants(vd));
        }

        // echelon.cc's row code over GF(p), which the kinds take for small
        // inverses only, on a copy of J
        if (f->kind == PACKMAT_EXT)
            return;
        packmat_copy(vd, va);
        vector<uint32_t> perm(ni);
        Watch            g(vd, a.data(), true);
        g.copied = true;
        CHECK(packmat::generic_invert(vd, &perm[0], 0, watch_poll, &g) ==
              PACKMAT_OK);
        CHECK(packmat_equal(vd, va) && g.swap_polls.size() >= min_swaps);
        for (unsigned k : g.swap_polls) {
            packmat_copy(vd, va);
            Watch q(vd, a.data(), false);
            q.stop = k;
            q.copied = true;
            CHECK(packmat::generic_invert(vd, &perm[0], 0, watch_poll, &q) ==
                  PACKMAT_INTERRUPTED);
            CHECK(q.calls == k && packmat_check_invariants(vd));
        }
    }
}

// PK's and GF3's rank of a thin matrix copies its transpose into the
// scratch: 2^18 words, by blocks, and 2^17, of one column, the identity on
// top, whose elimination leaves that copy as it is. A poll that sees it
// incomplete is in the copy: one per 2^16 words at least, and a stop at
// each.
struct ThinWatch {
    const uint64_t * t;    // the scratch
    const uint64_t * x;    // the transpose
    size_t           words;
    unsigned         calls, stop, in_copy;
};

int thin_poll(void * data)
{
    ThinWatch * w = static_cast<ThinWatch *>(data);
    w->calls++;
    if (memcmp(w->t, w->x, w->words * sizeof(uint64_t)) != 0)
        w->in_copy++;
    return w->stop && w->calls >= w->stop;
}

void test_thin_rank_polls()
{
    const struct {
        KindModulus q;
        uint32_t    nr, nc;
    } cases[] = {
        { { PACKMAT_PK, 5 }, 1u << 19, 8 },
        { { PACKMAT_PK, 5 }, 1u << 21, 1 },
        { { PACKMAT_GF3, 3 }, 1u << 19, 16 },
        { { PACKMAT_GF3, 3 }, 1u << 22, 1 },
    };
    for (const auto & c : cases) {
        Field                 F(c.q.kind, c.q.n, 1);
        const packmat_field * f = F.f;
        const uint32_t        nr = c.nr, nc = c.nc;
        snprintf(where, sizeof(where), "thin rank polls: kind %u, %u x %u",
                 f->kind, nr, nc);
        Buf               a(words(f, nr, nc)), x(words(f, nc, nr));
        const packmat_mat va = a.view(f, nr, nc);
        packmat_zero(va);
        for (uint32_t i = 0; i < nc; i++)
            packmat_mat_set(va, i, i, 1);
        packmat_transpose(x.view(f, nc, nr), va);
        Scratch   s(packmat_rank_scratch(f, nr, nc));
        ThinWatch w = { static_cast<const uint64_t *>(s.data()),
                        x.data(),
                        words(f, nc, nr),
                        0,
                        0,
                        0 };
        uint32_t  rank = 0;
        CHECK(packmat_rank(va, &rank, s.data(), thin_poll, &w) == PACKMAT_OK);
        CHECK(rank == nc && s.ok() && w.in_copy + 1 >= w.words >> 16);
        for (unsigned k = 1; k <= w.in_copy; k++) {
            ThinWatch q2 = { w.t, w.x, w.words, 0, k, 0 };
            CHECK(packmat_rank(va, &rank, s.data(), thin_poll, &q2) ==
                  PACKMAT_INTERRUPTED);
            CHECK(q2.calls == k && s.ok());
        }
    }
}

// The transposed copy's blocks and tail: thin ranks whose columns differ
// from the first only in the last row, rank 2, at row counts around the
// first multiple of the copy's block of R rows past 2^16 words, below which
// the copy has no blocks
void test_thin_rank_tails()
{
    const KindModulus kinds[] = { { PACKMAT_PK, 5 }, { PACKMAT_GF3, 3 } };
    for (const KindModulus & q : kinds) {
        Field                 F(q.kind, q.n, 1);
        const packmat_field * f = F.f;
        const uint32_t cpw = f->cpw, unit = q.kind == PACKMAT_GF3 ? 2 : 1;
        for (uint32_t nc : { 2u, 3u, 5u, cpw / 4, cpw / 2 }) {
            // pkelim.cc's block: a multiple of cpw and of a's rows per unit,
            // 1024 words of the transposition
            const uint32_t rpw = cpw / nc;
            uint32_t       step = cpw;
            while (step % rpw)
                step += cpw;
            const uint32_t R =
                (uint32_t)(1024 / (nc * (step / cpw) * unit)) * step;
            const uint32_t B = (65536 * (cpw / unit) / nc / R + 1) * R;
            for (uint32_t nr :
                 { B + 1, B + cpw / 2, B + cpw / 2 + 1, B + R - 1 }) {
                snprintf(where, sizeof(where),
                         "thin rank tails: kind %u, %u x %u, block %u",
                         f->kind, nr, nc, R);
                Buf               a(words(f, nr, nc));
                const packmat_mat va = a.view(f, nr, nc);
                packmat_zero(va);
                for (uint32_t i = 0; i < nr; i++) {
                    const uint64_t x = rnd_residue(f->n);
                    for (uint32_t j = 0; j < nc; j++)
                        packmat_mat_set(va, i, j,
                                        i + 1 < nr ? x : (x + j) % f->n);
                }
                Scratch  s(packmat_rank_scratch(f, nr, nc));
                uint32_t rank = 0;
                CHECK(packmat_rank(va, &rank, s.data(), 0, 0) == PACKMAT_OK);
                CHECK(rank == 2 && s.ok());
            }
        }
    }
}

void test_echelon()
{
    test_prime_flag();
    test_pk_poll_literals();
    test_pk_sparse_polls();
    test_gf3_sparse_polls();
    test_gf3_poll_literals();
    test_scratch_bounds();
    test_scratch_wrap();
    test_thin_rank_polls();
    test_thin_rank_tails();

    // rank on a copy of 2^18 words; the inverse at 800 swaps 400 columns of
    // 800 cells, GF2's at 2048 words of rows between two transpositions
    const KindModulus poll_kinds[] = {
        { PACKMAT_GF2, 2 },     { PACKMAT_M8, 7 },     { PACKMAT_M16, 257 },
        { PACKMAT_M32, 65537 }, { PACKMAT_M64, 1009 }, { PACKMAT_PK, 5 },
        { PACKMAT_GF3, 3 },
    };
    for (const KindModulus & q : poll_kinds) {
        Field    F(q.kind, q.n, q.n <= 65536);
        uint32_t nr = 64;
        while (packmat_matrix_words(F.f, nr, nr) < (1u << 18))
            nr += 64;
        if (q.kind == PACKMAT_GF2)
            test_copy_swap_polls(F.f, nr, 2048, 1);
        else
            test_copy_swap_polls(F.f, nr, 800, 3);
    }

    // GF2: rows per word change at ncols 21/22 and 32/33
    const uint32_t gf2_rows[] = { 0, 1, 2, 3, 4, 22, 33, 64, 65, 129 };
    const uint32_t gf2_cols[] = { 0,  1,  2,  3,  21, 22, 31,
                                  32, 33, 63, 64, 65, 129 };
    {
        Field G(PACKMAT_GF2, 2, 0);
        test_shapes(G.f, gf2_rows, sizeof(gf2_rows) / sizeof(gf2_rows[0]),
                    gf2_cols, sizeof(gf2_cols) / sizeof(gf2_cols[0]));
    }

    // M64: cpw = 1, so the shapes matter less than the moduli
    const uint32_t m64_dims[] = { 0, 1, 2, 3, 5, 8, 17 };
    const size_t   ndims = sizeof(m64_dims) / sizeof(m64_dims[0]);
    for (size_t k = 0; k < NUM_PRIMES; k++) {
        const uint64_t n = PRIMES[k];
        Field          F(PACKMAT_M64, n, n <= 65536);
        test_shapes(F.f, m64_dims, ndims, m64_dims, ndims);
        const uint32_t big[] = { 40 };
        test_shapes(F.f, big, 1, big, 1);
    }

    // narrow kinds: generic elimination on narrow rows; rows share words
    // up to cpw/2 columns
    const KindModulus narrow_primes[] = {
        { PACKMAT_M8, 3 },
        { PACKMAT_M8, 7 },
        { PACKMAT_M8, 251 },
        { PACKMAT_M16, 7 },
        { PACKMAT_M16, 257 },
        { PACKMAT_M16, 65521 },
        { PACKMAT_M32, 5 },
        { PACKMAT_M32, 65537 },
        { PACKMAT_M32, 2147483659ull },
        { PACKMAT_M32, 4294967291ull },
    };
    const uint32_t narrow_rows[] = { 0, 1, 2, 3, 5, 9, 17 };
    const uint32_t narrow_cols[] = { 0, 1, 2, 3, 4, 5, 8, 9, 17 };
    for (const KindModulus & q : narrow_primes) {
        Field F(q.kind, q.n, q.n <= 65536);
        test_shapes(F.f, narrow_rows,
                    sizeof(narrow_rows) / sizeof(narrow_rows[0]), narrow_cols,
                    sizeof(narrow_cols) / sizeof(narrow_cols[0]));
        const uint32_t big[] = { 40 };
        test_shapes(F.f, big, 1, big, 1);
    }
    // M8 and M16 eliminate in lanes (lanes.cc) from 12 rows and columns
    // on, M32 and M64 by blocks (modn.cc) from 40, the inverse from 20;
    // their poll counts are pinned in test_lanes.cc and test_wide.cc, the
    // generic code's here
    for (const KindModulus & q :
         { narrow_primes[1], narrow_primes[2], narrow_primes[4],
           narrow_primes[5], narrow_primes[8] }) {
        Field F(q.kind, q.n, 0);
        for (int op = ECHELON; op <= INVERSE; op++)
            test_interrupt(F.f, op, 200, true);
        // stops in searches that find no pivot, with none after them
        test_interrupt(F.f, ECHELON, 600, true, 20);
        test_poll_counts(F.f, 600, true);
    }

    // PK: Four Russians tables on PK words; the generic code for
    // packmat_echelon on rows that share words (up to 8 columns)
    const uint32_t pk_dims[] = { 0, 1, 2, 3, 8, 9, 11, 12, 13, 16, 17, 33 };
    const size_t   npk = sizeof(pk_dims) / sizeof(pk_dims[0]);
    for (uint64_t p = 5; p <= 7; p += 2) {
        Field F(PACKMAT_PK, p, 1);
        test_shapes(F.f, pk_dims, npk, pk_dims, npk);
        const uint32_t big[] = { 40 };
        test_shapes(F.f, big, 1, big, 1);
        // rank and determinant poll fewer times than the others
        for (int op = ECHELON; op <= INVERSE; op++)
            test_interrupt(F.f, op,
                           op == RANK || op == DETERMINANT ? 300 : 200, true);
        test_interrupt(F.f, ECHELON, 600, true, 20);
        test_interrupt(F.f, RANK, 600, true, 20);
        test_poll_counts(F.f, 600, true);
        // tables of 1 to 6 pivot rows, 1 to 4 a block
        const unsigned plans[][2] = { { 1, 1 }, { 1, 4 }, { 2, 3 },
                                      { 3, 2 }, { 4, 1 }, { 6, 4 } };
        const uint32_t dims[] = { 1, 8, 9, 17, 33, 40 };
        for (const unsigned * q : plans) {
            packmat::pk_elim_override[0] = q[0];
            packmat::pk_elim_override[1] = q[1];
            test_shapes(F.f, dims, 6, dims, 6);
            test_interrupt(F.f, ECHELON, 240, true);
            test_interrupt(F.f, INVERSE, 240, true);
        }
        packmat::pk_elim_override[0] = packmat::pk_elim_override[1] = 0;
        // the inverse through M8 cells from 65 to 175
        const uint32_t m8w[] = { 64, 65, 100, 175, 176 };
        test_shapes(F.f, m8w, 5, m8w, 5);
        test_interrupt(F.f, INVERSE, 170, true);
        // rows of up to 8 words by the narrow code, and none
        const uint32_t wide[] = { 9, 33, 64, 100, 128 };
        for (uint32_t o : { 9u, 1u }) {
            packmat::pk_elim_override[2] = o;
            test_shapes(F.f, wide, 5, wide, 5);
            for (int op = RANK; op <= INVERSE; op++)
                test_interrupt(F.f, op, 300, true);
        }
        packmat::pk_elim_override[2] = 0;
    }

    // GF3: rows share units up to 32 columns, units of 64 cells
    const uint32_t gf3_dims[] = { 0, 1, 2, 3, 8, 9, 31, 32, 33, 64, 65 };
    {
        Field F(PACKMAT_GF3, 3, 1);
        test_shapes(F.f, gf3_dims, 11, gf3_dims, 11);
        const uint32_t big[] = { 40, 129 };
        test_shapes(F.f, big, 2, big, 2);
        for (int op = ECHELON; op <= INVERSE; op++)
            test_interrupt(F.f, op,
                           op == RANK || op == DETERMINANT ? 600 : 300, true);
        test_interrupt(F.f, ECHELON, 600, true, 20);
        test_interrupt(F.f, RANK, 600, true, 20);
        test_poll_counts(F.f, 600, true);
        // tables of 1 to 6 pivot rows, 1 to 4 a block
        const unsigned plans[][2] = { { 1, 1 }, { 1, 4 }, { 2, 3 },
                                      { 3, 2 }, { 4, 1 }, { 6, 4 } };
        const uint32_t dims[] = { 1, 8, 33, 65, 129, 140 };
        for (const unsigned * q : plans) {
            packmat::pk_elim_override[0] = q[0];
            packmat::pk_elim_override[1] = q[1];
            test_shapes(F.f, dims, 6, dims, 6);
            test_interrupt(F.f, ECHELON, 300, true);
            test_interrupt(F.f, INVERSE, 300, true);
        }
        packmat::pk_elim_override[0] = packmat::pk_elim_override[1] = 0;
        // rows of up to 8 words by the narrow code, and none
        const uint32_t wide[] = { 33, 64, 65, 129, 200, 256 };
        for (uint32_t o : { 9u, 1u }) {
            packmat::pk_elim_override[2] = o;
            test_shapes(F.f, wide, 6, wide, 6);
            for (int op = RANK; op <= INVERSE; op++)
                test_interrupt(F.f, op, 600, true);
        }
        packmat::pk_elim_override[2] = 0;
    }

    Field G(PACKMAT_GF2, 2, 0), M(PACKMAT_M64, (1ull << 61) - 1, 0),
        N(PACKMAT_M64, ~0ull - 58, 0);
    for (int op = ECHELON; op <= INVERSE; op++) {
        test_interrupt(G.f, op, 600);
        test_interrupt(M.f, op, 100);
        test_interrupt(N.f, op, 100);
    }
    test_poll_counts(G.f, 1000, true);
    test_poll_counts(M.f, 600, true);
    test_poll_counts(N.f, 600, true);

    test_gf2_against_generic();
    test_gf2_interrupts();
    test_gf2_poll_counts();
    test_gf2_poll_literals();
}
