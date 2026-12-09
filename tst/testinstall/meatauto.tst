#@local F, e, M, v, N, G, p, hc, A, mat, d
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
# MTX.Indecomposition splits off simple summands before computing the
# endomorphism ring, which for this module has dimension 9802
#
gap> F := GF(2);;
gap> mat := IdentityMat(100, F);;
gap> mat{[1,2]}{[1,2]} := [[0,1],[1,0]] * One(F);;
gap> M := GModuleByMats([ImmutableMatrix(F, mat)], F);;
gap> d := MTX.Indecomposition(M);;
gap> Collected(List(d, x -> x[2].dimension));
[ [ 1, 98 ], [ 2, 1 ] ]
gap> RankMat(Concatenation(List(d, x -> x[1])));
100
gap> ForAll(d, x -> RankMat(Concatenation(x[1], x[1] * mat)) = Length(x[1]));
true
gap> SortedList(List(MTX.HomogeneousComponents(M), x -> Length(x.indices)));
[ 1, 98 ]

# a semisimple module
gap> M := RegularModule(SymmetricGroup(4), GF(5))[2];;
gap> d := MTX.Indecomposition(M);;
gap> Collected(List(d, x -> x[2].dimension));
[ [ 1, 2 ], [ 2, 2 ], [ 3, 6 ] ]
gap> SortedList(List(MTX.HomogeneousComponents(M), x -> Length(x.indices)));
[ 1, 1, 2, 3, 3 ]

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
