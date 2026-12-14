#@local rs, rings, shapes, Check, Worst, MulAlloc, P, Q, v, GcInside, want, s, R
gap> START_TEST( "matobjpackedm64mul.tst" );
gap> ReadGapRoot( "tst/testinstall/MatrixObj/testpacked.g" );
gap> ReadGapRoot( "tst/testinstall/MatrixObj/testpackedops.g" );

#
# Products over the residue kinds, which reduce sums of products once per
# block and copy panels of the right factor into scratch from m, n >= 4
# and m*k*n >= 2^15 on, against plain lists. The rings: those of
# matobjpackedops.tst but GF(2), a field per kind of sum (one word, sums
# and high halves, Winograd's inner product, three words), Z/nZ at the
# edges between the kinds of sums, and a ring per cell width (8, 16, 32
# and 64 bits) at its top.
#
gap> rs := RandomSource( IsMersenneTwister, 1 );;
gap> rings := [ GF(3), GF(5), GF(7), GF(257), GF(65521), GF(NextPrimeInt(2^31)),
>    GF(NextPrimeInt(2^61)), GF(NextPrimeInt(2^63)), GF(2^64 - 59),
>    Integers mod 6, Integers mod (2^64 - 1), Integers mod 2^28,
>    Integers mod (2^28 + 1), Integers mod 2^32, Integers mod (2^32 + 1),
>    Integers mod 4611686018427387902, Integers mod (2^63 - 1),
>    Integers mod 2^63, GF(251), Integers mod 256, Integers mod 65536 ];;
gap> Check := function( R, m, k, n )
>   local L, K, want, mut, a, b, X, P, Q;
>   L := List( [ 1 .. m ], i -> PackedTestList( rs, R, k ) );
>   K := List( [ 1 .. k ], i -> PackedTestList( rs, R, n ) );
>   want := L * K;
>   P := Matrix( IsPackedMatrixRep, R, L, k );
>   Q := Matrix( IsPackedMatrixRep, R, K, n );
>   for mut in Tuples( [ true, false ], 2 ) do
>     a := P; b := Q;
>     if not mut[1] then a := Immutable( P ); fi;
>     if not mut[2] then b := Immutable( Q ); fi;
>     X := a * b;
>     if Unpack( X ) <> want or NrRows( X ) <> m or NrCols( X ) <> n or
>        IsMutable( X ) <> ( mut[1] or mut[2] ) or not PackedOpsClean( X ) then
>       return PackedTestFail( R, " product ", [ m, k, n ], " ", mut );
>     fi;
>   od;
>   return Unpack( P ) = L and Unpack( Q ) = K;
> end;;

# both sides of 2^15, KC = 256 rows and NC = 124 columns of a panel, two
# panels down, MR = 2 .. 4 rows of a micro-kernel, one row; narrow factors
# and products whose rows share words, blocked or not
gap> shapes := [ [ 4, 64, 127 ], [ 4, 64, 128 ], [ 5, 256, 30 ],
>    [ 5, 257, 30 ], [ 7, 40, 125 ], [ 9, 513, 9 ], [ 1, 200, 160 ],
>    [ 300, 3, 130 ], [ 130, 40, 3 ], [ 200, 41, 4 ] ];;
gap> ForAll( rings, R -> ForAll( shapes, s -> Check( R, s[1], s[2], s[3] ) ) );
true

# all entries -1: every entry of the product is k, the largest sums
gap> Worst := function( R, m, k, n )
>   local P, Q, X;
>   P := Matrix( IsPackedMatrixRep, R, ListWithIdenticalEntries( m,
>          ListWithIdenticalEntries( k, -One( R ) ) ), k );
>   Q := Matrix( IsPackedMatrixRep, R, ListWithIdenticalEntries( k,
>          ListWithIdenticalEntries( n, -One( R ) ) ), n );
>   X := P * Q;
>   return ForAll( Unpack( X ), r -> ForAll( r, x -> x = k * One( R ) ) )
>          and PackedOpsClean( X );
> end;;
gap> ForAll( rings, R -> ForAll( [ [ 5, 600, 30 ], [ 1, 600, 9 ],
>                                  [ 300, 600, 3 ] ],
>                                s -> Worst( R, s[1], s[2], s[3] ) ) );
true

# vectors: v * M reads M in place, M * v is a product with one column
gap> ForAll( rings, function( R )
>      local L, l, P, v;
>      L := List( [ 1 .. 120 ], i -> PackedTestList( rs, R, 70 ) );
>      l := PackedTestList( rs, R, 120 );
>      P := Matrix( IsPackedMatrixRep, R, L, 70 );
>      v := Vector( IsPackedVectorRep, R, l );
>      return Unpack( v * P ) = l * L and
>             Unpack( P * Vector( IsPackedVectorRep, R, l{[ 1 .. 70 ]} ) )
>               = L * l{[ 1 .. 70 ]};
>    end );
true

#
# Scratch: none for small products, few rows or columns, or vectors; a
# panel of at most 256 x 124 entries otherwise, of 32-bit cells for
# n <= 2^32, with a row of pair sums for 2^32 < n < 2^63. GF(7) (PK) takes
# M8's panel of bytes, up to 1024 rows and 128 columns, from 4 rows and
# columns on, and greasing tables of at most 256 KiB for large products.
#
#@if GAPInfo.KernelInfo.GC = "GASMAN"
gap> MulAlloc := function( A, B )
>      local m, X;
>      m := TotalMemoryAllocated();
>      X := A * B;
>      return TotalMemoryAllocated() - m - SIZE_OBJ( X );
>    end;;
gap> R := GF(NextPrimeInt(2^61));;
gap> P := RandomMatrix( IsPackedMatrixRep, R, 20, 20 );;
gap> MulAlloc( P, P );
0
gap> P := RandomMatrix( IsPackedMatrixRep, R, 1, 1000 );;
gap> Q := RandomMatrix( IsPackedMatrixRep, R, 1000, 1000 );;
gap> MulAlloc( P, Q );
0
gap> v := Vector( IsPackedVectorRep, R, List( [ 1 .. 1000 ], i -> Random( rs, R ) ) );;
gap> MulAlloc( v, Q );
0
gap> MulAlloc( Q, TransposedMat( P ) );
0
gap> MulAlloc( Q, Q ) - 257 * 124 * 8;
8
gap> P := RandomMatrix( IsPackedMatrixRep, GF(7), 3, 64 );;
gap> Q := RandomMatrix( IsPackedMatrixRep, GF(7), 64, 127 );;
gap> MulAlloc( P, Q );
0
gap> P := RandomMatrix( IsPackedMatrixRep, GF(7), 4, 64 );;
gap> MulAlloc( P, Q ) - 64 * 128;
8
gap> Q := RandomMatrix( IsPackedMatrixRep, GF(7), 64, 128 );;
gap> MulAlloc( P, Q ) - 64 * 128;
8

#
# A collection between the allocations of the scratch and of the result,
# as in matobjpackedgf2mul.tst: fill leaves room for A, B, a dead string of
# gap bytes, the scratch, and the result less gap/2 bytes, so the result
# triggers the collection, which moves A, B and the scratch down by about
# gap bytes. The scratch is smaller than gap, and gap than the result, so a
# panel written through a pointer taken before the collection would land in
# the result.
#
gap> GcInside := function( gap, scratch, want )
>      local A, B, fill, small, gcs, res, l;
>      GASMAN( "collect" );
>      fill := EmptyString( GasmanStatistics().full.freekb * 1024 -
>                           ( SIZE_OBJ( P ) + SIZE_OBJ( Q ) + scratch +
>                             SIZE_OBJ( want ) + QuoInt( gap, 2 ) ) );
>      small := EmptyString( gap );
>      A := MutableCopyMatrix( P );
>      B := MutableCopyMatrix( Q );
>      small := 0;
>      gcs := GasmanStatistics().nfull + GasmanStatistics().npartial;
>      res := A * B;
>      gcs := GasmanStatistics().nfull + GasmanStatistics().npartial - gcs;
>      l := [ ];
>      l[100000] := 1;
>      return [ gcs > 0, Number( l ), res = want ];
>    end;;
gap> ForAll( [ GF(5), GF(7), GF(251), GF(4093), GF(65521), GF(NextPrimeInt(2^31)),
>              GF(NextPrimeInt(2^61)), GF(2^64 - 59) ], function( R )
>      P := RandomMatrix( IsPackedMatrixRep, R, 3000, 20 );
>      Q := RandomMatrix( IsPackedMatrixRep, R, 20, 124 );
>      want := P * Q;
>      s := MulAlloc( P, Q );
>      return s < SIZE_OBJ( want ) / 2 and
>             Collected( List( [ 1 .. 3 ], i -> GcInside(
>               QuoInt( s + SIZE_OBJ( want ), 2 ), s, want ) ) ) =
>             [ [ [ true, 1, true ], 3 ] ];
>    end );
true

# GF(3) greases products of rows of more than 32 columns from 24 rows of a
# on, with tables of at most 256 KiB; smaller ones take none
gap> P := RandomMatrix( IsPackedMatrixRep, GF(3), 20, 20 );;
gap> MulAlloc( P, P );
0
gap> P := RandomMatrix( IsPackedMatrixRep, GF(3), 3000, 40 );;
gap> Q := RandomMatrix( IsPackedMatrixRep, GF(3), 40, 124 );;
gap> want := P * Q;; s := MulAlloc( P, Q );;
gap> s = 2 * 4 * 81 * 2 * 8 + 8 and Collected( List( [ 1 .. 3 ], i ->
>      GcInside( QuoInt( s + SIZE_OBJ( want ), 2 ), s, want ) ) ) =
>    [ [ [ true, 1, true ], 3 ] ];
true

# GF(p^e): two planes of the result and the scratch of a product of planes
gap> ForAll( [ GF(8), GF(27), GF(125), GF(1331), GF(65536) ], function( R )
>      P := RandomMatrix( IsPackedMatrixRep, R, 3000, 20 );
>      Q := RandomMatrix( IsPackedMatrixRep, R, 20, 124 );
>      want := P * Q;
>      s := MulAlloc( P, Q );
>      return s < SIZE_OBJ( want ) and
>             Collected( List( [ 1 .. 3 ], i -> GcInside(
>               QuoInt( s + SIZE_OBJ( want ), 2 ), s, want ) ) ) =
>             [ [ [ true, 1, true ], 3 ] ];
>    end );
true
#@fi

#
gap> STOP_TEST( "matobjpackedm64mul.tst" );
