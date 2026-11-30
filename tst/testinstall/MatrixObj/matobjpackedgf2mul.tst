#@local rs, Check, shapes, s, MulAlloc, P, Q, v, GcInside, want
gap> START_TEST( "matobjpackedgf2mul.tst" );
gap> ReadGapRoot( "tst/testinstall/MatrixObj/testpacked.g" );
gap> ReadGapRoot( "tst/testinstall/MatrixObj/testpackedops.g" );

#
# GF(2) products of packed matrices, which take tables in scratch from
# a few rows on, against compressed matrices and, for small shapes, plain
# lists; all mutabilities
#
gap> rs := RandomSource( IsMersenneTwister, 1 );;
gap> Check := function( m, k, n )
>   local L, K, want, mut, a, b, X, P, Q, C, D;
>   L := List( [ 1 .. m ], i -> PackedTestList( rs, GF(2), k ) );
>   K := List( [ 1 .. k ], i -> PackedTestList( rs, GF(2), n ) );
>   C := PackedTestCompressed( GF(2), L );
>   D := PackedTestCompressed( GF(2), K );
>   want := C * D;
>   if m * k * n <= 20000 and want <> L * K then
>     return PackedTestFail( "compressed and plain differ" );
>   fi;
>   P := Matrix( IsPackedMatrixRep, GF(2), L, k );
>   Q := Matrix( IsPackedMatrixRep, GF(2), K, n );
>   for mut in Tuples( [ true, false ], 2 ) do
>     a := P; b := Q;
>     if not mut[1] then a := Immutable( P ); fi;
>     if not mut[2] then b := Immutable( Q ); fi;
>     X := a * b;
>     if Unpack( X ) <> want or NrRows( X ) <> m or NrCols( X ) <> n or
>        IsMutable( X ) <> ( mut[1] or mut[2] ) or not PackedOpsClean( X ) then
>       return PackedTestFail( "product ", [ m, k, n ], " ", mut );
>     fi;
>   od;
>   return Unpack( P ) = L and Unpack( Q ) = K;
> end;;
gap> shapes := Concatenation(
>   List( [ 2, 3, 7, 8, 9, 15, 16, 17, 31, 32, 33, 64, 65, 129 ],
>         m -> [ m, 100, 100 ] ),
>   List( [ 2, 3, 7, 8, 9, 15, 16, 17, 31, 32, 33, 64, 65, 129 ],
>         m -> [ m, 100, 20 ] ),
>   List( [ 2, 3, 7, 8, 9, 15, 16, 17, 31, 32, 33, 64, 65, 129 ],
>         m -> [ m, 20, 100 ] ),
>   List( [ 1, 20, 33, 63, 64, 65, 127, 128, 129, 200 ],
>         k -> [ 70, k, 70 ] ),
>   List( [ 1, 2, 21, 22, 32, 33, 64, 65, 1023, 1024, 1025, 2049 ],
>         n -> [ 40, 70, n ] ) );;
gap> ForAll( shapes, s -> Check( s[1], s[2], s[3] ) );
true

#
# Scratch: none for small products, and the allocations of a product with
# tables. Kernel functions allocate only the result and the scratch here.
#
#@if GAPInfo.KernelInfo.GC = "GASMAN"
gap> MulAlloc := function( A, B )
>      local m, X;
>      m := TotalMemoryAllocated();
>      X := A * B;
>      return TotalMemoryAllocated() - m - SIZE_OBJ( X );
>    end;;
gap> P := RandomMatrix( IsPackedMatrixRep, GF(2), 8, 8 );;
gap> MulAlloc( P, P );
0
gap> P := RandomMatrix( IsPackedMatrixRep, GF(2), 1, 1000 );;
gap> Q := RandomMatrix( IsPackedMatrixRep, GF(2), 1000, 1000 );;
gap> MulAlloc( P, Q );
0
gap> v := Vector( IsPackedVectorRep, GF(2),
>                 List( [ 1 .. 1000 ], i -> Random( rs, GF(2) ) ) );;
gap> MulAlloc( v, Q );
0
gap> MulAlloc( Q, Q ) > 0;
true

#
# A collection between the allocations of the scratch and of the result.
# fill leaves room for A, B, a dead string of gap bytes, the scratch, and
# the result less gap/2 bytes, so the result triggers the collection, which
# moves A, B and the scratch down by about gap bytes. The scratch is
# smaller than gap, and gap than the result, so tables written through a
# pointer taken before the collection would land in the result.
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
gap> P := RandomMatrix( IsPackedMatrixRep, GF(2), 8000, 64 );;
gap> Q := RandomMatrix( IsPackedMatrixRep, GF(2), 64, 128 );;
gap> want := P * Q;;
gap> s := MulAlloc( P, Q );;
gap> s < SIZE_OBJ( want ) / 2;
true
gap> Collected( List( [ 1 .. 3 ],
>      i -> GcInside( QuoInt( s + SIZE_OBJ( want ), 2 ), s, want ) ) );
[ [ [ true, 1, true ], 3 ] ]
#@fi

#
gap> STOP_TEST( "matobjpackedgf2mul.tst" );
