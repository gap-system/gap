# Verify <https://github.com/gap-system/gap/issues/6782> is fixed.
gap> s := Socle(SymmetricGroup(4));;
gap> p := Pcgs(s);;
gap> q := InducedPcgsByPcSequence(p, AsList(p));;
gap> AsList(q) = AsList(p) and ParentPcgs(q) = p and GroupOfPcgs(q) = s;
true
gap> RelativeOrders(q);
[ 2, 2 ]
gap> List(AsList(p), g -> ExponentsOfPcElement(q, g));
[ [ 1, 0 ], [ 0, 1 ] ]
