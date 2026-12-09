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
**  primitives against cells; polls against a model, with work carried in
**  and a stop at every poll.
*/

#include "common.h"

#include "../pk.h"

using namespace packmat;
using std::vector;

namespace {

const uint64_t PRIMES[] = { 5, 7 };
const unsigned B = Pk::B;

// Polls that count, and stop at call `stop` if nonzero
struct Polls {
    unsigned long calls, stop;
};

int count_poll(void * data)
{
    Polls * c = static_cast<Polls *>(data);
    return ++c->calls == c->stop;
}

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
    typedef PkRows        R;
    typedef K::Scalar     Scalar;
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
                Poll  q(0, 0);
                uint64_t * dw = dm.w.data();
                if (op == 0) {
                    CHECK(R::add(f, dw, a.w.data(), bm.w.data(), a.len(),
                                 q) == PACKMAT_OK);
                    packmat_add(dm.vec(*this), a.vec(*this), bm.vec(*this));
                }
                else {
                    CHECK(R::sub(f, dw, a.w.data(), bm.w.data(), a.len(),
                                 q) == PACKMAT_OK);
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

    // s a and d + s a, d = a aliased too
    void scaled(const vector<uint64_t> & xd,
                const vector<uint64_t> & xa,
                uint64_t                 s)
    {
        const Scalar c = K::scalar(f, s);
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
    **  Polls, against a model of the contract: a pass over W words ticks
    **  each run of 2^16 words, the last one shorter, after it (a row of no
    **  words ticks 0 once); a scan ticks its runs up to the word it finds.
    **  A Poll calls back once its work reaches 2^16, which drops the rest.
    **  A stop leaves the words after the run that ticked unchanged.
    */

    struct Model {
        unsigned long calls;
        uint64_t      work;       // left in the Poll
        size_t        reached;    // words of the runs that ticked
        bool          stopped;
    };

    static Model
    simulate(const vector<size_t> & ticks, uint64_t work, unsigned long stop)
    {
        Model m = { 0, work, 0, false };
        for (size_t t = 0; t < ticks.size() && !m.stopped; t++) {
            m.reached += ticks[t];
            m.work += ticks[t];
            if (m.work >= POLL_WORK) {
                m.work = 0;
                m.stopped = ++m.calls == stop;
            }
        }
        return m;
    }

    // The runs of a pass over W words, or of a scan that finds word hit
    static vector<size_t> ticks_of(size_t W, size_t hit)
    {
        const size_t   P = POLL_WORK;
        const size_t   end = hit < W ? hit + 1 : W;
        vector<size_t> t(end / P, P);
        if (end % P != 0 || end == 0)
            t.push_back(end % P);
        return t;
    }

    void polls()
    {
        snprintf(where, sizeof(where), "PK polls, p = %llu",
                 (unsigned long long)p);
        const size_t   P = POLL_WORK, MAXW = 3 * P + 5;
        const size_t   Ws[] = { 0, 1, P - 1, P, P + 1, 2 * P, MAXW };
        const uint64_t carried[] = { 0, 1, P - 1 };
        const Scalar   c = K::scalar(f, p / 2);    // t = 2 for 5, 3 for 7
        Buf            a(MAXW), b(MAXW), d(MAXW), z(MAXW);
        Buf            u(2 * MAXW), m(2 * MAXW);
        for (size_t k = 0; k < MAXW; k++)
            z.data()[k] = 0;

        for (size_t iw = 0; iw < sizeof(Ws) / sizeof(Ws[0]); iw++) {
            for (int tail = 0; tail < 2; tail++) {
                const size_t W = Ws[iw];
                if (W == 0 && tail)
                    continue;
                // rows end a word, or one cell into it
                const uint32_t cells =
                    (uint32_t)(tail ? (W - 1) * CPW + 1 : W * CPW);
                const size_t mwords = pk_words(8, cells);
                for (size_t k = 0; k < W; k++) {
                    a.data()[k] = random_word();
                    b.data()[k] = random_word();
                }
                if (tail) {
                    a.data()[W - 1] &= K::MASK;
                    b.data()[W - 1] &= K::MASK;
                }
                Poll q0(0, 0);
                CHECK(R::unpack_m8(m.data(), a.data(), cells, q0) ==
                      PACKMAT_OK);
                for (int op = 0; op < 9; op++)
                    for (size_t ic = 0; ic < 3; ic++)
                        poll_case(op, W, cells, mwords, carried[ic], c, a, b,
                                  d, z, u, m);
            }
        }
        CHECK(a.guards_ok() && b.guards_ok() && d.guards_ok() &&
              u.guards_ok() && m.guards_ok() && z.guards_ok());
    }

    // The result word k of the arithmetic passes
    uint64_t want(int op, uint64_t x, uint64_t y, const Scalar & c) const
    {
        switch (op) {
        case 0:
            return K::add(f, x, y);
        case 1:
            return K::sub(f, x, y);
        case 2:
            return K::neg(f, x);
        case 3:
            return K::mul(f, x, c);
        default:
            return K::addmul(f, y, x, c);
        }
    }

    // Pass op over a row of W words with `work` carried into the Poll, with
    // a stop at every callback; first_nonzero (op 5) for several positions
    void poll_case(int            op,
                   size_t         W,
                   uint32_t       cells,
                   size_t         mwords,
                   uint64_t       work,
                   const Scalar & c,
                   Buf &          a,
                   Buf &          b,
                   Buf &          d,
                   Buf &          z,
                   Buf &          u,
                   Buf &          m)
    {
        const size_t P = POLL_WORK;
        const size_t hits[] = { 0, P - 2, P - 1, P, 2 * P - 1, W - 1, W };
        const size_t nhits = op == 5 ? sizeof(hits) / sizeof(hits[0]) : 1;
        for (size_t ih = 0; ih < nhits; ih++) {
            const size_t hit = op == 5 ? hits[ih] : W;
            if (hit > W)
                continue;
            const vector<size_t> ticks = ticks_of(W, hit);
            const unsigned long  total = simulate(ticks, work, 0).calls;
            for (unsigned long stop = 0; stop <= total; stop++) {
                const Model M = simulate(ticks, work, stop);
                Polls       pc = { 0, stop };
                Poll        q(count_poll, &pc);
                q.work = work;
                for (size_t k = 0; k < W; k++)
                    d.data()[k] = op == 4 ? b.data()[k] : SENTINEL;
                for (size_t k = 0; k < mwords; k++)
                    u.data()[k] = SENTINEL;
                // a nonzero cell 1, or cell 0 in the last word of a tail
                const unsigned cz = hit + 1 == W && cells % CPW == 1 ? 0 : 1;
                if (hit < W)
                    z.data()[hit] = (uint64_t)1 << (cz * B);
                uint32_t pos = ~0u;
                uint64_t n = SENTINEL;
                int      st;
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
                    st = R::first_nonzero(z.data(), cells, &pos, q);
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
                if (hit < W)
                    z.data()[hit] = 0;

                CHECK(st == (M.stopped ? PACKMAT_INTERRUPTED : PACKMAT_OK));
                CHECK(pc.calls == M.calls && q.work == M.work);
                const size_t done = M.stopped ? M.reached : W;
                bool         ok = true;
                for (size_t k = 0; op <= 4 && k < W; k++) {
                    const uint64_t x = a.data()[k], y = b.data()[k];
                    const uint64_t old = op == 4 ? y : SENTINEL;
                    ok = ok &&
                         d.data()[k] == (k < done ? want(op, x, y, c) : old);
                }
                if (op == 8) {
                    for (size_t k = 0; k < W; k++)
                        ok = ok && d.data()[k] ==
                                       (k < done ? a.data()[k] : SENTINEL);
                }
                if (op == 7) {
                    const size_t mdone =
                        2 * done < mwords ? 2 * done : mwords;
                    for (size_t k = 0; k < mwords; k++)
                        ok = ok && u.data()[k] ==
                                       (k < mdone ? m.data()[k] : SENTINEL);
                }
                if (op == 5)
                    ok = pos == (M.stopped ? ~0u
                                 : hit < W ? (uint32_t)(hit * CPW + cz)
                                           : cells);
                if (op == 6) {
                    uint64_t w = 0;
                    for (size_t k = 0; k < W; k++)
                        w += popcount64(K::nonzero_guards(a.data()[k]));
                    ok = n == (M.stopped ? SENTINEL : w);
                }
                CHECK(ok);
            }
        }
    }
};

}    // namespace

void test_pk()
{
    for (size_t t = 0; t < sizeof(PRIMES) / sizeof(PRIMES[0]); t++) {
        Prime P(PRIMES[t]);
        P.run();
        P.polls();
    }
}
