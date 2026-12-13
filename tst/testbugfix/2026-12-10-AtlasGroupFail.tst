# TomDataMaxesAlmostSimple, and hence MaximalSubgroupClassReps, ran into an
# error if AtlasGroup returned fail
gap> START_TEST("2026-12-10-AtlasGroupFail.tst");
gap> if TestPackageAvailability("atlasrep") <> fail and
>       LoadPackage("atlasrep", false) <> fail then
>      oldAtlasGroup:= AtlasGroup;
>      MakeReadWriteGlobal("AtlasGroup");
>      AtlasGroup:= x -> fail;
>      G:= Image(RegularActionHomomorphism(AlternatingGroup(5)));
>      # bypass the table of marks, so that the AtlasRep branch is reached
>      SetTomDataAlmostSimpleRecognition(G, fail);
>      if TomDataMaxesAlmostSimple(G) <> fail then
>        Print("unexpected result\n");
>      fi;
>      AtlasGroup:= oldAtlasGroup;
>      MakeReadOnlyGlobal("AtlasGroup");
>    fi;
gap> STOP_TEST("2026-12-10-AtlasGroupFail.tst");
