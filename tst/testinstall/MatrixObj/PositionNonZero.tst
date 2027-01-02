gap> START_TEST( "PositionNonZero.tst" );
gap> l1 := [1,2,3,4,5,6];
[ 1, 2, 3, 4, 5, 6 ]
gap> v1 := Vector(IsPlistVectorRep, Rationals, l1);
<plist vector over Rationals of length 6>
gap> PositionNonZero( v1 );
1
gap> l2 := [0,2,3,0,5,6];
[ 0, 2, 3, 0, 5, 6 ]
gap> v2 := Vector(IsPlistVectorRep, Rationals, l2);
<plist vector over Rationals of length 6>
gap> PositionNonZero( v2 );
2
gap> l3 := [0,0,0,0,0,0];
[ 0, 0, 0, 0, 0, 0 ]
gap> v3 := Vector(IsPlistVectorRep, Rationals, l3);
<plist vector over Rationals of length 6>
gap> PositionNonZero( v3 );
7

# with a start position <from>, also beyond the length
gap> List( [ [ IsPlistVectorRep, Rationals ], [ Is8BitVectorRep, GF(5) ],
>            [ IsGF2VectorRep, GF(2) ],
>            [ IsZmodnZVectorRep, Integers mod 6 ] ],
>      p -> List( [ [], l1, l2, l3 ], l -> List( [ 0 .. Length( l ) + 2 ],
>        from -> PositionNonZero( Vector( p[1], p[2], l * One( p[2] ) ),
>                                 from ) ) ) );
[ [ [ 1, 1, 1 ], [ 1, 2, 3, 4, 5, 6, 7, 7, 7 ], [ 2, 2, 3, 5, 5, 6, 7, 7, 7 ],
      [ 7, 7, 7, 7, 7, 7, 7, 7, 7 ] ], 
  [ [ 1, 1, 1 ], [ 1, 2, 3, 4, 6, 6, 7, 7, 7 ], [ 2, 2, 3, 6, 6, 6, 7, 7, 7 ],
      [ 7, 7, 7, 7, 7, 7, 7, 7, 7 ] ], 
  [ [ 1, 1, 1 ], [ 1, 3, 3, 5, 5, 7, 7, 7, 7 ], [ 3, 3, 3, 5, 5, 7, 7, 7, 7 ],
      [ 7, 7, 7, 7, 7, 7, 7, 7, 7 ] ], 
  [ [ 1, 1, 1 ], [ 1, 2, 3, 4, 5, 7, 7, 7, 7 ], [ 2, 2, 3, 5, 5, 7, 7, 7, 7 ],
      [ 7, 7, 7, 7, 7, 7, 7, 7, 7 ] ] ]
gap> dummy:= NewRepresentation( "IsDummyPositionNonZeroFromVectorRep",
>      IsPositionalObjectRep and IsVectorObj );;
gap> InstallMethod( Length, [ dummy ], v -> Length( v![1] ) );
gap> InstallMethod( \[\], [ dummy, IsPosInt ], { v, i } -> v![1][i] );
gap> List( [ [], l2, l3 ], l -> List( [ 0 .. Length( l ) + 2 ],
>      from -> PositionNonZero(
>        Objectify( NewType( FamilyObj( Integers ), dummy ), [ l ] ),
>        from ) ) );
[ [ 1, 1, 1 ], [ 2, 2, 3, 5, 5, 6, 7, 7, 7 ], [ 7, 7, 7, 7, 7, 7, 7, 7, 7 ] ]

#
gap> v4 := Vector(GF(5), l1*One(GF(5)));
[ Z(5)^0, Z(5), Z(5)^3, Z(5)^2, 0*Z(5), Z(5)^0 ]
gap> PositionNonZero( v4 );
1
gap> v5 := Vector(GF(5), l2*One(GF(5)));
[ 0*Z(5), Z(5), Z(5)^3, 0*Z(5), 0*Z(5), Z(5)^0 ]
gap> PositionNonZero( v5 );
2
gap> v6 := Vector(GF(5), l3*One(GF(5)));
[ 0*Z(5), 0*Z(5), 0*Z(5), 0*Z(5), 0*Z(5), 0*Z(5) ]
gap> PositionNonZero( v6 );
7
gap> STOP_TEST("PositionNonZero.tst");
