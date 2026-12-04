# A vector in IsPlistVectorRep times a matrix object in a representation
# without its own method for such vectors treated the matrix as a scalar.
#@local M, v
gap> M := ImmutableMatrix( GF(2), [ [ 1, 1 ], [ 0, 1 ] ] * Z(2) );;
gap> v := Vector( IsPlistVectorRep, GF(2), [ 1, 1 ] * Z(2) );;
gap> Unpack( v * M );
[ Z(2)^0, 0*Z(2) ]
gap> Unpack( M * v );
[ 0*Z(2), Z(2)^0 ]
gap> IsPlistVectorRep( v * M ) and IsPlistVectorRep( M * v );
true
gap> M := Matrix( IsZmodnZMatrixRep, Integers mod 6,
>                 [ [ 1, 1 ], [ 0, 1 ] ] * One( Integers mod 6 ) );;
gap> v := Vector( IsPlistVectorRep, Integers mod 6,
>                 [ 1, 1 ] * One( Integers mod 6 ) );;
gap> Unpack( v * M );
[ ZmodnZObj( 1, 6 ), ZmodnZObj( 2, 6 ) ]
gap> Unpack( M * v );
[ ZmodnZObj( 2, 6 ), ZmodnZObj( 1, 6 ) ]
