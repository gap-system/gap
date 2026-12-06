#@local f,m,t
gap> START_TEST("row-independent-echelon");
gap> f:=GF(3);; m:=NewMatrix(IsGenericMatrixRep,f,2,[[1,2],[2,1]]*One(f));;
gap> [RankMat(m),SemiEchelonMat(m).heads];
[ 1, [ 1, 0 ] ]
gap> t:=SemiEchelonMatTransformation(m);;
gap> [List(t.coeffs[1]*Unpack(m)),List(t.vectors[1]),IsZero(t.relations[1]*Unpack(m))];
[ [ Z(3)^0, Z(3) ], [ Z(3)^0, Z(3) ], true ]
gap> STOP_TEST("row-independent-echelon");
