/****************************************************************************
**
**  This file is part of GAP, a system for computational discrete algebra.
**
**  Copyright of GAP belongs to its developers, whose names are too numerous
**  to list here. Please refer to the COPYRIGHT file for details.
**
**  SPDX-License-Identifier: GPL-2.0-or-later
**
**  Field contexts and layout.
*/

#include "kernels.h"

using namespace packmat;

// Bits per cell and cells per unit, by kind
static const uint32_t KIND_BITS[PACKMAT_NUM_KINDS] = {
    1, 64, 8, 16, 32, 4, 2
};
static const uint32_t KIND_CPW[PACKMAT_NUM_KINDS] = {
    64, 1, 8, 4, 2, 16, 64
};

// Rank entries are uint16_t
static const uint64_t MAX_RANKED_N = (uint64_t)1 << 16;

// A narrow kind holds residues up to 2^bits - 1, so n <= 2^bits; PK holds
// p = 5 and 7, GF3 p = 3
static int valid(int kind, uint64_t n, int ranked)
{
    if (kind < 0 || kind >= PACKMAT_NUM_KINDS)
        return 0;
    if (n < 2 || (kind == PACKMAT_GF2 && n != 2))
        return 0;
    if (kind == PACKMAT_PK)
        return n == 5 || n == 7;
    if (kind == PACKMAT_GF3)
        return n == 3;
    const uint32_t bits = KIND_BITS[kind];
    if (kind != PACKMAT_GF2 && bits < 64 && n > (uint64_t)1 << bits)
        return 0;
    return !ranked || n <= MAX_RANKED_N;
}

// a^e mod n
static uint64_t pow_mod(const packmat_field & f, uint64_t a, uint64_t e)
{
    uint64_t r = 1;
    while (e) {
        if (e & 1)
            r = mod_mul(f, r, a);
        a = mod_mul(f, a, a);
        e >>= 1;
    }
    return r;
}

// Miller-Rabin with the 12 primes up to 37 as bases, deterministic for
// n < 3.18 * 10^23 (Y. Jiang and Y. Deng, Math. Comp. 83 (2014)). Needs
// the reduction constants of f.
static int is_prime(const packmat_field & f)
{
    static const uint64_t BASES[] = { 2,  3,  5,  7,  11, 13,
                                      17, 19, 23, 29, 31, 37 };
    const uint64_t        n = f.n;
    for (uint64_t b : BASES) {
        if (n % b == 0)
            return n == b;
    }
    uint64_t d = n - 1;
    unsigned s = 0;
    while (d % 2 == 0) {
        d /= 2;
        s++;
    }
    for (uint64_t b : BASES) {
        uint64_t x = pow_mod(f, b, d);
        if (x == 1 || x == n - 1)
            continue;
        unsigned k = 1;
        for (; k < s; k++) {
            x = mod_mul(f, x, x);
            if (x == n - 1)
                break;
        }
        if (k == s)
            return 0;
    }
    return 1;
}

extern "C" {

int packmat_choose_kind(uint64_t n, uint32_t degree)
{
    if (degree != 1 || n < 2)
        return PACKMAT_NO_KIND;
    if (n == 2)
        return PACKMAT_GF2;
    if (n == 3)
        return PACKMAT_GF3;
    if (n == 5 || n == 7)
        return PACKMAT_PK;
    if (n <= (uint64_t)1 << 8)
        return PACKMAT_M8;
    if (n <= (uint64_t)1 << 16)
        return PACKMAT_M16;
    if (n <= (uint64_t)1 << 32)
        return PACKMAT_M32;
    return PACKMAT_M64;
}

size_t packmat_field_size(int kind, uint64_t n, int ranked)
{
    if (!valid(kind, n, ranked))
        return 0;
    size_t bytes = sizeof(packmat_field);
    if (ranked)
        bytes += ((size_t)n * sizeof(uint16_t) + 7) & ~(size_t)7;
    return bytes;
}

int packmat_field_init(packmat_field * f, int kind, uint64_t n, int ranked)
{
    if (!valid(kind, n, ranked))
        return PACKMAT_INVALID;
    f->kind = (uint32_t)kind;
    f->degree = 1;
    f->bits = KIND_BITS[kind];
    f->cpw = KIND_CPW[kind];
    f->n = n;
    f->norm = clz64(n);
    f->ninv = preinvert(n << f->norm);
    f->ranked = ranked ? 1 : 0;
    f->prime = (uint32_t)is_prime(*f);
    f->unused = 0;
    uint16_t * rank = packmat_field_rank(f);
    for (uint64_t x = 0; rank && x < n; x++)
        rank[x] = (uint16_t)x;
    return PACKMAT_OK;
}

uint16_t * packmat_field_rank(packmat_field * f)
{
    return f->ranked ? reinterpret_cast<uint16_t *>(f + 1) : 0;
}

int packmat_field_check(const packmat_field * f)
{
    if (f->kind >= PACKMAT_NUM_KINDS || f->ranked > 1 ||
        !valid((int)f->kind, f->n, (int)f->ranked))
        return 0;
    if (f->degree != 1 || f->bits != KIND_BITS[f->kind] ||
        f->cpw != KIND_CPW[f->kind])
        return 0;
    if (f->norm != clz64(f->n) || f->ninv != preinvert(f->n << f->norm))
        return 0;
    if (f->prime != (uint32_t)is_prime(*f) || f->unused != 0)
        return 0;
    const uint16_t * rank = rank_table(f);
    if (!rank)
        return 1;
    if (rank[0] != 0)
        return 0;

    // permutation test with a bitmap of MAX_RANKED_N bits (8 KiB)
    uint64_t seen[MAX_RANKED_N / 64] = { 0 };
    for (uint64_t x = 0; x < f->n; x++) {
        const uint16_t y = rank[x];
        if (y >= f->n || ((seen[y / 64] >> (y % 64)) & 1))
            return 0;
        seen[y / 64] |= (uint64_t)1 << (y % 64);
    }
    return 1;
}

uint32_t packmat_rows_per_word(const packmat_field * f, uint32_t ncols)
{
    return layout_rpw(f->cpw, ncols);
}

uint32_t packmat_stride(const packmat_field * f, uint32_t ncols)
{
    return unit_words(f) * layout_stride(f->cpw, ncols);
}

uint64_t
packmat_matrix_words(const packmat_field * f, uint32_t nrows, uint32_t ncols)
{
    return field_words(f, nrows, ncols);
}

uint64_t packmat_vector_words(const packmat_field * f, uint32_t len)
{
    return field_words(f, 1, len);
}

}    // extern "C"
