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
gap> Filtered( Concatenation( rings, primes ), R -> not PackedZnZRing( R, 1 ) );
[  ]
gap> Filtered( Concatenation( rings, primes ), R -> not PackedZnZOwn( R, 2 ) );
[  ]

#
# Elimination over Integers mod n, n composite: the same error for each
# operation and kind; none over primes
#
gap> Filtered( Concatenation( rings, primes ), R -> not PackedZnZNotField( R ) );
[  ]

#
gap> STOP_TEST( "matobjpackedznz.tst" );
