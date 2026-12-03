#@local rs, rings, Check, Worst
gap> START_TEST( "matobjpackedlanes.tst" );
gap> ReadGapRoot( "tst/testinstall/MatrixObj/testpacked.g" );
gap> ReadGapRoot( "tst/testinstall/MatrixObj/testpackedops.g" );

#
# M8 and M16 multiply in SIMD lanes of 16 bits (M8, n <= 64), 32 bits
# (other M8; M16, n <= 16384) or 64 bits (other M16), with panels of 1024,
# 512 or 256 rows and 32, 16 or 8 columns at a time. Products and v * M at
# those edges, against plain lists.
#
gap> rs := RandomSource( IsMersenneTwister, 1 );;
gap> rings := [ GF(7), Integers mod 64, Integers mod 65, GF(251),
>    Integers mod 256, GF(4093), GF(16411), GF(65521), Integers mod 65536 ];;
gap> Check := function( R, m, k, n )
>   local L, K, want, P, Q, X;
>   L := List( [ 1 .. m ], i -> PackedTestList( rs, R, k ) );
>   K := List( [ 1 .. k ], i -> PackedTestList( rs, R, n ) );
>   want := L * K;
>   P := Matrix( IsPackedMatrixRep, R, L, k );
>   Q := Matrix( IsPackedMatrixRep, R, K, n );
>   X := P * Q;
>   if Unpack( X ) <> want or not PackedOpsClean( X ) then
>     return PackedTestFail( R, " product ", [ m, k, n ] );
>   fi;
>   X := Vector( IsPackedVectorRep, R, L[1] ) * Q;
>   if Unpack( X ) <> want[1] or not PackedOpsClean( X ) then
>     return PackedTestFail( R, " v * M ", [ k, n ] );
>   fi;
>   return true;
> end;;
gap> ForAll( rings, R -> ForAll( [ [ 5, 1025, 33 ], [ 9, 513, 17 ],
>        [ 6, 257, 9 ], [ 4, 40, 130 ], [ 7, 3, 300 ], [ 300, 3, 7 ] ],
>        s -> Check( R, s[1], s[2], s[3] ) ) );
true

# all entries -1: every entry of the product is k, the largest sums
gap> Worst := function( R, m, k, n )
>   local P, Q, X, v;
>   P := Matrix( IsPackedMatrixRep, R, ListWithIdenticalEntries( m,
>          ListWithIdenticalEntries( k, -One( R ) ) ), k );
>   Q := Matrix( IsPackedMatrixRep, R, ListWithIdenticalEntries( k,
>          ListWithIdenticalEntries( n, -One( R ) ) ), n );
>   X := P * Q;
>   v := Vector( IsPackedVectorRep, R, ListWithIdenticalEntries( k,
>          -One( R ) ) ) * Q;
>   return ForAll( Unpack( X ), r -> ForAll( r, x -> x = k * One( R ) ) )
>          and ForAll( Unpack( v ), x -> x = k * One( R ) )
>          and PackedOpsClean( X ) and PackedOpsClean( v );
> end;;
gap> ForAll( rings, R -> ForAll( [ [ 5, 1100, 40 ], [ 4, 2100, 9 ] ],
>                                s -> Worst( R, s[1], s[2], s[3] ) ) );
true

#
gap> STOP_TEST( "matobjpackedlanes.tst" );
