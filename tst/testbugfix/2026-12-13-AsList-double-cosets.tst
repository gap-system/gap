# See https://github.com/gap-system/gap/issues/6961
gap> START_TEST( "2026-12-13-AsList-double-cosets.tst" );

#
gap> H := AlternatingGroup( 3 );;
gap> D := DoubleCoset( H, (1,2), H );;
gap> L := AsList( D );;
gap> IsList( L );
true
gap> SortedList( L );
[ (2,3), (1,2), (1,3) ]

#
gap> STOP_TEST( "2026-12-13-AsList-double-cosets.tst" );
