gap> START_TEST("IsomorphismGroups.tst");

# Assertions at level 2 kill runtime of automorphism group computations
gap> SetAssertionLevel(0);;

#
gap> g:=PerfectGroup(IsPermGroup,7680,1);;
gap> h:=g^(1,2);;
gap> CharacteristicSubgroups(g);;
gap> CharacteristicSubgroups(h);;
gap> IsomorphismGroups(g,h)<>fail;
true

# non-solvable groups identified by the small groups library
gap> checkIso:=function(g,h)
> local iso,gens;
>   iso:=IsomorphismGroups(g,h);
>   gens:=GeneratorsOfGroup(g);
>   # the map was created without checks
>   return Source(iso)=g and Range(iso)=h and IsBijective(
>     GroupHomomorphismByImages(g,h,gens,List(gens,x->Image(iso,x))));
> end;;
gap> regularCopy:=g->Image(RegularActionHomomorphism(g));;
gap> ForAll([[120,35],[240,90],[336,209],[960,11356],[1920,240590]],
>   id->checkIso(regularCopy(SmallGroup(id)),SmallGroup(id)));
true
gap> checkIso(GL(2,5),SmallGroup(IdGroup(GL(2,5))));
true
gap> checkIso(SmallGroup(IdGroup(GL(2,5))),GL(2,5));
true

# few elements, but acting on large points
gap> g:=SymmetricGroup([10^5+1..10^5+5]);;
gap> checkIso(g,SymmetricGroup(5));
true
gap> checkIso(SymmetricGroup(5),g);
true
gap> IsomorphismGroups(g,SL(2,5));
fail

# inputs that IsomorphismGroups filters out
gap> IsomorphismNonsolvableSmallGroups(AlternatingGroup(5),SymmetricGroup(5));
fail
gap> IsomorphismNonsolvableSmallGroups(SymmetricGroup(5),SL(2,5));
fail
gap> IsomorphismNonsolvableSmallGroups(AlternatingGroup(7),AlternatingGroup(7));
Error, IsomorphismNonsolvableSmallGroups: groups are not small
gap> IsomorphismNonsolvableSmallGroups(SymmetricGroup(3),SymmetricGroup(3));
Error, IsomorphismNonsolvableSmallGroups: groups are solvable

#
gap> STOP_TEST("IsomorphismGroups.tst");
