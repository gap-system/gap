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

#include <string.h>


// Positions in the data of a type
enum DataPos {
    // the base domain
    DATA_BASE_DOMAIN = 1,

    // the number of bytes of an entry: 1, 2 or 4
    DATA_ENTRY_SIZE = 2,

    // Two lists translate between residues and the elements of GF(p) for
    // p < 2^16, which are immediate objects of the kernel ("internal FFEs"):
    // the element with residue r is at position r + 1 of the first, the
    // residue of the element x is at position VAL_FFE(x) + 1 of the second.
    // For all other base domains both are empty.
    DATA_ELEMENTS = 3,
    DATA_RESIDUES = 4,

    // For the other base domains: the type of the elements, which are
    // positional objects with the residue as only component
    DATA_ELEMENT_TYPE = 5,

    // a list of the four types with this data, see 'enum TypePos'; in HPC-GAP
    // this is an atomic list, hence not a plain list
    DATA_TYPES = 6,
};

// Positions in the list of types; each is followed by the immutable type
enum TypePos {
    MUTABLE_MATRIX = 1,
    MUTABLE_VECTOR = 3,
};

// The part of a packed matrix before the entries
struct PackedHeader {
    Obj  type;
    UInt nrows;
    UInt ncols;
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
    Obj elements = ELM_PLIST(data, DATA_ELEMENTS);
    if (LEN_PLIST(elements) != 0)
        return ELM_PLIST(elements, residue + 1);

    Obj r = ObjInt_UInt(residue);
    Obj x = NewBag(T_POSOBJ, 2 * sizeof(Obj));
    SET_TYPE_POSOBJ(x, ELM_PLIST(data, DATA_ELEMENT_TYPE));
    ADDR_OBJ(x)[1] = r;
    CHANGED_BAG(x);
#ifdef HPCGAP
    // like all residue classes there, so that threads can share it
    MakeBagReadOnly(x);
#endif
    return x;
}

// The residue of x; an error if x is not in the base domain. May run GAP
// code.
static UInt4 ResidueOfElement(Obj data, Obj x)
{
    if (IS_FFE(x)) {
        // the list is empty or has length p, so this also finds out whether
        // x is written as an element of GF(p) and not of a larger field
        Obj residues = ELM_PLIST(data, DATA_RESIDUES);
        if (SIZE_FF(FLD_FFE(x)) == (UInt)LEN_PLIST(residues))
            return INT_INTOBJ(ELM_PLIST(residues, VAL_FFE(x) + 1));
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

    // dividing avoids an overflow in the product
    const UInt max = (MAX_PACKED_SIZE - sizeof(PackedHeader)) / size;
    if (nc != 0 && nr > max / nc)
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
*F  FuncPACKMAT_COPY( <self>, <obj> ) . . . . . . . . . . . . .  mutable copy
*/
static Obj FuncPACKMAT_COPY(Obj self, Obj obj)
{
    RequirePacked(SELF_NAME, obj);

    // not the type of <obj>, which may be immutable or know properties
    Obj types = ELM_PLIST(TypeData(obj), DATA_TYPES);
    Obj type =
        ELM_LIST(types, IsPackedMat(obj) ? MUTABLE_MATRIX : MUTABLE_VECTOR);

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
*F * * * * * * * * * * * * * initialize module * * * * * * * * * * * * * * * *
*/

/****************************************************************************
**
*V  GVarFuncs . . . . . . . . . . . . . . . . . . list of functions to export
*/
static StructGVarFunc GVarFuncs[] = {
    GVAR_FUNC_3ARGS(PACKMAT_NEW, type, nrows, ncols),
    GVAR_FUNC_1ARGS(PACKMAT_COPY, obj),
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
