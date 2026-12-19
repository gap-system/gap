/****************************************************************************
**
**  This file is part of GAP, a system for computational discrete algebra.
**
**  Copyright of GAP belongs to its developers, whose names are too numerous
**  to list here. Please refer to the COPYRIGHT file for details.
**
**  SPDX-License-Identifier: GPL-2.0-or-later
**
**  C API of the packed matrix core: dense matrices and vectors over GF(2),
**  Z/nZ (2 <= n < 2^64) and GF(q) (q = p^e <= 2^16). The core includes no
**  GAP headers, allocates no memory and keeps no global state.
**  test/example.c shows its use in C.
**
**  Contexts. A packmat_field describes the base ring: kind, n and
**  precomputed constants. The caller provides packmat_field_size() bytes
**  and fills them with packmat_field_init(); every other function takes
**  the context as its first argument f.
**
**  Objects. The entries of a matrix live in packmat_matrix_words(f, nrows,
**  ncols) words of uint64_t that the caller allocates (in GAP: the data
**  part of a bag). Functions see them through a view, a packmat_mat of
**  context, words and dimensions, passed by value. Build views right
**  before a call, since GAP bags move. A vector of length len is a 1 x len
**  view, made by packmat_vec_view.
**
**      // a 3 x 4 matrix over Z/7Z, with malloc in place of GAP bags
**      packmat_field * f = malloc(packmat_field_size(PACKMAT_M64, 7, 0));
**      packmat_field_init(f, PACKMAT_M64, 7, 0);
**      uint64_t * w =
**          malloc(packmat_matrix_words(f, 3, 4) * sizeof(uint64_t));
**      packmat_mat m = packmat_mat_view(f, w, 3, 4);
**      packmat_zero(m);
**      packmat_mat_set(m, 1, 2, 5);              // m[1,2] := 5
**      uint64_t x = packmat_mat_get(m, 1, 2);    // 5
**
**  Contract:
**  - Contexts, word buffers and scratch are 8-byte aligned. On 32-bit
**    builds GAP bag data is only 4-byte aligned, which i386 tolerates and
**    other 32-bit targets may not.
**  - Functions trust f: f->kind indexes a table, checked only in debug
**    builds. Validate a context of unknown origin, such as one from a
**    workspace, with packmat_field_check().
**  - The caller checks every index: i < nrows, j < ncols, x < n. Only
**    debug builds assert them; otherwise a row beyond nrows in a shared
**    word silently sets unused bits.
**  - Functions of several views need the same context in all of them,
**    and equal dimensions unless they state others; debug builds assert
**    both. The words of the views do not overlap unless the function
**    allows it ("dst may be a": dst.w == a.w).
**  - Dimensions are uint32_t; the caller checks that sizes fit in memory.
**  - A routine that needs scratch memory takes `void *scratch`, sized in
**    bytes by `size_t packmat_<op>_scratch(...)`; the result may be 0.
**  - Debug builds (PACKMAT_DEBUG or GAP_KERNEL_DEBUG defined) assert the
**    preconditions they can check.
**
**  Layout:
**  - A word is a uint64_t on every platform. A cell holds one entry; bits
**    per cell and cells per unit (cpw) depend on the kind of the field.
**    A unit is one word, and cell j of it occupies bits [j*bits,
**    (j+1)*bits); for GF3 see below.
**  - Matrices are row-major, and a row never straddles units. If
**    0 < ncols <= cpw/2, r = floor(cpw/ncols) rows share a unit: row i
**    starts at cell (i mod r)*ncols of unit i/r. Otherwise row i starts at
**    unit i*s, with s = ceil(ncols/cpw). A vector of length len has the
**    layout of both a 1 x len and a len x 1 matrix.
**  - GF3 stores residue x on two bit planes, as the bits x & 1 and x >> 1:
**    0 = (0,0), 1 = (1,0), 2 = (0,1). A unit of 64 cells is the pair of
**    words 2u (plane 0) and 2u + 1 (plane 1), cell j at bit j of both, so
**    a row is its units in order. The planes of a unit are adjacent
**    because an addition reads both, and so that a prefix of the words is
**    a prefix of the cells, as for the other kinds (vectors of different
**    lengths compare as views of the shorter one).
**  - EXT stores GF(q), q = p^e, e >= 2, as e planes, each a matrix of the
**    kind of GF(p) (GF2, GF3, PK or M8) with the dimensions of the whole,
**    one after the other. Plane k holds the coefficients of x^k, with x a
**    root of the defining polynomial (packmat_field_init_ext); a cell is
**    exchanged as its index sum c_k p^k < q. Bits and cpw of the context
**    are those of a cell across all planes and of a plane's unit. A view
**    puts plane k after k planes of its own size, so a view of row 0 of
**    an EXT matrix, or of a prefix of an EXT vector, is not that row or
**    prefix.
**  - Unused cells and bits are zero, and every cell holds a residue in
**    0..n-1 (for GF3: no cell (1,1); for EXT: every plane as its kind).
**    Functions expect and preserve this.
*/

#ifndef PACKMAT_PACKMAT_H
#define PACKMAT_PACKMAT_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Kinds: the storage and arithmetic variants. GF2: n = 2, 1 bit per cell.
// Mb: one residue mod n per cell of b bits, any 2 <= n <= 2^b (M64: n <
// 2^64). PK: n = 5 or 7, cells of 4 bits whose top bit is zero. GF3: n =
// 3, a bit in each of two planes. EXT: n = p^e <= 2^16, e >= 2, planes of
// the kind of GF(p).
enum {
    PACKMAT_NO_KIND = -1,
    PACKMAT_GF2 = 0,
    PACKMAT_M64 = 1,
    PACKMAT_M8 = 2,
    PACKMAT_M16 = 3,
    PACKMAT_M32 = 4,
    PACKMAT_PK = 5,
    PACKMAT_GF3 = 6,
    PACKMAT_EXT = 7,
    PACKMAT_NUM_KINDS
};

// Status codes
enum {
    PACKMAT_OK = 0,
    PACKMAT_NOT_UNIT = 1,       // the argument has no inverse mod n
    PACKMAT_INVALID = 2,        // kind, modulus or options do not fit
    PACKMAT_ZERO = 3,           // the vector is zero
    PACKMAT_INTERRUPTED = 4,    // the poll callback asked to stop
    PACKMAT_SINGULAR = 5,       // the matrix has no inverse
};

// Field context: plain data, so that it can live in a GAP bag and survive
// workspaces. Per-kind code is found through `kind`. If `ranked` is 1, a
// rank table of n uint16_t follows the struct (see packmat_field_rank);
// EXT's planes, polynomial and tables follow that.
typedef struct packmat_field {
    uint32_t kind;      // PACKMAT_GF2, PACKMAT_M8, ...
    uint32_t degree;    // 1 (prime fields and Z/nZ), e for EXT
    uint32_t bits;      // bits per cell (GF3: 2, one per plane)
    uint32_t cpw;       // cells per unit (GF3: 64)
    uint64_t n;         // modulus; for EXT the order q
    uint64_t ninv;      // Moeller-Granlund preinverse of n << norm
    uint32_t norm;      // leading zero bits of n
    uint32_t ranked;    // 1 if a rank table follows
    uint32_t prime;     // 1 if n is prime or the kind EXT, else 0
    uint32_t short_ops;    // index into PACKMAT_SHORT_OPS, 0 for none
} packmat_field;

/****************************************************************************
**
**  Field contexts
*/

// Kind for Z/nZ (degree 1) or GF(n^degree), or PACKMAT_NO_KIND: GF2 for
// n = 2, GF3 for n = 3, PK for n = 5 and 7, else the narrowest of M8, M16,
// M32 and M64 that holds n; EXT for prime n, degree >= 2 and n^degree <=
// 2^16.
int packmat_choose_kind(uint64_t n, uint32_t degree);

// Bytes needed for a context, including the rank table if `ranked`;
// 0 if the combination is invalid. Rank tables need n <= 2^16. EXT takes
// n = q and is always ranked.
size_t packmat_field_size(int kind, uint64_t n, int ranked);

// Initialise a context in packmat_field_size bytes at f. Returns
// PACKMAT_OK or PACKMAT_INVALID. A rank table starts as the identity, so
// packmat_compare uses residue order until the caller fills it. EXT needs
// packmat_field_init_ext.
int packmat_field_init(packmat_field * f, int kind, uint64_t n, int ranked);

// Initialise an EXT context for GF(q), q = p^e, in packmat_field_size(
// PACKMAT_EXT, q, 1) bytes at f. x is a root of X^e + sum conway[k] X^k,
// k < e, residues mod p; PACKMAT_INVALID unless x generates GF(q)^*. The
// rank table starts in the order of discrete logarithms: x^l has rank
// l + 1.
int packmat_field_init_ext(packmat_field * f,
                           uint64_t        q,
                           const uint8_t * conway);

// Rank table: rank[x] orders residue x for packmat_compare; NULL if none.
// The caller may overwrite it with any permutation of 0..n-1 that keeps
// rank[0] = 0, i.e. zero sorts first.
uint16_t * packmat_field_rank(packmat_field * f);

// 1 if f is a consistent context: constants, and a rank table as above.
int packmat_field_check(const packmat_field * f);

// Characteristic of the base ring: n, or p for EXT.
uint64_t packmat_field_characteristic(const packmat_field * f);

// For EXT the coefficients conway[k], k < e, of packmat_field_init_ext,
// and e; 0 for other kinds.
uint32_t packmat_field_conway(const packmat_field * f, uint8_t * conway);

/****************************************************************************
**
**  Layout
*/

// Rows per unit (a word, for GF3 two): floor(cpw/ncols) if 0 < ncols <=
// cpw/2, else 1.
uint32_t packmat_rows_per_word(const packmat_field * f, uint32_t ncols);

// Words per row: those of ceil(ncols/cpw) units if rows_per_word is 1,
// else 0. For EXT those of all planes; a row of a plane has 1/e of them.
uint32_t packmat_stride(const packmat_field * f, uint32_t ncols);

// Words of an nrows x ncols matrix, and of a vector of length len.
uint64_t packmat_matrix_words(const packmat_field * f,
                              uint32_t              nrows,
                              uint32_t              ncols);
uint64_t packmat_vector_words(const packmat_field * f, uint32_t len);

/****************************************************************************
**
**  Views
*/

// A matrix as functions see it. The words belong to the caller.
typedef struct packmat_mat {
    const packmat_field * f;
    uint64_t *            w;    // word 0 of the entries
    uint32_t              nrows;
    uint32_t              ncols;
} packmat_mat;

static inline packmat_mat packmat_mat_view(const packmat_field * f,
                                           uint64_t *            w,
                                           uint32_t              nrows,
                                           uint32_t              ncols)
{
    packmat_mat m;
    m.f = f;
    m.w = w;
    m.nrows = nrows;
    m.ncols = ncols;
    return m;
}

// A vector of length len, as a 1 x len view
static inline packmat_mat
packmat_vec_view(const packmat_field * f, uint64_t * w, uint32_t len)
{
    return packmat_mat_view(f, w, 1, len);
}

/****************************************************************************
**
**  Entries, as residues 0..n-1
*/

// Entry (i, j) of m.
uint64_t packmat_mat_get(packmat_mat m, uint32_t i, uint32_t j);

// Set entry (i, j) of m to x.
void packmat_mat_set(packmat_mat m, uint32_t i, uint32_t j, uint64_t x);

// Entry i of the vector view v (nrows = 1).
uint64_t packmat_vec_get(packmat_mat v, uint32_t i);

// Set entry i of the vector view v to x.
void packmat_vec_set(packmat_mat v, uint32_t i, uint64_t x);

/****************************************************************************
**
**  Whole objects
*/

// Fill with zeros.
void packmat_zero(packmat_mat m);

// Fill with ones on the diagonal, zeros elsewhere; any shape.
void packmat_identity(packmat_mat m);

// Copy the entries of src to dst.
void packmat_copy(packmat_mat dst, packmat_mat src);

// 1 if equal, else 0.
int packmat_equal(packmat_mat a, packmat_mat b);

// -1, 0 or 1: a against b, lexicographically in row-major entry order,
// entries ordered by the rank table, or as residues without one. For
// vectors of different lengths compare views of the shorter length (not
// for EXT, see Layout): a nonzero result is the answer, and 0 means the
// shorter one sorts first.
int packmat_compare(packmat_mat a, packmat_mat b);

// 64-bit hash of (nrows, ncols, words), the same on every platform; the
// formula is in matrix.cc.
uint64_t packmat_hash(packmat_mat m);

// 1 if every entry is zero.
int packmat_is_zero(packmat_mat m);

// 1 if square with ones on the diagonal and zeros elsewhere (also 0 x 0).
int packmat_is_identity(packmat_mat m);

// 1 if unused cells and bits are zero and all cells are below n. For
// debugging and tests.
int packmat_check_invariants(packmat_mat m);

/****************************************************************************
**
**  Arithmetic, rows, columns, copies and products
**
**  Scalars s are residues below n. Ranges of entries are half-open: from
**  <= i < to; an empty range (from >= to) does nothing, and otherwise
**  to <= length. Debug builds assert dimensions, indices and scalars.
*/

// Interrupt check for the products. They call poll(data) after about
// every 2^16 word operations; a nonzero result makes them return
// PACKMAT_INTERRUPTED. NULL: no checks.
typedef int (*packmat_poll)(void * data);

// A list of len row or column indices: idx[0..len), or first, first + 1,
// ..., first + len - 1 if idx is NULL. Copies between column ranges, or
// index lists of consecutive columns, are word copies; others go by cell.
typedef struct packmat_index {
    const uint32_t * idx;
    uint32_t         first;
    uint32_t         len;
} packmat_index;

static inline packmat_index packmat_range(uint32_t first, uint32_t len)
{
    packmat_index r;
    r.idx = 0;
    r.first = first;
    r.len = len;
    return r;
}

static inline packmat_index packmat_indices(const uint32_t * idx,
                                            uint32_t         len)
{
    packmat_index r;
    r.idx = idx;
    r.first = 0;
    r.len = len;
    return r;
}

// Whole objects of equal dimensions: dst = a + b, a - b, -a and s*a;
// dst may be a or b.
void packmat_add(packmat_mat dst, packmat_mat a, packmat_mat b);
void packmat_sub(packmat_mat dst, packmat_mat a, packmat_mat b);
void packmat_neg(packmat_mat dst, packmat_mat a);
void packmat_scale(packmat_mat dst, packmat_mat a, uint64_t s);

// dst += s*a; dst may be a.
void packmat_addmul(packmat_mat dst, packmat_mat a, uint64_t s);

// The same on the words of vectors of 1 to PACKMAT_SHORT_LEN cells over the
// small EXT fields, by functions for one degree and plane kind: a caller
// saves the tests for the route, as much work as the vector. d += s*a and
// d = s*a, s != 0, and d = a + b; d may be a or b.
enum { PACKMAT_SHORT_LEN = 64 };

typedef void packmat_short_mul(const packmat_field * f,
                               uint64_t *            d,
                               const uint64_t *      a,
                               uint32_t              len,
                               uint64_t              s);
typedef void packmat_short_sum(uint64_t *       d,
                               const uint64_t * a,
                               const uint64_t * b,
                               uint32_t         len);

typedef struct packmat_short_ops {
    packmat_short_mul * addmul;
    packmat_short_mul * scale;
    packmat_short_sum * add;
} packmat_short_ops;

extern const packmat_short_ops PACKMAT_SHORT_OPS[];

// Those for vectors of len cells over f, or NULL
static inline const packmat_short_ops *
packmat_short_vec(const packmat_field * f, uint32_t len)
{
    return f->short_ops && len - 1 < PACKMAT_SHORT_LEN
               ? &PACKMAT_SHORT_OPS[f->short_ops]
               : 0;
}

// Number of nonzero entries of m, and of entries in which a and b differ.
uint64_t packmat_weight(packmat_mat m);
uint64_t packmat_distance(packmat_mat a, packmat_mat b);

// Vectors. dst[i] += s*src[i] for i in [from, to), and no other entry;
// dst may be src.
void packmat_vec_addmul(
    packmat_mat dst, packmat_mat src, uint64_t s, uint32_t from, uint32_t to);

// v[i] *= s for i in [from, to), and no other entry.
void packmat_vec_scale(packmat_mat v, uint64_t s, uint32_t from, uint32_t to);

// Sum of a[i]*b[i], for vectors of equal length.
uint64_t packmat_vec_dot(packmat_mat a, packmat_mat b);

// Index of the first nonzero entry at or after from, or the length if
// there is none.
uint32_t packmat_vec_position_nonzero(packmat_mat v, uint32_t from);

// 1 + the index of the last nonzero entry; 0 if v is zero.
uint32_t packmat_vec_position_last_nonzero(packmat_mat v);

// Scale v so that its first nonzero entry becomes 1: PACKMAT_OK. If v is
// zero, PACKMAT_ZERO; if that entry is not a unit, PACKMAT_NOT_UNIT; in
// both cases v is unchanged.
int packmat_vec_normalize(packmat_mat v);

// Swap rows i and j of m; i may be j.
void packmat_swap_rows(packmat_mat m, uint32_t i, uint32_t j);

// Row i *= s.
void packmat_mult_row(packmat_mat m, uint32_t i, uint64_t s);

// Row i += s * row j; i may be j.
void packmat_add_rows(packmat_mat m, uint32_t i, uint32_t j, uint64_t s);

// Column of the first nonzero entry of row i at or after column from, or
// ncols if there is none.
uint32_t
packmat_position_nonzero_in_row(packmat_mat m, uint32_t i, uint32_t from);

// Columns, cell by cell: swap columns i and j of m; i may be j.
void packmat_swap_cols(packmat_mat m, uint32_t i, uint32_t j);

// Column i *= s.
void packmat_mult_col(packmat_mat m, uint32_t i, uint64_t s);

// Column i += s * column j; i may be j.
void packmat_add_cols(packmat_mat m, uint32_t i, uint32_t j, uint64_t s);

// v = row i of m; v has length m.ncols, need not be initialised and may
// not overlap m.
void packmat_copy_row_to_vector(packmat_mat v, packmat_mat m, uint32_t i);

// Row i of m = v; v has length m.ncols. If i > 0 and m is not over EXT, v
// may be row 0 of m (v.w == m.w).
void packmat_copy_vector_to_row(packmat_mat m, uint32_t i, packmat_mat v);

// dst = src{rows}{cols}, of dimensions rows.len x cols.len; dst need not
// be initialised and may not overlap src. Applied to vectors with rows =
// packmat_range(0, 1), it extracts a sub-vector.
void packmat_extract_submatrix(packmat_mat   dst,
                               packmat_mat   src,
                               packmat_index rows,
                               packmat_index cols);

// dst{drows}{dcols} = src{srows}{scols}, with drows.len = srows.len and
// dcols.len = scols.len; other entries of dst are unchanged. Indices may
// repeat: the last write wins. dst may be src (the same view) if no entry
// is both read and written: drows and srows, or dcols and scols, have no
// index in common.
void packmat_copy_submatrix(packmat_mat   dst,
                            packmat_mat   src,
                            packmat_index drows,
                            packmat_index srows,
                            packmat_index dcols,
                            packmat_index scols);

// dst{dcols} = src{scols}, for vectors; dst may be src if dcols and scols
// have no index in common.
void packmat_copy_subvector(packmat_mat   dst,
                            packmat_mat   src,
                            packmat_index dcols,
                            packmat_index scols);

// dst = the transpose of src, of dimensions src.ncols x src.nrows; dst
// need not be initialised and may not overlap src.
void packmat_transpose(packmat_mat dst, packmat_mat src);

// Products: dst need not be initialised and may not overlap a factor;
// the factors may be the same. They return PACKMAT_OK, or
// PACKMAT_INTERRUPTED with some valid object in dst.

// Bytes of scratch for packmat_mul of an m x k by a k x n matrix, and for
// packmat_vec_mul_mat with m = 1. At most 256 KiB; for EXT plus the larger
// of two planes of the result and, if m, k, n >= 20 (32 for e > 8), the
// planes of Karatsuba: one of each factor and of the result (e = 2: the
// larger of one of the first factor and of the result, and one of the
// second). 0 if the product needs none (small or thin shapes), and then
// scratch may be NULL.
size_t packmat_mul_scratch(const packmat_field * f,
                           uint32_t              m,
                           uint32_t              k,
                           uint32_t              n);

// dst = a*b, with a.ncols = b.nrows; dst is a.nrows x b.ncols. scratch
// may hold anything on entry and does not overlap dst or a factor.
int packmat_mul(packmat_mat  dst,
                packmat_mat  a,
                packmat_mat  b,
                void *       scratch,
                packmat_poll poll,
                void *       data);

// dst = v*m, of length m.ncols; v has length m.nrows. scratch as for
// packmat_mul.
int packmat_vec_mul_mat(packmat_mat  dst,
                        packmat_mat  v,
                        packmat_mat  m,
                        void *       scratch,
                        packmat_poll poll,
                        void *       data);

// dst = m*v, v as a column, of length m.nrows; v has length m.ncols.
int packmat_mat_mul_vec(packmat_mat  dst,
                        packmat_mat  m,
                        packmat_mat  v,
                        packmat_poll poll,
                        void *       data);

// dst = the Kronecker product, (a.nrows*b.nrows) x (a.ncols*b.ncols),
// with entry (i*b.nrows + k, j*b.ncols + l) = a[i,j]*b[k,l]. The caller
// checks that the dimensions fit in uint32_t.
int packmat_kronecker(packmat_mat  dst,
                      packmat_mat  a,
                      packmat_mat  b,
                      packmat_poll poll,
                      void *       data);

/****************************************************************************
**
**  Elimination over fields only: the caller checks f->prime, and debug
**  builds assert it. The routines poll as the products do and return
**  PACKMAT_INTERRUPTED if asked to stop. Scratch, of the size the queries
**  give: for packmat_echelon at most 256 KiB; for packmat_rank and
**  packmat_determinant a copy of the matrix plus at most 256 KiB (PK and
**  GF3 copy rows that share units into a unit each; their rank copies the
**  transpose if its rows do not share units); for packmat_inverse room
**  for n indices plus at most 256 KiB (PK adds a copy of n words if n <=
**  8, GF3 one of n units if n <= 32, EXT n^2 words, plus q for odd q, if n
**  <= 32 and p = 2 or q <= 256; EXT takes a plane of the matrix instead of
**  the 256 KiB where that is larger). A query beyond size_t gives SIZE_MAX.
*/

// Flags of packmat_echelon
enum {
    PACKMAT_ECHELON_REDUCED = 1,    // also clear the entries above pivots
};

// Bytes of scratch for packmat_echelon
size_t packmat_echelon_scratch(const packmat_field * f,
                               uint32_t              nrows,
                               uint32_t              ncols);

// Row echelon form of m, in place: afterwards row i < rank has a 1 in
// column pivots[i], zeros left of it and, below it, zeros in that column
// (with PACKMAT_ECHELON_REDUCED, also above it); pivots increase, and rows
// from rank on are zero. Each pivot row is the first row at or below the
// current one with a nonzero entry in the column, swapped up.
//
// The same row operations (swaps, scaling by a unit, adding a multiple of
// one row to another) are applied to *t if t is not NULL: a matrix with
// m.nrows rows, disjoint from m. A t that starts as the identity ends as
// T with T * m(before) = m(after).
//
// Outputs, each unless NULL: pivots[0..rank), room for min(nrows, ncols);
// *rank; *det, the determinant of m before the call, for square m only.
//
// Returns PACKMAT_OK, or PACKMAT_INTERRUPTED after a whole row operation:
// T * m(before) = m(after) still holds, and the outputs are undefined.
int packmat_echelon(packmat_mat   m,
                    packmat_mat * t,
                    unsigned      flags,
                    uint32_t *    pivots,
                    uint32_t *    rank,
                    uint64_t *    det,
                    void *        scratch,
                    packmat_poll  poll,
                    void *        data);

// *rank = the rank of a; a is unchanged.
size_t
packmat_rank_scratch(const packmat_field * f, uint32_t nrows, uint32_t ncols);
int packmat_rank(packmat_mat  a,
                 uint32_t *   rank,
                 void *       scratch,
                 packmat_poll poll,
                 void *       data);

// *det = the determinant of the square matrix a; 1 for 0 x 0.
size_t packmat_determinant_scratch(const packmat_field * f, uint32_t n);
int    packmat_determinant(packmat_mat  a,
                           uint64_t *   det,
                           void *       scratch,
                           packmat_poll poll,
                           void *       data);

// dst = a^-1, for square a; dst need not be initialised and may not
// overlap a. PACKMAT_SINGULAR if a has no inverse: then, as after an
// interrupt, dst holds some valid matrix.
size_t packmat_inverse_scratch(const packmat_field * f, uint32_t n);
int    packmat_inverse(packmat_mat  dst,
                       packmat_mat  a,
                       void *       scratch,
                       packmat_poll poll,
                       void *       data);

/****************************************************************************
**
**  Residue arithmetic mod n, for any context; for EXT mod q, which is not
**  the field's arithmetic
**
**  Arguments are residues below n unless stated otherwise.
*/

// a mod n, any a.
uint64_t packmat_mod_reduce(const packmat_field * f, uint64_t a);

// (hi*2^64 + lo) mod n; needs hi < n.
uint64_t
packmat_mod_reduce2(const packmat_field * f, uint64_t hi, uint64_t lo);

// a + b, a - b and -a mod n.
uint64_t packmat_mod_add(const packmat_field * f, uint64_t a, uint64_t b);
uint64_t packmat_mod_sub(const packmat_field * f, uint64_t a, uint64_t b);
uint64_t packmat_mod_neg(const packmat_field * f, uint64_t a);

// a*b mod n through the preinverse.
uint64_t packmat_mod_mul(const packmat_field * f, uint64_t a, uint64_t b);

// Shoup constant floor(s*2^64/n) for a fixed factor s; needs n < 2^63.
uint64_t packmat_mod_shoup(const packmat_field * f, uint64_t s);

// a*s mod n for any a, with sp = packmat_mod_shoup(f, s); needs n < 2^63.
uint64_t packmat_mod_mul_shoup(const packmat_field * f,
                               uint64_t              a,
                               uint64_t              s,
                               uint64_t              sp);

// Inverse of a mod n into *inv: PACKMAT_OK, or PACKMAT_NOT_UNIT if
// gcd(a, n) > 1 (*inv untouched).
int packmat_mod_inv(const packmat_field * f, uint64_t a, uint64_t * inv);

#ifdef __cplusplus
}
#endif

#endif    // PACKMAT_PACKMAT_H
