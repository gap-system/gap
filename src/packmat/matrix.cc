/****************************************************************************
**
**  This file is part of GAP, a system for computational discrete algebra.
**
**  Copyright of GAP belongs to its developers, whose names are too numerous
**  to list here. Please refer to the COPYRIGHT file for details.
**
**  SPDX-License-Identifier: GPL-2.0-or-later
**
**  Entry access and whole-object operations. Kind-specific work goes
**  through the kernel table; word passes that the invariants make
**  kind-independent are done here.
*/

#include "kernels.h"

#include <string.h>

using namespace packmat;

static const Kernels * const KERNEL_TABLE[PACKMAT_NUM_KINDS] = {
    &gf2_kernels, &m64_kernels, &m8_kernels,  &m16_kernels,
    &m32_kernels, &pk_kernels,  &gf3_kernels, &ext_kernels,
};

static inline const Kernels & kernels(const packmat_field * f)
{
    PACKMAT_ASSERT(f->kind < PACKMAT_NUM_KINDS);
    return *KERNEL_TABLE[f->kind];
}

static inline size_t num_words(packmat_mat m)
{
    return (size_t)field_words(m.f, m.nrows, m.ncols);
}

// Two operands need the same context and equal dimensions
static inline void assert_same_shape(packmat_mat a, packmat_mat b)
{
    PACKMAT_ASSERT(a.f == b.f && a.nrows == b.nrows && a.ncols == b.ncols);
}

// Secrets of rapidhash (wyhash's successor) and a fixed seed (the 64-bit
// golden ratio)
static const uint64_t HASH_S0 = 0x2d358dccaa6c78a5ull;
static const uint64_t HASH_S1 = 0x8bb84b93962eacc9ull;
static const uint64_t HASH_S2 = 0x4b33a62ed433d4a3ull;
static const uint64_t HASH_S3 = 0x4d5a2da51de1aa47ull;
static const uint64_t HASH_SEED = 0x9e3779b97f4a7c15ull;

// The 128-bit product of a and b, its halves xored, and a and b xored in
// (rapidhash's protected mode), so that a zero operand keeps the other
static inline uint64_t hash_mix(uint64_t a, uint64_t b)
{
    uint64_t hi, lo;
    mul_wide(a, b, &hi, &lo);
    return hi ^ lo ^ a ^ b;
}

extern "C" {

uint64_t packmat_mat_get(packmat_mat m, uint32_t i, uint32_t j)
{
    PACKMAT_ASSERT(i < m.nrows && j < m.ncols);
    if (m.f->kind == PACKMAT_EXT)
        return ext_mat_get(m, i, j);
    return kernels(m.f).mat_get(m.f, m.w, m.ncols, i, j);
}

void packmat_mat_set(packmat_mat m, uint32_t i, uint32_t j, uint64_t x)
{
    PACKMAT_ASSERT(i < m.nrows && j < m.ncols);
    if (m.f->kind == PACKMAT_EXT) {
        ext_mat_set(m, i, j, x);
        return;
    }
    kernels(m.f).mat_set(m.f, m.w, m.ncols, i, j, x);
}

uint64_t packmat_vec_get(packmat_mat v, uint32_t i)
{
    PACKMAT_ASSERT(v.nrows == 1 && i < v.ncols);
    if (v.f->kind == PACKMAT_EXT)
        return ext_mat_get(v, 0, i);
    return kernels(v.f).vec_get(v.f, v.w, i);
}

void packmat_vec_set(packmat_mat v, uint32_t i, uint64_t x)
{
    PACKMAT_ASSERT(v.nrows == 1 && i < v.ncols);
    if (v.f->kind == PACKMAT_EXT) {
        ext_mat_set(v, 0, i, x);
        return;
    }
    kernels(v.f).vec_set(v.f, v.w, i, x);
}

void packmat_zero(packmat_mat m)
{
    const size_t words = num_words(m);
    if (words)
        memset(m.w, 0, words * sizeof(uint64_t));
}

void packmat_identity(packmat_mat m)
{
    kernels(m.f).identity(m.f, m.w, m.nrows, m.ncols);
}

void packmat_copy(packmat_mat dst, packmat_mat src)
{
    assert_same_shape(dst, src);
    const size_t words = num_words(src);
    if (words && dst.w != src.w)
        memcpy(dst.w, src.w, words * sizeof(uint64_t));
}

int packmat_equal(packmat_mat a, packmat_mat b)
{
    assert_same_shape(a, b);
    const size_t words = num_words(a);
    for (size_t k = 0; k < words; k++) {
        if (a.w[k] != b.w[k])
            return 0;
    }
    return 1;
}

int packmat_compare(packmat_mat a, packmat_mat b)
{
    assert_same_shape(a, b);
    return kernels(a.f).compare(a.f, a.w, b.w, num_words(a));
}

// With D = nrows * 2^32 + ncols, mix(a, b) as above and words w[0..k-1]:
//   h = mix(D ^ S0, SEED ^ S1)
//   if k >= 8: lanes h0 = h1 = h2 = h3 = h; for each block of 8 words,
//     hj = mix(w[2j] ^ Sj, w[2j+1] ^ hj) for j = 0..3; then
//     h = mix(h0 ^ S0, h1 ^ S1) ^ mix(h2 ^ S2, h3 ^ S3)
//   for each pair of the remaining words: h = mix(w[0] ^ S0, w[1] ^ h)
//   if one word is left: h = mix(w[0] ^ S0, h ^ S1)
//   return mix(h ^ S2, S3)
// The lanes are independent, so their products overlap (rapidhash uses
// three). The fold tells the lanes apart; a symmetric one would let
// blocks whose lanes are permuted, with even words recoded for the new
// lane's secret, collide. All arithmetic is on 64-bit word values, so the
// result depends neither on the word size nor on the byte order.
uint64_t packmat_hash(packmat_mat m)
{
    const uint64_t * w = m.w;
    size_t           k = num_words(m);
    const uint64_t   dims = ((uint64_t)m.nrows << 32) | m.ncols;
    uint64_t         h = hash_mix(dims ^ HASH_S0, HASH_SEED ^ HASH_S1);
    if (k >= 8) {
        uint64_t h0 = h, h1 = h, h2 = h, h3 = h;
        for (; k >= 8; k -= 8, w += 8) {
            h0 = hash_mix(w[0] ^ HASH_S0, w[1] ^ h0);
            h1 = hash_mix(w[2] ^ HASH_S1, w[3] ^ h1);
            h2 = hash_mix(w[4] ^ HASH_S2, w[5] ^ h2);
            h3 = hash_mix(w[6] ^ HASH_S3, w[7] ^ h3);
        }
        h = hash_mix(h0 ^ HASH_S0, h1 ^ HASH_S1) ^
            hash_mix(h2 ^ HASH_S2, h3 ^ HASH_S3);
    }
    for (; k >= 2; k -= 2, w += 2)
        h = hash_mix(w[0] ^ HASH_S0, w[1] ^ h);
    if (k)
        h = hash_mix(w[0] ^ HASH_S0, h ^ HASH_S1);
    return hash_mix(h ^ HASH_S2, HASH_S3);
}

int packmat_is_zero(packmat_mat m)
{
    const size_t words = num_words(m);
    for (size_t k = 0; k < words; k++) {
        if (m.w[k])
            return 0;
    }
    return 1;
}

int packmat_is_identity(packmat_mat m)
{
    return kernels(m.f).is_identity(m.f, m.w, m.nrows, m.ncols);
}

int packmat_check_invariants(packmat_mat m)
{
    return kernels(m.f).check(m.f, m.w, m.nrows, m.ncols);
}

}    // extern "C"
