#@local rings, primes
gap> START_TEST( "matobjpackedznz.tst" );
gap> ReadGapRoot( "tst/testinstall/MatrixObj/testpacked.g" );
gap> ReadGapRoot( "tst/testinstall/MatrixObj/testpackedops.g" );
gap> ReadGapRoot( "tst/testinstall/MatrixObj/testpackedznz.g" );

#
# Against IsZmodnZMatrixRep and IsZmodnZVectorRep: composite n of each
# kind (M8, M16, M32, M64) and primes
#
gap> rings := List( [ 6, 10, 256, 10236, 2^16 - 1, 2^32 - 1, 2^32 + 1,
>                     2^64 - 1 ], n -> Integers mod n );;
gap> primes := [ Integers mod 251, Integers mod NextPrimeInt( 2^32 ) ];;
gap> ForAll( Concatenation( rings, primes ), R -> PackedZnZRing( R, 1 ) );
true
gap> ForAll( Concatenation( rings, primes ), R -> PackedZnZOwn( R, 2 ) );
true

#
# Elimination over Integers mod n, n composite: the same error for each
# operation and kind
#
gap> ForAll( rings, PackedZnZNotField );
true

#
gap> STOP_TEST( "matobjpackedznz.tst" );
