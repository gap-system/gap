#############################################################################
##
##  This file is part of GAP, a system for computational discrete algebra.
##
##  Copyright of GAP belongs to its developers, whose names are too numerous
##  to list here. Please refer to the COPYRIGHT file for details.
##
##  SPDX-License-Identifier: GPL-2.0-or-later
##
##  A randomized correctness test of the MeatAxe, not a benchmark. It builds
##  random modules with at most 1024 vectors and checks what the MeatAxe
##  says about them against brute force: submodules as sums of cyclic
##  submodules, homomorphisms by solving linear equations, and endomorphism
##  rings by enumerating their elements. Run it in this directory as
##
##      gap -q -A --quitonbreak -c 'MTXB_FUZZ := [ <seed>, <count> ];;' fuzz.g
##
##  It prints "@FAIL <seed> <i> <what>" for each wrong answer about the i-th
##  module, then "@FUZZ <count> modules, <k> failures". Module i of a seed
##  is reproduced by MTXB_F_Module( <seed>, <i> ).
##

Read( "verify.g" );

MTXB_F_MAXVECTORS := 1024;
MTXB_F_MAXSUBMODULES := 1000;

# fields with the largest dimension allowed for each
MTXB_F_FIELDS := List( [ 2, 3, 4, 5, 7 ], q -> [ GF( q ),
                       LogInt( MTXB_F_MAXVECTORS, q ) ] );

# a random module with <k> generators over <F> of dimension <n>; small
# modules are built from smaller ones
MTXB_F_Random := function( F, n, k )
    local kind, d;

    kind := Random( [ "random", "random", "triangular", "sum", "power",
                      "scalar" ] );
    if n <= 2 or kind = "random" then
        return MTXB_Module( List( [ 1 .. k ],
                                  i -> RandomInvertibleMat( n, F ) ), F );
    elif kind = "scalar" then
        # a module that is far from irreducible
        return MTXB_Module( List( [ 1 .. k ], i -> Random( [ 1, Z( Size( F ) ) ] )
                                               * IdentityMat( n, F ) ), F );
    elif kind = "power" and n mod 2 = 0 then
        return MTXB_Sum( ListWithIdenticalEntries( 2,
                             MTXB_F_Random( F, n / 2, k ) ) );
    fi;
    d := Random( [ 1 .. n - 1 ] );
    if kind = "triangular" then
        return MTXB_MixedSum( MTXB_F_Random( F, d, k ),
                              MTXB_F_Random( F, n - d, k ) );
    fi;
    return DirectSumGModule( MTXB_F_Random( F, d, k ),
                             MTXB_F_Random( F, n - d, k ) );
end;

MTXB_F_Module := function( seed, i )
    local f;

    MTXB_Reseed( 1000 * seed + i );
    f := Random( MTXB_F_FIELDS );
    return MTXB_Scramble( MTXB_F_Random( f[1], Random( [ 1 .. f[2] ] ),
                                         Random( [ 1, 2, 2, 3 ] ) ) );
end;

#############################################################################
##
##  Brute force
##

# all F-linear combinations of <basis>, or fail if there are too many
MTXB_F_Span := function( basis, F )
    if basis = [ ] then
        return [ ];
    elif Size( F ) ^ Length( basis ) > MTXB_F_MAXVECTORS then
        return fail;
    fi;
    return List( Tuples( AsList( F ), Length( basis ) ),
                 c -> Sum( [ 1 .. Length( c ) ], i -> c[i] * basis[i] ) );
end;

MTXB_F_IsUnit := m -> RankMat( m ) = Length( m );

MTXB_F_IsNilpotent := m -> IsZero( m ^ Length( m ) );

# whether the module with endomorphism basis <E> is indecomposable: its
# endomorphism ring is local, so every element is a unit or nilpotent;
# fail if there are too many elements to check
MTXB_F_IsLocal := function( E, F )
    local all;

    all := MTXB_F_Span( E, F );
    if all = fail then
        return fail;
    fi;
    return ForAll( all, m -> MTXB_F_IsUnit( m ) or MTXB_F_IsNilpotent( m ) );
end;

#############################################################################
##
##  The checks
##

MTXB_F_Check := function( M, report )
    local F, n, subs, isSub, minimal, maximal, chain, E, local_, d, homs,
          irr, e, all, units, aut, N, x, socle, radical, factors, B;

    F := M.field;
    n := M.dimension;
    isSub := MTXB_V_IsSubspace;

    # submodules, unless there are too many to compute them all
    subs := MTXB_V_Submodules( M, MTXB_F_MAXSUBMODULES );
    irr := subs <> fail and Length( subs ) = 2;
    if subs <> fail then
        if MTX.IsIrreducible( M ) <> irr then
            report( "IsIrreducible" );
        fi;
        if MTXB_SubmoduleDimensions( MTX.BasesSubmodules( M ) )
           <> MTXB_SubmoduleDimensions( subs ) then
            report( "BasesSubmodules" );
        fi;
        minimal := Filtered( subs, A -> A <> [ ] and
            ForAll( subs, B -> B = [ ] or B = A or not isSub( B, A ) ) );
        maximal := Filtered( subs, A -> Length( A ) < n and
            ForAll( subs, B -> Length( B ) = n or B = A
                               or not isSub( A, B ) ) );
        if MTXB_SubmoduleDimensions( MTX.BasesMinimalSubmodules( M ) )
           <> MTXB_SubmoduleDimensions( minimal ) then
            report( "BasesMinimalSubmodules" );
        fi;
        if MTXB_SubmoduleDimensions( MTX.BasesMaximalSubmodules( M ) )
           <> MTXB_SubmoduleDimensions( maximal ) then
            report( "BasesMaximalSubmodules" );
        fi;
        socle := RankMat( Concatenation( minimal ) );
        if Length( MTX.BasisSocle( M ) ) <> socle then
            report( "BasisSocle" );
        fi;
        radical := Length( Iterated( maximal, function( A, B )
                       if A = [ ] or B = [ ] then
                           return [ ];
                       fi;
                       return SumIntersectionMat( A, B )[2];
                   end ) );
        if Length( MTX.BasisRadical( M ) ) <> radical then
            report( "BasisRadical" );
        fi;

        # the dimensions of the composition factors, from a chain of
        # submodules each minimal over the one before
        chain := [ [ ] ];
        while Length( chain[ Length( chain ) ] ) < n do
            B := chain[ Length( chain ) ];
            Add( chain, First( SortedList( Filtered( subs, A ->
                     Length( A ) > Length( B ) and isSub( B, A ) ),
                     { A, C } -> Length( A ) < Length( C ) ) ) );
        od;
        factors := SortedList( List( [ 2 .. Length( chain ) ],
                       i -> Length( chain[i] ) - Length( chain[ i - 1 ] ) ) );
        if SortedList( Concatenation( List( MTX.CollectedFactors( M ),
               x -> ListWithIdenticalEntries( x[2], x[1].dimension ) ) ) )
           <> factors then
            report( "CollectedFactors" );
        fi;
    fi;

    # endomorphisms
    E := MTXB_V_Hom( M, M );
    e := Length( E );
    homs := MTX.BasisModuleEndomorphisms( M );
    if MTXB_CheckHoms( M, M, homs ) <> e then
        report( "BasisModuleEndomorphisms" );
    fi;
    # the splitting field has degree e over F, and its degree is given over
    # the prime field
    if irr and [ MTX.IsAbsolutelyIrreducible( M ),
                 MTX.DegreeSplittingField( M ) ]
               <> [ e = 1, e * DegreeOverPrimeField( F ) ] then
        report( "IsAbsolutelyIrreducible" );
    fi;
    if irr and e = 1 and ( MTX.InvariantBilinearForm( M ) <> fail )
       <> ( MTXB_V_Hom( M, DualGModule( M ) ) <> [ ] ) then
        report( "InvariantBilinearForm" );
    fi;

    # decomposition
    local_ := MTXB_F_IsLocal( E, F );
    if local_ <> fail and MTX.IsIndecomposable( M ) <> local_ then
        report( "IsIndecomposable" );
    fi;
    d := MTX.Indecomposition( M );
    x := MTXB_CheckSummands( M, d );
    if IsString( x ) and x <> [ ] then
        report( Concatenation( "Indecomposition: ", x ) );
    elif ForAny( d, x -> MTXB_F_IsLocal( MTXB_V_Hom( x[2], x[2] ), F )
                         = false ) then
        report( "Indecomposition: a summand decomposes" );
    fi;

    # automorphisms
    all := MTXB_F_Span( E, F );
    if all <> fail then
        units := Number( all, MTXB_F_IsUnit );
        aut := MTX.ModuleAutomorphisms( M );
        if Size( aut ) <> units
           or Size( Group( GeneratorsOfGroup( aut ), One( aut ) ) ) <> units
           or not ForAll( GeneratorsOfGroup( aut ),
                          a -> MTXB_IsHom( M, M, a ) ) then
            report( "ModuleAutomorphisms" );
        fi;
    fi;

    # isomorphisms, to the module in another basis and to a random module
    N := MTXB_Scramble( M );
    if not MTXB_IsIsomorphism( M, N, MTX.IsomorphismModules( M, N ) ) then
        report( "IsomorphismModules: no isomorphism to itself" );
    fi;
    N := MTXB_Scramble( MTXB_F_Random( F, n, Length( M.generators ) ) );
    all := MTXB_F_Span( MTXB_V_Hom( M, N ), F );
    if all <> fail then
        x := MTX.IsomorphismModules( M, N );
        if ( x <> fail ) <> ForAny( all, MTXB_F_IsUnit )
           or ( x <> fail and not MTXB_IsIsomorphism( M, N, x ) ) then
            report( "IsomorphismModules" );
        fi;
    fi;
    if MTXB_CheckHoms( M, N, MTX.BasisModuleHomomorphisms( M, N ) )
       <> Length( MTXB_V_Hom( M, N ) ) then
        report( "BasisModuleHomomorphisms" );
    fi;
end;

MTXB_F_Run := function( seed, count )
    local failures, i, M;

    failures := 0;
    for i in [ 1 .. count ] do
        M := MTXB_F_Module( seed, i );
        MTXB_Reseed( 1000 * seed + i );
        MTXB_F_Check( M, function( what )
            failures := failures + 1;
            Print( "@FAIL\t", seed, "\t", i, "\t", what, "\n" );
        end );
    od;
    Print( "@FUZZ\t", count, " modules, ", failures, " failures\n" );
end;

if IsBound( MTXB_FUZZ ) then
    MTXB_F_Run( MTXB_FUZZ[1], MTXB_FUZZ[2] );
    QuitGap( 0 );
fi;
