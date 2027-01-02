# The modified Todd-Coxeter behind this image computation reduced a
# secondary generator to the empty word and then looped forever
gap> START_TEST( "2026-12-14-ModifiedTC-empty-secondary.tst" );
gap> F := FreeGroup( 4 );;
gap> G := F / [ F.4*F.3^-1, F.2*F.1*F.2^-1*F.1^-1, F.2*F.4^-1*F.2,
>               F.3*F.4*F.3, F.1^3*F.3^-1*F.1 ];;
gap> gens := [ G.2^3*G.3^-2, G.1, G.4^3 ];;
gap> hom := GroupHomomorphismByImagesNC( G, G, gens, gens );;
gap> Image( hom, G.2 ) = G.2;
true
gap> STOP_TEST( "2026-12-14-ModifiedTC-empty-secondary.tst" );
