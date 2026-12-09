/****************************************************************************
**
**  This file is part of GAP, a system for computational discrete algebra.
**
**  Copyright of GAP belongs to its developers, whose names are too numerous
**  to list here. Please refer to the COPYRIGHT file for details.
**
**  SPDX-License-Identifier: GPL-2.0-or-later
**
**  Passes over rows of PK words (pk.h).
*/

#include "pk.h"

namespace packmat {

const unsigned Pk::B;
const uint32_t Pk::CPW;
const uint64_t Pk::MASK;
const uint64_t Pk::LOW;
const uint64_t Pk::GUARD;
const uint32_t PkRows::CPW;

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

}    // namespace

/****************************************************************************
**
**  Arithmetic. The operations hold copies of the context and the scalar:
**  where the compiler does not inline the code of a run, it would reload
**  them through a reference after every store.
*/

int PkRows::add(const packmat_field & f,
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

int PkRows::sub(const packmat_field & f,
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

int PkRows::neg(const packmat_field & f,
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
// code
int PkRows::mul(const packmat_field & f,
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
        default:
            if (s.t == 2 && !s.minus)
                map1(d, a, k0, k1,
                     [P](uint64_t x) { return K::times(x, 2, P); });
            else if (s.t == 2)
                map1(d, a, k0, k1, [P, g](uint64_t x) {
                    return K::neg(g, K::times(x, 2, P));
                });
            else if (!s.minus)
                map1(d, a, k0, k1,
                     [P](uint64_t x) { return K::times(x, 3, P); });
            else
                map1(d, a, k0, k1, [P, g](uint64_t x) {
                    return K::neg(g, K::times(x, 3, P));
                });
        }
    });
}

int PkRows::addmul(const packmat_field & f,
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
        default:
            if (s.t == 2 && !s.minus)
                map2(d, d, a, k0, k1, [P, g](uint64_t y, uint64_t x) {
                    return K::add(g, y, K::times(x, 2, P));
                });
            else if (s.t == 2)
                map2(d, d, a, k0, k1, [P, g](uint64_t y, uint64_t x) {
                    return K::sub(g, y, K::times(x, 2, P));
                });
            else if (!s.minus)
                map2(d, d, a, k0, k1, [P, g](uint64_t y, uint64_t x) {
                    return K::add(g, y, K::times(x, 3, P));
                });
            else
                map2(d, d, a, k0, k1, [P, g](uint64_t y, uint64_t x) {
                    return K::sub(g, y, K::times(x, 3, P));
                });
        }
    });
}

/****************************************************************************
**
**  Scans
*/

int PkRows::first_nonzero(const uint64_t * a,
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
                if (p.tick(t + 1 - k))
                    return PACKMAT_INTERRUPTED;
                *pos = (uint32_t)(t * CPW + ctz64(a[t]) / K::B);
                return PACKMAT_OK;
            }
        }
        if (p.tick(e - k))
            return PACKMAT_INTERRUPTED;
        k = e;
    } while (k < words);
    *pos = cells;
    return PACKMAT_OK;
}

int PkRows::weight(const uint64_t * a, uint32_t cells, uint64_t * n, Poll & p)
{
    uint64_t  w = 0;
    const int st = runs(pk_words(CPW, cells), p, [&](size_t k0, size_t k1) {
        for (size_t k = k0; k < k1; k++)
            w += popcount64(K::nonzero_guards(a[k]));
    });
    if (st == PACKMAT_OK)
        *n = w;
    return st;
}

/****************************************************************************
**
**  M8 words. The eight cells of bits [0, 32) of a word spread to the eight
**  bytes of an M8 word and back, in three steps: halves of four cells,
**  pairs, single cells. A PK word is two M8 words.
*/

namespace {

uint64_t to_bytes(uint64_t x)
{
    x = (x & 0xffffull) | (x & 0xffff0000ull) << 16;
    x = (x & 0x000000ff000000ffull) | (x & 0x0000ff000000ff00ull) << 8;
    return (x & 0x000f000f000f000full) | (x & 0x00f000f000f000f0ull) << 4;
}

uint64_t from_bytes(uint64_t y)
{
    y = (y & 0x00ff00ff00ff00ffull) | (y & 0x0f000f000f000f00ull) >> 4;
    y = (y & 0x0000ffff0000ffffull) | (y & 0x00ff000000ff0000ull) >> 8;
    return (y & 0xffffull) | (y & 0x0000ffff00000000ull) >> 16;
}

}    // namespace

// PK word k gives M8 words 2k and 2k + 1, the second only if the row has
// cells there
int PkRows::unpack_m8(uint64_t *       d,
                      const uint64_t * a,
                      uint32_t         cells,
                      Poll &           p)
{
    const size_t words = pk_words(CPW, cells);
    const bool   odd = pk_words(8, cells) % 2 == 1;
    return runs(words, p, [&](size_t k0, size_t k1) {
        const size_t full = odd && k1 == words ? k1 - 1 : k1;
        for (size_t k = k0; k < full; k++) {
            d[2 * k] = to_bytes(a[k]);
            d[2 * k + 1] = to_bytes(a[k] >> 32);
        }
        if (full < k1)
            d[2 * full] = to_bytes(a[full]);
    });
}

int PkRows::pack_m8(uint64_t *       d,
                    const uint64_t * a,
                    uint32_t         cells,
                    Poll &           p)
{
    const size_t words = pk_words(CPW, cells);
    const bool   odd = pk_words(8, cells) % 2 == 1;
    return runs(words, p, [&](size_t k0, size_t k1) {
        const size_t full = odd && k1 == words ? k1 - 1 : k1;
        for (size_t k = k0; k < full; k++)
            d[k] = from_bytes(a[2 * k]) | from_bytes(a[2 * k + 1]) << 32;
        if (full < k1)
            d[full] = from_bytes(a[2 * full]);
    });
}

}    // namespace packmat
