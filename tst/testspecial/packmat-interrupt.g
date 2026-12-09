#GAPOPTS -m 32m -o 128m
# The memory limit interrupts InverseMutable of a packed matrix from inside:
# allocating the result exceeds the limit, a poll stops the elimination,
# and since no user interrupt is pending it runs again without polls. The
# error comes at the next statement. M, a byte per entry over GF(11), takes
# 5/8 of the room below the limit, so that M fits and M with its inverse
# does not (7/16 to 14/16 work). A cyclic permutation matrix needs no row
# operations.
GASMAN( "collect" );
kb := QuoInt( GasmanLimits().max - GasmanStatistics().full.totalkb, 8 ) * 5;;
n := RootInt( kb * 1024, 2 );;
F := GF(11);;
M := ZeroMatrix( IsPackedMatrixRep, F, n, n );;
for i in [ 1 .. n ] do M[ i, i mod n + 1 ] := One( F ); od;
f := function( M ) local inv; inv := InverseMutable( M ); return inv; end;;
inv := f( M );;
return;
inv = TransposedMat( M );
