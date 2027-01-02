#############################################################################
##
##  This file is part of GAP, a system for computational discrete algebra.
##
##  Copyright of GAP belongs to its developers, whose names are too numerous
##  to list here. Please refer to the COPYRIGHT file for details.
##
##  SPDX-License-Identifier: GPL-2.0-or-later
##
##  The benchmark cases for the MeatAxe, see README.md. A case is added by
##
##      MTXB_AddCase( <name>, <setup>, <run> )
##
##  The function setup() builds the input and is not timed. The function
##  run( input ) is timed, and the value it returns is recorded as the
##  result of the case, so it should change if the answer were wrong.
##
##  Most cases apply one of the operations in MTXB_OPS to a module; their
##  name is <family>/<module>.<operation>. An optional fourth argument
##  <info> describes the input for verify.g, which computes some of the
##  results without the MeatAxe; see there.
##
##  To try a case by hand, start GAP in this directory and enter
##
##      gap> Read( "cases.g" );
##      gap> case := MTXB_Case( "perm/m11-gf3.Indecomposition" );;
##      gap> input := case.setup( );;
##      gap> case.run( input );  time;
##

if LoadPackage( "primgrp", false ) <> true
   or LoadPackage( "smallgrp", false ) <> true
   or LoadPackage( "classicalmaximals", false ) <> true then
    Error( "the cases need the packages primgrp, smallgrp and ",
           "classicalmaximals" );
fi;

SetInfoLevel( InfoClassicalMaximals, 0 );

MTXB_CASES := [];

MTXB_AddCase := function( name, setup, run, info... )
    if ForAny( MTXB_CASES, case -> case.name = name ) then
        Error( "there are two cases named ", name );
    fi;
    Add( MTXB_CASES, rec( name := name, setup := setup, run := run,
                          info := Concatenation( info, [ rec( ) ] )[1] ) );
    return name;
end;

MTXB_Case := name -> First( MTXB_CASES, case -> case.name = name );

MTXB_Reseed := function( seed )
    Reset( GlobalMersenneTwister, seed );
    Reset( GlobalRandomSource, seed );
end;

MTXB_ReadData := name -> ReadAsFunction( Concatenation( "data/", name ) )( );

#############################################################################
##
##  Constructing modules
##

MTXB_Module := function( gens, F )
    return GModuleByMats( List( gens, g -> ImmutableMatrix( F, g ) ), F );
end;

# <M> in a random basis. Modules from constructors are often in a special
# basis, such as permutation matrices or a direct sum, which the inputs
# should not give away.
MTXB_Scramble := function( M )
    local x;

    x := RandomInvertibleMat( M.dimension, M.field );
    return MTXB_Module( List( M.generators, g -> g ^ x ), M.field );
end;

# <M> with <k> more generators, random products of the given ones
MTXB_MoreGenerators := function( M, k )
    local G;

    G := Group( M.generators );
    return MTXB_Module( Concatenation( M.generators,
                                       List( [ 1 .. k ], i -> PseudoRandom( G ) ) ),
                        M.field );
end;

# the first primitive group of degree <n> and order <size>
MTXB_Primitive := function( n, size )
    return First( [ 1 .. NrPrimitiveGroups( n ) ],
                  i -> Size( PrimitiveGroup( n, i ) ) = size );
end;

# the action of the 2 x 2 matrix <A> on the homogeneous polynomials of
# degree <n> in x and y: row i + 1 holds the coefficients of
# (a x + b y)^(n-i) (c x + d y)^i at x^(n-j) y^j, for j = 0 .. n
MTXB_SymmetricPower := function( A, n )
    local a, b, c, d;

    a := A[1,1]; b := A[1,2]; c := A[2,1]; d := A[2,2];
    return List( [ 0 .. n ], i -> List( [ 0 .. n ], j ->
        Sum( [ Maximum( 0, j - i ) .. Minimum( j, n - i ) ], k ->
            Binomial( n - i, k ) * a ^ ( n - i - k ) * b ^ k
            * Binomial( i, j - k ) * c ^ ( i - j + k ) * d ^ ( j - k ),
            Zero( a ) ) ) );
end;

MTXB_SymmetricPowerModule := function( q, n )
    local G;

    G := SL( 2, q );
    return MTXB_Module( List( GeneratorsOfGroup( G ),
                              g -> MTXB_SymmetricPower( g, n ) ), GF( q ) );
end;

# a single matrix: a Jordan block of size <n> for the eigenvalue 1
MTXB_JordanBlock := function( n, F )
    local m, i;

    m := IdentityMat( n, F );
    for i in [ 1 .. n - 1 ] do
        m[i,i+1] := One( F );
    od;
    return MTXB_Module( [ m ], F );
end;

# a single matrix: the transposition of the first two of <n> points
MTXB_Transposition := function( n, F )
    return MTXB_Module( [ PermutationMat( (1,2), n, F ) ], F );
end;

# a single matrix with blocks [[C, 1], [0, C]] for the companion matrix C
# of a random primitive polynomial of degree <d>: uniserial with two
# composition factors, whose endomorphism ring has residue field GF(q^d)
MTXB_Glued := function( F, d )
    local C, m;

    C := CompanionMat( RandomPrimitivePolynomial( F, d ) );
    m := DirectSumMat( C, C );
    m{[ 1 .. d ]}{[ d + 1 .. 2 * d ]} := C ^ 0;
    return MTXB_Module( [ m ], F );
end;

# a random extension of <m2> by <m1>: generators in block upper
# triangular form with random upper right blocks
MTXB_MixedSum := function( m1, m2 )
    local d1, d2, F, gens;

    d1 := m1.dimension;
    d2 := m2.dimension;
    F := m1.field;
    gens := List( DirectSumGModule( m1, m2 ).generators, MutableCopyMatrix );
    Perform( gens, function( g )
        g{[ 1 .. d1 ]}{[ d1 + 1 .. d1 + d2 ]} := RandomMat( d1, d2, F );
    end );
    return MTXB_Module( gens, F );
end;

# the direct sum of the modules in the list <L>
MTXB_Sum := L -> Iterated( L, DirectSumGModule );

# the composition factors of <M> of dimension <d>, in a basis not given
# away; used to construct irreducible modules
MTXB_Factors := function( M, d )
    return List( Filtered( MTX.CollectedFactors( M ),
                           x -> x[1].dimension = d ),
                 x -> MTXB_Scramble( x[1] ) );
end;

#############################################################################
##
##  Operations
##
##  MTXB_OPS.<op>( <M> ) computes something for the module <M>, checks it
##  where that is cheap, and returns what is recorded: an invariant such as
##  the dimensions of the composition factors, or a string saying what was
##  wrong.
##

MTXB_IsHom := function( M, N, h )
    return ForAll( [ 1 .. Length( M.generators ) ],
                   i -> M.generators[i] * h = h * N.generators[i] );
end;

# the number of homomorphisms in <homs> from <M> to <N>, if they are
# homomorphisms and linearly independent
MTXB_CheckHoms := function( M, N, homs )
    local vecs;

    if not ForAll( homs, h -> MTXB_IsHom( M, N, h ) ) then
        return "not homomorphisms";
    fi;
    if homs <> [ ] then
        vecs := List( homs, h -> Concatenation( List( h, ShallowCopy ) ) );
        if RankMat( vecs ) < Length( homs ) then
            return "not independent";
        fi;
    fi;
    return Length( homs );
end;

# the dimensions of the summands, if they are submodules and their sum is
# direct and the whole module
MTXB_CheckSummands := function( M, d )
    if RankMat( Concatenation( List( d, x -> x[1] ) ) ) <> M.dimension then
        return "not a decomposition";
    fi;
    if not ForAll( d, x -> ForAll( M.generators, g ->
            RankMat( Concatenation( x[1], x[1] * g ) ) = Length( x[1] ) ) ) then
        return "not submodules";
    fi;
    return Collected( List( d, x -> x[2].dimension ) );
end;

# whether <x> is an isomorphism from <M> to <N>
MTXB_IsIsomorphism := function( M, N, x )
    return x <> fail and RankMat( x ) = M.dimension and MTXB_IsHom( M, N, x );
end;

MTXB_SubmoduleDimensions := L -> Collected( List( L, Length ) );

MTXB_OPS := rec(
    IsIrreducible := M -> MTX.IsIrreducible( M ),

    CompositionFactors := M -> SortedList( List( MTX.CollectedFactors( M ),
                                   x -> [ x[1].dimension, x[2] ] ) ),

    CompositionSeries := M -> Length( MTX.BasesCompositionSeries( M ) ) - 1,

    # for an irreducible module, whether it is absolutely irreducible and the
    # degree of a splitting field
    AbsolutelyIrreducible := function( M )
        if not MTX.IsIrreducible( M ) then
            return "reducible";
        fi;
        return [ MTX.IsAbsolutelyIrreducible( M ),
                 MTX.DegreeSplittingField( M ) ];
    end,

    # for an absolutely irreducible module, which invariant forms exist
    Forms := function( M )
        local F, b, s, r, qf;

        if not MTX.IsIrreducible( M )
           or not MTX.IsAbsolutelyIrreducible( M ) then
            return "not absolutely irreducible";
        fi;
        F := M.field;
        b := MTX.InvariantBilinearForm( M );
        if b <> fail and not ForAll( M.generators,
                                     g -> g * b * TransposedMat( g ) = b ) then
            return "wrong bilinear form";
        fi;
        s := fail;
        if DegreeOverPrimeField( F ) mod 2 = 0 then
            s := MTX.InvariantSesquilinearForm( M );
            r := RootInt( Size( F ), 2 );
            if s <> fail and not ForAll( M.generators,
                g -> g * s * TransposedMat( List( g, v -> List( v, e -> e ^ r ) ) )
                     = s ) then
                return "wrong sesquilinear form";
            fi;
        fi;
        qf := MTX.InvariantQuadraticForm( M );
        return [ b <> fail, s <> fail, qf <> fail, MTX.OrthogonalSign( M ) ];
    end,

    Endomorphisms := M -> MTXB_CheckHoms( M, M,
                              MTX.BasisModuleEndomorphisms( M ) ),

    Indecomposition := M -> MTXB_CheckSummands( M, MTX.Indecomposition( M ) ),

    IsIndecomposable := M -> MTX.IsIndecomposable( M ),

    HomogeneousComponents := M -> SortedList( List(
        MTX.HomogeneousComponents( M ),
        c -> [ c.component[2].dimension, Length( c.indices ) ] ) ),

    Automorphisms := M -> Size( MTX.ModuleAutomorphisms( M ) ),

    Socle := M -> Length( MTX.BasisSocle( M ) ),

    Radical := M -> Length( MTX.BasisRadical( M ) ),

    Submodules := M -> MTXB_SubmoduleDimensions( MTX.BasesSubmodules( M ) ),

    MinimalSubmodules := M -> MTXB_SubmoduleDimensions(
                                  MTX.BasesMinimalSubmodules( M ) ),

    MaximalSubmodules := M -> MTXB_SubmoduleDimensions(
                                  MTX.BasesMaximalSubmodules( M ) ),
);

# MTXB_ModuleCases( <name>, <module>, <ops>[, <info>] ) adds the case
# <name>.<op> for each operation in the list <ops>, applied to the module
# returned by the function <module>.
MTXB_ModuleCases := function( name, module, ops, info... )
    info := Concatenation( info, [ rec( ) ] )[1];
    return List( ops, op -> MTXB_AddCase( Concatenation( name, ".", op ),
                                          module, MTXB_OPS.(op), info ) );
end;

# MTXB_PairCases( <name>, <pair>[, <info>] ) adds the cases
# <name>.Isomorphism and <name>.BasisModuleHomomorphisms for the modules M
# and N in the record returned by the function <pair>.
MTXB_PairCases := function( name, pair, info... )
    local iso;

    info := Concatenation( info, [ rec( ) ] )[1];
    iso := function( p )
        local x;

        x := MTX.IsomorphismModules( p.M, p.N );
        if x = fail then
            return false;
        elif MTXB_IsIsomorphism( p.M, p.N, x ) then
            return true;
        fi;
        return "not an isomorphism";
    end;
    return [ MTXB_AddCase( Concatenation( name, ".Isomorphism" ), pair, iso,
                           info ),
             MTXB_AddCase( Concatenation( name, ".BasisModuleHomomorphisms" ),
                 pair, p -> MTXB_CheckHoms( p.M, p.N,
                                MTX.BasisModuleHomomorphisms( p.M, p.N ) ),
                 info ) ];
end;

# MTXB_HomCases( <name>, <pair>[, <info>] ) adds the case
# <name>.Homomorphisms for the irreducible module V and the module N in the
# record returned by <pair>.
MTXB_HomCases := function( name, pair, info... )
    return MTXB_AddCase( Concatenation( name, ".Homomorphisms" ), pair,
        p -> MTXB_CheckHoms( p.V, p.N, MTX.Homomorphisms( p.V, p.N ) ),
        Concatenation( info, [ rec( ) ] )[1] );
end;

MTXB_FieldName := q -> Concatenation( "gf", String( q ) );

#############################################################################
##
##  perm: permutation modules of simple groups, over fields of each
##  characteristic dividing the group order and one not dividing it
##

MTXB_PERM_OPS := [ "CompositionFactors", "Endomorphisms", "Indecomposition",
                   "Socle", "Radical" ];

Perform( [
    [ "m11", {} -> MathieuGroup( 11 ), [ 2, 3, 5, 11, 7 ], "M11" ],
    [ "m12", {} -> MathieuGroup( 12 ), [ 2, 3, 5, 11, 7 ], "M12" ],
    [ "m22", {} -> MathieuGroup( 22 ), [ 2, 3, 5, 7, 11, 13 ], "M22" ],
    [ "m23", {} -> MathieuGroup( 23 ), [ 2, 3, 23, 13 ], "M23" ],
    [ "m24", {} -> MathieuGroup( 24 ), [ 2, 3, 23, 13 ], "M24" ],
    [ "l2_11", {} -> PrimitiveGroup( 11, MTXB_Primitive( 11, 660 ) ),
      [ 2, 3, 5, 11, 7 ], "L2(11)" ],
    [ "l3_4", {} -> PrimitiveGroup( 21, MTXB_Primitive( 21, 20160 ) ),
      [ 2, 3, 5, 7, 11 ], "L3(4)" ],
    [ "u3_3", {} -> PrimitiveGroup( 28, MTXB_Primitive( 28, 6048 ) ),
      [ 2, 3, 7, 5 ], "U3(3)" ],
    [ "a7", {} -> PrimitiveGroup( 15, MTXB_Primitive( 15, 2520 ) ),
      [ 2, 3, 5, 7, 11 ], "A7" ],
    [ "s8-3sets", {} -> Action( SymmetricGroup( 8 ),
                                Combinations( [ 1 .. 8 ], 3 ), OnSets ),
      [ 2, 3, 5, 7, 11 ], "A8.2" ],
    [ "j2", {} -> PrimitiveGroup( 100, MTXB_Primitive( 100, 604800 ) ),
      [ 2, 3, 5, 7, 11 ], "J2" ],
    [ "hs", {} -> PrimitiveGroup( 100, MTXB_Primitive( 100, 44352000 ) ),
      [ 2, 3, 5, 7, 13 ], "HS" ],
  ], x -> List( x[3], p ->
    MTXB_ModuleCases( Concatenation( "perm/", x[1], "-", MTXB_FieldName( p ) ),
        {} -> MTXB_Scramble( PermutationGModule( x[2]( ), GF( p ) ) ),
        MTXB_PERM_OPS,
        rec( kind := "perm", group := x[2], q := p, table := x[4] ) ) ) );

#############################################################################
##
##  perm-large: permutation modules of degree 77 to 759 of sporadic groups
##

Perform( [
    [ "m22-77", 77, 443520, "M22" ],
    [ "m23-253", 253, 10200960, "M23" ],
    [ "m24-276", 276, 244823040, "M24" ],
    [ "m24-759", 759, 244823040, "M24" ],
    [ "j2-280", 280, 604800, "J2" ],
    [ "hs-176", 176, 44352000, "HS" ],
    [ "mcl-275", 275, 898128000, "McL" ],
    [ "co3-276", 276, 495766656000, "Co3" ],
  ], x -> List( [ 2, 3, 5 ], p ->
    MTXB_ModuleCases( Concatenation( "perm-large/", x[1], "-",
                                     MTXB_FieldName( p ) ),
        {} -> MTXB_Scramble( PermutationGModule(
                  PrimitiveGroup( x[2], MTXB_Primitive( x[2], x[3] ) ), GF( p ) ) ),
        [ "CompositionFactors", "Endomorphisms", "Indecomposition", "Socle" ],
        rec( kind := "perm", q := p, table := x[4],
             group := {} -> PrimitiveGroup( x[2], MTXB_Primitive( x[2], x[3] ) ) ) ) ) );

#############################################################################
##
##  regular: regular modules of small groups; over fields whose
##  characteristic divides the group order they have projective
##  indecomposable summands that are not simple
##

MTXB_REGULAR_OPS := [ "CompositionFactors", "Endomorphisms",
                      "Indecomposition", "HomogeneousComponents" ];

Perform( [
    [ "c2xc2xc2", {} -> ElementaryAbelianGroup( IsPermGroup, 8 ), [ 2, 3 ], fail ],
    [ "d8", {} -> DihedralGroup( IsPermGroup, 8 ), [ 2, 3 ], fail ],
    [ "c3xc3", {} -> ElementaryAbelianGroup( IsPermGroup, 9 ), [ 3, 4 ], fail ],
    [ "s4", {} -> SymmetricGroup( 4 ), [ 2, 3, 4, 9, 5 ], fail ],
    [ "sl2_3", {} -> SL( 2, 3 ), [ 2, 3, 4, 9, 5 ], fail ],
    [ "a5", {} -> AlternatingGroup( 5 ), [ 2, 3, 4, 5, 25, 7 ], "A5" ],
    [ "s5", {} -> SymmetricGroup( 5 ), [ 2, 3, 5, 7, 101, 257 ], "A5.2" ],
    [ "sl2_5", {} -> SL( 2, 5 ), [ 2, 3, 5, 9, 11 ], "2.A5" ],
    [ "l2_7", {} -> PSL( 2, 7 ), [ 2, 3, 7, 5 ], "L3(2)" ],
    [ "a6", {} -> AlternatingGroup( 6 ), [ 2, 3, 5, 7 ], "A6" ],
  ], x -> List( x[3], q ->
    MTXB_ModuleCases( Concatenation( "regular/", x[1], "-",
                                     MTXB_FieldName( q ) ),
        {} -> MTXB_Scramble( RegularModule( x[2]( ), GF( q ) )[2] ),
        MTXB_REGULAR_OPS,
        rec( kind := "regular", group := x[2], q := q, table := x[4] ) ) ) );

# the automorphisms of small regular modules: the units of the group algebra
Perform( [
    [ "c2xc2xc2-gf2", {} -> ElementaryAbelianGroup( IsPermGroup, 8 ), 2 ],
    [ "s4-gf2", {} -> SymmetricGroup( 4 ), 2 ],
    [ "s4-gf3", {} -> SymmetricGroup( 4 ), 3 ],
    [ "sl2_3-gf3", {} -> SL( 2, 3 ), 3 ],
  ], function( x )
    MTXB_ModuleCases( Concatenation( "regular/", x[1] ),
        {} -> MTXB_Scramble( RegularModule( x[2]( ), GF( x[3] ) )[2] ),
        [ "Automorphisms" ],
        rec( kind := "regular", group := x[2], q := x[3], table := fail ) );
end );

#############################################################################
##
##  maximals: the natural modules of the maximal subgroups of classical
##  groups from the package classicalmaximals, of all Aschbacher classes:
##  reducible, imprimitive, over an extension field (irreducible but not
##  absolutely irreducible), tensor products, subfield, classical and almost
##  simple groups. Each case applies the operation to all of them and
##  records the list of results.
##

MTXB_MAXIMALS_OPS := [ "CompositionFactors", "AbsolutelyIrreducible",
                       "Forms", "Endomorphisms", "Indecomposition" ];

Perform( [ [ "L", 4, 3 ], [ "L", 6, 2 ], [ "L", 3, 4 ], [ "L", 5, 4 ],
           [ "U", 4, 3 ], [ "U", 6, 2 ], [ "S", 6, 3 ], [ "S", 8, 2 ],
           [ "O+", 8, 2 ], [ "O-", 8, 3 ], [ "O", 7, 3 ] ], function( x )
    local name, op;

    name := Concatenation( "maximals/", x[1], String( x[2] ), "_",
                           String( x[3] ) );
    for op in MTXB_MAXIMALS_OPS do
        MTXB_AddCase( Concatenation( name, ".", op ),
            function( )
                local L;

                L := ClassicalMaximalsGeneric( x[1], x[2], x[3] );
                return List( L, H -> MTXB_Scramble( GModuleByMats(
                    GeneratorsOfGroup( H ), DefaultFieldOfMatrixGroup( H ) ) ) );
            end,
            ( op -> L -> List( L, MTXB_OPS.(op) ) )( op ),
            rec( kind := "maximals" ) );
    od;
end );

#############################################################################
##
##  natural: natural modules of classical groups, some with many generators
##  as in issue #6281, and natural modules over an extension field written
##  over the prime field, which are irreducible but not absolutely
##

MTXB_NATURAL_OPS := [ "IsIrreducible", "AbsolutelyIrreducible", "Forms",
                      "Endomorphisms", "Automorphisms" ];

Perform( [
    [ "sl20-gf2", {} -> SL( 20, 2 ) ],
    [ "sl50-gf3", {} -> SL( 50, 3 ) ],
    [ "sl12-gf4", {} -> SL( 12, 4 ) ],
    [ "sl8-gf9", {} -> SL( 8, 9 ) ],
    [ "sl6-gf25", {} -> SL( 6, 25 ) ],
    [ "sl4-gf101", {} -> SL( 4, 101 ) ],
    [ "sl3-gf65537", {} -> SL( 3, 65537 ) ],
    [ "sp8-gf3", {} -> Sp( 8, 3 ) ],
    [ "sp30-gf2", {} -> Sp( 30, 2 ) ],
    [ "su6-gf4", {} -> SU( 6, 2 ) ],
    [ "su9-gf9", {} -> SU( 9, 3 ) ],
    [ "o+8-gf2", {} -> Omega( 1, 8, 2 ) ],
    [ "o-10-gf3", {} -> Omega( -1, 10, 3 ) ],
    [ "o7-gf5", {} -> Omega( 7, 5 ) ],
    [ "o+40-gf3", {} -> Omega( 1, 40, 3 ) ],
  ], x -> MTXB_ModuleCases( Concatenation( "natural/", x[1] ),
            {} -> MTXB_Scramble( NaturalGModule( x[2]( ) ) ),
            MTXB_NATURAL_OPS, rec( kind := "absirr" ) ) );

# more generators: random products of the given ones
Perform( [
    [ "sl20-gf4+10", {} -> SL( 20, 4 ), 10 ],
    [ "sp30-gf2+10", {} -> Sp( 30, 2 ), 10 ],
    [ "gl56-gf25+10", {} -> GL( 56, 25 ), 10 ],
  ], x -> MTXB_ModuleCases( Concatenation( "natural/", x[1] ),
            {} -> MTXB_Scramble( MTXB_MoreGenerators(
                       NaturalGModule( x[2]( ) ), x[3] ) ),
            [ "IsIrreducible", "AbsolutelyIrreducible", "Endomorphisms" ],
            rec( kind := "absirr" ) ) );

# SL(n, q^e) written over GF(q), of dimension n * e
Perform( [
    [ "sl3-gf4-over-gf2", 3, 4, 2 ],
    [ "sl10-gf8-over-gf2", 10, 8, 2 ],
    [ "sl6-gf9-over-gf3", 6, 9, 3 ],
    [ "sl4-gf625-over-gf5", 4, 625, 5 ],
  ], x -> MTXB_ModuleCases( Concatenation( "natural/", x[1] ),
            function( )
                local B;

                B := Basis( AsVectorSpace( GF( x[4] ), GF( x[3] ) ) );
                return MTXB_Scramble( MTXB_Module(
                    List( GeneratorsOfGroup( SL( x[2], x[3] ) ),
                          g -> BlownUpMat( B, g ) ), GF( x[4] ) ) );
            end,
            [ "IsIrreducible", "AbsolutelyIrreducible", "Endomorphisms",
              "Indecomposition" ],
            rec( kind := "blownup", degree := LogInt( x[3], x[4] ) ) ) );

#############################################################################
##
##  tensor: tensor products, exterior squares and duals, which in positive
##  characteristic need not be semisimple
##

MTXB_TENSOR_OPS := [ "CompositionFactors", "Endomorphisms", "Indecomposition",
                     "Socle", "Radical" ];

Perform( [
    # V tensor V^* for SL(n,q) with p dividing n contains the trivial module
    # twice, in a non-split way
    [ "sl4-gf2.VxV*", {} -> NaturalGModule( SL( 4, 2 ) ), "dual",
      {} -> SL( 4, 2 ), "A8" ],
    [ "sl6-gf3.VxV*", {} -> NaturalGModule( SL( 6, 3 ) ), "dual" ],
    [ "sl10-gf2.VxV*", {} -> NaturalGModule( SL( 10, 2 ) ), "dual" ],
    [ "sl12-gf3.VxV*", {} -> NaturalGModule( SL( 12, 3 ) ), "dual" ],
    [ "m24-11-gf2.VxV*", {} -> MTXB_Factors(
        PermutationGModule( MathieuGroup( 24 ), GF( 2 ) ), 11 )[1], "dual",
      {} -> MathieuGroup( 24 ), "M24" ],
    [ "sl5-gf5.VxV*", {} -> NaturalGModule( SL( 5, 5 ) ), "dual" ],
    [ "sl3-gf7.VxV*", {} -> NaturalGModule( SL( 3, 7 ) ), "dual" ],
    [ "sl2-gf8.VxV", {} -> NaturalGModule( SL( 2, 8 ) ), "square",
      {} -> SL( 2, 8 ), "L2(8)" ],
    [ "sl3-gf5.VxV", {} -> NaturalGModule( SL( 3, 5 ) ), "square",
      {} -> SL( 3, 5 ), "L3(5)" ],
    [ "sp6-gf2.wedge", {} -> NaturalGModule( Sp( 6, 2 ) ), "wedge",
      {} -> Sp( 6, 2 ), "S6(2)" ],
    [ "sl8-gf2.wedge", {} -> NaturalGModule( SL( 8, 2 ) ), "wedge" ],
    [ "sp4-gf3.wedge", {} -> NaturalGModule( Sp( 4, 3 ) ), "wedge",
      {} -> Sp( 4, 3 ), "2.U4(2)" ],
    [ "m11-10-gf2.VxV", {} -> MTXB_Factors(
        PermutationGModule( MathieuGroup( 11 ), GF( 2 ) ), 10 )[1], "square",
      {} -> MathieuGroup( 11 ), "M11" ],
    [ "m24-11-gf2.VxV", {} -> MTXB_Factors(
        PermutationGModule( MathieuGroup( 24 ), GF( 2 ) ), 11 )[1], "square",
      {} -> MathieuGroup( 24 ), "M24" ],
    [ "sl2-gf4.VxVxV", {} -> NaturalGModule( SL( 2, 4 ) ), "cube",
      {} -> SL( 2, 4 ), "A5" ],
  ], x -> MTXB_ModuleCases( Concatenation( "tensor/", x[1] ),
    function( )
        local V;

        V := x[2]( );
        if x[3] = "dual" then
            V := TensorProductGModule( V, DualGModule( V ) );
        elif x[3] = "square" then
            V := TensorProductGModule( V, V );
        elif x[3] = "cube" then
            V := TensorProductGModule( TensorProductGModule( V, V ), V );
        else
            V := WedgeGModule( V );
        fi;
        return MTXB_Scramble( V );
    end,
    MTXB_TENSOR_OPS,
    rec( group := Concatenation( x, [ fail, fail ] )[4],
         table := Concatenation( x, [ fail, fail ] )[5] ) ) );

#############################################################################
##
##  sympow: the symmetric powers of the natural module of SL(2,q); for
##  degrees n >= p they are not semisimple in general
##

MTXB_SYMPOW_OPS := [ "IsIrreducible", "CompositionFactors", "Indecomposition",
                     "Socle", "Submodules" ];

Perform( [ [ 5, [ 4, 5, 9, 12, 24 ], "2.A5" ],
           [ 7, [ 6, 7, 13, 20, 48 ], "2.L2(7)" ],
           [ 9, [ 8, 9, 10, 26 ], "2.A6" ],
           [ 8, [ 7, 8, 9, 15 ], "L2(8)" ],
           [ 25, [ 24, 25, 30 ], "2.L2(25)" ] ], x -> List( x[2], n ->
    MTXB_ModuleCases( Concatenation( "sympow/sl2-", MTXB_FieldName( x[1] ),
                                     "-deg", String( n ) ),
        {} -> MTXB_Scramble( MTXB_SymmetricPowerModule( x[1], n ) ),
        MTXB_SYMPOW_OPS,
        rec( group := {} -> SL( 2, x[1] ), table := x[3] ) ) ) );

#############################################################################
##
##  cyclic: modules for a single matrix: Jordan blocks (uniserial),
##  transpositions (one non-split summand and many trivial ones), and
##  uniserial modules with two composition factors over an extension field
##

Perform( [ [ 60, 3 ], [ 30, 4 ], [ 120, 2 ], [ 40, 101 ] ], x ->
    MTXB_ModuleCases( Concatenation( "cyclic/jordan", String( x[1] ), "-",
                                     MTXB_FieldName( x[2] ) ),
        {} -> MTXB_Scramble( MTXB_JordanBlock( x[1], GF( x[2] ) ) ),
        [ "Indecomposition", "IsIndecomposable", "Endomorphisms", "Socle",
          "Radical", "CompositionSeries", "Submodules", "Automorphisms" ],
        rec( kind := "jordan", n := x[1], q := x[2] ) ) );

# on 300 points, the endomorphism ring has dimension 89402
Perform( [ [ 40, 2 ], [ 100, 2 ], [ 300, 2 ], [ 40, 5 ] ], x ->
    MTXB_ModuleCases( Concatenation( "cyclic/transposition", String( x[1] ),
                                     "-", MTXB_FieldName( x[2] ) ),
        {} -> MTXB_Scramble( MTXB_Transposition( x[1], GF( x[2] ) ) ),
        Filtered( [ "Indecomposition", "HomogeneousComponents",
                    "Endomorphisms", "Socle", "Radical", "CompositionSeries" ],
                  op -> x[1] < 300 or op <> "Endomorphisms" ),
        rec( kind := "transposition", n := x[1], q := x[2] ) ) );

# MTX.ModuleAutomorphisms needs GF(q^d), which for 5^40 and 1009^8 has no
# cheap Conway polynomial
Perform( [ [ 2, 60, true ], [ 3, 30, true ], [ 5, 40, false ],
           [ 1009, 8, false ] ], x ->
    MTXB_ModuleCases( Concatenation( "cyclic/glued-", MTXB_FieldName( x[1] ),
                                     "-d", String( x[2] ) ),
        {} -> MTXB_Scramble( MTXB_Glued( GF( x[1] ), x[2] ) ),
        Concatenation( [ "IsIndecomposable", "Indecomposition",
                         "Endomorphisms" ],
                       Filtered( [ "Automorphisms" ], op -> x[3] ) ),
        rec( kind := "glued", q := x[1], d := x[2] ) ) );

#############################################################################
##
##  sums: direct sums with repeated summands, and non-split extensions
##

MTXB_SUM_OPS := [ "Indecomposition", "HomogeneousComponents", "Endomorphisms",
                  "Automorphisms", "Socle" ];

# the natural module V of a subgroup of GL(56,25) with twelve generators,
# from issue #6281
MTXB_Issue6281 := function( )
    local G, H, V;

    G := GL( 56, GF( 25 ) );
    H := Subgroup( G, Concatenation( GeneratorsOfGroup( G ),
                                     List( [ 1 .. 10 ], i -> PseudoRandom( G ) ) ) );
    V := NaturalGModule( H );
    MTX.IsIrreducible( V );
    return V;
end;

Perform( [
    [ "issue6281.VxV", {} -> MTXB_Issue6281( ), 2 ],
    [ "sl5-gf4.V^4", {} -> NaturalGModule( SL( 5, 4 ) ), 4 ],
    [ "sl5-gf4.V^8", {} -> NaturalGModule( SL( 5, 4 ) ), 8 ],
    [ "gl20-gf4+6.VxV", {} -> MTXB_MoreGenerators(
                                  NaturalGModule( GL( 20, 4 ) ), 6 ), 2 ],
    [ "sl10-gf101.V^3", {} -> NaturalGModule( SL( 10, 101 ) ), 3 ],
  ], x -> MTXB_ModuleCases( Concatenation( "sums/", x[1] ),
            {} -> MTXB_Scramble( MTXB_Sum( ListWithIdenticalEntries(
                                     x[3], x[2]( ) ) ) ),
            MTXB_SUM_OPS, rec( kind := "power", copies := x[3] ) ) );

# V^3 + V^* + the Frobenius twist of V, for V natural of SL(4,9)
MTXB_ModuleCases( "sums/sl4-gf9.mixed",
    function( )
        local V;

        V := NaturalGModule( SL( 4, 9 ) );
        return MTXB_Scramble( MTXB_Sum( [ V, V, V, DualGModule( V ),
            MTXB_Module( List( V.generators, g -> List( g,
                             v -> List( v, e -> e ^ 3 ) ) ), GF( 9 ) ) ] ) );
    end,
    MTXB_SUM_OPS,
    # V, V^* and the twist are absolutely irreducible and not isomorphic
    rec( expected := rec(
        Indecomposition := [ [ 4, 5 ] ],
        HomogeneousComponents := [ [ 4, 1 ], [ 4, 1 ], [ 4, 3 ] ],
        Endomorphisms := 3 ^ 2 + 1 + 1,
        Automorphisms := Size( GL( 3, 9 ) ) * 8 * 8,
        Socle := 20 ) ) );

# non-split extensions of the natural modules of GL(2,5) and GL(3,5), as
# modules for the free group on two generators, and the split one
MTXB_ModuleCases( "sums/gl2-gl3-gf5.extensions",
    function( )
        local V2, V3;

        V2 := NaturalGModule( GL( 2, 5 ) );
        V3 := NaturalGModule( GL( 3, 5 ) );
        return MTXB_Scramble( MTXB_Sum( [ DirectSumGModule( V2, V3 ),
                                          MTXB_MixedSum( V2, V3 ),
                                          MTXB_MixedSum( V2, V3 ) ] ) );
    end,
    Concatenation( MTXB_SUM_OPS, [ "Radical" ] ), rec( kind := "brute" ) );

MTXB_HomCases( "sums/issue6281", function( )
    local V;

    V := MTXB_Issue6281( );
    return rec( V := V, N := MTXB_Scramble( DirectSumGModule( V, V ) ) );
end, rec( kind := "power", copies := 2 ) );

MTXB_HomCases( "sums/sl5-gf4.V^8", function( )
    local V;

    V := MTXB_Scramble( NaturalGModule( SL( 5, 4 ) ) );
    MTX.IsIrreducible( V );
    return rec( V := V, N := MTXB_Scramble( MTXB_Sum(
                                 ListWithIdenticalEntries( 8, V ) ) ) );
end, rec( kind := "power", copies := 8 ) );

#############################################################################
##
##  lattice: small modules with many submodules
##

Perform( [
    [ "c2xc2xc2-gf2", {} -> RegularModule(
                              ElementaryAbelianGroup( IsPermGroup, 8 ), GF( 2 ) )[2] ],
    [ "c3xc3-gf3", {} -> RegularModule(
                           ElementaryAbelianGroup( IsPermGroup, 9 ), GF( 3 ) )[2] ],
    [ "d8-gf2", {} -> RegularModule( DihedralGroup( IsPermGroup, 8 ), GF( 2 ) )[2] ],
    [ "s4-perm-gf2", {} -> PermutationGModule( SymmetricGroup( 4 ), GF( 2 ) ) ],
    [ "trivial4-gf3", {} -> MTXB_Module( [ IdentityMat( 4, GF( 3 ) ) ], GF( 3 ) ) ],
    [ "sl2-gf4.V^3", {} -> MTXB_Sum( ListWithIdenticalEntries( 3,
                               NaturalGModule( SL( 2, 4 ) ) ) ) ],
  ], x -> MTXB_ModuleCases( Concatenation( "lattice/", x[1] ),
            {} -> MTXB_Scramble( x[2]( ) ),
            [ "Submodules", "MinimalSubmodules", "MaximalSubmodules",
              "CompositionSeries" ], rec( kind := "lattice" ) ) );

#############################################################################
##
##  isomorphism: isomorphism tests between a module and the same module in
##  another basis, and between modules that are not isomorphic
##

Perform( [
    [ "perm-m24-gf2", {} -> PermutationGModule( MathieuGroup( 24 ), GF( 2 ) ),
      false ],
    [ "regular-s5-gf5", {} -> RegularModule( SymmetricGroup( 5 ), GF( 5 ) )[2],
      false ],
    [ "natural-sl12-gf4", {} -> NaturalGModule( SL( 12, 4 ) ), false ],
    [ "natural-sl12-gf4-dual", {} -> NaturalGModule( SL( 12, 4 ) ), true ],
    [ "sympow-sl2-gf7-deg20", {} -> MTXB_SymmetricPowerModule( 7, 20 ),
      false ],
  ], x -> MTXB_PairCases( Concatenation( "isomorphism/", x[1] ),
            function( )
                local M, N;

                M := x[2]( );
                N := M;
                if x[3] then
                    N := DualGModule( M );
                fi;
                return rec( M := MTXB_Scramble( M ), N := MTXB_Scramble( N ) );
            end, rec( kind := "brute" ) ) );

#############################################################################
##
##  callers: library functions that use the MeatAxe
##

# automorphism groups of p-groups, which use MTX.ModuleAutomorphisms
Perform( [ [ 256, 3000 ], [ 256, 6000 ], [ 384, 5000 ], [ 432, 500 ],
           [ 512, 2000 ], [ 576, 8000 ], [ 648, 500 ], [ 729, 100 ],
           [ 960, 5000 ] ], x ->
    MTXB_AddCase( Concatenation( "callers/AutomorphismGroup-",
                                 String( x[1] ), "-", String( x[2] ) ),
        {} -> SmallGroup( x[1], x[2] ),
        G -> Size( AutomorphismGroup( G ) ) ) );

# all irreducible modules over a prime field
Perform( [ [ "a5", {} -> AlternatingGroup( 5 ), 2, "A5" ],
           [ "m11", {} -> MathieuGroup( 11 ), 2, "M11" ],
           [ "m11", {} -> MathieuGroup( 11 ), 3, "M11" ],
           [ "l2_11", {} -> PSL( 2, 11 ), 5, "L2(11)" ] ], x ->
    MTXB_AddCase( Concatenation( "callers/IrreducibleModules-", x[1], "-",
                                 MTXB_FieldName( x[3] ) ),
        x[2],
        G -> SortedList( List( IrreducibleModules( G, GF( x[3] ), 0 )[2],
                               M -> M.dimension ) ),
        rec( kind := "irreducibles", group := x[2], q := x[3],
             table := x[4] ) ) );

#############################################################################
##
##  issue: modules from reports
##

# two modules of dimension 56 over GF(25)
MTXB_PairCases( "issue/iso56-gf25", function( )
    local gens;

    gens := MTXB_ReadData( "iso56.g" );
    return rec( M := MTXB_Module( gens[1], GF( 25 ) ),
                N := MTXB_Module( gens[2], GF( 25 ) ) );
end, rec( kind := "brute" ) );

# an 11-dimensional module over GF(3) whose automorphism group came out
# differently from run to run
MTXB_ModuleCases( "issue/aut11-gf3",
    {} -> MTXB_Module( MTXB_ReadData( "aut11.g" ), GF( 3 ) ),
    [ "Automorphisms", "Indecomposition" ], rec( kind := "brute" ) );

# the regular module of SmallGroup(240,3) over GF(101)
MTXB_ModuleCases( "issue/regular-240_3-gf101",
    {} -> RegularModule( SmallGroup( 240, 3 ), GF( 101 ) )[2],
    [ "HomogeneousComponents" ],
    rec( kind := "regular", group := {} -> SmallGroup( 240, 3 ), q := 101,
         table := fail ) );
