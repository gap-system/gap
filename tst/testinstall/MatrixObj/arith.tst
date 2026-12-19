#@local F, matobj, mat, filt, dummy, dims
gap> START_TEST( "arith.tst" );

# Multiplying non-list 'IsMatrixObj' with 'IsMatrix' and v. v. are not defined.
gap> F:= GF(2);;
gap> matobj:= Matrix( IsPlistMatrixRep, F, [ [ 1, 1 ], [ 0, 1 ] ] * One( F ) );;
gap> IsMatrixObj( matobj );  IsMatrix( matobj );
true
false
gap> mat:= IdentityMat( 2, F );;
gap> IsMatrixObj( mat );  IsMatrix( mat );
false
true
gap> matobj * mat;
Error, <matobj> * <mat> is not defined
gap> mat * matobj;
Error, <mat> * <matobj> is not defined

# Powering matrices works.
gap> mat:= Matrix( Integers, [ [ 1, 1 ], [ 0, 1 ] ] );;
gap> Unpack( mat^2 ) = Unpack( mat )^2;
true
gap> mat:= Matrix( Rationals, [ [ 1, 1 ], [ 0, 1 ] ] );;
gap> Unpack( mat^2 ) = Unpack( mat )^2;
true

# Arithmetic with matrices without rows keeps the number of columns.
gap> F:= GF(7);;
gap> dims:= M -> [ NrRows( M ), NrCols( M ) ];;
gap> for filt in [ IsPlistMatrixRep, IsGenericMatrixRep, IsZmodnZMatrixRep ] do
>      mat:= ZeroMatrix( filt, F, 0, 2 );
>      Print( List( [ mat * Z(7), Z(7) * mat, mat / Z(7) ], dims ), "\n" );
>    od;
[ [ 0, 2 ], [ 0, 2 ], [ 0, 2 ] ]
[ [ 0, 2 ], [ 0, 2 ], [ 0, 2 ] ]
[ [ 0, 2 ], [ 0, 2 ], [ 0, 2 ] ]

# A matrix object as left factor does not count as a scalar.
gap> ZeroMatrix( IsPlistMatrixRep, F, 3, 0 )
>    * ZeroMatrix( IsGenericMatrixRep, F, 0, 2 );
Error, <s> * <M> is not defined for two matrix objects

# The same for the default methods, via a format that has only the basic ones.
gap> dummy:= NewRepresentation( "IsDummyArithMatrixRep",
>      IsComponentObjectRep and IsMatrixObj );;
gap> InstallTagBasedMethod( NewMatrix, dummy,
>      { filt, R, ncols, list } -> Objectify(
>        NewType( CollectionsFamily( FamilyObj( R ) ), dummy and IsMutable ),
>        rec( R:= R, ncols:= ncols, rows:= List( list, ShallowCopy ) ) ) );
gap> InstallMethod( ConstructingFilter, [ dummy ], M -> dummy );
gap> InstallMethod( BaseDomain, [ dummy ], M -> M!.R );
gap> InstallMethod( NumberRows, [ dummy ], M -> Length( M!.rows ) );
gap> InstallMethod( NumberColumns, [ dummy ], M -> M!.ncols );
gap> InstallMethod( \[\], [ dummy, IsPosInt, IsPosInt ],
>      { M, i, j } -> M!.rows[i,j] );
gap> mat:= ZeroMatrix( dummy, F, 0, 2 );;
gap> dims( mat + mat );  dims( mat - mat );  dims( - mat );
[ 0, 2 ]
[ 0, 2 ]
[ 0, 2 ]
gap> dims( mat * Z(7) );  dims( Z(7) * mat );  dims( mat / Z(7) );
[ 0, 2 ]
[ 0, 2 ]
[ 0, 2 ]
gap> dims( MutableCopyMatrix( mat ) );
[ 0, 2 ]
gap> mat:= Matrix( dummy, F, [ [ 1, 2, 3 ], [ 4, 5, 6 ] ] * Z(7)^0 );;
gap> dims( ExtractSubMatrix( mat, [], [ 3, 1 ] ) );
[ 0, 2 ]
gap> Unpack( ExtractSubMatrix( mat, [ 2 ], [ 3, 1 ] ) ) = [ [ 6, 4 ] ] * Z(7)^0;
true

#
gap> STOP_TEST( "arith.tst" );
