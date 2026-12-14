#@local Inputs, Check, CheckRing, R, P, Q, L, rs, i, junk, want, M, GcInside
#@local f, res
gap> START_TEST( "matobjpackedelim.tst" );
gap> ReadGapRoot( "tst/testinstall/MatrixObj/testpacked.g" );
gap> ReadGapRoot( "tst/testinstall/MatrixObj/testpackedops.g" );

#
# RankMat, DeterminantMat and the Inverse variants of packed matrices over
# fields against plain lists: random and structured inputs, all
# mutabilities, singular matrices
#
gap> Inputs := function( rs, R, nr, nc )
>   local res, k, L, p, i;
>   res := [ List( [ 1 .. nr ], i -> PackedTestList( rs, R, nc ) ),
>            List( [ 1 .. nr ], i -> PackedTestList( rs, R, nc : uniform ) ),
>            List( [ 1 .. nr ], i -> ListWithIdenticalEntries( nc, Zero( R ) ) ),
>            List( [ 1 .. nr ], i -> List( [ 1 .. nc ],
>              function( j ) if i = j then return One( R ); fi;
>                            return Zero( R ); end ) ) ];
>   k := QuoInt( Minimum( nr, nc ), 2 );
>   if k > 0 then
>     Add( res, List( [ 1 .. nr ], i -> PackedTestList( rs, R, k ) ) *
>               List( [ 1 .. k ], i -> PackedTestList( rs, R, nc ) ) );
>   fi;
>   if nr = nc and nr > 0 then
>     p := Random( rs, SymmetricGroup( nr ) );
>     Add( res, PermutationMat( p, nr, R ) );
>     L := List( [ 1 .. nr ], i -> PackedTestList( rs, R, nc : uniform ) );
>     for i in [ 1 .. nr ] do
>       L[i]{ [ 1 .. i - 1 ] } := ListWithIdenticalEntries( i - 1, Zero( R ) );
>     od;
>     Add( res, L );
>     if nr >= 3 then
>       L := List( [ 1 .. nr ], i -> PackedTestList( rs, R, nc : uniform ) );
>       L[nr] := L[1] + L[2];
>       Add( res, L );
>     fi;
>   fi;
>   return res;
> end;;
gap> Check := function( R, L, nc )
>   local P, nr, rk, A, X, Y, f, want;
>   nr := Length( L );
>   rk := 0;
>   if nr > 0 and nc > 0 then
>     rk := RankMat( L );
>   fi;
>   for P in [ NewMatrix( IsPackedMatrixRep, R, nc, L ),
>              Immutable( NewMatrix( IsPackedMatrixRep, R, nc, L ) ) ] do
>     if RankMat( P ) <> rk then
>       return PackedTestFail( "RankMat of ", L );
>     fi;
>     if nr = nc then
>       if nr = 0 then
>         want := [ One( R ), [] ];
>       else
>         want := [ DeterminantMat( L ), Inverse( L ) ];
>       fi;
>       if DeterminantMat( P ) <> want[1] then
>         return PackedTestFail( "DeterminantMat of ", L );
>       fi;
>       for f in [ [ InverseMutable, true ], [ InverseImmutable, false ],
>                  [ InverseSameMutability, IsMutable( P ) ],
>                  [ Inverse, false ], [ x -> x ^ -1, IsMutable( P ) ] ] do
>         X := f[1]( P );
>         if want[2] = fail then
>           if X <> fail then
>             return PackedTestFail( "inverse of singular ", L );
>           fi;
>           continue;
>         fi;
>         if not IsPackedMatrixRep( X ) or
>            not IsIdenticalObj( BaseDomain( X ), R ) or
>            NrRows( X ) <> nr or NrCols( X ) <> nr or
>            Unpack( X ) <> want[2] or not PackedOpsClean( X ) or
>            IsMutable( X ) <> f[2] then
>           return PackedTestFail( "inverse of ", L, " ", f );
>         fi;
>       od;
>     fi;
>     if Unpack( P ) <> L then
>       return PackedTestFail( "changed ", L );
>     fi;
>   od;
>   return true;
> end;;
gap> CheckRing := function( R, seed )
>   local rs, d, L;
>   rs := RandomSource( IsMersenneTwister, seed );
>   for d in Concatenation( PackedTestDims( R ),
>                           [ [ 2, 2 ], [ 3, 3 ], [ 8, 8 ], [ 20, 20 ],
>                             [ 6, 13 ], [ 13, 6 ] ] ) do
>     for L in Inputs( rs, R, d[1], d[2] ) do
>       if Check( R, L, d[2] ) <> true then
>         return false;
>       fi;
>     od;
>   od;
>   return true;
> end;;
gap> ForAll( [ GF(2), GF(3), GF(5), GF(7), GF(257), GF(65521), GF(NextPrimeInt(2^61)),
>              GF(NextPrimeInt(2^63)), GF(2^64 - 59), Integers mod 7,
>              Integers mod 65537, Integers mod NextPrimeInt(2^32),
>              GF(251), GF(4294967291) ],
>        R -> CheckRing( R, 1 ) );
true
gap> CheckRing( GF(7), 2 : uniform ) and CheckRing( GF(2), 2 );
true
gap> ForAll( [ GF(4), GF(8), GF(9), GF(25), GF(49), GF(256), GF(1024),
>              GF(2187), GF(15625), GF(63001), GF(65536) ],
>        R -> CheckRing( R, 1 ) );
true

# GF(2) at the rows-per-word boundaries, square
gap> rs := RandomSource( IsMersenneTwister, 3 );;
gap> ForAll( [ 21, 22, 31, 32, 33, 63, 64, 65, 130 ],
>        n -> ForAll( Inputs( rs, GF(2), n, n ), L -> Check( GF(2), L, n ) ) );
true

#
# Methods: the kernel functions rank above the generic code
#
gap> P := NewMatrix( IsPackedMatrixRep, GF(7), 2, [ [ 1, 2 ], [ 3, 4 ] ] * Z(7)^0 );;
gap> List( [ RankMat, DeterminantMat, InverseMutable, InverseImmutable,
>            InverseSameMutability ], f -> ApplicableMethod( f, [ P ] ) ) =
>    [ PACKMAT_RANK, PACKMAT_DETERMINANT, PACKMAT_INVERSE_MUT,
>      PACKMAT_INVERSE_IMM, PACKMAT_INVERSE_SAMEMUT ];
true
gap> P ^ -2 = Inverse( P ) * Inverse( P ) and IsOne( P ^ 0 ) and
>    IsPackedMatrixRep( P ^ -2 ) and IsPackedMatrixRep( P ^ 0 );
true

# Non-square input
gap> Q := NewMatrix( IsPackedMatrixRep, GF(7), 3, [ [ 1, 2, 3 ], [ 4, 5, 6 ] ] * Z(7)^0 );;
gap> RankMat( Q );
2
gap> DeterminantMat( Q );
Error, DeterminantMat: <mat> must be a square matrix
gap> InverseMutable( Q );
Error, Matrix INV: <mat> must be square (not 2 by 3)
gap> Inverse( Q );
Error, Matrix INV: <mat> must be square (not 2 by 3)
gap> DeterminantMat( Unpack( Q ) );
Error, DeterminantMat: <mat> must be a nonempty square matrix
gap> Inverse( Unpack( Q ) );
Error, Matrix INV: <mat> must be square (not 2 by 3)
gap> PACKMAT_RANK( 1 );
Error, RankMatrix: <M> must be a packed matrix (not the integer 1)
gap> PACKMAT_DETERMINANT( 1 );
Error, DeterminantMatrix: <M> must be a packed matrix (not the integer 1)
gap> PACKMAT_INVERSE_MUT( NewVector( IsPackedVectorRep, GF(7), [ Z(7) ] ) );
Error, InverseMutable: <M> must be a packed matrix (not a data object)

#
# Composite n: rank raises an error, determinant and inverse take the
# generic methods
#
gap> R := Integers mod 6;;
gap> P := NewMatrix( IsPackedMatrixRep, R, 2, [ [ 1, 2 ], [ 3, 5 ] ] * One( R ) );;
gap> List( [ PACKMAT_DETERMINANT, PACKMAT_INVERSE_MUT,
>            PACKMAT_INVERSE_IMM, PACKMAT_INVERSE_SAMEMUT ], f -> f( P ) ) =
>    ListWithIdenticalEntries( 4, TRY_NEXT_METHOD );
true
gap> PACKMAT_RANK( P );
Error, RankMatrix: the base domain must be a field
gap> DeterminantMat( P ) = DeterminantMat( Unpack( P ) );
true
gap> Unpack( Inverse( P ) ) = Inverse( Unpack( P ) ) and
>    IsPackedMatrixRep( Inverse( P ) ) and not IsMutable( Inverse( P ) );
true
gap> IsMutable( InverseSameMutability( P ) ) and
>    not IsMutable( InverseSameMutability( Immutable( P ) ) );
true
gap> RankMat( ZeroMatrix( IsPackedMatrixRep, R, 0, 3 ) );
Error, RankMatrix: the base domain must be a field
gap> R := Integers mod ( 2^64 - 1 );;
gap> P := NewMatrix( IsPackedMatrixRep, R, 2, [ [ 1, 2 ], [ 3, 5 ] ] * One( R ) );;
gap> PACKMAT_DETERMINANT( P ) = TRY_NEXT_METHOD and
>    DeterminantMat( P ) = DeterminantMat( Unpack( P ) );
true
gap> ForAll( [ Integers mod 6, R ], R ->
>      ForAll( [ DeterminantMat, DeterminantMatrix, DeterminantMatDestructive ],
>              f -> f( ZeroMatrix( IsPackedMatrixRep, R, 0, 0 ) ) = One( R ) ) );
true

#
# Collections between the calls move every bag; entries of the determinant
# over p61 are new objects
#
gap> R := GF(NextPrimeInt(2^61));;
gap> rs := RandomSource( IsMersenneTwister, 4 );;
gap> L := List( [ 1 .. 12 ], i -> PackedTestList( rs, R, 12 : uniform ) );;
gap> want := [ RankMat( L ), DeterminantMat( L ), Inverse( L ) ];;
gap> P := NewMatrix( IsPackedMatrixRep, R, 12, L );;
gap> ForAll( [ 1 .. 30 ], function( i )
>      local junk, res;
>      junk := List( [ 1 .. 200 ], k -> k * 2^70 );
>      GASMAN( "partial" );
>      res := [ RankMat( P ), DeterminantMat( P ) ];
>      junk := List( [ 1 .. 200 ], k -> [ k ] );
>      Add( res, Unpack( Inverse( P ) ) );
>      GASMAN( "partial" );
>      return res = want and Unpack( P ) = L;
>    end );
true

#
# A collection inside the kernel function: junk fills the free area, so
# that the result of InverseMutable or the scratch of RankMat and
# DeterminantMat does not fit, and the collection moves M. Dimensions read
# from M before the collection would size the scratch wrongly, and the
# elimination would write past it into the free area, which the holes of a
# new list show.
#
#@if GAPInfo.KernelInfo.GC = "GASMAN"
gap> GcInside := function( f, n, F )
>      local junk, M, gcs, res, l, s;
>      s := MemoryUsage( IdentityMatrix( IsPackedMatrixRep, F, n ) );
>      GASMAN( "collect" );
>      junk := EmptyString( GasmanStatistics().full.freekb * 1024
>                           - QuoInt( 3 * s, 2 ) );
>      M := IdentityMatrix( IsPackedMatrixRep, F, n );
>      junk := 0;
>      gcs := GasmanStatistics().nfull + GasmanStatistics().npartial;
>      res := f( M );
>      l := [ ];
>      l[100000] := 1;
>      gcs := GasmanStatistics().nfull + GasmanStatistics().npartial - gcs;
>      if not IsInt( res ) then
>        res := IsOne( res );
>      fi;
>      return [ gcs > 0, Number( l ), res ];
>    end;;
gap> want := [ [ true, 1, 300 ], [ true, 1, true ], [ true, 1, true ] ];;
gap> for R in [ GF(3), GF(5), GF(7), GF(2^31 - 1), GF(2^61 - 1), GF(2^64 - 59),
>              GF(4), GF(9), GF(25), GF(121), GF(65536) ] do
>      for i in [ 1 .. 3 ] do
>        f := [ RankMat, DeterminantMat, InverseMutable ][i];
>        res := GcInside( f, 300, R );
>        if res <> want[i] then
>          Print( NameFunction( f ), " over ", R, ": ", res, "\n" );
>        fi;
>      od;
>    od;
#@fi

#
gap> STOP_TEST( "matobjpackedelim.tst" );
