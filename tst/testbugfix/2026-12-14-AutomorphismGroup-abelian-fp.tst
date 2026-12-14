# AutomorphismGroupAbelianGroup computed the order of the automorphism group
# of an abelian fp group from the orders of its given generators instead of
# independent ones. See issue #6968.
gap> START_TEST("2026-12-14-AutomorphismGroup-abelian-fp.tst");
gap> F := FreeGroup(2);; x := F.1;; y := F.2;;
gap> Q := F / [x^-3*y^-3*x^-1*y*x^-2, x*y^-1*x^-1*y*x^-1*y^-1*x^3*y^-1,
>              x*y^-1*x^-1*y^2*x^-2*y^-1*x^2];;
gap> A := AutomorphismGroup(Q);;
gap> Size(A);
16
gap> Size(Group(GeneratorsOfGroup(A)));
16
gap> STOP_TEST("2026-12-14-AutomorphismGroup-abelian-fp.tst");
