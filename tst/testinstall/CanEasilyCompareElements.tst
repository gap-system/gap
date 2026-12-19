#@local F, H, x, t, fam
gap> START_TEST("CanEasilyCompareElements.tst");

# an element or family asked too early must not keep the answer `false'
gap> fam:= NewFamily( "CanEasilyCompareElementsTestFamily" );;
gap> x:= Objectify( NewType( fam, IsPositionalObjectRep ), [] );;
gap> t:= DirectProductElement( [ x, x ] );;
gap> CanEasilyCompareElements( fam );  CanEasilySortElements( fam );
false
false
gap> CanEasilyCompareElements( x );  CanEasilySortElements( x );
false
false
gap> CanEasilyCompareElements( t );
false
gap> SetCanEasilyCompareElements( fam, true );
gap> CanEasilyCompareElements( fam );  CanEasilySortElements( fam );
true
false
gap> CanEasilyCompareElements( x );  CanEasilySortElements( x );
true
false
gap> CanEasilyCompareElements( t );
true
gap> SetCanEasilySortElements( fam, true );
gap> CanEasilySortElements( fam );  CanEasilySortElements( x );
true
true

# the same for an fp group that learns to compare its elements
gap> F:= FreeGroup( 2 );;  H:= F / [ F.1^2, F.2^3, (F.1*F.2)^5 ];;
gap> x:= One( H );;
gap> fam:= FamilyObj( x );;
gap> CanEasilyCompareElements( fam );  CanEasilySortElements( fam );
false
false
gap> CanEasilyCompareElements( x );  CanEasilySortElements( x );
false
false
gap> IsomorphismPermGroup( H );;
gap> CanEasilyCompareElements( fam );  CanEasilySortElements( fam );
true
true
gap> CanEasilyCompareElements( x );  CanEasilySortElements( x );
true
true

# values known from the type or set by hand are kept
gap> HasCanEasilySortElements( (1,2) );  HasCanEasilyCompareElements( fam );
true
true
gap> HasCanEasilyCompareElements( x );
false

#
gap> STOP_TEST("CanEasilyCompareElements.tst");
