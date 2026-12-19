#@local F, F3, M, N, P, Q, R, v, w, u, l, d, h, x, y, L, fam, v2, p, t, z
#@local M9, v9, C3, C9, tag
gap> START_TEST( "matobjpacked.tst" );
gap> ReadGapRoot( "tst/testinstall/MatrixObj/testpacked.g" );

#
# Differential tests: entries, =, <, Set, hash, copies and round trips
# through every constructor input, against Unpack, plain lists and
# IsGenericMatrixRep (see testpacked.g)
#
gap> PackedTestRing( GF(2), 1 );
true
gap> PackedTestRing( GF(2), 2 );
true
gap> PackedTestRing( GF(3), 1 );
true
gap> PackedTestRing( GF(5), 1 );
true
gap> PackedTestRing( GF(5), 2 );
true
gap> PackedTestRing( GF(7), 1 );
true
gap> PackedTestRing( GF(7), 2 );
true
gap> PackedTestRing( GF(257), 1 );
true
gap> PackedTestRing( GF(65521), 1 );
true
gap> PackedTestRing( GF(NextPrimeInt(2^61)), 1 );
true
gap> PackedTestRing( GF(NextPrimeInt(2^63)), 1 );
true
gap> PackedTestRing( Integers mod 6, 1 );
true
gap> PackedTestRing( Integers mod (2^64 - 1), 1 );
true
gap> PackedTestRing( GF(251), 1 );
true
gap> PackedTestRing( GF(65537), 1 );
true
gap> PackedTestRing( GF(4294967291), 1 );
true
gap> PackedTestRing( Integers mod 256, 1 );
true
gap> PackedTestRing( Integers mod 65536, 1 );
true
gap> PackedTestRing( Integers mod 2^32, 1 );
true

# Uniform entries, so that GAP's order of FFEs by log, not by residue,
# decides many comparisons
gap> PackedTestRing( GF(3), 3 : uniform );
true
gap> PackedTestRing( GF(5), 3 : uniform );
true
gap> PackedTestRing( GF(7), 3 : uniform );
true
gap> PackedTestRing( GF(257), 3 : uniform );
true
gap> PackedTestRing( GF(65521), 3 : uniform );
true

# GF(p^e), q <= 2^16, on e planes of the kind of GF(p); GAP orders FFEs
# by the smallest field containing them, then by log
gap> ForAll( [ GF(4), GF(8), GF(9), GF(25), GF(49), GF(256), GF(1024),
>              GF(2187), GF(15625), GF(63001), GF(65536) ],
>            R -> PackedTestRing( R, 1 ) and PackedTestRing( R, 3 : uniform )
>                 and PackedTestGC( R, 2 ) );
true

# GF(5) and GF(7) take cells of 4 bits (PK), 16 a word: a row of 20
# entries takes 2 words, one of 16 entries 1. Integers mod 5, a domain
# equal to GF(5), packs alike.
gap> ForAll( [ GF(5), GF(7), Integers mod 5 ], R ->
>      MemoryUsage( ZeroMatrix( IsPackedMatrixRep, R, 20, 20 ) ) =
>      MemoryUsage( ZeroMatrix( IsPackedMatrixRep, R, 20, 16 ) ) + 20 * 8 );
true
gap> L := List( [ 1 .. 20 ], i -> List( [ 1 .. 20 ], j -> Z(5)^(i * j) ) );;
gap> M := Matrix( IsPackedMatrixRep, Integers mod 5, L );;
gap> N := Matrix( IsPackedMatrixRep, GF(5), L );;
gap> Unpack( M ) = L and Unpack( N ) = L and Unpack( M * M ) = Unpack( N * N );
true

# GF(3) takes two bit planes, 64 entries a unit of two
# words: 20 x 20 shares units three rows each, 14 words; 33 and 65 columns
# take one and two units a row
gap> List( [ 20, 33, 65 ], c ->
>      MemoryUsage( ZeroMatrix( IsPackedMatrixRep, GF(3), 20, c ) ) -
>      MemoryUsage( ZeroMatrix( IsPackedMatrixRep, GF(3), 0, 0 ) ) ) =
>      [ 14, 40, 80 ] * 8;
true

# Collections between entry conversions move the bags under construction
gap> ForAll( [ GF(2), GF(5), GF(7), GF(NextPrimeInt(2^63)), Integers mod 6 ],
>            R -> PackedTestGC( R, 1 ) );
true

#
# Filters, attributes, printing
#
gap> M := NewMatrix( IsPackedMatrixRep, GF(2), 3, [ [ 1, 0, 1 ], [ 0, 1, 1 ] ] * Z(2) );
<2x3 packed matrix over GF(2)>
gap> IsMatrixObj( M ) and IsDataObjectRep( M ) and IsCopyable( M );
true
gap> IsList( M ) or IsRowListMatrix( M ) or IsPositionalObjectRep( M );
false
gap> [ ConstructingFilter( M ), CompatibleVectorFilter( M ) ];
[ <Representation "IsPackedMatrixRep">, <Representation "IsPackedVectorRep"> ]
gap> [ BaseDomain( M ), NumberRows( M ), NumberColumns( M ) ];
[ GF(2), 2, 3 ]
gap> [ OneOfBaseDomain( M ), ZeroOfBaseDomain( M ) ];
[ Z(2)^0, 0*Z(2) ]
gap> Print( M, "\n" );
NewMatrix(IsPackedMatrixRep,GF(2),3,
[ [ Z(2)^0, 0*Z(2), Z(2)^0 ], [ 0*Z(2), Z(2)^0, Z(2)^0 ] ])
gap> String( M );
"NewMatrix(IsPackedMatrixRep,GF(2),3,[ [ Z(2)^0, 0*Z(2), Z(2)^0 ], [ 0*Z(2), Z\
(2)^0, Z(2)^0 ] ])"
gap> EvalString( String( M ) ) = M;
true
gap> Display( M );
<2x3 packed matrix over GF(2):
[[ Z(2)^0, 0*Z(2), Z(2)^0 ]
 [ 0*Z(2), Z(2)^0, Z(2)^0 ]
]>
gap> Display( Immutable( M ) );
<immutable 2x3 packed matrix over GF(2):
[[ Z(2)^0, 0*Z(2), Z(2)^0 ]
 [ 0*Z(2), Z(2)^0, Z(2)^0 ]
]>
gap> M[1];
Error, row access unsupported; use M[i,j] or RowsOfMatrix(M)
gap> v := NewVector( IsPackedVectorRep, GF(7), [ 1, 2, 3 ] * Z(7)^0 );
<packed vector over GF(7) of length 3>
gap> IsVectorObj( v ) and IsDataObjectRep( v ) and not IsList( v );
true
gap> [ ConstructingFilter( v ), BaseDomain( v ), Length( v ) ];
[ <Representation "IsPackedVectorRep">, GF(7), 3 ]
gap> [ OneOfBaseDomain( v ), ZeroOfBaseDomain( v ) ];
[ Z(7)^0, 0*Z(7) ]
gap> Print( v, "\n" );
NewVector(IsPackedVectorRep,GF(7),[ Z(7)^0, Z(7)^2, Z(7) ])
gap> EvalString( String( v ) ) = v;
true
gap> Display( v );
<a packed vector over GF(7):
[ Z(7)^0, Z(7)^2, Z(7) ]
>
gap> Immutable( v );
<immutable packed vector over GF(7) of length 3>
gap> R := Integers mod 6;;
gap> N := NewMatrix( IsPackedMatrixRep, R, 2, [ [ 1, 5 ] ] * One( R ) );
<1x2 packed matrix over (Integers mod 6)>
gap> Print( N, "\n" );
NewMatrix(IsPackedMatrixRep,(Integers mod 6),2,
[ [ ZmodnZObj( 1, 6 ), ZmodnZObj( 5, 6 ) ] ])
gap> EvalString( String( N ) ) = N;
true
gap> F := GF( NextPrimeInt( 2^63 ) );;
gap> P := NewMatrix( IsPackedMatrixRep, F, 1, [ [ -1 ] ] * One( F ) );;
gap> P[1,1];
ZmodpZObj( 9223372036854775836, 9223372036854775837 )
gap> EvalString( String( P ) ) = P;
true

#
# Entries have the type of new elements of the base domain. One( R ) may
# have gained properties, such as IsOne, which other entries lack.
#
gap> ForAll( [ Integers mod 10, GF( 65537 ) ], function( R )
>      local M;
>      M := NewMatrix( IsPackedMatrixRep, R, 2, [ [ 3, 5 ], [ 1, 0 ] ] * One( R ) );
>      SetIsOne( One( R ), true );
>      SetIsZero( One( R ), false );
>      return ForAll( Concatenation( Unpack( M ) ),
>                     x -> IsOne( x ) = ( x = One( R ) ) and
>                          IsZero( x ) = ( x = Zero( R ) ) ) and
>             DeterminantMat( M ) = -5 * One( R );
>    end );
true

#
# Objects of an entry type without a residue raise GAP's error
#
gap> R := Integers mod 6;;
gap> v := NewVector( IsPackedVectorRep, R, [ 1, 2, 3 ] * One( R ) );;
gap> x := Objectify( TypeObj( One( R ) ), [ , 5 ] );;
gap> v[1] := x;
Error, PosObj Element: <PosObj>![1] must have an assigned value
gap> v * x;
Error, PosObj Element: <PosObj>![1] must have an assigned value
gap> NewVector( IsPackedVectorRep, R, [ x ] );
Error, PosObj Element: <PosObj>![1] must have an assigned value
gap> F := GF( 65537 );;
gap> x := Objectify( FamilyObj( One( F ) )!.typeOfZmodnZObj, [ ] );;
gap> y := rec( a := 1 );;
gap> NewVector( IsPackedVectorRep, F, [ x ] );
Error, PosObj Element: <PosObj>![1] must have an assigned value

#
# Dimensions: empty objects need no special case; the largest dimension
# is 2^32 - 1
#
gap> List( [ [ 0, 0 ], [ 0, 3 ], [ 3, 0 ] ],
>          d -> NewZeroMatrix( IsPackedMatrixRep, GF(3), d[1], d[2] ) );
[ <0x0 packed matrix over GF(3)>, <0x3 packed matrix over GF(3)>, 
  <3x0 packed matrix over GF(3)> ]
gap> List( last, Unpack );
[ [  ], [  ], [ [  ], [  ], [  ] ] ]
gap> NewMatrix( IsPackedMatrixRep, GF(3), 3, [] ) = NewMatrix( IsPackedMatrixRep, GF(3), 2, [] );
false
gap> IsOne( NewIdentityMatrix( IsPackedMatrixRep, GF(3), 0 ) );
true
gap> NewZeroVector( IsPackedVectorRep, GF(3), 0 );
<packed vector over GF(3) of length 0>
gap> NewZeroVector( IsPackedVectorRep, GF(3), 0 ) = NewZeroVector( IsPackedVectorRep, GF(5), 0 );
false
gap> NewZeroMatrix( IsPackedMatrixRep, GF(2), 2^32 - 1, 0 );
<4294967295x0 packed matrix over GF(2)>
gap> NewZeroVector( IsPackedVectorRep, GF(2), -1 );
Error, PACKMAT_ZERO_VECTOR: <len> must be a small nonnegative integer below 2^\
32 (not the integer -1)
gap> NewZeroMatrix( IsPackedMatrixRep, GF(7), 2^28 - 1, 2^28 - 1 );
Error, packed matrix or vector too large
gap> NewZeroMatrix( IsPackedMatrixRep, GF(2), 2^28 - 1, 2^28 - 1 );
Error, packed matrix or vector too large
#@if GAPInfo.BytesPerVariable = 8
gap> NewZeroMatrix( IsPackedMatrixRep, GF(2), 2^32, 0 );
Error, PACKMAT_ZERO_MATRIX: <nrows> must be a small nonnegative integer below \
2^32 (not the integer 4294967296)
gap> MemoryUsage( NewZeroMatrix( IsPackedMatrixRep, GF(2), 8, 8 ) );
48
#@fi

#
# Constructors with filters and example objects
#
gap> M := ZeroMatrix( IsPackedMatrixRep, GF(5), 2, 3 );
<2x3 packed matrix over GF(5)>
gap> IsZero( M ) and IsMutable( M );
true
gap> ZeroMatrix( 3, 1, M );
<3x1 packed matrix over GF(5)>
gap> IdentityMatrix( 2, M );
<2x2 packed matrix over GF(5)>
gap> IsOne( last ) and not IsOne( ZeroMatrix( 2, 2, M ) );
true
gap> ZeroVector( 4, M );
<packed vector over GF(5) of length 4>
gap> Unpack( Vector( [ 1, 2 ] * Z(5), ZeroVector( 4, M ) ) );
[ Z(5), Z(5)^2 ]
gap> Unpack( Matrix( [ [ 1, 2 ] ] * Z(5), M ) );
[ [ Z(5), Z(5)^2 ] ]
gap> Unpack( NewMatrix( IsPackedMatrixRep, GF(5), 2, [ 1, 2, 3, 4 ] * Z(5) ) );
[ [ Z(5), Z(5)^2 ], [ Z(5)^0, Z(5)^3 ] ]
gap> NewMatrix( IsPackedMatrixRep, GF(5), 3, [ 1, 2, 3, 4 ] * Z(5) );
Error, NewMatrix: Length of <list> is not a multiple of <ncols>
gap> NewMatrix( IsPackedMatrixRep, GF(5), 3, [ [ 1, 2 ] * Z(5) ] );
Error, the entries of <list> must have length <ncols>

#
# Entries. As for IsGenericMatrixRep, integers are rejected, and FFEs of
# larger fields that lie in the base domain are accepted.
#
gap> NewMatrix( IsGenericMatrixRep, GF(3), 2, [ [ 1, 2 ] ] );
Error, the elements in <list> must lie in <basedomain>
gap> NewMatrix( IsPackedMatrixRep, GF(3), 2, [ [ 1, 2 ] ] );
Error, <x> must lie in the base domain
gap> Unpack( NewMatrix( IsPackedMatrixRep, GF(3), 2, [ [ Z(9)^4, Z(9)^0 ] ] ) );
[ [ Z(3), Z(3)^0 ] ]
gap> M := NewMatrix( IsPackedMatrixRep, GF(3), 2, [ [ Z(3), Z(3) ] ] );;
gap> M[1,1] := 1;
Error, <x> must lie in the base domain
gap> M[1,1] := Z(9);
Error, <x> must lie in the base domain
gap> M[1,1] := Z(5);
Error, <x> must lie in the base domain
gap> M[1,1] := Z(9)^4;; M[1,1];
Z(3)
gap> M[1,2] := ZmodnZObj( FamilyObj( Z(3) ), 0 );; Unpack( M );
[ [ Z(3), 0*Z(3) ] ]
gap> N := NewMatrix( IsPackedMatrixRep, R, 1, [ [ ZmodnZObj( 2, 6 ) ] ] );;
gap> N[1,1] := ZmodnZObj( 2, 4 );
Error, <x> must lie in the base domain
gap> N[1,1] := 2;
Error, <x> must lie in the base domain

# Conversion between base domains of different moduli
gap> M := NewMatrix( IsPackedMatrixRep, GF(7), 1, [ [ Z(7) ] ] );;
gap> Matrix( M, NewZeroMatrix( IsPackedMatrixRep, GF(5), 0, 1 ) );
Error, <x> must lie in the base domain
gap> Matrix( IsPackedMatrixRep, GF(5), M );
Error, <x> must lie in the base domain
gap> v := NewVector( IsPackedVectorRep, Integers mod 6, [ ZmodnZObj( 1, 6 ) ] );;
gap> Vector( v, NewZeroVector( IsPackedVectorRep, Integers mod 4, 0 ) );
Error, <x> must lie in the base domain
gap> v := NewVector( IsPackedVectorRep, GF(NextPrimeInt(2^61)), [ Z(NextPrimeInt(2^61)) ] );;
gap> Vector( v, NewZeroVector( IsPackedVectorRep, GF(NextPrimeInt(2^63)), 0 ) );
Error, <x> must lie in the base domain
gap> v2 := [ Z(2) ];; ConvertToVectorRep( v2, 2 );;
gap> NewVector( IsPackedVectorRep, GF(3), v2 );
Error, <x> must lie in the base domain
gap> v2 := [ Z(7) ];; ConvertToVectorRep( v2, 7 );;
gap> NewVector( IsPackedVectorRep, GF(5), v2 );
Error, <x> must lie in the base domain

#
# Indices are checked
#
gap> M[2,1];
Error, Matrix Element: <row> must be in [1..NrRows(<M>)] (not the integer 2)
gap> M[1,3];
Error, Matrix Element: <col> must be in [1..NrCols(<M>)] (not the integer 3)
gap> M[2^70,1];
Error, Matrix Element: <row> must be in [1..NrRows(<M>)] (not a large positive\
 integer)
gap> M[2,1] := Z(3);
Error, Matrix Assignment: <row> must be in [1..NrRows(<M>)] (not the integer 2\
)
gap> M[1,3] := Z(3);
Error, Matrix Assignment: <col> must be in [1..NrCols(<M>)] (not the integer 3\
)
gap> v[4];
Error, Vector Element: <pos> must be in [1..Length(<v>)] (not the integer 4)
gap> v[4] := Z(7);
Error, Vector Assignment: <pos> must be in [1..Length(<v>)] (not the integer 4\
)

#
# Mutability: MakeImmutable and Immutable switch to the context's immutable
# type, also for GF(3) and GF(9) objects made in turn: they share their
# family, and their packed types have the same flags
#
gap> M := NewMatrix( IsPackedMatrixRep, GF(3), 2, [ [ Z(3), Z(3) ] ] );;
gap> N := ShallowCopy( M );;
gap> MakeImmutable( N );
<immutable 1x2 packed matrix over GF(3)>
gap> IsIdenticalObj( TypeObj( N ), PackedRepContext( GF(3) ).immutableMatrix );
true
gap> M9 := NewMatrix( IsPackedMatrixRep, GF(9), 2, [ [ Z(9), Z(3) ] ] );;
gap> v := Vector( IsPackedVectorRep, GF(3), [ Z(3), Z(3) ] );;
gap> v9 := Vector( IsPackedVectorRep, GF(9), [ Z(9), Z(3) ] );;
gap> C3 := PackedRepContext( GF(3) );; C9 := PackedRepContext( GF(9) );;
gap> ForAll( [ 1 .. 2 ], i ->
>      ForAll( [ [ M, C3.immutableMatrix ], [ M9, C9.immutableMatrix ],
>                [ v, C3.immutableVector ], [ v9, C9.immutableVector ] ],
>        function( x )
>          local c;
>          c := ShallowCopy( x[1] );
>          MakeImmutable( c );
>          return IsIdenticalObj( TypeObj( c ), x[2] ) and
>                 IsIdenticalObj( TypeObj( Immutable( x[1] ) ), x[2] );
>        end ) );
true
gap> N = M and N[1,2] = Z(3);
true
gap> N[1,1] := Z(3);
Error, Matrix Assignment: <mat> must be a mutable matrix (not a data object)
gap> SetMatElm( N, 1, 1, Z(3) );
Error, Matrix Assignment: <mat> must be a mutable matrix (not a data object)
gap> IsMutable( ShallowCopy( N ) ) and IsMutable( MutableCopyMatrix( N ) );
true
gap> w := Immutable( v );;
gap> w[1] := Z(7);
Error, Vector Assignment: <v> must be a mutable vector (not a data object)
gap> IsMutable( ShallowCopy( w ) );
true

# they keep the other filters of the object, over both fields
gap> tag := NewFilter( "IsTaggedPackedObj" );;
gap> ForAll( [ GF(3), GF(9), GF(3) ], F ->
>      ForAll( [ [ IdentityMatrix( IsPackedMatrixRep, F, 2 ),
>                  SetIsDiagonalMatrix, HasIsDiagonalMatrix ],
>                [ ZeroVector( IsPackedVectorRep, F, 2 ), SetIsZero,
>                  HasIsZero ] ],
>        function( x )
>          local c, keeps;
>          c := x[1];
>          x[2]( c, true );
>          SetFilterObj( c, tag );
>          keeps := y -> not IsMutable( y ) and x[3]( y ) and tag( y ) and
>                        y = c and IsIdenticalObj( BaseDomain( y ), F );
>          return keeps( Immutable( c ) ) and keeps( Immutable( [ c ] )[1] )
>                 and IsMutable( c ) and keeps( MakeImmutable( c ) );
>        end ) );
true

#
# Base domains: each base domain object has its own context, so objects
# over equal but not identical base domains are unequal and unordered
#
gap> F3 := Field( Z(3) );;
gap> F3 = GF(3) and not IsIdenticalObj( F3, GF(3) );
true
gap> M := NewMatrix( IsPackedMatrixRep, GF(3), 2, [ [ Z(3), Z(3) ] ] );;
gap> N := NewMatrix( IsPackedMatrixRep, F3, 2, [ [ Z(3), Z(3) ] ] );;
gap> M = N or Unpack( M ) <> Unpack( N );
false
gap> M < N;
Error, \<: <a> and <b> must have the same base domain
gap> NewVector( IsPackedVectorRep, F3, [ Z(3) ] ) = NewVector( IsPackedVectorRep, GF(3), [ Z(3) ] );
false
gap> NewVector( IsPackedVectorRep, F3, [ Z(3) ] ) < NewVector( IsPackedVectorRep, GF(3), [ Z(3) ] );
Error, \<: <a> and <b> must have the same base domain
gap> Unpack( Matrix( IsPackedMatrixRep, F3, M ) ) = Unpack( M );
true
gap> M < NewMatrix( IsPackedMatrixRep, GF(5), 2, [ [ Z(5), Z(5) ] ] );
Error, \<: <a> and <b> must have the same base domain
gap> M = NewMatrix( IsGenericMatrixRep, GF(3), 2, [ [ Z(3), Z(3) ] ] );
false
gap> R := RingWithOne( ZmodnZObj( 1, 6 ) );;
gap> R = Integers mod 6 and not IsIdenticalObj( R, Integers mod 6 );
true
gap> NewVector( IsPackedVectorRep, R, [ ZmodnZObj( 1, 6 ) ] ) = NewVector( IsPackedVectorRep, Integers mod 6, [ ZmodnZObj( 1, 6 ) ] );
false

# Integers mod p is an equal copy of GF(p) for p < 2^16, so packed objects
# over the two are unequal and unordered; from 65537 on it is GF(p) itself
gap> IsIdenticalObj( Integers mod 7, GF(7) ) or Integers mod 7 <> GF(7);
false
gap> M := NewMatrix( IsPackedMatrixRep, Integers mod 7, 1, [ [ Z(7) ] ] );;
gap> N := NewMatrix( IsPackedMatrixRep, GF(7), 1, [ [ Z(7) ] ] );;
gap> M = N or Unpack( M ) <> Unpack( N );
false
gap> M < N;
Error, \<: <a> and <b> must have the same base domain
gap> p := NextPrimeInt( 2^16 );;
gap> IsIdenticalObj( Integers mod p, GF(p) );
true
gap> M := NewMatrix( IsPackedMatrixRep, Integers mod p, 1, [ [ Z(p) ] ] );;
gap> N := NewMatrix( IsPackedMatrixRep, GF(p), 1, [ [ Z(p) ] ] );;
gap> M = N and not M < N;
true

#
# Constructors check the data of their type, so that forged types raise
# errors
#
gap> fam := CollectionsFamily( FamilyObj( GF(7) ) );;
gap> PACKMAT_ZERO_MATRIX( NewType( fam, IsPackedMatrixRep and IsMutable ), 3, 3 );
Error, PACKMAT_ZERO_MATRIX: <type> must be a packed type (not a positional obj\
ect)
gap> PACKMAT_ZERO_MATRIX( NewType( fam, IsPackedMatrixRep and IsMutable,
>        [ GF(7), [], Z(7)^0, 0*Z(7) ] ), 3, 3 );
Error, PACKMAT_ZERO_MATRIX: <type> must be a packed type (not a positional obj\
ect)
gap> v2 := [ Z(2) ];; ConvertToVectorRep( v2, 2 );;
gap> PACKMAT_ZERO_MATRIX( NewType( fam, IsPackedMatrixRep and IsMutable,
>        [ GF(7), v2, Z(7)^0, 0*Z(7) ] ), 3, 3 );
Error, PACKMAT_ZERO_MATRIX: <type> must be a packed type (not a positional obj\
ect)
gap> PACKMAT_ZERO_MATRIX( PackedRepContext( GF(7) ).vector, 3, 3 );
Error, PACKMAT_ZERO_MATRIX: <type> must be a packed type (not a positional obj\
ect)
gap> t := PackedRepContext( GF(7) ).matrix;;
gap> M := PACKMAT_ZERO_MATRIX( NewType( fam, IsPackedMatrixRep and IsMutable,
>        ShallowCopy( DataType( t ) ) ), 1, 1 );;
gap> M + M;
Error, packed matrix: invalid field context
gap> PACKMAT_SET_SIBLINGS( TypeObj( DataType( t )[2] ) );
Error, PACKMAT_SET_SIBLINGS: the types are set already

# entry types other than fail for FFEs and the family's typeOfZmodnZObj
gap> z := d -> PACKMAT_ZERO_MATRIX(
>               NewType( fam, IsPackedMatrixRep and IsMutable, d ), 1, 1 );;
gap> d := ShallowCopy( DataType( t ) );; d[5] := TypeObj( Z(7) );;
gap> z( d );
Error, PACKMAT_ZERO_MATRIX: <type> must be a packed type (not a positional obj\
ect)
gap> R := Integers mod 6;;
gap> d := ShallowCopy( DataType( PackedRepContext( R ).matrix ) );;
gap> fam := CollectionsFamily( FamilyObj( R ) );;
gap> d[5] := TypeObj( One( Integers mod 10 ) );; z( d );
Error, PACKMAT_ZERO_MATRIX: <type> must be a packed type (not a positional obj\
ect)
gap> SetIsOne( One( R ), true );
gap> d[5] := TypeObj( One( R ) );; z( d );
Error, PACKMAT_ZERO_MATRIX: <type> must be a packed type (not a positional obj\
ect)
gap> d[5] := NewType( FamilyObj( One( R ) ),
>               IsZmodnZObjNonprime and IsModulusRep and IsOne );; z( d );
Error, PACKMAT_ZERO_MATRIX: <type> must be a packed type (not a positional obj\
ect)

#
# Unsupported base domains
#
gap> NewMatrix( IsPackedMatrixRep, GF(3^11), 1, [] );
Error, packed matrices need GF(p), Integers mod n with n < 2^64 or GF(q) with \
q <= 2^16 as base domain, not GF(3^11)
gap> NewVector( IsPackedVectorRep, Integers mod 2^64, [] );
Error, packed matrices need GF(p), Integers mod n with n < 2^64 or GF(q) with \
q <= 2^16 as base domain, not (Integers mod 18446744073709551616)
gap> NewZeroVector( IsPackedVectorRep, Integers, 1 );
Error, packed matrices need GF(p), Integers mod n with n < 2^64 or GF(q) with \
q <= 2^16 as base domain, not Integers

#
# Compressed GF(2) vectors keep stale bits beyond their length after Unbind;
# conversion must clear them, in rows of their own and in shared words
#
gap> u := List( [ 1 .. 70 ], i -> Z(2) );; ConvertToVectorRep( u, 2 );;
gap> Unbind( u[70] );; Unbind( u[69] );; IsGF2VectorRep( u );
true
gap> NewVector( IsPackedVectorRep, GF(2), u ) = NewVector( IsPackedVectorRep, GF(2), List( u ) );
true
gap> u := List( [ 1 .. 5 ], i -> Z(2) );; ConvertToVectorRep( u, 2 );;
gap> Unbind( u[5] );; Unbind( u[4] );; IsGF2VectorRep( u );
true
gap> NewMatrix( IsPackedMatrixRep, GF(2), 3, [ u, u ] ) = NewMatrix( IsPackedMatrixRep, GF(2), 3, [ List( u ), List( u ) ] );
true

#
# Hashing: SparseIntKey and dictionaries
#
gap> L := List( Tuples( [ 0, 1 ], 4 ), t -> NewMatrix( IsPackedMatrixRep, GF(2), 2, t * Z(2) ) );;
gap> h := SparseIntKey( false, L[1] );;
gap> IsSmallIntRep( h( L[1] ) ) and h( L[1] ) >= 0;
true
gap> Length( Set( L, h ) );
16
gap> h( L[5] ) = h( Immutable( ShallowCopy( L[5] ) ) );
true
gap> d := NewDictionary( L[1], true );;
gap> for x in [ 1 .. 16 ] do AddDictionary( d, L[x], x ); od;
gap> ForAll( [ 1 .. 16 ], x -> LookupDictionary( d, ShallowCopy( L[x] ) ) = x );
true
gap> LookupDictionary( d, NewMatrix( IsPackedMatrixRep, GF(2), 2, [ Z(2), Z(2) ] ) );
fail
gap> v := NewVector( IsPackedVectorRep, GF(7), [ Z(7) ] );;
gap> SparseIntKey( false, v )( v ) = SparseIntKey( false, v )( ShallowCopy( v ) );
true

#
# Compressed copies made by the kernel equal those of the generic route
# through Unpack, type for type, rows too; over Integers mod p they take
# the generic route. GF(3) and GF(5) pack 5 and 3 entries per byte.
#
gap> t := function( q, nr, nc, imm )
>      local F, L, P, v, mf, vf, G, ok, same;
>      same := function( A, B )
>        return A = B and IsIdenticalObj( TypeObj( A ), TypeObj( B ) ) and
>               ( not IsMatrix( A ) or ForAll( [ 1 .. Length( A ) ],
>                   i -> IsIdenticalObj( TypeObj( A[i] ), TypeObj( B[i] ) ) ) );
>      end;
>      F := GF(q);
>      if q = 2 then mf := IsGF2MatrixRep; vf := IsGF2VectorRep;
>      else mf := Is8BitMatrixRep; vf := Is8BitVectorRep; fi;
>      L := List( [ 1 .. nr ], i -> List( [ 1 .. nc ], j -> Random( F ) ) );
>      P := Matrix( IsPackedMatrixRep, F, L, nc );
>      v := Vector( IsPackedVectorRep, F, L[1] );
>      if imm then P := Immutable( P ); v := Immutable( v ); fi;
>      G := NewMatrix( mf, F, nc, Unpack( P ) );
>      ok := same( Matrix( mf, F, P ), G ) and
>            same( Matrix( P, ImmutableMatrix( F, L ) ), G );
>      G := NewVector( vf, F, Unpack( v ) );
>      return ok and same( Vector( vf, F, v ), G ) and
>             same( Vector( v, ImmutableVector( F, L[1] ) ), G );
>    end;;
gap> ForAll( [ 2, 3, 5, 7, 11, 251 ], q -> ForAll( [ [ 1, 1 ], [ 2, 4 ],
>        [ 3, 7 ], [ 9, 3 ], [ 2, 17 ], [ 3, 70 ] ],
>        d -> t( q, d[1], d[2], false ) and t( q, d[1], d[2], true ) ) );
true
gap> M := Matrix( IsPackedMatrixRep, Integers mod 7, [ [ 1, 2 ] ] * ZmodnZObj( 1, 7 ) );;
gap> PACKMAT_Compressed( Is8BitMatrixRep, Integers mod 7, M );
fail
gap> Matrix( Is8BitMatrixRep, GF(7), M );
[ [ Z(7)^0, Z(7)^2 ] ]

#
# Without rows, columns or entries: the same outcome as the generic route,
# which cannot convert 3 x 0 matrices
#
gap> z := function( q, P )
>      local F, f, ex, gen, ok, r;
>      F := GF(q);
>      if IsMatrixObj( P ) then
>        f := [ IsGF2MatrixRep, Is8BitMatrixRep ][ Minimum( q, 3 ) - 1 ];
>        ex := ImmutableMatrix( F, [ [ One( F ) ] ] );
>        gen := CALL_WITH_CATCH( NewMatrix, [ f, F, NrCols( P ), Unpack( P ) ] );
>      else
>        f := [ IsGF2VectorRep, Is8BitVectorRep ][ Minimum( q, 3 ) - 1 ];
>        ex := ImmutableVector( F, [ One( F ) ] );
>        gen := CALL_WITH_CATCH( NewVector, [ f, F, Unpack( P ) ] );
>      fi;
>      ok := true;
>      for P in [ P, Immutable( P ) ] do
>        if IsMatrixObj( P ) then
>          r := [ CALL_WITH_CATCH( Matrix, [ f, F, P ] ),
>                 CALL_WITH_CATCH( Matrix, [ P, ex ] ) ];
>        else
>          r := [ CALL_WITH_CATCH( Vector, [ f, F, P ] ),
>                 CALL_WITH_CATCH( Vector, [ P, ex ] ) ];
>        fi;
>        ok := ok and ForAll( r, x -> x[1] = gen[1] and ( not x[1] or
>                x[2] = gen[2] and IsIdenticalObj( TypeObj( x[2] ), TypeObj( gen[2] ) ) ) );
>      od;
>      return ok;
>    end;;
gap> ForAll( [ 2, 7, 251 ], q -> z( q, ZeroVector( IsPackedVectorRep, GF(q), 0 ) ) and
>        ForAll( [ [ 0, 0 ], [ 0, 3 ], [ 3, 0 ] ],
>                d -> z( q, ZeroMatrix( IsPackedMatrixRep, GF(q), d[1], d[2] ) ) ) );
Error, cannot convert <m> to 'IsGF2MatrixRep'
Error, cannot convert <m> to 'IsGF2MatrixRep'
Error, cannot convert <m> to 'IsGF2MatrixRep'
Error, cannot convert <m> to 'IsGF2MatrixRep'
Error, cannot convert <m> to 'IsGF2MatrixRep'
Error, cannot convert <m> to 'Is8BitMatrixRep'
Error, cannot convert <m> to 'Is8BitMatrixRep'
Error, cannot convert <m> to 'Is8BitMatrixRep'
Error, cannot convert <m> to 'Is8BitMatrixRep'
Error, cannot convert <m> to 'Is8BitMatrixRep'
Error, cannot convert <m> to 'Is8BitMatrixRep'
Error, cannot convert <m> to 'Is8BitMatrixRep'
Error, cannot convert <m> to 'Is8BitMatrixRep'
Error, cannot convert <m> to 'Is8BitMatrixRep'
Error, cannot convert <m> to 'Is8BitMatrixRep'
true

#
# Compressed copies: the kernel allocates the rows one by one while it
# reads the packed matrix A. The workspace is filled but for room for A, a
# dead string of d bytes below it, the list and half the rows, so a
# collection inside the call moves A down by d bytes, less than its size.
#
#@if GAPInfo.KernelInfo.GC = "GASMAN"
gap> t := function( q, n, d )
>      local P, want, h, room, fill, dead, A, gcs, C;
>      P := RandomMatrix( IsPackedMatrixRep, GF(q), n, n );
>      want := Unpack( P );
>      h := 2 * GAPInfo.BytesPerVariable;
>      room := SIZE_OBJ( P ) + h + d + h + GAPInfo.BytesPerVariable * ( n + 2 )
>              + QuoInt( n * ( SIZE_OBJ( PACKMAT_COMPRESSED( P )[1] ) + h ), 2 );
>      GASMAN( "collect" );
>      fill := EmptyString( GasmanStatistics().full.freekb * 1024 - room );
>      dead := EmptyString( d );
>      A := ShallowCopy( P );
>      dead := 0;
>      gcs := GasmanStatistics().nfull + GasmanStatistics().npartial;
>      C := PACKMAT_COMPRESSED( A );
>      gcs := GasmanStatistics().nfull + GasmanStatistics().npartial - gcs;
>      fill := 0;
>      return [ gcs > 0, C = want and A = P ];
>    end;;
gap> List( [ 2, 7, 251 ], q -> t( q, 300, 200 ) );
[ [ true, true ], [ true, true ], [ true, true ] ]
#@fi

#
# Integers mod 3, a domain equal to GF(3), packs alike. Collections in
# conversions over GF(3) come last: their equal copy of GF(3) changes the
# types that later GF(3) objects take.
gap> L := List( [ 1 .. 20 ], i -> List( [ 1 .. 70 ], j -> Z(3)^(i * j) ) );;
gap> L[3][5] := 0 * Z(3);;
gap> M := Matrix( IsPackedMatrixRep, Integers mod 3, L );;
gap> N := Matrix( IsPackedMatrixRep, GF(3), L );;
gap> Unpack( M ) = L and Unpack( N ) = L and
>    Unpack( M * TransposedMat( M ) ) = Unpack( N * TransposedMat( N ) );
true
gap> MemoryUsage( M ) = MemoryUsage( N );
true
gap> PackedTestGC( GF(3), 1 );
true

#
gap> STOP_TEST( "matobjpacked.tst" );
