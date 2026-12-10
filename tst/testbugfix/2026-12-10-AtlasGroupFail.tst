# MaximalSubgroupClassReps ran into an error if AtlasGroup returned fail
gap> START_TEST("2026-12-10-AtlasGroupFail.tst");
gap> if TestPackageAvailability("atlasrep") <> fail and
>       LoadPackage("atlasrep", false) <> fail then
>      oldAtlasGroup:= AtlasGroup;
>      MakeReadWriteGlobal("AtlasGroup");
>      AtlasGroup:= x -> fail;
>      G:= Image(RegularActionHomomorphism(AlternatingGroup(5)));
>      if SortedList(List(MaximalSubgroupClassReps(G), Size)) <> [ 6, 10, 12 ] then
>        Print("wrong maximal subgroups\n");
>      fi;
>      AtlasGroup:= oldAtlasGroup;
>      MakeReadOnlyGlobal("AtlasGroup");
>    fi;
gap> STOP_TEST("2026-12-10-AtlasGroupFail.tst"); 