#@local f,g,x
gap> START_TEST("rational-matrix-group-objects.tst");
gap> f := CF(3);;
gap> for x in [1/2,E(3)] do
>      g := Group([NewMatrix(IsPlistMatrixRep,f,1,[[x]])]);
>      Print(IsRationalMatrixGroup(g),"\n");
>    od;
true
false
gap> STOP_TEST("rational-matrix-group-objects.tst");
