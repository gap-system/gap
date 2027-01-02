#############################################################################
##
##  This file is part of GAP, a system for computational discrete algebra.
##
##  Copyright of GAP belongs to its developers, whose names are too numerous
##  to list here. Please refer to the COPYRIGHT file for details.
##
##  SPDX-License-Identifier: GPL-2.0-or-later
##
##  The benchmark cases for `IsFinite` of cyclotomic matrix groups, see
##  README.md. A case is added by
##
##      MATGRPB_AddCase( <name>, <setup> )
##
##  The function setup() builds the group and is not timed; `IsFinite` of
##  that group is timed, and its value is the result of the case.
##
##  To try a case by hand, start GAP in this directory and enter
##
##      gap> Read( "cases.g" );
##      gap> G := MATGRPB_Case( "infinite/SL2Z" ).setup( );;
##      gap> IsFinite( G );  time;
##

if LoadPackage( "smallgrp", false ) <> true then
    Error( "the cases need the package smallgrp" );
fi;

MATGRPB_CASES := [];

MATGRPB_AddCase := function( name, setup )
    if ForAny( MATGRPB_CASES, case -> case.name = name ) then
        Error( "there are two cases named ", name );
    fi;
    Add( MATGRPB_CASES, rec( name := name, setup := setup ) );
end;

MATGRPB_Case := name -> First( MATGRPB_CASES, case -> case.name = name );

# "imf/2-1-1" for MATGRPB_Name( "imf", [ 2, 1, 1 ] )
MATGRPB_Name := function( family, parts )
    return Concatenation( family, "/",
                          JoinStringsWithSeparator( List( parts, String ),
                                                    "-" ) );
end;

MATGRPB_ImfGens :=
    { n, q, z } -> GeneratorsOfGroup( ImfMatrixGroup( n, q, z ) );

MATGRPB_Transvection := function( n )
    local m;
    m := IdentityMat( n );
    m[1][2] := 1;
    return m;
end;

# Each setup function must capture its own parameters, so the groups may
# not be built inline in the loops below.

MATGRPB_Imf := { n, q, z } -> { } -> Group( MATGRPB_ImfGens( n, q, z ) );

# finite, not rational: forces a blow-up
MATGRPB_Cyc := { n, q, z, k } -> { } -> Group( Concatenation(
    MATGRPB_ImfGens( n, q, z ), [ E(k) * IdentityMat( n ) ] ) );

# finite cyclotomic, from a representation
MATGRPB_Rep := function( id1, id2 )
    return function( )
        local G, rep;
        G := SmallGroup( id1, id2 );
        rep := Last( IrreducibleRepresentations( G ) );
        return Group( List( GeneratorsOfGroup( G ), g -> ImageElm( rep, g ) ) );
    end;
end;

# infinite, rational
MATGRPB_ImfTransvection := { n, q, z } -> { } -> Group( Concatenation(
    MATGRPB_ImfGens( n, q, z ), [ MATGRPB_Transvection( n ) ] ) );

# infinite, with non-integral inverses
MATGRPB_ImfScaling := { n, q, z } -> { } -> Group( Concatenation(
    MATGRPB_ImfGens( n, q, z ), [ 2 * IdentityMat( n ) ] ) );

# infinite and not rational
MATGRPB_CycTransvection := { n, q, z, k } -> { } -> Group( Concatenation(
    MATGRPB_ImfGens( n, q, z ),
    [ E(k) * IdentityMat( n ), MATGRPB_Transvection( n ) ] ) );

# finite, but varied presentations
MATGRPB_RandSub := function( n, q, z, seed )
    return function( )
        local G;
        Reset( GlobalMersenneTwister, seed );
        G := ImfMatrixGroup( n, q, z );
        return Group( List( [ 1, 2 ], i -> PseudoRandom( G ) ) );
    end;
end;

#############################################################################
##
##  imf: the irreducible maximal finite subgroups of GL(n,Z), finite and
##  rational
##
for n in [ 2 .. 9 ] do
    for q in [ 1 .. ImfNumberQClasses( n ) ] do
        for z in [ 1 .. ImfNumberZClasses( n, q ) ] do
            MATGRPB_AddCase( MATGRPB_Name( "imf", [ n, q, z ] ),
                            MATGRPB_Imf( n, q, z ) );
        od;
    od;
od;
for t in [ [ 10, 1, 1 ], [ 10, 5, 1 ], [ 10, 15, 2 ], [ 11, 1, 1 ],
           [ 11, 2, 3 ], [ 12, 1, 1 ], [ 12, 7, 1 ], [ 13, 1, 1 ] ] do
    MATGRPB_AddCase( MATGRPB_Name( "imf", t ), CallFuncList( MATGRPB_Imf, t ) );
od;

#############################################################################
##
##  cyc: imf groups times a root of unity, finite but not rational
##
for t in [ [ 2, 1, 1, 3 ], [ 2, 1, 1, 5 ], [ 2, 2, 1, 8 ], [ 3, 1, 1, 7 ],
           [ 3, 1, 2, 5 ], [ 4, 1, 1, 3 ], [ 4, 3, 1, 5 ], [ 4, 5, 1, 12 ],
           [ 5, 1, 1, 3 ], [ 6, 1, 1, 4 ], [ 6, 6, 1, 3 ], [ 8, 1, 1, 3 ] ] do
    MATGRPB_AddCase( Concatenation( MATGRPB_Name( "cyc", t{[1..3]} ), "-E",
                                   String( t[4] ) ),
                    CallFuncList( MATGRPB_Cyc, t ) );
od;

#############################################################################
##
##  rep: finite cyclotomic groups, from the last irreducible representation
##  of a small group
##
for t in [ [ 8, 3 ], [ 12, 3 ], [ 16, 13 ], [ 20, 3 ], [ 24, 3 ], [ 24, 12 ],
           [ 36, 9 ], [ 48, 28 ], [ 60, 5 ], [ 64, 138 ] ] do
    MATGRPB_AddCase( MATGRPB_Name( "rep", t ), CallFuncList( MATGRPB_Rep, t ) );
od;

#############################################################################
##
##  infinite: rational groups containing a transvection, a scaling or a
##  free subgroup
##
MATGRPB_AddCase( "infinite/SL2Z",
    { } -> Group( [ [ 1, 1 ], [ 0, 1 ] ], [ [ 0, -1 ], [ 1, 0 ] ] ) );
MATGRPB_AddCase( "infinite/SL3Z",
    { } -> Group( [ [ 1, 1, 0 ], [ 0, 1, 0 ], [ 0, 0, 1 ] ],
                  [ [ 0, 0, 1 ], [ 1, 0, 0 ], [ 0, 1, 0 ] ],
                  [ [ -1, 0, 0 ], [ 0, -1, 0 ], [ 0, 0, 1 ] ] ) );
MATGRPB_AddCase( "infinite/sanov-free",
    { } -> Group( [ [ 1, 2 ], [ 0, 1 ] ], [ [ 1, 0 ], [ 2, 1 ] ] ) );
MATGRPB_AddCase( "infinite/heisenberg",
    { } -> Group( [ [ 1, 1, 0 ], [ 0, 1, 0 ], [ 0, 0, 1 ] ],
                  [ [ 1, 0, 0 ], [ 0, 1, 1 ], [ 0, 0, 1 ] ] ) );
MATGRPB_AddCase( "infinite/scaling-2I",
    { } -> Group( [ [ 2, 0 ], [ 0, 1 ] ], [ [ 0, 1 ], [ 1, 0 ] ] ) );
for n in [ 4, 6, 8, 9 ] do
    MATGRPB_AddCase(
        Concatenation( MATGRPB_Name( "infinite", [ "imf", n, 1, 1 ] ),
                       "+transvection" ),
        MATGRPB_ImfTransvection( n, 1, 1 ) );
    MATGRPB_AddCase(
        Concatenation( MATGRPB_Name( "infinite", [ "imf", n, 1, 1 ] ),
                       "+scaling" ),
        MATGRPB_ImfScaling( n, 1, 1 ) );
od;

#############################################################################
##
##  cyc-infinite: infinite and not rational, the shape reported in issue
##  #6563
##
MATGRPB_AddCase( "cyc-infinite/E3",
    { } -> Group( [ [ E(3), 0 ], [ 0, 1 ] ], [ [ 1, 1 ], [ 0, 1 ] ] ) );
MATGRPB_AddCase( "cyc-infinite/E5",
    { } -> Group( [ [ E(5), 0 ], [ 0, 1 ] ], [ [ 1, 2 ], [ 0, 1 ] ] ) );
for t in [ [ 4, 1, 1, 3 ], [ 6, 1, 1, 3 ], [ 4, 3, 1, 5 ] ] do
    MATGRPB_AddCase(
        Concatenation( MATGRPB_Name( "cyc-infinite",
                                    Concatenation( [ "imf" ], t{[1..3]} ) ),
                       "-E", String( t[4] ), "+transvection" ),
        CallFuncList( MATGRPB_CycTransvection, t ) );
od;

# the group of issue #6563; see tst/testbugfix/2026-09-08-issue-6563.tst
MATGRPB_AddCase( "cyc-infinite/issue6563", function( )
    local mats;
    mats:= [];;
    mats[1]:= [[-1,0,0,0],[0,1,0,0],[0,0,1,0],[0,0,0,1]];;
    mats[2]:= [
      [-1/2*E(7)-1/2*E(7)^6,1/2*E(28)^3-1/2*E(28)^11,0,0],
      [1/2*E(28)^3-1/2*E(28)^11,1/2*E(7)+1/2*E(7)^6,0,0],
      [0,0,1,0],[0,0,0,1]];;
    mats[3]:= [
    [1/2,
     -5/14*E(28)^3+5/14*E(28)^11+3/14*E(28)^15+1/14*E(28)^19-1/14*E(28)^23
     -3/14*E(28)^27,
     4/7*E(56)^5+9/14*E(56)^13-9/14*E(56)^15-4/7*E(56)^23+9/14*E(56)^29
     -15/28*E(56)^31+4/7*E(56)^37-15/28*E(56)^39+15/28*E(56)^45-4/7*E(56)^47
     +15/28*E(56)^53-9/14*E(56)^55,
     -3/7*E(56)^5-5/14*E(56)^13+5/14*E(56)^15+3/7*E(56)^23-5/14*E(56)^29
     +13/28*E(56)^31-3/7*E(56)^37+13/28*E(56)^39-13/28*E(56)^45+3/7*E(56)^47
     -13/28*E(56)^53+5/14*E(56)^55],
    [-5/14*E(28)^3+5/14*E(28)^11+3/14*E(28)^15+1/14*E(28)^19-1/14*E(28)^23
     -3/14*E(28)^27,
     -9/14*E(7)-1/14*E(7)^2+3/14*E(7)^3+3/14*E(7)^4-1/14*E(7)^5-9/14*E(7)^6,
     1/7*E(56)^5+5/14*E(56)^13-5/14*E(56)^15-1/7*E(56)^23-5/14*E(56)^29
     -1/28*E(56)^31-1/7*E(56)^37+1/28*E(56)^39-1/28*E(56)^45+1/7*E(56)^47
     +1/28*E(56)^53+5/14*E(56)^55,
     -2/7*E(56)^5-5/14*E(56)^13+5/14*E(56)^15+2/7*E(56)^23+5/14*E(56)^29
     +3/28*E(56)^31+2/7*E(56)^37-3/28*E(56)^39+3/28*E(56)^45-2/7*E(56)^47
     -3/28*E(56)^53-5/14*E(56)^55],
    [4/7*E(56)^5+9/14*E(56)^13-9/14*E(56)^15-4/7*E(56)^23+9/14*E(56)^29
     -15/28*E(56)^31+4/7*E(56)^37-15/28*E(56)^39+15/28*E(56)^45-4/7*E(56)^47
     +15/28*E(56)^53-9/14*E(56)^55,
     1/7*E(56)^5+5/14*E(56)^13-5/14*E(56)^15-1/7*E(56)^23-5/14*E(56)^29
     -1/28*E(56)^31-1/7*E(56)^37+1/28*E(56)^39-1/28*E(56)^45+1/7*E(56)^47
     +1/28*E(56)^53+5/14*E(56)^55,
     19/28*E(7)+5/14*E(7)^2+3/14*E(7)^3+3/14*E(7)^4+5/14*E(7)^5+19/28*E(7)^6,
     -25/28*E(7)-13/14*E(7)^2-13/14*E(7)^3-13/14*E(7)^4-13/14*E(7)^5
     -25/28*E(7)^6],
    [3/7*E(56)^5+5/14*E(56)^13-5/14*E(56)^15-3/7*E(56)^23+5/14*E(56)^29
     -13/28*E(56)^31+3/7*E(56)^37-13/28*E(56)^39+13/28*E(56)^45-3/7*E(56)^47
     +13/28*E(56)^53-5/14*E(56)^55,
     2/7*E(56)^5+5/14*E(56)^13-5/14*E(56)^15-2/7*E(56)^23-5/14*E(56)^29
     -3/28*E(56)^31-2/7*E(56)^37+3/28*E(56)^39-3/28*E(56)^45+2/7*E(56)^47
     +3/28*E(56)^53+5/14*E(56)^55,
     25/28*E(7)+13/14*E(7)^2+13/14*E(7)^3+13/14*E(7)^4+13/14*E(7)^5
     +25/28*E(7)^6,
     -43/28*E(7)-25/14*E(7)^2-27/14*E(7)^3-27/14*E(7)^4-25/14*E(7)^5
     -43/28*E(7)^6]];;
    return Group( mats );
end );

#############################################################################
##
##  randsub: random 2-generator subgroups of imf groups, finite with varied
##  presentations
##
for t in [ [ 6, 1, 1 ], [ 8, 1, 1 ], [ 8, 3, 1 ], [ 9, 1, 1 ], [ 10, 1, 1 ],
           [ 6, 4, 1 ], [ 7, 1, 1 ], [ 5, 2, 1 ] ] do
    for seed in [ 1, 2 ] do
        MATGRPB_AddCase( Concatenation( MATGRPB_Name( "randsub", t ), "-s",
                                       String( seed ) ),
                        MATGRPB_RandSub( t[1], t[2], t[3], seed ) );
    od;
od;
