#GAPOPTS -m 32m -o 128m
# The memory limit interrupts a GF(2) product with tables, as in
# packmat-interrupt.g: allocating the result after the scratch exceeds the
# limit, a poll stops the product, and it runs again without polls, with
# the same scratch. A, stacked identities with one word per row, takes 5/8
# of the room below the limit.
GASMAN( "collect" );
kb := QuoInt( GasmanLimits().max - GasmanStatistics().full.totalkb, 8 ) * 5;;
F := GF(2);;
C := ZeroMatrix( IsPackedMatrixRep, F, kb * 2, 1 );;
for i in [ 1 .. kb * 2 ] do C[ i, 1 ] := One( F ); od;
I := IdentityMatrix( IsPackedMatrixRep, F, 64 );;
A := KroneckerProduct( C, I );;
B := IdentityMatrix( IsPackedMatrixRep, F, 64 );;
B[ 1, 2 ] := One( F );;
f := function( A ) local p; p := A * B; return p; end;;
p := f( A );;
return;
p = KroneckerProduct( C, B );
