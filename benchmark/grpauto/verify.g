#############################################################################
##
##  This file is part of GAP, a system for computational discrete algebra.
##
##  Copyright of GAP belongs to its developers, whose names are too numerous
##  to list here. Please refer to the COPYRIGHT file for details.
##
##  SPDX-License-Identifier: GPL-2.0-or-later
##
##  Computes the result of a case of cases.g without AutomorphismGroup and
##  IsomorphismGroups, so that expected.json does not rest on the code it
##  tests. verify.py calls this in this directory as
##
##      gap -q -A --quitonbreak -c 'AUTB_VERIFY := "<name>";;' verify.g
##
##  and reads the line "@VERIFY <name> <method> <result>" printed here, with
##  tabs between the fields, if a method applies. The order of the
##  automorphism group of G comes from
##
##  - formula: formulas for abelian and extraspecial groups, for a simple
##    group S from the order of Out(S), for an almost simple group G with
##    socle S if G is normal in Aut(S), and for T wr P with T simple, where
##    Aut(G) is the normalizer of G in Aut(T) wr S_k;
##  - product: the direct factors of G, combined by the theorem of Bidwell,
##    Curran and McCaughan: if H and K have no common direct factor, then
##    |Aut(H x K)| = |Aut(H)| |Aut(K)| |Hom(H, Z(K))| |Hom(K, Z(H))|; and
##    Aut(F^k) = Aut(F) wr S_k if F has trivial centre;
##  - search: counting the images of a generating tuple that satisfy the
##    relations of a presentation and generate G, if there are few
##    candidates.
##
##  Whether G and H are isomorphic comes from
##
##  - construction: H is a copy of G made by AUTB_Copy;
##  - idgroup: the library of small groups;
##  - factors: the direct factors, identified by the library of small groups
##    or as simple groups (Krull-Remak-Schmidt);
##  - invariant: an invariant that differs, such as the orders of the
##    normal subgroups and their abelian invariants;
##  - search: an isomorphism found by a search over the images of the
##    generators of G, and checked.
##

SetUserPreference( "ReproducibleBehaviour", true );
SizeScreen( [ 4096 ] );

Read( "cases.g" );

#############################################################################
##
##  Order of the automorphism group
##

# the order of Aut(A) for the abelian group A with abelian invariants <inv>
# (Hillar and Rhea, Automorphisms of finite abelian groups, 2007)
AUTB_V_AutAbelian := function( inv )
    local result, p, e, n, k, d, c;

    result := 1;
    for p in Set( Concatenation( List( inv, Factors ) ) ) do
        # the exponents of the p-part, ascending
        e := SortedList( Filtered( List( inv, x -> Number( Factors( x ),
                                                           y -> y = p ) ),
                                   x -> x > 0 ) );
        n := Length( e );
        for k in [ 1 .. n ] do
            d := Maximum( Filtered( [ 1 .. n ], l -> e[l] = e[k] ) );
            c := Minimum( Filtered( [ 1 .. n ], l -> e[l] = e[k] ) );
            result := result * ( p ^ d - p ^ ( k - 1 ) )
                             * p ^ ( e[k] * ( n - d ) )
                             * p ^ ( ( e[k] - 1 ) * ( n - c + 1 ) );
        od;
    od;
    return result;
end;

# the order of Out(S) for the nonabelian simple group S, or fail
AUTB_V_OutSimple := function( S )
    local info, n, q, p, f, sporadic;

    info := IsomorphismTypeInfoFiniteSimpleGroup( S );
    if info.series = "A" then
        if info.parameter = 6 then
            return 4;
        fi;
        return 2;
    elif info.series = "Spor" then
        sporadic := rec( M11 := 1, M12 := 2, M22 := 2, M23 := 1, M24 := 1,
                         J1 := 1, J2 := 2, HS := 2 );
        if IsBound( sporadic.( info.shortname ) ) then
            return sporadic.( info.shortname );
        fi;
        return fail;
    elif info.series = "2B" then
        # Sz(2^f)
        return Length( Factors( info.parameter ) );
    elif not info.series in [ "L", "2A", "B", "C" ] then
        return fail;
    fi;
    n := info.parameter[1];
    q := info.parameter[2];
    p := SmallestRootInt( q );
    f := LogInt( q, p );
    if info.series = "L" and n = 2 then
        return Gcd( 2, q - 1 ) * f;
    elif info.series = "L" then
        return 2 * Gcd( n, q - 1 ) * f;
    elif info.series = "2A" then
        # U(n+1,q)
        return Gcd( n + 1, q + 1 ) * 2 * f;
    elif n = 2 and p = 2 then
        # B2(q) = C2(q) has a graph automorphism in characteristic 2
        return 2 * f;
    fi;
    return Gcd( 2, q - 1 ) * f;
end;

# whether every group between S and Aut(S) is normal in Aut(S), for the
# nonabelian simple group S, because Out(S) is abelian
AUTB_V_OutAbelian := function( S )
    local info;

    info := IsomorphismTypeInfoFiniteSimpleGroup( S );
    return info.series in [ "A", "Spor", "2B" ]
           or ( info.series = "L" and info.parameter[1] = 2 );
end;

# the order of Aut(G) for an extraspecial group G
AUTB_V_AutExtraspecial := function( G )
    local p, n, plus;

    p := SmallestRootInt( Size( G ) );
    n := ( LogInt( Size( G ), p ) - 1 ) / 2;
    if p = 2 then
        # 2^(2n) + 2^n or 2^(2n) - 2^n elements square to one
        plus := Number( G, x -> IsOne( x ^ 2 ) ) > 2 ^ ( 2 * n );
        if plus then
            return 2 ^ ( 2 * n ) * Size( GO( 1, 2 * n, 2 ) );
        fi;
        return 2 ^ ( 2 * n ) * Size( GO( -1, 2 * n, 2 ) );
    elif Exponent( G ) = p then
        return p ^ ( 2 * n ) * Size( Sp( 2 * n, p ) ) * ( p - 1 );
    elif n = 1 then
        return p ^ 3 * ( p - 1 );
    fi;
    return p ^ ( 2 * n ) * p ^ ( 2 * n - 1 ) * Size( Sp( 2 * n - 2, p ) )
           * ( p - 1 );
end;

AUTB_V_IsExtraspecial := function( G )
    local Z;

    if not IsPGroup( G ) or IsAbelian( G ) then
        return false;
    fi;
    Z := Centre( G );
    return IsPrimeInt( Size( Z ) ) and DerivedSubgroup( G ) = Z
           and FrattiniSubgroup( G ) = Z;
end;

# the order of Aut(G) for G = T^k : P, T simple and P transitive on the k
# factors, with no outer automorphisms of T in G; otherwise fail
AUTB_V_AutWreath := function( G )
    local S, comps, k, T, P, out;

    if not IsTrivial( SolvableRadical( G ) ) then
        return fail;
    fi;
    S := Socle( G );
    comps := DirectFactorsOfGroup( S );
    k := Length( comps );
    T := comps[1];
    if k = 1 or not IsSimpleGroup( T )
       or Size( G ) mod Size( S ) <> 0 then
        return fail;
    fi;
    P := Action( G, comps, OnPoints );
    out := AUTB_V_OutSimple( T );
    if not IsTransitive( P, [ 1 .. k ] ) or Size( G ) <> Size( S ) * Size( P )
       or out = fail then
        return fail;
    fi;
    return Size( T ) ^ k * out
           * Size( Normalizer( SymmetricGroup( k ), P ) );
end;

# true if <G> and <H> are isomorphic, false if not, fail if unknown; only
# for direct factors (simple groups and groups in the small groups library)
AUTB_V_Identical := function( G, H )
    if Size( G ) <> Size( H ) then
        return false;
    elif IsSimpleGroup( G ) and IsSimpleGroup( H ) and not IsAbelian( G ) then
        return IsomorphismTypeInfoFiniteSimpleGroup( G ).name
               = IsomorphismTypeInfoFiniteSimpleGroup( H ).name;
    elif ID_AVAILABLE( Size( G ) ) <> fail then
        return IdGroup( G ) = IdGroup( H );
    fi;
    return fail;
end;

# the order of Hom(A, B) for abelian groups with invariants <a> and <b>
AUTB_V_HomAbelian := { a, b } -> Product( a, x -> Product( b,
                                     y -> Gcd( x, y ) ) );

# the order of Aut(G) from the direct factors of G, or fail
AUTB_V_AutProduct := function( G, recurse )
    local factors, abelian, classes, F, i, aut, ab, z, k, a, size;

    factors := DirectFactorsOfGroup( G );
    if Length( factors ) = 1 then
        return fail;
    fi;

    # the abelian factors together, and the others up to isomorphism
    abelian := Filtered( factors, IsAbelian );
    classes := [ ];
    for F in Filtered( factors, x -> not IsAbelian( x ) ) do
        i := PositionProperty( classes,
                 c -> AUTB_V_Identical( c[1], F ) = true );
        if i = fail then
            if ForAny( classes, c -> AUTB_V_Identical( c[1], F ) = fail ) then
                return fail;
            fi;
            Add( classes, [ F, 1 ] );
        else
            classes[i][2] := classes[i][2] + 1;
        fi;
    od;

    # fold the blocks F^k and the abelian part into H, keeping the abelian
    # invariants of H/H' and Z(H)
    aut := 1;
    ab := [ ];
    z := [ ];
    for F in classes do
        k := F[2];
        F := F[1];
        if k > 1 and not IsTrivial( Centre( F ) ) then
            return fail;
        fi;
        a := recurse( F );
        if a = fail then
            return fail;
        fi;
        a := a ^ k * Factorial( k );
        aut := aut * a
               * AUTB_V_HomAbelian( ab, Concatenation(
                     ListWithIdenticalEntries( k,
                         AbelianInvariants( Centre( F ) ) ) ) )
               * AUTB_V_HomAbelian( Concatenation(
                     ListWithIdenticalEntries( k, AbelianInvariants( F ) ) ),
                     z );
        ab := Concatenation( ab, Concatenation( ListWithIdenticalEntries( k,
                  AbelianInvariants( F ) ) ) );
        z := Concatenation( z, Concatenation( ListWithIdenticalEntries( k,
                 AbelianInvariants( Centre( F ) ) ) ) );
    od;
    if abelian <> [ ] then
        a := Concatenation( List( abelian, AbelianInvariants ) );
        aut := aut * AUTB_V_AutAbelian( a ) * AUTB_V_HomAbelian( ab, a )
               * AUTB_V_HomAbelian( a, z );
    fi;
    return aut;
end;

# A function that maps a list <imgs> of elements of a group with identity
# <one> to the list of images of the elements of G under the homomorphism
# mapping <gens> to <imgs>, or to fail if there is none. The images are
# defined along a spanning tree of the Cayley graph of G and <gens>, and
# then checked on every edge of the graph.
AUTB_V_Extender := function( G, gens, one )
    local elms, n, k, mult, parent, via, order, seen, i, e, s, p;

    elms := AsSSortedList( G );
    n := Length( elms );
    k := Length( gens );
    mult := List( elms, x -> List( gens, g -> PositionSorted( elms, x * g ) ) );
    parent := [ ];
    via := [ ];
    order := [ PositionSorted( elms, One( G ) ) ];
    seen := BlistList( [ 1 .. n ], order );
    i := 1;
    while i <= Length( order ) do
        e := order[i];
        for s in [ 1 .. k ] do
            p := mult[e][s];
            if not seen[p] then
                seen[p] := true;
                parent[p] := e;
                via[p] := s;
                Add( order, p );
            fi;
        od;
        i := i + 1;
    od;

    return function( imgs )
        local img, e, s;

        img := [ ];
        img[ order[1] ] := one;
        for e in order{[ 2 .. n ]} do
            img[e] := img[ parent[e] ] * imgs[ via[e] ];
        od;
        for e in [ 1 .. n ] do
            for s in [ 1 .. k ] do
                if img[ mult[e][s] ] <> img[e] * imgs[s] then
                    return fail;
                fi;
            od;
        od;
        return img;
    end;
end;

# Call <found>( imgs ) for the lists <imgs> of images in H of generators of
# G that define injective homomorphisms, with the first image running over
# representatives of the classes of H only; <found> returns false to stop.
# Return fail if this means more than <limit> multiplications, otherwise
# the list of the generators of G.
AUTB_V_Monomorphisms := function( G, H, limit, found )
    local gens, classes, cands, work, extend, stop, x, search;

    if IsSolvableGroup( G ) then
        gens := MinimalGeneratingSet( G );
    else
        gens := SmallGeneratingSet( G );
    fi;
    if gens = [ ] then
        found( [ ] );
        return gens;
    fi;

    # isomorphisms preserve element orders and class sizes
    classes := ConjugacyClasses( H );
    cands := List( gens, g -> Filtered( classes, c ->
                 Order( Representative( c ) ) = Order( g )
                 and Size( c ) = Size( ConjugacyClass( G, g ) ) ) );
    work := Length( cands[1] ) * Size( G ) * Length( gens )
            * Product( cands{[ 2 .. Length( gens ) ]}, c -> Sum( c, Size ) );
    if work > limit then
        return fail;
    fi;
    cands := Concatenation( [ cands[1] ],
                            List( cands{[ 2 .. Length( gens ) ]},
                                  c -> Concatenation( List( c, AsList ) ) ) );

    extend := AUTB_V_Extender( G, gens, One( H ) );
    stop := false;
    search := function( imgs, i )
        local img, h;

        if stop then
            return;
        elif i > Length( gens ) then
            img := extend( imgs );
            if img <> fail and Number( img, IsOne ) = 1 then
                stop := not found( imgs );
            fi;
            return;
        fi;
        for h in cands[i] do
            search( Concatenation( imgs, [ h ] ), i + 1 );
        od;
    end;
    for x in cands[1] do
        search( [ Representative( x ) ], 2 );
    od;
    return gens;
end;

# the number of automorphisms of G, or fail if counting them means more
# than <limit> multiplications. Images of the first generator are tried up
# to conjugation only, and counted with the length of their class.
AUTB_V_AutSearch := function( G, limit )
    local count, reps, sizes, gens;

    count := 0;
    reps := [ ];
    sizes := [ ];
    gens := AUTB_V_Monomorphisms( G, G, limit, function( imgs )
        local i;

        if imgs = [ ] then
            count := count + 1;
            return true;
        fi;
        i := Position( reps, imgs[1] );
        if i = fail then
            Add( reps, imgs[1] );
            Add( sizes, Size( ConjugacyClass( G, imgs[1] ) ) );
            i := Length( reps );
        fi;
        count := count + sizes[i];
        return true;
    end );
    if gens = fail then
        return fail;
    fi;
    return count;
end;

# [ method, |Aut(G)| ], or fail
AUTB_V_Aut := function( G )
    local S, out, a;

    if IsAbelian( G ) then
        return [ "formula", AUTB_V_AutAbelian( AbelianInvariants( G ) ) ];
    elif IsSimpleGroup( G ) then
        out := AUTB_V_OutSimple( G );
        if out <> fail then
            return [ "formula", Size( G ) * out ];
        fi;
        return fail;
    fi;
    if IsTrivial( SolvableRadical( G ) ) then
        S := Socle( G );
        if IsSimpleGroup( S ) then
            out := AUTB_V_OutSimple( S );
            # G is normal in Aut(S) if Out(S) is abelian or G has index 2
            if out <> fail and ( AUTB_V_OutAbelian( S )
                                 or Size( S ) * out / Size( G ) <= 2 ) then
                return [ "formula", Size( S ) * out ];
            fi;
            return fail;
        fi;
    fi;
    if AUTB_V_IsExtraspecial( G ) then
        return [ "formula", AUTB_V_AutExtraspecial( G ) ];
    fi;
    a := AUTB_V_AutWreath( G );
    if a <> fail then
        return [ "formula", a ];
    fi;
    a := AUTB_V_AutProduct( G, function( F )
        local r;
        r := AUTB_V_Aut( F );
        if r = fail then
            return fail;
        fi;
        return r[2];
    end );
    if a <> fail then
        return [ "product", a ];
    fi;
    if Size( G ) <= 10000 then
        a := AUTB_V_AutSearch( G, 10 ^ 8 );
        if a <> fail then
            return [ "search", a ];
        fi;
    fi;
    return fail;
end;

#############################################################################
##
##  Isomorphism tests
##

# a list of invariants of G, cheap enough for the groups in the cases
AUTB_V_Invariants := G -> [
    Size( Centre( G ) ),
    AbelianInvariants( G ),
    List( DerivedSeriesOfGroup( G ), Size ),
    List( LowerCentralSeriesOfGroup( G ), Size ),
    Size( FrattiniSubgroup( G ) ),
    Collected( List( ConjugacyClasses( G ),
                     c -> [ Order( Representative( c ) ), Size( c ) ] ) ),
    Collected( List( NormalSubgroups( G ),
                     N -> [ Size( N ), AbelianInvariants( N ),
                            Size( Centre( N ) ) ] ) ) ];

# an isomorphism from G to H found by trying the images of the generators
# of G, false if there is none, or fail if that means more than <limit>
# multiplications
AUTB_V_IsoSearch := function( G, H, limit )
    local found, gens;

    found := fail;
    gens := AUTB_V_Monomorphisms( G, H, limit, function( imgs )
        found := imgs;
        return false;
    end );
    if gens = fail then
        return fail;
    elif found = fail then
        return false;
    fi;
    return GroupHomomorphismByImagesNC( G, H, gens, found );
end;

# the multiset of direct factors of G, identified, or fail
AUTB_V_FactorIds := function( G )
    local ids, F;

    ids := [ ];
    for F in DirectFactorsOfGroup( G ) do
        if IsSimpleGroup( F ) and not IsAbelian( F ) then
            Add( ids, IsomorphismTypeInfoFiniteSimpleGroup( F ).name );
        elif ID_AVAILABLE( Size( F ) ) <> fail then
            Add( ids, IdGroup( F ) );
        else
            return fail;
        fi;
    od;
    return SortedList( ids );
end;

# [ method, "iso" or "fail" ] for the pair [ G, H ], or fail
AUTB_V_Iso := function( pair )
    local G, H, a, b, iso;

    G := pair[1];
    H := pair[2];
    if Size( G ) <> Size( H ) then
        return [ "invariant", "fail" ];
    elif ID_AVAILABLE( Size( G ) ) <> fail then
        if IdGroup( G ) = IdGroup( H ) then
            return [ "idgroup", "iso" ];
        fi;
        return [ "idgroup", "fail" ];
    elif IsSimpleGroup( G ) and IsSimpleGroup( H ) then
        if IsomorphismTypeInfoFiniteSimpleGroup( G ).name
           = IsomorphismTypeInfoFiniteSimpleGroup( H ).name then
            return [ "factors", "iso" ];
        fi;
        return [ "factors", "fail" ];
    fi;
    a := AUTB_V_FactorIds( G );
    b := AUTB_V_FactorIds( H );
    if a <> fail and b <> fail and ( Length( a ) > 1 or Length( b ) > 1 ) then
        if a = b then
            return [ "factors", "iso" ];
        fi;
        return [ "factors", "fail" ];
    fi;
    if AUTB_V_Invariants( G ) <> AUTB_V_Invariants( H ) then
        return [ "invariant", "fail" ];
    fi;
    iso := AUTB_V_IsoSearch( G, H, 10 ^ 8 );
    if iso = false then
        return [ "search", "fail" ];
    elif iso <> fail and AUTB_CheckIso( pair, iso ) = "iso" then
        return [ "search", "iso" ];
    fi;
    return fail;
end;

#############################################################################
##
##  Cases
##

# [ method, result ] for the case <case>, or fail
AUTB_V_Case := function( case )
    local input, results;

    AUTB_Reseed( 1 );
    input := case.setup( );
    if case.run = AUTB_SizeAut then
        return AUTB_V_Aut( input );
    elif case.run = AUTB_Isomorphism then
        # the copies made by AUTB_Group are isomorphic by construction
        if EndsWith( case.name, ".IsomorphismGroups" )
           and not StartsWith( case.name, "pairs/" )
           and ForAny( AUTB_CASES, c -> c.name = ReplacedString( case.name,
                   ".IsomorphismGroups", ".AutomorphismGroup" ) ) then
            return [ "construction", "iso" ];
        fi;
        return AUTB_V_Iso( input );
    elif StartsWith( case.name, "batch/" )
         and EndsWith( case.name, ".AutomorphismGroup" ) then
        results := List( input, AUTB_V_Aut );
        if fail in results then
            return fail;
        fi;
        return [ JoinStringsWithSeparator( Set( List( results, r -> r[1] ) ),
                                           "+" ),
                 AUTB_SizesSummary( List( results, r -> r[2] ) ) ];
    elif StartsWith( case.name, "batch/" )
         and EndsWith( case.name, ".IsomorphismGroups" ) then
        return [ "construction", [ [ "iso", Length( input ) ] ] ];
    fi;
    return fail;
end;

AUTB_V_Run := function( name )
    local case, r;

    case := AUTB_Case( name );
    if case = fail then
        Error( "there is no case named ", name );
    fi;
    r := AUTB_V_Case( case );
    if r <> fail then
        Print( "@VERIFY\t", name, "\t", r[1], "\t", r[2], "\n" );
    fi;
end;

# fuzz.g reads this file for its functions only
if IsBound( AUTB_VERIFY ) then
    AUTB_V_Run( AUTB_VERIFY );
    QuitGap( 0 );
fi;
