# See https://github.com/gap-system/gap/issues/6968
gap> START_TEST( "2026-12-14-AutomorphismGroup-abelian-fp.tst" );

# C2 x C8 on two generators of order 8
gap> F := FreeGroup( 2 );; x := F.1;; y := F.2;;
gap> Q := F / [ x^-3*y^-3*x^-1*y*x^-2, x*y^-1*x^-1*y*x^-1*y^-1*x^3*y^-1,
>               x*y^-1*x^-1*y^2*x^-2*y^-1*x^2 ];;
gap> Size( AutomorphismGroup( Q ) );
16

# generator order 6 is not a prime power
gap> F := FreeGroup( 1 );;
gap> Size( AutomorphismGroup( F / [ F.1^6 ] ) );
2

#
gap> STOP_TEST( "2026-12-14-AutomorphismGroup-abelian-fp.tst" );
