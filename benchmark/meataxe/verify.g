#############################################################################
##
##  This file is part of GAP, a system for computational discrete algebra.
##
##  Copyright of GAP belongs to its developers, whose names are too numerous
##  to list here. Please refer to the COPYRIGHT file for details.
##
##  SPDX-License-Identifier: GPL-2.0-or-later
##
##  Computes the results of cases of cases.g without the MeatAxe, so that
##  expected.json does not rest on the code it tests. verify.py calls this in
##  this directory as
##
##      gap -q -A --quitonbreak -c 'MTXB_VERIFY := "<prefix>";;' verify.g
##
##  and, for each case whose name starts with <prefix> and whose result it
##  can compute, reads the line "@VERIFY <name> <result>" printed here, with
##  tabs between the fields. The methods depend on the info record of the
##  case (see cases.g):
##
##  - With a group and a character table (info.table, or the table of the
##    group if that is fail), composition factors come from the Brauer
##    character of the module, of the permutation module, or of the regular
##    module. Over GF(q), the simple modules correspond to the orbits of
##    x -> x^q on the irreducible Brauer characters. For regular modules the
##    projective indecomposable modules give all the other results.
##  - Modules built for their structure (Jordan blocks, transpositions,
##    glued modules, sums of copies of an absolutely irreducible module)
##    have results given by formulas.
##  - Homomorphisms of small modules are found by solving linear equations,
##    submodules of small modules by sums of cyclic submodules.
##

SetUserPreference( "ReproducibleBehaviour", true );
SizeScreen( [ 4096 ] );

if LoadPackage( "ctbllib", false ) <> true then
    Error( "verify.g needs the package ctbllib" );
fi;

Read( "cases.g" );

MTXB_V_Op := name -> SplitString( name, "." )[
                         Length( SplitString( name, "." ) ) ];

#############################################################################
##
##  Character tables
##

# the table whose irreducibles are the absolutely irreducible modules in
# the characteristic of GF(q), for the ordinary table <t>
MTXB_V_ModTable := function( t, q )
    local p;

    p := Characteristic( GF( q ) );
    if Size( t ) mod p = 0 then
        return BrauerTable( t, p );
    fi;
    return t;
end;

# the ordinary table of the group, from the library if info.table is not
# fail
MTXB_V_OrdinaryTable := function( G, info )
    if info.table <> fail then
        return CharacterTable( info.table );
    fi;
    return CharacterTable( G );
end;

# the positions in the ordinary table of the classes of <m>
MTXB_V_Fusion := function( m )
    if IsBrauerTable( m ) then
        return GetFusionMap( m, OrdinaryCharacterTable( m ) );
    fi;
    return [ 1 .. NrConjugacyClasses( m ) ];
end;

# the orbits of x -> x^q on the positions of Irr( <m> )
MTXB_V_Orbits := function( m, q )
    local irr, seen, orbits, i, orb, j;

    irr := Irr( m );
    seen := [ ];
    orbits := [ ];
    for i in [ 1 .. Length( irr ) ] do
        if not i in seen then
            orb := [ i ];
            j := Position( irr, GaloisCyc( irr[i], q ) );
            while j <> i do
                Add( orb, j );
                j := Position( irr, GaloisCyc( irr[j], q ) );
            od;
            Append( seen, orb );
            Add( orbits, orb );
        fi;
    od;
    return orbits;
end;

# the dimensions of the projective indecomposable modules belonging to the
# irreducible characters of <m>
MTXB_V_PIMDegrees := function( m )
    if not IsBrauerTable( m ) then
        return List( Irr( m ), x -> x[1] );
    fi;
    return List( TransposedMat( DecompositionMatrix( m ) ),
                 col -> col * List( Irr( OrdinaryCharacterTable( m ) ),
                                    x -> x[1] ) );
end;

# the composition factors over GF(q), as in MTXB_OPS.CompositionFactors, of
# a module with Brauer character <chi> (on the classes of <m>), or fail if
# <chi> is not a Brauer character
MTXB_V_Factors := function( m, chi, q )
    local dec, irr;

    dec := Decomposition( Irr( m ), [ chi ], "nonnegative" )[1];
    if dec = fail then
        return fail;
    fi;
    irr := Irr( m );
    return SortedList( List( Filtered( MTXB_V_Orbits( m, q ),
                                       o -> dec[ o[1] ] > 0 ),
                             o -> [ Length( o ) * irr[ o[1] ][1],
                                    dec[ o[1] ] ] ) );
end;

# the permutation character of the permutation group <G> on the classes of
# the ordinary table <t> of a group isomorphic to it. Where GAP cannot
# identify the classes, they are matched by element order, length and,
# recursively, the classes of their prime powers. As the character is
# rational, this suffices as long as the classes of <G> with the same
# invariants fix the same number of points; otherwise fail is returned.
MTXB_V_PermCharacter := function( G, t )
    local n, ccl, primes, gkey, tkey, pairs, i, key, v, pos, ord, len, pow,
          keys, s;

    n := LargestMovedPoint( G );

    # an identification up to automorphisms of t suffices, as these map the
    # permutation character to one with the same composition factors
    s := CharacterTableWithStoredGroup( G, t );
    if s <> fail then
        return List( ConjugacyClasses( s ),
                     c -> n - NrMovedPoints( Representative( c ) ) );
    fi;

    ccl := ConjugacyClasses( G );
    primes := Set( Factors( Size( G ) ) );

    # invariants of the classes of G
    keys := [ ];
    gkey := function( i )
        local r;

        if not IsBound( keys[i] ) then
            r := Representative( ccl[i] );
            keys[i] := [ Order( r ), Size( ccl[i] ), List(
                Filtered( primes, p -> Order( r ) mod p = 0 and Order( r ) > 1 ),
                p -> gkey( PositionProperty( ccl, c -> r ^ p in c ) ) ) ];
        fi;
        return keys[i];
    end;
    pairs := [ ];
    for i in [ 1 .. Length( ccl ) ] do
        key := gkey( i );
        v := n - NrMovedPoints( Representative( ccl[i] ) );
        pos := PositionProperty( pairs, x -> x[1] = key );
        if pos = fail then
            Add( pairs, [ key, v ] );
        elif pairs[ pos ][2] <> v then
            return fail;
        fi;
    od;

    # the same invariants of the classes of t
    ord := OrdersClassRepresentatives( t );
    len := SizesConjugacyClasses( t );
    pow := List( primes, p -> PowerMap( t, p ) );
    keys := [ ];
    tkey := function( i )
        if not IsBound( keys[i] ) then
            keys[i] := [ ord[i], len[i], List(
                Filtered( [ 1 .. Length( primes ) ],
                          j -> ord[i] mod primes[j] = 0 and ord[i] > 1 ),
                j -> tkey( pow[j][i] ) ) ];
        fi;
        return keys[i];
    end;
    return List( [ 1 .. NrConjugacyClasses( t ) ],
                 i -> First( pairs, x -> x[1] = tkey( i ) )[2] );
end;

# the composition factors of the module <M>, whose generators are the images
# of the generators of <G>, or fail. The classes of a permutation image of
# <G> are identified with the columns of the library table only up to
# automorphisms of the ordinary table, which need not preserve the Brauer
# characters; so all of them are tried, and the answer must be unique.
MTXB_V_ModuleFactors := function( G, M, info )
    local q, iso, P, t, m, f, hom, chi, c, r, found, sigma;

    q := Size( M.field );
    if IsPermGroup( G ) then
        iso := IdentityMapping( G );
    else
        iso := IsomorphismPermGroup( G );
    fi;
    P := Image( iso );
    if info.table <> fail then
        t := CharacterTableWithStoredGroup( P, CharacterTable( info.table ) );
        if t = fail then
            return fail;
        fi;
    else
        t := CharacterTable( P );
    fi;
    m := MTXB_V_ModTable( t, q );
    f := MTXB_V_Fusion( m );
    hom := GroupHomomorphismByImagesNC( G, Group( M.generators ),
                                        GeneratorsOfGroup( G ), M.generators );
    chi := [ ];
    for c in f do
        r := PreImagesRepresentative( iso,
                 Representative( ConjugacyClasses( t )[c] ) );
        chi[c] := BrauerCharacterValue( ImagesRepresentative( hom, r ) );
    od;
    found := [ ];
    for sigma in AutomorphismsOfTable( t ) do
        AddSet( found, MTXB_V_Factors( m, List( f, c -> chi[ c ^ sigma ] ), q ) );
    od;
    found := Filtered( found, x -> x <> fail );
    if Length( found ) = 1 then
        return found[1];
    fi;
    return fail;
end;

# Collected( List( summands, dimension ) ) from a list of [ dim, number ]
MTXB_V_CollectSummands := L -> Collected( Concatenation(
                                   List( L, x -> ListWithIdenticalEntries( x[2], x[1] ) ) ) );

#############################################################################
##
##  Linear algebra
##

# a basis of Hom( M, N ) by solving M.generators[i] X = X N.generators[i]
MTXB_V_Hom := function( M, N )
    local n, m, F, sol, i, L;

    n := M.dimension;
    m := N.dimension;
    F := M.field;
    sol := IdentityMat( n * m, F );
    for i in [ 1 .. Length( M.generators ) ] do
        L := KroneckerProduct( TransposedMat( M.generators[i] ),
                               IdentityMat( m, F ) )
             - KroneckerProduct( IdentityMat( n, F ), N.generators[i] );
        L := NullspaceMat( sol * L );
        if L = [ ] then
            return [ ];
        fi;
        sol := L * sol;
    od;
    return List( sol, v -> List( [ 1 .. n ], r -> v{ [ ( r - 1 ) * m + 1 .. r * m ] } ) );
end;

MTXB_V_MAXHOM := 4096;

MTXB_V_SmallHom := { M, N } -> M.dimension * N.dimension <= MTXB_V_MAXHOM;

# all submodules of <M>, given by their triangulized bases, or fail if there
# are more than <max>: every submodule is a sum of cyclic ones, so they are
# the closure of the zero module under adding a cyclic submodule
MTXB_V_Submodules := function( M, max... )
    local F, gens, canon, spin, cyclic, subs, todo, A, C, S;

    max := Concatenation( max, [ infinity ] )[1];
    F := M.field;
    gens := M.generators;
    canon := function( B )
        B := TriangulizedMat( B );
        return Filtered( B, v -> not IsZero( v ) );
    end;
    spin := function( v )
        local B, i, g, w;

        B := [ v ];
        i := 1;
        while i <= Length( B ) do
            for g in gens do
                w := B[i] * g;
                if RankMat( Concatenation( B, [ w ] ) ) > Length( B ) then
                    Add( B, w );
                fi;
            od;
            i := i + 1;
        od;
        return canon( B );
    end;
    cyclic := Set( List( Filtered( Elements( F ^ M.dimension ),
                                   v -> not IsZero( v ) ), spin ) );
    subs := [ [ ] ];
    todo := [ [ ] ];
    while todo <> [ ] do
        A := Remove( todo );
        for C in cyclic do
            S := canon( Concatenation( A, C ) );
            if not S in subs then
                AddSet( subs, S );
                Add( todo, S );
                if Length( subs ) > max then
                    return fail;
                fi;
            fi;
        od;
    od;
    return subs;
end;

MTXB_V_IsSubspace := { A, B } -> RankMat( Concatenation( A, B ) ) = Length( B );

# whether <M> is irreducible: every nonzero vector generates <M>; it suffices
# to spin one vector of each one-dimensional subspace
MTXB_V_IsIrreducible := function( M )
    local n, v, B, i, g, w;

    n := M.dimension;
    for v in Elements( M.field ^ n ) do
        if IsZero( v ) or not IsOne( v[ PositionNonZero( v ) ] ) then
            continue;
        fi;
        B := [ v ];
        i := 1;
        while i <= Length( B ) and Length( B ) < n do
            for g in M.generators do
                w := B[i] * g;
                if RankMat( Concatenation( B, [ w ] ) ) > Length( B ) then
                    Add( B, w );
                fi;
            od;
            i := i + 1;
        od;
        if Length( B ) < n then
            return false;
        fi;
    od;
    return true;
end;

#############################################################################
##
##  The results
##
##  MTXB_V_Results( <case>, <input> ) returns a record with a component for
##  each operation whose result it computes.
##

MTXB_V_FromTable := function( case, M )
    local f;

    f := MTXB_V_ModuleFactors( case.info.group( ), M, case.info );
    if f = fail then
        return rec( );
    fi;
    return rec( CompositionFactors := f,
                IsIrreducible := f = [ [ M.dimension, 1 ] ] );
end;

MTXB_V_Results := function( case, input )
    local info, r, kind, G, t, m, q, n, p, d, k, irr, orbits, pims, chi, f,
          subs, chains, x;

    info := case.info;
    if IsBound( info.expected ) then
        return info.expected;
    fi;
    r := rec( );
    kind := fail;
    if IsBound( info.kind ) then
        kind := info.kind;
    fi;

    if kind = "perm" then
        G := info.group( );
        t := MTXB_V_OrdinaryTable( G, info );
        m := MTXB_V_ModTable( t, info.q );
        n := LargestMovedPoint( G );
        r.Endomorphisms := Length( Orbits( Stabilizer( G, 1 ), [ 1 .. n ] ) );
        chi := MTXB_V_PermCharacter( G, t );
        if chi = fail then
            return r;
        fi;
        f := MTXB_V_Factors( m, chi{ MTXB_V_Fusion( m ) }, info.q );
        r.CompositionFactors := f;
        if Size( G ) mod info.q <> 0 then
            r.Indecomposition := MTXB_V_CollectSummands( f );
            r.Socle := n;
            r.Radical := 0;
        fi;
    elif kind = "regular" or kind = "irreducibles" then
        G := info.group( );
        q := info.q;
        m := MTXB_V_ModTable( MTXB_V_OrdinaryTable( G, info ), q );
        irr := List( Irr( m ), x -> x[1] );
        pims := MTXB_V_PIMDegrees( m );
        orbits := MTXB_V_Orbits( m, q );
        if kind = "irreducibles" then
            r.( MTXB_V_Op( case.name ) ) := SortedList( List( orbits,
                                               o -> Length( o ) * irr[ o[1] ] ) );
            return r;
        fi;
        r.CompositionFactors := SortedList( List( orbits,
            o -> [ Length( o ) * irr[ o[1] ], pims[ o[1] ] ] ) );
        r.Endomorphisms := Size( G );
        r.Indecomposition := MTXB_V_CollectSummands( List( orbits,
            o -> [ Length( o ) * pims[ o[1] ], irr[ o[1] ] ] ) );
        r.HomogeneousComponents := SortedList( List( orbits,
            o -> [ Length( o ) * pims[ o[1] ], irr[ o[1] ] ] ) );
        r.Automorphisms := Product( orbits,
                               o -> Size( GL( irr[ o[1] ], q ^ Length( o ) ) ) )
            * q ^ ( Size( G ) - Sum( orbits, o -> Length( o ) * irr[ o[1] ]^2 ) );
    elif kind = "absirr" then
        q := Size( input.field );
        r.IsIrreducible := true;
        r.AbsolutelyIrreducible := [ true,
                                     DegreeOverPrimeField( input.field ) ];
        r.Endomorphisms := 1;
        r.Automorphisms := q - 1;
    elif kind = "blownup" then
        r.IsIrreducible := true;
        r.AbsolutelyIrreducible := [ false, info.degree
                                     * DegreeOverPrimeField( input.field ) ];
        r.Endomorphisms := info.degree;
        r.Indecomposition := [ [ input.dimension, 1 ] ];
    elif kind = "jordan" then
        n := info.n;
        q := info.q;
        r.Indecomposition := [ [ n, 1 ] ];
        r.IsIndecomposable := true;
        r.Endomorphisms := n;
        r.Socle := 1;
        r.Radical := n - 1;
        r.CompositionSeries := n;
        r.Submodules := List( [ 0 .. n ], i -> [ i, 1 ] );
        r.Automorphisms := ( q - 1 ) * q ^ ( n - 1 );
    elif kind = "transposition" then
        n := info.n;
        if info.q mod 2 = 0 then
            r.Indecomposition := [ [ 1, n - 2 ], [ 2, 1 ] ];
            r.HomogeneousComponents := [ [ 1, n - 2 ], [ 2, 1 ] ];
            r.Endomorphisms := ( n - 2 ) ^ 2 + 2 * ( n - 2 ) + 2;
            r.Socle := n - 1;
            r.Radical := 1;
        else
            r.Indecomposition := [ [ 1, n ] ];
            r.HomogeneousComponents := [ [ 1, 1 ], [ 1, n - 1 ] ];
            r.Endomorphisms := ( n - 1 ) ^ 2 + 1;
            r.Socle := n;
            r.Radical := 0;
        fi;
        r.CompositionSeries := n;
    elif kind = "glued" then
        q := info.q;
        d := info.d;
        r.IsIndecomposable := true;
        r.Indecomposition := [ [ 2 * d, 1 ] ];
        r.Endomorphisms := 2 * d;
        r.Automorphisms := ( q ^ d - 1 ) * q ^ d;
    elif kind = "power" then
        k := info.copies;
        if IsBound( input.N ) then
            r.Homomorphisms := k;
            return r;
        fi;
        q := Size( input.field );
        d := input.dimension / k;
        r.Indecomposition := [ [ d, k ] ];
        r.HomogeneousComponents := [ [ d, k ] ];
        r.Endomorphisms := k ^ 2;
        r.Automorphisms := Size( GL( k, q ) );
        r.Socle := k * d;
    elif kind = "maximals" then
        # a list of small modules
        x := List( input, M -> Length( MTXB_V_Hom( M, M ) ) );
        r.Endomorphisms := x;
        r.AbsolutelyIrreducible := List( [ 1 .. Length( input ) ], function( i )
            if not MTXB_V_IsIrreducible( input[i] ) then
                return "reducible";
            fi;
            return [ x[i] = 1,
                     x[i] * DegreeOverPrimeField( input[i].field ) ];
        end );
    elif kind = "lattice" then
        subs := MTXB_V_Submodules( input );
        r.Submodules := MTXB_SubmoduleDimensions( subs );
        r.MinimalSubmodules := MTXB_SubmoduleDimensions( Filtered( subs,
            A -> A <> [ ] and ForAll( subs, B -> B = [ ] or B = A
                                      or not MTXB_V_IsSubspace( B, A ) ) ) );
        r.MaximalSubmodules := MTXB_SubmoduleDimensions( Filtered( subs,
            A -> Length( A ) < input.dimension
                 and ForAll( subs, B -> Length( B ) = input.dimension
                                        or B = A
                                        or not MTXB_V_IsSubspace( A, B ) ) ) );
        # the length of a longest chain of submodules
        subs := SortedList( subs, function( A, B )
                                      return Length( A ) < Length( B ); end );
        chains := List( subs, A -> 0 );
        for x in [ 2 .. Length( subs ) ] do
            chains[x] := 1 + Maximum( List( Filtered( [ 1 .. x - 1 ],
                y -> Length( subs[y] ) < Length( subs[x] )
                     and MTXB_V_IsSubspace( subs[y], subs[x] ) ),
                y -> chains[y] ) );
        od;
        r.CompositionSeries := chains[ Length( subs ) ];
    elif kind = "brute" then
        if IsBound( input.M ) then
            if MTXB_V_SmallHom( input.M, input.N ) then
                x := MTXB_V_Hom( input.M, input.N );
                r.BasisModuleHomomorphisms := Length( x );
                if x = [ ] then
                    r.Isomorphism := false;
                elif ForAny( [ 1 .. 10 ], i -> RankMat( Sum( x,
                         h -> Random( input.M.field ) * h ) )
                         = input.M.dimension ) then
                    r.Isomorphism := true;
                fi;
            fi;
        elif MTXB_V_SmallHom( input, input ) then
            x := MTXB_V_Hom( input, input );
            r.Endomorphisms := Length( x );
            if Length( x ) = 1 then
                r.Automorphisms := Size( input.field ) - 1;
            fi;
        fi;
    elif IsBound( info.table ) and info.table <> fail then
        r := MTXB_V_FromTable( case, input );
    fi;

    # endomorphisms of small modules, whatever their kind
    if not IsBound( r.Endomorphisms ) and IsRecord( input )
       and IsBound( input.isMTXModule ) and MTXB_V_SmallHom( input, input ) then
        r.Endomorphisms := Length( MTXB_V_Hom( input, input ) );
    fi;
    return r;
end;

#############################################################################
##
##  Verify the cases whose name starts with MTXB_VERIFY, sharing the setup
##  between the cases of one module
##

MTXB_V_Run := function( prefix )
    local cases, done, case, base, input, r, op, other;

    cases := Filtered( MTXB_CASES,
                 c -> Length( c.name ) >= Length( prefix )
                      and c.name{ [ 1 .. Length( prefix ) ] } = prefix );
    done := [ ];
    for case in cases do
        if case.name in done then
            continue;
        fi;
        # the cases of the same module, or just this one if the name has
        # no operation
        op := MTXB_V_Op( case.name );
        base := case.name{ [ 1 .. Length( case.name ) - Length( op ) - 1 ] };
        MTXB_Reseed( 1 );
        input := case.setup( );
        r := MTXB_V_Results( case, input );
        for other in Filtered( cases, c -> c.name = case.name
                               or ( op <> case.name and c.name = Concatenation(
                                        base, ".", MTXB_V_Op( c.name ) ) ) ) do
            Add( done, other.name );
            op := MTXB_V_Op( other.name );
            if IsBound( r.( op ) ) then
                Print( "@VERIFY\t", other.name, "\t", r.( op ), "\n" );
            fi;
        od;
    od;
end;

# fuzz.g reads this file for the functions above
if IsBound( MTXB_VERIFY ) then
    MTXB_V_Run( MTXB_VERIFY );
    QuitGap( 0 );
fi;
