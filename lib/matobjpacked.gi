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
# entries in one object. The functions PACKMAT_* are in src/packmat.cc.
#

#############################################################################
##
#M  PackedTypes( <R> )
##
InstallMethod( PackedTypes, [ IsSemiring ],
  function( R )
    local n, size, elements, residues, type, list, data, fam, filtM, filtV,
          types, i;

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

    if IsInternalRep( One( R ) ) then
      # the kernel numbers the elements of GF(p) as 0, z^0, z^1, ...
      elements := Concatenation( [ Zero( R ) ],
                                 List( [ 0 .. n-2 ], i -> Z(n)^i ) );
      residues := List( elements, Int );
      elements{ residues + 1 } := ShallowCopy( elements );
      type := fail;
    else
      elements := [];
      residues := [];
      type := ElementsFamily( FamilyObj( R ) )!.typeOfZmodnZObj;
    fi;

    # The kernel knows these positions as 'enum DataPos' and 'enum TypePos' in
    # src/packmat.cc. The types contain 'data', and 'data' contains a list of
    # the types, which is filled afterwards. In HPC-GAP that list must be
    # atomic for this, since 'NewType' makes 'data' read-only there.
    list := MakeWriteOnceAtomic( [] );
    data := [ R, size, elements, residues, type, list ];

    fam := CollectionsFamily( FamilyObj( R ) );
    filtM := IsPackedMatrixRep and CanEasilyCompareElements;
    filtV := IsPackedVectorRep and CanEasilyCompareElements;
    types := [ NewType( fam, filtM and IsMutable, data ),
               NewType( fam, filtM, data ),
               NewType( FamilyObj( R ), filtV and IsMutable, data ),
               NewType( FamilyObj( R ), filtV, data ) ];
    for i in [ 1 .. 4 ] do
      list[i] := types[i];
    od;
    return types;
  end );

# The kernel calls this for elements which it does not recognize.
BindGlobal( "PACKMAT_ResidueInBaseDomain", function( R, x )
    if not x in R then
      ErrorNoReturn( "the entry ", x, " must lie in the base domain ", R );
    fi;
    return Int( x );
  end );


#############################################################################
##
##  Constructors
##
##  The entries are converted, so they are checked also if the global option
##  'check' is set to 'false'.
##
InstallTagBasedMethod( NewVector, IsPackedVectorRep,
  function( filter, R, list )
    local v;
    v := PACKMAT_NEW( PackedTypes( R )[3], 1, Length( list ) );
    PACKMAT_SET_ROW( v, 1, list );
    return v;
  end );

InstallTagBasedMethod( NewZeroVector, IsPackedVectorRep,
  { filter, R, len } -> PACKMAT_NEW( PackedTypes( R )[3], 1, len ) );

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

    M := PACKMAT_NEW( PackedTypes( R )[1], Length( list ), ncols );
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
    PACKMAT_NEW( PackedTypes( R )[1], nrows, ncols ) );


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
##  Whole objects
##
InstallMethod( ShallowCopy, [ "IsPackedMatrixRep" ], PACKMAT_COPY );
InstallMethod( ShallowCopy, [ "IsPackedVectorRep" ], PACKMAT_COPY );
InstallMethod( MutableCopyMatrix, [ "IsPackedMatrixRep" ], PACKMAT_COPY );

InstallMethod( \=, [ "IsPackedMatrixRep", "IsPackedMatrixRep" ], PACKMAT_EQ );
InstallMethod( \=, [ "IsPackedVectorRep", "IsPackedVectorRep" ], PACKMAT_EQ );
InstallMethod( \<, [ "IsPackedMatrixRep", "IsPackedMatrixRep" ], PACKMAT_LT );
InstallMethod( \<, [ "IsPackedVectorRep", "IsPackedVectorRep" ], PACKMAT_LT );


#############################################################################
##
##  Arithmetic and similar operations
##
##  These are computed in 'IsGenericMatrixRep' and 'IsPlistVectorRep'. The
##  default methods in lib/matobj.gi are not enough: there are none for M * N
##  and for transposing, and the others do not check sizes and base domains,
##  fail for matrices without rows or for singular matrices, or change the
##  representation. (The lengths in v + w are not checked here either.)
##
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
    # 'PositionNonZero' with two arguments is declared only for lists.
    InstallOtherMethod( op, filters, function( args... )
      args := List( args,
          x -> PACKMAT_Convert( IsGenericMatrixRep, IsPlistVectorRep, x ) );
      return PACKMAT_Convert( IsPackedMatrixRep, IsPackedVectorRep,
                              CallFuncList( op, args ) );
    end );
  end );

PACKMAT_InstallViaGeneric( \+, IsPackedMatrixRep, IsPackedMatrixRep );
PACKMAT_InstallViaGeneric( \*, IsPackedMatrixRep, IsPackedMatrixRep );
PACKMAT_InstallViaGeneric( \*, IsPackedMatrixRep, IsPackedVectorRep );
PACKMAT_InstallViaGeneric( \*, IsPackedVectorRep, IsPackedMatrixRep );
PACKMAT_InstallViaGeneric( AdditiveInverseMutable, IsPackedMatrixRep );
PACKMAT_InstallViaGeneric( InverseMutable, IsPackedMatrixRep );
PACKMAT_InstallViaGeneric( TransposedMatMutable, IsPackedMatrixRep );
PACKMAT_InstallViaGeneric( ExtractSubMatrix, IsPackedMatrixRep, IsList, IsList );
PACKMAT_InstallViaGeneric( \+, IsPackedVectorRep, IsPackedVectorRep );
PACKMAT_InstallViaGeneric( \-, IsPackedVectorRep, IsPackedVectorRep );
PACKMAT_InstallViaGeneric( PositionNonZero, IsPackedVectorRep );
PACKMAT_InstallViaGeneric( PositionNonZero, IsPackedVectorRep, IsInt );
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
