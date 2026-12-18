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
**  against ref.h; elimination against the generic code of echelon.cc, word
**  for word. Moduli at the boundaries of the lane plans, entries n - 1
**  with k at each lane capacity and one more or less, shapes around the
**  panel, tile and block edges.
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
// the kind limits, and n = 10 (K = 809) and 10236 (K = 41): of the n whose
// lanes hold one product less on top of a residue, Kinit = K - 1, the two
// with K <= 1024, the most products a call puts in a lane.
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

// The product shapes of lanes.cc (MR, NR, KC, NC) per plan: on arm64 and
// elsewhere, on x86 with clang, on x86 with gcc. Each build tests the edges
// of all of them.
struct Kernel {
    uint32_t mr, nr, kc, nc;
};
const Kernel SHAPES[4][3] = {
    // M8 in 16-bit lanes
    { { 4, 32, 1024, 128 }, { 2, 32, 1024, 128 }, { 4, 32, 1024, 128 } },
    // M8 in 32-bit lanes
    { { 4, 16, 512, 128 }, { 2, 16, 1024, 128 }, { 2, 16, 1024, 128 } },
    // M16 in 32-bit lanes
    { { 4, 16, 512, 128 }, { 2, 16, 1024, 128 }, { 4, 16, 1024, 128 } },
    // M16 in 64-bit lanes
    { { 4, 8, 256, 128 }, { 2, 8, 512, 128 }, { 2, 8, 512, 128 } },
};

// What lanes.cc selects, by x86, then gcc (other compilers select as
// clang): the column of SHAPES, the rule of KB_QUARTERS, and the bytes of
// the product lanes per plan. The portable build forms the products in
// the lanes of PORTABLE_P, so that its tests cover MulAdd everywhere.
struct Selection {
    uint32_t shapes, rule, p[4];
};
const Selection SELECTIONS[2][2] = {
    { { 0, 0, { 2, 4, 4, 8 } }, { 0, 0, { 2, 2, 4, 4 } } },
    { { 1, 0, { 2, 2, 4, 8 } }, { 2, 1, { 2, 2, 4, 4 } } },
};
const uint32_t PORTABLE_P[4] = { 2, 2, 4, 4 };

#ifdef PACKMAT_LANES_X86
const int X86 = 1;
#else
const int X86 = 0;
#endif
#ifdef PACKMAT_GCC
const int GCC = 1;
#else
const int GCC = 0;
#endif
#ifdef PACKMAT_PORTABLE
const int PORTABLE = 1;
#else
const int PORTABLE = 0;
#endif
const Selection &      OWN = SELECTIONS[X86][GCC];
const uint32_t * const OWN_P = PORTABLE ? PORTABLE_P : OWN.p;

// The plan of lanes.h for f: lane capacities and the index into SHAPES
struct Shape {
    uint32_t K, Kinit, plan;
};

Shape shape_of(const packmat_field * f)
{
    const uint64_t s = f->n - 1, s2 = s * s;
    Shape          sh;
    if (f->kind == PACKMAT_M8 && s2 < (1u << 12)) {
        sh.K = (uint32_t)(0xffffu / s2);
        sh.Kinit = (uint32_t)((0xffffu - s) / s2);
        sh.plan = 0;
    }
    else if (f->kind == PACKMAT_M8 || s2 < (1u << 28)) {
        sh.K = (uint32_t)(0xffffffffu / s2);
        sh.Kinit = (uint32_t)((0xffffffffu - s) / s2);
        sh.plan = f->kind == PACKMAT_M8 ? 1 : 2;
    }
    else {
        sh.K = sh.Kinit = ~0u;
        sh.plan = 3;
    }
    return sh;
}

packmat::LaneShape own_shape(const packmat_field * f)
{
    return f->kind == PACKMAT_M8 ? packmat::lane_shape<uint8_t>(*f)
                                 : packmat::lane_shape<uint16_t>(*f);
}

bool same_shape(const packmat::LaneShape & a, const Kernel & b)
{
    return a.mr == b.mr && a.nr == b.nr && a.kc == b.kc && a.nc == b.nc;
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
    // b of 2^32 - 7 M8 or 2^32 - 3 M16 columns: panels over 2^32 cells
    snprintf(where, sizeof(where), "lane panel columns");
    CHECK(packmat::lane_panel_cols(8, 0xfffffff8u) == 0xfffffff8u);
    CHECK(packmat::lane_panel_cols(8, 0xfffffff9u) == (uint64_t)1 << 32);
    CHECK(packmat::lane_panel_cols(4, 0xfffffffdu) == (uint64_t)1 << 32);
    CHECK(packmat::lane_panel_cols(8, 3) == 3);

    for (size_t q = 0; q < NUM_MODULI; q++) {
        Field                 F(MODULI[q].kind, MODULI[q].n, 0);
        const packmat_field * f = F.f;
        const Shape           sh = shape_of(f);
        const uint32_t        cpw = f->cpw;
        const packmat::LaneShape own = own_shape(f);
        snprintf(where, sizeof(where), "lane shape: kind %u, n = %llu",
                 f->kind, (unsigned long long)f->n);
        CHECK(same_shape(own, SHAPES[sh.plan][OWN.shapes]));
        CHECK(own.p == OWN_P[sh.plan]);

        // panel and tile edges of this build: k around KC, n around NR and
        // NC, m at and past whole tiles of MR = 2 or 4 rows; d's rows share
        // words up to cpw / 2 columns, and M8 with 3 columns has irregular
        // rows
        const uint32_t ks[] = { 1, 3, own.kc - 1, own.kc + 1 };
        const uint32_t ns[] = { 3,          4,          cpw / 2 + 1,
                                own.nr - 1, own.nr + 1, own.nc + 1 };
        const uint32_t ms[] = { 4, 5, 11 };
        for (uint32_t k : ks)
            for (uint32_t nc : ns)
                for (uint32_t m : ms)
                    product_case(f, m, k, nc, (int)((k + nc + m) % 3));
        // and those of the other builds' shapes
        for (const Kernel & o : SHAPES[sh.plan]) {
            if (same_shape(own, o))
                continue;
            const uint32_t oks[] = { o.kc - 1, o.kc + 1 };
            for (uint32_t k : oks) {
                product_case(f, 5, k, o.nr + 1, (int)(k % 3));
                product_case(f, 4, k, o.nc + 1, (int)((k + 1) % 3));
            }
        }

        // all entries n - 1 with k around the lane capacities, blocked and
        // as v * M
        const uint32_t caps[] = { sh.K, sh.Kinit };
        for (uint32_t cap : caps)
            for (uint32_t k = cap - 1; k <= cap + 1 && k > 0 && k < 3000;
                 k++) {
                product_case(f, 5, k, 33, WORST);
                product_case(f, 1, k, 33, WORST);
            }
        product_case(f, 9, 2 * own.kc + 5, 65, WORST);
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
        // past 2^32 / 255^2 = 66052 cells, M8's sums in 32 bits
        product_case(f, 4, 70000, 3, WORST);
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

/****************************************************************************
**
**  Elimination against the generic code
*/

enum {
    E_RANDOM,
    E_LOW_RANK,
    E_ZERO,
    E_IDENTITY,
    E_GAPS,          // some columns copies of the one before
    E_DUPLICATES,    // some rows copies of earlier ones
    E_SPARSE,
    E_LEADING,    // the first 20 columns zero
    NUM_E_INPUTS
};

ref::Mat elim_input(uint64_t n, int kind, uint32_t nr, uint32_t nc)
{
    switch (kind) {
    case E_LOW_RANK: {
        const uint32_t k = (nr < nc ? nr : nc) / 3;
        const ref::Mat X = random_mat(n, nr, k), Y = random_mat(n, k, nc);
        return ref::product(n, X, Y);
    }
    case E_ZERO:
        return ref::Mat(nr, nc);
    case E_IDENTITY:
        return ref::identity(nr, nc);
    default:
        break;
    }
    ref::Mat m = random_mat(n, nr, nc);
    if (kind == E_GAPS)
        for (uint32_t c = 1; c < nc; c++)
            if (rnd() % 3 == 0)
                for (uint32_t i = 0; i < nr; i++)
                    m.at(i, c) = m.at(i, c - 1);
    if (kind == E_DUPLICATES)
        for (uint32_t i = 1; i < nr; i++)
            if (rnd() % 3 == 0) {
                const uint32_t src = (uint32_t)(rnd() % i);
                for (uint32_t c = 0; c < nc; c++)
                    m.at(i, c) = m.at(src, c);
            }
    if (kind == E_SPARSE)
        for (size_t k = 0; k < m.e.size(); k++)
            if (rnd() % 8)
                m.e[k] = 0;
    if (kind == E_LEADING)
        for (uint32_t i = 0; i < nr; i++)
            for (uint32_t c = 0; c < 20 && c < nc; c++)
                m.at(i, c) = 0;
    return m;
}

// packmat_echelon (± reduced, with transformations of width 0, nr, 5, 300)
// and the generic code on the same input; then rank, determinant and
// inverse, which leave the input unchanged
void elim_case(
    const packmat_field * f, uint32_t nr, uint32_t nc, int kind, uint32_t tv)
{
    snprintf(where, sizeof(where),
             "lane elimination: kind %u, n = %llu, %u x %u, input %d, t %u, "
             "block %u",
             f->kind, (unsigned long long)f->n, nr, nc, kind, tv,
             packmat::lane_block_override);
    const ref::Mat    A = elim_input(f->n, kind, nr, nc);
    const bool        square = nr == nc;
    const uint32_t    dmin = nr < nc ? nr : nc;
    const uint32_t    tws[] = { 0, nr, 5, 300 };
    const uint32_t    tw = tws[tv % 4];
    Buf               a(words(f, nr, nc)), x(words(f, nr, tw));
    const packmat_mat va = load(f, a, A);
    const packmat_mat vx = load(
        f, x, tv % 4 == 1 ? ref::identity(nr, nr) : random_mat(f->n, nr, tw));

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
        packmat_copy(u1, vx);
        packmat_copy(u2, vx);
        vector<uint32_t> p1(dmin + 1, ~0u), p2(dmin + 1, ~0u);
        uint32_t         r1 = ~0u, r2 = ~0u;
        uint64_t         d1 = ~0ull, d2 = ~0ull;
        Scratch          s(packmat_echelon_scratch(f, nr, nc));
        CHECK(packmat_echelon(v1, tv % 4 ? &u1 : 0, flags, &p1[0], &r1,
                              square ? &d1 : 0, s.data(), 0,
                              0) == PACKMAT_OK);
        CHECK(packmat::generic_echelon(v2, tv % 4 ? &u2 : 0, flags, &p2[0],
                                       &r2, square ? &d2 : 0, 0, 0,
                                       0) == PACKMAT_OK);
        CHECK(m1.same(vector<uint64_t>(m2.data(), m2.data() + m2.words)));
        CHECK(t1.same(vector<uint64_t>(t2.data(), t2.data() + t2.words)));
        CHECK(r1 == r2 && p1 == p2 && d1 == d2);
        CHECK(s.ok() && m1.guards_ok() && t1.guards_ok());
        CHECK(packmat_check_invariants(v1) && packmat_check_invariants(u1));
        rank = r2;
        det = d2;
    }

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
    vector<uint32_t>  perm(nr + 1);
    const packmat_mat w2 = i2.view(f, nr, nr);
    packmat_copy(w2, va);
    const int st2 = packmat::generic_invert(w2, &perm[0], 0, 0, 0);
    CHECK(st1 == st2 && st1 == (det ? PACKMAT_OK : PACKMAT_SINGULAR));
    CHECK(is.ok() && i1.guards_ok());
    CHECK(packmat_check_invariants(i1.view(f, nr, nr)));
    CHECK(a.same(vector<uint64_t>(a0.data(), a0.data() + a0.words)));
    if (st1 == PACKMAT_OK)
        CHECK(i1.same(vector<uint64_t>(i2.data(), i2.data() + i2.words)));
}

// The block-width rule of lanes.cc, c sqrt(d) pivots with c in quarters
// per lane width (16, 32, 64 bits), for rank and for the inverse: clang
// (and elsewhere), gcc on x86
const uint32_t KB_QUARTERS[2][2][3] = { { { 5, 6, 8 }, { 7, 9, 12 } },
                                        { { 7, 7, 7 }, { 9, 12, 12 } } };

uint32_t rule_kb(uint32_t quarters, uint32_t d)
{
    uint32_t r = 0;
    while ((r + 1) * (r + 1) <= d)
        r++;
    const uint32_t kb = (quarters * r + 8) / 16 * 4;
    return kb < 8 ? 8 : kb > 64 ? 64 : kb;
}

void test_elimination()
{
    const KindModulus primes[] = {
        { PACKMAT_M8, 2 },      { PACKMAT_M8, 7 },
        { PACKMAT_M8, 61 },     { PACKMAT_M8, 67 },
        { PACKMAT_M8, 251 },    { PACKMAT_M16, 7 },
        { PACKMAT_M16, 16381 }, { PACKMAT_M16, 16411 },
        { PACKMAT_M16, 65521 },
    };
    // around the threshold of 12, rows of whole words, block edges
    const uint32_t dims[] = { 11, 12, 13, 31, 33, 64, 65, 100 };
    // blocks of the rule, of 1 pivot, of a width that does not divide the
    // dimensions, and the widest
    const uint32_t blocks[] = { 0, 1, 7, 64 };
    size_t         v = 0;
    for (const KindModulus & q : primes) {
        Field F(q.kind, q.n, 0);
        for (uint32_t bw : blocks) {
            packmat::lane_block_override = bw;
            for (uint32_t nr : dims)
                for (uint32_t nc : dims) {
                    elim_case(F.f, nr, nc, (int)(v % NUM_E_INPUTS),
                              (uint32_t)(v / NUM_E_INPUTS % 4));
                    v++;
                }
        }
        packmat::lane_block_override = 0;
        for (int kind = 0; kind < NUM_E_INPUTS; kind++) {
            elim_case(F.f, 200, 200, kind, (uint32_t)(kind % 4));
            elim_case(F.f, 130, 300, kind, (uint32_t)((kind + 1) % 4));
            elim_case(F.f, 300, 130, kind, (uint32_t)((kind + 2) % 4));
        }
        // this build's block widths, and those of every build's rule at 200
        // and 130
        const uint32_t bits = shape_of(F.f).plan == 0  ? 0
                              : shape_of(F.f).plan < 3 ? 1
                                                       : 2;
        snprintf(where, sizeof(where), "block width: kind %u, n = %llu",
                 F.f->kind, (unsigned long long)F.f->n);
        const uint32_t ds[] = { 12, 200, 1000 };
        for (uint32_t d : ds)
            for (int inv = 0; inv < 2; inv++) {
                const uint32_t kb =
                    q.kind == PACKMAT_M8
                        ? packmat::lane_block_width<uint8_t>(*F.f, d, inv)
                        : packmat::lane_block_width<uint16_t>(*F.f, d, inv);
                CHECK(kb == rule_kb(KB_QUARTERS[OWN.rule][inv][bits], d));
            }
        for (const uint32_t(*quarters)[3] : KB_QUARTERS)
            for (int inv = 0; inv < 2; inv++) {
                const uint32_t c = quarters[inv][bits];
                packmat::lane_block_override = rule_kb(c, 200);
                elim_case(F.f, 200, 200, E_RANDOM + inv, 2 * (uint32_t)inv);
                packmat::lane_block_override = rule_kb(c, 130);
                elim_case(F.f, 130, 300, E_GAPS + inv, 1);
            }
        packmat::lane_block_override = 0;
    }
}

/****************************************************************************
**
**  Poll counts of the lane elimination, with the block width fixed: a
**  search ticks 1 + j / cpw per row it reads for pivot j of a block; a
**  transform of the b pivot rows b^2 times the words of each chunk of 64
**  elements; a row of the bulk, or two together, rows times nonzero
**  coefficients times words, by slices of at least 2^16 (whole rows here),
**  or 1 + b / cpw per row if all its b coefficients are zero.
*/

// The transform ticks of b pivot rows over elements [e0, e1)
void transform_ticks(vector<uint64_t> & ticks,
                     uint32_t           b,
                     uint32_t           cpw,
                     uint64_t           e0,
                     uint64_t           e1)
{
    for (uint64_t e = e0; e < e1; e += 64) {
        const uint64_t e2 = e1 - e < 64 ? e1 : e + 64;
        ticks.push_back((uint64_t)b * b * ((e2 - e) / cpw));
    }
}

// The ticks of rows of the bulk without nonzero coefficient, two at a time
void zero_bulk_ticks(vector<uint64_t> & ticks,
                     uint32_t           rows,
                     uint32_t           b,
                     uint32_t           cpw)
{
    ticks.insert(ticks.end(), rows / 2, 2 * (1 + b / cpw));
    if (rows % 2)
        ticks.push_back(1 + b / cpw);
}

// Rank of nr x nc, zero but for the identity in rows [top, top + nc):
// pivot j of a block reads top + 1 rows, from row r + j to its own; the
// transform from the block's word on; the rows after the block's pivots
// have zero coefficients. Rank keeps the pivot rows as Q.
void identity_rank_polls(const packmat_field * f,
                         uint32_t              nr,
                         uint32_t              nc,
                         uint32_t              top,
                         uint32_t              kb)
{
    snprintf(where, sizeof(where),
             "lane rank polls: kind %u, n = %llu, %u x %u, identity at row "
             "%u",
             f->kind, (unsigned long long)f->n, nr, nc, top);
    const uint32_t   cpw = f->cpw;
    const uint64_t   ld = (nc + cpw - 1) / cpw * cpw;
    vector<uint64_t> ticks;
    for (uint32_t c0 = 0; c0 < nc; c0 += kb) {
        const uint32_t b = nc - c0 < kb ? nc - c0 : kb;
        for (uint32_t j = 0; j < b; j++)
            ticks.insert(ticks.end(), top + 1, 1 + j / cpw);
        transform_ticks(ticks, b, cpw, c0 / cpw * cpw, ld);
        zero_bulk_ticks(ticks, nr - c0 - b, b, cpw);
    }
    ref::Mat A(nr, nc);
    for (uint32_t j = 0; j < nc; j++)
        A.at(top + j, j) = 1;
    Buf      a(words(f, nr, nc));
    Scratch  s(packmat_rank_scratch(f, nr, nc));
    Poller   p = { 0, 0 };
    uint32_t rank = ~0u;
    CHECK(packmat_rank(load(f, a, A), &rank, s.data(), count_poll, &p) ==
          PACKMAT_OK);
    CHECK(rank == nc && p.calls == copy_polls(f, nr, nc) + polls_of(ticks) &&
          p.calls > 0);
}

void test_elim_polls()
{
    const KindModulus kinds[] = { { PACKMAT_M8, 7 },
                                  { PACKMAT_M8, 251 },
                                  { PACKMAT_M16, 4093 },
                                  { PACKMAT_M16, 65521 } };
    const uint32_t    n = 600, kb = 32;
    packmat::lane_block_override = kb;
    for (const KindModulus & q : kinds) {
        Field                 F(q.kind, q.n, 0);
        const packmat_field * f = F.f;
        snprintf(where, sizeof(where), "lane poll counts: kind %u, n = %llu",
                 f->kind, (unsigned long long)f->n);
        Buf            a(words(f, n, n)), d(words(f, n, n));
        Scratch        s(packmat_rank_scratch(f, n, n) +
                         packmat_inverse_scratch(f, n));
        Poller         p = { 0, 0 };
        const uint32_t cpw = f->cpw;
        const uint64_t mwords = (n + cpw - 1) / cpw, ld = mwords * cpw;

        // zero: every column searches all rows, one tick each
        vector<uint64_t> ticks((size_t)n * n, 1);
        uint32_t         rank = ~0u;
        CHECK(packmat_rank(load(f, a, ref::Mat(n, n)), &rank, s.data(),
                           count_poll, &p) == PACKMAT_OK);
        CHECK(rank == 0 && p.calls == copy_polls(f, n, n) + polls_of(ticks) &&
              p.calls > 0);

        // the identity; tall with the identity on top, where the bulk
        // dominates; with the identity at the bottom, where the searches
        // do
        identity_rank_polls(f, n, n, 0, kb);
        identity_rank_polls(f, 16384, 2 * kb, 0, kb);
        identity_rank_polls(f, 4096, 2 * kb, 4096 - 2 * kb, kb);
        snprintf(where, sizeof(where), "lane poll counts: kind %u, n = %llu",
                 f->kind, (unsigned long long)f->n);

        // the inverse of the identity: transforms of whole rows, all other
        // rows in the bulk
        ticks.clear();
        for (uint32_t c0 = 0; c0 < n; c0 += kb) {
            const uint32_t b = n - c0 < kb ? n - c0 : kb;
            for (uint32_t j = 0; j < b; j++)
                ticks.push_back(1 + j / cpw);
            transform_ticks(ticks, b, cpw, 0, ld);
            zero_bulk_ticks(ticks, n - b, b, cpw);
        }
        p.calls = 0;
        CHECK(packmat_inverse(d.view(f, n, n),
                              load(f, a, ref::identity(n, n)), s.data(),
                              count_poll, &p) == PACKMAT_OK);
        CHECK(holds(f, d, ref::identity(n, n)) &&
              p.calls == copy_polls(f, n, n) + polls_of(ticks) &&
              p.calls > 0);

        // ones in column 0, reduced with a transformation: pivot 0 reads
        // row 0, column 1 every other row, which ends the block; the
        // transform of the pivot row in m and t; the bulk, pairs of rows
        // with one coefficient, m then t; then every column reads every
        // row but row 0
        vector<uint64_t> want(1, 1);
        want.insert(want.end(), n - 1, 1);
        transform_ticks(want, 1, cpw, 0, ld);
        transform_ticks(want, 1, cpw, 0, ld);
        for (uint32_t i = 1; i + 1 < n; i += 2) {
            want.push_back(2 * mwords);
            want.push_back(2 * mwords);
        }
        if (n % 2 == 0) {
            want.push_back(mwords);
            want.push_back(mwords);
        }
        for (uint32_t c = 2; c < n; c++)
            want.insert(want.end(), n - 1, 1);
        ref::Mat C(n, n);
        for (uint32_t i = 0; i < n; i++)
            C.at(i, 0) = 1;
        Buf         t(words(f, n, n));
        packmat_mat vt = load(f, t, ref::identity(n, n));
        p.calls = 0;
        CHECK(packmat_echelon(load(f, a, C), &vt, PACKMAT_ECHELON_REDUCED, 0,
                              &rank, 0, 0, count_poll, &p) == PACKMAT_OK);
        CHECK(rank == 1 && p.calls == polls_of(want) && p.calls > 0);
    }
    packmat::lane_block_override = 0;
}

}    // namespace

void test_lanes()
{
    test_products();
    test_vec_polls();
    test_elimination();
    test_elim_polls();
}
