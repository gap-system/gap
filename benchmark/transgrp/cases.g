#############################################################################
##
##  This file is part of GAP, a system for computational discrete algebra.
##
##  Copyright of GAP belongs to its developers, whose names are too numerous
##  to list here. Please refer to the COPYRIGHT file for details.
##
##  SPDX-License-Identifier: GPL-2.0-or-later
##
##  The benchmark cases for constructing transitive groups, see README.md.
##  The case construct/deg<n> times MakeTransitiveGroups( <n> ) from
##  examine4 and records the number of groups it returns.
##
##  To try a case by hand, start GAP in this directory and enter
##
##      gap> Read( "cases.g" );
##      gap> Length( MakeTransitiveGroups( 12 ) );  time;
##

if LoadPackage( "transgrp", false ) <> true
   or LoadPackage( "primgrp", false ) <> true then
    Error( "the cases need the packages transgrp and primgrp" );
fi;

InfoAli := NewInfoClass( "InfoAli" );
Read( "pnormea.g" );
Read( "mintransind.g" );
Read( "examine4" );

TRANSB_CASES := List( [ 12, 16, 20 ],
    n -> rec( name := Concatenation( "construct/deg", String( n ) ),
              degree := n ) );

TRANSB_Case := name -> First( TRANSB_CASES, case -> case.name = name );
