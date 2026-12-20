# A vector in IsPlistVectorRep times a matrix object whose vectors are in
# another representation treated the matrix as a scalar and failed with
# an unrelated error.
#@local M, v
gap> v := Vector( IsPlistVectorRep, GF(2), [ 1, 1 ] * Z(2) );;
gap> M := ImmutableMatrix( GF(2), [ [ 1, 1 ], [ 0, 1 ] ] * Z(2) );;
gap> v * M;
Error, <v> is not compatible with <M>; create it from <M>, e.g. by 'ZeroVector\
( n, <M> )'
gap> M * v;
Error, <v> is not compatible with <M>; create it from <M>, e.g. by 'ZeroVector\
( n, <M> )'
gap> M := Matrix( IsZmodnZMatrixRep, Integers mod 6,
>                 [ [ 1, 1 ], [ 0, 1 ] ] * One( Integers mod 6 ) );;
gap> v := Vector( IsPlistVectorRep, Integers mod 6,
>                 [ 1, 1 ] * One( Integers mod 6 ) );;
gap> v * M;
Error, <v> is not compatible with <M>; create it from <M>, e.g. by 'ZeroVector\
( n, <M> )'
