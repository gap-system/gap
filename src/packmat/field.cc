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

#include "ext.h"

#include <string.h>

using namespace packmat;

// Bits per cell and cells per unit, by kind; EXT's follow from its planes
// clang-format off
static const uint32_t KIND_BITS[PACKMAT_NUM_KINDS] = {
    1, 64, 8, 16, 32, 4, 2, 0
};
static const uint32_t KIND_CPW[PACKMAT_NUM_KINDS] = {
    64, 1, 8, 4, 2, 16, 64, 0
};
// clang-format on

// Rank entries are uint16_t
static const uint64_t MAX_RANKED_N = (uint64_t)1 << 16;

// 1 if q = p^e with p prime, e >= 2 and q <= 2^16, then p and e; else 0
static int ext_order(uint64_t q, uint32_t * p, uint32_t * e)
{
    if (q < 4 || q > MAX_RANKED_N)
        return 0;
    // p^2 <= 2^16, so p <= 256
    uint32_t d = 2;
    while (d <= 256 && q % d != 0)
        d++;
    if (d > 256)
        return 0;
    uint32_t k = 0;
    while (q % d == 0) {
        q /= d;
        k++;
    }
    if (q != 1 || k < 2)
        return 0;
    *p = d;
    *e = k;
    return 1;
}

// A narrow kind holds residues up to 2^bits - 1, so n <= 2^bits; PK holds
// p = 5 and 7, GF3 p = 3; EXT is always ranked
static int valid(int kind, uint64_t n, int ranked)
{
    if (kind < 0 || kind >= PACKMAT_NUM_KINDS)
        return 0;
    if (kind == PACKMAT_EXT) {
        uint32_t p, e;
        return ranked == 1 && ext_order(n, &p, &e);
    }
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

// Walk x^l for l < q - 1 from the polynomial of x, ExtInfo of f, and fill
// the log, exp and rank tables (the rank by logarithm), or check the log
// and exp tables. 0 if x does not generate GF(q)^* or, when checking, a
// table differs.
static int ext_tables(packmat_field * f, bool fill)
{
    const ExtInfo & x = ext_info(f);
    const uint32_t  p = x.p, e = x.e, q1 = x.q - 1;
    uint16_t *      rank = packmat_field_rank(f);
    uint16_t *      log = const_cast<uint16_t *>(ext_log(f));
    uint16_t *      exp = const_cast<uint16_t *>(ext_exp(f));
    if (fill) {
        for (uint32_t c = 0; c < x.q; c++)
            log[c] = 0xffff;    // above every log, which is < q - 1
    }

    uint32_t d[EXT_MAX_DEGREE] = { 1 }, pw[EXT_MAX_DEGREE];
    pw[0] = 1;
    for (uint32_t k = 1; k < e; k++)
        pw[k] = pw[k - 1] * p;
    for (uint32_t l = 0; l < q1; l++) {
        uint32_t c = 0;
        for (uint32_t k = 0; k < e; k++)
            c += d[k] * pw[k];
        if (fill) {
            if (c == 0 || log[c] != 0xffff)
                return 0;
            log[c] = (uint16_t)l;
            exp[l] = (uint16_t)c;
            rank[c] = (uint16_t)(l + 1);
        }
        else if (exp[l] != c || log[c] != l) {
            return 0;
        }
        // times x: x^e = -sum conway[k] x^k
        const uint32_t top = p - d[e - 1];
        for (uint32_t k = e; k-- > 0;)
            d[k] = ((k ? d[k - 1] : 0) + top * x.conway[k]) % p;
    }
    if (d[0] != 1)
        return 0;
    for (uint32_t k = 1; k < e; k++)
        if (d[k] != 0)
            return 0;
    if (fill) {
        log[0] = 0;
        exp[q1] = 1;
        rank[0] = 0;
    }
    if (log[0] != 0 || exp[q1] != 1)
        return 0;
    if (!ext_has_rows(x.q))
        return 1;
    uint64_t * rows = const_cast<uint64_t *>(ext_rows(f));
    for (uint32_t s = 0; s < x.q; s++) {
        uint64_t r = 0;
        for (uint32_t j = 0; s && j < e; j++) {
            const uint32_t c = exp[(log[s] + j) % q1];
            for (uint32_t k = 0; k < e; k++)
                r |= (uint64_t)((c >> k) & 1) << (8 * k + j);
        }
        if (fill)
            rows[s] = r;
        else if (rows[s] != r)
            return 0;
    }
    return 1;
}

static uint32_t ext_mu(uint32_t p)
{
    return (uint32_t)((((uint64_t)1 << 32) + p - 1) / p);
}

// The context without its rank table
static int ext_check(const packmat_field * f)
{
    uint32_t p, e;
    if (f->ranked != 1 || !ext_order(f->n, &p, &e) || f->degree != e ||
        f->prime != 1 || f->short_ops != ext_short_ops(p, e) ||
        f->norm != clz64(f->n) || f->ninv != preinvert(f->n << f->norm))
        return 0;
    const ExtInfo & x = ext_info(f);
    packmat_field   plane;
    packmat_field_init(&plane, packmat_choose_kind(p, 1), p, 0);
    if (memcmp(&plane, &x.plane, sizeof plane) != 0 ||
        f->bits != e * plane.bits || f->cpw != plane.cpw || x.p != p ||
        x.e != e || x.q != f->n || x.mu != ext_mu(p))
        return 0;
    for (uint32_t k = 0; k < EXT_MAX_DEGREE; k++)
        if (k < e ? x.conway[k] >= p : x.conway[k] != 0)
            return 0;
    return ext_tables(const_cast<packmat_field *>(f), false);
}

extern "C" {

int packmat_choose_kind(uint64_t n, uint32_t degree)
{
    if (degree >= 2 && n >= 2) {
        uint64_t q = 1;
        for (uint32_t k = 0; k < degree && q <= MAX_RANKED_N; k++)
            q *= n;
        uint32_t p, e;
        return ext_order(q, &p, &e) && p == n ? PACKMAT_EXT : PACKMAT_NO_KIND;
    }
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
        bytes += ext_table_bytes(n);
    if (kind == PACKMAT_EXT)
        bytes += sizeof(ExtInfo) + 2 * ext_table_bytes(n) +
                 (ext_has_rows(n) ? n * sizeof(uint64_t) : 0);
    return bytes;
}

int packmat_field_init(packmat_field * f, int kind, uint64_t n, int ranked)
{
    if (!valid(kind, n, ranked) || kind == PACKMAT_EXT)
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
    f->short_ops = 0;
    uint16_t * rank = packmat_field_rank(f);
    for (uint64_t x = 0; rank && x < n; x++)
        rank[x] = (uint16_t)x;
    return PACKMAT_OK;
}

int packmat_field_init_ext(packmat_field * f,
                           uint64_t        q,
                           const uint8_t * conway)
{
    uint32_t p, e;
    if (!ext_order(q, &p, &e))
        return PACKMAT_INVALID;
    for (uint32_t k = 0; k < e; k++)
        if (conway[k] >= p)
            return PACKMAT_INVALID;
    f->kind = PACKMAT_EXT;
    f->degree = e;
    f->n = q;
    f->norm = clz64(q);
    f->ninv = preinvert(q << f->norm);
    f->ranked = 1;
    f->prime = 1;
    f->short_ops = ext_short_ops(p, e);

    ExtInfo & x = const_cast<ExtInfo &>(ext_info(f));
    packmat_field_init(&x.plane, packmat_choose_kind(p, 1), p, 0);
    f->bits = e * x.plane.bits;
    f->cpw = x.plane.cpw;
    x.p = p;
    x.e = e;
    x.q = (uint32_t)q;
    x.mu = ext_mu(p);
    memset(x.conway, 0, sizeof x.conway);
    memcpy(x.conway, conway, e);
    return ext_tables(f, true) ? PACKMAT_OK : PACKMAT_INVALID;
}

uint16_t * packmat_field_rank(packmat_field * f)
{
    return f->ranked ? reinterpret_cast<uint16_t *>(f + 1) : 0;
}

int packmat_field_check(const packmat_field * f)
{
    if (f->kind == PACKMAT_EXT) {
        if (!ext_check(f))
            return 0;
    }
    else {
        if (f->kind >= PACKMAT_NUM_KINDS || f->ranked > 1 ||
            !valid((int)f->kind, f->n, (int)f->ranked))
            return 0;
        if (f->degree != 1 || f->bits != KIND_BITS[f->kind] ||
            f->cpw != KIND_CPW[f->kind])
            return 0;
        if (f->norm != clz64(f->n) || f->ninv != preinvert(f->n << f->norm))
            return 0;
        if (f->prime != (uint32_t)is_prime(*f) || f->short_ops != 0)
            return 0;
    }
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

uint64_t packmat_field_characteristic(const packmat_field * f)
{
    return f->kind == PACKMAT_EXT ? ext_info(f).p : f->n;
}

uint32_t packmat_field_conway(const packmat_field * f, uint8_t * conway)
{
    if (f->kind != PACKMAT_EXT)
        return 0;
    const ExtInfo & x = ext_info(f);
    memcpy(conway, x.conway, x.e);
    return x.e;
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
