#@local TestPacked, randomRow, R, M, N, v
gap> START_TEST( "matobjpacked.tst" );

#
# Compare with IsGenericMatrixRep and IsPlistVectorRep on random input. Many
# entries are 0, 1 or -1, so that matrices with equal beginnings are common.
#
gap> randomRow := { R, n } -> List( [ 1 .. n ],
>      i -> Random( [ Zero( R ), One( R ), -One( R ), Random( R ) ] ) );;
gap> TestPacked := function( R )
>      local check, value, operations, dims, d, L, P, G, rows, pv, gv, f, i, j, x;
>      check := function( ok, what )
>        if not ok then
>          Error( what, " fails over ", R );
>        fi;
>      end;
>      value := function( x )
>        if x = fail then return fail; fi;
>        return [ Unpack( x ), IsMutable( x ) ];
>      end;
>      operations := [ {M,v} -> M + M, {M,v} -> M - 2*M, {M,v} -> -M,
>        {M,v} -> M * TransposedMatMutable( M ),
>        {M,v} -> M * v, {M,v} -> v * TransposedMatMutable( M ),
>        {M,v} -> ExtractSubMatrix( M, [], [ 1 .. NrCols( M ) ] ),
>        {M,v} -> v + v, {M,v} -> v - 2*v, {M,v} -> -v, {M,v} -> v * One( R ),
>        {M,v} -> Immutable( M ) + Immutable( M ) ];
>      if IsField( R ) then
>        Add( operations, {M,v} -> ( M * TransposedMat( M ) )^-1 );
>      fi;
>      P := []; G := []; pv := []; gv := [];
>      dims := [ [0,0], [0,2], [2,0], [1,1], [1,2], [2,1], [2,2], [3,3], [5,9] ];
>      for d in Concatenation( dims, dims, dims ) do
>        # construct, also from other representations, and unpack
>        L := List( [ 1 .. d[1] ], i -> randomRow( R, d[2] ) );
>        Add( P, NewMatrix( IsPackedMatrixRep, R, d[2], L ) );
>        Add( G, NewMatrix( IsGenericMatrixRep, R, d[2], L ) );
>        Add( pv, NewVector( IsPackedVectorRep, R, randomRow( R, d[2] ) ) );
>        Add( gv, NewVector( IsPlistVectorRep, R, Unpack( Last( pv ) ) ) );
>        rows := List( L, row -> Vector( IsPlistVectorRep, R, row ) );
>        check( ForAll( [ Last( P ), Matrix( Last( G ), P[1] ),
>                         NewMatrix( IsPackedMatrixRep, R, d[2], rows ) ],
>                       M -> Unpack( M ) = L and IsPackedMatrixRep( M )
>                            and [ NrRows( M ), NrCols( M ) ] = d
>                            and IsIdenticalObj( BaseDomain( M ), R ) ),
>               "constructing a matrix" );
>        check( Matrix( Last( P ), G[1] ) = Last( G ), "converting a matrix" );
>        check( Vector( Last( gv ), pv[1] ) = Last( pv ) and
>               Vector( Last( pv ), gv[1] ) = Last( gv ) and
>               Length( Last( pv ) ) = d[2], "converting a vector" );
>        for f in operations do
>          check( value( f( Last( P ), Last( pv ) ) )
>                 = value( f( Last( G ), Last( gv ) ) ), f );
>        od;
>      od;
>      for i in [ 1 .. Length( P ) ] do
>        check( IsOne( P[i] ) = IsOne( G[i] ) and IsZero( P[i] ) = IsZero( G[i] ),
>               "IsOne or IsZero" );
>        for j in [ 1 .. Length( P ) ] do
>          check( ( P[i] = P[j] ) = ( G[i] = G[j] ) and
>                 ( pv[i] = pv[j] ) = ( gv[i] = gv[j] ), "=" );
>          # IsGenericMatrixRep cannot tell matrices without rows apart
>          check( NrRows( P[i] ) + NrRows( P[j] ) = 0 or
>                 ( P[i] < P[j] ) = ( G[i] < G[j] ), "< for matrices" );
>          check( ( pv[i] < pv[j] ) = ( gv[i] < gv[j] ), "< for vectors" );
>        od;
>      od;
>      # entries, and that copies are independent
>      for i in [ 1 .. 20 ] do
>        x := Random( R );
>        j := [ Random( 1, 5 ), Random( 1, 9 ) ];
>        L := ShallowCopy( Last( P ) );
>        Last( P )[j[1],j[2]] := x;
>        Last( G )[j[1],j[2]] := x;
>        check( Last( P )[j[1],j[2]] = x and
>               Unpack( Last( P ) ) = Unpack( Last( G ) ), "M[i,j]:=" );
>        check( ( L = Last( P ) ) = ( L[j[1],j[2]] = x ), "ShallowCopy" );
>        L := ShallowCopy( Last( pv ) );
>        Last( pv )[j[2]] := x;
>        Last( gv )[j[2]] := x;
>        check( Last( pv )[j[2]] = x and
>               Unpack( Last( pv ) ) = Unpack( Last( gv ) ), "v[i]:=" );
>        check( ( L = Last( pv ) ) = ( L[j[2]] = x ), "ShallowCopy" );
>      od;
>    end;;
gap> TestPacked( GF(2) );
gap> TestPacked( GF(3) );
gap> TestPacked( GF(251) );
gap> TestPacked( GF(257) );
gap> TestPacked( GF(65521) );
gap> TestPacked( GF(65537) );
gap> TestPacked( GF(4294967291) );
gap> TestPacked( Integers mod 5 );
gap> TestPacked( Integers mod 6 );
gap> TestPacked( Integers mod 256 );
gap> TestPacked( Integers mod 257 );
gap> TestPacked( Integers mod 2^32 );

# 1, 2 or 4 bytes per entry
gap> List( [ 251, 256, 257, 65521, 65536, 65537, 2^32 ], n -> MemoryUsage(
>      ZeroMatrix( IsPackedMatrixRep, Integers mod n, 10, 80 ) ) - MemoryUsage(
>      ZeroMatrix( IsPackedMatrixRep, Integers mod n, 10, 0 ) ) );
[ 800, 800, 1600, 1600, 1600, 3200, 3200 ]

#
# Attributes and printing
#
gap> M := Matrix( IsPackedMatrixRep, GF(7), [ [ 1, 2 ], [ 3, 4 ] ] * Z(7)^0 );
<2x2 packed matrix over GF(7)>
gap> [ ConstructingFilter( M ), CompatibleVectorFilter( M ) ];
[ <Representation "IsPackedMatrixRep">, <Representation "IsPackedVectorRep"> ]
gap> Print( M, "\n" );
NewMatrix(IsPackedMatrixRep,GF(7),2,[ [ Z(7)^0, Z(7)^2 ], [ Z(7), Z(7)^4 ] ])
gap> EvalString( String( M ) ) = M;
true
gap> Display( Immutable( M ) );
<immutable 2x2 packed matrix over GF(7):
[[ Z(7)^0, Z(7)^2 ]
 [ Z(7), Z(7)^4 ]
]>
gap> v := Vector( IsPackedVectorRep, Integers mod 6, [ ZmodnZObj( 5, 6 ) ] );
<packed vector over (Integers mod 6) of length 1>
gap> Immutable( v );
<immutable packed vector over (Integers mod 6) of length 1>
gap> ConstructingFilter( v );
<Representation "IsPackedVectorRep">
gap> Print( v, "\n" );
NewVector(IsPackedVectorRep,(Integers mod 6),[ ZmodnZObj( 5, 6 ) ])
gap> EvalString( String( v ) ) = v;
true
gap> Display( v );
<a packed vector over (Integers mod 6):
[ ZmodnZObj( 5, 6 ) ]
>
gap> NewZeroMatrix( IsPackedMatrixRep, GF(7), 0, 3 );
<0x3 packed matrix over GF(7)>

#
# Base domains
#
gap> ZeroMatrix( IsPackedMatrixRep, GF(9), 1, 1 );
Error, packed matrices over GF(q) are not yet supported if q is not a prime
gap> ZeroMatrix( IsPackedMatrixRep, Integers, 1, 1 );
Error, the base domain of a packed matrix must be GF(p) or Integers mod n
gap> ZeroVector( IsPackedVectorRep, GF(2^32+15), 1 );
Error, the base domain of a packed matrix must have at most 2^32 elements

# GF(7) and Integers mod 7 are equal, but not identical
gap> N := Matrix( IsPackedMatrixRep, Integers mod 7, M );;
gap> Unpack( M ) = Unpack( N ) and M <> N;
true
gap> M < N;
Error, <a> and <b> must have the same base domain
gap> N := ChangedBaseDomain( Immutable( M ), Integers mod 7 );
<immutable 2x2 packed matrix over GF(7)>
gap> IsIdenticalObj( BaseDomain( N ), Integers mod 7 );
true
gap> ChangedBaseDomain( ZeroVector( 2, M ), GF(2) );
Error, the elements in <list> must lie in <basedomain>

#
# Entries and dimensions
#
gap> M[1,1] := Z(49)^8;; M[1,1];  # written over a larger field
Z(7)
gap> M[1,2] := Z(7,9)^((7^9-1)/6);; M[1,2];
Z(7)
gap> M[1,1] := Z(49);
Error, the entry Z(7^2) must lie in the base domain GF(7)
gap> M[1,1] := 1;
Error, the entry 1 must lie in the base domain GF(7)
gap> Matrix( IsPackedMatrixRep, GF(7), [ [ Z(5) ] ] );
Error, the entry Z(5) must lie in the base domain GF(7)
gap> v[1] := ZmodnZObj( 1, 4 );
Error, the entry ZmodnZObj( 1, 4 ) must lie in the base domain (Integers mod 
6)
gap> v[1] := Objectify( TypeObj( ZmodnZObj( 1, 6 ) ), [] );
Error, PosObj Element: <PosObj>![1] must have an assigned value
gap> M[3,1];
Error, <row> must be an integer in [1..2]
gap> M[1,3] := Z(7);
Error, <col> must be an integer in [1..2]
gap> v[2];
Error, <pos> must be an integer in [1..1]
gap> v[2] := ZmodnZObj( 1, 6 );
Error, <pos> must be an integer in [1..1]
gap> M[1];
Error, row access unsupported; use M[i,j] or RowsOfMatrix(M)
gap> Matrix( IsPackedMatrixRep, GF(7), [ [ Z(7) ], [ Z(7), Z(7) ] ] );
Error, row 2 must have length 1
gap> NewMatrix( IsPackedMatrixRep, GF(7), 2, [ Z(7), Z(7), Z(7) ] );
Error, the length of <list> must be a multiple of <ncols>
gap> NewMatrix( IsPackedMatrixRep, GF(7), 1, [ Z(7), Z(7) ] );
<2x1 packed matrix over GF(7)>
gap> NewZeroMatrix( IsPackedMatrixRep, GF(7), -1, 1 );
Error, PACKMAT_NEW: <nrows> must be a non-negative small integer (not the inte\
ger -1)
gap> NewZeroVector( IsPackedVectorRep, GF(7), -1 );
Error, PACKMAT_NEW: <ncols> must be a non-negative small integer (not the inte\
ger -1)
gap> NewZeroMatrix( IsPackedMatrixRep, GF(7), 2^27, 2^27 );
Error, a packed matrix with 134217728 rows and 134217728 columns is too large

# the kernel functions check the representation
gap> PACKMAT_ELM_MAT( v, 1, 1 );
Error, PACKMAT_ELM_MAT: <mat> must be a packed matrix (not a data object)
gap> PACKMAT_ELM_VEC( M, 1 );
Error, PACKMAT_ELM_VEC: <vec> must be a packed vector (not a data object)
gap> PACKMAT_EQ( M, [] );
Error, PACKMAT_EQ: <obj> must be a packed matrix or vector (not an empty plain\
 list)

#
# Arithmetic in IsGenericMatrixRep
#
gap> M := Matrix( IsPackedMatrixRep, GF(7), [ [ 1, 2 ], [ 3, 4 ] ] * Z(7)^0 );;
gap> Unpack( M * Z(7) ) = Unpack( M ) * Z(7) and Z(7) * M = M * Z(7);
true
gap> Inverse( ZeroMatrix( 2, 2, M ) );
fail
gap> M + ZeroMatrix( 3, 3, M );
Error, <a> and <b> are not compatible
gap> M * ZeroVector( 3, M );
Error, <M> and <v> are not compatible
gap> M + ChangedBaseDomain( M, Integers mod 7 );
Error, <a> and <b> are not compatible
gap> v := Vector( IsPackedVectorRep, GF(7), [ 0, 0, 3 ] * Z(7)^0 );;
gap> [ PositionNonZero( v ), PositionNonZero( v, 3 ), PositionNonZero( ZeroVector( 0, v ) ) ];
[ 3, 4, 1 ]

# compressed matrices as input
gap> N := Matrix( IsPackedMatrixRep, GF(7), ImmutableMatrix( GF(7), Unpack( M ) ) );;
gap> N = M and IsMutable( N );
true
gap> Matrix( IsPackedMatrixRep, GF(2), ImmutableMatrix( GF(2), IdentityMat( 9, GF(2) ) ) )
>    = IdentityMatrix( IsPackedMatrixRep, GF(2), 9 );
true

#
# Mutability; known properties survive Immutable, but not a mutable copy
#
gap> M := IdentityMatrix( IsPackedMatrixRep, GF(5), 2 );;
gap> SetIsDiagonalMatrix( M, true );
gap> N := Immutable( M );
<immutable 2x2 packed matrix over GF(5)>
gap> HasIsDiagonalMatrix( N ) and N = M and IsIdenticalObj( BaseDomain( N ), GF(5) );
true
gap> HasIsDiagonalMatrix( ShallowCopy( N ) ) or HasIsDiagonalMatrix( MutableCopyMatrix( N ) );
false
gap> [ MutableCopyMatrix( N ), ShallowCopy( Immutable( ZeroVector( 2, N ) ) ) ];
[ <2x2 packed matrix over GF(5)>, <packed vector over GF(5) of length 2> ]
gap> N[1,1] := Z(5);
Error, Matrix Assignment: <mat> must be a mutable matrix (not a data object)
gap> v := MakeImmutable( v );;
gap> IsMutable( v );
false
gap> v[1] := ZmodnZObj( 1, 6 );
Error, no method found! For debugging hints type ?Recovery from NoMethodFound
Error, no 1st choice method found for `[]:=' on 3 arguments

#
gap> STOP_TEST( "matobjpacked.tst" );
