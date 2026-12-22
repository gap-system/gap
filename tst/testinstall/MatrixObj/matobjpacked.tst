#@local rings, shapes, randomRow, randomMat, check, R, M, N, v
#@local TestEntries, TestOrder, TestArithmetic, TestLinear, ops, indexOps, run, w
gap> START_TEST( "matobjpacked.tst" );

#
gap> rings := [ GF(2), GF(3), GF(251), GF(257), GF(65521), GF(65537),
>      GF(4294967291), Integers mod 5, Integers mod 6, Integers mod 256,
>      Integers mod 257, Integers mod 65536, Integers mod 2^32 ];;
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
# Sums, scalar multiples and row operations, compared with the results in
# IsGenericMatrixRep and IsPlistVectorRep
#
gap> ops := [
>      [ "M + N", { M, N, v, w, s } -> M + N ],
>      [ "M - N", { M, N, v, w, s } -> M - N ],
>      [ "M + M", { M, N, v, w, s } -> M + M ],
>      [ "M - M", { M, N, v, w, s } -> M - M ],
>      [ "-M", { M, N, v, w, s } -> -M ],
>      [ "s * M", { M, N, v, w, s } -> s * M ],
>      [ "M * s", { M, N, v, w, s } -> M * s ],
>      [ "M / -1", { M, N, v, w, s } -> M / -1 ],
>      [ "v + w", { M, N, v, w, s } -> v + w ],
>      [ "v - w", { M, N, v, w, s } -> v - w ],
>      [ "-v", { M, N, v, w, s } -> -v ],
>      [ "s * v", { M, N, v, w, s } -> s * v ],
>      [ "v * s", { M, N, v, w, s } -> v * s ],
>      [ "v / -1", { M, N, v, w, s } -> v / -1 ],
>      [ "AddMatrix(M,N)",
>        function( M, N, v, w, s ) AddMatrix( M, N ); end ],
>      [ "AddMatrix(M,N,s)",
>        function( M, N, v, w, s ) AddMatrix( M, N, s ); end ],
>      [ "AddMatrix(M,M,s)",
>        function( M, N, v, w, s ) AddMatrix( M, M, s ); end ],
>      [ "MultMatrixLeft",
>        function( M, N, v, w, s ) MultMatrixLeft( M, s ); end ],
>      [ "MultMatrixRight",
>        function( M, N, v, w, s ) MultMatrixRight( M, s ); end ],
>      [ "AddVector(v,w)",
>        function( M, N, v, w, s ) AddVector( v, w ); end ],
>      [ "AddVector(v,w,s)",
>        function( M, N, v, w, s ) AddVector( v, w, s ); end ],
>      [ "AddVector(v,s,w)",
>        function( M, N, v, w, s ) AddVector( v, s, w ); end ],
>      [ "AddVector(v,v,s)",
>        function( M, N, v, w, s ) AddVector( v, v, s ); end ],
>      [ "MultVectorLeft",
>        function( M, N, v, w, s ) MultVectorLeft( v, s ); end ],
>      [ "MultVectorRight",
>        function( M, N, v, w, s ) MultVectorRight( v, s ); end ],
>      [ "PositionNonZero", { M, N, v, w, s } -> PositionNonZero( v ) ],
>      [ "PositionLastNonZero",
>        { M, N, v, w, s } -> PositionLastNonZero( v ) ],
>    ];;

# rows i and j of M; positions k and l in v or in a row
gap> indexOps := [
>      [ "SwapMatrixRows",
>        function( M, v, w, s, i, j, k, l ) SwapMatrixRows( M, i, j ); end ],
>      [ "MultMatrixRowLeft",
>        function( M, v, w, s, i, j, k, l ) MultMatrixRowLeft( M, i, s ); end ],
>      [ "MultMatrixRowRight",
>        function( M, v, w, s, i, j, k, l ) MultMatrixRowRight( M, i, s ); end ],
>      [ "AddMatrixRowsLeft",
>        function( M, v, w, s, i, j, k, l ) AddMatrixRowsLeft( M, i, j, s ); end ],
>      [ "AddMatrixRowsRight",
>        function( M, v, w, s, i, j, k, l ) AddMatrixRowsRight( M, i, j, s ); end ],
>      [ "PositionNonZeroInRow",
>        { M, v, w, s, i, j, k, l } -> PositionNonZeroInRow( M, i ) ],
>      [ "PositionNonZeroInRow(M,i,k)",
>        { M, v, w, s, i, j, k, l } -> PositionNonZeroInRow( M, i, k ) ],
>      [ "PositionNonZero",
>        { M, v, w, s, i, j, k, l } -> PositionNonZero( v, k ) ],
>      [ "AddVector(v,w,s,k,l)",
>        function( M, v, w, s, i, j, k, l ) AddVector( v, w, s, k, l ); end ],
>      [ "AddVector(v,s,w,k,l)",
>        function( M, v, w, s, i, j, k, l ) AddVector( v, s, w, k, l ); end ],
>      [ "MultVectorLeft",
>        function( M, v, w, s, i, j, k, l ) MultVectorLeft( v, s, k, l ); end ],
>      [ "MultVectorRight",
>        function( M, v, w, s, i, j, k, l ) MultVectorRight( v, s, k, l ); end ],
>    ];;

# Return the result of an operation, if any, and its arguments afterwards
gap> run := function( op, args )
>      args := List( args, function( x )
>          if IsMatrixObj( x ) or IsVectorObj( x ) then x := ShallowCopy( x ); fi;
>          return x;
>        end );
>      return List( Concatenation( CallFuncListWrap( op, args ), args ), function( x )
>          if IsMatrixObj( x ) or IsVectorObj( x ) then x := Unpack( x ); fi;
>          return x;
>        end );
>    end;;
gap> TestLinear := function( R )
>      local scalars, d, entries, mats, vecs, A, B, a, b, args, op;
>      scalars := [ 0, 1, -1, 10^20, -7^30, -One( R ), Random( R ), Random( R ) ];
>      for d in [ [ 1, 0 ], [ 1, 1 ], [ 2, 3 ], [ 7, 2 ], [ 3, 70 ] ] do
>        for entries in [ [ Random( R ), Random( R ), One( R ) ], [ -One( R ) ],
>                         [ Zero( R ), Zero( R ), Zero( R ), One( R ) ] ] do
>          mats := List( [ 1, 2 ], i -> List( [ 1 .. d[1] ],
>                      i -> List( [ 1 .. d[2] ], j -> Random( entries ) ) ) );
>          vecs := List( [ 1, 2 ], i -> List( [ 1 .. d[2] ], j -> Random( entries ) ) );
>          args := List( [ [ IsPackedMatrixRep, IsPackedVectorRep ],
>                          [ IsGenericMatrixRep, IsPlistVectorRep ] ], f ->
>              Concatenation( List( mats, L -> NewMatrix( f[1], R, d[2], L ) ),
>                             List( vecs, l -> NewVector( f[2], R, l ) ) ) );
>          for op in ops do
>            a := Random( scalars );
>            check( run( op[2], Concatenation( args[1], [ a ] ) )
>                 = run( op[2], Concatenation( args[2], [ a ] ) ), op[1], R );
>          od;
>          for op in indexOps do
>            if d[2] = 0 then break; fi;
>            b := Concatenation( [ Random( scalars ) ],
>                   List( [ d[1], d[1], d[2], d[2] ], n -> Random( [ 1 .. n ] ) ) );
>            check( run( op[2], Concatenation( args[1]{ [ 1, 3, 4 ] }, b ) )
>                 = run( op[2], Concatenation( args[2]{ [ 1, 3, 4 ] }, b ) ), op[1], R );
>          od;
>        od;
>      od;
>    end;;
gap> Perform( rings, TestLinear );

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
gap> N := ZeroMatrix( IsPackedMatrixRep, Integers mod 7, 2, 2 );;
gap> v := ZeroVector( 2, M );;  w := ZeroVector( 2, N );;
gap> M + ZeroMatrix( 3, 2, M );
Error, the operands must have the same dimensions
gap> M - ZeroMatrix( 2, 3, M );
Error, the operands must have the same dimensions
gap> AddMatrix( M, ZeroMatrix( 1, 4, M ) );
Error, the operands must have the same dimensions
gap> v + ZeroVector( 3, v );
Error, the operands must have the same dimensions
gap> v - ZeroVector( 0, v );
Error, the operands must have the same dimensions
gap> AddVector( v, ZeroVector( 3, v ) );
Error, the operands must have the same dimensions
gap> AddVector( v, ZeroVector( 3, v ), 1, 1, 2 );
Error, the operands must have the same dimensions
gap> M + N;
Error, the operands must have the same base domain
gap> M - N;
Error, the operands must have the same base domain
gap> AddMatrix( M, N, 1 );
Error, the operands must have the same base domain
gap> v + w;
Error, the operands must have the same base domain
gap> v - w;
Error, the operands must have the same base domain
gap> AddVector( v, 1, w );
Error, the operands must have the same base domain
gap> M * ZeroVector( 3, M );
Error, <M> and <v> are not compatible
gap> ZeroVector( 3, M ) * M;
Error, <v> and <M> are not compatible

# scalars: rational numbers, and elements written over a larger field
gap> ForAll( [ 1/3, 5, -2 - 7 * 10^20, Z(49)^40, Z(7,9)^(5*(7^9-1)/6) ],
>            s -> M * s = M * Z(7)^5 and s * M = M * Z(7)^5 and M / s = M * Z(7) );
true
gap> M * Z(49);
Error, the element Z(7^2) must lie in the base domain GF(7)
gap> M * Z(11);
Error, the element Z(11) must lie in the base domain GF(7)
gap> M * (1/7);
Error, ModRat: for <r>/<s> mod <n>, <s>/gcd(<r>,<s>) and <n> must be coprime
gap> M * E(3);
Error, no method found! For debugging hints type ?Recovery from NoMethodFound
Error, no 1st choice method found for `*' on 2 arguments
gap> M / 0;
Error, the scalar must be invertible
gap> M / Z(49);
Error, the element Z(7^2)^47 must lie in the base domain GF(7)
gap> ZeroVector( IsPackedVectorRep, Integers mod 6, 1 ) / ZmodnZObj( 2, 6 );
Error, the scalar must be invertible
gap> AddMatrix( M, M, 1/7 );
Error, ModRat: for <r>/<s> mod <n>, <s>/gcd(<r>,<s>) and <n> must be coprime
gap> AddMatrixRows( M, 1, 2, fail );
Error, the element fail must lie in the base domain GF(7)
gap> MultVector( v, M );
Error, the element NewMatrix( IsPackedMatrixRep, GF(7), 2, [ [ Z(7)^0, Z(7)^2 \
], [ Z(7), Z(7)^4 ] ] ) must lie in the base domain GF(7)
gap> AddVector( v, Z(49), v );
Error, the element Z(7^2) must lie in the base domain GF(7)

# row numbers and ranges
gap> SwapMatrixRows( M, 1, 3 );
Error, <row2> must be an integer in [1..2]
gap> SwapMatrixRows( M, 0, 1 );
Error, <row1> must be an integer in [1..2]
gap> MultMatrixRow( M, -1, 2 );
Error, <row> must be an integer in [1..2]
gap> AddMatrixRows( M, 3, 1, 2 );
Error, <row1> must be an integer in [1..2]
gap> AddMatrixRows( M, 1, 2^70, 2 );
Error, <row2> must be an integer in [1..2]
gap> PositionNonZeroInRow( M, 3 );
Error, <row> must be an integer in [1..2]
gap> AddVector( v, v, 2, 1, 3 );
Error, <to> must be an integer in [1..2]
gap> MultVector( v, 2, 0, 1 );
Error, <from> must be an integer in [1..2]
gap> MultVector( v, 2, 5, 4 );  AddVector( v, v, 1, 2^70, 1 );  # empty range
gap> List( [ -2^70, -1, 0, 1, 2, 3, 2^70 ], i -> PositionNonZeroInRow( M, 2, i ) );
[ 1, 1, 1, 2, 3, 3, 3 ]
gap> Unpack( M ) = [ [ 1, 2 ], [ 3, 4 ] ] * Z(7)^0;  # nothing has changed
true

# other operations
gap> Unpack( M * Z(7) ) = Unpack( M ) * Z(7) and Z(7) * M = M * Z(7);
true
gap> ExtractSubMatrix( M, [], [ 1, 2 ] );
<0x2 packed matrix over GF(7)>
gap> v := Vector( IsPackedVectorRep, GF(7), [ 0, 0, 3 ] * Z(7)^0 );;
gap> List( [ 0, 2, 3, 5, 2^70 ], from -> PositionNonZero( v, from ) );
[ 3, 3, 4, 4, 4 ]
gap> [ PositionNonZero( ZeroVector( 0, v ) ), PositionNonZero( ZeroVector( 0, v ), 2 ) ];
[ 1, 1 ]
gap> PositionNonZero( v, -1 );
Error, PACKMAT_POS_NONZERO: <from> must be a non-negative integer (not the int\
eger -1)

# matrices without rows
gap> N := ZeroMatrix( 0, 3, M );;
gap> AddMatrix( N, N );  AddMatrix( N, N, 2 );  MultMatrix( N, 2 );
gap> ForAll( [ N + N, N - N, -N, 2 * N, N / 2 ], x -> x = N );
true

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
Error, the element Z(7^2) must lie in the base domain GF(7)
gap> Matrix( IsPackedMatrixRep, GF(7), [ [ 1 ] ] );
Error, the element 1 must lie in the base domain GF(7)
gap> v[1] := ZmodnZObj( 1, 4 );
Error, the element ZmodnZObj( 1, 
4 ) must lie in the base domain (Integers mod 6)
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
gap> PACKMAT_SUM( M, 1, TypeObj( M ) );
Error, PACKMAT_SUM: <obj> must be a packed matrix or vector (not the integer 1\
)
gap> PACKMAT_MULT_SCALAR( [], 1 );
Error, PACKMAT_MULT_SCALAR: <obj> must be a packed matrix or vector (not an em\
pty plain list)
gap> PACKMAT_SWAP_ROWS( v, 1, 1 );
Error, PACKMAT_SWAP_ROWS: <mat> must be a packed matrix (not a data object)
gap> PACKMAT_POS_NONZERO_IN_ROW( M, 1, "a" );
Error, PACKMAT_POS_NONZERO_IN_ROW: <from> must be an integer (not a list (stri\
ng))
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
gap> List( [ M - N, N - M, N - N, M * 2, 2 * N, N / 2, -N, -M ], IsMutable );
[ true, true, false, true, false, false, false, true ]
gap> w := Immutable( v );;
gap> List( [ v + w, w - w, w * 2, v / 5, -w, AdditiveInverseMutable( w ) ], IsMutable );
[ true, false, false, true, false, true ]
gap> ForAny( [ N + N, N - N, -N, 2 * N, N / 2 ], HasIsDiagonalMatrix );
false
gap> N[1,1] := Z(5);
Error, Matrix Assignment: <mat> must be a mutable matrix (not a data object)
gap> MakeImmutable( v )[1] := ZmodnZObj( 1, 6 );
Error, no method found! For debugging hints type ?Recovery from NoMethodFound
Error, no 1st choice method found for `[]:=' on 3 arguments

#
gap> STOP_TEST( "matobjpacked.tst" );
