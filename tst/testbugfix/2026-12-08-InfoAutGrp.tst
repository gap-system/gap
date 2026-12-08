# AutomorphismGroupSolvableGroup ran into an error at info level 2 of
# InfoAutGrp, in an Info statement using an unbound variable.
gap> START_TEST("2026-12-08-InfoAutGrp.tst");
gap> G:=Image(IsomorphismPcGroup(SL(2,3)));;
gap> lev:=InfoLevel(InfoAutGrp);;
gap> SetInfoLevel(InfoAutGrp,2);
gap> SetInfoHandler(InfoAutGrp,Ignore);
gap> Size(AutomorphismGroupSolvableGroup(G));
24
gap> SetInfoLevel(InfoAutGrp,lev);
gap> SetInfoHandler(InfoAutGrp,DefaultInfoHandler);
gap> STOP_TEST("2026-12-08-InfoAutGrp.tst");
