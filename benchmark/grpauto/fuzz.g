#############################################################################
##
##  This file is part of GAP, a system for computational discrete algebra.
##
##  Copyright of GAP belongs to its developers, whose names are too numerous
##  to list here. Please refer to the COPYRIGHT file for details.
##
##  SPDX-License-Identifier: GPL-2.0-or-later
##
##  A randomized correctness test of AutomorphismGroup and IsomorphismGroups,
##  not a benchmark. For random groups G of order at most 200 from the small
##  groups library, as pc group and as permutation group, it compares
##
##  - the orders of AutomorphismGroup( G ), and for solvable G of
##    AutomorphismGroupSolvableGroup( G ), with the number of automorphisms
##    found by brute force (AUTB_V_AutSearch in verify.g);
##  - IsomorphismGroups, also with the option NoPrecomputedData, and
##    PatheticIsomorphism for G and a random copy of G, which must give
##    isomorphisms, and for G and another random group of the same order,
##    which must give fail unless the two are isomorphic.
##
##  PatheticIsomorphism is called directly as IsomorphismGroups uses it for
##  solvable groups only if their order is above 2000. Run it in this
##  directory with a seed and a number of groups:
##
##      gap -q -A --quitonbreak -c 'AUTB_FUZZ := [ 1, 20 ];;' fuzz.g
##
##  It prints a line with the time for each group, one for each wrong
##  answer, and a summary at the end.
##

Read( "verify.g" );

AUTB_FuzzGroup := function( n, i, perm )
    local G;

    G := SmallGroup( n, i );
    if perm then
        G := Image( IsomorphismPermGroup( G ) );
        G := Group( GeneratorsOfGroup( G ), One( G ) );
    fi;
    return G;
end;

AUTB_Fuzz := function( seed, count )
    local checks, wrong, report, k, n, i, j, perm, ms, G, aut, H, K, iso, f;

    AUTB_Reseed( seed );
    checks := 0;
    wrong := 0;
    report := function( what, got, expected )
        checks := checks + 1;
        if got <> expected then
            wrong := wrong + 1;
            Print( "WRONG ", what, " for SmallGroup(", n, ",", i, ")",
                   " perm ", perm, ": ", got, " instead of ", expected, "\n" );
        fi;
    end;

    for k in [ 1 .. count ] do
        repeat
            n := Random( [ 12 .. 200 ] );
        until not IsPrimeInt( n ) and NrSmallGroups( n ) > 1;
        i := Random( [ 1 .. NrSmallGroups( n ) ] );
        perm := Random( [ false, true ] );
        Print( "# SmallGroup(", n, ",", i, ") perm ", perm, ": " );
        ms := Runtime( );

        # automorphism group orders
        aut := AUTB_V_AutSearch( AUTB_FuzzGroup( n, i, perm ), 10 ^ 7 );
        if aut <> fail then
            report( "AutomorphismGroup",
                    Size( AutomorphismGroup( AUTB_FuzzGroup( n, i, perm ) ) ),
                    aut );
            G := AUTB_FuzzGroup( n, i, perm );
            if IsSolvableGroup( G ) then
                report( "AutomorphismGroupSolvableGroup",
                        Size( AutomorphismGroupSolvableGroup( G ) ), aut );
            fi;
        fi;

        # an isomorphic copy, and another group of the same order
        for f in [ G -> IsomorphismGroups( G[1], G[2] ),
                   G -> IsomorphismGroups( G[1], G[2] : NoPrecomputedData ),
                   G -> PatheticIsomorphism( G[1], G[2] ) ] do
            G := AUTB_FuzzGroup( n, i, perm );
            H := AUTB_Copy( G );
            report( "isomorphism to a copy",
                    AUTB_CheckIso( [ G, H ], f( [ G, H ] ) ), "iso" );
            j := Random( [ 1 .. NrSmallGroups( n ) ] );
            G := AUTB_FuzzGroup( n, i, perm );
            K := AUTB_FuzzGroup( n, j, not perm );
            iso := AUTB_CheckIso( [ G, K ], f( [ G, K ] ) );
            if i = j then
                report( Concatenation( "isomorphism to number ", String( j ) ),
                        iso, "iso" );
            else
                report( Concatenation( "isomorphism to number ", String( j ) ),
                        iso, "fail" );
            fi;
        od;
        Print( Runtime( ) - ms, " ms\n" );
    od;
    Print( "fuzz: seed ", seed, ", ", count, " groups, ", checks, " checks, ",
           wrong, " wrong\n" );
end;

AUTB_Fuzz( AUTB_FUZZ[1], AUTB_FUZZ[2] );
QuitGap( 0 );
