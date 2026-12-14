# IsomorphismFpGroup for nonabelian simple permutation groups, and hence
# NormalSubgroups, ran into Read(fail) if the data files of the PerfGrp
# package were missing
#@if IsPackageMarkedForLoading("perfgrp", "")
gap> START_TEST("2026-12-14-PerfGrp-no-data.tst");

# point the package at an empty directory, as in a fresh session
gap> saved:= [ GAPInfo.PackagesLoaded.perfgrp, PERFRec ];;
gap> entry:= ShallowCopy(saved[1]);;
gap> entry[1]:= Filename(DirectoryTemporary(), "");;
gap> GAPInfo.PackagesLoaded.perfgrp:= entry;;
gap> PERFRec:= fail;;
gap> G:= PSL(2,7);;
gap> Size(Image(IsomorphismFpGroup(G)));
168
gap> Length(NormalSubgroups(DirectProduct(G, CyclicGroup(IsPermGroup, 2))));
4
gap> GAPInfo.PackagesLoaded.perfgrp:= saved[1];;
gap> PERFRec:= saved[2];;
gap> STOP_TEST("2026-12-14-PerfGrp-no-data.tst");
#@fi
