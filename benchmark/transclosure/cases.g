#############################################################################
##
##  This file is part of GAP, a system for computational discrete algebra.
##
##  Copyright of GAP belongs to its developers, whose names are too numerous
##  to list here. Please refer to the COPYRIGHT file for details.
##
##  SPDX-License-Identifier: GPL-2.0-or-later
##
##  The benchmark cases for TransitiveClosureBinaryRelation, see README.md.
##  The case grigorchuk/<i> builds the relation given by the transitions of
##  GrigorchukMachine^<i> from the package FR, which is not timed, and
##  times its transitive closure. The result is the number of pairs in it.
##
##  To try a case by hand, start GAP in this directory and enter
##
##      gap> Read( "cases.g" );
##      gap> r := TCLOSB_Relation( 6 );;
##      gap> TransitiveClosureBinaryRelation( r );;  time;
##

if LoadPackage( "fr", false ) <> true then
    Error( "the cases need the package fr" );
fi;

TCLOSB_CASES := List( [ 5 .. 7 ],
    i -> rec( name := Concatenation( "grigorchuk/", String( i ) ),
              power := i ) );

TCLOSB_Case := name -> First( TCLOSB_CASES, case -> case.name = name );

TCLOSB_Relation :=
    i -> BinaryRelationOnPointsNC( ( GrigorchukMachine ^ i )!.transitions );
