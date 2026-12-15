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
# Packed matrix and vector objects. The kernel functions PACKMAT_* in
# src/packmat.c do the work and check their arguments; most are installed
# as methods directly. They find the base domain and the field context in
# the data of the object's type; PackedRepContext holds the types.
#

# n for GF(n), n prime or a prime power up to 2^16 (whose elements are
# internal FFEs), or for Integers mod n; else fail. A ring with one inside
# Integers mod n contains every multiple of 1, so it is the whole ring; its
# Size may be expensive.
BindGlobal( "PACKMAT_Modulus", function( R )
    local n;
    if IsFFECollection( R ) and IsField( R ) then
      n := Size( R );
      if n = Characteristic( R ) or n <= 2^16 then
        return n;
      fi;
    elif IsZmodnZObjNonprimeCollection( R ) and IsRingWithOne( R ) then
      return Characteristic( R );
    fi;
    return fail;
  end );

# The kernel's fallback for entries other than internal FFEs and ZmodnZObj
# of the base domain's type: the residue, or over GF(q), q not prime, an
# internal FFE of GF(q) itself, which the kernel converts
BindGlobal( "PACKMAT_EntryResidue", function( R, x )
    local q;
    if not x in R then
      return fail;
    fi;
    q := Size( R );
    if q = Characteristic( R ) then
      return Int( x );
    elif IsZero( x ) then
      return 0;
    fi;
    return Z( q )^LogFFE( x, Z( q ) );
  end );

InstallMethod( PackedRepContext,
  [ IsSemiring ],
  function( R )
    local n, data, entry, tdata, efam, mfilter, vfilter, mfam, vfam, types;

    # otherwise every call would make a new context
    if not IsAttributeStoringRep( R ) then
      Error( "<R> must store its attributes" );
    fi;

    # FFEs: Z(n), whose field is the base field (One( R ) lies in GF(p));
    # else the type of new entries
    n := PACKMAT_Modulus( R );
    if n <> fail then
      if IsFFE( One( R ) ) and IsInternalRep( One( R ) ) then
        entry := Z( n );
        data := PACKMAT_FIELD_BAG( n, entry );
      else
        entry := FamilyObj( One( R ) )!.typeOfZmodnZObj;
        data := PACKMAT_FIELD_BAG( n, One( R ) );
      fi;
    fi;
    if n = fail or data = fail then
      Error( "packed matrices need GF(p), Integers mod n with n < 2^64 ",
             "or GF(q) with q <= 2^16 as base domain, not ", R );
    fi;

    # shared by the four types, see src/packmat.c
    tdata := MakeImmutable( [ R, data, One( R ), Zero( R ), entry ] );

    mfilter := IsPackedMatrixRep;
    vfilter := IsPackedVectorRep;
    efam := ElementsFamily( FamilyObj( R ) );
    if CanEasilyCompareElementsFamily( efam ) then
      mfilter := mfilter and CanEasilyCompareElements;
      vfilter := vfilter and CanEasilyCompareElements;
    fi;
    mfam := CollectionsFamily( FamilyObj( R ) );
    vfam := FamilyObj( R );
    types := rec(
      matrix := NewType( mfam, mfilter and IsMutable, tdata ),
      immutableMatrix := NewType( mfam, mfilter, tdata ),
      vector := NewType( vfam, vfilter and IsMutable, tdata ),
      immutableVector := NewType( vfam, vfilter, tdata ) );

    # the kernel finds the types of results through the field bag
    PACKMAT_SET_SIBLINGS( NewType( FamilyType( TYPE_KERNEL_OBJECT ),
      IsKernelDataObjectRep,
      MakeImmutable( [ types.matrix, types.immutableMatrix,
                       types.vector, types.immutableVector ] ) ) );
    return types;
  end );


#############################################################################
##
##  Constructors
##
##  Entries are always checked, since they must be converted; so the
##  'check' option changes nothing.
##
InstallTagBasedMethod( NewMatrix,
  IsPackedMatrixRep,
  function( filter, R, ncols, list )
    local nd;

    # a flat list of entries, as for IsGenericMatrixRep
    if Length( list ) > 0 and not IsVectorObj( list[1] ) then
      nd := NestingDepthA( list );
      if nd < 2 or nd mod 2 = 1 then
        if Length( list ) mod ncols <> 0 then
          Error( "NewMatrix: Length of <list> is not a multiple of <ncols>" );
        fi;
        list := List( [ 0, ncols .. Length( list ) - ncols ],
                      i -> list{ [ i + 1 .. i + ncols ] } );
      fi;
    fi;
    return PACKMAT_MATRIX( PackedRepContext( R ).matrix, ncols, list );
  end );

InstallTagBasedMethod( NewZeroMatrix,
  IsPackedMatrixRep,
  { filter, R, nrows, ncols } ->
    PACKMAT_ZERO_MATRIX( PackedRepContext( R ).matrix, nrows, ncols ) );

InstallTagBasedMethod( NewIdentityMatrix,
  IsPackedMatrixRep,
  { filter, R, n } ->
    PACKMAT_IDENTITY_MATRIX( PackedRepContext( R ).matrix, n ) );

InstallTagBasedMethod( NewVector,
  IsPackedVectorRep,
  { filter, R, list } -> PACKMAT_VECTOR( PackedRepContext( R ).vector, list ) );

InstallTagBasedMethod( NewZeroVector,
  IsPackedVectorRep,
  { filter, R, len } ->
    PACKMAT_ZERO_VECTOR( PackedRepContext( R ).vector, len ) );

# The generic methods with a matrix or vector object as input call
# Unpack; with a packed example, compressed and packed input goes to the
# kernel as it is. Packed input to compressed targets: PACKMAT_Compressed
# below.
InstallMethod( Matrix,
  [ IsMatrixObj, IsPackedMatrixRep ],
  function( M, example )
    local ncols;
    ncols := NumberColumns( M );
    if not ( IsList( M ) or IsPackedMatrixRep( M ) ) then
      M := Unpack( M );
    fi;
    return PACKMAT_MATRIX(
             PackedRepContext( BaseDomain( example ) ).matrix, ncols, M );
  end );

InstallMethod( Vector,
  [ IsVectorObj, IsPackedVectorRep ],
  { v, example } ->
    PACKMAT_VECTOR( PackedRepContext( BaseDomain( example ) ).vector, v ) );

# Compressed copies over GF(q), q <= 256, made by the kernel without entry
# objects, for R the base domain of obj and GF(q) itself (not Integers mod
# p); other targets, base domains and matrices without rows or columns
# take the generic methods. The results are those of the generic ones: a new vector, or a
# matrix that ConvertToMatrixRep made from new rows.
BindGlobal( "PACKMAT_Compressed", function( filt, R, obj )
    local C;
    if IsPackedMatrixRep( obj ) then
      if not filt in [ IsGF2MatrixRep, Is8BitMatrixRep ] or
         NrRows( obj ) = 0 or NrCols( obj ) = 0 then
        return fail;
      fi;
    elif not filt in [ IsGF2VectorRep, Is8BitVectorRep ] then
      return fail;
    fi;
    if not IsIdenticalObj( R, BaseDomain( obj ) ) or not IsField( R ) or
       Size( R ) > 256 or not IsIdenticalObj( R, GF( Size( R ) ) ) or
       ( Size( R ) = 2 ) <> ( filt in [ IsGF2MatrixRep, IsGF2VectorRep ] ) then
      return fail;
    fi;
    C := PACKMAT_COMPRESSED( obj );
    if C <> fail and IsPackedMatrixRep( obj ) then
      ConvertToMatrixRep( C, Size( R ) );
    fi;
    return C;
  end );

InstallMethod( Matrix,
  [ IsOperation, IsSemiring, IsPackedMatrixRep ],
  function( filt, R, M )
    local C;
    C := PACKMAT_Compressed( filt, R, M );
    if C = fail then
      TryNextMethod();
    fi;
    return C;
  end );

InstallMethod( Vector,
  [ IsOperation, IsSemiring, IsPackedVectorRep ],
  function( filt, R, v )
    local C;
    C := PACKMAT_Compressed( filt, R, v );
    if C = fail then
      TryNextMethod();
    fi;
    return C;
  end );

InstallMethod( Matrix,
  [ IsPackedMatrixRep, IsGF2MatrixRep ],
  { M, example } -> Matrix( IsGF2MatrixRep, BaseDomain( example ), M ) );

InstallMethod( Matrix,
  [ IsPackedMatrixRep, Is8BitMatrixRep ],
  { M, example } -> Matrix( Is8BitMatrixRep, BaseDomain( example ), M ) );

InstallMethod( Vector,
  [ IsPackedVectorRep, IsGF2VectorRep ],
  { v, example } -> Vector( IsGF2VectorRep, BaseDomain( example ), v ) );

InstallMethod( Vector,
  [ IsPackedVectorRep, Is8BitVectorRep ],
  { v, example } -> Vector( Is8BitVectorRep, BaseDomain( example ), v ) );


#############################################################################
##
##  Attributes
##
InstallMethod( ConstructingFilter, [ IsPackedMatrixRep ],
  M -> IsPackedMatrixRep );

InstallMethod( ConstructingFilter, [ IsPackedVectorRep ],
  v -> IsPackedVectorRep );

InstallMethod( CompatibleVectorFilter, [ IsPackedMatrixRep ],
  M -> IsPackedVectorRep );

InstallMethod( BaseDomain, [ IsPackedMatrixRep ], PACKMAT_BASE_DOMAIN );
InstallMethod( BaseDomain, [ IsPackedVectorRep ], PACKMAT_BASE_DOMAIN );

InstallMethod( OneOfBaseDomain, [ IsPackedMatrixRep ],
  PACKMAT_ONE_OF_BASE_DOMAIN );
InstallMethod( OneOfBaseDomain, [ IsPackedVectorRep ],
  PACKMAT_ONE_OF_BASE_DOMAIN );

InstallMethod( ZeroOfBaseDomain, [ IsPackedMatrixRep ],
  PACKMAT_ZERO_OF_BASE_DOMAIN );
InstallMethod( ZeroOfBaseDomain, [ IsPackedVectorRep ],
  PACKMAT_ZERO_OF_BASE_DOMAIN );

InstallMethod( NumberRows, [ IsPackedMatrixRep ], PACKMAT_NROWS );
InstallMethod( NumberColumns, [ IsPackedMatrixRep ], PACKMAT_NCOLS );
InstallMethod( Length, [ IsPackedVectorRep ], PACKMAT_LENGTH );


#############################################################################
##
##  Entries
##
InstallMethod( MatElm, [ IsPackedMatrixRep, IsPosInt, IsPosInt ],
  PACKMAT_MAT_ELM );

InstallMethod( SetMatElm, [ IsPackedMatrixRep, IsPosInt, IsPosInt, IsObject ],
  PACKMAT_SET_MAT_ELM );

InstallMethod( \[\], [ IsPackedVectorRep, IsPosInt ], PACKMAT_VEC_ELM );

InstallMethod( \[\]\:\=, [ IsPackedVectorRep, IsPosInt, IsObject ],
  PACKMAT_SET_VEC_ELM );

InstallMethod( \[\], [ IsPackedMatrixRep, IsPosInt ],
  function( M, pos )
    ErrorNoReturn( "row access unsupported; use M[i,j] or RowsOfMatrix(M)" );
  end );

InstallMethod( Unpack, [ IsPackedMatrixRep ], PACKMAT_UNPACK );
InstallMethod( Unpack, [ IsPackedVectorRep ], PACKMAT_UNPACK );


#############################################################################
##
##  Whole objects
##
##  = needs identical base domains; < is that of Unpack and errors for
##  different base domains. The hash depends on dimensions and entries.
##
InstallMethod( \=, [ IsPackedMatrixRep, IsPackedMatrixRep ], PACKMAT_EQ_MAT );
InstallMethod( \=, [ IsPackedVectorRep, IsPackedVectorRep ], PACKMAT_EQ_VEC );
InstallMethod( \<, [ IsPackedMatrixRep, IsPackedMatrixRep ], PACKMAT_LT_MAT );
InstallMethod( \<, [ IsPackedVectorRep, IsPackedVectorRep ], PACKMAT_LT_VEC );

InstallMethod( IsZero, [ IsPackedMatrixRep ], PACKMAT_IS_ZERO );
InstallMethod( IsZero, [ IsPackedVectorRep ], PACKMAT_IS_ZERO );
InstallMethod( IsOne, [ IsPackedMatrixRep ], PACKMAT_IS_ONE );

InstallMethod( SparseIntKey, [ IsObject, IsPackedMatrixRep ],
  { dom, key } -> PACKMAT_HASH );

# rank above the method for row spaces, which expects lists
InstallMethod( SparseIntKey, [ IsObject, IsPackedVectorRep ],
  {} -> RankFilter( IsFFECollColl and IsGaussianRowSpace ),
  { dom, key } -> PACKMAT_HASH );

InstallMethod( ShallowCopy, [ IsPackedMatrixRep ], PACKMAT_MUTABLE_COPY );
InstallMethod( MutableCopyMatrix, [ IsPackedMatrixRep ], PACKMAT_MUTABLE_COPY );
InstallMethod( ShallowCopy, [ IsPackedVectorRep ], PACKMAT_MUTABLE_COPY );


#############################################################################
##
##  Arithmetic
##
##  Operands need the same base domain and dimensions. Results are
##  immutable iff all operands are. Scalars are integers or elements of the
##  base domain.
##
InstallMethod( \+, [ IsPackedMatrixRep, IsPackedMatrixRep ], PACKMAT_SUM );
InstallMethod( \+, [ IsPackedVectorRep, IsPackedVectorRep ], PACKMAT_SUM );
InstallMethod( \-, [ IsPackedMatrixRep, IsPackedMatrixRep ], PACKMAT_DIFF );
InstallMethod( \-, [ IsPackedVectorRep, IsPackedVectorRep ], PACKMAT_DIFF );

InstallMethod( AdditiveInverseMutable, [ IsPackedMatrixRep ],
  PACKMAT_AINV_MUT );
InstallMethod( AdditiveInverseMutable, [ IsPackedVectorRep ],
  PACKMAT_AINV_MUT );
InstallMethod( AdditiveInverseImmutable, [ IsPackedMatrixRep ],
  PACKMAT_AINV_IMM );
InstallMethod( AdditiveInverseImmutable, [ IsPackedVectorRep ],
  PACKMAT_AINV_IMM );
InstallMethod( AdditiveInverseSameMutability, [ IsPackedMatrixRep ],
  PACKMAT_AINV_SAMEMUT );
InstallMethod( AdditiveInverseSameMutability, [ IsPackedVectorRep ],
  PACKMAT_AINV_SAMEMUT );

InstallMethod( ZeroMutable, [ IsPackedMatrixRep ], PACKMAT_ZERO_MUT );
InstallMethod( ZeroMutable, [ IsPackedVectorRep ], PACKMAT_ZERO_MUT );
InstallMethod( ZeroImmutable, [ IsPackedMatrixRep ], PACKMAT_ZERO_IMM );
InstallMethod( ZeroImmutable, [ IsPackedVectorRep ], PACKMAT_ZERO_IMM );
InstallMethod( ZeroSameMutability, [ IsPackedMatrixRep ],
  PACKMAT_ZERO_SAMEMUT );
InstallMethod( ZeroSameMutability, [ IsPackedVectorRep ],
  PACKMAT_ZERO_SAMEMUT );

InstallMethod( \*, [ IsPackedMatrixRep, IsScalar ], PACKMAT_PROD_SCALAR );
InstallMethod( \*, [ IsScalar, IsPackedMatrixRep ], PACKMAT_PROD_SCALAR_LEFT );
InstallMethod( \*, [ IsPackedVectorRep, IsScalar ], PACKMAT_PROD_SCALAR );
InstallMethod( \*, [ IsScalar, IsPackedVectorRep ], PACKMAT_PROD_SCALAR_LEFT );

# x / s = x * s^-1 in the base domain; the generic methods divide the
# entries of Unpack( x ), and [] / s has no method
BindGlobal( "PACKMAT_Quotient", function( x, s )
    local t;
    # x / ( a / b ) = ( x * b ) / a
    if IsRat( s ) and not IsInt( s ) then
      x := x * DenominatorRat( s );
      s := NumeratorRat( s );
    fi;
    if IsInt( s ) then
      s := s * OneOfBaseDomain( x );
    elif not s in BaseDomain( x ) then
      TryNextMethod();
    fi;
    t := Inverse( s );
    if t = fail then
      ErrorNoReturn( "/: <s> must be invertible in the base domain" );
    fi;
    return x * t;
  end );

InstallMethod( \/, [ IsPackedMatrixRep, IsScalar ], PACKMAT_Quotient );
InstallMethod( \/, [ IsPackedVectorRep, IsScalar ], PACKMAT_Quotient );

InstallMethod( AddMatrix, [ IsPackedMatrixRep and IsMutable, IsPackedMatrixRep ],
  PACKMAT_ADD_MATRIX );
InstallMethod( AddMatrix,
  [ IsPackedMatrixRep and IsMutable, IsPackedMatrixRep, IsScalar ],
  PACKMAT_ADD_MATRIX_MUL );
InstallMethod( MultMatrixLeft, [ IsPackedMatrixRep and IsMutable, IsScalar ],
  PACKMAT_MULT_MATRIX );
InstallMethod( MultMatrixRight, [ IsPackedMatrixRep and IsMutable, IsScalar ],
  PACKMAT_MULT_MATRIX );


#############################################################################
##
##  Vectors
##
InstallMethod( AddVector,
  [ IsPackedVectorRep and IsMutable, IsPackedVectorRep ],
  PACKMAT_ADD_VECTOR );
InstallMethod( AddVector,
  [ IsPackedVectorRep and IsMutable, IsPackedVectorRep, IsObject ],
  PACKMAT_ADD_VECTOR_MUL );
InstallMethod( AddVector,
  [ IsPackedVectorRep and IsMutable, IsObject, IsPackedVectorRep ],
  PACKMAT_ADD_VECTOR_MUL_LEFT );
InstallMethod( AddVector,
  [ IsPackedVectorRep and IsMutable, IsPackedVectorRep, IsObject,
    IsPosInt, IsPosInt ],
  PACKMAT_ADD_VECTOR_RANGE );
InstallMethod( AddVector,
  [ IsPackedVectorRep and IsMutable, IsObject, IsPackedVectorRep,
    IsPosInt, IsPosInt ],
  PACKMAT_ADD_VECTOR_RANGE_LEFT );

InstallMethod( MultVectorLeft, [ IsPackedVectorRep and IsMutable, IsObject ],
  PACKMAT_MULT_VECTOR );
InstallMethod( MultVectorRight, [ IsPackedVectorRep and IsMutable, IsObject ],
  PACKMAT_MULT_VECTOR );
InstallMethod( MultVectorLeft,
  [ IsPackedVectorRep and IsMutable, IsObject, IsInt, IsInt ],
  PACKMAT_MULT_VECTOR_RANGE );
InstallMethod( MultVectorRight,
  [ IsPackedVectorRep and IsMutable, IsObject, IsInt, IsInt ],
  PACKMAT_MULT_VECTOR_RANGE );

# also declared for Gaussian row spaces
InstallOtherMethod( ScalarProduct, [ IsPackedVectorRep, IsPackedVectorRep ],
  PACKMAT_SCALAR_PRODUCT );
InstallMethod( \*, [ IsPackedVectorRep, IsPackedVectorRep ],
  PACKMAT_SCALAR_PRODUCT );

InstallMethod( PositionNonZero, [ IsPackedVectorRep ],
  PACKMAT_POSITION_NONZERO );
# declared for lists
InstallOtherMethod( PositionNonZero, [ IsPackedVectorRep, IsInt ],
  PACKMAT_POSITION_NONZERO_FROM );
InstallMethod( PositionLastNonZero, [ IsPackedVectorRep ],
  PACKMAT_POSITION_LAST_NONZERO );
InstallMethod( WeightOfVector, [ IsPackedVectorRep ], PACKMAT_WEIGHT );
InstallMethod( DistanceOfVectors, [ IsPackedVectorRep, IsPackedVectorRep ],
  PACKMAT_DISTANCE );

InstallMethod( ExtractSubVector, [ IsPackedVectorRep, IsList ],
  PACKMAT_EXTRACT_SUB_VECTOR );
InstallMethod( \{\}, [ IsPackedVectorRep, IsList ],
  PACKMAT_EXTRACT_SUB_VECTOR );
InstallMethod( CopySubVector,
  [ IsPackedVectorRep, IsPackedVectorRep and IsMutable, IsList, IsList ],
  PACKMAT_COPY_SUB_VECTOR );

# OnLines calls PositionNonZero, \[\] and \*; this is the same in one call.
# Declared for row vectors.
InstallOtherMethod( NormedRowVector, [ IsPackedVectorRep ],
  PACKMAT_NORMED_VECTOR );

# coefficient lists of polynomials, such as those MinimalPolynomial builds
InstallOtherMethod( ProductCoeffs, [ IsPackedVectorRep, IsPackedVectorRep ],
  { v, w } -> PRODUCT_COEFFS_GENERIC_LISTS( v, Length( v ), w, Length( w ) ) );

# The degree of the smallest field containing the entries, 1 over GF(p)
# and without entries; Integers mod n for composite n has no FFEs
BindGlobal( "PACKMAT_DegreeFFE", function( obj )
    local R, l;
    R := BaseDomain( obj );
    if IsZmodnZObjNonprimeCollection( R ) then
      TryNextMethod();
    elif Size( R ) = Characteristic( R ) then
      return 1;
    fi;
    l := Unpack( obj );
    if IsPackedMatrixRep( obj ) then
      l := Concatenation( l );
    fi;
    if IsEmpty( l ) then
      return 1;
    fi;
    return DegreeFFE( l );
  end );

# rank above the forms package's method for IsMatrixObj and IsFFECollColl,
# which gives the degree of the base domain
InstallOtherMethod( DegreeFFE, [ IsPackedVectorRep ],
  {} -> RankFilter( IsFFECollColl ), PACKMAT_DegreeFFE );
InstallOtherMethod( DegreeFFE, [ IsPackedMatrixRep ],
  {} -> RankFilter( IsFFECollColl ), PACKMAT_DegreeFFE );


#############################################################################
##
##  Rows and columns
##
InstallMethod( SwapMatrixRows, [ IsPackedMatrixRep and IsMutable, IsInt, IsInt ],
  PACKMAT_SWAP_ROWS );
InstallMethod( SwapMatrixColumns,
  [ IsPackedMatrixRep and IsMutable, IsInt, IsInt ],
  PACKMAT_SWAP_COLS );

InstallMethod( MultMatrixRowLeft,
  [ IsPackedMatrixRep and IsMutable, IsInt, IsObject ],
  PACKMAT_MULT_ROW );
InstallMethod( MultMatrixRowRight,
  [ IsPackedMatrixRep and IsMutable, IsInt, IsObject ],
  PACKMAT_MULT_ROW );
InstallMethod( MultMatrixColumnLeft,
  [ IsPackedMatrixRep and IsMutable, IsInt, IsObject ],
  PACKMAT_MULT_COL );
InstallMethod( MultMatrixColumnRight,
  [ IsPackedMatrixRep and IsMutable, IsInt, IsObject ],
  PACKMAT_MULT_COL );

InstallMethod( AddMatrixRowsLeft,
  [ IsPackedMatrixRep and IsMutable, IsInt, IsInt, IsObject ],
  PACKMAT_ADD_ROWS );
InstallMethod( AddMatrixRowsRight,
  [ IsPackedMatrixRep and IsMutable, IsInt, IsInt, IsObject ],
  PACKMAT_ADD_ROWS );
InstallMethod( AddMatrixColumnsLeft,
  [ IsPackedMatrixRep and IsMutable, IsInt, IsInt, IsObject ],
  PACKMAT_ADD_COLS );
InstallMethod( AddMatrixColumnsRight,
  [ IsPackedMatrixRep and IsMutable, IsInt, IsInt, IsObject ],
  PACKMAT_ADD_COLS );

InstallMethod( PositionNonZeroInRow, [ IsPackedMatrixRep, IsPosInt ],
  PACKMAT_POSITION_NONZERO_IN_ROW );
InstallMethod( PositionNonZeroInRow, [ IsPackedMatrixRep, IsPosInt, IsInt ],
  PACKMAT_POSITION_NONZERO_IN_ROW_FROM );


#############################################################################
##
##  Sub-matrices, rows, transposition
##
InstallMethod( ExtractSubMatrix, [ IsPackedMatrixRep, IsList, IsList ],
  PACKMAT_EXTRACT_SUB_MATRIX );
InstallMethod( CopySubMatrix,
  [ IsPackedMatrixRep, IsPackedMatrixRep and IsMutable,
    IsList, IsList, IsList, IsList ],
  PACKMAT_COPY_SUB_MATRIX );
InstallMethod( RowsOfMatrix, [ IsPackedMatrixRep ], PACKMAT_ROWS );

InstallMethod( TransposedMatMutable, [ IsPackedMatrixRep ],
  PACKMAT_TRANSPOSED_MUT );
InstallMethod( TransposedMatImmutable, [ IsPackedMatrixRep ],
  PACKMAT_TRANSPOSED_IMM );


#############################################################################
##
##  Products
##
InstallMethod( \*, [ IsPackedMatrixRep, IsPackedMatrixRep ], PACKMAT_MAT_MUL );
InstallMethod( \*, [ IsPackedVectorRep, IsPackedMatrixRep ],
  PACKMAT_VEC_MUL_MAT );
InstallMethod( \*, [ IsPackedMatrixRep, IsPackedVectorRep ],
  PACKMAT_MAT_MUL_VEC );
# OnPoints
InstallOtherMethod( \^, [ IsPackedVectorRep, IsPackedMatrixRep ],
  PACKMAT_VEC_MUL_MAT );
InstallMethod( KroneckerProduct, [ IsPackedMatrixRep, IsPackedMatrixRep ],
  PACKMAT_KRONECKER );


#############################################################################
##
##  Elimination over fields. Over Integers mod n for composite n, the
##  determinant and inverse kernel functions try the next method; rank and
##  the echelon operations raise an error, with no generic fallback.
##
InstallMethod( RankMatrix, [ IsPackedMatrixRep ], PACKMAT_RANK );
InstallMethod( DeterminantMatrix, [ IsPackedMatrixRep ], PACKMAT_DETERMINANT );
InstallMethod( InverseMutable, [ IsPackedMatrixRep ], PACKMAT_INVERSE_MUT );
InstallMethod( InverseImmutable, [ IsPackedMatrixRep ], PACKMAT_INVERSE_IMM );
InstallMethod( InverseSameMutability, [ IsPackedMatrixRep ],
  PACKMAT_INVERSE_SAMEMUT );

# rank above the method for nonprime residue rings, which needs row access
InstallMethod( DeterminantMatrixDestructive,
  [ IsPackedMatrixRep and IsMutable ],
  {} -> RankFilter( CategoryCollections( CategoryCollections(
                      IsZmodnZObjNonprime ) ) ),
  DeterminantMatrix );

# Elimination over Integers mod n, n composite: the error of PACKMAT_RANK
BindGlobal( "PACKMAT_RequireField", function( name, M )
    if IsZmodnZObjNonprimeCollection( BaseDomain( M ) ) then
      ErrorNoReturn( name, ": the base domain must be a field" );
    fi;
  end );

InstallMethod( RankMatrixDestructive, [ IsPackedMatrixRep and IsMutable ],
  function( M )
    PACKMAT_RequireField( "RankMatrixDestructive", M );
    return PACKMAT_RANK( M );
  end );

# Over Integers mod n, n composite, the echelon operations raise the error
# of PACKMAT_RANK. Over fields they have no packed method yet.
BindGlobal( "PACKMAT_NotField", function( name, nargs )
    if nargs = 1 then
      return function( M )
        ErrorNoReturn( name, ": the base domain must be a field" );
      end;
    fi;
    return function( M, x )
      ErrorNoReturn( name, ": the base domain must be a field" );
    end;
  end );

Perform( [ [ SemiEchelonMat, [ IsPackedMatrixRep ] ],
           [ SemiEchelonMatDestructive, [ IsPackedMatrixRep and IsMutable ] ],
           [ SemiEchelonMatTransformation, [ IsPackedMatrixRep ] ],
           [ SemiEchelonMatTransformationDestructive,
             [ IsPackedMatrixRep and IsMutable ] ],
           [ TriangulizeMat, [ IsPackedMatrixRep and IsMutable ] ],
           [ TriangulizedMat, [ IsPackedMatrixRep ] ],
           [ NullspaceMat, [ IsPackedMatrixRep ] ],
           [ NullspaceMatDestructive, [ IsPackedMatrixRep and IsMutable ] ],
           [ TriangulizedNullspaceMat, [ IsPackedMatrixRep ] ],
           [ TriangulizedNullspaceMatDestructive,
             [ IsPackedMatrixRep and IsMutable ] ],
           [ TriangulizedNullspaceMatNT, [ IsPackedMatrixRep ] ],
           [ BaseMat, [ IsPackedMatrixRep ] ],
           [ BaseMatDestructive, [ IsPackedMatrixRep and IsMutable ] ],
           [ BaseOrthogonalSpaceMat, [ IsPackedMatrixRep ] ],
           [ SolutionMat, [ IsPackedMatrixRep, IsVectorObj ] ],
           [ SolutionMatDestructive,
             [ IsPackedMatrixRep and IsMutable, IsVectorObj ] ],
           [ SolutionMatNoCo, [ IsPackedMatrixRep, IsVectorObj ] ],
           [ SumIntersectionMat, [ IsPackedMatrixRep, IsMatrixOrMatrixObj ] ] ],
  function( e )
    local filt;
    filt := ShallowCopy( e[2] );
    filt[1] := filt[1] and IsZmodnZObjNonprimeCollColl;
    InstallMethod( e[1], filt,
                   PACKMAT_NotField( NameFunction( e[1] ), Length( filt ) ) );
  end );

InstallMethod( SumIntersectionMat,
  [ IsMatrixOrMatrixObj, IsPackedMatrixRep and IsZmodnZObjNonprimeCollColl ],
  PACKMAT_NotField( "SumIntersectionMat", 2 ) );

# lists of matrices, if any is packed
Perform( [ SemiEchelonMats, SemiEchelonMatsDestructive ], function( op )
    InstallMethod( op, [ IsList and IsZmodnZObjNonprimeCollCollColl ],
      function( mats )
        if not ForAny( mats, IsPackedMatrixRep ) then
          TryNextMethod();
        fi;
        ErrorNoReturn( NameFunction( op ),
                       ": the base domain must be a field" );
      end );
  end );


#############################################################################
##
##  Randomize: the kernel says how many cells one random integer fills
##
BindGlobal( "PACKMAT_Randomize", function( rs, obj )
    local r;
    r := PACKMAT_RANDOM_RANGE( obj );
    PACKMAT_SET_RANDOM( obj,
      List( [ 1 .. r[3] ], i -> Random( rs, 0, r[2] - 1 ) ), r[1] );
    return obj;
  end );

InstallMethodWithRandomSource( Randomize,
  "for a random source and a mutable packed matrix",
  [ IsRandomSource, IsPackedMatrixRep and IsMutable ],
  PACKMAT_Randomize );

InstallMethodWithRandomSource( Randomize,
  "for a random source and a mutable packed vector",
  [ IsRandomSource, IsPackedVectorRep and IsMutable ],
  PACKMAT_Randomize );


#############################################################################
##
##  Printing, as for IsGenericMatrixRep and IsPlistVectorRep
##
BindGlobal( "PACKMAT_BaseDomainString", function( R )
    if IsFinite( R ) and IsField( R ) then
      return Concatenation( "GF(", String( Size( R ) ), ")" );
    fi;
    return String( R );
  end );

InstallMethod( ViewObj, [ IsPackedMatrixRep ],
  function( M )
    Print( "<" );
    if not IsMutable( M ) then
      Print( "immutable " );
    fi;
    Print( NrRows( M ), "x", NrCols( M ),
           " packed matrix over ", BaseDomain( M ), ">" );
  end );

InstallMethod( PrintObj, [ IsPackedMatrixRep ],
  function( M )
    Print( "NewMatrix(IsPackedMatrixRep,",
           PACKMAT_BaseDomainString( BaseDomain( M ) ), ",",
           NrCols( M ), ",", Unpack( M ), ")" );
  end );

InstallMethod( String, [ IsPackedMatrixRep ],
  M -> Concatenation( "NewMatrix(IsPackedMatrixRep,",
           PACKMAT_BaseDomainString( BaseDomain( M ) ), ",",
           String( NrCols( M ) ), ",", String( Unpack( M ) ), ")" ) );

InstallMethod( Display, [ IsPackedMatrixRep ],
  function( M )
    local rows, i;
    Print( "<" );
    if not IsMutable( M ) then
      Print( "immutable " );
    fi;
    Print( NrRows( M ), "x", NrCols( M ),
           " packed matrix over ", BaseDomain( M ), ":\n" );
    rows := Unpack( M );
    for i in [ 1 .. Length( rows ) ] do
      if i = 1 then
        Print( "[" );
      else
        Print( " " );
      fi;
      Print( rows[i], "\n" );
    od;
    Print( "]>\n" );
  end );

InstallMethod( ViewObj, [ IsPackedVectorRep ],
  function( v )
    Print( "<" );
    if not IsMutable( v ) then
      Print( "immutable " );
    fi;
    Print( "packed vector over ", BaseDomain( v ), " of length ", Length( v ),
           ">" );
  end );

InstallMethod( PrintObj, [ IsPackedVectorRep ],
  function( v )
    Print( "NewVector(IsPackedVectorRep,",
           PACKMAT_BaseDomainString( BaseDomain( v ) ), ",", Unpack( v ), ")" );
  end );

InstallMethod( String, [ IsPackedVectorRep ],
  v -> Concatenation( "NewVector(IsPackedVectorRep,",
           PACKMAT_BaseDomainString( BaseDomain( v ) ), ",",
           String( Unpack( v ) ), ")" ) );

InstallMethod( Display, [ IsPackedVectorRep ],
  function( v )
    Print( "<a packed vector over ", BaseDomain( v ), ":\n" );
    Print( Unpack( v ), "\n>\n" );
  end );
