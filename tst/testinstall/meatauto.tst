#@local F, e, M, v, N, G, p, hc, A, P, V, W, gens, b, ok, J, T, S
gap> START_TEST("meatauto.tst");

#
# SMTX_NewEqns, SMTX_NullspaceEqns
#
gap> e := SMTX_NewEqns(3, GF(5));;
gap> SMTX_AddEqns(e, [[1,0,0]*Z(5)^0]);
gap> SMTX_NullspaceEqns(e);
[ [ 0*Z(5), Z(5)^0, 0*Z(5) ], [ 0*Z(5), 0*Z(5), Z(5)^0 ] ]

#
# MTX.BasisModuleEndomorphisms
#
gap> G:=SL(2, 3);;
gap> p:=NextPrimeInt(100);;
gap> M:=RegularModule(G, GF(p))[2];;
gap> MTX.BasisModuleEndomorphisms(M);
[ < immutable compressed matrix 24x24 over GF(101) >, 
  < immutable compressed matrix 24x24 over GF(101) >, 
  < immutable compressed matrix 24x24 over GF(101) >, 
  < immutable compressed matrix 24x24 over GF(101) >, 
  < immutable compressed matrix 24x24 over GF(101) >, 
  < immutable compressed matrix 24x24 over GF(101) >, 
  < immutable compressed matrix 24x24 over GF(101) >, 
  < immutable compressed matrix 24x24 over GF(101) >, 
  < immutable compressed matrix 24x24 over GF(101) >, 
  < immutable compressed matrix 24x24 over GF(101) >, 
  < immutable compressed matrix 24x24 over GF(101) >, 
  < immutable compressed matrix 24x24 over GF(101) >, 
  < immutable compressed matrix 24x24 over GF(101) >, 
  < immutable compressed matrix 24x24 over GF(101) >, 
  < immutable compressed matrix 24x24 over GF(101) >, 
  < immutable compressed matrix 24x24 over GF(101) >, 
  < immutable compressed matrix 24x24 over GF(101) >, 
  < immutable compressed matrix 24x24 over GF(101) >, 
  < immutable compressed matrix 24x24 over GF(101) >, 
  < immutable compressed matrix 24x24 over GF(101) >, 
  < immutable compressed matrix 24x24 over GF(101) >, 
  < immutable compressed matrix 24x24 over GF(101) >, 
  < immutable compressed matrix 24x24 over GF(101) >, 
  < immutable compressed matrix 24x24 over GF(101) > ]

#
# MTX.HomogeneousComponents
#
gap> G:=SL(2, 3);;
gap> p:=NextPrimeInt(100);;
gap> M:=RegularModule(G, GF(p))[2];;
gap> hc := MTX.HomogeneousComponents(M);;
gap> SortedList(List(hc, x -> Length(x.indices)));
[ 1, 1, 2, 2, 3 ]
gap> Union(List(hc, x -> x.indices));
[ 1 .. 9 ]

#
# SpinHom with redundant generators, over fields with compressed and with
# plain list vectors
#
gap> ok := true;;
gap> for F in [ GF(2), GF(5), GF(257) ] do
>      G := SymmetricGroup(4);
>      P := PermutationGModule(G, F);
>      W := GModuleByMats(List(P.generators, g -> g^0 + g), F);
>      for V in [ DirectSumGModule(P, P), DirectSumGModule(P, W), W ] do
>        for N in [ V, P, W ] do
>          gens := List([ V, N ], M -> Concatenation(M.generators,
>                    ListWithIdenticalEntries(4, Product(M.generators{[1, 2, 1]}))));
>          b := SpinHom(GModuleByMats(gens[1], F), GModuleByMats(gens[2], F));
>          ok := ok and Length(b) = Length(SmalldimHomomorphismsModules(V, N))
>                and ForAll(b, h -> ForAll([1 .. Length(gens[1])],
>                         i -> gens[1][i] * h = h * gens[2][i]));
>        od;
>      od;
>    od;
gap> ok;
true

#
# SpinHom when homs on a submodule do not extend, and for a module on which
# every nonzero element of the group algebra is invertible
#
gap> F := GF(5);;
gap> J := GModuleByMats([ [ [ 1, 1 ], [ 0, 1 ] ] * One(F) ], F);;
gap> T := GModuleByMats([ IdentityMat(1, F) ], F);;
gap> List([ [ J, T ], [ T, J ], [ J, J ] ], p -> Length(SpinHom(p[1], p[2])));
[ 1, 1, 2 ]
gap> S := GModuleByMats([ CompanionMat(MinimalPolynomial(GF(2), Z(2^11))) ],
>                       GF(2));;
gap> Length(SpinHom(S, S));
11

#
# test some random effects
#
gap> for p in [ 3, 257 ] do
>      F:= GF(p);
>      M:= GModuleByMats( [ [ [ Z(p)^0 ] ] ], F );
>      N:= GModuleByMats( [ [ [ Z(p) ] ] ], F );
>      for e in [ 1 .. 10 ] do
>        SpinHom( M, N );
>      od;
>    od;

#
gap> STOP_TEST("meatauto.tst");
