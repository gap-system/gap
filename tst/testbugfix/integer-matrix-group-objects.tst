#@local a,g
gap> START_TEST("integer-matrix-group-objects.tst");
gap> for a in [[[1,2],[0,1]],[[1,0],[0,2]],[[1,1/2],[0,1]]] do
>      g := Group([NewMatrix(IsPlistMatrixRep,Rationals,2,a)]);
>      Print(IsIntegerMatrixGroup(g),"\n");
>    od;
true
false
false
gap> STOP_TEST("integer-matrix-group-objects.tst");
