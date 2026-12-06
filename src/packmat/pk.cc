/****************************************************************************
**
**  This file is part of GAP, a system for computational discrete algebra.
**
**  Copyright of GAP belongs to its developers, whose names are too numerous
**  to list here. Please refer to the COPYRIGHT file for details.
**
**  SPDX-License-Identifier: GPL-2.0-or-later
**
**  Passes over rows of PK words (pk.h), for B = 3 to 8.
*/

#include "pk.h"

namespace packmat {

namespace {

// Calls fn(k0, k1) on runs [k0, k1) of POLL_WORK of the words [0, words),
// the last one shorter, and ticks p by its length after each
template <class Fn>
int runs(size_t words, Poll & p, Fn fn)
{
    size_t k = 0;
    do {
        const size_t e = words - k > POLL_WORK ? k + POLL_WORK : words;
        fn(k, e);
        if (p.tick(e - k))
            return PACKMAT_INTERRUPTED;
        k = e;
    } while (k < words);
    return PACKMAT_OK;
}

// d[k] = op(a[k]) for k in [k0, k1). d == a takes a loop of its own, which
// needs no overlap test to be vectorised (as Narrow::lanes in modn.cc).
template <class Op>
inline void
map1(uint64_t * d, const uint64_t * a, size_t k0, size_t k1, Op op)
{
    if (d == a) {
        PACKMAT_IVDEP
        for (size_t k = k0; k < k1; k++)
            d[k] = op(d[k]);
        return;
    }
    PACKMAT_IVDEP
    for (size_t k = k0; k < k1; k++)
        d[k] = op(a[k]);
}

// d[k] = op(a[k], b[k]); d may be a or b
template <class Op>
inline void map2(uint64_t *       d,
                 const uint64_t * a,
                 const uint64_t * b,
                 size_t           k0,
                 size_t           k1,
                 Op               op)
{
    if (d == a) {
        PACKMAT_IVDEP
        for (size_t k = k0; k < k1; k++)
            d[k] = op(d[k], b[k]);
        return;
    }
    if (d == b) {
        PACKMAT_IVDEP
        for (size_t k = k0; k < k1; k++)
            d[k] = op(a[k], d[k]);
        return;
    }
    PACKMAT_IVDEP
    for (size_t k = k0; k < k1; k++)
        d[k] = op(a[k], b[k]);
}

// Words a chain of doublings keeps in a buffer
const size_t CHAIN = 64;

// r[k] = t a[k] for k < n <= CHAIN, t >= 2: a pass over r for each bit of t
// below the top one, doubling, and adding a if the bit is set
template <unsigned BITS>
void chain(uint64_t * r, const uint64_t * a, size_t n, uint64_t t, uint64_t P)
{
    typedef Pk<BITS> K;
    unsigned         i = 63 - clz64(t) - 1;
    const uint64_t * x = a;
    for (;;) {
        if ((t >> i) & 1)
            for (size_t k = 0; k < n; k++)
                r[k] = K::reduce(K::reduce(x[k] << 1, P) + a[k], P);
        else
            for (size_t k = 0; k < n; k++)
                r[k] = K::reduce(x[k] << 1, P);
        if (i-- == 0)
            return;
        x = r;
    }
}

}    // namespace

/****************************************************************************
**
**  Arithmetic. The operations hold copies of the context and the scalar:
**  where the compiler does not inline the code of a run, it would reload
**  them through a reference after every store.
*/

template <unsigned BITS>
int PkRows<BITS>::add(const packmat_field & f,
                      uint64_t *            d,
                      const uint64_t *      a,
                      const uint64_t *      b,
                      uint32_t              cells,
                      Poll &                p)
{
    const packmat_field g = f;
    return runs(pk_words(CPW, cells), p, [&](size_t k0, size_t k1) {
        map2(d, a, b, k0, k1,
             [g](uint64_t x, uint64_t y) { return K::add(g, x, y); });
    });
}

template <unsigned BITS>
int PkRows<BITS>::sub(const packmat_field & f,
                      uint64_t *            d,
                      const uint64_t *      a,
                      const uint64_t *      b,
                      uint32_t              cells,
                      Poll &                p)
{
    const packmat_field g = f;
    return runs(pk_words(CPW, cells), p, [&](size_t k0, size_t k1) {
        map2(d, a, b, k0, k1,
             [g](uint64_t x, uint64_t y) { return K::sub(g, x, y); });
    });
}

template <unsigned BITS>
int PkRows<BITS>::neg(const packmat_field & f,
                      uint64_t *            d,
                      const uint64_t *      a,
                      uint32_t              cells,
                      Poll &                p)
{
    const packmat_field g = f;
    return runs(pk_words(CPW, cells), p, [&](size_t k0, size_t k1) {
        map1(d, a, k0, k1, [g](uint64_t x) { return K::neg(g, x); });
    });
}

// The method is chosen outside the loops, so that each loop is straight
// code: doubling by t = 2 and 3 in one pass, by larger t in passes over
// chunks of CHAIN words
template <unsigned BITS>
int PkRows<BITS>::mul(const packmat_field & f,
                      uint64_t *            d,
                      const uint64_t *      a,
                      uint32_t              cells,
                      const Scalar &        c,
                      Poll &                p)
{
    const packmat_field g = f;
    const Scalar        s = c;
    const uint64_t      P = K::ps(g);
    return runs(pk_words(CPW, cells), p, [&](size_t k0, size_t k1) {
        switch (s.how) {
        case K::ZERO:
            map1(d, a, k0, k1, [](uint64_t) { return (uint64_t)0; });
            return;
        case K::ONE:
            map1(d, a, k0, k1, [](uint64_t x) { return x; });
            return;
        case K::MINUS_ONE:
            map1(d, a, k0, k1, [g](uint64_t x) { return K::neg(g, x); });
            return;
        case K::DOUBLING:
            if (s.t == 2 && !s.minus)
                map1(d, a, k0, k1,
                     [P](uint64_t x) { return K::reduce(x << 1, P); });
            else if (s.t == 2)
                map1(d, a, k0, k1, [P, g](uint64_t x) {
                    return K::neg(g, K::reduce(x << 1, P));
                });
            else if (s.t == 3 && !s.minus)
                map1(d, a, k0, k1, [P](uint64_t x) {
                    return K::reduce(K::reduce(x << 1, P) + x, P);
                });
            else if (s.t == 3)
                map1(d, a, k0, k1, [P, g](uint64_t x) {
                    return K::neg(g, K::reduce(K::reduce(x << 1, P) + x, P));
                });
            else
                for (size_t k = k0; k < k1; k += CHAIN) {
                    const size_t n = k1 - k < CHAIN ? k1 - k : CHAIN;
                    uint64_t     r[CHAIN];
                    chain<BITS>(r, a + k, n, s.t, P);
                    if (s.minus)
                        map1(d + k, r, 0, n,
                             [g](uint64_t x) { return K::neg(g, x); });
                    else
                        memcpy(d + k, r, n * sizeof(uint64_t));
                }
            return;
        default:
            map1(d, a, k0, k1,
                 [g, s](uint64_t x) { return K::shoup(g, x, s); });
        }
    });
}

template <unsigned BITS>
int PkRows<BITS>::addmul(const packmat_field & f,
                         uint64_t *            d,
                         const uint64_t *      a,
                         uint32_t              cells,
                         const Scalar &        c,
                         Poll &                p)
{
    const packmat_field g = f;
    const Scalar        s = c;
    const uint64_t      P = K::ps(g);
    return runs(pk_words(CPW, cells), p, [&](size_t k0, size_t k1) {
        switch (s.how) {
        case K::ZERO:
            return;
        case K::ONE:
            map2(d, d, a, k0, k1,
                 [g](uint64_t y, uint64_t x) { return K::add(g, y, x); });
            return;
        case K::MINUS_ONE:
            map2(d, d, a, k0, k1,
                 [g](uint64_t y, uint64_t x) { return K::sub(g, y, x); });
            return;
        case K::DOUBLING:
            if (s.t == 2 && !s.minus)
                map2(d, d, a, k0, k1, [P, g](uint64_t y, uint64_t x) {
                    return K::add(g, y, K::reduce(x << 1, P));
                });
            else if (s.t == 2)
                map2(d, d, a, k0, k1, [P, g](uint64_t y, uint64_t x) {
                    return K::sub(g, y, K::reduce(x << 1, P));
                });
            else if (s.t == 3 && !s.minus)
                map2(d, d, a, k0, k1, [P, g](uint64_t y, uint64_t x) {
                    return K::add(g, y,
                                  K::reduce(K::reduce(x << 1, P) + x, P));
                });
            else if (s.t == 3)
                map2(d, d, a, k0, k1, [P, g](uint64_t y, uint64_t x) {
                    return K::sub(g, y,
                                  K::reduce(K::reduce(x << 1, P) + x, P));
                });
            else
                for (size_t k = k0; k < k1; k += CHAIN) {
                    const size_t n = k1 - k < CHAIN ? k1 - k : CHAIN;
                    uint64_t     r[CHAIN];
                    chain<BITS>(r, a + k, n, s.t, P);
                    if (s.minus)
                        map2(d + k, d + k, r, 0, n,
                             [g](uint64_t y, uint64_t x) {
                                 return K::sub(g, y, x);
                             });
                    else
                        map2(d + k, d + k, r, 0, n,
                             [g](uint64_t y, uint64_t x) {
                                 return K::add(g, y, x);
                             });
                }
            return;
        default:
            map2(d, d, a, k0, k1, [g, s](uint64_t y, uint64_t x) {
                return K::add(g, y, K::shoup(g, x, s));
            });
        }
    });
}

/****************************************************************************
**
**  Scans
*/

template <unsigned BITS>
int PkRows<BITS>::first_nonzero(const uint64_t * a,
                                uint32_t         cells,
                                uint32_t *       pos,
                                Poll &           p)
{
    const size_t words = pk_words(CPW, cells);
    size_t       k = 0;
    do {
        const size_t e = words - k > POLL_WORK ? k + POLL_WORK : words;
        for (size_t t = k; t < e; t++) {
            if (a[t]) {
                *pos = (uint32_t)(t * CPW + ctz64(a[t]) / BITS);
                return p.tick(t + 1 - k) ? PACKMAT_INTERRUPTED : PACKMAT_OK;
            }
        }
        if (p.tick(e - k))
            return PACKMAT_INTERRUPTED;
        k = e;
    } while (k < words);
    *pos = cells;
    return PACKMAT_OK;
}

template <unsigned BITS>
int PkRows<BITS>::weight(const uint64_t * a,
                         uint32_t         cells,
                         uint64_t *       n,
                         Poll &           p)
{
    uint64_t  w = 0;
    const int st = runs(pk_words(CPW, cells), p, [&](size_t k0, size_t k1) {
        for (size_t k = k0; k < k1; k++)
            w += popcount64(K::nonzero_guards(a[k]));
    });
    *n = w;
    return st;
}

/****************************************************************************
**
**  M8 words. Eight cells of B bits, bits [0, 8B) of a word, spread to the
**  eight bytes of an M8 word and back, in three steps: halves of four
**  cells, pairs, single cells.
*/

namespace {

template <unsigned BITS>
struct Spread {
    static const unsigned D = 8 - BITS;    // bits a cell moves per step

    static uint64_t to_bytes(uint64_t x)
    {
        const uint64_t m4 = ((uint64_t)1 << (4 * BITS)) - 1;
        const uint64_t m2 =
            (((uint64_t)1 << (2 * BITS)) - 1) * 0x0000000100000001ull;
        const uint64_t m1 =
            (((uint64_t)1 << BITS) - 1) * 0x0001000100010001ull;
        x = (x & m4) | (x & ~m4) << (4 * D);
        x = (x & m2) | (x & ~m2) << (2 * D);
        return (x & m1) | (x & ~m1) << D;
    }

    static uint64_t from_bytes(uint64_t y)
    {
        const uint64_t q = 0x00ff00ff00ff00ffull, h = 0x0000ffff0000ffffull;
        y = (y & q) | (y & ~q) >> D;
        y = (y & h) | (y & ~h) >> (2 * D);
        return (y & 0xffffffffull) | (y & ~0xffffffffull) >> (4 * D);
    }
};

}    // namespace

// M8 word o holds cells [8 o, 8 o + 8): from cell r of PK word k on, and
// the first ones of word k + 1 if r + 8 > CPW; cells past the row are zero
template <unsigned BITS>
int PkRows<BITS>::unpack_m8(uint64_t *       d,
                            const uint64_t * a,
                            uint32_t         cells,
                            Poll &           p)
{
    const size_t   words = pk_words(CPW, cells);
    const size_t   mwords = pk_words(8, cells);
    const uint64_t eight =
        BITS == 8 ? ~(uint64_t)0 : ((uint64_t)1 << (8 * BITS)) - 1;
    return runs(words, p, [&](size_t k0, size_t k1) {
        const size_t o1 = k1 == words ? mwords : k1 * CPW / 8;
        size_t       k = k0;
        uint32_t     r = 0;
        for (size_t o = k0 * CPW / 8; o < o1; o++) {
            uint64_t x = a[k] >> (r * BITS);
            if (r + 8 > CPW && k + 1 < words)
                x |= a[k + 1] << ((CPW - r) * BITS);
            d[o] = Spread<BITS>::to_bytes(x & eight);
            r += 8;
            if (r >= CPW) {
                r -= CPW;
                k++;
            }
        }
    });
}

// PK word k holds cells [k CPW, (k + 1) CPW), in groups of 8 from cell t of
// M8 word o on; bits past the last cell are masked off, and groups past
// the row's words are not read
template <unsigned BITS>
int PkRows<BITS>::pack_m8(uint64_t *       d,
                          const uint64_t * a,
                          uint32_t         cells,
                          Poll &           p)
{
    const size_t words = pk_words(CPW, cells);
    const size_t mwords = pk_words(8, cells);
    return runs(words, p, [&](size_t k0, size_t k1) {
        for (size_t k = k0; k < k1; k++) {
            uint64_t w = 0;
            for (uint32_t g = 0; g < CPW; g += 8) {
                const size_t   c = k * CPW + g, o = c / 8;
                const unsigned t = (unsigned)(c % 8);
                if (o >= mwords)
                    break;
                uint64_t y = a[o] >> (8 * t);
                if (t && o + 1 < mwords)
                    y |= a[o + 1] << (64 - 8 * t);
                w |= Spread<BITS>::from_bytes(y) << (g * BITS);
            }
            d[k] = w & K::CELLS;
        }
    });
}

template struct PkRows<3>;
template struct PkRows<4>;
template struct PkRows<5>;
template struct PkRows<6>;
template struct PkRows<7>;
template struct PkRows<8>;

}    // namespace packmat
