#############################################################################
##
##  This file is part of GAP, a system for computational discrete algebra.
##
##  Copyright of GAP belongs to its developers, whose names are too numerous
##  to list here. Please refer to the COPYRIGHT file for details.
##
##  SPDX-License-Identifier: GPL-2.0-or-later
##
##  The benchmark cases for automorphism groups and isomorphism tests, see
##  README.md. A case is added by
##
##      AUTB_AddCase( <name>, <setup>, <run>[, <check>] )
##
##  The function setup() builds the input and is not timed. The function
##  run( input ) is timed. What is recorded as the result of the case is
##  check( input, value ) for the value returned by run, or that value if
##  there is no check; it should change if the answer were wrong. The check
##  is not timed.
##
##  Most cases are added by AUTB_Group, for the automorphism group of a
##  group and an isomorphism to a copy of it, and by AUTB_Pair, for an
##  isomorphism test of two given groups.
##
##  To try a case by hand, start GAP in this directory and enter
##
##      gap> Read( "cases.g" );
##      gap> case := AUTB_Case( "simple/m12.AutomorphismGroup" );;
##      gap> input := case.setup( );;
##      gap> case.run( input );  time;
##

if LoadPackage( "smallgrp", false ) <> true
   or LoadPackage( "transgrp", false ) <> true
   or LoadPackage( "primgrp", false ) <> true
   or LoadPackage( "perfgrp", false ) <> true
   or LoadPackage( "autpgrp", false ) <> true then
    Error( "the cases need the packages smallgrp, transgrp, primgrp, ",
           "perfgrp and autpgrp" );
fi;

AUTB_CASES := [];

AUTB_AddCase := function( name, setup, run, check... )
    if ForAny( AUTB_CASES, case -> case.name = name ) then
        Error( "there are two cases named ", name );
    fi;
    Add( AUTB_CASES, rec( name := name, setup := setup, run := run,
                          check := Concatenation( check, [ fail ] )[1] ) );
    return name;
end;

AUTB_Case := name -> First( AUTB_CASES, case -> case.name = name );

AUTB_Reseed := function( seed )
    Reset( GlobalMersenneTwister, seed );
    Reset( GlobalRandomSource, seed );
end;

AUTB_ReadData := name -> ReadAsFunction( Concatenation( "data/", name ) )( );

# a function returning <f>( <args> ), to be used as setup. Cases added in a
# loop must get their functions from a call like this: a function created
# in the loop body itself sees the last value of the loop variable.
AUTB_Make := function( f, args... )
    return function( )
        return CallFuncList( f, args );
    end;
end;

#############################################################################
##
##  Constructing groups
##

# <n> random elements generating <G>
AUTB_RandomGenerators := function( G, n )
    local gens;

    repeat
        gens := List( [ 1 .. n ], i -> PseudoRandom( G ) );
    until Size( SubgroupNC( G, gens ) ) = Size( G );
    return gens;
end;

# a group isomorphic to <G>, given differently: a permutation group or
# matrix group conjugated by a random permutation or matrix, or a pc group
# with the pc presentation that IsomorphismPcGroup finds for a permutation
# group; in each case by random generators, so that no attribute of <G>
# carries over
AUTB_Copy := function( G )
    local n, x, P;

    n := Maximum( 2, Length( SmallGeneratingSet( G ) ) );
    if IsPermGroup( G ) then
        x := Random( SymmetricGroup( MovedPoints( G ) ) );
        return GroupWithGenerators(
                   List( AUTB_RandomGenerators( G, n ), g -> g ^ x ) );
    elif IsMatrixGroup( G ) then
        x := RandomInvertibleMat( DimensionOfMatrixGroup( G ),
                                  FieldOfMatrixGroup( G ) );
        return GroupWithGenerators(
                   List( AUTB_RandomGenerators( G, n ), g -> g ^ x ) );
    elif IsPcGroup( G ) then
        P := Image( IsomorphismPermGroup( G ) );
        P := GroupWithGenerators( AUTB_RandomGenerators( P, n ) );
        return Image( IsomorphismPcGroup( P ) );
    fi;
    Error( "cannot copy ", G );
end;

AUTB_PcGroup := G -> Image( IsomorphismPcGroup( G ) );

AUTB_PermGroup := G -> Image( IsomorphismPermGroup( G ) );

# the direct product of the groups in the list <L>: of pc groups if they
# all are pc groups, or are solvable and not all permutation groups;
# otherwise of permutation groups
AUTB_DirectProduct := function( L )
    if ForAll( L, IsPermGroup ) or ForAll( L, IsPcGroup ) then
        return DirectProduct( L );
    elif ForAll( L, IsSolvableGroup ) then
        return DirectProduct( List( L, function( G )
            if IsPcGroup( G ) then
                return G;
            fi;
            return AUTB_PcGroup( G );
        end ) );
    fi;
    return DirectProduct( List( L, function( G )
        if IsPermGroup( G ) then
            return G;
        fi;
        return AUTB_PermGroup( G );
    end ) );
end;

AUTB_Power := { G, k } -> AUTB_DirectProduct( ListWithIdenticalEntries( k, G ) );

# the primitive groups of degree <n> and order <size>
AUTB_Primitives := function( n, size )
    return Filtered( List( [ 1 .. NrPrimitiveGroups( n ) ],
                           i -> PrimitiveGroup( n, i ) ),
                     G -> Size( G ) = size );
end;

AUTB_Primitive := { n, size } -> AUTB_Primitives( n, size )[1];

# AGL(1,q), or AGammaL(1,q) if <gamma>, acting on GF(q)
AUTB_AGL1 := function( q, gamma )
    local F, elms, gens;

    F := GF( q );
    elms := AsSSortedList( F );
    gens := [ PermList( List( elms, x -> Position( elms, x * Z( q ) ) ) ),
              PermList( List( elms, x -> Position( elms, x + One( F ) ) ) ) ];
    if gamma then
        Add( gens, PermList( List( elms, x -> Position( elms,
                       x ^ Characteristic( F ) ) ) ) );
    fi;
    return Group( gens );
end;

# the largest p-group of class <c> with <d> generators
AUTB_PQuotient := { d, p, c } ->
    Image( EpimorphismPGroup( FreeGroup( d ), p, c ) );

#############################################################################
##
##  Computations
##

AUTB_SizeAut := G -> Size( AutomorphismGroup( G ) );

AUTB_Isomorphism := pair -> IsomorphismGroups( pair[1], pair[2] );

# what is recorded for the result <iso> of IsomorphismGroups( G, H ), for
# <pair> = [ G, H ]: "fail", or "iso" if <iso> is an isomorphism
AUTB_CheckIso := function( pair, iso )
    local G, H, gens, imgs, hom;

    if iso = fail then
        return "fail";
    fi;
    G := pair[1];
    H := pair[2];
    gens := GeneratorsOfGroup( G );
    imgs := List( gens, g -> ImagesRepresentative( iso, g ) );
    if not ForAll( imgs, h -> h in H ) then
        return "not into H";
    fi;
    hom := GroupHomomorphismByImages( G, H, gens, imgs );
    if hom = fail then
        return "not a homomorphism";
    elif not IsBijective( hom ) then
        return "not bijective";
    fi;
    return "iso";
end;

# Add the cases <family>/<name>.AutomorphismGroup, the order of the
# automorphism group of the group returned by <make>(), and, unless <opt>
# has iso := false, <family>/<name>.IsomorphismGroups, an isomorphism to a
# random copy of the group, see AUTB_Copy.
AUTB_Group := function( family, name, make, opt... )
    local prefix;

    opt := Concatenation( opt, [ rec( ) ] )[1];
    prefix := Concatenation( family, "/", name, "." );
    AUTB_AddCase( Concatenation( prefix, "AutomorphismGroup" ),
                  make, AUTB_SizeAut );
    if not IsBound( opt.iso ) or opt.iso then
        AUTB_AddCase( Concatenation( prefix, "IsomorphismGroups" ),
                      function( )
                          local G;
                          G := make( );
                          return [ G, AUTB_Copy( G ) ];
                      end,
                      AUTB_Isomorphism, AUTB_CheckIso );
    fi;
end;

# Add the case <family>/<name>.IsomorphismGroups for the groups returned by
# <makeG>() and <makeH>().
AUTB_Pair := function( family, name, makeG, makeH )
    AUTB_AddCase( Concatenation( family, "/", name, ".IsomorphismGroups" ),
                  { } -> [ makeG( ), makeH( ) ],
                  AUTB_Isomorphism, AUTB_CheckIso );
end;

AUTB_PcCode := { code, size } -> AUTB_Make( PcGroupCode, code, size );

# the <i>-th entry of the list in the data file <name>
AUTB_DataEntry := { name, i } -> AUTB_Make( function( )
    return AUTB_ReadData( name )[i];
end );

#############################################################################
##
##  simple: nonabelian simple groups in their natural or smallest
##  permutation representation
##

for n in [ 5 .. 12 ] do
    AUTB_Group( "simple", Concatenation( "a", String( n ) ),
                AUTB_Make( AlternatingGroup, n ) );
od;
for q in [ 7, 8, 11, 13, 16, 17, 19, 25, 27, 32, 49, 64, 81, 125, 128 ] do
    AUTB_Group( "simple", Concatenation( "l2-", String( q ) ),
                AUTB_Make( PSL, 2, q ) );
od;
for q in [ 3, 4, 5, 7, 8, 9 ] do
    AUTB_Group( "simple", Concatenation( "l3-", String( q ) ),
                AUTB_Make( PSL, 3, q ) );
od;
AUTB_Group( "simple", "l4-3", AUTB_Make( PSL, 4, 3 ) );
AUTB_Group( "simple", "l5-2", AUTB_Make( PSL, 5, 2 ) );
for q in [ 3, 4, 5 ] do
    AUTB_Group( "simple", Concatenation( "u3-", String( q ) ),
                AUTB_Make( PSU, 3, q ) );
od;
AUTB_Group( "simple", "u4-2", AUTB_Make( PSU, 4, 2 ) );
AUTB_Group( "simple", "s4-4", AUTB_Make( PSp, 4, 4 ) );
AUTB_Group( "simple", "s6-2", AUTB_Make( PSp, 6, 2 ) );
AUTB_Group( "simple", "sz8", AUTB_Make( SuzukiGroup, IsPermGroup, 8 ) );
AUTB_Group( "simple", "sz32", AUTB_Make( SuzukiGroup, IsPermGroup, 32 ) );
for n in [ 11, 12, 22, 23, 24 ] do
    AUTB_Group( "simple", Concatenation( "m", String( n ) ),
                AUTB_Make( MathieuGroup, n ) );
od;
AUTB_Group( "simple", "j1", AUTB_Make( AUTB_Primitive, 266, 175560 ) );
AUTB_Group( "simple", "j2", AUTB_Make( AUTB_Primitive, 100, 604800 ) );
AUTB_Group( "simple", "hs", AUTB_Make( AUTB_Primitive, 100, 44352000 ) );

#############################################################################
##
##  almost: almost simple groups that are not simple
##

for n in [ 5 .. 10 ] do
    AUTB_Group( "almost", Concatenation( "s", String( n ) ),
                AUTB_Make( SymmetricGroup, n ) );
od;
for q in [ 7, 9, 11, 25, 27 ] do
    AUTB_Group( "almost", Concatenation( "pgl2-", String( q ) ),
                AUTB_Make( PGL, 2, q ) );
od;
AUTB_Group( "almost", "aut-a6", AUTB_Make( AUTB_Primitive, 10, 1440 ) );
AUTB_Group( "almost", "pgammal2-8", AUTB_Make( AUTB_Primitive, 9, 1512 ) );
AUTB_Group( "almost", "pgammal3-4", AUTB_Make( AUTB_Primitive, 21, 120960 ) );
AUTB_Group( "almost", "m12.2", AUTB_Make( function( )
    return AUTB_PermGroup( AutomorphismGroup( MathieuGroup( 12 ) ) );
end ) );
AUTB_Group( "almost", "m22.2", AUTB_Make( AUTB_Primitive, 22, 887040 ) );
AUTB_Group( "almost", "s6-on-pairs", AUTB_Make( Action, SymmetricGroup( 6 ),
                Combinations( [ 1 .. 6 ], 2 ), OnSets ) );
AUTB_Group( "almost", "s8-on-3-sets", AUTB_Make( Action, SymmetricGroup( 8 ),
                Combinations( [ 1 .. 8 ], 3 ), OnSets ) );

#############################################################################
##
##  products: direct products of almost simple groups, and of these with
##  other groups
##

AUTB_Group( "products", "a5^2",
            AUTB_Make( AUTB_Power, AlternatingGroup( 5 ), 2 ) );
AUTB_Group( "products", "a5^3",
            AUTB_Make( AUTB_Power, AlternatingGroup( 5 ), 3 ) );
AUTB_Group( "products", "a5^4",
            AUTB_Make( AUTB_Power, AlternatingGroup( 5 ), 4 ), rec( iso := false ) );
AUTB_Group( "products", "a6^2",
            AUTB_Make( AUTB_Power, AlternatingGroup( 6 ), 2 ) );
AUTB_Group( "products", "l2-7^2", AUTB_Make( AUTB_Power, PSL( 2, 7 ), 2 ) );
AUTB_Group( "products", "l2-7^3", AUTB_Make( AUTB_Power, PSL( 2, 7 ), 3 ),
            rec( iso := false ) );
AUTB_Group( "products", "s5^2",
            AUTB_Make( AUTB_Power, SymmetricGroup( 5 ), 2 ) );
AUTB_Group( "products", "m11^2",
            AUTB_Make( AUTB_Power, MathieuGroup( 11 ), 2 ) );
AUTB_Group( "products", "a5xa6", AUTB_Make( AUTB_DirectProduct,
    [ AlternatingGroup( 5 ), AlternatingGroup( 6 ) ] ) );
AUTB_Group( "products", "a5xs5", AUTB_Make( AUTB_DirectProduct,
    [ AlternatingGroup( 5 ), SymmetricGroup( 5 ) ] ) );
AUTB_Group( "products", "a5^2xl2-7", AUTB_Make( AUTB_DirectProduct,
    [ AlternatingGroup( 5 ), AlternatingGroup( 5 ), PSL( 2, 7 ) ] ) );
AUTB_Group( "products", "a5xc2", AUTB_Make( AUTB_DirectProduct,
    [ AlternatingGroup( 5 ), CyclicGroup( IsPermGroup, 2 ) ] ) );
AUTB_Group( "products", "a5xc2^3", AUTB_Make( AUTB_DirectProduct,
    [ AlternatingGroup( 5 ), ElementaryAbelianGroup( IsPermGroup, 8 ) ] ) );
AUTB_Group( "products", "a5xc3^2", AUTB_Make( AUTB_DirectProduct,
    [ AlternatingGroup( 5 ), ElementaryAbelianGroup( IsPermGroup, 9 ) ] ) );
AUTB_Group( "products", "a5^2xc2^2", AUTB_Make( AUTB_DirectProduct,
    [ AlternatingGroup( 5 ), AlternatingGroup( 5 ),
      ElementaryAbelianGroup( IsPermGroup, 4 ) ] ) );
AUTB_Group( "products", "s5xs3", AUTB_Make( AUTB_DirectProduct,
    [ SymmetricGroup( 5 ), SymmetricGroup( 3 ) ] ) );
AUTB_Group( "products", "l3-2xs4", AUTB_Make( AUTB_DirectProduct,
    [ PSL( 3, 2 ), SymmetricGroup( 4 ) ] ) );

#############################################################################
##
##  wreath: wreath products in their imprimitive actions
##

for w in [ [ "s3wrs3", 3, 3 ], [ "s4wrs2", 4, 2 ], [ "s5wrs2", 5, 2 ],
           [ "s3wrs4", 3, 4 ], [ "s2wrs5", 2, 5 ], [ "s2wrs6", 2, 6 ],
           [ "s4wrs3", 4, 3 ] ] do
    AUTB_Group( "wreath", w[1], AUTB_Make( WreathProduct,
                SymmetricGroup( w[2] ), SymmetricGroup( w[3] ) ) );
od;
for w in [ [ "a5wrc2", AlternatingGroup( 5 ), CyclicGroup( IsPermGroup, 2 ) ],
           [ "a5wrc3", AlternatingGroup( 5 ), CyclicGroup( IsPermGroup, 3 ) ],
           [ "l2-7wrc2", PSL( 2, 7 ), CyclicGroup( IsPermGroup, 2 ) ],
           [ "c2wra5", CyclicGroup( IsPermGroup, 2 ), AlternatingGroup( 5 ) ],
           [ "a4wrc3", AlternatingGroup( 4 ), CyclicGroup( IsPermGroup, 3 ) ],
           [ "d8wrc2", DihedralGroup( IsPermGroup, 8 ),
                       CyclicGroup( IsPermGroup, 2 ) ],
           [ "c3wrc3", CyclicGroup( IsPermGroup, 3 ),
                       CyclicGroup( IsPermGroup, 3 ) ],
           [ "c5wrc5", CyclicGroup( IsPermGroup, 5 ),
                       CyclicGroup( IsPermGroup, 5 ) ] ] do
    AUTB_Group( "wreath", w[1], AUTB_Make( WreathProduct, w[2], w[3] ) );
od;

#############################################################################
##
##  affine: affine primitive groups that are not solvable; their solvable
##  radical is elementary abelian
##

AUTB_AddAffine := function( n )
    local i, G;

    for i in [ 1 .. NrPrimitiveGroups( n ) ] do
        G := PrimitiveGroup( n, i );
        # IsomorphismGroups runs into an error for PrimitiveGroup(16,20)
        if not IsSolvableGroup( G ) and Size( SolvableRadical( G ) ) > 1 then
            AUTB_Group( "affine", Concatenation( "prim", String( n ), "-",
                                                 String( i ) ),
                        AUTB_Make( PrimitiveGroup, n, i ),
                        rec( iso := [ n, i ] <> [ 16, 20 ] ) );
        fi;
    od;
end;
AUTB_AddAffine( 8 );
AUTB_AddAffine( 16 );
AUTB_AddAffine( 25 );
AUTB_AddAffine( 27 );

#############################################################################
##
##  radical: other groups that are neither solvable nor have a trivial
##  solvable radical
##

for size in [ 960, 1920, 5760, 7680 ] do
    for i in [ 1 .. NrPerfectGroups( size ) ] do
        AUTB_Group( "radical", Concatenation( "perfect", String( size ), "-",
                                              String( i ) ),
                    AUTB_Make( PerfectGroup, IsPermGroup, size, i ) );
    od;
od;
AUTB_Group( "radical", "sl2-5xc3", AUTB_Make( AUTB_DirectProduct,
    [ AUTB_PermGroup( SL( 2, 5 ) ), CyclicGroup( IsPermGroup, 3 ) ] ) );
AUTB_Group( "radical", "a5xd8", AUTB_Make( AUTB_DirectProduct,
    [ AlternatingGroup( 5 ), DihedralGroup( IsPermGroup, 8 ) ] ) );
AUTB_Group( "radical", "s4xa5xs3", AUTB_Make( AUTB_DirectProduct,
    [ SymmetricGroup( 4 ), AlternatingGroup( 5 ), SymmetricGroup( 3 ) ] ) );
AUTB_Group( "radical", "a5wrc2xs3", AUTB_Make( AUTB_DirectProduct,
    [ WreathProduct( AlternatingGroup( 5 ), CyclicGroup( IsPermGroup, 2 ) ),
      SymmetricGroup( 3 ) ] ) );

#############################################################################
##
##  solvable: solvable groups that are not nilpotent, as pc groups and as
##  permutation groups
##

AUTB_Group( "solvable", "gl2-3-pc", AUTB_Make( AUTB_PcGroup, GL( 2, 3 ) ) );
AUTB_Group( "solvable", "sl2-3xs3-pc", AUTB_Make( AUTB_DirectProduct,
    [ AUTB_PcGroup( SL( 2, 3 ) ), SymmetricGroup( IsPcGroup, 3 ) ] ) );
AUTB_Group( "solvable", "s4xs3-pc", AUTB_Make( AUTB_DirectProduct,
    [ SymmetricGroup( IsPcGroup, 4 ), SymmetricGroup( IsPcGroup, 3 ) ] ) );
AUTB_Group( "solvable", "s4^2-pc",
            AUTB_Make( AUTB_Power, SymmetricGroup( IsPcGroup, 4 ), 2 ) );
AUTB_Group( "solvable", "s4^3-pc",
            AUTB_Make( AUTB_Power, SymmetricGroup( IsPcGroup, 4 ), 3 ) );
AUTB_Group( "solvable", "s3^4-pc",
            AUTB_Make( AUTB_Power, SymmetricGroup( IsPcGroup, 3 ), 4 ) );
AUTB_Group( "solvable", "s3^6-pc",
            AUTB_Make( AUTB_Power, SymmetricGroup( IsPcGroup, 3 ), 6 ),
            rec( iso := false ) );
AUTB_Group( "solvable", "d10^3-pc",
            AUTB_Make( AUTB_Power, DihedralGroup( 10 ), 3 ) );
AUTB_Group( "solvable", "a4^3-pc",
            AUTB_Make( AUTB_Power, AlternatingGroup( IsPcGroup, 4 ), 3 ) );
AUTB_Group( "solvable", "s4^2",
            AUTB_Make( AUTB_Power, SymmetricGroup( 4 ), 2 ) );
AUTB_Group( "solvable", "s3^4",
            AUTB_Make( AUTB_Power, SymmetricGroup( 3 ), 4 ) );
for q in [ 8, 9, 16, 25, 27, 32, 49, 64, 81, 121, 125, 128 ] do
    AUTB_Group( "solvable", Concatenation( "agl1-", String( q ) ),
                AUTB_Make( AUTB_AGL1, q, false ) );
    AUTB_Group( "solvable", Concatenation( "agl1-", String( q ), "-pc" ),
                AUTB_Make( function( q )
                    return AUTB_PcGroup( AUTB_AGL1( q, false ) );
                end, q ) );
od;
for q in [ 16, 27, 64, 81 ] do
    AUTB_Group( "solvable", Concatenation( "agammal1-", String( q ) ),
                AUTB_Make( AUTB_AGL1, q, true ) );
od;
AUTB_Group( "solvable", "hessian", AUTB_Make( AUTB_Primitive, 9, 216 ) );
AUTB_Group( "solvable", "agl2-3", AUTB_Make( AUTB_Primitive, 9, 432 ) );
AUTB_Group( "solvable", "agl2-3xs4-pc", AUTB_Make( function( )
    return AUTB_DirectProduct( [ AUTB_PcGroup( AUTB_Primitive( 9, 432 ) ),
                                 SymmetricGroup( IsPcGroup, 4 ) ] );
end ) );
for w in [ [ "s4wrs2-pc", 4, 2 ], [ "s3wrs3-pc", 3, 3 ],
           [ "s3wrs4-pc", 3, 4 ] ] do
    AUTB_Group( "solvable", w[1], AUTB_Make( function( m, n )
        return AUTB_PcGroup( WreathProduct( SymmetricGroup( m ),
                                            SymmetricGroup( n ) ) );
    end, w[2], w[3] ) );
od;
AUTB_Group( "solvable", "gl2-3wrs2-pc", AUTB_Make( function( )
    return AUTB_PcGroup( WreathProduct( GL( 2, 3 ), SymmetricGroup( 2 ) ) );
end ) );
for id in [ [ 600, 148 ], [ 768, 1085000 ], [ 864, 4675 ], [ 1080, 497 ],
            [ 1152, 155468 ], [ 1296, 2891 ], [ 1458, 1500 ],
            [ 1536, 408544632 ], [ 1600, 9000 ], [ 1728, 47861 ],
            [ 1920, 240000 ], [ 1944, 3000 ], [ 2000, 100 ] ] do
    AUTB_Group( "solvable", Concatenation( "id", String( id[1] ), "-",
                                           String( id[2] ) ),
                AUTB_Make( SmallGroup, id[1], id[2] ) );
od;

#############################################################################
##
##  pgroup: groups of prime power order, mostly as pc groups, whose
##  automorphism groups are computed by the autpgrp package
##

# the last entry says whether to add the isomorphism case, which takes
# more than five minutes for the others
for e in [ [ 2, 5, "+", true ], [ 2, 7, "+", true ], [ 2, 7, "-", true ],
           [ 2, 9, "+", false ], [ 3, 3, 3, true ], [ 3, 3, 9, true ],
           [ 3, 5, 3, true ], [ 5, 3, 5, true ], [ 5, 5, 5, false ],
           [ 7, 3, 7, true ] ] do
    AUTB_Group( "pgroup", Concatenation( "extraspecial", String( e[1] ),
                    "^", String( e[2] ), String( e[3] ) ),
                AUTB_Make( ExtraspecialGroup, e[1] ^ e[2], e[3] ),
                rec( iso := e[4] ) );
od;
for e in [ [ 2, 2, 3 ], [ 2, 2, 4 ], [ 2, 2, 5 ], [ 2, 2, 6 ], [ 2, 3, 2 ],
           [ 2, 3, 3 ], [ 2, 4, 2 ], [ 3, 2, 2 ], [ 3, 2, 3 ], [ 3, 2, 4 ],
           [ 3, 3, 2 ], [ 5, 2, 2 ], [ 5, 2, 3 ], [ 7, 2, 2 ] ] do
    AUTB_Group( "pgroup", Concatenation( "pquotient", String( e[1] ), "-",
                    String( e[2] ), "-", String( e[3] ) ),
                AUTB_Make( AUTB_PQuotient, e[2], e[1], e[3] ),
                rec( iso := e in [ [ 2, 2, 3 ], [ 3, 2, 2 ], [ 5, 2, 2 ] ] ) );
od;
for s in [ [ "sylow2-s8", 8, 2 ], [ "sylow2-s12", 12, 2 ],
           [ "sylow2-s16", 16, 2 ], [ "sylow3-s9", 9, 3 ],
           [ "sylow3-s27", 27, 3 ], [ "sylow5-s25", 25, 5 ] ] do
    AUTB_Group( "pgroup", Concatenation( s[1], "-pc" ),
                AUTB_Make( function( n, p )
                    return AUTB_PcGroup( SylowSubgroup( SymmetricGroup( n ),
                                                        p ) );
                end, s[2], s[3] ), rec( iso := s[2] <> 27 ) );
od;
for s in [ [ "sylow2-s8", 8, 2 ], [ "sylow3-s27", 27, 3 ] ] do
    AUTB_Group( "pgroup", s[1], AUTB_Make( function( n, p )
        return SylowSubgroup( SymmetricGroup( n ), p );
    end, s[2], s[3] ), rec( iso := s[2] <> 27 ) );
od;
for s in [ [ "sylow2-gl4-2", 4, 2 ], [ "sylow2-gl5-2", 5, 2 ],
           [ "sylow3-gl4-3", 4, 3 ], [ "sylow2-gl3-4", 3, 4 ],
           [ "sylow5-gl3-5", 3, 5 ] ] do
    AUTB_Group( "pgroup", s[1], AUTB_Make( function( n, q )
        return AUTB_PcGroup( SylowSubgroup( GL( n, q ),
                                            SmallestRootInt( q ) ) );
    end, s[2], s[3] ) );
od;
for id in [ [ 64, 138 ], [ 64, 200 ], [ 64, 245 ], [ 128, 928 ],
            [ 128, 2000 ], [ 256, 500 ], [ 256, 6700 ], [ 256, 56000 ],
            [ 243, 30 ], [ 729, 400 ], [ 625, 10 ], [ 3125, 50 ],
            [ 512, 10000000 ] ] do
    AUTB_Group( "pgroup", Concatenation( "id", String( id[1] ), "-",
                                         String( id[2] ) ),
                AUTB_Make( SmallGroup, id[1], id[2] ),
                rec( iso := id[1] <> 512 ) );
od;
AUTB_Group( "pgroup", "d256", AUTB_Make( DihedralGroup, 256 ) );
AUTB_Group( "pgroup", "q256", AUTB_Make( QuaternionGroup, 256 ) );

#############################################################################
##
##  abelian: abelian groups as pc groups and permutation groups
##

for a in [ [ 2, 2, 2, 2, 2, 2 ], [ 2, 2, 2, 2, 2, 2, 2, 2 ],
           [ 3, 3, 3, 3, 3 ], [ 5, 5, 5, 5 ], [ 4, 4, 4, 2, 2 ],
           [ 2, 4, 8, 16 ], [ 8, 8, 4, 4, 2 ], [ 3, 9, 9, 27 ],
           [ 2, 2, 2, 3, 3, 3, 5, 5 ], [ 6, 6, 6, 6 ], [ 12, 18, 30 ] ] do
    AUTB_Group( "abelian", JoinStringsWithSeparator( List( a, String ), "x" ),
                AUTB_Make( AbelianGroup, IsPcGroup, a ) );
od;
for a in [ [ 2, 2, 2, 2, 2, 2 ], [ 3, 3, 3, 3, 3 ], [ 4, 4, 4, 2, 2 ],
           [ 6, 6, 6, 6 ] ] do
    AUTB_Group( "abelian", Concatenation( JoinStringsWithSeparator(
                    List( a, String ), "x" ), "-perm" ),
                AUTB_Make( AbelianGroup, IsPermGroup, a ) );
od;

#############################################################################
##
##  nilpotent: nilpotent groups that are not p-groups
##

AUTB_Group( "nilpotent", "extraspecial2^5+x3^33", AUTB_Make( DirectProduct,
    ExtraspecialGroup( 2 ^ 5, "+" ), ExtraspecialGroup( 3 ^ 3, 3 ) ) );
AUTB_Group( "nilpotent", "d8^2xq8xc3^2", AUTB_Make( DirectProduct,
    DihedralGroup( 8 ), DihedralGroup( 8 ), QuaternionGroup( 8 ),
    ElementaryAbelianGroup( 9 ) ), rec( iso := false ) );
AUTB_Group( "nilpotent", "id64-138xid81-7", AUTB_Make( DirectProduct,
    SmallGroup( 64, 138 ), SmallGroup( 81, 7 ) ) );
AUTB_Group( "nilpotent", "id32-49xid125-3xc7", AUTB_Make( DirectProduct,
    SmallGroup( 32, 49 ), SmallGroup( 125, 3 ), CyclicGroup( 7 ) ) );

#############################################################################
##
##  matrix: matrix groups over finite fields
##

for g in [ [ "gl2-3", GL, 2, 3 ], [ "gl2-4", GL, 2, 4 ], [ "gl2-5", GL, 2, 5 ],
           [ "sl2-5", SL, 2, 5 ], [ "gl2-7", GL, 2, 7 ], [ "sl2-7", SL, 2, 7 ],
           [ "gl2-8", GL, 2, 8 ], [ "sl2-9", SL, 2, 9 ], [ "gl2-9", GL, 2, 9 ],
           [ "sl2-11", SL, 2, 11 ], [ "sl2-13", SL, 2, 13 ],
           [ "gl3-2", GL, 3, 2 ], [ "gl3-3", GL, 3, 3 ], [ "sl3-4", SL, 3, 4 ],
           [ "gl4-2", GL, 4, 2 ], [ "sp4-3", Sp, 4, 3 ], [ "su3-3", SU, 3, 3 ],
           [ "gu3-3", GU, 3, 3 ], [ "sp6-2", Sp, 6, 2 ] ] do
    AUTB_Group( "matrix", g[1], AUTB_Make( g[2], g[3], g[4] ) );
od;
AUTB_Group( "matrix", "o+4-3", AUTB_Make( GO, 1, 4, 3 ) );
AUTB_Group( "matrix", "so5-3", AUTB_Make( SO, 5, 3 ) );

#############################################################################
##
##  transitive: transitive groups from the library, of many kinds
##

for t in [ [ 12, 100 ], [ 12, 150 ], [ 12, 200 ], [ 12, 250 ], [ 12, 269 ],
           [ 12, 280 ], [ 14, 40 ], [ 15, 50 ], [ 16, 500 ], [ 16, 1000 ],
           [ 16, 1500 ], [ 16, 1800 ], [ 18, 300 ], [ 18, 600 ], [ 18, 900 ],
           [ 20, 200 ], [ 20, 500 ], [ 20, 800 ], [ 20, 1000 ], [ 21, 100 ],
           [ 22, 40 ], [ 24, 1000 ], [ 24, 5000 ], [ 24, 10000 ],
           [ 24, 20000 ], [ 30, 1000 ], [ 30, 3000 ], [ 30, 5000 ],
           [ 36, 5000 ], [ 40, 1000 ] ] do
    AUTB_Group( "transitive", Concatenation( "t", String( t[1] ), "-",
                                             String( t[2] ) ),
                AUTB_Make( TransitiveGroup, t[1], t[2] ),
                rec( iso := not t in [ [ 20, 500 ], [ 21, 100 ], [ 24, 10000 ],
                                       [ 24, 20000 ] ] ) );
od;

#############################################################################
##
##  pairs: isomorphism tests of groups that are not isomorphic but hard to
##  tell apart, and of isomorphic groups in different representations
##

# G x K and H x K for groups G and H of order 32 or 64 that agree in the
# invariants IsomorphismGroups tests first; G x K and H x K are isomorphic
# if and only if G and H are (Krull-Remak-Schmidt)
AUTB_ProductPair := function( idG, idH, nameK, K )
    local make;

    make := id -> AUTB_Make( function( )
        return AUTB_DirectProduct( [ SmallGroup( id ), K ] );
    end );
    AUTB_Pair( "pairs", Concatenation( "id", String( idG[1] ), "-",
                   String( idG[2] ), "-id", String( idH[1] ), "-",
                   String( idH[2] ), "x", nameK ),
               make( idG ), make( idH ) );
end;
for p in [ [ [ 32, 30 ], [ 32, 31 ] ], [ [ 32, 32 ], [ 32, 33 ] ],
           [ [ 64, 20 ], [ 64, 21 ] ], [ [ 64, 150 ], [ 64, 151 ] ],
           [ [ 64, 205 ], [ 64, 206 ] ] ] do
    AUTB_ProductPair( p[1], p[2], "a4", AlternatingGroup( IsPcGroup, 4 ) );
    AUTB_ProductPair( p[1], p[2], "a5", AlternatingGroup( 5 ) );
    AUTB_ProductPair( p[1], p[2], "id36-9", SmallGroup( 36, 9 ) );
od;

AUTB_Pair( "pairs", "gl2-3-matrix-pc", AUTB_Make( GL, 2, 3 ),
           AUTB_Make( AUTB_PcGroup, GL( 2, 3 ) ) );
AUTB_Pair( "pairs", "gl2-5-matrix-perm", AUTB_Make( GL, 2, 5 ),
           AUTB_Make( AUTB_PermGroup, GL( 2, 5 ) ) );
AUTB_Pair( "pairs", "s4wrs2-perm-pc",
           AUTB_Make( WreathProduct, SymmetricGroup( 4 ), SymmetricGroup( 2 ) ),
           AUTB_Make( function( )
               return AUTB_PcGroup( WreathProduct( SymmetricGroup( 4 ),
                                                   SymmetricGroup( 2 ) ) );
           end ) );
AUTB_Pair( "pairs", "a5wrc2-a5^2xc2", AUTB_Make( WreathProduct,
               AlternatingGroup( 5 ), CyclicGroup( IsPermGroup, 2 ) ),
           AUTB_Make( AUTB_DirectProduct,
               [ AlternatingGroup( 5 ), AlternatingGroup( 5 ),
                 CyclicGroup( IsPermGroup, 2 ) ] ) );
AUTB_Pair( "pairs", "s6-s6-on-pairs", AUTB_Make( SymmetricGroup, 6 ),
           AUTB_Make( Action, SymmetricGroup( 6 ),
                      Combinations( [ 1 .. 6 ], 2 ), OnSets ) );
AUTB_Pair( "pairs", "l3-2-l2-7", AUTB_Make( PSL, 3, 2 ),
           AUTB_Make( PSL, 2, 7 ) );
AUTB_Pair( "pairs", "a8-l4-2", AUTB_Make( AlternatingGroup, 8 ),
           AUTB_Make( PSL, 4, 2 ) );
AUTB_Pair( "pairs", "l3-4-a8", AUTB_Make( PSL, 3, 4 ),
           AUTB_Make( AlternatingGroup, 8 ) );
AUTB_Pair( "pairs", "m22-m23-stabilizer", AUTB_Make( MathieuGroup, 22 ),
           AUTB_Make( function( )
               return Stabilizer( MathieuGroup( 23 ), 23 );
           end ) );

#############################################################################
##
##  issue: groups from reports of slow or wrong computations
##

# isomorphic groups of order 2^9 * 7; GAP 4.16.1 took 7 s, the development
# version more than two hours (issue #6940)
AUTB_Pair( "issue", "6940",
    AUTB_PcCode( 1976524502649930491856628596568624255557354683279550240025397803300816825229778607906936921163899226623171449048110592, 3584 ),
    AUTB_PcCode( 1411701943985965495841193303808333191333351293522478092676403370246196553805112869627430174561246891178714610516989440, 3584 ) );
AUTB_Group( "issue", "6940-first",
    AUTB_PcCode( 1976524502649930491856628596568624255557354683279550240025397803300816825229778607906936921163899226623171449048110592, 3584 ),
    rec( iso := false ) );

# groups of order 2^9 * 7 whose isomorphism test became slower during the
# development of #6544
AUTB_Pair( "issue", "6544-3584",
    AUTB_PcCode( 14471979246740899087597746358515391646652811741626724220312361444709666170613060394496, 3584 ),
    AUTB_PcCode( 18407730836382948665918351628479071382519842228217209675805892885401437562320551430123222420888927068003840, 3584 ) );

# isomorphic groups of order 23^2 * 48; GAP 4.16.0 grew to 10 GB (issue
# #6478)
AUTB_Pair( "issue", "6478-25392",
    AUTB_PcCode( 135495704269114461030660305981889315450271424036046321125005843079133602927728608631986934108567747, 25392 ),
    AUTB_PcCode( 135495704269114461030660305981889315450271424035062002213763081335657669881129534118574177870592195, 25392 ) );

# groups of order 20412 that are not isomorphic; GAP 4.16.0 needed more
# than 40 GB (issue #6478)
AUTB_Pair( "issue", "6478-20412",
    AUTB_PcCode( 10686578428610998262971791592184364557772754547145470755, 20412 ),
    AUTB_PcCode( 5343819977472525260046739767108264858899801257522787107, 20412 ) );

# groups of order 512 that are not isomorphic; GAP 4.14.0 raised an error
# (issue #5931)
AUTB_Pair( "issue", "5931",
    AUTB_PcCode( 7081272684613405169270145749707713769178346454326033042960705194376896383, 512 ),
    AUTB_PcCode( 13830610712135556969734175751921406466451196220671918889959595223883643, 512 ) );

# isomorphic groups of degree 48 for which IsomorphismGroups returned fail
# (issue #6537)
AUTB_Pair( "issue", "6537", AUTB_DataEntry( "issue6537.g", 1 ),
           AUTB_DataEntry( "issue6537.g", 2 ) );

# isomorphic groups of degree 45 for which IsomorphismGroups returned fail
AUTB_Pair( "issue", "archer45-1-3", AUTB_DataEntry( "archer45.g", 1 ),
           AUTB_DataEntry( "archer45.g", 3 ) );
AUTB_Pair( "issue", "archer45-2-3", AUTB_DataEntry( "archer45.g", 2 ),
           AUTB_DataEntry( "archer45.g", 3 ) );

# from forum posts by B. Sambale
AUTB_Group( "issue", "sambale56", AUTB_Make( AUTB_ReadData, "sambale56.g" ) );
AUTB_Pair( "issue", "sambale55", AUTB_DataEntry( "sambale55.g", 1 ),
           AUTB_DataEntry( "sambale55.g", 2 ) );
AUTB_Group( "issue", "id1800-328xc4", AUTB_Make( DirectProduct,
    SmallGroup( 1800, 328 ), CyclicGroup( IsPermGroup, 4 ) ), rec( iso := false ) );

# a group of degree 27 with 366 normal subgroups (issue #4624)
AUTB_Group( "issue", "4624", AUTB_Make( AUTB_ReadData, "issue4624.g" ),
            rec( iso := false ) );
AUTB_Group( "issue", "4624-perfect5760-1xc3", AUTB_Make( DirectProduct,
    Group( (1,2,3) ), PerfectGroup( IsPermGroup, 5760, 1 ) ), rec( iso := false ) );

# S5 x C2 of degree 20 (issue #5708)
AUTB_Pair( "issue", "5708", AUTB_Make( AUTB_ReadData, "issue5708.g" ),
           AUTB_Make( Group, (1,2,3,4,5), (3,4,5), (6,7) ) );

# a group whose automorphism group was computed wrongly in GAP 4.11
AUTB_Group( "issue", "deg27", AUTB_Make( AUTB_ReadData, "deg27.g" ) );

# groups of order 2156 (issue #4827)
AUTB_Pair( "issue", "4827", AUTB_Make( SmallGroup, 2156, 2 ),
           AUTB_Make( SmallGroup, 2156, 1 ) );

# isomorphic groups that exceeded memory limits (issues #3533, #4313)
AUTB_Pair( "issue", "3533", AUTB_Make( AUTB_ReadData, "perm106a.g" ),
           AUTB_Make( AUTB_ReadData, "perm106b.g" ) );
AUTB_Pair( "issue", "4313", AUTB_DataEntry( "deg100.g", 1 ),
           AUTB_DataEntry( "deg100.g", 2 ) );

# iterated automorphism groups of SmallGroup(384,17948) (issue #3774)
AUTB_Group( "issue", "3774-aut2", AUTB_Make( function( )
    local G;
    G := SmallGroup( 384, 17948 );
    G := NiceObject( AutomorphismGroup( G ) );
    return NiceObject( AutomorphismGroup( G ) );
end ), rec( iso := false ) );

#############################################################################
##
##  hulpke: the cases of the earlier benchmark in this directory and of
##  tst/testextra/grpauto.tst, collected by Alexander Hulpke; the pairs are
##  not isomorphic
##

# the pair, the automorphism group of the first group, and an isomorphism
# of the first group to the same pc presentation; for the pairs of order
# 15552, IsomorphismGroups takes more than five minutes
AUTB_HulpkePair := function( name, size, codeG, codeH )
    if size <> 15552 then
        AUTB_Pair( "hulpke", name, AUTB_PcCode( codeG, size ),
                   AUTB_PcCode( codeH, size ) );
    fi;
    AUTB_Group( "hulpke", Concatenation( name, "-first" ),
                AUTB_PcCode( codeG, size ), rec( iso := false ) );
    if size <> 15552 then
        AUTB_Pair( "hulpke", Concatenation( name, "-self" ),
                   AUTB_PcCode( codeG, size ), AUTB_PcCode( codeG, size ) );
    fi;
end;
AUTB_HulpkePair( "6272", 6272,
    2664057732308087629446918084678644731357911420184737672,
    849169324138369034371257796152864931485540637536648 );
AUTB_HulpkePair( "11664a", 11664,
    589146814442329838036024080610343654876506937853710969448924603190236492427673556989072961847,
    80156209443522565093908091845018617284486082965751398280193370111859863168020375597783858966368416055 );
AUTB_HulpkePair( "11664b", 11664,
    4093744004364881596321564751876874190522724433004044778304456449542618727,
    4093627030226696591212281581663028267162734656487293613630709080224464487 );
AUTB_Pair( "hulpke", "11664b-2", AUTB_PcCode(
    4093744004364881596321564751876874190522724433004044778304456449542618727, 11664 ),
    AUTB_PcCode( 4093744004364881596327884500592153461198646367223032671585655861072658023, 11664 ) );
AUTB_Pair( "hulpke", "11664b-3", AUTB_PcCode(
    4093627030226696591212281581663028267162734656487293613630709080224464487, 11664 ),
    AUTB_PcCode( 4093744004364881596327884500592153461198646367223032671585655861072658023, 11664 ) );
AUTB_HulpkePair( "20000", 20000,
    47230783805023816758284073850775753212570866553716206981615555,
    2361539190251190837914203692538788582942691934753704906691 );
AUTB_HulpkePair( "11664c", 11664,
    741231213963541373679312045151639276850536621925972119311,
    888658311993669104086576972570546890038187728096037768975 );
AUTB_HulpkePair( "29160", 29160,
    338681823291028181778801710348121147721184790127576437,
    338681822494525443798297952136327929199594863010776437 );
AUTB_HulpkePair( "18144", 18144,
    4241001241648612707217598260832611111859648363850009814061412466747,
    8452751797183492013365034036870074746315874486014489856228688347195 );
AUTB_HulpkePair( "11664d", 11664,
    1083775118752032412701115313901099867559962870543,
    542004979975587406537467217880858737939706807055 );
AUTB_HulpkePair( "15744", 15744,
    731609193963915469349479836674438288113664000126400,
    11518455149767885147152053318976713124993564672000126400 );
AUTB_HulpkePair( "21952", 21952,
    18738408935379049727906755356708168311565445686261463850856,
    18738408935359210460657231881739776911013615108923450662760 );
AUTB_HulpkePair( "15552a", 15552,
    49879636940338958988550512603242447645113136854728735,
    99756065499714436414025572353196660756647930654752799 );
AUTB_HulpkePair( "15552b", 15552,
    3328483404297131777039371063933865497306219787994276449522931868718664965834145193694164732290560710717,
    6656752056319964461678341276596900219550109055356595295632368577721969603293838088502897313780378654781 );
AUTB_Group( "hulpke", "perm58", AUTB_Make( AUTB_ReadData, "perm58.g" ) );

#############################################################################
##
##  batch: many small groups in one case, to show the overhead per call;
##  the result is the number of groups and two sums over their automorphism
##  group orders, or the number of isomorphisms found
##

AUTB_SizesSummary := function( sizes )
    return [ Length( sizes ), Sum( sizes ),
             Sum( [ 1 .. Length( sizes ) ], i -> i * sizes[i] ) ];
end;

AUTB_AutBatch := function( name, groups )
    AUTB_AddCase( Concatenation( "batch/", name, ".AutomorphismGroup" ),
                  groups,
                  L -> List( L, AUTB_SizeAut ),
                  { L, sizes } -> AUTB_SizesSummary( sizes ) );
end;

AUTB_IsoBatch := function( name, groups )
    AUTB_AddCase( Concatenation( "batch/", name, ".IsomorphismGroups" ),
                  function( )
                      return List( groups( ), G -> [ G, AUTB_Copy( G ) ] );
                  end,
                  L -> List( L, AUTB_Isomorphism ),
                  { L, isos } -> Collected( List( [ 1 .. Length( L ) ],
                                     i -> AUTB_CheckIso( L[i], isos[i] ) ) ) );
end;

AUTB_AutBatch( "order64", AUTB_Make( AllSmallGroups, 64 ) );
AUTB_AutBatch( "order96", AUTB_Make( AllSmallGroups, 96 ) );
AUTB_AutBatch( "order120", AUTB_Make( AllSmallGroups, 120 ) );
AUTB_AutBatch( "order360", AUTB_Make( AllSmallGroups, 360 ) );
AUTB_AutBatch( "primitive16", AUTB_Make( AllPrimitiveGroups,
                                         NrMovedPoints, 16 ) );
AUTB_AutBatch( "transitive8", AUTB_Make( AllTransitiveGroups,
                                         NrMovedPoints, 8 ) );
AUTB_IsoBatch( "order48", AUTB_Make( AllSmallGroups, 48 ) );
AUTB_IsoBatch( "order120", AUTB_Make( AllSmallGroups, 120 ) );
AUTB_IsoBatch( "transitive10", AUTB_Make( AllTransitiveGroups,
                                          NrMovedPoints, 10 ) );
