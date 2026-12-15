#############################################################################
##
##  Tests that a temporary directory lies in a directory locked with flock(2).
##  systemd-tmpfiles does not age out a locked directory or anything below
##  it, so the directory survives a long GAP session.
##
gap> START_TEST("tmpdirlock.tst");

#@if not ARCH_IS_WINDOWS() and PathSystemProgram("flock") <> fail
gap> parent := Filename(DirectoryTemporary(), "..");;
gap> Process(DirectoryCurrent(), PathSystemProgram("flock"), InputTextNone(),
>            OutputTextNone(), ["--nonblock", "--exclusive", parent, "true"]);
1
#@fi

#
gap> STOP_TEST("tmpdirlock.tst");
