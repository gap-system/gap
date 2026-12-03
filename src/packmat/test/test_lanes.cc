/****************************************************************************
**
**  This file is part of GAP, a system for computational discrete algebra.
**
**  Copyright of GAP belongs to its developers, whose names are too numerous
**  to list here. Please refer to the COPYRIGHT file for details.
**
**  SPDX-License-Identifier: GPL-2.0-or-later
**
**  Unit tests of the lane kernels of M8 and M16 (lanes.cc): products and
**  v * M against the M64 kernels of the same modulus, and for small ones
**  against ref.h. Moduli at the boundaries of the lane plans, entries n - 1
**  with k at each lane capacity and one more or less, shapes around the
**  panel and tile edges.
*/

#include "common.h"

#include "../lanes.h"

using std::vector;

namespace {

size_t words(const packmat_field * f, uint32_t nrows, uint32_t ncols)
{
    return (size_t)packmat_matrix_words(f, nrows, ncols);
}

packmat_mat load(const packmat_field * f, Buf & b, const ref::Mat & m)
{
    fill(f, b, m);
    return b.view(f, m.nrows, m.ncols);
}

bool holds(const packmat_field * f, Buf & b, const ref::Mat & m)
{
    return b.same(ref::pack(m, f->bits)) && b.guards_ok() &&
           packmat_check_invariants(b.view(f, m.nrows, m.ncols));
}

void scramble(Buf & b)
{
    for (size_t k = 0; k < b.words; k++)
        b.data()[k] = rnd();
}

// Moduli at the plan boundaries: M8 in 16-bit lanes up to (n - 1)^2 <
// 2^12, n = 64, then 32-bit lanes; M16 in 32-bit lanes up to (n - 1)^2 <
// 2^28, n = 16384, then 64-bit lanes. Primes and composites on each side,
// the kind limits, and the two n whose lanes hold one product less on top
// of a residue: 10 (809 products, 808) and 10236 (41, 40).
// clang-format off
const KindModulus MODULI[] = {
    { PACKMAT_M8, 2 },       { PACKMAT_M8, 3 },       { PACKMAT_M8, 7 },
    { PACKMAT_M8, 17 },      { PACKMAT_M8, 61 },      { PACKMAT_M8, 64 },
    { PACKMAT_M8, 65 },      { PACKMAT_M8, 67 },      { PACKMAT_M8, 251 },
    { PACKMAT_M8, 255 },     { PACKMAT_M8, 256 },     { PACKMAT_M8, 10 },
    { PACKMAT_M16, 7 },      { PACKMAT_M16, 257 },    { PACKMAT_M16, 4093 },
    { PACKMAT_M16, 10236 },
    { PACKMAT_M16, 16381 },  { PACKMAT_M16, 16384 },  { PACKMAT_M16, 16385 },
    { PACKMAT_M16, 16411 },  { PACKMAT_M16, 65521 },  { PACKMAT_M16, 65535 },
    { PACKMAT_M16, 65536 },
};
// clang-format on
const size_t NUM_MODULI = sizeof(MODULI) / sizeof(MODULI[0]);

// The plan of lanes.h for f, and the product shapes of lanes.cc
struct Shape {
    uint32_t K, Kinit, KC, NR;
};

Shape shape_of(const packmat_field * f)
{
    const uint64_t s = f->n - 1, s2 = s * s;
    Shape          sh;
    if (f->kind == PACKMAT_M8 && s2 < (1u << 12)) {
        sh.K = (uint32_t)(0xffffu / s2);
        sh.Kinit = (uint32_t)((0xffffu - s) / s2);
        sh.KC = 1024;
        sh.NR = 32;
    }
    else if (f->kind == PACKMAT_M8 || s2 < (1u << 28)) {
        sh.K = (uint32_t)(0xffffffffu / s2);
        sh.Kinit = (uint32_t)((0xffffffffu - s) / s2);
        sh.KC = 512;
        sh.NR = 16;
    }
    else {
        sh.K = sh.Kinit = ~0u;
        sh.KC = 256;
        sh.NR = 8;
    }
    return sh;
}

/****************************************************************************
**
**  Products and v * M
*/

enum { RANDOM_ENTRIES, WORST, SPARSE };

ref::Mat entries(uint64_t n, uint32_t nr, uint32_t nc, int kind)
{
    ref::Mat m = random_mat(n, nr, nc);
    if (kind == WORST)
        m.e.assign(m.e.size(), n - 1);
    if (kind == SPARSE)
        for (size_t k = 0; k < m.e.size(); k++)
            if (rnd() % 4)
                m.e[k] = 0;
    return m;
}

// d = a * b against the M64 product, or ref.h for small ones
void product_case(
    const packmat_field * f, uint32_t m, uint32_t k, uint32_t nc, int kind)
{
    snprintf(where, sizeof(where),
             "lane product: kind %u, n = %llu, %u x %u x %u, input %d",
             f->kind, (unsigned long long)f->n, m, k, nc, kind);
    const uint64_t n = f->n;
    const ref::Mat A = entries(n, m, k, kind), B = entries(n, k, nc, kind);
    Buf            a(words(f, m, k)), b(words(f, k, nc)), d(words(f, m, nc));
    const packmat_mat va = load(f, a, A), vb = load(f, b, B);
    scramble(d);
    const int st = m == 1
                       ? vec_mul_mat_checked(d.view(f, 1, nc), va, vb, 0, 0)
                       : mul_checked(d.view(f, m, nc), va, vb, 0, 0);
    CHECK(st == PACKMAT_OK && holds(f, a, A) && holds(f, b, B));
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
    if (kind == WORST) {
        // (n - 1)^2 = 1 mod n
        bool ok = true;
        for (size_t x = 0; x < D.e.size(); x++)
            ok = ok && D.e[x] == k % n;
        CHECK(ok);
    }
}

// v * M whose second pass of 1024 rows starts from the residue n - 1 and
// adds k products (n - 1)^2: every entry n - 1 + k mod n
void residue_case(const packmat_field * f, uint32_t k)
{
    snprintf(where, sizeof(where), "lane residue: kind %u, n = %llu, k = %u",
             f->kind, (unsigned long long)f->n, k);
    const uint64_t n = f->n;
    const uint32_t rows = 1024 + k, nc = 40;
    ref::Mat       V(1, rows), M(rows, nc), D(1, nc);
    V.at(0, 0) = 1;
    for (uint32_t t = 1024; t < rows; t++)
        V.at(0, t) = n - 1;
    M.e.assign(M.e.size(), n - 1);
    D.e.assign(D.e.size(), (n - 1 + k) % n);
    Buf v(words(f, 1, rows)), m(words(f, rows, nc)), d(words(f, 1, nc));
    scramble(d);
    CHECK(vec_mul_mat_checked(d.view(f, 1, nc), load(f, v, V), load(f, m, M),
                              0, 0) == PACKMAT_OK);
    CHECK(holds(f, d, D));
}

void test_products()
{
    for (size_t q = 0; q < NUM_MODULI; q++) {
        Field                 F(MODULI[q].kind, MODULI[q].n, 0);
        const packmat_field * f = F.f;
        const Shape           sh = shape_of(f);
        const uint32_t        cpw = f->cpw;

        // panel and tile edges: k around KC, n around NR and NC = 128, m
        // around MR = 4; d's rows share words up to cpw / 2 columns, and M8
        // with 3 columns has irregular rows
        const uint32_t ks[] = { 1, 3, sh.KC - 1, sh.KC + 1 };
        const uint32_t ns[] = {
            3, 4, cpw / 2 + 1, sh.NR - 1, sh.NR + 1, 129
        };
        const uint32_t ms[] = { 4, 5, 11 };
        for (uint32_t k : ks)
            for (uint32_t nc : ns)
                for (uint32_t m : ms)
                    product_case(f, m, k, nc, (int)((k + nc + m) % 3));

        // all entries n - 1 with k around the lane capacities, blocked and
        // as v * M
        const uint32_t caps[] = { sh.K, sh.Kinit };
        for (uint32_t cap : caps)
            for (uint32_t k = cap - 1; k <= cap + 1 && k > 0 && k < 3000;
                 k++) {
                product_case(f, 5, k, 33, WORST);
                product_case(f, 1, k, 33, WORST);
            }
        product_case(f, 9, 2 * sh.KC + 5, 65, WORST);
        for (uint32_t k = sh.Kinit; k <= sh.K + 1 && k <= 1024; k++)
            residue_case(f, k);

        // thin products: fewer than 4 columns of b from 16 columns of a on
        // (columns copied 4096 cells at a time), or 2 and 3 rows of a (each
        // as v * M)
        const uint32_t thin[][3] = { { 5, 15, 3 },     { 5, 16, 3 },
                                     { 9, 4097, 2 },   { 33, 40, 1 },
                                     { 1000, 20, 3 },  { 2, 300, 33 },
                                     { 3, 1025, 70 },  { 3, 40, 3 },
                                     { 2, 9, cpw / 2 } };
        for (const uint32_t * t : thin)
            product_case(f, t[0], t[1], t[2], (int)((t[0] + t[1]) % 3));
        product_case(f, 4, 4097, 3, WORST);
        product_case(f, 3, 2100, 9, WORST);

        // v * M: passes of 1024 rows, chunks of the lanes, short rows, zero
        // entries of v skipped
        const uint32_t vk[] = { 1, 2, 1023, 1024, 1025, 2100 };
        const uint32_t vn[] = { cpw / 2 + 1, cpw, 9, 63, 64, 65, 200 };
        for (uint32_t k : vk)
            for (uint32_t nc : vn)
                product_case(f, 1, k, nc, (int)((k + nc) % 3));
    }
}

/****************************************************************************
**
**  Poll counts. v * M ticks rows / cpw + 1 per pass of 1024 rows, and the
**  nonzero entries of v times the words of d, by slices of at least 2^16.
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

unsigned polls_of(const vector<uint64_t> & ticks)
{
    uint64_t work = 0;
    unsigned polls = 0;
    for (uint64_t w : ticks) {
        work += w;
        if (work >= (1ull << 16)) {
            work = 0;
            polls++;
        }
    }
    return polls;
}

void test_vec_polls()
{
    const KindModulus kinds[] = { { PACKMAT_M8, 7 },
                                  { PACKMAT_M8, 251 },
                                  { PACKMAT_M16, 4093 },
                                  { PACKMAT_M16, 65521 } };
    for (const KindModulus & q : kinds) {
        Field                 F(q.kind, q.n, 0);
        const packmat_field * f = F.f;
        snprintf(where, sizeof(where), "lane poll counts: kind %u, n = %llu",
                 f->kind, (unsigned long long)f->n);
        const uint32_t   cpw = f->cpw;
        Poller           p = { 0, 0 };
        vector<uint64_t> ticks;

        // v * M with all entries n - 1: passes of 1024 rows; slices of
        // ceil(65536 / cnt) words of d, one poll each
        const uint32_t vk = 3000, vn = 2001;
        const uint64_t dw = (vn + cpw - 1) / cpw;
        Buf v(words(f, 1, vk)), mm(words(f, vk, vn)), dv(words(f, 1, vn));
        ref::Mat V(1, vk), M(vk, vn);
        V.e.assign(V.e.size(), f->n - 1);
        M.e.assign(M.e.size(), f->n - 1);
        const packmat_mat vv = load(f, v, V), vm = load(f, mm, M);
        ticks.assign(1, dw);
        for (uint32_t t0 = 0; t0 < vk; t0 += 1024) {
            const uint32_t cnt = vk - t0 < 1024 ? vk - t0 : 1024;
            ticks.push_back(cnt / cpw + 1);
            const uint64_t sl = ((1ull << 16) + cnt - 1) / cnt;
            for (uint64_t w = 0; w < dw; w += sl)
                ticks.push_back(cnt * (dw - w < sl ? dw - w : sl));
        }
        p.calls = 0;
        CHECK(vec_mul_mat_checked(dv.view(f, 1, vn), vv, vm, count_poll,
                                  &p) == PACKMAT_OK);
        // 9 polls for M8, 21 for M16; a poll per 2^16 words would be 11, 22
        CHECK(p.calls == polls_of(ticks) &&
              p.calls == (f->kind == PACKMAT_M8 ? 9u : 21u));
    }
}

}    // namespace

void test_lanes()
{
    test_products();
    test_vec_polls();
}
