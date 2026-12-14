#@local F, G, M, N, P, v, x, q, rs, LtGc
gap> START_TEST( "matobjpackedext.tst" );

#
# GF(p^e) on e planes of the kind of GF(p): the kernel's coefficients of
# Z(q)^i are those in the canonical basis, for every i
#
gap> ForAll( [ 4, 8, 9, 25, 49, 256, 1024, 2187, 15625 ], function( q )
>      local F, p, r, c;
>      F := GF( q );
>      p := Characteristic( F );
>      r := PACKMAT_RESIDUES( Vector( IsPackedVectorRep, F,
>                                     List( [ 0 .. q - 2 ], i -> Z( q )^i ) ) );
>      c := List( [ 0 .. q - 2 ],
>                 i -> Coefficients( CanonicalBasis( F ), Z( q )^i ) );
>      return r = List( c, x -> Sum( [ 1 .. Length( x ) ],
>                                    k -> IntFFE( x[k] ) * p^( k - 1 ) ) );
>    end );
true

# for the largest fields, the coefficients of Z(q)^i from those of
# Z(q)^(i-1): times Z(q), whose top coefficient the Conway polynomial
# brings down
gap> ForAll( [ 63001, 65536 ], function( q )
>      local F, p, e, r, c, pol, d, t, i, k;
>      F := GF( q );
>      p := Characteristic( F );
>      e := DegreeOverPrimeField( F );
>      pol := CoefficientsOfUnivariatePolynomial( ConwayPolynomial( p, e ) );
>      r := PACKMAT_RESIDUES( Vector( IsPackedVectorRep, F,
>                                     List( [ 0 .. q - 2 ], i -> Z( q )^i ) ) );
>      d := Concatenation( [ 1 ], ListWithIdenticalEntries( e - 1, 0 ) );
>      for i in [ 1 .. q - 1 ] do
>        if r[i] <> Sum( [ 1 .. e ], k -> d[k] * p^( k - 1 ) ) then
>          return false;
>        fi;
>        t := d[e];
>        d := Concatenation( [ 0 ], d{ [ 1 .. e - 1 ] } );
>        for k in [ 1 .. e ] do
>          d[k] := ( d[k] - t * IntFFE( pol[k] * Z(p)^0 ) ) mod p;
>        od;
>      od;
>      return true;
>    end );
true

#
# Entries and scalars from subfields, as internal FFEs of their own fields,
# of larger fields, or not internal; integers act mod p
#
gap> F := GF(16);;
gap> v := Vector( IsPackedVectorRep, F, [ Z(4), Z(2), Z(16)^5, 0*Z(2) ] );;
gap> Unpack( v ) = [ Z(4), Z(2), Z(4), 0*Z(2) ];
true
gap> x := Z(2^20)^( ( 2^20 - 1 ) / 15 );;
gap> IsInternalRep( x );
false
gap> v[2] := x;; v[2] = x;
true
gap> v[3] := Z(256)^17;; v[3] = Z(16);
true
gap> Unpack( 3 * v ) = Unpack( v ) and Unpack( Z(4) * v ) = Z(4) * Unpack( v );
true
gap> Unpack( x * v ) = x * Unpack( v );
true
gap> v[1] := Z(8);
Error, <x> must lie in the base domain
gap> v[1] := Z(256);
Error, <x> must lie in the base domain
gap> v[1] := Z(3);
Error, <x> must lie in the base domain
gap> v[1] := 1;
Error, <x> must lie in the base domain
gap> M := Matrix( IsPackedMatrixRep, F, [ [ Z(4), Z(2) ], [ Z(16), 0*Z(2) ] ] );;
gap> AddMatrixRowsLeft( M, 1, 2, Z(4) );; MultMatrixColumnRight( M, 2, Z(2^20)^( ( 2^20 - 1 ) / 3 ) );;
gap> Unpack( M ) = [ [ Z(4) + Z(4) * Z(16), Z(2) * Z(4) ], [ Z(16), 0*Z(2) ] ];
true

#
# Objects over GF(4) and over GF(16) do not mix; conversion goes through
# the entries
#
gap> P := Matrix( IsPackedMatrixRep, GF(4), [ [ Z(4), Z(2) ] ] );;
gap> N := Matrix( P, ZeroMatrix( IsPackedMatrixRep, F, 0, 0 ) );;
gap> IsIdenticalObj( BaseDomain( N ), F ) and Unpack( N ) = Unpack( P );
true
gap> P = N;
false
gap> P + N;
Error, +: the arguments must have the same base domain

#
# A copy of GF(16) that is not the canonical one gets its own types
#
gap> G := GF( GF(4), 2 );;
gap> M := Matrix( IsPackedMatrixRep, G, [ [ Z(16), Z(4) ], [ 0*Z(2), Z(2) ] ] );
<2x2 packed matrix over AsField( GF(2^2), GF(2^4) )>
gap> N := Matrix( IsPackedMatrixRep, F, [ [ Z(16), Z(4) ], [ 0*Z(2), Z(2) ] ] );;
gap> Unpack( M ) = Unpack( N ) and M <> N;
true
gap> IsIdenticalObj( BaseDomain( M^-1 ), G ) and Unpack( M^-1 ) = Unpack( N^-1 );
true
gap> M * N;
Error, *: the arguments must have the same base domain

#
# DegreeFFE of the entries
#
gap> DegreeFFE( Matrix( IsPackedMatrixRep, F, [ [ Z(4), Z(2) ] ] ) );
2
gap> DegreeFFE( Vector( IsPackedVectorRep, F, [ Z(2), Z(16) ] ) );
4
gap> DegreeFFE( ZeroMatrix( IsPackedMatrixRep, F, 0, 3 ) );
1

#
# Storage: e planes. 20 x 20: GF2 planes of 7 words (3 rows a word), GF3
# planes of 7 units, PK planes of 2 words a row, M8 planes of 3
#
gap> List( [ 4, 256, 9, 25, 121 ], q ->
>      ( MemoryUsage( ZeroMatrix( IsPackedMatrixRep, GF(q), 20, 20 ) ) -
>        MemoryUsage( ZeroMatrix( IsPackedMatrixRep, GF(q), 0, 0 ) ) ) / 8 );
[ 14, 56, 28, 80, 120 ]

#
# Randomize covers the field
#
gap> rs := RandomSource( IsMersenneTwister, 1 );;
gap> M := ZeroMatrix( IsPackedMatrixRep, F, 30, 30 );;
gap> Randomize( rs, M );;
gap> Length( Set( Concatenation( Unpack( M ) ) ) );
16

#
# Contexts need a field of internal FFEs and its own Z(q)
#
gap> PACKMAT_FIELD_BAG( 16, Z(4) );
Error, PACKMAT_FIELD_BAG: <one> must lie in GF(<n>)
gap> ZeroMatrix( IsPackedMatrixRep, GF(2^17), 2, 2 );
Error, packed matrices need GF(p), Integers mod n with n < 2^64 or GF(q) with \
q <= 2^16 as base domain, not GF(2^17)

#
# < of objects of different shapes copies their common corner: junk fills
# the free area so that the copies do not fit, and the collection moves the
# operands, whose views the kernel must take after it
#
#@if GAPInfo.KernelInfo.GC = "GASMAN"
gap> LtGc := function( a, b )
>      local junk, A, B, gcs, res, l;
>      GASMAN( "collect" );
>      junk := EmptyString( GasmanStatistics().full.freekb * 1024 -
>                           ( SIZE_OBJ( a ) + SIZE_OBJ( b ) +
>                             QuoInt( SIZE_OBJ( b ), 2 ) ) );
>      A := ShallowCopy( a );
>      B := ShallowCopy( b );
>      junk := 0;
>      gcs := GasmanStatistics().nfull + GasmanStatistics().npartial;
>      res := A < B;
>      gcs := GasmanStatistics().nfull + GasmanStatistics().npartial - gcs;
>      l := [ ];
>      l[100000] := 1;
>      return [ gcs > 0, Number( l ), res = ( Unpack( a ) < Unpack( b ) ) ];
>    end;;
gap> M := RandomMatrix( IsPackedMatrixRep, F, 300, 300 );;
gap> N := ExtractSubMatrix( M, [ 1 .. 299 ], [ 1 .. 300 ] );;
gap> LtGc( M, N ); LtGc( N, M );
[ true, 1, true ]
[ true, 1, true ]
gap> v := Vector( IsPackedVectorRep, F, List( [ 1 .. 30000 ], i -> Z(16)^i ) );;
gap> LtGc( v, v{ [ 1 .. 29999 ] } ); LtGc( v{ [ 1 .. 29999 ] }, v );
[ true, 1, true ]
[ true, 1, true ]
#@fi

#
gap> STOP_TEST( "matobjpackedext.tst" );
