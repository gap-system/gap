#@local IsA, IsB, IsC, IsImpliesB, IsProp, fam, o, type, map
gap> START_TEST("forbidfilter.tst");

#
gap> IsA:= NewCategory( "IsA", IsObject );;
gap> IsB:= NewCategory( "IsB", IsObject );;
gap> IsC:= NewCategory( "IsC", IsObject );;
gap> IsImpliesB:= NewCategory( "IsImpliesB", IsB );;
gap> IsProp:= NewProperty( "IsProp", IsA );;
gap> InstallTrueMethod( IsB, IsProp );
gap> ForbidFilter( IsA and IsB, "A and B exclude each other" );
gap> fam:= NewFamily( "ForbidFilterFamily" );;

# creating a type; a refused type must not end up in the type cache
gap> NewType( fam, IsA and IsB );
Error, no object may lie in (IsA and IsB): A and B exclude each other
gap> NewType( fam, IsA and IsB );
Error, no object may lie in (IsA and IsB): A and B exclude each other
gap> NewType( fam, IsA and IsImpliesB );
Error, no object may lie in (IsA and IsB): A and B exclude each other
gap> NewType( NewFamily( "ForbidFilterFamily2", IsA ), IsB );
Error, no object may lie in (IsA and IsB): A and B exclude each other

# changing the type of an object, which stays as it was
gap> o:= Objectify( NewType( fam, IsA and IsAttributeStoringRep ), rec() );;
gap> type:= TypeObj( o );;
gap> SetFilterObj( o, IsB );
Error, no object may lie in (IsA and IsB): A and B exclude each other
gap> SetFilterObj( o, IsImpliesB );
Error, no object may lie in (IsA and IsB): A and B exclude each other
gap> Setter( IsProp )( o, true );
Error, no object may lie in (IsA and IsB): A and B exclude each other
gap> IsIdenticalObj( TypeObj( o ), type );
true
gap> IsA( o ) and not IsB( o ) and not Tester( IsProp )( o );
true
gap> Setter( IsProp )( o, false );
gap> Tester( IsProp )( o );
true

# objects without immediate methods
gap> o:= Objectify( NewType( fam, IsA and IsAttributeStoringRep
>                                 and IsNoImmediateMethodsObject ), rec() );;
gap> type:= TypeObj( o );;
gap> SetFilterObj( o, IsB );
Error, no object may lie in (IsA and IsB): A and B exclude each other
gap> IsIdenticalObj( TypeObj( o ), type );
true

# types that were created before the call remain usable
gap> type:= NewType( fam, IsA and IsC and IsPositionalObjectRep );;
gap> ForbidFilter( IsA and IsC, "too late" );
gap> o:= Objectify( type, [] );;
gap> IsA( o ) and IsC( o );
true
gap> NewType( fam, IsA and IsC );
Error, no object may lie in (IsA and IsC): too late

# using the underlying filter directly
gap> NewType( fam, IsImpossible );
Error, no object may lie in IsImpossible

# invalid arguments
gap> ForbidFilter( "IsA", "reason" );
Error, <filt> must be a filter
gap> ForbidFilter( IsA, IsB );
Error, <reason> must be a string

# ordinary matrices and Lie matrices
gap> o:= Objectify( NewType( FamilyObj( [ [ 1 ] ] ),
>            IsOrdinaryMatrix and IsPositionalObjectRep ), [ [ [ 1 ] ] ] );;
gap> SetFilterObj( o, IsLieMatrix );
Error, no object may lie in (IsOrdinaryMatrix and IsLieMatrix): a matrix has e\
ither the ordinary or the Lie product
gap> IsOrdinaryMatrix( o ) and not IsLieMatrix( o );
true

# TODO: enable together with the 'ForbidFilter' calls in lib/mapping.gd and
# lib/type.g
#@if false

# general mappings
gap> map:= IdentityMapping( SymmetricGroup( 3 ) );;
gap> IsSPGeneralMapping( map );
true
gap> SetFilterObj( map, IsNonSPGeneralMapping );
Error, no object may lie in (IsSPGeneralMapping and IsNonSPGeneralMapping): a \
general mapping is either structure preserving or not
gap> IsNonSPGeneralMapping( map );
false

# base representations
gap> NewType( fam, IsAttributeStoringRep and IsPositionalObjectRep );
Error, no object may lie in (IsPositionalObjectRep and IsComponentObjectRep): \
an object is stored either as a list or as a record (IsAttributeStoringRep imp\
lies IsComponentObjectRep)
gap> o:= Objectify( NewType( fam, IsPositionalObjectRep ), [] );;
gap> SetFilterObj( o, IsAttributeStoringRep );
Error, no object may lie in (IsPositionalObjectRep and IsComponentObjectRep): \
an object is stored either as a list or as a record (IsAttributeStoringRep imp\
lies IsComponentObjectRep)
gap> IsAttributeStoringRep( o );
false
#@fi

#
gap> STOP_TEST("forbidfilter.tst");
