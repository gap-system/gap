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

AUTB_RunCase := function( name, seed )
    local case, input, ms, value, result;

    case := AUTB_Case( name );
    if case = fail then
        Error( "there is no case named ", name );
    fi;

    # the input is the same for every seed, which only affects the
    # computation
    AUTB_Reseed( 1 );
    input := case.setup( );

    AUTB_Reseed( seed );
    ms := Runtime( );
    value := case.run( input );
    ms := Runtime( ) - ms;

    if case.check = fail then
        result := value;
    else
        result := case.check( input, value );
    fi;
    Print( "@RESULT\t", ms, "\t", result, "\n" );
end;

if BENCHMARK_CASE = fail then
    Perform( AUTB_CASES, function( case )
        Print( "@CASE\t", case.name, "\n" );
    end );
else
    AUTB_RunCase( BENCHMARK_CASE, BENCHMARK_SEED );
fi;
QuitGap( 0 );
