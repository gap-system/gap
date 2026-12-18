/****************************************************************************
**
**  This file is part of GAP, a system for computational discrete algebra.
**
**  Copyright of GAP belongs to its developers, whose names are too numerous
**  to list here. Please refer to the COPYRIGHT file for details.
**
**  SPDX-License-Identifier: GPL-2.0-or-later
**
**  Unit tests of the block elimination of M32 and M64 (modn.cc): against
**  the generic code of echelon.cc word for word, at the moduli of each
**  panel plan and the kind edges, around the block, chunk and panel edges;
**  the block-width rule, the scratch, poll counts against a model of the
**  ticks, on fixed inputs and on a reference elimination, and stops at
**  every poll.
*/

#include "common.h"

#include "../ops.h"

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

/****************************************************************************
**
**  Moduli and the panels of modn.cc that their products take: 4 x 4
**  micro-kernels over 32-bit cells up to n = 2^28 (one-word sums), 3 x 4
**  above (sums and their high halves), 3 x 2 over 64-bit cells from 2^32
**  on (Winograd's below 2^63, three words above). M64 takes the 32-bit
**  panels for small n.
*/

struct Wmod {
    int      kind;
    uint64_t n;
    uint32_t mr, nr, cell;    // micro-kernel, panel cells in bytes
    bool     sums;            // column pair sums after the panel
};

// clang-format off
const Wmod WIDE[] = {
    { PACKMAT_M32, 65537,                  4, 4, 4, false },
    { PACKMAT_M32, 268435399,              4, 4, 4, false },  // < 2^28
    { PACKMAT_M32, 268435459,              3, 4, 4, false },  // > 2^28
    { PACKMAT_M32, 2147483647,             3, 4, 4, false },
    { PACKMAT_M32, 2147483659ull,          3, 4, 4, false },
    { PACKMAT_M32, 4294967291ull,          3, 4, 4, false },  // 2^32 - 5
    { PACKMAT_M64, 65537,                  4, 4, 4, false },
    { PACKMAT_M64, 2147483647,             3, 4, 4, false },
    { PACKMAT_M64, 4294967311ull,          3, 2, 8, true },   // 2^32 + 15
    { PACKMAT_M64, 2305843009213693951ull, 3, 2, 8, true },   // 2^61 - 1
    { PACKMAT_M64, 9223372036854775783ull, 3, 2, 8, true },   // 2^63 - 25
    { PACKMAT_M64, 9223372036854775837ull, 3, 2, 8, false },  // 2^63 + 29
    { PACKMAT_M64, 18446744073709551557ull, 3, 2, 8, false }, // 2^64 - 59
};
// clang-format on

const uint32_t KB_MAX = 64;    // the largest block of modn.cc
// smaller matrices take the generic code: echelon forms, inverse
const uint32_t ECHELON_MIN = 40, INVERT_MIN = 20;
const uint32_t PANEL_COLS = 124;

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
    E_LEADING,      // the first 20 columns zero
    E_LATE,         // the first half of the rows zero: pivots from below
    E_ZERO_COEF,    // odd rows zero in the first 70 columns
    E_HIGH,         // entries n - 1, n - 2, n - 3, n - 4: the largest sums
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
    for (uint32_t i = 0; i < nr; i++)
        for (uint32_t c = 0; c < nc; c++) {
            uint64_t & x = m.at(i, c);
            if (kind == E_SPARSE && rnd() % 8)
                x = 0;
            if (kind == E_LEADING && c < 20)
                x = 0;
            if (kind == E_LATE && i < nr / 2)
                x = 0;
            if (kind == E_ZERO_COEF && i % 2 && c < 70)
                x = 0;
            if (kind == E_HIGH)
                x = n - 1 - rnd() % 4;
        }
    if (kind == E_GAPS)    // whole columns
        for (uint32_t c = 1; c < nc; c++)
            if (c % 3 == 1)
                for (uint32_t i = 0; i < nr; i++)
                    m.at(i, c) = m.at(i, c - 1);
    if (kind == E_DUPLICATES)
        for (uint32_t i = 1; i < nr; i++)
            if (rnd() % 3 == 0) {
                const uint32_t src = (uint32_t)(rnd() % i);
                for (uint32_t c = 0; c < nc; c++)
                    m.at(i, c) = m.at(src, c);
            }
    return m;
}

// packmat_echelon (± reduced, without transformation or with one of width
// nr, 1, 5, 124, 125, 300, 0) and the generic code on the same input; then
// rank, determinant and inverse, which leave the input unchanged
void elim_case(
    const packmat_field * f, uint32_t nr, uint32_t nc, int kind, uint32_t tv)
{
    snprintf(where, sizeof(where),
             "wide elimination: kind %u, n = %llu, %u x %u, input %d, t %u, "
             "block %u",
             f->kind, (unsigned long long)f->n, nr, nc, kind, tv,
             packmat::wide_block_override);
    const ref::Mat    A = elim_input(f->n, kind, nr, nc);
    const bool        square = nr == nc;
    const uint32_t    dmin = nr < nc ? nr : nc;
    const uint32_t    tws[] = { 0, nr, 1, 5, 124, 125, 300, 0 };
    const uint32_t    ntw = sizeof(tws) / sizeof(tws[0]);
    const uint32_t    tw = tws[tv % ntw];
    Buf               a(words(f, nr, nc)), x(words(f, nr, tw));
    const packmat_mat va = load(f, a, A);
    const packmat_mat vx = load(f, x,
                                tv % ntw == 1 ? ref::identity(nr, nr)
                                              : random_mat(f->n, nr, tw));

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
        CHECK(packmat_echelon(v1, tv % ntw ? &u1 : 0, flags, &p1[0], &r1,
                              square ? &d1 : 0, s.data(), 0,
                              0) == PACKMAT_OK);
        CHECK(packmat::generic_echelon(v2, tv % ntw ? &u2 : 0, flags, &p2[0],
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

// The block-width rule of modn.cc: c sqrt(d) pivots, c in quarters, for
// the echelon forms and for the reduced form and the inverse, a multiple of
// 4 from 8 to 64
const uint32_t KB_QUARTERS[2] = { 8, 10 };

uint32_t rule_kb(uint32_t quarters, uint32_t d)
{
    uint64_t r = 0;
    while ((r + 1) * (r + 1) <= d)
        r++;
    const uint64_t kb = (quarters * r + 8) / 16 * 4;
    return kb < 8 ? 8 : kb > 64 ? 64 : (uint32_t)kb;
}

// Rows per chunk of the bulk: their coefficients fill at most 64 KiB, at
// most 512 rows
uint32_t chunk_rows(const Wmod & q, uint32_t nr, uint32_t kb)
{
    uint32_t r = (uint32_t)(65536 / (kb * q.cell));
    r = r < 512 ? r : 512;
    return r < nr ? r : nr;
}

void test_elimination()
{
    // around the thresholds of 20 and 40, a block of 64 and one more, two
    const uint32_t dims[] = { 20, 39, 40, 65, 130 };
    // blocks of the rule, of 1 pivot, of a width that does not divide the
    // dimensions, and the widest
    const uint32_t blocks[] = { 0, 1, 7, KB_MAX };
    size_t         v = 0;
    for (const Wmod & q : WIDE) {
        Field F(q.kind, q.n, 0);
        for (uint32_t bw : blocks) {
            packmat::wide_block_override = bw;
            for (uint32_t nr : dims)
                for (uint32_t nc : dims) {
                    elim_case(F.f, nr, nc, (int)(v % NUM_E_INPUTS),
                              (uint32_t)(v / NUM_E_INPUTS % 8));
                    v++;
                }
        }

        // blocks of 64: panels of 124 columns right of the first block end
        // at 188 columns; chunks of the bulk, below the first block's
        // pivots, at 64 + chunk_rows rows
        packmat::wide_block_override = KB_MAX;
        const uint32_t ch = KB_MAX + chunk_rows(q, 1000, KB_MAX);
        const uint32_t sizes[][2] = { { 70, 188 },  { 70, 189 },
                                      { 130, 313 }, { ch - 1, 70 },
                                      { ch, 70 },   { ch + 1, 70 } };
        for (const uint32_t(&s)[2] : sizes)
            for (int kind : { E_RANDOM, E_ZERO_COEF, E_HIGH }) {
                elim_case(F.f, s[0], s[1], kind, (uint32_t)(v % 8));
                v++;
            }
        elim_case(F.f, ch + 1, ch + 1, E_RANDOM, 0);
        packmat::wide_block_override = 0;
        for (int kind = 0; kind < NUM_E_INPUTS; kind++)
            elim_case(F.f, 200, 200, kind, (uint32_t)(kind % 8));
        for (int kind : { E_RANDOM, E_GAPS, E_LATE, E_ZERO_COEF }) {
            elim_case(F.f, 130, 300, kind, (uint32_t)((kind + 1) % 8));
            elim_case(F.f, 300, 130, kind, (uint32_t)((kind + 2) % 8));
        }

        snprintf(where, sizeof(where), "wide block width: kind %u, n = %llu",
                 F.f->kind, (unsigned long long)F.f->n);
        const uint32_t ds[] = { 12, 200, 1000 };
        for (uint32_t d : ds)
            for (int inv = 0; inv < 2; inv++) {
                const uint32_t kb =
                    q.kind == PACKMAT_M32
                        ? packmat::wide_block_width<uint32_t>(*F.f, d, inv)
                        : packmat::wide_block_width<uint64_t>(*F.f, d, inv);
                CHECK(kb == rule_kb(KB_QUARTERS[inv], d));
            }
    }
}

/****************************************************************************
**
**  Scratch: the window of three kb x kb blocks, the coefficients of a
**  chunk, the panel of kb x ncp cells, the column pair sums; at most 256
**  KiB, and filled to the last byte by a block of kb pivots before a full
**  panel
*/

size_t round8(size_t x)
{
    return (x + 7) / 8 * 8;
}

size_t wide_bytes(const Wmod & q, uint32_t nr, uint32_t nc, uint32_t kb)
{
    const size_t ncp =
        ((nc < PANEL_COLS ? nc : PANEL_COLS) + q.nr - 1) / q.nr * q.nr;
    return round8(3 * (size_t)kb * kb * q.cell) +
           round8((size_t)chunk_rows(q, nr, kb) * kb * q.cell) +
           round8((size_t)kb * ncp * q.cell) + (q.sums ? 8 * ncp : 0);
}

void test_scratch()
{
    const uint32_t dims[] = { 0,   1,   19,  20,   39,   40,       41,
                              124, 125, 200, 1000, 4096, 1u << 20, ~0u };
    for (const Wmod & q : WIDE) {
        Field                 F(q.kind, q.n, 0);
        const packmat_field * f = F.f;
        snprintf(where, sizeof(where), "wide scratch: kind %u, n = %llu",
                 f->kind, (unsigned long long)f->n);
        for (uint32_t nr : dims)
            for (uint32_t nc : dims) {
                const uint32_t d = nr < nc ? nr : nc;
                const uint32_t ka = rule_kb(KB_QUARTERS[0], d),
                               kb = rule_kb(KB_QUARTERS[1], d);
                const size_t s = packmat_echelon_scratch(f, nr, nc);
                CHECK(s == (d < ECHELON_MIN
                                ? 0
                                : wide_bytes(q, nr, nc, ka > kb ? ka : kb)));
                CHECK(s <= 256 * 1024);
                if (nr != nc || nr > (1u << 20))
                    continue;
                const size_t i = packmat_inverse_scratch(f, nr) -
                                 (((size_t)nr * 4 + 7) & ~(size_t)7);
                CHECK(i == (d < INVERT_MIN ? 0 : wide_bytes(q, nr, nr, kb)));
                CHECK(i <= 256 * 1024);
            }

        // a block of the inverse's kb pivots, then full panels: the last
        // cell of the panel or the last pair sum
        const uint32_t n = 300;
        const ref::Mat A = random_mat(f->n, n, n);
        Buf            a(words(f, n, n)), d(words(f, n, n));
        const size_t   bytes = packmat_echelon_scratch(f, n, n);
        Scratch        s(bytes);
        uint64_t       last;
        memcpy(&last, (char *)s.data() + bytes - 8, 8);
        uint32_t rank = 0;
        CHECK(packmat_echelon(load(f, a, A), 0, PACKMAT_ECHELON_REDUCED, 0,
                              &rank, 0, s.data(), 0, 0) == PACKMAT_OK);
        uint64_t now;
        memcpy(&now, (char *)s.data() + bytes - 8, 8);
        CHECK(s.ok() && now != last && rank == n);
        const size_t ib = packmat_inverse_scratch(f, n);
        Scratch      t(ib);
        memcpy(&last, (char *)t.data() + ib - 8, 8);
        CHECK(packmat_inverse(d.view(f, n, n), load(f, a, A), t.data(), 0,
                              0) == PACKMAT_OK);
        memcpy(&now, (char *)t.data() + ib - 8, 8);
        CHECK(t.ok() && now != last);
    }
}

/****************************************************************************
**
**  Poll counts, block width fixed. In words of CPW cells: a search ticks 1
**  + j / CPW per row it reads for pivot j of a block; a row of the bulk 1
**  + b / CPW for its b coefficients, in the order of the rows; a product
**  of b pivot rows over columns [cs, ce), per panel of up to ncp columns,
**  b ncp' / CPW + 1 with ncp' its columns rounded up to NR, then per MR
**  rows (then per single row) and per NR columns the kernel's rows times
**  (b + 1) NR / CPW. The bulk of a chunk runs m, then t.
*/

struct Model {
    const Wmod &     q;
    uint32_t         cpw, ncp, rows;
    vector<uint64_t> ticks;

    Model(const Wmod &          qq,
          const packmat_field * f,
          uint32_t              nr,
          uint32_t              nc,
          uint32_t              kb)
        : q(qq), cpw(f->cpw), rows(chunk_rows(qq, nr, kb))
    {
        ncp = ((nc < PANEL_COLS ? nc : PANEL_COLS) + q.nr - 1) / q.nr * q.nr;
    }

    void search(uint32_t j, uint32_t rows_read)
    {
        ticks.insert(ticks.end(), rows_read, 1 + j / cpw);
    }

    void product(uint32_t cnt, uint32_t b, uint32_t cs, uint32_t ce)
    {
        for (uint64_t jc = cs; jc < ce; jc += ncp) {
            const uint32_t w = (uint32_t)(ce - jc < ncp ? ce - jc : ncp);
            const uint32_t wp = (w + q.nr - 1) / q.nr * q.nr;
            ticks.push_back((uint64_t)b * wp / cpw + 1);
            const uint32_t steps = wp / q.nr;
            const uint64_t k = (uint64_t)(b + 1) * q.nr / cpw;
            for (uint32_t i = 0; i + q.mr <= cnt; i += q.mr)
                ticks.insert(ticks.end(), steps, q.mr * k);
            ticks.insert(ticks.end(), (size_t)(cnt % q.mr) * steps, k);
        }
    }

    // the bulk, a row per flag in order, set if the row has a nonzero
    // coefficient: chunks of such rows multiply m from column cs to nc,
    // then t of width tc
    void bulk(const vector<bool> & nonzero,
              uint32_t             b,
              uint32_t             cs,
              uint32_t             nc,
              uint32_t             tc)
    {
        uint32_t cnt = 0;
        for (size_t i = 0; i < nonzero.size(); i++) {
            ticks.push_back(1 + b / cpw);
            if (nonzero[i] && ++cnt == rows) {
                product(cnt, b, cs, nc);
                if (tc)
                    product(cnt, b, 0, tc);
                cnt = 0;
            }
        }
        if (cnt) {
            product(cnt, b, cs, nc);
            if (tc)
                product(cnt, b, 0, tc);
        }
    }
};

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

void test_polls()
{
    const uint32_t kb = 32, n = 400;
    packmat::wide_block_override = kb;
    for (const Wmod & q : WIDE) {
        Field                 F(q.kind, q.n, 0);
        const packmat_field * f = F.f;
        snprintf(where, sizeof(where), "wide poll counts: kind %u, n = %llu",
                 f->kind, (unsigned long long)f->n);
        Buf      a(words(f, n, n)), d(words(f, n, n)), t(words(f, n, n));
        Scratch  s(packmat_rank_scratch(f, n, n) +
                   packmat_inverse_scratch(f, n));
        Poller   p = { 0, 0 };
        uint32_t rank = ~0u;

        // zero: every column searches all rows, one tick each
        vector<uint64_t> ticks((size_t)n * n, 1);
        CHECK(packmat_rank(load(f, a, ref::Mat(n, n)), &rank, s.data(),
                           count_poll, &p) == PACKMAT_OK);
        CHECK(rank == 0 && p.calls == copy_polls(f, n, n) + polls_of(ticks) &&
              p.calls > 0);

        // the identity, by blocks of 32 and of 1 pivot: one row read per
        // pivot, the transform right of the block's pivots, the rows below
        // without coefficients; the inverse transforms whole rows and reads
        // the coefficients of all others
        for (uint32_t w : { kb, 1u }) {
            packmat::wide_block_override = w;
            Model mr(q, f, n, n, w), mi(q, f, n, n, w);
            for (uint32_t c0 = 0; c0 < n; c0 += w) {
                const uint32_t b = n - c0 < w ? n - c0 : w;
                for (uint32_t j = 0; j < b; j++) {
                    mr.search(j, 1);
                    mi.search(j, 1);
                }
                mr.product(b, b, c0 + b, n);
                mr.bulk(vector<bool>(n - c0 - b, false), b, 0, 0, 0);
                mi.product(b, b, 0, n);
                mi.bulk(vector<bool>(n - b, false), b, 0, 0, 0);
            }
            p.calls = 0;
            CHECK(packmat_rank(load(f, a, ref::identity(n, n)), &rank,
                               s.data(), count_poll, &p) == PACKMAT_OK);
            CHECK(rank == n &&
                  p.calls == copy_polls(f, n, n) + polls_of(mr.ticks) &&
                  p.calls > 0);
            p.calls = 0;
            CHECK(packmat_inverse(d.view(f, n, n),
                                  load(f, a, ref::identity(n, n)), s.data(),
                                  count_poll, &p) == PACKMAT_OK);
            CHECK(p.calls == copy_polls(f, n, n) + polls_of(mi.ticks) &&
                  p.calls > 0);
        }
        packmat::wide_block_override = kb;

        // random entries without zeros, whose pivot searches each read one
        // row: rank, the reduced form with T, the form with T and pivots,
        // which turns the pivot rows into R, and the inverse
        ref::Mat R(n, n);
        for (size_t k = 0; k < R.e.size(); k++)
            R.e[k] = 1 + rnd() % (f->n - 1);
        const uint32_t tc = 150;
        Model mk(q, f, n, n, kb), me(q, f, n, n, kb), mp(q, f, n, n, kb),
            mv(q, f, n, n, kb);
        for (uint32_t c0 = 0; c0 < n; c0 += kb) {
            const uint32_t b = n - c0 < kb ? n - c0 : kb;
            for (Model * m : { &mk, &me, &mp, &mv })
                for (uint32_t j = 0; j < b; j++)
                    m->search(j, 1);
            mk.product(b, b, c0 + b, n);
            mk.bulk(vector<bool>(n - c0 - b, true), b, c0 + b, n, 0);
            for (Model * m : { &me, &mp }) {
                m->product(b, b, c0 + b, n);
                m->product(b, b, 0, tc);
            }
            me.bulk(vector<bool>(n - b, true), b, c0 + b, n, tc);
            mp.bulk(vector<bool>(n - c0 - b, true), b, c0 + b, n, tc);
            mp.product(b, b, c0 + b, n);
            mp.product(b, b, 0, tc);
            mv.product(b, b, 0, n);
            mv.bulk(vector<bool>(n - b, true), b, 0, n, 0);
        }
        uint32_t piv[n];
        p.calls = 0;
        CHECK(packmat_rank(load(f, a, R), &rank, s.data(), count_poll, &p) ==
              PACKMAT_OK);
        CHECK(rank == n &&
              p.calls == copy_polls(f, n, n) + polls_of(mk.ticks) &&
              p.calls > 0);
        packmat_mat vt = load(f, t, random_mat(f->n, n, tc));
        p.calls = 0;
        CHECK(packmat_echelon(load(f, a, R), &vt, PACKMAT_ECHELON_REDUCED, 0,
                              &rank, 0, s.data(), count_poll,
                              &p) == PACKMAT_OK);
        CHECK(rank == n && p.calls == polls_of(me.ticks) && p.calls > 0);
        vt = load(f, t, random_mat(f->n, n, tc));
        p.calls = 0;
        CHECK(packmat_echelon(load(f, a, R), &vt, 0, piv, &rank, 0, s.data(),
                              count_poll, &p) == PACKMAT_OK);
        CHECK(rank == n && p.calls == polls_of(mp.ticks) && p.calls > 0);
        p.calls = 0;
        CHECK(packmat_inverse(d.view(f, n, n), load(f, a, R), s.data(),
                              count_poll, &p) == PACKMAT_OK);
        CHECK(p.calls == copy_polls(f, n, n) + polls_of(mv.ticks) &&
              p.calls > 0);
    }
    packmat::wide_block_override = 0;
}

/****************************************************************************
**
**  Poll counts on inputs whose searches and bulk depend on the data: late
**  pivots, columns without pivot inside blocks, rows without coefficients.
**  A reference elimination finds the rows that modn.cc reads; Model ticks
**  them.
*/

enum { P_ECHELON, P_PIVOTS, P_REDUCED, P_RANK, P_DET, P_INVERSE, NUM_P };

struct Run {
    int      op;
    uint32_t tc;    // columns of T
    uint32_t kb;    // pivots per block
    Model    md;
    bool     done;    // stopped at a column without pivot
};

#ifdef __SIZEOF_INT128__
__extension__ typedef unsigned __int128 u128;
#endif

// a b mod n, faster than ref::mul for n > 2^32
uint64_t mul_mod(uint64_t n, uint64_t a, uint64_t b)
{
#ifdef __SIZEOF_INT128__
    return (uint64_t)((u128)a * b % n);
#else
    return ref::mul(n, a, b);
#endif
}

uint64_t inverse_mod(uint64_t n, uint64_t a)
{
    uint64_t r = 1;
    for (uint64_t e = n - 2; e; e >>= 1) {
        if (e & 1)
            r = mul_mod(n, r, a);
        a = mul_mod(n, a, a);
    }
    return r;
}

// Gauss-Jordan elimination of M in reference arithmetic by blocks of kb
// pivots, as modn.cc's: a block ends after kb pivots or at a column without
// pivot, which the next block skips. Ticks the runs of block width kb. The
// rows below the pivots do not depend on whether those above are reduced,
// so one elimination serves all of them. The inverse ends with the
// column swaps of its row swaps, nr words each. Returns the rank.
uint32_t
model_elimination(uint64_t n, ref::Mat M, uint32_t kb, vector<Run> & runs)
{
    const uint32_t   nr = M.nrows, nc = M.ncols;
    uint32_t         r = 0;
    vector<uint32_t> perm(nr);
    for (uint32_t c = 0; c < nc && r < nr;) {
        const uint32_t c0 = c, W = nc - c0 < kb ? nc - c0 : kb;
        ref::Mat       Z(nr, W);    // the coefficients of the bulk
        for (uint32_t i = 0; i < nr; i++)
            for (uint32_t x = 0; x < W; x++)
                Z.at(i, x) = M.at(i, c0 + x);

        uint32_t b = 0;
        bool     gap = false;
        while (b < W && r + b < nr) {
            const uint32_t p = r + b, col = c0 + b;
            uint32_t       i = p;
            while (i < nr && M.at(i, col) == 0)
                i++;
            for (Run & u : runs)
                if (u.kb == kb && !u.done)
                    u.md.search(b, (i < nr ? i + 1 : nr) - p);
            if (i == nr) {
                for (Run & u : runs)
                    u.done |=
                        u.kb == kb && (u.op == P_DET || u.op == P_INVERSE);
                gap = true;
                break;
            }
            perm[p] = i;
            ref::swap_rows(M, i, p);
            ref::swap_rows(Z, i, p);
            const uint64_t s = inverse_mod(n, M.at(p, col));
            for (uint32_t j = col; j < nc; j++)
                M.at(p, j) = mul_mod(n, M.at(p, j), s);
            for (uint32_t k = 0; k < nr; k++) {
                const uint64_t y = M.at(k, col);
                if (k == p || y == 0)
                    continue;
                for (uint32_t j = col; j < nc; j++)
                    M.at(k, j) =
                        ref::sub(n, M.at(k, j), mul_mod(n, y, M.at(p, j)));
            }
            b++;
        }

        // G P, the bulk, U Q for the non-reduced form unless only rank or
        // determinant are wanted
        for (Run & u : runs) {
            if (u.kb != kb || u.done || b == 0)
                continue;
            const bool     inverse = u.op == P_INVERSE;
            const bool     reduced = inverse || u.op == P_REDUCED;
            const uint32_t cs = inverse ? 0 : c0 + b;
            u.md.product(b, b, cs, nc);
            if (u.tc)
                u.md.product(b, b, 0, u.tc);
            vector<bool> nonzero;
            for (uint32_t i = reduced ? 0 : r + b; i < nr; i++) {
                if (i >= r && i < r + b)
                    continue;
                bool z = false;
                for (uint32_t x = 0; x < b; x++)
                    z |= Z.at(i, x) != 0;
                nonzero.push_back(z);
            }
            u.md.bulk(nonzero, b, cs, nc, u.tc);
            if (u.op == P_ECHELON || u.op == P_PIVOTS) {
                u.md.product(b, b, c0 + b, nc);
                if (u.tc)
                    u.md.product(b, b, 0, u.tc);
            }
        }
        r += b;
        c = c0 + b + (gap ? 1 : 0);
    }
    for (Run & u : runs)
        if (u.kb == kb && !u.done && u.op == P_INVERSE && r == nr)
            for (uint32_t k = nr; k-- > 0;)
                if (perm[k] != k)
                    u.md.ticks.push_back(nr);
    return r;
}

// Inputs whose searches and bulk depend on the data
enum {
    D_LATE_PAIRS,    // all but the last 48 rows zero, every other column a
                     // copy of the one before: a column without pivot
                     // inside each block, long searches, rows without
                     // coefficients
    D_LATE_QUADS,    // the same, every fourth column a copy
    D_REVERSED,      // row nr - 1 - i starts at column i: pivots from below
    D_ZERO_COEF,     // E_ZERO_COEF
    D_GAPS,          // E_GAPS
    NUM_D_INPUTS
};

ref::Mat data_input(uint64_t n, int kind, uint32_t nr, uint32_t nc)
{
    if (kind == D_ZERO_COEF)
        return elim_input(n, E_ZERO_COEF, nr, nc);
    if (kind == D_GAPS)
        return elim_input(n, E_GAPS, nr, nc);
    ref::Mat m(nr, nc);
    if (kind == D_REVERSED) {
        for (uint32_t i = 0; i < nr; i++)
            for (uint32_t c = i; c < nc; c++)
                m.at(nr - 1 - i, c) =
                    c == i ? 1 + rnd() % (n - 1) : rnd_residue(n);
        return m;
    }
    const uint32_t every = kind == D_LATE_PAIRS ? 2 : 4;
    for (uint32_t i = nr - 48; i < nr; i++)
        for (uint32_t c = 0; c < nc; c++)
            m.at(i, c) =
                c % every == every - 1 ? m.at(i, c - 1) : rnd_residue(n);
    return m;
}

void data_polls(const Wmod &          q,
                const packmat_field * f,
                const ref::Mat &      A,
                int                   kind,
                uint32_t              blk)
{
    const uint32_t nr = A.nrows, nc = A.ncols, d = nr < nc ? nr : nc;
    const bool     square = nr == nc;
    packmat::wide_block_override = blk;

    // block widths of the echelon form and of the reduced form and the
    // inverse; the scratch of the echelon forms is laid out for the larger
    uint32_t kb[2];
    for (int red = 0; red < 2; red++)
        kb[red] = blk ? (blk < KB_MAX ? blk : KB_MAX)
                      : rule_kb(KB_QUARTERS[red], d);
    const uint32_t lay = kb[0] > kb[1] ? kb[0] : kb[1];

    vector<Run> runs;
    for (int op = P_ECHELON; op < NUM_P; op++) {
        if (!square && (op == P_DET || op == P_INVERSE))
            continue;
        const bool     red = op == P_REDUCED || op == P_INVERSE;
        const uint32_t tc = op == P_ECHELON || op == P_REDUCED
                                ? 1 + (uint32_t)(rnd() % 150)
                                : 0;
        const Run      u = { op, tc, kb[red],
                             Model(q, f, nr, nc, op == P_INVERSE ? kb[1] : lay),
                             false };
        runs.push_back(u);
    }
    const uint32_t rank0 = model_elimination(f->n, A, kb[0], runs);
    if (kb[1] != kb[0])
        model_elimination(f->n, A, kb[1], runs);

    Buf    a(words(f, nr, nc)), m(words(f, nr, nc)), t(words(f, nr, 150));
    Buf    dst(words(f, nr, nr));
    size_t bytes = packmat_rank_scratch(f, nr, nc);
    if (square && bytes < packmat_inverse_scratch(f, nr))
        bytes = packmat_inverse_scratch(f, nr);
    Scratch s(bytes);
    for (const Run & u : runs) {
        snprintf(where, sizeof(where),
                 "wide data poll counts: kind %u, n = %llu, %u x %u, input "
                 "%d, block %u, op %d",
                 f->kind, (unsigned long long)f->n, nr, nc, kind, blk, u.op);
        const packmat_mat va = load(f, a, A);
        packmat_mat       vm = m.view(f, nr, nc);
        packmat_copy(vm, va);
        packmat_mat      vt = load(f, t, random_mat(f->n, nr, u.tc));
        Poller           p = { 0, 0 };
        uint32_t         rank = ~0u;
        uint64_t         det = 0;
        vector<uint32_t> piv(d + 1);
        int              st;
        switch (u.op) {
        case P_ECHELON:
        case P_REDUCED:
            st = packmat_echelon(
                vm, &vt, u.op == P_REDUCED ? PACKMAT_ECHELON_REDUCED : 0, 0,
                &rank, 0, s.data(), count_poll, &p);
            break;
        case P_PIVOTS:
            st = packmat_echelon(vm, 0, 0, &piv[0], &rank, 0, s.data(),
                                 count_poll, &p);
            break;
        case P_RANK:
            st = packmat_rank(va, &rank, s.data(), count_poll, &p);
            break;
        case P_DET:
            st = packmat_determinant(va, &det, s.data(), count_poll, &p);
            break;
        default:
            st = packmat_inverse(dst.view(f, nr, nr), va, s.data(),
                                 count_poll, &p);
        }
        CHECK(st == (u.op == P_INVERSE && rank0 < nr ? PACKMAT_SINGULAR
                                                     : PACKMAT_OK));
        CHECK(u.op >= P_DET || rank == rank0);
        CHECK(u.op != P_DET || (det == 0) == (rank0 < nr));
        const bool copies = u.op == P_RANK || u.op >= P_DET;
        CHECK(p.calls ==
              (copies ? copy_polls(f, nr, nc) : 0) + polls_of(u.md.ticks));
        CHECK(s.ok());
    }
    packmat::wide_block_override = 0;
}

void test_data_polls()
{
    // the panels of 32-bit cells over M32 and M64, Winograd's and three
    // words
    for (size_t k : { 0, 3, 7, 9, 12 }) {
        const Wmod & q = WIDE[k];
        Field        F(q.kind, q.n, 0);
        const struct {
            int      kind;
            uint32_t nr, nc;
        } cases[] = {
            { D_LATE_PAIRS, 2000, 96 }, { D_LATE_QUADS, 2000, 96 },
            { D_REVERSED, 90, 90 },     { D_ZERO_COEF, 90, 90 },
            { D_ZERO_COEF, 300, 50 },   { D_GAPS, 90, 90 },
        };
        for (const auto & c : cases) {
            const ref::Mat A = data_input(q.n, c.kind, c.nr, c.nc);
            for (uint32_t blk : { 0u, 1u, 7u, KB_MAX })
                data_polls(q, F.f, A, c.kind, blk);
        }
    }
}

/****************************************************************************
**
**  Stops at every poll: the status, exactly that many polls, inputs
**  unchanged, and for packmat_echelon, which stops only between whole row
**  operations, T A = M
*/

enum { ECHELON, ECHELON_REDUCED, RANK, DETERMINANT, INVERSE };

// T * A = M, by the core's product
bool transforms(const packmat_field * f, Buf & t, const ref::Mat & A, Buf & m)
{
    const uint32_t nr = A.nrows, nc = A.ncols;
    Buf            a(words(f, nr, nc)), p(words(f, nr, nc));
    CHECK(mul_checked(p.view(f, nr, nc), t.view(f, nr, nr), load(f, a, A), 0,
                      0) == PACKMAT_OK);
    return packmat_equal(p.view(f, nr, nc), m.view(f, nr, nc));
}

void test_interrupt(const packmat_field * f, int op, uint32_t k, uint32_t low)
{
    snprintf(where, sizeof(where),
             "wide interrupt: kind %u, n = %llu, op %d, %u x %u, rank %u",
             f->kind, (unsigned long long)f->n, op, k, k, low);
    ref::Mat A = random_mat(f->n, k, k);
    if (low)
        A = ref::product(f->n, random_mat(f->n, k, low),
                         random_mat(f->n, low, k));
    Buf               a(words(f, k, k)), m(words(f, k, k)), t(words(f, k, k));
    const packmat_mat va = load(f, a, A);
    size_t            bytes = packmat_rank_scratch(f, k, k);
    if (bytes < packmat_determinant_scratch(f, k))
        bytes = packmat_determinant_scratch(f, k);
    if (bytes < packmat_inverse_scratch(f, k))
        bytes = packmat_inverse_scratch(f, k);
    Scratch s(bytes);

    unsigned polls = 0;
    for (unsigned stop = 0; stop == 0 || stop <= polls; stop++) {
        Poller      p = { 0, stop };
        packmat_mat vm = load(f, m, A);
        packmat_mat vt = load(f, t, ref::identity(k, k));
        uint32_t    rank = 0, piv[400];
        uint64_t    det = 0;
        int         st;
        switch (op) {
        case ECHELON:
        case ECHELON_REDUCED:
            st = packmat_echelon(vm, &vt,
                                 op == ECHELON ? 0 : PACKMAT_ECHELON_REDUCED,
                                 piv, &rank, &det, s.data(), count_poll, &p);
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
        CHECK(a.same(ref::pack(A, f->bits)) && a.guards_ok());
        CHECK(m.guards_ok() && t.guards_ok() && s.ok());
        CHECK(packmat_check_invariants(vm) && packmat_check_invariants(vt));
        if (op == ECHELON || op == ECHELON_REDUCED)
            CHECK(transforms(f, t, A, m));
        if (stop == 0) {
            polls = p.calls;
            CHECK(st == PACKMAT_OK && polls >= 4);
            continue;
        }
        CHECK(st == PACKMAT_INTERRUPTED && p.calls == stop);
    }
}

void test_interrupts()
{
    for (size_t k : { 3, 5, 9, 11 }) {
        Field F(WIDE[k].kind, WIDE[k].n, 0);
        for (int op = ECHELON; op <= INVERSE; op++)
            test_interrupt(F.f, op, 120, 0);
        // stops in searches that find no pivot
        test_interrupt(F.f, ECHELON, 300, 20);
        test_interrupt(F.f, RANK, 300, 20);
    }
}

}    // namespace

void test_wide()
{
    test_elimination();
    test_scratch();
    test_polls();
    test_data_polls();
    test_interrupts();
}
