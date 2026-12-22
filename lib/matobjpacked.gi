#############################################################################
##
##  This file is part of GAP, a system for computational discrete algebra.
##
##  SPDX-License-Identifier: GPL-2.0-or-later
##
##  Copyright of GAP belongs to its developers, whose names are too numerous
##  to list here. Please refer to the COPYRIGHT file for details.
##

#############################################################################
#
# Matrix and vector objects over GF(p) and Integers mod n which store all
# entries in one object. Functions with names in capitals after the prefix,
# such as PACKMAT_SUM, are in src/packmat.cc.
#

#############################################################################
##
#M  PackedTypes( <R> )
##
InstallMethod( PackedTypes, [ IsSemiring ],
  function( R )
    local n, size, data, filt;

    if IsFFECollection( R ) and IsField( R ) then
      n := Size( R );
      if n <> Characteristic( R ) then
        ErrorNoReturn( "packed matrices over GF(q) are not yet supported ",
                     "if q is not a prime" );
      fi;
    elif IsZmodnZObjNonprimeCollection( R ) and IsRingWithOne( R ) then
      # a subring with one is the whole ring
      n := Characteristic( R );
    else
      ErrorNoReturn( "the base domain of a packed matrix must be GF(p) ",
                     "or Integers mod n" );
    fi;

    # the number of bytes per entry
    size := First( [ 1, 2, 4 ], bytes -> n <= 256^bytes );
    if size = fail then
      ErrorNoReturn( "the base domain of a packed matrix must have ",
                     "at most 2^32 elements" );
    fi;

    # The kernel finds all it needs to know about R in this list, which is
    # stored in the types. Its entries are explained at 'enum DataPos' in
    # src/packmat.cc.
    if IsInternalRep( One( R ) ) then
      data := [ R, size, Z(n), fail, n ];
    else
      data := [ R, size, fail,
                ElementsFamily( FamilyObj( R ) )!.typeOfZmodnZObj, n ];
    fi;

    filt := IsMutable and CanEasilyCompareElements;
    return rec(
      matrix := NewType( CollectionsFamily( FamilyObj( R ) ),
                         IsPackedMatrixRep and filt, data ),
      vector := NewType( FamilyObj( R ), IsPackedVectorRep and filt, data ) );
  end );

# Return the residue of the element x of R. The kernel calls this if it cannot
# convert x itself, for example if x is written over a larger field.
BindGlobal( "PACKMAT_ResidueInBaseDomain", function( R, x )
    if not x in R then
      ErrorNoReturn( "the element ", x, " must lie in the base domain ", R );
    fi;
    return Int( x );
  end );


#############################################################################
##
##  Constructors
##
##  The constructors convert each entry to its residue. This fails for entries
##  outside the base domain, also if the global option 'check' is 'false'.
##
InstallTagBasedMethod( NewVector, IsPackedVectorRep,
  function( filter, R, list )
    local v;
    v := PACKMAT_NEW( PackedTypes( R ).vector, 1, Length( list ) );
    PACKMAT_SET_ROW( v, 1, list );
    return v;
  end );

InstallTagBasedMethod( NewZeroVector, IsPackedVectorRep,
  { filter, R, len } -> PACKMAT_NEW( PackedTypes( R ).vector, 1, len ) );

InstallTagBasedMethod( NewMatrix, IsPackedMatrixRep,
  function( filter, R, ncols, list )
    local M, i, row;

    # 'list' may be a flat list of entries, which are never lists themselves.
    if Length( list ) > 0 and
       not ( IsList( list[1] ) or IsVectorObj( list[1] ) ) then
      if Length( list ) mod ncols <> 0 then
        ErrorNoReturn( "the length of <list> must be a multiple of <ncols>" );
      fi;
      list := List( [ 0, ncols .. Length( list ) - ncols ],
                    i -> list{ [ i + 1 .. i + ncols ] } );
    fi;

    M := PACKMAT_NEW( PackedTypes( R ).matrix, Length( list ), ncols );
    for i in [ 1 .. Length( list ) ] do
      row := list[i];
      if not IsList( row ) then
        row := Unpack( row );
      fi;
      PACKMAT_SET_ROW( M, i, row );
    od;
    return M;
  end );

InstallTagBasedMethod( NewZeroMatrix, IsPackedMatrixRep,
  { filter, R, nrows, ncols } ->
    PACKMAT_NEW( PackedTypes( R ).matrix, nrows, ncols ) );


#############################################################################
##
##  Attributes and entries
##
InstallMethod( ConstructingFilter, [ "IsPackedMatrixRep" ],
  M -> IsPackedMatrixRep );
InstallMethod( ConstructingFilter, [ "IsPackedVectorRep" ],
  v -> IsPackedVectorRep );
InstallMethod( CompatibleVectorFilter, [ "IsPackedMatrixRep" ],
  M -> IsPackedVectorRep );

InstallMethod( BaseDomain, [ "IsPackedMatrixRep" ],
  M -> DataType( TypeObj( M ) )[1] );
InstallMethod( BaseDomain, [ "IsPackedVectorRep" ],
  v -> DataType( TypeObj( v ) )[1] );

InstallMethod( NumberRows, [ "IsPackedMatrixRep" ], PACKMAT_NROWS );
InstallMethod( NumberColumns, [ "IsPackedMatrixRep" ], PACKMAT_NCOLS );

# a vector is stored as a matrix with one row
InstallMethod( Length, [ "IsPackedVectorRep" ], PACKMAT_NCOLS );

InstallMethod( MatElm, [ "IsPackedMatrixRep", "IsPosInt", "IsPosInt" ],
  PACKMAT_ELM_MAT );
InstallMethod( SetMatElm,
  [ "IsPackedMatrixRep and IsMutable", "IsPosInt", "IsPosInt", "IsObject" ],
  PACKMAT_ASS_MAT );

InstallMethod( \[\], [ "IsPackedVectorRep", "IsPosInt" ], PACKMAT_ELM_VEC );
InstallMethod( \[\]\:\=,
  [ "IsPackedVectorRep and IsMutable", "IsPosInt", "IsObject" ],
  PACKMAT_ASS_VEC );

InstallMethod( \[\], [ "IsPackedMatrixRep", "IsPosInt" ],
  function( M, pos )
    ErrorNoReturn( "row access unsupported; use M[i,j] or RowsOfMatrix(M)" );
  end );

InstallMethod( Unpack, [ "IsPackedMatrixRep" ],
  M -> List( [ 1 .. NrRows( M ) ], i -> PACKMAT_ROW( M, i ) ) );
InstallMethod( Unpack, [ "IsPackedVectorRep" ], v -> PACKMAT_ROW( v, 1 ) );


#############################################################################
##
##  Copies and comparisons
##
##  A copy does not get the type of the original, which may be immutable or
##  know properties that are lost when the copy is changed.
##
InstallMethod( ShallowCopy, [ "IsPackedMatrixRep" ],
  M -> PACKMAT_COPY( M, PackedTypes( BaseDomain( M ) ).matrix ) );
InstallMethod( ShallowCopy, [ "IsPackedVectorRep" ],
  v -> PACKMAT_COPY( v, PackedTypes( BaseDomain( v ) ).vector ) );
InstallMethod( MutableCopyMatrix, [ "IsPackedMatrixRep" ], ShallowCopy );

InstallMethod( \=, [ "IsPackedMatrixRep", "IsPackedMatrixRep" ], PACKMAT_EQ );
InstallMethod( \=, [ "IsPackedVectorRep", "IsPackedVectorRep" ], PACKMAT_EQ );
InstallMethod( \<, [ "IsPackedMatrixRep", "IsPackedMatrixRep" ], PACKMAT_LT );
InstallMethod( \<, [ "IsPackedVectorRep", "IsPackedVectorRep" ], PACKMAT_LT );


#############################################################################
##
##  Sums, differences and scalar multiples
##
##  The kernel functions check that the operands have the same base domain and
##  the same dimensions. The type of the result is an argument, since the types
##  of the operands may contain properties such as 'IsDiagonalMatrix'. If no
##  operand is mutable, the result becomes immutable.
##
InstallMethod( \+, [ "IsPackedMatrixRep", "IsPackedMatrixRep" ],
  { M, N } -> PACKMAT_SUM( M, N, PackedTypes( BaseDomain( M ) ).matrix ) );
InstallMethod( \+, [ "IsPackedVectorRep", "IsPackedVectorRep" ],
  { v, w } -> PACKMAT_SUM( v, w, PackedTypes( BaseDomain( v ) ).vector ) );
InstallMethod( \-, [ "IsPackedMatrixRep", "IsPackedMatrixRep" ],
  { M, N } -> PACKMAT_DIFF( M, N, PackedTypes( BaseDomain( M ) ).matrix ) );
InstallMethod( \-, [ "IsPackedVectorRep", "IsPackedVectorRep" ],
  { v, w } -> PACKMAT_DIFF( v, w, PackedTypes( BaseDomain( v ) ).vector ) );

# The default methods for '-M' and '-v' call this operation.
Perform( [ IsPackedMatrixRep, IsPackedVectorRep ], function( filt )
    InstallMethod( AdditiveInverseMutable, [ filt ], function( obj )
        obj := ShallowCopy( obj );
        PACKMAT_MULT_SCALAR( obj, -1 );
        return obj;
      end );
  end );

BindGlobal( "PACKMAT_InverseOfScalar", function( s )
    s := Inverse( s );
    if s = fail then
      ErrorNoReturn( "the scalar must be invertible" );
    fi;
    return s;
  end );

# A scalar is a rational number or an element of the base domain. The filter
# 'IsScalar' does not fit here, since matrices are in it, too.
Perform( [ IsRat, IsFFE, IsZmodnZObj ], function( filt )
    InstallMethod( \*, [ IsPackedMatrixRep, filt ],
      { M, s } -> PACKMAT_PROD_SCALAR( M, s,
                      PackedTypes( BaseDomain( M ) ).matrix ) );
    InstallMethod( \*, [ IsPackedVectorRep, filt ],
      { v, s } -> PACKMAT_PROD_SCALAR( v, s,
                      PackedTypes( BaseDomain( v ) ).vector ) );
    InstallMethod( \*, [ filt, IsPackedMatrixRep ], { s, M } -> M * s );
    InstallMethod( \*, [ filt, IsPackedVectorRep ], { s, v } -> v * s );
    InstallMethod( \/, [ IsPackedMatrixRep, filt ],
      { M, s } -> M * PACKMAT_InverseOfScalar( s ) );
    InstallMethod( \/, [ IsPackedVectorRep, filt ],
      { v, s } -> v * PACKMAT_InverseOfScalar( s ) );
  end );


#############################################################################
##
##  Changing a matrix or a vector in place
##
##  The base domains are commutative, so multiplying from the left and from
##  the right is the same.
##
InstallMethod( AddMatrix,
  [ "IsPackedMatrixRep and IsMutable", "IsPackedMatrixRep" ],
  function( M, N ) PACKMAT_ADD_MULTIPLE( M, N, 1 ); end );
InstallMethod( AddMatrix,
  [ "IsPackedMatrixRep and IsMutable", "IsPackedMatrixRep", "IsScalar" ],
  PACKMAT_ADD_MULTIPLE );
InstallMethod( AddVector,
  [ "IsPackedVectorRep and IsMutable", "IsPackedVectorRep" ],
  function( v, w ) PACKMAT_ADD_MULTIPLE( v, w, 1 ); end );
InstallMethod( AddVector,
  [ "IsPackedVectorRep and IsMutable", "IsPackedVectorRep", "IsObject" ],
  PACKMAT_ADD_MULTIPLE );
InstallMethod( AddVector,
  [ "IsPackedVectorRep and IsMutable", "IsObject", "IsPackedVectorRep" ],
  function( v, s, w ) PACKMAT_ADD_MULTIPLE( v, w, s ); end );
InstallMethod( AddVector,
  [ "IsPackedVectorRep and IsMutable", "IsPackedVectorRep", "IsObject",
    "IsPosInt", "IsPosInt" ],
  PACKMAT_ADD_MULTIPLE_RANGE );
InstallMethod( AddVector,
  [ "IsPackedVectorRep and IsMutable", "IsObject", "IsPackedVectorRep",
    "IsPosInt", "IsPosInt" ],
  function( v, s, w, from, to )
    PACKMAT_ADD_MULTIPLE_RANGE( v, w, s, from, to );
  end );

InstallMethod( SwapMatrixRows,
  [ "IsPackedMatrixRep and IsMutable", "IsInt", "IsInt" ],
  PACKMAT_SWAP_ROWS );

InstallMethod( MultMatrixLeft,
  [ "IsPackedMatrixRep and IsMutable", "IsScalar" ], PACKMAT_MULT_SCALAR );
InstallMethod( MultMatrixRight,
  [ "IsPackedMatrixRep and IsMutable", "IsScalar" ], PACKMAT_MULT_SCALAR );
InstallMethod( MultVectorLeft,
  [ "IsPackedVectorRep and IsMutable", "IsObject" ], PACKMAT_MULT_SCALAR );
InstallMethod( MultVectorRight,
  [ "IsPackedVectorRep and IsMutable", "IsObject" ], PACKMAT_MULT_SCALAR );
InstallMethod( MultVectorLeft,
  [ "IsPackedVectorRep and IsMutable", "IsObject", "IsInt", "IsInt" ],
  PACKMAT_MULT_SCALAR_RANGE );
InstallMethod( MultVectorRight,
  [ "IsPackedVectorRep and IsMutable", "IsObject", "IsInt", "IsInt" ],
  PACKMAT_MULT_SCALAR_RANGE );
InstallMethod( MultMatrixRowLeft,
  [ "IsPackedMatrixRep and IsMutable", "IsInt", "IsObject" ],
  PACKMAT_MULT_ROW );
InstallMethod( MultMatrixRowRight,
  [ "IsPackedMatrixRep and IsMutable", "IsInt", "IsObject" ],
  PACKMAT_MULT_ROW );
InstallMethod( AddMatrixRowsLeft,
  [ "IsPackedMatrixRep and IsMutable", "IsInt", "IsInt", "IsObject" ],
  PACKMAT_ADD_ROWS );
InstallMethod( AddMatrixRowsRight,
  [ "IsPackedMatrixRep and IsMutable", "IsInt", "IsInt", "IsObject" ],
  PACKMAT_ADD_ROWS );


#############################################################################
##
##  Positions of non-zero entries
##
# 'PositionNonZeroInRow( M, row )' calls 'PositionNonZeroInRow( M, row, 0 )'.
InstallMethod( PositionNonZeroInRow,
  [ "IsPackedMatrixRep", "IsPosInt", "IsInt" ], PACKMAT_POS_NONZERO_IN_ROW );

InstallMethod( PositionNonZero, [ "IsPackedVectorRep" ],
  v -> PACKMAT_POS_NONZERO( v, 0 ) );
# 'InstallMethod' would reject this, since 'PositionNonZero' with two arguments
# is declared only for lists and not for vector objects.
InstallOtherMethod( PositionNonZero, [ "IsPackedVectorRep", "IsInt" ],
  PACKMAT_POS_NONZERO );
InstallMethod( PositionLastNonZero, [ "IsPackedVectorRep" ],
  PACKMAT_POS_LAST_NONZERO );


#############################################################################
##
##  Products, inverses and similar operations
##
##  There are no kernel functions for these operations on packed objects yet.
##  The methods in this section convert their arguments to 'IsGenericMatrixRep'
##  and 'IsPlistVectorRep', compute there, and convert the result back. This
##  is slow, but makes the operations available with little code. The calls of
##  'PACKMAT_InstallViaGeneric' are to be replaced by fast methods over time.
##
##  The default methods in lib/matobj.gi would not be enough: there are none
##  for M * N and for transposing, and the others do not check sizes and base
##  domains, fail for matrices without rows or for singular matrices, or
##  change the representation.
##
# Convert a matrix to the representation filtM, a vector to filtV.
BindGlobal( "PACKMAT_Convert", function( filtM, filtV, obj )
    local new;
    if IsMatrixObj( obj ) then
      new := Matrix( filtM, BaseDomain( obj ), obj );
    elif IsVectorObj( obj ) then
      new := Vector( filtV, BaseDomain( obj ), obj );
    else
      return obj;  # positions, a base domain, or 'fail' as inverse
    fi;
    if not IsMutable( obj ) then
      MakeImmutable( new );
    fi;
    return new;
  end );

BindGlobal( "PACKMAT_InstallViaGeneric", function( op, filters... )
    InstallMethod( op, filters, function( args... )
      args := List( args,
          x -> PACKMAT_Convert( IsGenericMatrixRep, IsPlistVectorRep, x ) );
      return PACKMAT_Convert( IsPackedMatrixRep, IsPackedVectorRep,
                              CallFuncList( op, args ) );
    end );
  end );

PACKMAT_InstallViaGeneric( \*, IsPackedMatrixRep, IsPackedMatrixRep );
PACKMAT_InstallViaGeneric( \*, IsPackedMatrixRep, IsPackedVectorRep );
PACKMAT_InstallViaGeneric( \*, IsPackedVectorRep, IsPackedMatrixRep );
PACKMAT_InstallViaGeneric( InverseMutable, IsPackedMatrixRep );
PACKMAT_InstallViaGeneric( TransposedMatMutable, IsPackedMatrixRep );
PACKMAT_InstallViaGeneric( ExtractSubMatrix, IsPackedMatrixRep, IsList, IsList );
PACKMAT_InstallViaGeneric( ChangedBaseDomain, IsPackedMatrixRep, IsSemiring );
PACKMAT_InstallViaGeneric( ChangedBaseDomain, IsPackedVectorRep, IsSemiring );


#############################################################################
##
##  Printing
##
BindGlobal( "PACKMAT_Description", function( obj )
    local str;
    str := "";
    if not IsMutable( obj ) then
      str := "immutable ";
    fi;
    if IsVectorObj( obj ) then
      return Concatenation( str, "packed vector over ",
                 String( BaseDomain( obj ) ), " of length ",
                 String( Length( obj ) ) );
    fi;
    return Concatenation( str, String( NrRows( obj ) ), "x",
               String( NrCols( obj ) ), " packed matrix over ",
               String( BaseDomain( obj ) ) );
  end );

InstallMethod( ViewString, [ "IsPackedMatrixRep" ],
  M -> Concatenation( "<", PACKMAT_Description( M ), ">" ) );

InstallMethod( ViewString, [ "IsPackedVectorRep" ],
  v -> Concatenation( "<", PACKMAT_Description( v ), ">" ) );

# 'ViewString' of a list, unlike 'String', contains hints for line breaks.
InstallMethod( DisplayString, [ "IsPackedMatrixRep" ],
  M -> Concatenation( "<", PACKMAT_Description( M ), ":\n[",
           JoinStringsWithSeparator( List( Unpack( M ), ViewString ), "\n " ),
           "\n]>\n" ) );

InstallMethod( DisplayString, [ "IsPackedVectorRep" ],
  v -> Concatenation( "<", PACKMAT_Description( v ), ":\n",
           ViewString( Unpack( v ) ), "\n>\n" ) );
