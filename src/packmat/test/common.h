/****************************************************************************
**
**  This file is part of GAP, a system for computational discrete algebra.
**
**  Copyright of GAP belongs to its developers, whose names are too numerous
**  to list here. Please refer to the COPYRIGHT file for details.
**
**  SPDX-License-Identifier: GPL-2.0-or-later
**
**  Helpers of the packmat unit tests: CHECK, a fixed-seed PRNG, Buf, a
**  word buffer with guard words, Field, storage for a context, and random
**  reference matrices.
*/

#ifndef PACKMAT_TEST_COMMON_H
#define PACKMAT_TEST_COMMON_H

#include "../packmat.h"
#include "ref.h"

#include <stdio.h>
#include <string.h>

#include <vector>

// Defined in test.cc
extern unsigned long checks, failures;
extern char          where[200];    // current test case, for messages

#define CHECK(cond)                                                          \
    do {                                                                     \
        checks++;                                                            \
        if (!(cond)) {                                                       \
            if (++failures <= 50)                                            \
                fprintf(stderr, "%s:%d: %s: CHECK(%s) failed\n", __FILE__,   \
                        __LINE__, where, #cond);                             \
        }                                                                    \
    } while (0)

// splitmix64, fixed seed
extern uint64_t rng_state;

inline uint64_t rnd()
{
    uint64_t z = (rng_state += 0x9e3779b97f4a7c15ull);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
    return z ^ (z >> 31);
}

// Random residue, biased towards 0, 1 and n-1
inline uint64_t rnd_residue(uint64_t n)
{
    switch (rnd() % 8) {
    case 0:
        return 0;
    case 1:
        return 1;
    case 2:
        return n - 1;
    default:
        return rnd() % n;
    }
}

static const uint64_t TWO63 = 1ull << 63;

// Moduli of the tests
// clang-format off
static const uint64_t MODULI[] = {
    ~0ull - 58,          // 2^64 - 59, prime
    ~0ull,               // 2^64 - 1, composite
    TWO63 + 29,          // >= 2^63: no Shoup
    TWO63,               // norm 0, composite
    TWO63 - 25,          // largest prime below 2^63
    (1ull << 61) - 1,    // Mersenne prime
    (1ull << 32) + 15,
    65521, 3, 4, 5, 6, 2
};
// clang-format on
static const size_t NUM_MODULI = sizeof(MODULI) / sizeof(MODULI[0]);

// Moduli of the narrow kinds: each power of two that a kind holds, the
// next power below and the largest prime below it, primes and composites
// in between, and small n in the wider kinds; PK's two primes
struct KindModulus {
    int      kind;
    uint64_t n;
};
// clang-format off
static const KindModulus NARROW[] = {
    { PACKMAT_M8, 2 },              { PACKMAT_M8, 3 },
    { PACKMAT_M8, 6 },              { PACKMAT_M8, 7 },
    { PACKMAT_M8, 64 },             { PACKMAT_M8, 65 },
    { PACKMAT_M8, 128 },            { PACKMAT_M8, 251 },
    { PACKMAT_M8, 255 },            { PACKMAT_M8, 256 },
    { PACKMAT_M16, 7 },             { PACKMAT_M16, 257 },
    { PACKMAT_M16, 16384 },         { PACKMAT_M16, 16385 },
    { PACKMAT_M16, 32768 },         { PACKMAT_M16, 65521 },
    { PACKMAT_M16, 65535 },         { PACKMAT_M16, 65536 },
    { PACKMAT_M32, 5 },             { PACKMAT_M32, 65537 },
    { PACKMAT_M32, 1ull << 28 },    { PACKMAT_M32, (1ull << 28) + 1 },
    { PACKMAT_M32, 2147483659ull }, { PACKMAT_M32, 4294967291ull },
    { PACKMAT_M32, 4294967295ull }, { PACKMAT_M32, 1ull << 32 },
    { PACKMAT_PK, 5 },              { PACKMAT_PK, 7 },
};
// clang-format on
static const size_t NUM_NARROW = sizeof(NARROW) / sizeof(NARROW[0]);

// Words of m in the layout of f's kind
inline std::vector<uint64_t> pack_for(const packmat_field * f,
                                      const ref::Mat &      m)
{
    return f->kind == PACKMAT_GF3 ? ref::pack_planes(m)
                                  : ref::pack(m, f->bits);
}

/****************************************************************************
**
**  Buffers with guard words on both sides
*/

#ifdef PACKMAT_TEST_SANITIZE
static const size_t GUARD = 0;    // exact allocations, so ASan sees overruns
#else
static const size_t GUARD = 2;
#endif
static const uint64_t SENTINEL = 0xdeadbeefcafef00dull;

struct Buf {
    size_t     words;
    uint64_t * mem;

    explicit Buf(size_t w) : words(w), mem(new uint64_t[w + 2 * GUARD])
    {
        for (size_t k = 0; k < w + 2 * GUARD; k++)
            mem[k] = SENTINEL;
    }
    ~Buf()
    {
        delete[] mem;
    }
    uint64_t * data()
    {
        return mem + GUARD;
    }
    packmat_mat view(const packmat_field * f, uint32_t nrows, uint32_t ncols)
    {
        return packmat_mat_view(f, data(), nrows, ncols);
    }
    bool guards_ok() const
    {
        for (size_t k = 0; k < GUARD; k++)
            if (mem[k] != SENTINEL || mem[GUARD + words + k] != SENTINEL)
                return false;
        return true;
    }
    bool same(const std::vector<uint64_t> & w) const
    {
        return w.size() == words &&
               (words == 0 ||
                memcmp(mem + GUARD, &w[0], words * sizeof(uint64_t)) == 0);
    }

  private:
    Buf(const Buf &);
    Buf & operator=(const Buf &);
};

// Scratch of exactly `bytes` bytes of garbage, followed by canary bytes
// inside the allocation, where ASan does not see an overrun
struct Scratch {
    enum { CANARY = 0xA5, CANARY_BYTES = 32 };
    std::vector<uint64_t> mem;
    size_t                bytes;

    explicit Scratch(size_t n) : mem((n + CANARY_BYTES + 7) / 8), bytes(n)
    {
        memset(&mem[0], CANARY, mem.size() * sizeof(uint64_t));
        // an LCG of its own, so that the inputs of the tests stay the same
        uint64_t x = n;
        for (size_t k = 0; k < n / 8; k++) {
            x = x * 6364136223846793005ull + 1442695040888963407ull;
            mem[k] = x ^ (x >> 29);
        }
    }
    void * data()
    {
        return &mem[0];
    }
    bool ok() const
    {
        const unsigned char * p = (const unsigned char *)&mem[0];
        for (size_t k = bytes; k < bytes + CANARY_BYTES; k++)
            if (p[k] != CANARY)
                return false;
        return true;
    }
};

// packmat_mul and packmat_vec_mul_mat with the scratch they ask for, or
// NULL if none; the canary is checked
inline int mul_checked(packmat_mat  d,
                       packmat_mat  a,
                       packmat_mat  b,
                       packmat_poll poll,
                       void *       data)
{
    Scratch   s(packmat_mul_scratch(d.f, a.nrows, a.ncols, b.ncols));
    const int st = packmat_mul(d, a, b, s.bytes ? s.data() : 0, poll, data);
    CHECK(s.ok());
    return st;
}

inline int vec_mul_mat_checked(packmat_mat  d,
                               packmat_mat  v,
                               packmat_mat  m,
                               packmat_poll poll,
                               void *       data)
{
    Scratch   s(packmat_mul_scratch(d.f, 1, m.nrows, m.ncols));
    const int st =
        packmat_vec_mul_mat(d, v, m, s.bytes ? s.data() : 0, poll, data);
    CHECK(s.ok());
    return st;
}

/****************************************************************************
**
**  Contexts
*/

struct Field {
    std::vector<uint64_t> mem;    // 8-byte aligned storage of the context
    packmat_field *       f;

    Field(int kind, uint64_t n, int ranked)
        : mem((packmat_field_size(kind, n, ranked) + 7) / 8 + 1)
    {
        f = reinterpret_cast<packmat_field *>(&mem[0]);
        if (packmat_field_init(f, kind, n, ranked) != PACKMAT_OK) {
            fprintf(stderr, "cannot initialise kind %d, n = %llu\n", kind,
                    (unsigned long long)n);
            failures++;
        }
    }
};

/****************************************************************************
**
**  Reference matrices
*/

inline ref::Mat random_mat(uint64_t n, uint32_t nrows, uint32_t ncols)
{
    ref::Mat m(nrows, ncols);
    for (size_t k = 0; k < m.e.size(); k++)
        m.e[k] = rnd_residue(n);
    return m;
}

inline void fill(const packmat_field * f, Buf & b, const ref::Mat & m)
{
    const packmat_mat v = b.view(f, m.nrows, m.ncols);
    packmat_zero(v);
    for (uint32_t i = 0; i < m.nrows; i++)
        for (uint32_t j = 0; j < m.ncols; j++)
            packmat_mat_set(v, i, j, m.at(i, j));
}

/****************************************************************************
**
**  The hash of matrix.cc on (dimensions, words), written out again
*/

// The 128-bit product of a and b, by 32-bit halves, halves xored
inline uint64_t hash_mix(uint64_t a, uint64_t b)
{
    const uint64_t a0 = a & 0xffffffff, a1 = a >> 32;
    const uint64_t b0 = b & 0xffffffff, b1 = b >> 32;
    const uint64_t p00 = a0 * b0, p01 = a0 * b1, p10 = a1 * b0;
    const uint64_t mid =
        (p00 >> 32) + (p01 & 0xffffffff) + (p10 & 0xffffffff);
    const uint64_t lo = (p00 & 0xffffffff) | mid << 32;
    const uint64_t hi = a1 * b1 + (p01 >> 32) + (p10 >> 32) + (mid >> 32);
    return hi ^ lo ^ a ^ b;
}

inline uint64_t
ref_hash(uint32_t nrows, uint32_t ncols, const uint64_t * w, size_t k)
{
    const uint64_t S[4] = { 0x2d358dccaa6c78a5ull, 0x8bb84b93962eacc9ull,
                            0x4b33a62ed433d4a3ull, 0x4d5a2da51de1aa47ull };
    const uint64_t SEED = 0x9e3779b97f4a7c15ull;
    uint64_t       h =
        hash_mix((((uint64_t)nrows << 32) | ncols) ^ S[0], SEED ^ S[1]);
    if (k >= 8) {
        uint64_t l[4] = { h, h, h, h };
        for (; k >= 8; k -= 8, w += 8)
            for (int j = 0; j < 4; j++)
                l[j] = hash_mix(w[2 * j] ^ S[j], w[2 * j + 1] ^ l[j]);
        h = hash_mix(l[0] ^ S[0], l[1] ^ S[1]) ^
            hash_mix(l[2] ^ S[2], l[3] ^ S[3]);
    }
    for (; k >= 2; k -= 2, w += 2)
        h = hash_mix(w[0] ^ S[0], w[1] ^ h);
    if (k)
        h = hash_mix(w[0] ^ S[0], h ^ S[1]);
    return hash_mix(h ^ S[2], S[3]);
}

// Polls of the copy of an nr x nc matrix that packmat_rank,
// packmat_determinant and packmat_inverse take for the kinds without their
// own elimination code (all but PK and GF3): one per 2^16 words, on a
// count of their own
inline unsigned copy_polls(const packmat_field * f, uint32_t nr, uint32_t nc)
{
    return (unsigned)(packmat_matrix_words(f, nr, nc) >> 16);
}

// Defined in test_ops.cc
void test_ops();

// Defined in test_echelon.cc
void test_echelon();
void test_copy_swap_polls(const packmat_field * f,
                          uint32_t              nr,
                          uint32_t              ni,
                          unsigned              min_swaps);

// Defined in test_lanes.cc
void test_lanes();

// Defined in test_wide.cc
void test_wide();

// Defined in test_pk.cc
void test_pk();

// Defined in test_gf3.cc
void test_gf3();

// Defined in test_ext.cc
void test_ext();

#endif    // PACKMAT_TEST_COMMON_H
