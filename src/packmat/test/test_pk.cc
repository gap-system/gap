/****************************************************************************
**
**  This file is part of GAP, a system for computational discrete algebra.
**
**  Copyright of GAP belongs to its developers, whose names are too numerous
**  to list here. Please refer to the COPYRIGHT file for details.
**
**  SPDX-License-Identifier: GPL-2.0-or-later
**
**  Unit tests of the PK word arithmetic (pk.h, pk.cc) for every odd prime
**  p < 128: each pass word for word against M8 over the same p, with
**  every cell value (and pair, and scalar) at every cell position for p <=
**  13 and random cells above; rows ending inside a word; guard and spare
**  bits; the word primitives per method; poll counts against 2^16 words
**  per poll, and a stop at every poll.
*/

#include "common.h"

#include "../pk.h"

using namespace packmat;
using std::vector;

namespace {

const uint64_t PRIMES[] = { 3,  5,  7,  11, 13,  17,  19,  23,  29,  31,
                            37, 41, 43, 47, 53,  59,  61,  67,  71,  73,
                            79, 83, 89, 97, 101, 103, 107, 109, 113, 127 };

// Polls that count, and stop at call `stop` if nonzero
struct Polls {
    unsigned long calls, stop;
};

int count_poll(void * data)
{
    Polls * c = static_cast<Polls *>(data);
    return ++c->calls == c->stop;
}

// The cell map of plan §3.6, written out: cell j at word j / cpw, bits from
// (j mod cpw) b on
vector<uint64_t> ref_pack(unsigned b, const vector<uint64_t> & x)
{
    const uint32_t   cpw = 64 / b;
    vector<uint64_t> w((x.size() + cpw - 1) / cpw + 1, 0);    // one spare
    for (size_t j = 0; j < x.size(); j++)
        w[j / cpw] += x[j] << (j % cpw * b);
    w.pop_back();
    return w;
}

// No guard or spare bit set, every cell below p
bool canonical(unsigned b, uint64_t p, const uint64_t * w, size_t words)
{
    const uint32_t cpw = 64 / b;
    for (size_t k = 0; k < words; k++) {
        uint64_t x = w[k];
        for (uint32_t c = 0; c < cpw; c++, x >>= b) {
            if ((x & ((1u << b) - 1)) >= p)
                return false;
        }
        if (x != 0)
            return false;
    }
    return true;
}

/****************************************************************************
**
**  One prime: an M8 context for the reference, and the PK context, which
**  is the M8 one with the cell width of PK (Pk reads only n)
*/

template <unsigned B>
struct Prime {
    typedef Pk<B>              K;
    typedef PkRows<B>          R;
    typedef typename K::Scalar Scalar;
    static const uint32_t      CPW = K::CPW;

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
            const vector<uint64_t> r = ref_pack(B, cells);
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
            return w.same(ref_pack(B, c)) &&
                   canonical(B, P.p, w.data(), w.words) && w.guards_ok() &&
                   m.guards_ok();
        }
    };

    Scalar scalar(uint64_t s, typename K::How how) const
    {
        return K::scalar(f, s, how);
    }

    /************************************************************************
    **
    **  Passes against M8
    */

    // a op b and a op= b for each binary pass, both operand orders aliased
    void binary(const vector<uint64_t> & xa, const vector<uint64_t> & xb)
    {
        for (int op = 0; op < 2; op++) {
            for (int alias = 0; alias < 3; alias++) {
                Row              a(*this, xa), b(*this, xb), d(*this, xa);
                Poll             q(0, 0);
                uint64_t *       dw = alias == 1 ? a.w.data() : d.w.data();
                const uint64_t * bw = b.w.data();
                if (alias == 2)
                    dw = b.w.data();
                Row &       dm = alias == 1 ? a : alias == 2 ? b : d;
                packmat_mat dv = dm.vec(*this);
                if (op == 0) {
                    CHECK(R::add(f, dw, a.w.data(), bw, a.len(), q) ==
                          PACKMAT_OK);
                    packmat_add(dv, a.vec(*this), b.vec(*this));
                }
                else {
                    CHECK(R::sub(f, dw, a.w.data(), bw, a.len(), q) ==
                          PACKMAT_OK);
                    packmat_sub(dv, a.vec(*this), b.vec(*this));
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
            Poll  q(0, 0);
            CHECK(R::neg(f, dm.w.data(), a.w.data(), a.len(), q) ==
                  PACKMAT_OK);
            packmat_neg(dm.vec(*this), a.vec(*this));
            CHECK(dm.agrees(*this));
        }

        Row      a(*this, xa);
        Poll     q(0, 0);
        uint32_t pos = ~0u;
        CHECK(R::first_nonzero(a.w.data(), a.len(), &pos, q) == PACKMAT_OK);
        CHECK(pos == packmat_vec_position_nonzero(a.vec(*this), 0));
        uint64_t n = ~0ull;
        CHECK(R::weight(a.w.data(), a.len(), &n, q) == PACKMAT_OK);
        CHECK(n == packmat_weight(a.vec(*this)));

        // M8 words out, and back in from M8's own row
        Buf u(packmat_vector_words(m8.f, a.len()));
        CHECK(R::unpack_m8(u.data(), a.w.data(), a.len(), q) == PACKMAT_OK);
        CHECK(u.guards_ok());
        CHECK(u.words == 0 ||
              memcmp(u.data(), a.m.data(), u.words * sizeof(uint64_t)) == 0);
        Buf back(a.w.words);
        CHECK(R::pack_m8(back.data(), a.m.data(), a.len(), q) == PACKMAT_OK);
        CHECK(back.guards_ok());
        CHECK(back.words == 0 || memcmp(back.data(), a.w.data(),
                                        back.words * sizeof(uint64_t)) == 0);
    }

    // s a and d + s a by each method, d = a aliased too
    void scaled(const vector<uint64_t> & xd,
                const vector<uint64_t> & xa,
                uint64_t                 s)
    {
        const typename K::How hows[] = { K::DOUBLING, K::SHOUP };
        for (int h = 0; h < 2; h++) {
            const Scalar c = scalar(s, hows[h]);
            CHECK(c.t == (2 * s > p ? p - s : s) && c.minus == (c.t != s));
            for (int alias = 0; alias < 2; alias++) {
                Row   a(*this, xa), d(*this, xd);
                Row & dm = alias ? a : d;
                Poll  q(0, 0);
                CHECK(R::mul(f, dm.w.data(), a.w.data(), a.len(), c, q) ==
                      PACKMAT_OK);
                packmat_scale(dm.vec(*this), a.vec(*this), s);
                CHECK(dm.agrees(*this));
            }
            for (int alias = 0; alias < 2; alias++) {
                Row   a(*this, xa), d(*this, xd);
                Row & dm = alias ? a : d;
                Poll  q(0, 0);
                CHECK(R::addmul(f, dm.w.data(), a.w.data(), a.len(), c, q) ==
                      PACKMAT_OK);
                packmat_addmul(dm.vec(*this), a.vec(*this), s);
                CHECK(dm.agrees(*this));
            }
        }
        // the default: doubling for t = min(s, p - s) in 2, 3, 4, 5, 6, 8,
        // which take at most 3 reductions
        const uint64_t t = 2 * s > p ? p - s : s;
        const bool     cheap =
            t == 2 || t == 3 || t == 4 || t == 5 || t == 6 || t == 8;
        const typename K::How how = s == 0       ? K::ZERO
                                    : s == 1     ? K::ONE
                                    : s == p - 1 ? K::MINUS_ONE
                                    : cheap      ? K::DOUBLING
                                                 : K::SHOUP;
        CHECK(K::scalar(f, s).how == how);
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
        return canonical(B, p, &r, 1);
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

        const typename K::How hows[] = { K::DOUBLING, K::SHOUP };
        const uint64_t ss[] = { 0,     1,     2,         3,        n - 3,
                                n - 2, n - 1, rnd() % n, rnd() % n };
        for (int h = 0; h < 2; h++) {
            for (size_t t = 0; t < sizeof(ss) / sizeof(ss[0]); t++) {
                const uint64_t s = ss[t] % n;
                const Scalar   c = scalar(s, hows[h]);
                CHECK(cellwise(
                    K::mul(f, x, c), x, y,
                    [n, s](uint64_t a, uint64_t) { return a * s % n; }));
                CHECK(cellwise(K::addmul(f, y, x, c), x, y,
                               [n, s](uint64_t a, uint64_t b) {
                                   return (b + a * s) % n;
                               }));
                if (c.how == K::SHOUP)
                    CHECK(K::shoup(f, x, c) == K::mul(f, x, c));
                if (c.how == K::DOUBLING)
                    CHECK(K::doubling(x, c.t, K::ps(f)) ==
                          K::mul(f, x, scalar(c.t, K::SHOUP)));
            }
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
        snprintf(where, sizeof(where), "PK p = %llu, B = %u",
                 (unsigned long long)p, B);
        CHECK(pk_bits(p) == B);
        // the cell whose field of 2B bits would pass bit 63
        CHECK(K::TOP_SHIFT == (B == 3 ? 60u : B == 7 ? 56u : 0u));
        CHECK(p < (1u << (B - 1)) && p - 1 >= (1u << (B - 2)));

        // every pair (x, y), every value x with every s, at every position:
        // cell c of word k holds pair (k + c) mod p^2
        if (p <= 13) {
            const uint32_t   np = (uint32_t)(p * p);
            vector<uint64_t> xa(np * CPW), xb(np * CPW);
            for (uint32_t j = 0; j < np * CPW; j++) {
                const uint32_t pair = (j / CPW + j % CPW) % np;
                xa[j] = pair / p;
                xb[j] = pair % p;
            }
            binary(xa, xb);
            unary(xa);
            for (uint64_t s = 0; s < p; s++)
                scaled(xb, xa, s);
            for (uint32_t k = 0; k < np; k++) {
                uint64_t x = 0, y = 0;
                for (uint32_t c = 0; c < CPW; c++) {
                    x |= xa[k * CPW + c] << (c * B);
                    y |= xb[k * CPW + c] << (c * B);
                }
                words(x, y);
            }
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

    /************************************************************************
    **
    **  Polls: a pass over W words polls after every 2^16 of them, not at
    **  its end, so floor(W / 2^16) times; a stop at poll k leaves the words
    **  from k 2^16 on unchanged
    */

    void polls()
    {
        snprintf(where, sizeof(where), "PK polls, p = %llu",
                 (unsigned long long)p);
        const size_t   P = POLL_WORK, words = 3 * P + 5;
        const uint32_t cells = (uint32_t)(words * CPW - CPW / 2);
        Buf            a(words), b(words), d(words), z(words);
        Buf            u(pk_words(8, cells)), m(pk_words(8, cells));
        for (size_t k = 0; k < words; k++) {
            a.data()[k] = random_word();
            b.data()[k] = random_word();
            z.data()[k] = 0;
        }
        // the cells past `cells` are zero
        const uint64_t last = ((uint64_t)1 << (B * (CPW - CPW / 2))) - 1;
        a.data()[words - 1] &= last;
        b.data()[words - 1] &= last;
        Polls pc0 = { 0, 0 };
        Poll  q0(count_poll, &pc0);
        CHECK(R::unpack_m8(m.data(), a.data(), cells, q0) == PACKMAT_OK);
        // the largest t, by doubling: chains of passes from p = 11 on
        const Scalar c = K::scalar(f, p / 2, K::DOUBLING);

        // the result word k of each pass
        auto want = [&](int op, size_t k) -> uint64_t {
            const uint64_t x = a.data()[k], y = b.data()[k];
            switch (op) {
            case 0:
                return K::add(f, x, y);
            case 1:
                return K::sub(f, x, y);
            case 2:
                return K::neg(f, x);
            case 3:
                return K::mul(f, x, c);
            case 4:
                return K::addmul(f, y, x, c);
            default:
                return x;
            }
        };

        for (int op = 0; op < 9; op++) {
            for (unsigned long stop = 0; stop <= 3; stop++) {
                Polls pc = { 0, stop };
                Poll  q(count_poll, &pc);
                for (size_t k = 0; k < words; k++)
                    d.data()[k] = op == 4 ? b.data()[k] : SENTINEL;
                for (size_t k = 0; k < u.words; k++)
                    u.data()[k] = SENTINEL;
                // first_nonzero: zero before word `hit`, which ends the
                // first run of P words for stop 1, so 1 or 2 polls
                const size_t  hit = stop == 1 ? P - 1 : 2 * P + 7;
                unsigned long polls = op != 5 ? 3 : stop == 1 ? 1 : 2;
                int           st = -1;
                uint32_t      pos = 0;
                uint64_t      n = 0;
                switch (op) {
                case 0:
                    st = R::add(f, d.data(), a.data(), b.data(), cells, q);
                    break;
                case 1:
                    st = R::sub(f, d.data(), a.data(), b.data(), cells, q);
                    break;
                case 2:
                    st = R::neg(f, d.data(), a.data(), cells, q);
                    break;
                case 3:
                    st = R::mul(f, d.data(), a.data(), cells, c, q);
                    break;
                case 4:
                    st = R::addmul(f, d.data(), a.data(), cells, c, q);
                    break;
                case 5:
                    z.data()[hit] = (uint64_t)1 << B;
                    st = R::first_nonzero(z.data(), cells, &pos, q);
                    z.data()[hit] = 0;
                    if (stop == 0) {
                        // an all-zero row is scanned to its end
                        Polls    pz = { 0, 0 };
                        Poll     qz(count_poll, &pz);
                        uint32_t none = 0;
                        CHECK(R::first_nonzero(z.data(), cells, &none, qz) ==
                                  PACKMAT_OK &&
                              none == cells && pz.calls == 3);
                    }
                    break;
                case 6:
                    st = R::weight(a.data(), cells, &n, q);
                    break;
                case 7:
                    st = R::unpack_m8(u.data(), a.data(), cells, q);
                    break;
                default:
                    st = R::pack_m8(d.data(), m.data(), cells, q);
                    break;
                }
                if (stop == 0 || stop > polls) {
                    CHECK(st == PACKMAT_OK && pc.calls == polls);
                    if (op == 5)
                        CHECK(pos == hit * CPW + 1);
                    if (op == 6) {
                        uint64_t w = 0;
                        for (size_t k = 0; k < words; k++)
                            w += popcount64(K::nonzero_guards(a.data()[k]));
                        CHECK(n == w);
                    }
                    if (op == 7)
                        CHECK(memcmp(u.data(), m.data(),
                                     u.words * sizeof(uint64_t)) == 0);
                    if (op <= 4 || op == 8) {
                        bool ok = true;
                        for (size_t k = 0; k < words; k++)
                            ok = ok && d.data()[k] == want(op, k);
                        CHECK(ok);
                    }
                    continue;
                }
                CHECK(st == PACKMAT_INTERRUPTED && pc.calls == stop);
                const size_t done = stop * P;
                if (op <= 4 || op == 8)
                    CHECK(d.data()[done - 1] == want(op, done - 1) &&
                          d.data()[done] ==
                              (op == 4 ? b.data()[done] : SENTINEL));
                if (op == 7)
                    CHECK(u.data()[done / 8 * CPW - 1] ==
                              m.data()[done / 8 * CPW - 1] &&
                          u.data()[done / 8 * CPW] == SENTINEL);
            }
        }
        CHECK(a.guards_ok() && b.guards_ok() && d.guards_ok() &&
              u.guards_ok() && m.guards_ok() && z.guards_ok());
    }
};

template <unsigned B>
void run_prime(uint64_t p, bool polls)
{
    Prime<B> P(p);
    P.run();
    if (polls)
        P.polls();
}

}    // namespace

void test_pk()
{
    for (size_t t = 0; t < sizeof(PRIMES) / sizeof(PRIMES[0]); t++) {
        const uint64_t p = PRIMES[t];
        // polls once per cell width, at its largest prime
        const bool last = t + 1 == sizeof(PRIMES) / sizeof(PRIMES[0]) ||
                          pk_bits(PRIMES[t + 1]) != pk_bits(p);
        switch (pk_bits(p)) {
        case 3:
            run_prime<3>(p, last);
            break;
        case 4:
            run_prime<4>(p, last);
            break;
        case 5:
            run_prime<5>(p, last);
            break;
        case 6:
            run_prime<6>(p, last);
            break;
        case 7:
            run_prime<7>(p, last);
            break;
        default:
            run_prime<8>(p, last);
            break;
        }
    }
}
