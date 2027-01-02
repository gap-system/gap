#@local F, H, U
gap> START_TEST("KnowsHowToDecompose.tst");

# `false' may become `true' later and is not stored, `true' is stored
gap> F:= FreeGroup( 2 );;  H:= F / [ F.1^2, F.2^3, (F.1*F.2)^5 ];;
gap> U:= Subgroup( H, [ H.1 ] );;
gap> KnowsHowToDecompose( U );  HasKnowsHowToDecompose( U );
false
false
gap> Index( H, U );
30
gap> KnowsHowToDecompose( U );  HasKnowsHowToDecompose( U );
true
true

#
gap> STOP_TEST("KnowsHowToDecompose.tst");
