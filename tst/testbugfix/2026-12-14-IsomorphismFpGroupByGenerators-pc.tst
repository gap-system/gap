# The presentation of a pc group on redundant generators came from a coset
# enumeration on relators such as F1^-1*F2^70, which needed millions of
# cosets for this group of order 11. `max` makes old code fail fast.
gap> START_TEST( "2026-12-14-IsomorphismFpGroupByGenerators-pc.tst" );
gap> G := CyclicGroup( IsPcGroup, 11 );;
gap> gens := [ G.1^10, G.1^8 ];;
gap> H := Range( IsomorphismFpGroupByGenerators( G, gens : max := 10000 ) );;
gap> ForAll( RelatorsOfFpGroup( H ),
>            r -> IsOne( MappedWord( r, FreeGeneratorsOfFpGroup( H ), gens ) ) );
true
gap> Size( FreeGroupOfFpGroup( H ) / RelatorsOfFpGroup( H ) );
11
gap> STOP_TEST( "2026-12-14-IsomorphismFpGroupByGenerators-pc.tst" );
