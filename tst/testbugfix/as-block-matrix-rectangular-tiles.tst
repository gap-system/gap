#@local m
gap> START_TEST("as-block-matrix-rectangular-tiles.tst");
gap> m:=[[1,2,3,4],[5,6,7,8]];;
gap> List([[1,4],[2,2]],d->MatrixByBlockMatrix(AsBlockMatrix(m,d[1],d[2]))=m);
[ true, true ]
gap> STOP_TEST("as-block-matrix-rectangular-tiles.tst");
