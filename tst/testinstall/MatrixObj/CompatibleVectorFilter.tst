#@local M, v, w
gap> START_TEST("CompatibleVectorFilter.tst");

# Core representations install their own filter.
gap> CompatibleVectorFilter( Matrix( IsPlistMatrixRep, Rationals, [ [ 1 ] ] ) );
<Representation "IsPlistVectorRep">
gap> CompatibleVectorFilter( Matrix( IsZmodnZMatrixRep, Integers mod 6, [ [ 1 ] ] ) );
<Representation "IsZmodnZVectorRep">
gap> CompatibleVectorFilter( ImmutableMatrix( GF(2), [ [ Z(2) ] ] ) );
<Representation "IsGF2VectorRep">
gap> CompatibleVectorFilter( ImmutableMatrix( GF(4), [ [ Z(4) ] ] ) );
<Representation "Is8BitVectorRep">
gap> CompatibleVectorFilter( [ [ 1 ] ] );
<Representation "IsPlistRep">

# A matrix object representation that installs no filter gets the default.
gap> DeclareRepresentation( "IsDummyCompatibleVectorFilterRep",
>      IsComponentObjectRep and IsAttributeStoringRep and IsMatrixObj );
gap> InstallMethod( BaseDomain, [ IsDummyCompatibleVectorFilterRep ],
>      M -> Rationals );
gap> InstallMethod( NumberRows, [ IsDummyCompatibleVectorFilterRep ],
>      M -> Length( M!.entries ) );
gap> InstallMethod( NumberColumns, [ IsDummyCompatibleVectorFilterRep ],
>      M -> Length( M!.entries[1] ) );
gap> InstallMethod( Unpack, [ IsDummyCompatibleVectorFilterRep ],
>      M -> List( M!.entries, ShallowCopy ) );
gap> M := Objectify( NewType( CollectionsFamily( CyclotomicsFamily ),
>                             IsDummyCompatibleVectorFilterRep ),
>                    rec( entries := [ [ 1, 2, 3 ], [ 4, 5, 6 ] ] ) );;
gap> CompatibleVectorFilter( M );
<Representation "IsPlistVectorRep">
gap> v := ZeroVector( 2, M );;
gap> IsPlistVectorRep( v ) and BaseDomain( v ) = Rationals;
true
gap> Unpack( v );
[ 0, 0 ]
gap> Unpack( StandardBasisVector( 2, M, 2 ) );
[ 0, 1 ]
gap> Unpack( CompatibleVector( M ) );
[ 0, 0 ]
gap> v := Vector( CompatibleVectorFilter( M ), BaseDomain( M ), [ 1, -1 ] );;
gap> w := v * M;;
gap> IsPlistVectorRep( w );
true
gap> Unpack( w );
[ -3, -3, -3 ]

#
gap> STOP_TEST("CompatibleVectorFilter.tst");
