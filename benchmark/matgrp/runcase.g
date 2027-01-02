#############################################################################
##
##  This file is part of GAP, a system for computational discrete algebra.
##
##  Copyright of GAP belongs to its developers, whose names are too numerous
##  to list here. Please refer to the COPYRIGHT file for details.
##
##  SPDX-License-Identifier: GPL-2.0-or-later
##
##  Runs one case of cases.g and prints its time and result. ../run.py
##  calls this in this directory, for each case and seed, as
##
##      gap -q -A --quitonbreak
##          -c 'BENCHMARK_CASE := "<name>";; BENCHMARK_SEED := <seed>;;'
##          runcase.g
##
##  and reads the line "@RESULT <ms> <result>" it prints, with tabs between
##  the fields. With BENCHMARK_CASE := fail, a line "@CASE <name>" is
##  printed for each case instead.
##

# library code that adapts to how long something took would otherwise make
# the same computation differ from run to run
SetUserPreference( "ReproducibleBehaviour", true );

# so that GAP does not break the lines printed below
SizeScreen( [ 4096 ] );

Read( "cases.g" );

MATGRPB_Reseed := function( seed )
    Reset( GlobalMersenneTwister, seed );
    Reset( GlobalRandomSource, seed );
end;

MATGRPB_RunCase := function( name, seed )
    local case, G, ms, result;

    case := MATGRPB_Case( name );
    if case = fail then
        Error( "there is no case named ", name );
    fi;

    # the group is the same for every seed, which only affects the
    # reduction and the presentation that IsFinite chooses
    MATGRPB_Reseed( 1 );
    G := case.setup( );

    MATGRPB_Reseed( seed );
    ms := Runtime( );
    result := IsFinite( G );
    ms := Runtime( ) - ms;

    Print( "@RESULT\t", ms, "\t", result, "\n" );
end;

if BENCHMARK_CASE = fail then
    Perform( MATGRPB_CASES, function( case )
        Print( "@CASE\t", case.name, "\n" );
    end );
else
    MATGRPB_RunCase( BENCHMARK_CASE, BENCHMARK_SEED );
fi;
QuitGap( 0 );
