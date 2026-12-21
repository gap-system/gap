#@local rings, shapes, randomRow, randomMat, check, R, M, N, v
#@local TestEntries, TestOrder, TestArithmetic
gap> START_TEST( "matobjpacked.tst" );

#
gap> rings := [ GF(2), GF(3), GF(251), GF(257), GF(65521), GF(65537),
>      GF(4294967291), Integers mod 5, Integers mod 6, Integers mod 256,
>      Integers mod 257, Integers mod 2^32 ];;
gap> shapes := Cartesian( [ 0 .. 3 ], [ 0 .. 3 ] );;

# many entries are 0, 1 or -1, so that equal beginnings are common
gap> randomRow := { R, n } -> List( [ 1 .. n ],
>      i -> Random( [ Zero( R ), One( R ), -One( R ), Random( R ) ] ) );;
gap> randomMat := { R, m, n } -> List( [ 1 .. m ], i -> randomRow( R, n ) );;
gap> check := function( ok, what, R )
>      if not ok then Error( what, " fails over ", R ); fi;
>    end;;

#
# Create, unpack, convert, copy, change entries
#
gap> TestEntries := function( R )
>      local d, L, M, G, copy, i, j, l, v;
>      for d in Concatenation( shapes, [ [ 5, 9 ] ] ) do
>        L := randomMat( R, d[1], d[2] );
>        M := NewMatrix( IsPackedMatrixRep, R, d[2], L );
>        check( [ NrRows( M ), NrCols( M ) ] = d and Unpack( M ) = L and
>               IsIdenticalObj( BaseDomain( M ), R ), "NewMatrix", R );
>        G := NewMatrix( IsGenericMatrixRep, R, d[2], L );
>        check( Matrix( G, M ) = M and Matrix( M, G ) = G, "Matrix", R );
>        copy := ShallowCopy( M );
>        G := List( L, ShallowCopy );
>        for i in [ 1 .. d[1] ] do for j in [ 1 .. d[2] ] do
>          G[i][j] := Random( R );
>          M[i,j] := G[i][j];
>          check( M[i,j] = G[i][j], "M[i,j]", R );
>        od; od;
>        check( Unpack( M ) = G, "M[i,j]:=", R );
>        check( Unpack( copy ) = L, "ShallowCopy", R );
>        l := randomRow( R, d[2] );
>        v := NewVector( IsPackedVectorRep, R, l );
>        check( Length( v ) = d[2] and Unpack( v ) = l and
>               IsIdenticalObj( BaseDomain( v ), R ), "NewVector", R );
>        copy := ShallowCopy( v );
>        for i in [ 1 .. d[2] ] do
>          v[i] := v[i] + One( R );
>        od;
>        check( Unpack( v ) = List( l, x -> x + One( R ) ), "v[i]:=", R );
>        check( Unpack( copy ) = l, "ShallowCopy", R );
>      od;
>    end;;
gap> Perform( rings, TestEntries );

#
# = and <, for all pairs of shapes, as for lists of rows. Matrices without
# rows are ordered by their number of columns.
#
gap> TestOrder := function( R )
>      local mats, vecs, a, b;
>      mats := List( Concatenation( shapes, shapes, shapes ), d -> NewMatrix(
>                      IsPackedMatrixRep, R, d[2], randomMat( R, d[1], d[2] ) ) );
>      for a in mats do for b in mats do
>        check( ( a = b ) = ( Unpack( a ) = Unpack( b ) and
>                             NrCols( a ) = NrCols( b ) ), "=", R );
>        check( ( a < b ) = ( Unpack( a ) < Unpack( b ) or
>                   Unpack( a ) = Unpack( b ) and NrCols( a ) < NrCols( b ) ),
>               "<", R );
>      od; od;
>      vecs := List( [ 0 .. 20 ], i -> NewVector( IsPackedVectorRep, R,
>                                        randomRow( R, i mod 4 ) ) );
>      for a in vecs do for b in vecs do
>        check( ( a = b ) = ( Unpack( a ) = Unpack( b ) ), "= for vectors", R );
>        check( ( a < b ) = ( Unpack( a ) < Unpack( b ) ), "< for vectors", R );
>      od; od;
>    end;;
gap> Perform( rings, TestOrder );

#
# Arithmetic, compared with the definitions on plain lists
#
gap> TestArithmetic := function( R )
>      local mat, vec, dot, column, d, n, A, B, C, u, w, M, N, inv;
>      mat := { L, ncols } -> NewMatrix( IsPackedMatrixRep, R, ncols, L );
>      vec := l -> NewVector( IsPackedVectorRep, R, l );
>      dot := { u, w } -> Sum( [ 1 .. Length( u ) ], i -> u[i] * w[i], Zero( R ) );
>      column := { L, j } -> List( L, row -> row[j] );
>      for d in shapes do for n in [ 0 .. 3 ] do
>        A := randomMat( R, d[1], d[2] );  B := randomMat( R, d[1], d[2] );
>        C := randomMat( R, d[2], n );
>        u := randomRow( R, d[2] );        w := randomRow( R, d[2] );
>        M := mat( A, d[2] );              N := mat( C, n );
>        check( M + mat( B, d[2] ) = mat( List( [ 1 .. d[1] ],
>                 i -> List( [ 1 .. d[2] ], j -> A[i][j] + B[i][j] ) ), d[2] ),
>               "M + N", R );
>        check( M - mat( B, d[2] ) = M + -mat( B, d[2] ), "M - N", R );
>        check( -M = mat( List( A, row -> List( row, x -> -x ) ), d[2] ), "-M", R );
>        check( M * N = mat( List( A, row -> List( [ 1 .. n ],
>                 j -> dot( row, column( C, j ) ) ) ), n ), "M * N", R );
>        check( vec( u ) * N = vec( List( [ 1 .. n ],
>                 j -> dot( u, column( C, j ) ) ) ), "v * M", R );
>        check( M * vec( u ) = vec( List( A, row -> dot( row, u ) ) ), "M * v", R );
>        check( vec( u ) + vec( w ) = vec( List( [ 1 .. d[2] ], i -> u[i] + w[i] ) )
>               and vec( u ) - vec( w ) = vec( List( [ 1 .. d[2] ], i -> u[i] - w[i] ) ),
>               "v + w or v - w", R );
>        check( TransposedMat( M ) = mat( List( [ 1 .. d[2] ],
>                 j -> column( A, j ) ), d[1] ), "TransposedMat", R );
>      od; od;
>      if IsField( R ) then
>        for n in [ 0, 1, 1, 2, 2, 2, 3, 3, 3 ] do
>          A := randomMat( R, n, n );
>          inv := Inverse( mat( A, n ) );
>          if inv = fail then
>            check( IsZero( DeterminantMat( A ) ), "fail as inverse", R );
>          else
>            check( IsOne( mat( A, n ) * inv ), "Inverse", R );
>          fi;
>        od;
>      fi;
>    end;;
gap> Perform( rings, TestArithmetic );

# operands that do not fit together
gap> M := Matrix( IsPackedMatrixRep, GF(7), [ [ 1, 2 ], [ 3, 4 ] ] * Z(7)^0 );
<2x2 packed matrix over GF(7)>
gap> M + ZeroMatrix( 3, 3, M );
Error, <a> and <b> are not compatible
gap> M * ZeroVector( 3, M );
Error, <M> and <v> are not compatible
gap> ZeroVector( 3, M ) * M;
Error, <v> and <M> are not compatible
gap> ZeroVector( 2, M ) + ZeroVector( IsPackedVectorRep, Integers mod 7, 2 );
Error, <a> and <b> are not compatible
gap> ZeroVector( 2, M ) - ZeroVector( IsPackedVectorRep, Integers mod 7, 2 );
Error, <a> and <b> are not compatible

# other operations computed in another representation
gap> Unpack( M * Z(7) ) = Unpack( M ) * Z(7) and Z(7) * M = M * Z(7);
true
gap> ExtractSubMatrix( M, [], [ 1, 2 ] );
<0x2 packed matrix over GF(7)>
gap> v := Vector( IsPackedVectorRep, GF(7), [ 0, 0, 3 ] * Z(7)^0 );;
gap> [ PositionNonZero( v ), PositionNonZero( v, 3 ), PositionNonZero( ZeroVector( 0, v ) ) ];
[ 3, 4, 1 ]

# 1, 2 or 4 bytes per entry
gap> List( [ 251, 256, 257, 65521, 65536, 65537, 2^32 ], n -> MemoryUsage(
>      ZeroMatrix( IsPackedMatrixRep, Integers mod n, 10, 80 ) ) - MemoryUsage(
>      ZeroMatrix( IsPackedMatrixRep, Integers mod n, 10, 0 ) ) );
[ 800, 800, 1600, 1600, 1600, 3200, 3200 ]

#
# Attributes and printing
#
gap> [ ConstructingFilter( M ), CompatibleVectorFilter( M ), ConstructingFilter( v ) ]
>    = [ IsPackedMatrixRep, IsPackedVectorRep, IsPackedVectorRep ];
true
gap> EvalString( String( M ) ) = M and EvalString( String( v ) ) = v;
true
gap> Display( Immutable( M ) );
<immutable 2x2 packed matrix over GF(7):
[[ Z(7)^0, Z(7)^2 ]
 [ Z(7), Z(7)^4 ]
]>
gap> v := Vector( IsPackedVectorRep, Integers mod 6, [ ZmodnZObj( 5, 6 ) ] );
<packed vector over (Integers mod 6) of length 1>
gap> Display( Immutable( v ) );
<immutable packed vector over (Integers mod 6) of length 1:
[ ZmodnZObj(5,6) ]
>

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
gap> N := ChangedBaseDomain( Immutable( M ), Integers mod 7 );
<immutable 2x2 packed matrix over GF(7)>
gap> IsIdenticalObj( BaseDomain( N ), Integers mod 7 ) and Unpack( M ) = Unpack( N );
true
gap> ChangedBaseDomain( Immutable( ZeroVector( 2, M ) ), Integers mod 7 );
<immutable packed vector over GF(7) of length 2>
gap> M = N;
false
gap> M < N;
Error, <a> and <b> must have the same base domain

#
# Entries and dimensions
#
gap> M[1,1] := Z(49)^8;; M[1,1];  # written over a larger field
Z(7)
gap> M[1,2] := Z(7,9)^((7^9-1)/6);; M[1,2];
Z(7)
gap> M[1,1] := Z(49);
Error, the entry Z(7^2) must lie in the base domain GF(7)
gap> Matrix( IsPackedMatrixRep, GF(7), [ [ 1 ] ] );
Error, the entry 1 must lie in the base domain GF(7)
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
gap> Unpack( NewMatrix( IsPackedMatrixRep, GF(7), 1, [ Z(7), Z(7) ] ) );
[ [ Z(7) ], [ Z(7) ] ]
gap> NewZeroMatrix( IsPackedMatrixRep, GF(7), -1, 1 );
Error, PACKMAT_NEW: <nrows> must be a non-negative small integer (not the inte\
ger -1)
gap> NewZeroMatrix( IsPackedMatrixRep, GF(7), 2^27, 2^27 );
Error, a packed matrix with 134217728 rows and 134217728 columns is too large
#@if GAPInfo.BytesPerVariable = 8
gap> NewZeroMatrix( IsPackedMatrixRep, GF(7), 2^32, 0 );
Error, a packed matrix with 4294967296 rows and 0 columns is too large
#@fi

# compressed matrices and rows in other representations as input
gap> N := IdentityMatrix( IsPackedMatrixRep, GF(2), 9 );;
gap> N = Matrix( IsPackedMatrixRep, GF(2), ImmutableMatrix( GF(2), Unpack( N ) ) )
>    and N = Matrix( RowsOfMatrix( N ), N );
true

# the kernel functions check the representation
gap> PACKMAT_ELM_MAT( v, 1, 1 );
Error, PACKMAT_ELM_MAT: <mat> must be a packed matrix (not a data object)
gap> PACKMAT_ELM_VEC( M, 1 );
Error, PACKMAT_ELM_VEC: <vec> must be a packed vector (not a data object)
gap> PACKMAT_EQ( M, [] );
Error, PACKMAT_EQ: <obj> must be a packed matrix or vector (not an empty plain\
 list)

#
# Mutability; known properties survive Immutable, but not a mutable copy
#
gap> M := IdentityMatrix( IsPackedMatrixRep, GF(5), 2 );;
gap> SetIsDiagonalMatrix( M, true );
gap> N := Immutable( M );
<immutable 2x2 packed matrix over GF(5)>
gap> HasIsDiagonalMatrix( N ) and N = M and IsIdenticalObj( BaseDomain( N ), GF(5) );
true
gap> M := MutableCopyMatrix( N );;
gap> HasIsDiagonalMatrix( M ) or HasIsDiagonalMatrix( ShallowCopy( N ) );
false
gap> List( [ N + N, N + M, N * N, ShallowCopy( Immutable( v ) ) ], IsMutable );
[ false, true, false, true ]
gap> N[1,1] := Z(5);
Error, Matrix Assignment: <mat> must be a mutable matrix (not a data object)
gap> MakeImmutable( v )[1] := ZmodnZObj( 1, 6 );
Error, no method found! For debugging hints type ?Recovery from NoMethodFound
Error, no 1st choice method found for `[]:=' on 3 arguments

#
gap> STOP_TEST( "matobjpacked.tst" );
