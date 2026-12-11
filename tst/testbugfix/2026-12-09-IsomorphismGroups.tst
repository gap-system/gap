# IsomorphismGroups passed subgroups of G x H as `autactbase` on to the
# automorphism group of the radical factor, which ran into "illegal actbase
# given!" for a simple factor whose outer automorphisms its permutation
# representation does not induce, here A7 on 15 points. The stored
# SmallGeneratingSet, which some random states produce, selects that path.
gap> START_TEST("2026-12-09-IsomorphismGroups.tst");
gap> gens := [ (2,4,3)(5,13,9)(6,16,11)(7,14,12)(8,15,10),
>   (2,5,3,12,8,14,15)(4,16,6,7,10,13,11),
>   (1,2)(3,4)(5,6)(7,8)(9,10)(11,12)(13,14)(15,16) ];;
gap> G := Group(gens);; SetSmallGeneratingSet(G, gens);
gap> H := G^(1,7,12)(2,16)(5,9,14);;
gap> iso := IsomorphismGroups(G, H);;
gap> IsInjective(iso) and Image(iso) = H;
true
gap> STOP_TEST("2026-12-09-IsomorphismGroups.tst");
