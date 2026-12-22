/****************************************************************************
**
**  This file is part of GAP, a system for computational discrete algebra.
**
**  Copyright of GAP belongs to its developers, whose names are too numerous
**  to list here. Please refer to the COPYRIGHT file for details.
**
**  SPDX-License-Identifier: GPL-2.0-or-later
**
**  This file contains the kernel functions for packed matrices and vectors,
**  the objects in the filters 'IsPackedMatrixRep' and 'IsPackedVectorRep'.
**  They are installed as methods in lib/matobjpacked.gi.
**
**  The base domain is GF(p), p a prime, or Integers mod n, where p and n are
**  at most 2^32. An entry is stored as its residue in [0..n-1], in 1, 2 or 4
**  bytes, whichever is the first that fits.
**
**  A packed matrix is a bag of type 'T_DATOBJ' of the form
**
**      +------+-------+-------+---------+---------+- - - -+---------+
**      | type | nrows | ncols |  entry  |  entry  |       |  entry  |
**      |      |       |       | [1,1]   | [1,2]   |       | [nr,nc] |
**      +------+-------+-------+---------+---------+- - - -+---------+
**
**  with the entries row after row and no gaps. A packed vector is stored as
**  a matrix with one row. Only the type tells them apart.
**
**  Everything that depends on the base domain is in the data of the type, a
**  plain list described at 'enum DataPos' below. The library creates it, see
**  'PackedTypes' in lib/matobjpacked.gi.
*/

extern "C" {

#include "packmat.h"

#include "ariths.h"
#include "bool.h"
#include "calls.h"
#include "error.h"
#include "finfield.h"
#include "gvars.h"
#include "integer.h"
#include "lists.h"
#include "modules.h"
#include "objects.h"
#include "opers.h"
#include "plist.h"

}    // extern "C"

#include "packmat_kernels.h"

#include <string.h>


// The type of a packed object contains a list which describes the base
// domain. The attribute 'PackedTypes' of the base domain creates it, see
// lib/matobjpacked.gi. These are the positions in this list.
enum DataPos {
    // the base domain
    DATA_BASE_DOMAIN = 1,

    // the number of bytes of an entry: 1, 2 or 4
    DATA_ENTRY_SIZE = 2,

    // For GF(p) with p < 2^16, whose elements are immediate objects of the
    // kernel ("internal FFEs"): the element Z(p), whose field has tables
    // that translate between residues and elements, see 'IntToFFVTable' in
    // src/finfield.h. For all other base domains 'fail'.
    DATA_PRIMITIVE_ROOT = 3,

    // For the other base domains: the type of the elements, which are
    // positional objects with the residue as only component
    DATA_ELEMENT_TYPE = 4,

    // the number n of elements of the base domain, an integer
    DATA_MODULUS = 5,
};

// The part of a packed matrix before the entries
struct PackedHeader {
    Obj   type;
    UInt4 nrows;
    UInt4 ncols;
};

// Limit for the size of a packed object in bytes: half of the limit for all
// bags, since 'NewBag' adds the size of its own header and rounds up, which
// must not overflow on 32-bit systems
static const UInt MAX_PACKED_SIZE = (UInt)1 << (sizeof(UInt) == 8 ? 47 : 31);

// Copies of global variables set in lib/matobjpacked.gd and .gi
static Obj IsPackedMatrixRepFilt;
static Obj IsPackedVectorRepFilt;
static Obj ResidueInBaseDomainFunc;


/****************************************************************************
**
*F * * * * * * * * * * * * * access to the objects * * * * * * * * * * * * * *
**
**  Pointers into a bag become invalid when GAP code runs or memory is
**  allocated, so 'GetEntry' and 'SetEntry' look them up each time.
*/
static BOOL IsPackedMat(Obj obj)
{
    return TNUM_OBJ(obj) == T_DATOBJ &&
           DoFilter(IsPackedMatrixRepFilt, obj) == True;
}

static BOOL IsPackedVec(Obj obj)
{
    return TNUM_OBJ(obj) == T_DATOBJ &&
           DoFilter(IsPackedVectorRepFilt, obj) == True;
}

static void RequirePackedMat(const char * funcname, Obj obj)
{
    if (!IsPackedMat(obj))
        RequireArgumentEx(funcname, obj, "<mat>", "must be a packed matrix");
}

static void RequirePackedVec(const char * funcname, Obj obj)
{
    if (!IsPackedVec(obj))
        RequireArgumentEx(funcname, obj, "<vec>", "must be a packed vector");
}

static void RequirePacked(const char * funcname, Obj obj)
{
    if (!IsPackedMat(obj) && !IsPackedVec(obj))
        RequireArgumentEx(funcname, obj, "<obj>",
                          "must be a packed matrix or vector");
}

static Obj TypeData(Obj obj)
{
    return DATA_TYPE(TYPE_DATOBJ(obj));
}

static Obj BaseDomain(Obj obj)
{
    return ELM_PLIST(TypeData(obj), DATA_BASE_DOMAIN);
}

static UInt EntrySize(Obj obj)
{
    return INT_INTOBJ(ELM_PLIST(TypeData(obj), DATA_ENTRY_SIZE));
}

static UInt8 Modulus(Obj obj)
{
    return UInt8_ObjInt(ELM_PLIST(TypeData(obj), DATA_MODULUS));
}

static UInt NrRows(Obj obj)
{
    return ((const PackedHeader *)CONST_ADDR_OBJ(obj))->nrows;
}

static UInt NrCols(Obj obj)
{
    return ((const PackedHeader *)CONST_ADDR_OBJ(obj))->ncols;
}

static const void * ConstEntries(Obj obj)
{
    return (const PackedHeader *)CONST_ADDR_OBJ(obj) + 1;
}

static void * Entries(Obj obj)
{
    return (PackedHeader *)ADDR_OBJ(obj) + 1;
}

// The residue stored as entry number i, counted from 0 and row after row
static UInt4 GetEntry(Obj obj, UInt i)
{
    const void * entries = ConstEntries(obj);
    switch (EntrySize(obj)) {
    case 1:
        return ((const UInt1 *)entries)[i];
    case 2:
        return ((const UInt2 *)entries)[i];
    default:
        return ((const UInt4 *)entries)[i];
    }
}

static void SetEntry(Obj obj, UInt i, UInt4 residue)
{
    void * entries = Entries(obj);
    switch (EntrySize(obj)) {
    case 1:
        ((UInt1 *)entries)[i] = (UInt1)residue;
        break;
    case 2:
        ((UInt2 *)entries)[i] = (UInt2)residue;
        break;
    default:
        ((UInt4 *)entries)[i] = residue;
        break;
    }
}


/****************************************************************************
**
*F * * * * * * * * * * * * *  elements and residues  * * * * * * * * * * * * *
*/

// The element of the base domain with the given residue; may allocate
static Obj ElementOfResidue(Obj data, UInt4 residue)
{
    Obj root = ELM_PLIST(data, DATA_PRIMITIVE_ROOT);
    if (IS_FFE(root)) {
        const FF ff = FLD_FFE(root);
        return NEW_FFE(ff, IntToFFVTable(ff)[residue]);
    }

    Obj r = ObjInt_UInt(residue);
    Obj x = NewBag(T_POSOBJ, 2 * sizeof(Obj));
    SET_TYPE_POSOBJ(x, ELM_PLIST(data, DATA_ELEMENT_TYPE));
    ADDR_OBJ(x)[1] = r;
    CHANGED_BAG(x);
#ifdef HPCGAP
    // all residue classes are read-only, so that threads can share them
    MakeBagReadOnly(x);
#endif
    return x;
}

// The residue of x; an error if x is not in the base domain. May run GAP
// code.
static UInt4 ResidueOfElement(Obj data, Obj x)
{
    if (IS_FFE(x)) {
        // the tables are only for x written as an element of GF(p), not of a
        // larger field
        Obj root = ELM_PLIST(data, DATA_PRIMITIVE_ROOT);
        if (IS_FFE(root) && FLD_FFE(x) == FLD_FFE(root))
            return FFVToIntTable(FLD_FFE(x))[VAL_FFE(x)];
    }
    else if (TNUM_OBJ(x) == T_POSOBJ &&
             TYPE_POSOBJ(x) == ELM_PLIST(data, DATA_ELEMENT_TYPE)) {
        return UInt_ObjInt(ElmPosObj(x, 1));
    }

    // everything else, such as elements of GF(p) written over a larger field
    Obj r = CALL_2ARGS(ResidueInBaseDomainFunc,
                       ELM_PLIST(data, DATA_BASE_DOMAIN), x);
    return UInt_ObjInt(r);
}

// The residue of a scalar s, which is an element of the base domain, an
// integer, or a rational number whose denominator is invertible modulo n; an
// error for anything else. May run GAP code.
static UInt4 ResidueOfScalar(Obj data, Obj s)
{
    if (IS_INT(s) || TNUM_OBJ(s) == T_RAT)
        return UInt_ObjInt(MOD(s, ELM_PLIST(data, DATA_MODULUS)));
    return ResidueOfElement(data, s);
}


/****************************************************************************
**
*F * * * * * * * * * * * * creating and unpacking  * * * * * * * * * * * * * *
*/

/****************************************************************************
**
*F  FuncPACKMAT_NEW( <self>, <type>, <nrows>, <ncols> ) . . . new zero object
**
**  <type> must be one of the types made by 'PackedTypes'; this is not
**  checked. For a vector type, <nrows> must be 1.
*/
static Obj FuncPACKMAT_NEW(Obj self, Obj type, Obj nrows, Obj ncols)
{
    RequireNonnegativeSmallInt(SELF_NAME, nrows);
    RequireNonnegativeSmallInt(SELF_NAME, ncols);
    const UInt nr = INT_INTOBJ(nrows);
    const UInt nc = INT_INTOBJ(ncols);
    const UInt size = INT_INTOBJ(ELM_PLIST(DATA_TYPE(type), DATA_ENTRY_SIZE));

    // the header has 4 bytes for each of nr and nc, and the division avoids
    // an overflow in their product
    const UInt max = (MAX_PACKED_SIZE - sizeof(PackedHeader)) / size;
    if ((UInt4)nr != nr || (UInt4)nc != nc || (nc != 0 && nr > max / nc))
        ErrorMayQuit(
            "a packed matrix with %d rows and %d columns is too large", nr,
            nc);

    // the entries of a new bag are zero
    Obj obj = NewBag(T_DATOBJ, sizeof(PackedHeader) + nr * nc * size);
    PackedHeader * header = (PackedHeader *)ADDR_OBJ(obj);
    header->nrows = nr;
    header->ncols = nc;
    SetTypeDatObj(obj, type);
    return obj;
}

/****************************************************************************
**
*F  FuncPACKMAT_COPY( <self>, <obj>, <type> ) . . . . . copy with a given type
**
**  <type> must be one of the types made by 'PackedTypes' for the base domain
**  of <obj>; this is not checked.
*/
static Obj FuncPACKMAT_COPY(Obj self, Obj obj, Obj type)
{
    RequirePacked(SELF_NAME, obj);

    Obj copy = NewBag(T_DATOBJ, SIZE_OBJ(obj));
    memcpy(ADDR_OBJ(copy), CONST_ADDR_OBJ(obj), SIZE_OBJ(obj));
    SetTypeDatObj(copy, type);
    return copy;
}

static Obj FuncPACKMAT_NROWS(Obj self, Obj obj)
{
    RequirePacked(SELF_NAME, obj);
    return INTOBJ_INT(NrRows(obj));
}

static Obj FuncPACKMAT_NCOLS(Obj self, Obj obj)
{
    RequirePacked(SELF_NAME, obj);
    return INTOBJ_INT(NrCols(obj));
}

// The argument <index> minus 1, after checking that it is in [1..max]
static UInt GetIndex(Obj index, const char * argname, UInt max)
{
    if (!IS_POS_INTOBJ(index) || (UInt)INT_INTOBJ(index) > max)
        ErrorMayQuit("%s must be an integer in [1..%d]", (Int)argname, max);
    return INT_INTOBJ(index) - 1;
}

/****************************************************************************
**
*F  FuncPACKMAT_SET_ROW( <self>, <obj>, <row>, <list> )
**
**  Set row <row> of <obj> to the entries <list>. That <obj> is mutable is not
**  checked, since only the constructors call this.
*/
static Obj FuncPACKMAT_SET_ROW(Obj self, Obj obj, Obj row, Obj list)
{
    RequirePacked(SELF_NAME, obj);
    RequireArgumentCondition(SELF_NAME, list, IS_LIST(list),
                             "must be a list");
    const UInt nc = NrCols(obj);
    const UInt start = nc * GetIndex(row, "<row>", NrRows(obj));
    if ((UInt)LEN_LIST(list) != nc)
        ErrorMayQuit("row %d must have length %d", INT_INTOBJ(row), nc);

    Obj data = TypeData(obj);
    for (UInt j = 0; j < nc; j++) {
        const UInt4 r = ResidueOfElement(data, ELM_LIST(list, j + 1));
        SetEntry(obj, start + j, r);
    }
    return 0;
}

/****************************************************************************
**
*F  FuncPACKMAT_ROW( <self>, <obj>, <row> ) . . . .  new plain list of entries
*/
static Obj FuncPACKMAT_ROW(Obj self, Obj obj, Obj row)
{
    RequirePacked(SELF_NAME, obj);
    const UInt nc = NrCols(obj);
    const UInt start = nc * GetIndex(row, "<row>", NrRows(obj));

    Obj data = TypeData(obj);
    Obj list = NEW_PLIST(T_PLIST, nc);
    for (UInt j = 0; j < nc; j++)
        PushPlist(list, ElementOfResidue(data, GetEntry(obj, start + j)));
    return list;
}


/****************************************************************************
**
*F * * * * * * * * * * * * * *  single entries * * * * * * * * * * * * * * * *
**
**  The assignments do not check that <mat> or <vec> is mutable, since they
**  are installed as methods only for mutable objects.
*/

// The number of entry [row,col] of the matrix <mat>, for 'GetEntry'
static UInt EntryNumber(Obj mat, Obj row, Obj col)
{
    const UInt i = GetIndex(row, "<row>", NrRows(mat));
    const UInt j = GetIndex(col, "<col>", NrCols(mat));
    return i * NrCols(mat) + j;
}

static Obj FuncPACKMAT_ELM_MAT(Obj self, Obj mat, Obj row, Obj col)
{
    RequirePackedMat(SELF_NAME, mat);
    const UInt i = EntryNumber(mat, row, col);
    return ElementOfResidue(TypeData(mat), GetEntry(mat, i));
}

static Obj FuncPACKMAT_ASS_MAT(Obj self, Obj mat, Obj row, Obj col, Obj x)
{
    RequirePackedMat(SELF_NAME, mat);
    const UInt  i = EntryNumber(mat, row, col);
    const UInt4 r = ResidueOfElement(TypeData(mat), x);
    SetEntry(mat, i, r);
    return 0;
}

static Obj FuncPACKMAT_ELM_VEC(Obj self, Obj vec, Obj pos)
{
    RequirePackedVec(SELF_NAME, vec);
    const UInt i = GetIndex(pos, "<pos>", NrCols(vec));
    return ElementOfResidue(TypeData(vec), GetEntry(vec, i));
}

static Obj FuncPACKMAT_ASS_VEC(Obj self, Obj vec, Obj pos, Obj x)
{
    RequirePackedVec(SELF_NAME, vec);
    const UInt  i = GetIndex(pos, "<pos>", NrCols(vec));
    const UInt4 r = ResidueOfElement(TypeData(vec), x);
    SetEntry(vec, i, r);
    return 0;
}


/****************************************************************************
**
*F * * * * * * * * * * * * * * * comparison  * * * * * * * * * * * * * * * * *
*/

/****************************************************************************
**
*F  FuncPACKMAT_EQ( <self>, <a>, <b> )  . . . .  two matrices or two vectors
*/
static Obj FuncPACKMAT_EQ(Obj self, Obj a, Obj b)
{
    RequirePacked(SELF_NAME, a);
    RequirePacked(SELF_NAME, b);
    if (BaseDomain(a) != BaseDomain(b) || NrRows(a) != NrRows(b) ||
        NrCols(a) != NrCols(b))
        return False;
    const UInt bytes = NrRows(a) * NrCols(a) * EntrySize(a);
    return memcmp(ConstEntries(a), ConstEntries(b), bytes) == 0 ? True
                                                                : False;
}

/****************************************************************************
**
*F  FuncPACKMAT_LT( <self>, <a>, <b> )  . . . .  two matrices or two vectors
**
**  Vectors are ordered like the lists of their entries, matrices like the
**  lists of their rows.
*/
static Obj FuncPACKMAT_LT(Obj self, Obj a, Obj b)
{
    RequirePacked(SELF_NAME, a);
    RequirePacked(SELF_NAME, b);
    if (BaseDomain(a) != BaseDomain(b))
        ErrorMayQuit("<a> and <b> must have the same base domain", 0, 0);

    Obj        data = TypeData(a);
    const UInt nra = NrRows(a), nca = NrCols(a);
    const UInt nrb = NrRows(b), ncb = NrCols(b);

    // the first difference in the common part of a common row decides; if
    // there is none, the shorter row is smaller
    for (UInt i = 0; i < nra && i < nrb; i++) {
        for (UInt j = 0; j < nca && j < ncb; j++) {
            const UInt4 r = GetEntry(a, i * nca + j);
            const UInt4 s = GetEntry(b, i * ncb + j);
            if (r != s) {
                Obj x = ElementOfResidue(data, r);
                Obj y = ElementOfResidue(data, s);
                return LT(x, y) ? True : False;
            }
        }
        if (nca != ncb)
            return nca < ncb ? True : False;
    }

    // all common rows are equal
    if (nra != nrb)
        return nra < nrb ? True : False;
    return nca < ncb ? True : False;
}


/****************************************************************************
**
*F * * * * * * * * * *  loops over the entries of objects  * * * * * * * * * *
**
**  The functions in this section call the loops in packmat_kernels.h. Each is
**  a template over the type T of the entries, and is called through the macro
**  'CALL_FOR_ENTRY_TYPE', which chooses T. All objects passed to them must
**  have the same base domain. The arguments i and j are numbers of entries,
**  counted as for 'GetEntry'. No memory is allocated, so pointers to the
**  entries stay valid.
*/

// Call func<T>( obj, ... ), where T is the type of the entries of obj
#define CALL_FOR_ENTRY_TYPE(func, obj, ...)                                  \
    (EntrySize(obj) == 1   ? func<UInt1>(obj, __VA_ARGS__)                   \
     : EntrySize(obj) == 2 ? func<UInt2>(obj, __VA_ARGS__)                   \
                           : func<UInt4>(obj, __VA_ARGS__))

// Store the entrywise sum of a and b in r. All have the same dimensions.
template <typename T>
static void Add(Obj r, Obj a, Obj b)
{
    AddRuns((T *)Entries(r), (const T *)ConstEntries(a),
            (const T *)ConstEntries(b), NrRows(r) * NrCols(r), Modulus(r));
}

// Store the entrywise difference of a and b in r. All have the same
// dimensions.
template <typename T>
static void Subtract(Obj r, Obj a, Obj b)
{
    SubtractRuns((T *)Entries(r), (const T *)ConstEntries(a),
                 (const T *)ConstEntries(b), NrRows(r) * NrCols(r),
                 Modulus(r));
}

// Store c times the entries i, ..., i+len-1 of a at the same place in r,
// which may be a itself
template <typename T>
static void Multiply(Obj r, Obj a, UInt i, UInt len, UInt4 c)
{
    MultiplyRun((T *)Entries(r) + i, (const T *)ConstEntries(a) + i, c, len,
                Modulus(r));
}

// Add c times the entries j, ..., j+len-1 of a to the entries i, ..., i+len-1
// of r
template <typename T>
static void AddMultiple(Obj r, UInt i, Obj a, UInt j, UInt len, UInt4 c)
{
    AddMultipleOfRun((T *)Entries(r) + i, (const T *)ConstEntries(a) + j, c,
                     len, Modulus(r));
}

// The column of the first non-zero entry after column <start>, in the row of
// a that begins with entry i. Columns are counted from 1. If there is no such
// entry, the result is start+1 or the number of columns plus 1, whichever is
// larger.
template <typename T>
static UInt ColumnOfNonZero(Obj a, UInt i, UInt start)
{
    return FirstNonZero((const T *)ConstEntries(a) + i, start, NrCols(a)) + 1;
}


/****************************************************************************
**
*F * * * * * * * * * *  sums, differences and multiples  * * * * * * * * * * *
**
**  The functions that change <dst> or <obj> do not check that it is mutable,
**  since they are installed as methods only for mutable objects.
*/

static void RequireSameShape(const char * funcname, Obj a, Obj b)
{
    RequirePacked(funcname, a);
    RequirePacked(funcname, b);
    if (BaseDomain(a) != BaseDomain(b))
        ErrorMayQuit("the operands must have the same base domain", 0, 0);
    if (NrRows(a) != NrRows(b) || NrCols(a) != NrCols(b))
        ErrorMayQuit("the operands must have the same dimensions", 0, 0);
}

// A new object of the given type, with the dimensions of obj and all entries
// zero
static Obj NewLike(Obj obj, Obj type)
{
    Obj            res = NewBag(T_DATOBJ, SIZE_OBJ(obj));
    PackedHeader * header = (PackedHeader *)ADDR_OBJ(res);
    header->nrows = NrRows(obj);
    header->ncols = NrCols(obj);
    SetTypeDatObj(res, type);
    return res;
}

/****************************************************************************
**
*F  FuncPACKMAT_SUM( <self>, <a>, <b>, <type> ) . . . . . . . . . . . a + b
*F  FuncPACKMAT_DIFF( <self>, <a>, <b>, <type> )  . . . . . . . . . . a - b
*F  FuncPACKMAT_PROD_SCALAR( <self>, <a>, <s>, <type> ) . . . . . . . s * a
**
**  The result is immutable if <a> and <b> are. Otherwise it has the type
**  <type>, which must be one of the types made by 'PackedTypes' for the base
**  domain of <a>; this is not checked.
*/
static Obj FuncPACKMAT_SUM(Obj self, Obj a, Obj b, Obj type)
{
    RequireSameShape(SELF_NAME, a, b);
    Obj sum = NewLike(a, type);
    CALL_FOR_ENTRY_TYPE(Add, sum, a, b);
    if (!IS_MUTABLE_OBJ(a) && !IS_MUTABLE_OBJ(b))
        MakeImmutable(sum);
    return sum;
}

static Obj FuncPACKMAT_DIFF(Obj self, Obj a, Obj b, Obj type)
{
    RequireSameShape(SELF_NAME, a, b);
    Obj diff = NewLike(a, type);
    CALL_FOR_ENTRY_TYPE(Subtract, diff, a, b);
    if (!IS_MUTABLE_OBJ(a) && !IS_MUTABLE_OBJ(b))
        MakeImmutable(diff);
    return diff;
}

static Obj FuncPACKMAT_PROD_SCALAR(Obj self, Obj a, Obj s, Obj type)
{
    RequirePacked(SELF_NAME, a);
    const UInt4 c = ResidueOfScalar(TypeData(a), s);
    Obj         prod = NewLike(a, type);
    CALL_FOR_ENTRY_TYPE(Multiply, prod, a, 0, NrRows(a) * NrCols(a), c);
    if (!IS_MUTABLE_OBJ(a))
        MakeImmutable(prod);
    return prod;
}

// Convert the range [ <from> .. <to> ] of positions in a vector of length max
// to the number of its first entry, counted from 0, and its length. An empty
// range need not lie in [ 1 .. max ].
static void GetRange(Obj from, Obj to, UInt max, UInt * start, UInt * len)
{
    if (LT(to, from)) {
        *start = 0;
        *len = 0;
        return;
    }
    *start = GetIndex(from, "<from>", max);
    *len = GetIndex(to, "<to>", max) + 1 - *start;
}

// dst := dst + s * src
static Obj FuncPACKMAT_ADD_MULTIPLE(Obj self, Obj dst, Obj src, Obj s)
{
    RequireSameShape(SELF_NAME, dst, src);
    const UInt4 c = ResidueOfScalar(TypeData(dst), s);
    CALL_FOR_ENTRY_TYPE(AddMultiple, dst, 0, src, 0,
                        NrRows(dst) * NrCols(dst), c);
    return 0;
}

// The same as FuncPACKMAT_ADD_MULTIPLE, but only for the entries <from> to
// <to> of two vectors
static Obj FuncPACKMAT_ADD_MULTIPLE_RANGE(
    Obj self, Obj dst, Obj src, Obj s, Obj from, Obj to)
{
    RequirePackedVec(SELF_NAME, dst);
    RequireSameShape(SELF_NAME, dst, src);
    UInt start, len;
    GetRange(from, to, NrCols(dst), &start, &len);
    const UInt4 c = ResidueOfScalar(TypeData(dst), s);
    CALL_FOR_ENTRY_TYPE(AddMultiple, dst, start, src, start, len, c);
    return 0;
}

// obj := s * obj
static Obj FuncPACKMAT_MULT_SCALAR(Obj self, Obj obj, Obj s)
{
    RequirePacked(SELF_NAME, obj);
    const UInt4 c = ResidueOfScalar(TypeData(obj), s);
    CALL_FOR_ENTRY_TYPE(Multiply, obj, obj, 0, NrRows(obj) * NrCols(obj), c);
    return 0;
}

// The same as FuncPACKMAT_MULT_SCALAR, but only for the entries <from> to
// <to> of a vector
static Obj
FuncPACKMAT_MULT_SCALAR_RANGE(Obj self, Obj vec, Obj s, Obj from, Obj to)
{
    RequirePackedVec(SELF_NAME, vec);
    UInt start, len;
    GetRange(from, to, NrCols(vec), &start, &len);
    const UInt4 c = ResidueOfScalar(TypeData(vec), s);
    CALL_FOR_ENTRY_TYPE(Multiply, vec, vec, start, len, c);
    return 0;
}


/****************************************************************************
**
*F * * * * * * * * * * * *  rows of a mutable matrix * * * * * * * * * * * * *
**
**  That <mat> is mutable is not checked, since these functions are installed
**  as methods only for mutable matrices.
*/

static Obj FuncPACKMAT_SWAP_ROWS(Obj self, Obj mat, Obj row1, Obj row2)
{
    RequirePackedMat(SELF_NAME, mat);
    const UInt i = GetIndex(row1, "<row1>", NrRows(mat));
    const UInt j = GetIndex(row2, "<row2>", NrRows(mat));
    const UInt bytes = NrCols(mat) * EntrySize(mat);
    UInt1 *    entries = (UInt1 *)Entries(mat);
    SwapBytes(entries + i * bytes, entries + j * bytes, bytes);
    return 0;
}

// Multiply row <row> by <s>
static Obj FuncPACKMAT_MULT_ROW(Obj self, Obj mat, Obj row, Obj s)
{
    RequirePackedMat(SELF_NAME, mat);
    const UInt  nc = NrCols(mat);
    const UInt  i = GetIndex(row, "<row>", NrRows(mat));
    const UInt4 c = ResidueOfScalar(TypeData(mat), s);
    CALL_FOR_ENTRY_TYPE(Multiply, mat, mat, i * nc, nc, c);
    return 0;
}

// Add <s> times row <row2> to row <row1>
static Obj FuncPACKMAT_ADD_ROWS(Obj self, Obj mat, Obj row1, Obj row2, Obj s)
{
    RequirePackedMat(SELF_NAME, mat);
    const UInt  nc = NrCols(mat);
    const UInt  i = GetIndex(row1, "<row1>", NrRows(mat));
    const UInt  j = GetIndex(row2, "<row2>", NrRows(mat));
    const UInt4 c = ResidueOfScalar(TypeData(mat), s);
    CALL_FOR_ENTRY_TYPE(AddMultiple, mat, i * nc, mat, j * nc, nc, c);
    return 0;
}


/****************************************************************************
**
*F * * * * * * * * * * * positions of non-zero entries * * * * * * * * * * * *
*/

/****************************************************************************
**
*F  FuncPACKMAT_POS_NONZERO( <self>, <vec>, <from> )
**
**  The position of the first non-zero entry of <vec> after position <from>.
**  If there is none, the result is the length of <vec> plus 1, or <from> plus
**  1 if that is larger, as 'PositionNonZero' returns for lists.
*/
static Obj FuncPACKMAT_POS_NONZERO(Obj self, Obj vec, Obj from)
{
    RequirePackedVec(SELF_NAME, vec);
    RequireNonnegativeSmallInt(SELF_NAME, from);
    return ObjInt_UInt(
        CALL_FOR_ENTRY_TYPE(ColumnOfNonZero, vec, 0, INT_INTOBJ(from)));
}

/****************************************************************************
**
*F  FuncPACKMAT_POS_NONZERO_IN_ROW( <self>, <mat>, <row>, <from> )
**
**  The column of the first non-zero entry in row <row> of <mat> after column
**  <from>, or the number of columns plus 1 if there is none, also for larger
**  <from> (unlike 'FuncPACKMAT_POS_NONZERO'). A negative <from> means 0, as
**  in the default method for 'PositionNonZeroInRow'.
*/
static Obj
FuncPACKMAT_POS_NONZERO_IN_ROW(Obj self, Obj mat, Obj row, Obj from)
{
    RequirePackedMat(SELF_NAME, mat);
    RequireInt(SELF_NAME, from);
    const UInt nc = NrCols(mat);
    const UInt i = GetIndex(row, "<row>", NrRows(mat));

    UInt start;
    if (LT(from, INTOBJ_INT(0)))
        start = 0;
    else if (LT(from, INTOBJ_INT(nc)))
        start = INT_INTOBJ(from);
    else
        start = nc;
    return INTOBJ_INT(
        CALL_FOR_ENTRY_TYPE(ColumnOfNonZero, mat, i * nc, start));
}

// The position of the last non-zero entry of <vec>, or 0 if there is none
static Obj FuncPACKMAT_POS_LAST_NONZERO(Obj self, Obj vec)
{
    RequirePackedVec(SELF_NAME, vec);
    UInt i = NrCols(vec);
    while (i > 0 && GetEntry(vec, i - 1) == 0)
        i--;
    return INTOBJ_INT(i);
}


/****************************************************************************
**
*F * * * * * * * * * * * * * initialize module * * * * * * * * * * * * * * * *
*/

/****************************************************************************
**
*V  GVarFuncs . . . . . . . . . . . . . . . . . . list of functions to export
*/
static StructGVarFunc GVarFuncs[] = {
    GVAR_FUNC_3ARGS(PACKMAT_NEW, type, nrows, ncols),
    GVAR_FUNC_2ARGS(PACKMAT_COPY, obj, type),
    GVAR_FUNC_1ARGS(PACKMAT_NROWS, obj),
    GVAR_FUNC_1ARGS(PACKMAT_NCOLS, obj),
    GVAR_FUNC_3ARGS(PACKMAT_SET_ROW, obj, row, list),
    GVAR_FUNC_2ARGS(PACKMAT_ROW, obj, row),
    GVAR_FUNC_3ARGS(PACKMAT_ELM_MAT, mat, row, col),
    GVAR_FUNC_4ARGS(PACKMAT_ASS_MAT, mat, row, col, x),
    GVAR_FUNC_2ARGS(PACKMAT_ELM_VEC, vec, pos),
    GVAR_FUNC_3ARGS(PACKMAT_ASS_VEC, vec, pos, x),
    GVAR_FUNC_2ARGS(PACKMAT_EQ, a, b),
    GVAR_FUNC_2ARGS(PACKMAT_LT, a, b),
    GVAR_FUNC_3ARGS(PACKMAT_SUM, a, b, type),
    GVAR_FUNC_3ARGS(PACKMAT_DIFF, a, b, type),
    GVAR_FUNC_3ARGS(PACKMAT_PROD_SCALAR, a, s, type),
    GVAR_FUNC_3ARGS(PACKMAT_ADD_MULTIPLE, dst, src, s),
    GVAR_FUNC_5ARGS(PACKMAT_ADD_MULTIPLE_RANGE, dst, src, s, from, to),
    GVAR_FUNC_2ARGS(PACKMAT_MULT_SCALAR, obj, s),
    GVAR_FUNC_4ARGS(PACKMAT_MULT_SCALAR_RANGE, vec, s, from, to),
    GVAR_FUNC_3ARGS(PACKMAT_SWAP_ROWS, mat, row1, row2),
    GVAR_FUNC_3ARGS(PACKMAT_MULT_ROW, mat, row, s),
    GVAR_FUNC_4ARGS(PACKMAT_ADD_ROWS, mat, row1, row2, s),
    GVAR_FUNC_2ARGS(PACKMAT_POS_NONZERO, vec, from),
    GVAR_FUNC_3ARGS(PACKMAT_POS_NONZERO_IN_ROW, mat, row, from),
    GVAR_FUNC_1ARGS(PACKMAT_POS_LAST_NONZERO, vec),
    { 0, 0, 0, 0, 0 }
};

/****************************************************************************
**
*F  InitKernel( <module> )  . . . . . . . . initialise kernel data structures
*/
static Int InitKernel(StructInitInfo * module)
{
    InitHdlrFuncsFromTable(GVarFuncs);

    InitFopyGVar("IsPackedMatrixRep", &IsPackedMatrixRepFilt);
    InitFopyGVar("IsPackedVectorRep", &IsPackedVectorRepFilt);
    InitFopyGVar("PACKMAT_ResidueInBaseDomain", &ResidueInBaseDomainFunc);

    return 0;
}

/****************************************************************************
**
*F  InitLibrary( <module> ) . . . . . . .  initialise library data structures
*/
static Int InitLibrary(StructInitInfo * module)
{
    InitGVarFuncsFromTable(GVarFuncs);

    return 0;
}

/****************************************************************************
**
*F  InitInfoPackmat() . . . . . . . . . . . . . . . . table of init functions
*/
static StructInitInfo module = {
 /* type        = */ MODULE_BUILTIN,
 /* name        = */ "packmat",
 /* revision_c  = */ 0,
 /* revision_h  = */ 0,
 /* version     = */ 0,
 /* crc         = */ 0,
 /* initKernel  = */ InitKernel,
 /* initLibrary = */ InitLibrary,
 /* checkInit   = */ 0,
 /* preSave     = */ 0,
 /* postSave    = */ 0,
 /* postRestore = */ 0,
#ifdef HPCGAP
 /* moduleStateSize      = */ 0,
 /* moduleStateOffsetPtr = */ 0,
#endif
 /* initModuleState      = */ 0,
 /* destroyModuleState   = */ 0,
};

StructInitInfo * InitInfoPackmat(void)
{
    return &module;
}
