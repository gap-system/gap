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
      data := [ R, size, Z(n), fail ];
    else
      data := [ R, size, fail,
                ElementsFamily( FamilyObj( R ) )!.typeOfZmodnZObj ];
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
      ErrorNoReturn( "the entry ", x, " must lie in the base domain ", R );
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
##  Arithmetic and similar operations
##
##  There are no kernel functions for arithmetic on packed objects yet. The
##  methods in this section convert their arguments to 'IsGenericMatrixRep'
##  and 'IsPlistVectorRep', compute there, and convert the result back. This
##  is slow, but makes the operations available with little code. The calls of
##  'PACKMAT_InstallViaGeneric' are to be replaced by fast methods over time.
##
##  The default methods in lib/matobj.gi would not be enough: there are none
##  for M * N and for transposing, and the others do not check sizes and base
##  domains, fail for matrices without rows or for singular matrices, or
##  change the representation. (The methods here do not check the lengths in
##  v + w either.)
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
    # 'InstallMethod' would reject 'PositionNonZero' with two arguments, as
    # that is declared only for lists and not for vector objects.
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
