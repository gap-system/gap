/****************************************************************************
**
**  This file is part of GAP, a system for computational discrete algebra.
**
**  Copyright of GAP belongs to its developers, whose names are too numerous
**  to list here. Please refer to the COPYRIGHT file for details.
**
**  SPDX-License-Identifier: GPL-2.0-or-later
**
**  This file contains the loops for arithmetic modulo n on packed matrices
**  and vectors, see packmat.cc.
**
**  Each loop works on "runs": arrays of consecutive entries, such as a row, a
**  vector or a whole matrix. An entry is a residue in [0..n-1]. Its type T
**  is UInt1, UInt2 or UInt4, and n is at most 2^8, 2^16 or 2^32. Hence n
**  itself may not fit into T, but it always fits into the type of twice the
**  size, in which all computations are done.
**
**  A result may be stored in the place of an argument, but runs must not
**  overlap in part.
*/

#ifndef GAP_PACKMAT_KERNELS_H
#define GAP_PACKMAT_KERNELS_H

#include "common.h"

// gcc uses vector instructions for the loops in this file only with -O3. With
// 1 byte per entry they are then about six times faster.
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC push_options
#pragma GCC optimize("O3")
#endif

// Twice<T>::Type is the unsigned integer type of twice the size of T
template <typename T>
struct Twice;
template <>
struct Twice<UInt1> {
    using Type = UInt2;
};
template <>
struct Twice<UInt2> {
    using Type = UInt4;
};
template <>
struct Twice<UInt4> {
    using Type = UInt8;
};

// x mod n, for x < 2n
template <typename W>
static inline W ReduceOnce(W x, W n)
{
    return x >= n ? x - n : x;
}

// r = a + b
template <typename T>
static void AddRuns(T * r, const T * a, const T * b, UInt len, UInt8 modulus)
{
    using W = typename Twice<T>::Type;
    const W n = (W)modulus;
    for (UInt i = 0; i < len; i++)
        r[i] = (T)ReduceOnce<W>((W)a[i] + b[i], n);
}

// r = a - b
template <typename T>
static void
SubtractRuns(T * r, const T * a, const T * b, UInt len, UInt8 modulus)
{
    using W = typename Twice<T>::Type;
    const W n = (W)modulus;
    for (UInt i = 0; i < len; i++)
        r[i] = (T)ReduceOnce<W>((W)a[i] + n - b[i], n);
}

/****************************************************************************
**
**  Multiplication by a fixed residue c, without a division for each entry.
**
**  Let B = 2^8, 2^16 or 2^32, so that x < B for each entry x, and
**
**      quot = floor( c * B / n )    and    q = floor( quot * x / B ).
**
**  Then q is the quotient of c * x by n, or smaller by 1: it is at most
**  c * x / n, and since quot > c * B / n - 1 and x < B, it is larger than
**
**      ( c * B / n - 1 ) * x / B - 1  >  c * x / n - 2.
**
**  So c * x - q * n lies in [0..2n-1]. The products c * x and quot * x fit
**  into W, as all factors are less than B.
*/
template <typename T>
static inline typename Twice<T>::Type Quot(UInt4 c, UInt8 modulus)
{
    return (typename Twice<T>::Type)(((UInt8)c << (8 * sizeof(T))) / modulus);
}

// c * x mod n, with quot = Quot<T>(c, n)
template <typename T, typename W>
static inline W MultiplyEntry(W c, W quot, T x, W n)
{
    const W q = (W)(quot * x) >> (8 * sizeof(T));
    return ReduceOnce<W>(c * x - q * n, n);
}

// r = c * a
template <typename T>
static void
MultiplyRun(T * r, const T * a, UInt4 factor, UInt len, UInt8 modulus)
{
    using W = typename Twice<T>::Type;
    const W n = (W)modulus;
    const W c = (W)factor;
    const W quot = Quot<T>(factor, modulus);
    for (UInt i = 0; i < len; i++)
        r[i] = (T)MultiplyEntry<T, W>(c, quot, a[i], n);
}

// r = r + c * a
template <typename T>
static void
AddMultipleOfRun(T * r, const T * a, UInt4 factor, UInt len, UInt8 modulus)
{
    using W = typename Twice<T>::Type;
    const W n = (W)modulus;
    const W c = (W)factor;
    const W quot = Quot<T>(factor, modulus);
    for (UInt i = 0; i < len; i++) {
        const W x = MultiplyEntry<T, W>(c, quot, a[i], n);
        r[i] = (T)ReduceOnce<W>(x + r[i], n);
    }
}

// The smallest i >= start with a[i] != 0, or len if there is none. start must
// be at most len.
template <typename T>
static UInt FirstNonZero(const T * a, UInt start, UInt len)
{
    UInt i = start;
    while (i < len && a[i] == 0)
        i++;
    return i;
}

// Exchange the len bytes at a and at b
static inline void SwapBytes(UInt1 * a, UInt1 * b, UInt len)
{
    for (UInt i = 0; i < len; i++) {
        const UInt1 x = a[i];
        a[i] = b[i];
        b[i] = x;
    }
}

#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC pop_options
#endif

#endif    // GAP_PACKMAT_KERNELS_H
