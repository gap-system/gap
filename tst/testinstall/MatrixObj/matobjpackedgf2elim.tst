#@local rs, Inputs, Check, sizes, n, L, P, R, Alloc, GcInside, want
gap> START_TEST( "matobjpackedgf2elim.tst" );
gap> ReadGapRoot( "tst/testinstall/MatrixObj/testpacked.g" );
gap> ReadGapRoot( "tst/testinstall/MatrixObj/testpackedops.g" );

#
# GF(2) rank, determinant and inverse, which take tables in scratch from 33
# columns on, against compressed matrices and, for small shapes, plain
# lists: random, singular and structured inputs, all mutabilities
#
gap> rs := RandomSource( IsMersenneTwister, 1 );;
gap> Inputs := function( nr, nc )
>   local res, k, L, i;
>   res := [ List( [ 1 .. nr ], i -> PackedTestList( rs, GF(2), nc ) ),
>            NullMat( nr, nc, GF(2) ),
>            IdentityMat( Maximum( nr, nc ), GF(2) ){ [ 1 .. nr ] }{ [ 1 .. nc ] } ];
>   k := QuoInt( Minimum( nr, nc ), 3 );
>   if k > 0 then
>     Add( res, List( [ 1 .. nr ], i -> PackedTestList( rs, GF(2), k ) ) *
>               List( [ 1 .. k ], i -> PackedTestList( rs, GF(2), nc ) ) );
>   fi;
>   # a third of the columns copy the previous one: columns without pivot
>   L := List( [ 1 .. nr ], i -> PackedTestList( rs, GF(2), nc ) );
>   for i in [ 2 .. nc ] do
>     if Random( rs, 1, 3 ) = 1 then
>       L{ [ 1 .. nr ] }[i] := L{ [ 1 .. nr ] }[i - 1];
>     fi;
>   od;
>   Add( res, L );
>   if nr = nc then
>     Add( res, RandomInvertibleMat( rs, nr, GF(2) ) );
>     Add( res, PermutationMat( Random( rs, SymmetricGroup( nr ) ), nr,
>                               GF(2) ) );
>     L := RandomInvertibleMat( rs, nr, GF(2) );
>     L[nr] := L[1] + L[2];
>     Add( res, L );
>   fi;
>   return List( res, L -> List( L, ShallowCopy ) );
> end;;
gap> Check := function( L, nc )
>   local nr, C, want, P, W, f, X;
>   nr := Length( L );
>   C := PackedTestCompressed( GF(2), L );
>   want := [ RankMat( C ) ];
>   if nr = nc then
>     Append( want, [ DeterminantMat( C ), Inverse( C ) ] );
>   fi;
>   if nr * nc <= 10000 and ( RankMat( L ) <> want[1] or
>      nr = nc and [ DeterminantMat( L ), Inverse( L ) ] <> want{ [ 2, 3 ] } ) then
>     return PackedTestFail( "compressed and plain differ" );
>   fi;
>   if nr = nc and want[3] <> fail then
>     W := NewMatrix( IsPackedMatrixRep, GF(2), nr, want[3] );
>   fi;
>   for P in [ NewMatrix( IsPackedMatrixRep, GF(2), nc, L ),
>              Immutable( NewMatrix( IsPackedMatrixRep, GF(2), nc, L ) ) ] do
>     if RankMat( P ) <> want[1] then
>       return PackedTestFail( "RankMat of ", L );
>     fi;
>     if nr = nc then
>       if DeterminantMat( P ) <> want[2] then
>         return PackedTestFail( "DeterminantMat of ", L );
>       fi;
>       for f in [ [ InverseMutable, true ], [ InverseImmutable, false ],
>                  [ InverseSameMutability, IsMutable( P ) ],
>                  [ Inverse, false ], [ x -> x ^ -1, IsMutable( P ) ],
>                  [ INV, true ], [ InverseOp, true ] ] do
>         X := f[1]( P );
>         if want[3] = fail then
>           if X <> fail then
>             return PackedTestFail( "inverse of singular ", L );
>           fi;
>           continue;
>         fi;
>         if not IsPackedMatrixRep( X ) or NrRows( X ) <> nr or
>            NrCols( X ) <> nr or X <> W or IsMutable( X ) <> f[2] or
>            f[1] = InverseMutable and not PackedOpsClean( X ) then
>           return PackedTestFail( "inverse of ", L, " ", f );
>         fi;
>       od;
>     fi;
>   od;
>   return Unpack( P ) = L;
> end;;

# Square, around the word boundaries and the table sizes, which grow at
# 16, 32, ..., 1024 rows
gap> sizes := [ 32, 33, 34, 63, 64, 65, 100, 128, 129, 256, 257 ];;
gap> ForAll( sizes, n -> ForAll( Inputs( n, n ), L -> Check( L, n ) ) );
true

# Rectangular, thin and wide
gap> ForAll( [ [ 1, 40 ], [ 2, 100 ], [ 40, 1 ], [ 100, 33 ], [ 33, 100 ],
>              [ 300, 70 ], [ 70, 300 ], [ 1100, 40 ], [ 40, 1100 ],
>              [ 129, 1000 ] ],
>        d -> ForAll( Inputs( d[1], d[2] ), L -> Check( L, d[2] ) ) );
true

# Singular matrices: fail for every spelling
gap> L := RandomInvertibleMat( rs, 200, GF(2) );;
gap> L[200] := L[199];;
gap> P := Matrix( IsPackedMatrixRep, GF(2), L );;
gap> [ RankMat( P ), DeterminantMat( P ) ];
[ 199, 0*Z(2) ]
gap> List( [ InverseMutable, InverseImmutable, InverseSameMutability, Inverse,
>            x -> x ^ -1, INV, InverseOp ], f -> f( P ) );
[ fail, fail, fail, fail, fail, fail, fail ]

#
# Scratch: the copy of M and tables of at most 256 KiB for RankMat, the
# permutation and the tables for the inverse
#
#@if GAPInfo.KernelInfo.GC = "GASMAN"
gap> Alloc := function( f, M, result )
>      local m, X;
>      m := TotalMemoryAllocated();
>      X := f( M );
>      return TotalMemoryAllocated() - m - result;
>    end;;
gap> ForAll( [ 40, 100, 1000, 2000 ], function( n )
>      local M;
>      M := RandomMatrix( IsPackedMatrixRep, GF(2), n, n );
>      return Alloc( RankMat, M, SIZE_OBJ( M ) ) <= 256 * 1024 + 8 and
>             Alloc( InverseMutable, M, SIZE_OBJ( M ) ) - 4 * n
>             <= 256 * 1024 + 16;
>    end );
true

#
# A collection inside the kernel function: junk fills the free area but for
# room for M, the result of InverseMutable, and half the scratch, so that
# the scratch allocation, which follows the result's, collects and moves M
# and the result. Views built before would write into the free area, which
# the holes of a new list show, or give a wrong result.
#
gap> GcInside := function( f, P, want, result )
>      local junk, M, gcs, res, l, room;
>      room := SIZE_OBJ( P ) + result + QuoInt( Alloc( f, P, result ), 2 );
>      GASMAN( "collect" );
>      junk := EmptyString( GasmanStatistics().full.freekb * 1024 - room );
>      M := MutableCopyMatrix( P );
>      junk := 0;
>      gcs := GasmanStatistics().nfull + GasmanStatistics().npartial;
>      res := f( M );
>      l := [ ];
>      l[100000] := 1;
>      gcs := GasmanStatistics().nfull + GasmanStatistics().npartial - gcs;
>      return [ gcs > 0, Number( l ), res = want ];
>    end;;
gap> R := RandomMatrix( IsPackedMatrixRep, GF(2), 1000, 1000 );;
gap> want := [ RankMat( R ), DeterminantMat( R ), InverseMutable( R ) ];;
gap> List( [ 1 .. 3 ], i -> GcInside( RankMat, R, want[1], 0 ) );
[ [ true, 1, true ], [ true, 1, true ], [ true, 1, true ] ]
gap> List( [ 1 .. 3 ], i -> GcInside( DeterminantMat, R, want[2], 0 ) );
[ [ true, 1, true ], [ true, 1, true ], [ true, 1, true ] ]
gap> List( [ 1 .. 3 ],
>      i -> GcInside( InverseMutable, R, want[3], SIZE_OBJ( R ) ) );
[ [ true, 1, true ], [ true, 1, true ], [ true, 1, true ] ]
#@fi

#
gap> STOP_TEST( "matobjpackedgf2elim.tst" );
