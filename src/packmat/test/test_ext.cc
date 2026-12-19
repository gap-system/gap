/****************************************************************************
**
**  This file is part of GAP, a system for computational discrete algebra.
**
**  Copyright of GAP belongs to its developers, whose names are too numerous
**  to list here. Please refer to the COPYRIGHT file for details.
**
**  SPDX-License-Identifier: GPL-2.0-or-later
**
**  Unit tests of the kind EXT (ext.h, ext.cc): contexts; every operation
**  of packmat.h against a reference that computes cell by cell in GF(q),
**  with its own polynomial arithmetic and log tables, over fields whose
**  planes take each plane kind; the words against the planes of the
**  reference's coefficients; exact scratch; a stop at every poll.
*/

#include "common.h"

#include "../ext.h"

#if defined(PACKMAT_DEBUG) && !defined(_WIN32)
#define TEST_ASSERTIONS
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

using std::vector;

namespace {

/****************************************************************************
**
**  GF(q) by polynomials over GF(p) modulo the Conway polynomial
*/

struct Conway {
    uint32_t p, e;
    uint8_t  c[16];    // X^e + sum c[k] X^k
};

// GAP's Conway polynomials (src/finfield_conway.h); the planes take GF2,
// GF3, PK and M8
// clang-format off
const Conway FIELDS[] = {
    { 2, 2, { 1, 1 } },
    { 2, 3, { 1, 1 } },
    { 3, 2, { 2, 2 } },
    { 2, 4, { 1, 1 } },
    { 5, 2, { 2, 4 } },
    { 3, 3, { 1, 2 } },
    { 7, 2, { 3, 6 } },
    { 11, 2, { 2, 7 } },
    { 2, 8, { 1, 0, 1, 1, 1 } },
    { 3, 10, { 2, 1, 0, 0, 2, 2, 2 } },
    { 5, 6, { 2, 0, 1, 4, 1 } },
    { 7, 5, { 4, 1 } },
    { 251, 2, { 6, 242 } },
    { 2, 16, { 1, 0, 1, 1, 0, 1 } },
    { 2, 5, { 1, 0, 1 } },
    { 2, 10, { 1, 1, 1, 1, 0, 1, 1 } },
    { 2, 6, { 1, 1, 0, 1, 1 } },
    { 2, 7, { 1, 1 } },
    { 3, 4, { 2, 0, 0, 2 } },
    { 5, 3, { 3, 3 } },
    { 7, 3, { 4, 0, 6 } },
};
// clang-format on
const size_t NUM_FIELDS = sizeof(FIELDS) / sizeof(FIELDS[0]);

struct RefGF {
    uint32_t         p, e, q;
    uint32_t         c[16];
    vector<uint32_t> lg, ex;

    explicit RefGF(const Conway & cw) : p(cw.p), e(cw.e), q(1)
    {
        for (uint32_t k = 0; k < 16; k++)
            c[k] = k < e ? cw.c[k] : 0;
        for (uint32_t k = 0; k < e; k++)
            q *= p;
        lg.assign(q, 0);
        ex.assign(q, 0);
        uint64_t x = 1;
        for (uint32_t l = 0; l + 1 < q; l++) {
            ex[l] = (uint32_t)x;
            lg[x] = l;
            x = pmul(x, p);    // index p is x
        }
        ex[q - 1] = 1;
    }

    void dig(uint64_t a, uint32_t * d) const
    {
        for (uint32_t k = 0; k < e; k++, a /= p)
            d[k] = (uint32_t)(a % p);
    }

    uint32_t dig(uint64_t a, uint32_t k) const
    {
        uint32_t d[16];
        dig(a, d);
        return d[k];
    }

    uint64_t idx(const uint32_t * d) const
    {
        uint64_t a = 0;
        for (uint32_t k = e; k-- > 0;)
            a = a * p + d[k];
        return a;
    }

    uint64_t add(uint64_t a, uint64_t b) const
    {
        uint32_t x[16], y[16];
        dig(a, x);
        dig(b, y);
        for (uint32_t k = 0; k < e; k++)
            x[k] = (x[k] + y[k]) % p;
        return idx(x);
    }

    uint64_t neg(uint64_t a) const
    {
        uint32_t x[16];
        dig(a, x);
        for (uint32_t k = 0; k < e; k++)
            x[k] = (p - x[k]) % p;
        return idx(x);
    }

    uint64_t sub(uint64_t a, uint64_t b) const
    {
        return add(a, neg(b));
    }

    // schoolbook product of polynomials, then the top coefficients
    // replaced by -c; builds the log tables
    uint64_t pmul(uint64_t a, uint64_t b) const
    {
        uint32_t x[16], y[16], z[32] = { 0 };
        dig(a, x);
        dig(b, y);
        for (uint32_t i = 0; i < e; i++)
            for (uint32_t j = 0; j < e; j++)
                z[i + j] = (z[i + j] + x[i] * y[j]) % p;
        for (uint32_t t = 2 * e - 1; t-- > e;)
            for (uint32_t k = 0; k < e; k++)
                z[t - e + k] = (z[t - e + k] + (p - c[k]) * z[t]) % p;
        return idx(z);
    }

    uint64_t mul(uint64_t a, uint64_t b) const
    {
        if (a == 0 || b == 0)
            return 0;
        return ex[(lg[a] + lg[b]) % (q - 1)];
    }

    uint64_t inv(uint64_t a) const
    {
        return ex[(q - 1 - lg[a]) % (q - 1)];
    }

    uint64_t rank(uint64_t a) const
    {
        return a ? lg[a] + 1 : 0;
    }

    // random index, often in GF(p) or at the edges
    uint64_t random() const
    {
        switch (rnd() % 8) {
        case 0:
            return 0;
        case 1:
            return 1;
        case 2:
            return q - 1;
        case 3:
            return rnd() % p;
        default:
            return rnd() % q;
        }
    }
};

struct ExtCtx {
    RefGF                 R;
    vector<uint64_t>      mem;
    packmat_field *       f;
    const packmat_field * pf;    // a context of the plane kind

    explicit ExtCtx(const Conway & cw)
        : R(cw), mem(packmat_field_size(PACKMAT_EXT, R.q, 1) / 8 + 1)
    {
        f = reinterpret_cast<packmat_field *>(&mem[0]);
        CHECK(packmat_field_init_ext(f, R.q, cw.c) == PACKMAT_OK);
        CHECK(packmat_field_check(f));
        pf = 0;
    }
};

/****************************************************************************
**
**  Reference matrices over GF(q)
*/

ref::Mat rmat(const RefGF & R, uint32_t nr, uint32_t nc)
{
    ref::Mat m(nr, nc);
    for (size_t k = 0; k < m.e.size(); k++)
        m.e[k] = R.random();
    return m;
}

ref::Mat rsum(const RefGF & R, const ref::Mat & a, const ref::Mat & b)
{
    ref::Mat d = a;
    for (size_t k = 0; k < d.e.size(); k++)
        d.e[k] = R.add(a.e[k], b.e[k]);
    return d;
}

ref::Mat rscale(const RefGF & R, const ref::Mat & a, uint64_t s)
{
    ref::Mat d = a;
    for (size_t k = 0; k < d.e.size(); k++)
        d.e[k] = R.mul(a.e[k], s);
    return d;
}

ref::Mat rprod(const RefGF & R, const ref::Mat & a, const ref::Mat & b)
{
    ref::Mat d(a.nrows, b.ncols);
    for (uint32_t i = 0; i < a.nrows; i++)
        for (uint32_t j = 0; j < b.ncols; j++) {
            uint64_t x = 0;
            for (uint32_t k = 0; k < a.ncols; k++)
                x = R.add(x, R.mul(a.at(i, k), b.at(k, j)));
            d.at(i, j) = x;
        }
    return d;
}

ref::Mat rkron(const RefGF & R, const ref::Mat & a, const ref::Mat & b)
{
    ref::Mat d(a.nrows * b.nrows, a.ncols * b.ncols);
    for (uint32_t i = 0; i < a.nrows; i++)
        for (uint32_t j = 0; j < a.ncols; j++)
            for (uint32_t k = 0; k < b.nrows; k++)
                for (uint32_t l = 0; l < b.ncols; l++)
                    d.at(i * b.nrows + k, j * b.ncols + l) =
                        R.mul(a.at(i, j), b.at(k, l));
    return d;
}

// echelon.cc's rule: the first row with a nonzero entry is the pivot row,
// normed, then the column cleared below it (and above, if reduced)
struct REchelon {
    ref::Mat         m, t;
    vector<uint32_t> piv;
    uint64_t         det;
};

REchelon recholon(const RefGF & R, const ref::Mat & a, bool reduced)
{
    REchelon r = { a, ref::identity(a.nrows, a.nrows), {}, 1 };
    bool     odd = false;
    uint32_t rk = 0;
    for (uint32_t c = 0; c < a.ncols && rk < a.nrows; c++) {
        uint32_t i = rk;
        while (i < a.nrows && r.m.at(i, c) == 0)
            i++;
        if (i == a.nrows)
            continue;
        if (i != rk) {
            ref::swap_rows(r.m, i, rk);
            ref::swap_rows(r.t, i, rk);
            odd = !odd;
        }
        const uint64_t x = r.m.at(rk, c), inv = R.inv(x);
        r.det = R.mul(r.det, x);
        for (uint32_t j = 0; j < a.ncols; j++)
            r.m.at(rk, j) = R.mul(r.m.at(rk, j), inv);
        for (uint32_t j = 0; j < a.nrows; j++)
            r.t.at(rk, j) = R.mul(r.t.at(rk, j), inv);
        for (uint32_t k = reduced ? 0 : rk + 1; k < a.nrows; k++) {
            const uint64_t y = r.m.at(k, c);
            if (k == rk || y == 0)
                continue;
            const uint64_t s = R.neg(y);
            for (uint32_t j = 0; j < a.ncols; j++)
                r.m.at(k, j) = R.add(r.m.at(k, j), R.mul(s, r.m.at(rk, j)));
            for (uint32_t j = 0; j < a.nrows; j++)
                r.t.at(k, j) = R.add(r.t.at(k, j), R.mul(s, r.t.at(rk, j)));
        }
        r.piv.push_back(c);
        rk++;
    }
    if (a.nrows != a.ncols || rk < a.nrows)
        r.det = 0;
    else if (odd)
        r.det = R.neg(r.det);
    return r;
}

/****************************************************************************
**
**  Words: plane k holds the coefficients of x^k, in the plane kind's layout
*/

vector<uint64_t> ext_pack(const ExtCtx & X, const ref::Mat & m)
{
    vector<uint64_t> w;
    vector<uint32_t> digits(m.e.size() * X.R.e);
    for (size_t t = 0; t < m.e.size(); t++)
        X.R.dig(m.e[t], &digits[t * X.R.e]);
    for (uint32_t k = 0; k < X.R.e; k++) {
        ref::Mat d(m.nrows, m.ncols);
        for (size_t t = 0; t < m.e.size(); t++)
            d.e[t] = digits[t * X.R.e + k];
        const vector<uint64_t> pw = X.R.p == 3
                                        ? ref::pack_planes(d)
                                        : ref::pack(d, X.f->bits / X.R.e);
        w.insert(w.end(), pw.begin(), pw.end());
    }
    return w;
}

ref::Mat entries(packmat_mat v)
{
    ref::Mat e(v.nrows, v.ncols);
    for (uint32_t i = 0; i < v.nrows; i++)
        for (uint32_t j = 0; j < v.ncols; j++)
            e.at(i, j) = packmat_mat_get(v, i, j);
    return e;
}

struct Obj {
    Buf         b;
    packmat_mat v;

    Obj(const ExtCtx & X, const ref::Mat & m)
        : b((size_t)packmat_matrix_words(X.f, m.nrows, m.ncols))
    {
        v = b.view(X.f, m.nrows, m.ncols);
        for (size_t t = 0; t < b.words; t++)
            b.data()[t] = rnd();
        packmat_zero(v);
        for (uint32_t i = 0; i < m.nrows; i++)
            for (uint32_t j = 0; j < m.ncols; j++)
                packmat_mat_set(v, i, j, m.at(i, j));
    }

    // garbage
    Obj(const ExtCtx & X, uint32_t nr, uint32_t nc)
        : b((size_t)packmat_matrix_words(X.f, nr, nc))
    {
        v = b.view(X.f, nr, nc);
        for (size_t t = 0; t < b.words; t++)
            b.data()[t] = rnd();
    }

    // exactly m, in the layout of planes
    bool holds(const ExtCtx & X, const ref::Mat & m)
    {
        return b.same(ext_pack(X, m)) && b.guards_ok() &&
               packmat_check_invariants(v) && entries(v).e == m.e;
    }

  private:
    Obj(const Obj &);
    Obj & operator=(const Obj &);
};

/****************************************************************************
**
**  Contexts
*/

void test_contexts()
{
    snprintf(where, sizeof(where), "EXT contexts");
    CHECK(packmat_choose_kind(2, 2) == PACKMAT_EXT);
    CHECK(packmat_choose_kind(2, 16) == PACKMAT_EXT);
    CHECK(packmat_choose_kind(2, 17) == PACKMAT_NO_KIND);
    CHECK(packmat_choose_kind(3, 10) == PACKMAT_EXT);
    CHECK(packmat_choose_kind(3, 11) == PACKMAT_NO_KIND);
    CHECK(packmat_choose_kind(251, 2) == PACKMAT_EXT);
    CHECK(packmat_choose_kind(257, 2) == PACKMAT_NO_KIND);
    CHECK(packmat_choose_kind(4, 2) == PACKMAT_NO_KIND);
    CHECK(packmat_choose_kind(256, 2) == PACKMAT_NO_KIND);
    CHECK(packmat_choose_kind(1, 2) == PACKMAT_NO_KIND);
    CHECK(packmat_choose_kind(0, 2) == PACKMAT_NO_KIND);
    CHECK(packmat_choose_kind(2, 0xffffffffu) == PACKMAT_NO_KIND);
    CHECK(packmat_choose_kind(4, 1) == PACKMAT_M8);

    // GF(2^e), e <= 8, with the rows of M_s
    const uint64_t qs[] = { 4, 8, 9, 256, 512, 65536, 63001, 59049 };
    for (uint64_t q : qs) {
        const bool rows = q <= 256 && q % 3 && q % 7;
        CHECK(packmat_field_size(PACKMAT_EXT, q, 1) ==
              sizeof(packmat_field) + 80 + 3 * ((2 * q + 7) / 8 * 8) +
                  (rows ? 8 * q : 0));
        CHECK(packmat_field_size(PACKMAT_EXT, q, 0) == 0);
    }
    const uint64_t bad[] = { 0,  1,   2,     3,      5,     6,    7,
                             12, 257, 65537, 131072, 65521, 66049 };
    for (uint64_t q : bad)
        CHECK(packmat_field_size(PACKMAT_EXT, q, 1) == 0);

    // the generic init does not make EXT; polynomials that are not
    // primitive, or coefficients beyond p, fail
    vector<uint64_t> mem(packmat_field_size(PACKMAT_EXT, 16, 1) / 8 + 1);
    packmat_field *  f = reinterpret_cast<packmat_field *>(&mem[0]);
    CHECK(packmat_field_init(f, PACKMAT_EXT, 16, 1) == PACKMAT_INVALID);
    const uint8_t not_irred[] = { 1, 0 };         // X^2 + 1 over GF(2)
    const uint8_t not_prim[] = { 1, 1, 1, 1 };    // order 5
    const uint8_t too_big[] = { 1, 2 };           // over GF(2)
    const uint8_t prim16[] = { 1, 1, 0, 0 };
    CHECK(packmat_field_init_ext(f, 4, not_irred) == PACKMAT_INVALID);
    CHECK(packmat_field_init_ext(f, 16, not_prim) == PACKMAT_INVALID);
    CHECK(packmat_field_init_ext(f, 4, too_big) == PACKMAT_INVALID);
    CHECK(packmat_field_init_ext(f, 6, prim16) == PACKMAT_INVALID);
    CHECK(packmat_field_init_ext(f, 16, prim16) == PACKMAT_OK);
    CHECK(packmat_field_check(f));
    CHECK(f->kind == PACKMAT_EXT && f->degree == 4 && f->n == 16 &&
          f->prime == 1 && f->bits == 4 && f->cpw == 64 && f->ranked == 1);

    // every corruption fails the check
    const size_t     bytes = packmat_field_size(PACKMAT_EXT, 16, 1);
    vector<uint64_t> good(mem);
    for (size_t b = 0; b < bytes; b++) {
        snprintf(where, sizeof(where), "EXT context, byte %zu", b);
        mem = good;
        f = reinterpret_cast<packmat_field *>(&mem[0]);
        reinterpret_cast<unsigned char *>(f)[b] ^= 0x10;
        // padding: the struct has none; the tables are padded to words
        CHECK(!packmat_field_check(f));
    }

    // each field of the tests: tables, rank order, plane kinds
    for (size_t t = 0; t < NUM_FIELDS; t++) {
        snprintf(where, sizeof(where), "EXT context GF(%u^%u)", FIELDS[t].p,
                 FIELDS[t].e);
        ExtCtx           X(FIELDS[t]);
        const uint16_t * rank = packmat_field_rank(X.f);
        for (uint64_t c = 0; c < X.R.q; c++)
            CHECK(rank[c] == X.R.rank(c));
        for (int k = 0; k < 1000; k++) {
            const uint64_t a = rnd() % X.R.q, b = rnd() % X.R.q;
            CHECK(X.R.mul(a, b) == X.R.pmul(a, b));
        }
        const uint32_t p = FIELDS[t].p;
        const int      want = p == 2   ? PACKMAT_GF2
                              : p == 3 ? PACKMAT_GF3
                              : p < 11 ? PACKMAT_PK
                                       : PACKMAT_M8;
        CHECK(X.f->cpw == (want == PACKMAT_PK   ? 16u
                           : want == PACKMAT_M8 ? 8u
                                                : 64u));
        CHECK(packmat_choose_kind(p, FIELDS[t].e) == PACKMAT_EXT);
        CHECK(packmat_field_characteristic(X.f) == p);
        uint8_t cw[16];
        CHECK(packmat_field_conway(X.f, cw) == FIELDS[t].e &&
              memcmp(cw, FIELDS[t].c, FIELDS[t].e) == 0);
        // rows[s]: bit j of byte k the coefficient of x^k in s x^j
        if (p != 2 || FIELDS[t].e > 8)
            continue;
        const uint64_t * rows = packmat::ext_rows(X.f);
        bool             ok = true;
        for (uint64_t s = 0; s < X.R.q; s++) {
            uint64_t r = 0;
            for (uint32_t j = 0; j < X.R.e; j++)
                for (uint32_t k = 0; k < X.R.e; k++)
                    r |= (uint64_t)X.R.dig(X.R.mul(s, X.R.ex[j]), k)
                         << (8 * k + j);
            ok = ok && rows[s] == r;
        }
        CHECK(ok);
    }
    vector<uint64_t> m6(packmat_field_size(PACKMAT_M8, 6, 0) / 8 + 1);
    packmat_field *  z6 = reinterpret_cast<packmat_field *>(&m6[0]);
    packmat_field_init(z6, PACKMAT_M8, 6, 0);
    CHECK(packmat_field_characteristic(z6) == 6);
    uint8_t cw[16];
    CHECK(packmat_field_conway(z6, cw) == 0);
}

/****************************************************************************
**
**  Every operation on one shape
*/

uint64_t pick_scalar(const RefGF & R, int k)
{
    switch (k) {
    case 0:
        return 0;
    case 1:
        return 1;
    case 2:
        return R.p - 1;
    case 3:
        return R.p;    // x
    case 4:
        return R.q - 1;
    case 5:
        return rnd() % R.p;
    default:
        return R.random();
    }
}

const int NUM_SCALARS = 8;

void ext_shape(const ExtCtx & X, uint32_t nr, uint32_t nc)
{
    snprintf(where, sizeof(where), "EXT GF(%u^%u): %u x %u", X.R.p, X.R.e, nr,
             nc);
    const RefGF &  R = X.R;
    const ref::Mat A = rmat(R, nr, nc), B = rmat(R, nr, nc);

    // entries and whole objects
    {
        Obj a(X, A), b(X, B);
        CHECK(a.holds(X, A) && b.holds(X, B));
        Obj d(X, nr, nc);
        packmat_add(d.v, a.v, b.v);
        CHECK(d.holds(X, rsum(R, A, B)));
        packmat_sub(d.v, a.v, b.v);
        ref::Mat AmB = A;
        for (size_t k = 0; k < A.e.size(); k++)
            AmB.e[k] = R.sub(A.e[k], B.e[k]);
        CHECK(d.holds(X, AmB));
        packmat_neg(d.v, a.v);
        CHECK(d.holds(X, rscale(R, A, R.neg(1))));
        for (int k = 0; k < NUM_SCALARS; k++) {
            const uint64_t s = pick_scalar(R, k);
            packmat_scale(d.v, a.v, s);
            CHECK(d.holds(X, rscale(R, A, s)));
            Obj c(X, B);
            packmat_addmul(c.v, a.v, s);
            CHECK(c.holds(X, rsum(R, B, rscale(R, A, s))));
            packmat_addmul(c.v, c.v, s);    // c += s c
            CHECK(c.holds(
                X, rscale(R, rsum(R, B, rscale(R, A, s)), R.add(1, s))));
            Obj e(X, A);
            packmat_scale(e.v, e.v, s);
            CHECK(e.holds(X, rscale(R, A, s)));
        }
        packmat_add(a.v, a.v, a.v);
        CHECK(a.holds(X, rsum(R, A, A)));
        packmat_sub(a.v, a.v, a.v);
        CHECK(packmat_is_zero(a.v) && a.holds(X, ref::Mat(nr, nc)));

        Obj c(X, A);
        CHECK(packmat_weight(c.v) == ref::weight(A));
        CHECK(packmat_distance(c.v, b.v) == ref::distance(A, B));
        CHECK(packmat_equal(c.v, b.v) == (A.e == B.e));
        CHECK(packmat_is_zero(c.v) == (ref::weight(A) == 0));
        vector<uint16_t> rk(R.q);
        for (uint64_t x = 0; x < R.q; x++)
            rk[x] = (uint16_t)R.rank(x);
        CHECK(packmat_compare(c.v, b.v) == ref::compare(A, B, &rk[0]));
        CHECK(packmat_compare(b.v, c.v) == ref::compare(B, A, &rk[0]));
        CHECK(packmat_compare(c.v, c.v) == 0);
        if (nr > 0 && nc > 0) {
            // one cell apart
            ref::Mat       A2 = A;
            const uint32_t i = (uint32_t)(rnd() % nr),
                           j = (uint32_t)(rnd() % nc);
            A2.at(i, j) = R.random();
            Obj c2(X, A2);
            CHECK(packmat_compare(c.v, c2.v) == ref::compare(A, A2, &rk[0]));
        }
        CHECK(packmat_hash(c.v) == ref_hash(nr, nc, c.b.data(), c.b.words));
        packmat_identity(d.v);
        CHECK(d.holds(X, ref::identity(nr, nc)));
        CHECK(packmat_is_identity(d.v) == (nr == nc));
        if (nr == nc && nr > 0) {
            ref::Mat I = ref::identity(nr, nc);
            I.at(0, nc - 1) = nc > 1 ? R.p : R.p + 1;
            Obj g(X, I);
            CHECK(!packmat_is_identity(g.v));
        }
    }

    // rows, columns, copies
    if (nr > 0 && nc > 0) {
        Obj            a(X, A);
        ref::Mat       W = A;
        const uint32_t i = (uint32_t)(rnd() % nr), j = (uint32_t)(rnd() % nr);
        const uint32_t c = (uint32_t)(rnd() % nc), e = (uint32_t)(rnd() % nc);
        for (int k = 0; k < NUM_SCALARS; k++) {
            const uint64_t s = pick_scalar(R, k);
            packmat_add_rows(a.v, i, j, s);
            for (uint32_t t = 0; t < nc; t++)
                W.at(i, t) = R.add(W.at(i, t), R.mul(s, W.at(j, t)));
            CHECK(a.holds(X, W));
            packmat_add_rows(a.v, j, j, s);
            for (uint32_t t = 0; t < nc; t++)
                W.at(j, t) = R.mul(W.at(j, t), R.add(1, s));
            CHECK(a.holds(X, W));
            packmat_add_cols(a.v, c, e, s);
            for (uint32_t t = 0; t < nr; t++)
                W.at(t, c) = R.add(W.at(t, c), R.mul(s, W.at(t, e)));
            CHECK(a.holds(X, W));
            packmat_add_cols(a.v, e, e, s);
            for (uint32_t t = 0; t < nr; t++)
                W.at(t, e) = R.mul(W.at(t, e), R.add(1, s));
            CHECK(a.holds(X, W));
            packmat_mult_row(a.v, j, s);
            for (uint32_t t = 0; t < nc; t++)
                W.at(j, t) = R.mul(W.at(j, t), s);
            CHECK(a.holds(X, W));
            packmat_mult_col(a.v, e, s);
            for (uint32_t t = 0; t < nr; t++)
                W.at(t, e) = R.mul(W.at(t, e), s);
            CHECK(a.holds(X, W));
            if (k == 3) {
                // refill, so that the scalars do not zero everything
                for (size_t t = 0; t < W.e.size(); t++)
                    W.e[t] = R.random();
                for (uint32_t r = 0; r < nr; r++)
                    for (uint32_t t = 0; t < nc; t++)
                        packmat_mat_set(a.v, r, t, W.at(r, t));
            }
        }
        packmat_swap_rows(a.v, i, j);
        ref::swap_rows(W, i, j);
        CHECK(a.holds(X, W));
        packmat_swap_cols(a.v, c, e);
        ref::swap_cols(W, c, e);
        CHECK(a.holds(X, W));
        CHECK(packmat_position_nonzero_in_row(a.v, i, c) ==
              ref::position_nonzero(W, i, c));

        Obj t(X, nc, nr);
        packmat_transpose(t.v, a.v);
        CHECK(t.holds(X, ref::transpose(W)));

        const uint32_t   sr = 1 + (uint32_t)(rnd() % nr);
        const uint32_t   sc = 1 + (uint32_t)(rnd() % nc);
        vector<uint32_t> ri(sr), ci(sc);
        for (uint32_t q = 0; q < sr; q++)
            ri[q] = (uint32_t)(rnd() % nr);
        for (uint32_t q = 0; q < sc; q++)
            ci[q] = (uint32_t)(rnd() % nc);
        Obj x(X, sr, sc);
        packmat_extract_submatrix(x.v, a.v, packmat_indices(&ri[0], sr),
                                  packmat_indices(&ci[0], sc));
        CHECK(x.holds(X, ref::submatrix(W, ri, ci)));
        Obj            b(X, B);
        ref::Mat       V = B;
        const uint32_t off = (uint32_t)(rnd() % (nc - sc + 1));
        packmat_copy_submatrix(b.v, x.v, packmat_range(0, sr),
                               packmat_range(0, sr), packmat_range(off, sc),
                               packmat_range(0, sc));
        for (uint32_t r = 0; r < sr; r++)
            for (uint32_t q = 0; q < sc; q++)
                V.at(r, off + q) = W.at(ri[r], ci[q]);
        CHECK(b.holds(X, V));

        // vectors
        ref::Mat Wi(1, nc);
        for (uint32_t q = 0; q < nc; q++)
            Wi.at(0, q) = W.at(i, q);
        Obj v(X, 1, nc);
        packmat_copy_row_to_vector(v.v, a.v, i);
        CHECK(v.holds(X, Wi));
        ref::Mat       U = rmat(R, 1, nc);
        Obj            w(X, U);
        const uint32_t lo = c < e ? c : e, hi = c < e ? e : c;
        for (int k = 0; k < NUM_SCALARS; k++) {
            const uint64_t s = pick_scalar(R, k);
            packmat_vec_addmul(w.v, v.v, s, lo, hi);
            for (uint32_t q = lo; q < hi; q++)
                U.at(0, q) = R.add(U.at(0, q), R.mul(s, Wi.at(0, q)));
            CHECK(w.holds(X, U));
            packmat_vec_addmul(w.v, w.v, s, c, nc);
            for (uint32_t q = c; q < nc; q++)
                U.at(0, q) = R.mul(U.at(0, q), R.add(1, s));
            CHECK(w.holds(X, U));
            if (k == 2)
                for (uint32_t q = 0; q < nc; q++)
                    packmat_vec_set(w.v, q, U.at(0, q) = R.random());
        }
        const uint64_t s = pick_scalar(R, 6);
        packmat_vec_scale(w.v, s, c, nc);
        for (uint32_t q = c; q < nc; q++)
            U.at(0, q) = R.mul(U.at(0, q), s);
        CHECK(w.holds(X, U));
        uint64_t dot = 0;
        for (uint32_t q = 0; q < nc; q++)
            dot = R.add(dot, R.mul(Wi.at(0, q), U.at(0, q)));
        CHECK(packmat_vec_dot(v.v, w.v) == dot);
        CHECK(packmat_vec_position_nonzero(w.v, c) ==
              ref::position_nonzero(U, 0, c));
        CHECK(packmat_vec_position_last_nonzero(w.v) ==
              ref::position_last_nonzero(U, 0));
        const uint32_t pos = ref::position_nonzero(U, 0, 0);
        const int      st = packmat_vec_normalize(w.v);
        if (pos == nc) {
            CHECK(st == PACKMAT_ZERO);
        }
        else {
            CHECK(st == PACKMAT_OK);
            const uint64_t inv = R.inv(U.at(0, pos));
            for (uint32_t q = pos; q < nc; q++)
                U.at(0, q) = R.mul(U.at(0, q), inv);
        }
        CHECK(w.holds(X, U));
        if (i > 0) {
            packmat_copy_vector_to_row(a.v, i, w.v);
            for (uint32_t q = 0; q < nc; q++)
                W.at(i, q) = U.at(0, q);
            CHECK(a.holds(X, W));
        }
    }

    // products: A B^T, v A, A v; Kronecker of small ones
    {
        Obj      a(X, A);
        ref::Mat Bt = ref::transpose(B);
        Obj      bt(X, Bt);
        Obj      d(X, nr, nr);
        CHECK(mul_checked(d.v, a.v, bt.v, 0, 0) == PACKMAT_OK);
        CHECK(d.holds(X, rprod(R, A, Bt)));
        const ref::Mat V = rmat(R, 1, nr);
        Obj            v(X, V), x(X, 1, nc);
        CHECK(vec_mul_mat_checked(x.v, v.v, a.v, 0, 0) == PACKMAT_OK);
        CHECK(x.holds(X, rprod(R, V, A)));
        const ref::Mat U = rmat(R, 1, nc);
        Obj            w(X, U), y(X, 1, nr);
        CHECK(packmat_mat_mul_vec(y.v, a.v, w.v, 0, 0) == PACKMAT_OK);
        CHECK(y.holds(X, ref::transpose(rprod(R, A, ref::transpose(U)))));
        if (nr <= 5 && nc <= 9) {
            Obj b(X, B), k(X, nr * nr, nc * nc);
            CHECK(packmat_kronecker(k.v, a.v, b.v, 0, 0) == PACKMAT_OK);
            CHECK(k.holds(X, rkron(R, A, B)));
        }
    }

    // elimination, with exact scratch
    {
        const bool       red = rnd() % 2;
        const REchelon   E = recholon(R, A, red);
        const uint32_t   dmin = nr < nc ? nr : nc;
        Obj              a(X, A), t(X, ref::identity(nr, nr));
        vector<uint32_t> piv(dmin + 1, ~0u);
        uint32_t         rank = ~0u;
        {
            Scratch sc(packmat_echelon_scratch(X.f, nr, nc));
            CHECK(packmat_echelon(a.v, &t.v,
                                  red ? PACKMAT_ECHELON_REDUCED : 0, &piv[0],
                                  &rank, 0, sc.data(), 0, 0) == PACKMAT_OK &&
                  sc.ok());
        }
        CHECK(rank == E.piv.size());
        piv.resize(rank <= dmin ? rank : 0);
        CHECK(piv == E.piv);
        CHECK(a.holds(X, E.m));
        CHECK(t.holds(X, E.t));

        Obj c(X, A);
        {
            Scratch  sc(packmat_rank_scratch(X.f, nr, nc));
            uint32_t q = ~0u;
            CHECK(packmat_rank(c.v, &q, sc.data(), 0, 0) == PACKMAT_OK &&
                  q == rank && sc.ok());
        }
        CHECK(c.holds(X, A));
        if (nr != nc)
            return;
        {
            Scratch  sc(packmat_determinant_scratch(X.f, nr));
            uint64_t det = ~0ull;
            CHECK(packmat_determinant(c.v, &det, sc.data(), 0, 0) ==
                      PACKMAT_OK &&
                  sc.ok() && det == E.det);
        }
        Obj d(X, nr, nr);
        {
            Scratch   sc(packmat_inverse_scratch(X.f, nr));
            const int st = packmat_inverse(d.v, c.v, sc.data(), 0, 0);
            CHECK(sc.ok());
            CHECK(st == (E.det ? PACKMAT_OK : PACKMAT_SINGULAR));
            CHECK(packmat_check_invariants(d.v));
            if (st == PACKMAT_OK)
                CHECK(d.holds(X, recholon(R, A, true).t));
        }
        CHECK(c.holds(X, A));
    }
}

/****************************************************************************
**
**  Interrupts: a stop at every poll leaves valid outputs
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

// op(poll data) returns a status, `done` when it runs to the end; ok()
// checks the outputs. Every stop from the first to the last poll, or about
// 30 of them and the last if there are more than 60; at least `min` polls.
template <class Op, class Ok>
void stops(const char * name, Op op, Ok ok, unsigned min, int done = 0)
{
    Poller p = { 0, 0 };
    CHECK(op(&p) == done);
    CHECK(ok());
    const unsigned n = p.calls;
    if (n < min)
        fprintf(stderr, "%s: %s: %u polls, expected %u\n", where, name, n,
                min);
    CHECK(n >= min);
    const unsigned step = n > 60 ? n / 30 : 1;
    for (unsigned k = 1; k <= n; k = k + step <= n || k == n ? k + step : n) {
        Poller q = { 0, k };
        CHECK(op(&q) == PACKMAT_INTERRUPTED);
        CHECK(q.calls == k);
        CHECK(ok());
    }
    Poller r = { 0, 0 };
    CHECK(op(&r) == done && r.calls == n);
}

// T * S = M, for the echelon form M of S with transformation T
bool transforms(const RefGF &    R,
                packmat_mat      t,
                const ref::Mat & S,
                packmat_mat      m)
{
    return rprod(R, entries(t), S).e == entries(m).e;
}

// n x n products and elimination, and v * M, M * v on a big x big M; a
// Kronecker product of 4 x 4 and kb x kb
void test_polls(const ExtCtx & X, uint32_t n, uint32_t big, uint32_t kb)
{
    snprintf(where, sizeof(where), "EXT polls GF(%u^%u): %u, %u, %u", X.R.p,
             X.R.e, n, big, kb);
    const RefGF &  R = X.R;
    const ref::Mat A = rmat(R, n, n), B = rmat(R, n, n);
    Obj            a(X, A), b(X, B), d(X, n, n);
    Scratch        sm(packmat_mul_scratch(X.f, n, n, n));
    stops(
        "mul",
        [&](Poller * p) {
            return packmat_mul(d.v, a.v, b.v, sm.data(), count_poll, p);
        },
        [&]() { return packmat_check_invariants(d.v) && sm.ok(); }, 1);
    CHECK(d.holds(X, rprod(R, A, B)));

    const ref::Mat M = rmat(R, big, big), V = rmat(R, 1, big);
    Obj            m(X, M), v(X, V), w(X, 1, big);
    Scratch        sv(packmat_mul_scratch(X.f, 1, big, big));
    stops(
        "v * M",
        [&](Poller * p) {
            return packmat_vec_mul_mat(w.v, v.v, m.v, sv.data(), count_poll,
                                       p);
        },
        [&]() { return packmat_check_invariants(w.v) && sv.ok(); }, 1);
    CHECK(w.holds(X, rprod(R, V, M)));
    stops(
        "M * v",
        [&](Poller * p) {
            return packmat_mat_mul_vec(w.v, m.v, v.v, count_poll, p);
        },
        [&]() { return packmat_check_invariants(w.v); }, 1);
    CHECK(w.holds(X, ref::transpose(rprod(R, M, ref::transpose(V)))));

    Obj      inv(X, n, n);
    Scratch  sr(packmat_rank_scratch(X.f, n, n));
    uint32_t rank;
    stops(
        "rank",
        [&](Poller * p) {
            return packmat_rank(a.v, &rank, sr.data(), count_poll, p);
        },
        [&]() { return sr.ok(); }, 1);
    Scratch        si(packmat_inverse_scratch(X.f, n));
    const REchelon E = recholon(R, A, true);
    stops(
        "inverse",
        [&](Poller * p) {
            return packmat_inverse(inv.v, a.v, si.data(), count_poll, p);
        },
        [&]() { return packmat_check_invariants(inv.v) && si.ok(); }, 1,
        E.det ? PACKMAT_OK : PACKMAT_SINGULAR);
    CHECK(a.holds(X, A));
    if (E.det)
        CHECK(inv.holds(X, E.t));

    // after a stop, T * A = the matrix, checked at the first stops
    Obj      t(X, n, n);
    Scratch  se(packmat_echelon_scratch(X.f, n, n));
    unsigned checked = 0;
    stops(
        "echelon",
        [&](Poller * p) {
            Obj e(X, A);
            packmat_identity(t.v);
            uint32_t  r;
            const int st = packmat_echelon(e.v, &t.v, 0, 0, &r, 0, se.data(),
                                           count_poll, p);
            if (st == PACKMAT_INTERRUPTED && checked++ < 3)
                CHECK(transforms(R, t.v, A, e.v));
            return st;
        },
        [&]() { return packmat_check_invariants(t.v) && se.ok(); }, 1);

    const ref::Mat C = rmat(R, 4, 4), D = rmat(R, kb, kb);
    Obj            c(X, C), dd(X, D), kr(X, 4 * kb, 4 * kb);
    stops(
        "kronecker",
        [&](Poller * p) {
            return packmat_kronecker(kr.v, c.v, dd.v, count_poll, p);
        },
        [&]() { return packmat_check_invariants(kr.v); }, 1);
    CHECK(kr.holds(X, rkron(R, C, D)));
}

// v * M stopped at its first poll leaves a valid object where there was
// garbage: rows of M over many units, in shared units, and of 8 cells
void test_vec_mul_stop()
{
    const struct {
        size_t   t;
        uint32_t nc;
    } cases[] = { { 3, 100 }, { 2, 20 }, { 4, 5 }, { 8, 8 } };
    for (const auto & c : cases) {
        const ExtCtx   X(FIELDS[c.t]);
        const uint32_t k = 1u << 16;
        snprintf(where, sizeof(where), "v * M stopped, GF(%u^%u), %u columns",
                 X.R.p, X.R.e, c.nc);
        const ref::Mat M = rmat(X.R, k, c.nc), V = rmat(X.R, 1, k);
        Obj            m(X, M), v(X, V), w(X, 1, c.nc);
        Poller         p = { 0, 1 };
        CHECK(packmat_mul_scratch(X.f, 1, k, c.nc) == 0);
        CHECK(packmat_vec_mul_mat(w.v, v.v, m.v, 0, count_poll, &p) ==
              PACKMAT_INTERRUPTED);
        CHECK(p.calls == 1 && packmat_check_invariants(w.v));
        CHECK(packmat_vec_mul_mat(w.v, v.v, m.v, 0, 0, 0) == PACKMAT_OK);
        CHECK(w.holds(X, rprod(X.R, V, M)));
    }
}

// Products poll about once per 2^16 word operations (POLL_WORK). Thin M
// (at most cpw/2 columns, rows that share units): at least once per 2^16
// words of M, each read for its row. Wide M over GF2 planes: M * v ANDs
// each word of M with e planes of v, v * M adds a row for about e/2 of
// the coefficients of v_i; at least half of that. v * M by bytes (GF2
// planes, 5 <= e <= 8, at most 8 columns) counts 2e a row of M, 42 a word
// at 3 columns; at least 20.
void test_product_polls()
{
    const struct {
        size_t   t;
        uint32_t rows, cols;
        unsigned mv, vm;    // ops per word of M, times 2, for M * v, v * M
    } cases[] = {
        { 0, 1u << 17, 32, 2, 2 },  { 0, 1u << 20, 3, 2, 2 },
        { 8, 1u << 15, 32, 2, 2 },  { 8, 1u << 20, 3, 2, 40 },
        { 2, 1u << 16, 32, 2, 2 },  { 2, 1u << 19, 3, 2, 2 },
        { 4, 1u << 17, 8, 2, 2 },   { 4, 1u << 18, 3, 2, 2 },
        { 2, 1u << 18, 8, 2, 2 },   { 14, 1u << 16, 20, 2, 2 },
        { 14, 1u << 20, 3, 2, 40 }, { 13, 600, 600, 16, 8 },
        { 8, 1000, 1000, 8, 4 },
    };
    for (const auto & c : cases) {
        const ExtCtx  X(FIELDS[c.t]);
        const RefGF & R = X.R;
        snprintf(where, sizeof(where), "EXT product polls GF(%u^%u): %u x %u",
                 R.p, R.e, c.rows, c.cols);
        const ref::Mat M = rmat(R, c.rows, c.cols), V = rmat(R, 1, c.cols),
                       U = rmat(R, 1, c.rows);
        Obj m(X, M), v(X, V), u(X, U), w(X, 1, c.rows), x(X, 1, c.cols);
        const uint64_t words = packmat_matrix_words(X.f, c.rows, c.cols);
        stops(
            "M * v",
            [&](Poller * p) {
                return packmat_mat_mul_vec(w.v, m.v, v.v, count_poll, p);
            },
            [&]() { return packmat_check_invariants(w.v); },
            (unsigned)(words * c.mv / 2 >> 16));
        CHECK(w.holds(X, ref::transpose(rprod(R, M, ref::transpose(V)))));
        Scratch s(packmat_mul_scratch(X.f, 1, c.rows, c.cols));
        stops(
            "v * M",
            [&](Poller * p) {
                return packmat_vec_mul_mat(x.v, u.v, m.v, s.data(),
                                           count_poll, p);
            },
            [&]() { return packmat_check_invariants(x.v) && s.ok(); },
            (unsigned)(words * c.vm / 2 >> 16));
        CHECK(x.holds(X, rprod(R, U, M)));
    }
}

// A long Kronecker product polls about once per 2^16 words (POLL_WORK) of
// its blocks, not only once for clearing them: 2 x 2 without zeros by
// 1000 x 1000 over GF(11^2)
void test_kron_polls()
{
    const ExtCtx X(FIELDS[7]);
    snprintf(where, sizeof(where), "EXT Kronecker polls GF(%u^%u)", X.R.p,
             X.R.e);
    ref::Mat C = rmat(X.R, 2, 2);
    for (uint64_t & c : C.e)
        c = c ? c : 1;
    const ref::Mat D = rmat(X.R, 1000, 1000);
    Obj            c(X, C), dd(X, D), kr(X, 2000, 2000);
    const uint64_t words = packmat_matrix_words(X.f, 2000, 2000);
    stops(
        "kronecker",
        [&](Poller * p) {
            return packmat_kronecker(kr.v, c.v, dd.v, count_poll, p);
        },
        [&]() { return packmat_check_invariants(kr.v); },
        (unsigned)(words >> 16));
}

// Products of zero factors poll for clearing d and scanning the planes,
// which is all their work: over GF(4), 96,000 words for 1000 x 1000
// factors, 282,188 for a 3000 x 3000 M and v
void test_zero_polls()
{
    const ExtCtx X(FIELDS[0]);
    snprintf(where, sizeof(where), "EXT zero polls GF(%u^%u)", X.R.p, X.R.e);
    const uint32_t n = 1000, big = 3000;
    Obj            a(X, ref::Mat(n, n)), b(X, ref::Mat(n, n)), d(X, n, n);
    Scratch        sm(packmat_mul_scratch(X.f, n, n, n));
    stops(
        "mul",
        [&](Poller * p) {
            return packmat_mul(d.v, a.v, b.v, sm.data(), count_poll, p);
        },
        [&]() { return packmat_is_zero(d.v) && sm.ok(); }, 1);
    Obj m(X, ref::Mat(big, big)), v(X, ref::Mat(1, big)), w(X, 1, big);
    stops(
        "M * v",
        [&](Poller * p) {
            return packmat_mat_mul_vec(w.v, m.v, v.v, count_poll, p);
        },
        [&]() { return packmat_is_zero(w.v); }, 1);
}

// M * v over several chunks of rows (32 units of the result each), for
// rows that share units and rows of whole units
void test_chunks(const Conway & cw)
{
    const ExtCtx   X(cw);
    const uint32_t cpw = X.f->cpw, nr = 64 * cpw + 7;
    for (uint32_t nc : { 1u, 3u, cpw / 2, cpw + 1 }) {
        snprintf(where, sizeof(where), "EXT chunks GF(%u^%u): %u x %u", X.R.p,
                 X.R.e, nr, nc);
        const ref::Mat A = rmat(X.R, nr, nc), V = rmat(X.R, 1, nc);
        Obj            a(X, A), v(X, V), w(X, 1, nr);
        CHECK(packmat_mat_mul_vec(w.v, a.v, v.v, 0, 0) == PACKMAT_OK);
        CHECK(w.holds(X, ref::transpose(rprod(X.R, A, ref::transpose(V)))));
    }
}

// packmat_compare by a random rank table that keeps zero first
void test_rank_order(const Conway & cw)
{
    ExtCtx X(cw);
    snprintf(where, sizeof(where), "EXT rank order GF(%u^%u)", X.R.p, X.R.e);
    uint16_t *       rank = packmat_field_rank(X.f);
    vector<uint16_t> perm(X.R.q);
    for (uint32_t c = 0; c < X.R.q; c++)
        perm[c] = (uint16_t)c;
    for (uint32_t c = X.R.q - 1; c > 1; c--) {
        const uint32_t k = 1 + (uint32_t)(rnd() % c);
        const uint16_t t = perm[c];
        perm[c] = perm[k];
        perm[k] = t;
    }
    for (uint32_t c = 0; c < X.R.q; c++)
        rank[c] = perm[c];
    CHECK(packmat_field_check(X.f));
    for (int k = 0; k < 300; k++) {
        const uint32_t nr = 1 + (uint32_t)(rnd() % 4);
        const uint32_t nc = 1 + (uint32_t)(rnd() % 70);
        const ref::Mat A = rmat(X.R, nr, nc);
        ref::Mat       B = A;
        B.at((uint32_t)(rnd() % nr), (uint32_t)(rnd() % nc)) = X.R.random();
        Obj a(X, A), b(X, B);
        CHECK(packmat_compare(a.v, b.v) == ref::compare(A, B, &perm[0]));
    }
    rank[1] = rank[0];
    CHECK(!packmat_field_check(X.f));
}

// Kronecker products with a factor without rows or columns, where a has
// an entry outside GF(p)
void test_kron_empty(const Conway & cw)
{
    const ExtCtx X(cw);
    snprintf(where, sizeof(where), "EXT empty Kronecker GF(%u^%u)", X.R.p,
             X.R.e);
    ref::Mat A = rmat(X.R, 2, 3);
    A.at(0, 0) = X.R.p;    // x
    for (uint32_t r : { 0u, 2u })
        for (uint32_t c : { 0u, 2u }) {
            const ref::Mat B = rmat(X.R, r, c);
            Obj            a(X, A), b(X, B), k(X, 2 * r, 3 * c);
            CHECK(packmat_kronecker(k.v, a.v, b.v, 0, 0) == PACKMAT_OK);
            CHECK(k.holds(X, rkron(X.R, A, B)));
        }
}

#ifdef TEST_ASSERTIONS
// true if f() fails a debug assertion, run in a child process
template <class F>
bool aborts(F f)
{
    fflush(NULL);
    const pid_t pid = fork();
    if (pid == 0) {
        // the assertion's message is expected
        if (!freopen("/dev/null", "w", stderr))
            _exit(2);
        f();
        _exit(0);
    }
    int status = 0;
    return pid > 0 && waitpid(pid, &status, 0) == pid &&
           WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT;
}

// A view of row 0 of an EXT matrix is not that row, so packmat.h does not
// allow it as the source of a row copy
void test_row0_view(const Conway & cw)
{
    const ExtCtx X(cw);
    snprintf(where, sizeof(where), "EXT row 0 view GF(%u^%u)", X.R.p, X.R.e);
    Obj m(X, rmat(X.R, 4, 70));
    CHECK(aborts([&]() {
        packmat_copy_vector_to_row(m.v, 2, packmat_vec_view(X.f, m.v.w, 70));
    }));
}
#endif

}    // namespace

// The inverse on cells (n <= 32 and p = 2 or q <= 256), by blocks (rows
// of whole units, n >= 32 for e <= 4) and by rows (the others), of
// invertible and of singular matrices. Scratch as packmat.h says: n
// indices, then on cells n^2 words, plus q for odd p; by blocks at most
// 256 KiB or a plane.
void test_inverse_switch(const Conway & cw)
{
    const ExtCtx  X(cw);
    const RefGF & R = X.R;
    for (uint32_t n : { 31u, 32u, 33u }) {
        snprintf(where, sizeof(where), "EXT inverse GF(%u^%u): %u", R.p, R.e,
                 n);
        const bool   cells = n <= 32 && (R.p == 2 || R.q <= 256);
        const size_t perm = ((size_t)n * sizeof(uint32_t) + 7) & ~(size_t)7;
        const bool   blocks =
            !cells && n > X.f->cpw / 2 && n >= (R.e > 4 ? 80u : 32u);
        const size_t plane = packmat_matrix_words(X.f, n, n) / R.e * 8;
        const size_t sc = packmat_inverse_scratch(X.f, n);
        if (blocks)
            CHECK(sc > perm &&
                  sc <= perm + (plane > ((size_t)256 << 10)
                                    ? plane
                                    : ((size_t)256 << 10)));
        else
            CHECK(sc == perm + (cells ? ((size_t)n * n +
                                         (R.p == 2 ? 0 : R.q)) * 8
                                      : 0));
        for (int singular = 0; singular < 2; singular++) {
            ref::Mat A = rmat(R, n, n);
            if (singular)
                for (uint32_t j = 0; j < n; j++)
                    A.at(n - 1, j) = A.at(0, j);
            Obj            a(X, A), inv(X, n, n);
            Scratch        si(packmat_inverse_scratch(X.f, n));
            const REchelon E = recholon(R, A, true);
            const int      st = packmat_inverse(inv.v, a.v, si.data(), 0, 0);
            CHECK(st == (E.det ? PACKMAT_OK : PACKMAT_SINGULAR));
            CHECK(si.ok() && packmat_check_invariants(inv.v));
            CHECK(a.holds(X, A));
            if (E.det)
                CHECK(inv.holds(X, E.t));
        }
    }
}

// Random entries whose coefficients of x^c are zero for c outside mask
ref::Mat rmat_planes(const RefGF & R, uint32_t nr, uint32_t nc, uint32_t mask)
{
    ref::Mat m(nr, nc);
    for (size_t k = 0; k < m.e.size(); k++) {
        uint64_t x = 0;
        for (uint32_t c = R.e; c-- > 0;)
            x = x * R.p + (((mask >> c) & 1) ? rnd() % R.p : 0);
        m.e[k] = x;
    }
    return m;
}

// Karatsuba (from 20 rows and columns, 32 for e > 8): both sides of the
// switch, factors of other shapes, factors with zero planes (Karatsuba
// over the nonzero ones, or the plain products if fewer); scratch exactly
// as packmat.h says: the larger of two planes of the result and, for
// Karatsuba, a plane of each factor and of the result (e = 2: the larger
// of a plane of a and of the result, and one of b), plus the plane kind's
void test_kara(const Conway & cw)
{
    const ExtCtx     X(cw);
    const RefGF &    R = X.R;
    const int        kind = packmat_choose_kind(R.p, 1);
    vector<uint64_t> pm(packmat_field_size(kind, R.p, 0) / 8 + 1);
    packmat_field *  pf = reinterpret_cast<packmat_field *>(&pm[0]);
    CHECK(packmat_field_init(pf, kind, R.p, 0) == PACKMAT_OK);
    const uint32_t full = (1u << R.e) - 1, lo = R.e > 8 ? 32 : 20;
    const struct {
        uint32_t m, k, n;
    } shapes[] = { { lo - 1, lo - 1, lo - 1 }, { lo, lo, lo },
                   { lo, lo - 1, lo },         { lo, 2 * lo + 5, lo + 13 },
                   { 2 * lo, lo, lo + 1 },     { lo, lo + 2, 2 * lo + 5 } };
    const uint32_t masks[][2] = {
        { full, full },
        { 1, full },
        { full, 1 },
        { 1u | (1u << (R.e - 1)), full },
        { full & 0x5555, full >> 1 },
    };
    for (const auto & sh : shapes) {
        snprintf(where, sizeof(where),
                 "EXT Karatsuba GF(%u^%u): %u x %u x %u", R.p, R.e, sh.m,
                 sh.k, sh.n);
        const bool   kara = sh.m >= lo && sh.k >= lo && sh.n >= lo;
        const size_t wa = packmat_matrix_words(X.f, sh.m, sh.k) / R.e,
                     wb = packmat_matrix_words(X.f, sh.k, sh.n) / R.e,
                     wd = packmat_matrix_words(X.f, sh.m, sh.n) / R.e;
        size_t words = 2 * wd;
        if (kara) {
            const size_t x =
                R.e == 2 ? (wa > wd ? wa : wd) + wb : wa + wb + wd;
            words = x > words ? x : words;
        }
        CHECK(packmat_mul_scratch(X.f, sh.m, sh.k, sh.n) ==
              8 * words + packmat_mul_scratch(pf, sh.m, sh.k, sh.n));
        for (const auto & mk : masks) {
            const ref::Mat A = rmat_planes(R, sh.m, sh.k, mk[0]),
                           B = rmat_planes(R, sh.k, sh.n, mk[1]);
            Obj     a(X, A), b(X, B), d(X, sh.m, sh.n);
            Scratch sc(packmat_mul_scratch(X.f, sh.m, sh.k, sh.n));
            CHECK(packmat_mul(d.v, a.v, b.v, sc.data(), 0, 0) == PACKMAT_OK);
            CHECK(sc.ok() && d.holds(X, rprod(R, A, B)));
        }
    }

    // one or two zero planes, where Karatsuba still takes fewer products
    const uint32_t few[][2] = { { full & ~1u, full },
                                { full, full & ~(1u << (R.e - 1)) },
                                { full & ~2u, full & ~1u } };
    for (const auto & mk : few) {
        snprintf(where, sizeof(where),
                 "EXT Karatsuba GF(%u^%u): masks %x, %x", R.p, R.e, mk[0],
                 mk[1]);
        const ref::Mat A = rmat_planes(R, lo, lo + 1, mk[0]),
                       B = rmat_planes(R, lo + 1, lo + 2, mk[1]);
        Obj     a(X, A), b(X, B), d(X, lo, lo + 2);
        Scratch sc(packmat_mul_scratch(X.f, lo, lo + 1, lo + 2));
        CHECK(packmat_mul(d.v, a.v, b.v, sc.data(), 0, 0) == PACKMAT_OK);
        CHECK(sc.ok() && d.holds(X, rprod(R, A, B)));
    }
}

// Karatsuba's products poll, and a stop leaves a valid d: GF(8) (six
// products), GF(256) (27); and its sums and additions to d, more than 100
// passes over planes for GF(256), poll too: 600 x 20 by 20 x 600, whose
// products are the smaller part
void test_kara_polls()
{
    {
        const ExtCtx X(FIELDS[8]);
        snprintf(where, sizeof(where), "EXT Karatsuba thin polls GF(%u^%u)",
                 X.R.p, X.R.e);
        const ref::Mat A = rmat(X.R, 600, 20), B = rmat(X.R, 20, 600);
        Obj            a(X, A), b(X, B), d(X, 600, 600);
        Scratch        sm(packmat_mul_scratch(X.f, 600, 20, 600));
        const uint64_t wd = packmat_matrix_words(X.f, 600, 600) / X.R.e;
        stops(
            "mul",
            [&](Poller * p) {
                return packmat_mul(d.v, a.v, b.v, sm.data(), count_poll, p);
            },
            [&]() { return packmat_check_invariants(d.v) && sm.ok(); },
            (unsigned)(100 * wd >> 16));
        CHECK(d.holds(X, rprod(X.R, A, B)));
    }
    for (size_t t : { (size_t)1, (size_t)8 }) {
        const ExtCtx X(FIELDS[t]);
        snprintf(where, sizeof(where), "EXT Karatsuba polls GF(%u^%u)", X.R.p,
                 X.R.e);
        const uint32_t n = 400;
        const ref::Mat A = rmat(X.R, n, n), B = rmat(X.R, n, n);
        Obj            a(X, A), b(X, B), d(X, n, n);
        Scratch        sm(packmat_mul_scratch(X.f, n, n, n));
        stops(
            "mul",
            [&](Poller * p) {
                return packmat_mul(d.v, a.v, b.v, sm.data(), count_poll, p);
            },
            [&]() { return packmat_check_invariants(d.v) && sm.ok(); }, 2);
        CHECK(d.holds(X, rprod(X.R, A, B)));
    }
}

// e = 2: Karatsuba's polls are those of its plane products (A0 + A1)(B0 +
// B1), A0 B0 and A1 B1 and its own, once per 2^16 words: of a, b and d on
// entry, of a plane of a and of b for the sums, of 3 planes of d for the
// additions. GF(4) 20 x 4000 x 1100 polls on entry and for the sums,
// 1300 x 20 x 1300 once for all three. Products: test_kara.
void test_kara2_polls()
{
    const ExtCtx     X(FIELDS[0]);
    const int        kind = packmat_choose_kind(2, 1);
    vector<uint64_t> pm(packmat_field_size(kind, 2, 0) / 8 + 1);
    packmat_field *  pf = reinterpret_cast<packmat_field *>(&pm[0]);
    CHECK(packmat_field_init(pf, kind, 2, 0) == PACKMAT_OK);

    // the planes of a cell c0 + 2 c1 in `mask`, summed
    auto plane = [&](Buf & b, const ref::Mat & M, unsigned mask) {
        packmat_mat v = b.view(pf, M.nrows, M.ncols);
        packmat_zero(v);
        for (uint32_t i = 0; i < M.nrows; i++)
            for (uint32_t j = 0; j < M.ncols; j++) {
                const uint64_t c = M.at(i, j) & mask;
                packmat_mat_set(v, i, j, (c ^ (c >> 1)) & 1);
            }
        return v;
    };
    const struct {
        uint32_t m, k, n;
        unsigned own;
    } shapes[] = { { 20, 4000, 1100, 2 }, { 1300, 20, 1300, 1 } };
    for (const auto & sh : shapes) {
        snprintf(where, sizeof(where),
                 "EXT Karatsuba polls GF(%u^%u): %u x %u x %u", X.R.p, X.R.e,
                 sh.m, sh.k, sh.n);
        const ref::Mat A = rmat(X.R, sh.m, sh.k), B = rmat(X.R, sh.k, sh.n);
        unsigned       polls = sh.own;
        for (unsigned mask : { 3u, 1u, 2u }) {
            Buf ab((size_t)packmat_matrix_words(pf, sh.m, sh.k)),
                bb((size_t)packmat_matrix_words(pf, sh.k, sh.n)),
                db((size_t)packmat_matrix_words(pf, sh.m, sh.n));
            Scratch ps(packmat_mul_scratch(pf, sh.m, sh.k, sh.n));
            Poller  q = { 0, 0 };
            CHECK(packmat_mul(db.view(pf, sh.m, sh.n), plane(ab, A, mask),
                              plane(bb, B, mask), ps.data(), count_poll,
                              &q) == PACKMAT_OK);
            polls += q.calls;
        }

        Obj     a(X, A), b(X, B), d(X, sh.m, sh.n);
        Scratch sm(packmat_mul_scratch(X.f, sh.m, sh.k, sh.n));
        stops(
            "mul",
            [&](Poller * p) {
                return packmat_mul(d.v, a.v, b.v, sm.data(), count_poll, p);
            },
            [&]() { return packmat_check_invariants(d.v) && sm.ok(); },
            polls);
    }
}

// v[from, to) += s w and *= s from every unit on, within one unit and over
// 1 to 5 units: the short rows past the first unit, both sides of their
// switch (GF2, GF3: one unit; PK: 4)
void test_vec_ranges(const Conway & cw)
{
    const ExtCtx   X(cw);
    const RefGF &  R = X.R;
    const uint32_t cpw = X.f->cpw, nc = 6 * cpw + 5;
    const uint32_t starts[] = { 0, 1, cpw, cpw + 3, 2 * cpw + 1 };
    const uint32_t lens[] = { 1,           5,           cpw - 3,
                              cpw,         2 * cpw - 1, 3 * cpw,
                              4 * cpw - 1, 4 * cpw,     4 * cpw + 1 };
    const ref::Mat V = rmat(R, 1, nc);
    Obj            v(X, V);
    for (uint32_t from : starts)
        for (uint32_t len : lens) {
            const uint32_t to = from + len < nc ? from + len : nc;
            snprintf(where, sizeof(where),
                     "EXT ranges GF(%u^%u): [%u, %u) of %u", R.p, R.e, from,
                     to, nc);
            ref::Mat U = rmat(R, 1, nc);
            Obj      u(X, U);
            for (int k = 0; k < NUM_SCALARS; k++) {
                const uint64_t s = pick_scalar(R, k);
                packmat_vec_addmul(u.v, v.v, s, from, to);
                for (uint32_t q = from; q < to; q++)
                    U.at(0, q) = R.add(U.at(0, q), R.mul(s, V.at(0, q)));
                CHECK(u.holds(X, U));
                packmat_vec_addmul(u.v, u.v, s, from, to);
                for (uint32_t q = from; q < to; q++)
                    U.at(0, q) = R.mul(U.at(0, q), R.add(1, s));
                CHECK(u.holds(X, U));
                packmat_vec_scale(u.v, s, from, to);
                for (uint32_t q = from; q < to; q++)
                    U.at(0, q) = R.mul(U.at(0, q), s);
                CHECK(u.holds(X, U));
                if (s == 0)
                    for (uint32_t q = 0; q < nc; q++)
                        packmat_vec_set(u.v, q, U.at(0, q) = R.random());
            }
        }
}

// n x k by k x m, n != m included: the small GF2 products (at most 8 x 8)
// and both sides of them
void test_mul_shapes(const Conway & cw)
{
    const ExtCtx   X(cw);
    const uint32_t sizes[] = { 1, 2, 5, 8, 9 };
    for (uint32_t n : sizes)
        for (uint32_t k : sizes)
            for (uint32_t m : sizes) {
                snprintf(where, sizeof(where),
                         "EXT products GF(%u^%u): %u x %u x %u", X.R.p, X.R.e,
                         n, k, m);
                const ref::Mat A = rmat(X.R, n, k), B = rmat(X.R, k, m);
                Obj            a(X, A), b(X, B), d(X, n, m);
                Scratch        s(packmat_mul_scratch(X.f, n, k, m));
                CHECK(packmat_mul(d.v, a.v, b.v, s.data(), 0, 0) ==
                      PACKMAT_OK);
                CHECK(s.ok() && d.holds(X, rprod(X.R, A, B)));
            }
}

// v * M on all planes at once over more than one block of columns of its
// sums: GF(16), GF(256), GF(2^16)
void test_vec_mul_blocks()
{
    const struct {
        size_t   t;
        uint32_t k, n;
    } cases[] = { { 3, 3, 4700 }, { 8, 5, 2200 }, { 13, 4, 1100 } };
    for (const auto & c : cases) {
        const ExtCtx  X(FIELDS[c.t]);
        const RefGF & R = X.R;
        snprintf(where, sizeof(where), "EXT v * M blocks GF(%u^%u): %u x %u",
                 R.p, R.e, c.k, c.n);
        const ref::Mat V = rmat(R, 1, c.k), M = rmat(R, c.k, c.n);
        Obj            v(X, V), m(X, M), w(X, 1, c.n);
        Scratch        s(packmat_mul_scratch(X.f, 1, c.k, c.n));
        CHECK(packmat_vec_mul_mat(w.v, v.v, m.v, s.data(), 0, 0) ==
              PACKMAT_OK);
        CHECK(s.ok() && w.holds(X, rprod(R, V, M)));
    }
}

/****************************************************************************
**
**  Elimination by blocks of pivots (ext.cc), at the block sizes of
**  ext_block_override, which also takes the blocks for small matrices
*/

namespace {

// Echelon forms with and without t, reduced or not, rank, determinant and
// inverse of A against the reference, each with exact scratch
void elim_all(const ExtCtx & X, const ref::Mat & A)
{
    const RefGF &  R = X.R;
    const uint32_t nr = A.nrows, nc = A.ncols, dmin = nr < nc ? nr : nc;
    for (int red = 0; red < 2; red++) {
        const REchelon E = recholon(R, A, red);
        for (int wt = 0; wt < 2; wt++) {
            Obj              a(X, A), t(X, ref::identity(nr, nr));
            vector<uint32_t> piv(dmin + 1, ~0u);
            uint32_t         rank = ~0u;
            Scratch          sc(packmat_echelon_scratch(X.f, nr, nc));
            CHECK(packmat_echelon(a.v, wt ? &t.v : 0,
                                  red ? PACKMAT_ECHELON_REDUCED : 0,
                                  wt ? &piv[0] : 0, &rank, 0, sc.data(), 0,
                                  0) == PACKMAT_OK &&
                  sc.ok());
            CHECK(rank == E.piv.size());
            CHECK(a.holds(X, E.m));
            CHECK(packmat_check_invariants(a.v));
            if (wt) {
                piv.resize(rank <= dmin ? rank : 0);
                CHECK(piv == E.piv);
                CHECK(t.holds(X, E.t));
                CHECK(packmat_check_invariants(t.v));
            }
        }
    }
    const REchelon E = recholon(R, A, true);
    Obj            c(X, A);
    {
        Scratch  sc(packmat_rank_scratch(X.f, nr, nc));
        uint32_t q = ~0u;
        CHECK(packmat_rank(c.v, &q, sc.data(), 0, 0) == PACKMAT_OK &&
              q == E.piv.size() && sc.ok());
    }
    if (nr != nc)
        return;
    {
        Scratch  sc(packmat_determinant_scratch(X.f, nr));
        uint64_t det = ~0ull;
        CHECK(packmat_determinant(c.v, &det, sc.data(), 0, 0) ==
                  PACKMAT_OK &&
              sc.ok() && det == E.det);
    }
    Obj       d(X, nr, nr);
    Scratch   sc(packmat_inverse_scratch(X.f, nr));
    const int st = packmat_inverse(d.v, c.v, sc.data(), 0, 0);
    CHECK(sc.ok() && packmat_check_invariants(d.v));
    CHECK(st == (E.det ? PACKMAT_OK : PACKMAT_SINGULAR));
    if (st == PACKMAT_OK)
        CHECK(d.holds(X, E.t));
    CHECK(c.holds(X, A));
}

// Random entries but zero columns zc (a gap a block ends at), rows that
// repeat earlier ones from rep on, and the first `lead` rows zero in the
// first `lead` columns (pivots below, swaps)
ref::Mat rmat_shaped(const RefGF &            R,
                     uint32_t                 nr,
                     uint32_t                 nc,
                     const vector<uint32_t> & zc,
                     uint32_t                 rep,
                     uint32_t                 lead)
{
    ref::Mat A = rmat(R, nr, nc);
    for (uint32_t j : zc)
        for (uint32_t i = 0; j < nc && i < nr; i++)
            A.at(i, j) = 0;
    for (uint32_t i = rep; i < nr; i++)
        for (uint32_t j = 0; j < nc; j++)
            A.at(i, j) = A.at(i % (rep ? rep : 1), j);
    for (uint32_t i = 0; i < lead && i < nr; i++)
        for (uint32_t j = 0; j < lead && j < nc; j++)
            A.at(i, j) = 0;
    return A;
}

}    // namespace

// Blocks of B = 3, 8 and the rule's: square matrices around multiples of B,
// tall and wide ones (several passes and chunks with the products' scratch
// of one row), gaps at a block's first and last column, rank deficits and
// leading zeros; the switch points of the rule (32 rows, 80 for e > 4)
void test_blocks(const Conway & cw)
{
    const ExtCtx   X(cw);
    const RefGF &  R = X.R;
    const uint32_t cpw = X.f->cpw, w = cpw / 2 + 1;
    for (uint32_t B : { 3u, 8u }) {
        packmat::ext_block_override[0] = B;
        for (uint32_t one = 0; one < 2; one++) {
            packmat::ext_block_override[1] = one;
            const uint32_t n0 = w > 2 * B + 1 ? w : 2 * B + 1;
            for (uint32_t n : { n0, n0 + B - 1, n0 + B }) {
                snprintf(where, sizeof(where),
                         "EXT blocks GF(%u^%u): B %u, one %u, %u x %u", R.p,
                         R.e, B, one, n, n);
                elim_all(X, rmat(R, n, n));
                elim_all(X, rmat_shaped(R, n, n, { 0, B - 1, B }, 0, 0));
                elim_all(X, rmat_shaped(R, n, n, { B, 2 * B - 1 }, n - 2, 0));
                elim_all(X, rmat_shaped(R, n, n, {}, 0, B + 1));
                elim_all(X, rmat_shaped(R, n, n, {}, B / 2 + 1, 0));
            }
            snprintf(where, sizeof(where),
                     "EXT blocks GF(%u^%u): B %u, one %u, thin and wide",
                     R.p, R.e, B, one);
            elim_all(X, rmat(R, 5 * B + 7, w));
            elim_all(X, rmat(R, B + 2, 3 * cpw + 5));
            elim_all(X, rmat_shaped(R, B + 2, 3 * cpw + 5, { 1, 2 }, 0, 0));
        }
    }
    packmat::ext_block_override[0] = 0;
    packmat::ext_block_override[1] = 0;
    // the rule's sizes and switch points; the plans' passes and chunks
    for (uint32_t n : { 31u, 32u, 33u, 79u, 80u, 81u }) {
        if (n < w || (n > 33 && R.e <= 4))
            continue;
        snprintf(where, sizeof(where), "EXT blocks GF(%u^%u): rule, %u x %u",
                 R.p, R.e, n, n);
        elim_all(X, rmat(R, n, n));
        elim_all(X, rmat_shaped(R, n, n, { 7 }, n - 3, 2));
    }
}

// Polls of the blocks: every stop of rank, of the echelon form with t
// (T A = the matrix after a stop; not on thin matrices, whose t is large)
// and of the inverse, on thin, wide and square matrices, with the products'
// scratch of one row too; at least one poll, and one per 2^17 words of the
// matrix times its blocks: each block passes over the rows below it
void test_block_polls()
{
    const struct {
        size_t   t;
        uint32_t nr, nc, B, one;
    } cases[] = { { 0, 12000, 40, 8, 0 }, { 0, 40, 12000, 8, 0 },
                  { 2, 5000, 40, 16, 0 }, { 4, 40, 2500, 8, 0 },
                  { 7, 150, 150, 16, 1 }, { 9, 120, 120, 8, 0 } };
    for (const auto & c : cases) {
        const ExtCtx X(FIELDS[c.t]);
        packmat::ext_block_override[0] = c.B;
        packmat::ext_block_override[1] = c.one;
        snprintf(where, sizeof(where), "EXT block polls GF(%u^%u): %u x %u",
                 X.R.p, X.R.e, c.nr, c.nc);
        const ref::Mat A = rmat(X.R, c.nr, c.nc);
        const uint64_t words = packmat_matrix_words(X.f, c.nr, c.nc);
        const uint32_t d = c.nr < c.nc ? c.nr : c.nc;
        const unsigned m17 = (unsigned)((words * (d / c.B) / 4) >> 17);
        const unsigned min = m17 > 1 ? m17 : 1;
        Obj            a(X, A);
        Scratch        sr(packmat_rank_scratch(X.f, c.nr, c.nc));
        uint32_t       rank;
        stops(
            "rank",
            [&](Poller * p) {
                return packmat_rank(a.v, &rank, sr.data(), count_poll, p);
            },
            [&]() { return sr.ok(); }, min);
        // rank A = rank A^T: the reference of fewer rows, a smaller t
        CHECK(rank == recholon(X.R, c.nr > c.nc ? ref::transpose(A) : A,
                               false)
                          .piv.size());
        if (c.nr > 10 * c.nc)
            continue;
        Obj      t(X, c.nr, c.nr);
        Scratch  se(packmat_echelon_scratch(X.f, c.nr, c.nc));
        unsigned checked = 0;
        stops(
            "echelon",
            [&](Poller * p) {
                Obj e(X, A);
                packmat_identity(t.v);
                uint32_t  r;
                const int st = packmat_echelon(e.v, &t.v, 0, 0, &r, 0,
                                               se.data(), count_poll, p);
                if (st == PACKMAT_INTERRUPTED && checked++ < 3)
                    CHECK(transforms(X.R, t.v, A, e.v));
                return st;
            },
            [&]() { return packmat_check_invariants(t.v) && se.ok(); },
            min);
        if (c.nr == c.nc) {
            Obj            inv(X, c.nr, c.nr);
            Scratch        si(packmat_inverse_scratch(X.f, c.nr));
            const REchelon E = recholon(X.R, A, true);
            stops(
                "inverse",
                [&](Poller * p) {
                    return packmat_inverse(inv.v, a.v, si.data(), count_poll,
                                           p);
                },
                [&]() {
                    return packmat_check_invariants(inv.v) && si.ok();
                },
                min, E.det ? PACKMAT_OK : PACKMAT_SINGULAR);
            if (E.det)
                CHECK(inv.holds(X, E.t));
        }
    }
    packmat::ext_block_override[0] = 0;
    packmat::ext_block_override[1] = 0;
}

// A stop in a search that finds no pivot: the echelon form with t of a
// 3000 x 3000 matrix over GF(4) whose only nonzero column is column 0
// polls in the searches of the other columns, ticking 2 a row (b = 0); every
// stop returns PACKMAT_INTERRUPTED at its poll, with T A = the matrix
void test_block_stop_gap()
{
    const ExtCtx   X(FIELDS[0]);
    const RefGF &  R = X.R;
    const uint32_t n = 3000;
    snprintf(where, sizeof(where), "EXT block stop in a gap GF(4): %u x %u",
             n, n);
    ref::Mat A(n, n);
    for (uint32_t i = 0; i < n; i++)
        A.at(i, 0) = 1 + rnd() % (R.q - 1);
    Obj      a(X, A), e(X, n, n), t(X, n, n);
    Scratch  se(packmat_echelon_scratch(X.f, n, n));
    unsigned checked = 0;
    stops(
        "echelon",
        [&](Poller * p) {
            packmat_copy(e.v, a.v);
            packmat_identity(t.v);
            uint32_t  r;
            const int st = packmat_echelon(e.v, &t.v, 0, 0, &r, 0, se.data(),
                                           count_poll, p);
            if (st != PACKMAT_INTERRUPTED || checked++ >= 3)
                return st;
            // T A, of A zero but column 0
            const ref::Mat T = entries(t.v), M = entries(e.v);
            bool           ok = true;
            for (uint32_t i = 0; i < n && ok; i++) {
                uint64_t x = 0;
                for (uint32_t k = 0; k < n; k++)
                    x = R.add(x, R.mul(T.at(i, k), A.at(k, 0)));
                ok = M.at(i, 0) == x;
                for (uint32_t j = 1; j < n && ok; j++)
                    ok = M.at(i, j) == 0;
            }
            CHECK(ok);
            return st;
        },
        [&]() { return packmat_check_invariants(t.v) && se.ok(); },
        (n - 1) * (n - 1) * 2 / (1u << 16));
}

namespace {

// The rows of a random upper triangular n x n matrix of nonzero diagonal,
// last first, with the first `keep` rows in place: each search below
// `keep` reads the rows down to its pivot, which then moves up
ref::Mat rev_triangular(const RefGF & R, uint32_t n, uint32_t keep)
{
    ref::Mat A(n, n);
    for (uint32_t i = 0; i < n; i++) {
        const uint32_t k = i < keep ? i : n - 1 - (i - keep);
        A.at(i, k) = 1 + rnd() % (R.q - 1);
        for (uint32_t j = k + 1; j < n; j++)
            A.at(i, j) = R.random();
    }
    return A;
}

}    // namespace

// Stops in the searches, the swaps of rows (wide matrices whose pivots are
// in their lower half), the inverse's swaps of columns (both routes, with
// work enough for a poll) and the products by rows; every poll stops while
// there are at most 60. Tall matrices zero but their last 96 rows, whose
// 64 searches each read the zero rows: at least `min` polls of the rank,
// for ticks of 2 a row at b = 0, then 6 (GF(4), bitwise) or 2 (b + 1)
// (GF(9)), in blocks of 16.
void test_block_poll_places()
{
    const struct {
        size_t   t;
        uint32_t nr, nc, keep, B, one, zero, min;
    } cases[] = { { 0, 200, 200, 0, 0, 0, 0, 1 },
                  { 2, 200, 200, 0, 0, 0, 0, 1 },
                  { 4, 150, 150, 0, 0, 0, 0, 1 },
                  { 7, 150, 150, 0, 0, 0, 0, 1 },
                  { 8, 600, 600, 0, 0, 0, 0, 1 },
                  { 15, 400, 400, 0, 0, 0, 0, 1 },
                  { 7, 500, 500, 250, 0, 0, 0, 1 },
                  { 0, 64, 30000, 0, 0, 0, 32, 1 },
                  { 2, 64, 20000, 0, 0, 0, 32, 1 },
                  { 0, 200, 200, 0, 8, 1, 0, 1 },
                  { 0, 20000, 64, 0, 0, 0, 19904, 100 },
                  { 2, 20000, 64, 0, 0, 0, 19904, 300 } };
    for (const auto & c : cases) {
        const ExtCtx  X(FIELDS[c.t]);
        const RefGF & R = X.R;
        packmat::ext_block_override[0] = c.B;
        packmat::ext_block_override[1] = c.one;
        snprintf(where, sizeof(where),
                 "EXT block poll places GF(%u^%u): %u x %u, keep %u, B %u",
                 R.p, R.e, c.nr, c.nc, c.keep, c.B);
        const bool square = c.nr == c.nc;
        ref::Mat   A =
            square ? rev_triangular(R, c.nr, c.keep) : rmat(R, c.nr, c.nc);
        for (uint32_t i = 0; i < c.zero; i++)
            for (uint32_t j = 0; j < c.nc; j++)
                A.at(i, j) = 0;
        Obj      a(X, A);
        Scratch  sr(packmat_rank_scratch(X.f, c.nr, c.nc));
        uint32_t rank = 0;
        stops(
            "rank",
            [&](Poller * p) {
                return packmat_rank(a.v, &rank, sr.data(), count_poll, p);
            },
            [&]() { return sr.ok(); }, c.min);
        const uint32_t live = c.nr - c.zero;
        CHECK(rank == (square ? c.nr : live < c.nc ? live : c.nc));
        if (c.nr > 10 * c.nc)
            continue;
        Obj      t(X, c.nr, c.nr);
        Scratch  se(packmat_echelon_scratch(X.f, c.nr, c.nc));
        unsigned checked = 0;
        stops(
            "echelon",
            [&](Poller * p) {
                Obj e(X, A);
                packmat_identity(t.v);
                uint32_t  r;
                const int st = packmat_echelon(e.v, &t.v, 0, 0, &r, 0,
                                               se.data(), count_poll, p);
                if (st == PACKMAT_INTERRUPTED && square && c.nr <= 200 &&
                    checked++ < 2)
                    CHECK(transforms(R, t.v, A, e.v));
                return st;
            },
            [&]() { return packmat_check_invariants(t.v) && se.ok(); }, 1);
        if (!square)
            continue;
        Obj     inv(X, c.nr, c.nr), prod(X, c.nr, c.nr);
        Scratch si(packmat_inverse_scratch(X.f, c.nr));
        stops(
            "inverse",
            [&](Poller * p) {
                return packmat_inverse(inv.v, a.v, si.data(), count_poll, p);
            },
            [&]() { return packmat_check_invariants(inv.v) && si.ok(); }, 1);
        Scratch sm(packmat_mul_scratch(X.f, c.nr, c.nr, c.nr));
        CHECK(packmat_mul(prod.v, a.v, inv.v, sm.data(), 0, 0) ==
                  PACKMAT_OK &&
              packmat_is_identity(prod.v));
    }
    packmat::ext_block_override[0] = 0;
    packmat::ext_block_override[1] = 0;
}

// Blocks of 40, 64 and 128 pivots: at b = B = 64 the gathers of Z fill
// whole words of GF2 and GF3 planes; GF2 planes search by words up to b =
// 64, by cells after it. M8 planes of degree 3 and 4. A t of other widths
// and entries becomes T t.
void test_block_widths()
{
    const struct {
        uint32_t B;
        size_t   t;
    } widths[] = { { 40, 0 }, { 40, 2 },  { 64, 0 }, { 64, 2 },
                   { 64, 5 }, { 128, 0 }, { 128, 8 } };
    for (const auto & w : widths) {
        const ExtCtx   X(FIELDS[w.t]);
        const uint32_t B = w.B, n = 2 * B + 5;
        packmat::ext_block_override[0] = B;
        snprintf(where, sizeof(where), "EXT block widths GF(%u^%u): B %u",
                 X.R.p, X.R.e, B);
        elim_all(X, rmat(X.R, n, n));
        elim_all(X, rmat_shaped(X.R, n, n, { B / 2 }, 0, 0));
    }
    packmat::ext_block_override[0] = 0;

    // GAP's Conway polynomials
    const Conway m8[] = { { 13, 3, { 11, 2, 0 } },
                          { 13, 4, { 2, 12, 3, 0 } } };
    for (const Conway & cw : m8)
        test_blocks(cw);

    packmat::ext_block_override[0] = 8;
    for (size_t k : { (size_t)0, (size_t)2, (size_t)4, (size_t)7 }) {
        const ExtCtx   X(FIELDS[k]);
        const RefGF &  R = X.R;
        const ref::Mat A = rmat_shaped(R, 40, 40, { 5 }, 35, 0);
        for (uint32_t tc : { 3u, 33u, 37u, 200u })
            for (int red = 0; red < 2; red++) {
                snprintf(where, sizeof(where),
                         "EXT block t GF(%u^%u): %u columns, reduced %d", R.p,
                         R.e, tc, red);
                const ref::Mat   T = rmat(R, 40, tc);
                const REchelon   E = recholon(R, A, red);
                Obj              a(X, A), t(X, T);
                vector<uint32_t> piv(41, ~0u);
                uint32_t         rank = ~0u;
                Scratch          sc(packmat_echelon_scratch(X.f, 40, 40));
                CHECK(packmat_echelon(
                          a.v, &t.v, red ? PACKMAT_ECHELON_REDUCED : 0,
                          &piv[0], &rank, 0, sc.data(), 0, 0) == PACKMAT_OK &&
                      sc.ok());
                piv.resize(rank <= 40 ? rank : 0);
                CHECK(piv == E.piv);
                CHECK(a.holds(X, E.m));
                CHECK(t.holds(X, rprod(R, E.t, T)));
            }
    }
    packmat::ext_block_override[0] = 0;
}

// ECHELON_STOP_ANYWHERE with t, which GAP does not pass: t 100 times wider
// than m, so that most stops come in its chunks
void test_block_anywhere_t()
{
    const ExtCtx X(FIELDS[0]);
    snprintf(where, sizeof(where), "EXT block anywhere with t GF(4)");
    const ref::Mat A = rmat(X.R, 200, 200), T = rmat(X.R, 200, 20000);
    Obj            t(X, T);
    Scratch        se(packmat_echelon_scratch(X.f, 200, 200));
    stops(
        "echelon",
        [&](Poller * p) {
            Obj      e(X, A);
            uint32_t r;
            return packmat::ext_echelon(e.v, &t.v,
                                        packmat::ECHELON_STOP_ANYWHERE, 0, &r,
                                        0, se.data(), count_poll, p);
        },
        [&]() { return packmat_check_invariants(t.v) && se.ok(); }, 30);
}

// The inverse's column swaps alone: over GF(4) at 2048 by transposed
// planes of 2^16 words, over GF(121) at 2048 one column at a time, and by
// transposed blocks of rows of about 2^16 words over GF(121) at 1024 and
// GF(9) at 1600 (each plane twice their words), with a perm that moves
// every tenth column or more than half. Every stop, at least one poll per
// 2^16 words; the swaps of perm[k] >= k in reverse order.
void test_unswap_columns()
{
    const struct {
        size_t   field;
        uint32_t n, keep;    // keep column i with probability keep / 10
    } cases[] = {
        { 0, 2048, 9 }, { 7, 2048, 9 }, { 7, 1024, 4 }, { 2, 1600, 4 }
    };
    for (const auto & c : cases) {
        const uint32_t n = c.n;
        const ExtCtx   X(FIELDS[c.field]);
        snprintf(where, sizeof(where), "EXT unswap columns GF(%u^%u), %u",
                 X.R.p, X.R.e, n);
        vector<uint32_t> perm(n);
        uint32_t         moved = 0;
        for (uint32_t i = 0; i < n; i++) {
            perm[i] =
                rnd() % 10 < c.keep ? i : i + (uint32_t)(rnd() % (n - i));
            moved += perm[i] != i;
        }
        ref::Mat A = rmat(X.R, n, n), W = A;
        for (uint32_t k = n; k-- > 0;)
            for (uint32_t i = 0; k != perm[k] && i < n; i++) {
                const uint64_t x = W.at(i, k);
                W.at(i, k) = W.at(i, perm[k]);
                W.at(i, perm[k]) = x;
            }
        const Obj a(X, A);
        Obj       m(X, n, n);
        const packmat_field * pf = packmat::ext_plane(X.f);
        const uint64_t        pw = packmat_matrix_words(pf, n, n);
        Scratch               sc(pw * 8);
        // as ext_unswap_columns chooses the route
        const bool transposed =
            (uint64_t)moved * 16 >= (uint64_t)n * pf->bits;
        const uint64_t work =
            transposed ? 2 * X.R.e * pw : (uint64_t)moved * X.R.e * n;
        stops(
            "unswap",
            [&](Poller * p) {
                packmat_copy(m.v, a.v);
                packmat::Poll pl(count_poll, p);
                return packmat::ext_unswap_columns(m.v, &perm[0], sc.data(),
                                                   pl);
            },
            [&]() { return packmat_check_invariants(m.v) && sc.ok(); },
            (unsigned)(work >> 16));
        CHECK(m.holds(X, W));
    }
}

// Products by rows leave the unused cells of their results zero, which the
// debug build asserts: blocks of 3 on 70 x 70, one product feeding the next
void test_block_rows()
{
    packmat::ext_block_override[0] = 3;
    packmat::ext_block_override[1] = 1;
    for (size_t k : { (size_t)0, (size_t)2, (size_t)4, (size_t)7 }) {
        const ExtCtx X(FIELDS[k]);
        snprintf(where, sizeof(where), "EXT block products by rows GF(%u^%u)",
                 X.R.p, X.R.e);
        elim_all(X, rmat(X.R, 70, 70));
    }
    packmat::ext_block_override[0] = 0;
    packmat::ext_block_override[1] = 0;
}

// The reduced form with ECHELON_STOP_ANYWHERE, without t and pivots,
// finishes its pivot rows: ops.h lets only the non-reduced form's stay
void test_block_reduced_anywhere()
{
    packmat::ext_block_override[0] = 8;
    for (size_t k : { (size_t)0, (size_t)2, (size_t)4, (size_t)7 }) {
        const ExtCtx  X(FIELDS[k]);
        const RefGF & R = X.R;
        snprintf(where, sizeof(where), "EXT block reduced anywhere GF(%u^%u)",
                 R.p, R.e);
        for (const ref::Mat & A :
             { rmat(R, 40, 40), rmat_shaped(R, 40, 40, { 3, 9 }, 30, 2),
               rmat(R, 20, 70) }) {
            const REchelon E = recholon(R, A, true);
            Obj            a(X, A);
            Scratch  sc(packmat::ext_echelon_scratch(X.f, A.nrows, A.ncols));
            uint32_t rank = ~0u;
            CHECK(packmat::ext_echelon(a.v, 0,
                                       PACKMAT_ECHELON_REDUCED |
                                           packmat::ECHELON_STOP_ANYWHERE,
                                       0, &rank, 0, sc.data(), 0,
                                       0) == PACKMAT_OK &&
                  sc.ok());
            CHECK(rank == E.piv.size());
            CHECK(a.holds(X, E.m));
        }
    }
    packmat::ext_block_override[0] = 0;
}

// Dimensions near 2^32, without matrices: a plan's passes take B + 1 rows
// or more and its scratch fits in 256 KiB; the chunks of columns end at n
void test_block_wrap()
{
    const uint32_t top = ~(uint32_t)0;
    for (size_t k = 0; k < NUM_FIELDS; k++) {
        const ExtCtx   X(FIELDS[k]);
        const uint32_t cpw = X.f->cpw;
        for (uint32_t gap : { 0u, 1u, 6u, 10u, 64u, 65u, 1000u })
            for (int wide = 0; wide < 3; wide++) {
                const uint32_t nr = wide == 1 ? 33 : top - gap;
                const uint32_t nc = wide == 0 ? 33 : top - gap;
                snprintf(where, sizeof(where),
                         "EXT block plan GF(%u^%u): %u x %u", X.R.p, X.R.e,
                         nr, nc);
                for (int inv = 0; inv < 2; inv++) {
                    uint32_t B, rc, cc;
                    packmat::ext_block_plan(X.f, nr, nc, inv, &B, &rc, &cc);
                    CHECK(B >= 8 && B <= 64);
                    CHECK(rc > B && rc <= (uint64_t)nr + B);
                    CHECK(cc >= cpw && cc % cpw == 0);
                    // rc halves from nrows + B; halves far above B + 1
                    // fit
                    CHECK(wide == 1 || rc > B + 1);
                }
                CHECK(packmat_echelon_scratch(X.f, nr, nc) <= 256u << 10);
            }
    }

    const struct {
        uint32_t lo, n, cc, chunks;
    } cases[] = { { 0, 1000, 64, 16 },
                  { 5, 5, 64, 0 },
                  { top - 100, top, 64, 2 },
                  { top - 63, top, 64, 1 },
                  { 0, top, (1u << 31) + 64, 2 },
                  { 0, top, top, 1 } };
    for (const auto & c : cases) {
        snprintf(where, sizeof(where), "EXT chunks [%u, %u) by %u", c.lo, c.n,
                 c.cc);
        uint32_t  count = 0, end = c.lo;
        const int st =
            packmat::ext_chunks(c.lo, c.n, c.cc, [&](uint32_t a, uint32_t d) {
                if (a != end || d <= a || d - a > c.cc || count++ > c.chunks)
                    return PACKMAT_INTERRUPTED;
                end = d;
                return PACKMAT_OK;
            });
        CHECK(st == PACKMAT_OK && count == c.chunks && end == c.n);
    }
    // a status other than OK ends the chunks
    uint32_t count = 0;
    CHECK(packmat::ext_chunks(0, 1000, 64,
                              [&](uint32_t, uint32_t) {
                                  return ++count == 2 ? PACKMAT_INTERRUPTED
                                                      : PACKMAT_OK;
                              }) == PACKMAT_INTERRUPTED &&
          count == 2);
}

// PACKMAT_SHORT_OPS: which fields and lengths have functions; what they do,
// into garbage and in place
void test_short_ops(const Conway & cw)
{
    const ExtCtx   X(cw);
    const RefGF &  R = X.R;
    const uint32_t most = R.p == 2               ? 8
                          : R.p == 3             ? 4
                          : R.p == 5 || R.p == 7 ? 3
                                                 : 0;
    snprintf(where, sizeof(where), "short ops GF(%u^%u)", R.p, R.e);
    CHECK((X.f->short_ops != 0) == (R.e <= most));
    for (uint32_t len = 0; len <= PACKMAT_SHORT_LEN + 2; len++) {
        snprintf(where, sizeof(where), "short ops GF(%u^%u): %u", R.p, R.e,
                 len);
        const packmat_short_ops * so = packmat_short_vec(X.f, len);
        CHECK((so != 0) ==
              (R.e <= most && len >= 1 && len <= PACKMAT_SHORT_LEN));
        if (!so)
            continue;
        const ref::Mat A = rmat(R, 1, len), B = rmat(R, 1, len);
        Obj            a(X, A), b(X, B), d(X, 1, len), c(X, A), e(X, B);
        so->add(d.v.w, a.v.w, b.v.w, len);
        CHECK(d.holds(X, rsum(R, A, B)));
        so->add(c.v.w, c.v.w, b.v.w, len);
        CHECK(c.holds(X, rsum(R, A, B)));
        so->add(e.v.w, a.v.w, e.v.w, len);
        CHECK(e.holds(X, rsum(R, A, B)));
        so->add(e.v.w, e.v.w, e.v.w, len);
        CHECK(e.holds(X, rscale(R, rsum(R, A, B), R.add(1, 1))));
        // every scalar once, at some length
        for (uint64_t s = 1 + (len - 1) % 8; s < R.q; s += 8) {
            const ref::Mat sA = rscale(R, A, s);
            Obj            g(X, 1, len), h(X, B), i(X, A), j(X, A);
            so->scale(X.f, g.v.w, a.v.w, len, s);
            CHECK(g.holds(X, sA));
            so->addmul(X.f, h.v.w, a.v.w, len, s);
            CHECK(h.holds(X, rsum(R, B, sA)));
            so->scale(X.f, i.v.w, i.v.w, len, s);
            CHECK(i.holds(X, sA));
            so->addmul(X.f, j.v.w, j.v.w, len, s);
            CHECK(j.holds(X, rsum(R, A, sA)));
        }
        CHECK(a.holds(X, A) && b.holds(X, B));
    }
}

void test_ext()
{
    test_contexts();
    for (size_t t = 0; t < NUM_FIELDS; t++)
        test_short_ops(FIELDS[t]);
    for (size_t t = 0; t < NUM_FIELDS; t++) {
        const ExtCtx     X(FIELDS[t]);
        const uint32_t   cpw = X.f->cpw;
        vector<uint32_t> cols;
        for (uint32_t c = 0; c <= 9; c++)
            cols.push_back(c);
        const uint32_t edges[] = { cpw / 2 - 1, cpw / 2, cpw / 2 + 1, cpw - 1,
                                   cpw,         cpw + 1, 2 * cpw + 3 };
        for (uint32_t c : edges)
            if (c > 9)
                cols.push_back(c);
        const uint32_t rows[] = { 0, 1, 2, 3, 7, 8, 9 };
        for (uint32_t r : rows)
            for (uint32_t c : cols)
                ext_shape(X, r, c);
        ext_shape(X, cpw + 1, cpw / 2);
        // vectors and rows of 64 cells or more (short paths); M * v with
        // lanes of 20, 8 and 5 cells past 64 rows, v * M with v past 64
        ext_shape(X, 1, 64);
        ext_shape(X, 1, 65);
        ext_shape(X, 2, 64);
        ext_shape(X, 70, 20);
        ext_shape(X, 70, 5);
        ext_shape(X, 129, 8);
        ext_shape(X, 129, 3);
        ext_shape(X, 33, 33);
        if (X.R.q <= 256) {
            ext_shape(X, 70, 40);
            ext_shape(X, 64, 64);
        }
    }
    for (size_t t = 0; t < NUM_FIELDS; t++)
        test_inverse_switch(FIELDS[t]);
    for (size_t t = 0; t < NUM_FIELDS; t++)
        test_blocks(FIELDS[t]);
    for (size_t t = 0; t < NUM_FIELDS; t++)
        test_kara(FIELDS[t]);
    for (size_t t = 0; t < NUM_FIELDS; t++)
        test_mul_shapes(FIELDS[t]);
    for (size_t t = 0; t < NUM_FIELDS; t++)
        test_vec_ranges(FIELDS[t]);
    test_vec_mul_blocks();

    // M * v over several chunks: GF(4), GF(9), GF(25), GF(121)
    for (size_t t : { (size_t)0, (size_t)2, (size_t)4, (size_t)7 })
        test_chunks(FIELDS[t]);

    for (size_t t = 0; t < NUM_FIELDS; t++)
        test_kron_empty(FIELDS[t]);

#ifdef TEST_ASSERTIONS
    // GF(4), GF(9), GF(25), GF(121): each plane kind
    for (size_t t : { (size_t)0, (size_t)2, (size_t)4, (size_t)7 })
        test_row0_view(FIELDS[t]);
#endif

    // another order of the entries: rank tables belong to the caller
    for (size_t t : { (size_t)2, (size_t)7, (size_t)9 })
        test_rank_order(FIELDS[t]);

    // polls, on shapes with work enough for at least one; GF(4), GF(9),
    // GF(25), GF(121), GF(2^16)
    test_polls(ExtCtx(FIELDS[0]), 300, 2400, 500);
    test_polls(ExtCtx(FIELDS[2]), 200, 1500, 400);
    test_polls(ExtCtx(FIELDS[4]), 150, 900, 250);
    test_polls(ExtCtx(FIELDS[7]), 120, 700, 200);
    test_polls(ExtCtx(FIELDS[13]), 100, 600, 150);
    test_block_polls();
    test_block_poll_places();
    test_block_stop_gap();
    test_block_rows();
    test_block_reduced_anywhere();
    test_block_widths();
    test_block_wrap();
    test_block_anywhere_t();
    test_unswap_columns();
    // the copies of rank (2^18 words) and inverse, the inverse's swaps
    for (const auto & c :
         { std::make_pair((size_t)0, 2048u), std::make_pair((size_t)2, 1600u),
           std::make_pair((size_t)4, 1600u),
           std::make_pair((size_t)7, 800u) }) {
        const ExtCtx X(FIELDS[c.first]);
        uint32_t     nr = 64;
        while (packmat_matrix_words(X.f, nr, nr) < (1u << 18))
            nr += 64;
        test_copy_swap_polls(X.f, nr, c.second, 3);
    }
    test_kron_polls();
    test_zero_polls();
    test_product_polls();
    test_vec_mul_stop();
    test_kara_polls();
    test_kara2_polls();
}
