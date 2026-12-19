#@local forms, properties, Difference1, Failures, filts, linear, symplectic
#@local unitary, orthogonal, semilinear, f, filt, R, G, D, H, result, x, args
gap> START_TEST( "ClassicalGroups.tst" );

#
# The functions for classical groups admit a representation of matrices
# as their first argument and as the value of the option 'ConstructingFilter'.
#
gap> forms:= [ InvariantBilinearForm, InvariantQuadraticForm,
>              InvariantSesquilinearForm, InvariantBilinearFormUpToScalars,
>              InvariantQuadraticFormUpToScalars,
>              InvariantSesquilinearFormUpToScalars ];;
gap> properties:= [ IsNaturalGL, IsNaturalSL, IsSubgroupSL,
>              IsFullSubgroupGLorSLRespectingBilinearForm,
>              IsFullSubgroupGLorSLRespectingQuadraticForm,
>              IsFullSubgroupGLorSLRespectingSesquilinearForm,
>              IsFullSubgroupGLRespectingBilinearFormUpToScalars,
>              IsFullSubgroupGLRespectingQuadraticFormUpToScalars,
>              IsFullSubgroupGLRespectingSesquilinearFormUpToScalars ];;

# Return 'fail' if G consists of matrices over R in the representation filt,
# and if its generators, identity, forms, and other stored data are the same
# as for the default group D; otherwise return a string describing the problem.
gap> Difference1:= function( G, D, filt, R )
>      local inRep, attr, form;
>      inRep:= M -> filt( M ) and BaseDomain( M ) = R and not IsMutable( M );
>      if not ForAll( GeneratorsOfGroup( G ), inRep ) then
>        return "representation of the generators";
>      elif not inRep( One( G ) ) then
>        return "representation of the identity";
>      elif List( GeneratorsOfGroup( G ), Unpack )
>           <> List( GeneratorsOfGroup( D ), Unpack ) then
>        return "entries of the generators";
>      elif Name( G ) <> Name( D ) then
>        return "name";
>      elif Size( G ) <> Size( D ) then
>        return "size";
>      elif DimensionOfMatrixGroup( G ) <> DimensionOfMatrixGroup( D ) then
>        return "dimension";
>      elif IsField( R ) and
>           FieldOfMatrixGroup( G ) <> FieldOfMatrixGroup( D ) then
>        return "field";
>      fi;
>      for attr in forms do
>        if Tester( attr )( G ) <> Tester( attr )( D ) then
>          return Concatenation( "existence of ", NameFunction( attr ) );
>        elif Tester( attr )( D ) then
>          form:= attr( G );
>          if not inRep( form.matrix ) then
>            return Concatenation( "representation of ", NameFunction( attr ) );
>          elif Unpack( form.matrix ) <> Unpack( attr( D ).matrix ) then
>            return Concatenation( "entries of ", NameFunction( attr ) );
>          elif IsBound( form.baseDomain ) <> IsBound( attr( D ).baseDomain )
>               or ( IsBound( form.baseDomain ) and form.baseDomain <> R ) then
>            return Concatenation( "base domain of ", NameFunction( attr ) );
>          fi;
>        fi;
>      od;
>      for attr in properties do
>        if Tester( attr )( G ) <> Tester( attr )( D ) or
>           ( Tester( attr )( D ) and attr( G ) <> attr( D ) ) then
>          return NameFunction( attr );
>        fi;
>      od;
>      return fail;
>    end;;
gap> Failures:= function( f, args, R, filts )
>      local D, result, filt, diff;
>      D:= CallFuncList( f, args );
>      result:= [];
>      for filt in filts do
>        diff:= Difference1( CallFuncList( f, Concatenation( [ filt ], args ) ),
>                            D, filt, R );
>        if diff <> fail then
>          Add( result, [ f, args, filt, "argument", diff ] );
>        fi;
>        diff:= Difference1( CallFuncList( f, args : ConstructingFilter:= filt ),
>                            D, filt, R );
>        if diff <> fail then
>          Add( result, [ f, args, filt, "option", diff ] );
>        fi;
>      od;
>      return result;
>    end;;
gap> filts:= [ IsPlistMatrixRep, IsGenericMatrixRep ];;

# prime fields and other fields, with at most and with more than 256 elements
gap> linear:= Cartesian( [ 1 .. 4 ], [ 2, 3, 4, 5, 8, 9, 257, 343 ] );;
gap> for f in [ GL, SL ] do
>      Print( Concatenation( List( linear, x -> Concatenation(
>          Failures( f, x, GF( x[2] ), filts ),
>          Failures( f, [ x[1], GF( x[2] ) ], GF( x[2] ), filts ) ) ) ), "\n" );
>    od;
[  ]
[  ]
gap> symplectic:= Cartesian( [ 2, 4, 6 ], [ 2, 3, 4, 5, 8, 9, 257, 343 ] );;
gap> for f in [ Sp, CSp ] do
>      Print( Concatenation( List( symplectic, x -> Concatenation(
>          Failures( f, x, GF( x[2] ), filts ),
>          Failures( f, [ x[1], GF( x[2] ) ], GF( x[2] ), filts ) ) ) ), "\n" );
>    od;
[  ]
[  ]
gap> unitary:= Cartesian( [ 1 .. 6 ], [ 2, 3, 4, 5, 17, 27 ] );;
gap> for f in [ GU, SU, CU ] do
>      Print( Concatenation( List( unitary,
>          x -> Failures( f, x, GF( x[2]^2 ), filts ) ) ), "\n" );
>    od;
[  ]
[  ]
[  ]
gap> orthogonal:= Concatenation(
>      Cartesian( [ 0 ], [ 1, 3, 5, 7 ], [ 2, 3, 4, 5, 8, 9, 257, 343 ] ),
>      Cartesian( [ -1, 1 ], [ 2, 4, 6, 8, 10 ],
>                 [ 2, 3, 4, 5, 7, 8, 9, 257, 343 ] ) );;
gap> for f in [ GO, SO, Omega, CO ] do
>      Print( Concatenation( List( orthogonal, x -> Concatenation(
>          Failures( f, x, GF( x[3] ), filts ),
>          Failures( f, [ x[1], x[2], GF( x[3] ) ], GF( x[3] ), filts ) ) ) ),
>          "\n" );
>    od;
[  ]
[  ]
[  ]
[  ]
gap> for f in [ GO, SO, Omega, CO ] do
>      Print( Failures( f, [ 3, 9 ], GF( 9 ), filts ),
>             Failures( f, [ 3, GF( 9 ) ], GF( 9 ), filts ), "\n" );
>    od;
[  ][  ]
[  ][  ]
[  ][  ]
[  ][  ]
gap> semilinear:= Cartesian( [ 1 .. 3 ], [ 2, 4, 5, 8, 9, 257, 343 ] );;
gap> for f in [ GammaL, SigmaL ] do
>      Print( Concatenation( List( semilinear, x -> Failures( f, x,
>          GF( SmallestRootInt( x[2] ) ), filts ) ) ), "\n" );
>    od;
[  ]
[  ]

# residue class rings
gap> Add( filts, IsZmodnZMatrixRep );
gap> for R in [ Integers mod 4, Integers mod 9, Integers mod 12 ] do
>      for f in [ GL, SL ] do
>        Print( Failures( f, [ 1, R ], R, filts ),
>               Failures( f, [ 3, R ], R, filts ), "\n" );
>      od;
>    od;
[  ][  ]
[  ][  ]
[  ][  ]
[  ][  ]
[  ][  ]
[  ][  ]
gap> Failures( Sp, [ 2, Integers mod 4 ], Integers mod 4, filts );
[  ]
gap> R:= Integers mod 9;;
gap> Failures( Sp, [ 2, R ], R, filts );
[  ]
gap> Failures( GO, [ 3, R ], R, filts );
[  ]
gap> Failures( SO, [ 3, R ], R, filts );
[  ]

# representations that exist only for some base domains
gap> for f in [ GO, SO, Omega, CO ] do
>      Print( Failures( f, [ 1, 4, 2 ], GF( 2 ), [ IsGF2MatrixRep ] ),
>             Failures( f, [ 1, 4, 3 ], GF( 3 ),
>                       [ Is8BitMatrixRep, IsZmodnZMatrixRep ] ), "\n" );
>    od;
[  ][  ]
[  ][  ]
[  ][  ]
[  ][  ]
gap> GO( Is8BitMatrixRep, 3, 257 );
Error, Is8BitMatrixRep only supports base fields with 3 to 256 elements
gap> GO( 3, 257 : ConstructingFilter:= Is8BitMatrixRep );
Error, Is8BitMatrixRep only supports base fields with 3 to 256 elements

# The argument has precedence over the option.
gap> G:= GU( IsPlistMatrixRep, 3, 2 : ConstructingFilter:= IsGenericMatrixRep );;
gap> IsPlistMatrixRep( One( G ) );
true

# New representations are supported without further registration.
gap> filt:= NewRepresentation( "IsTestMatrixRep", IsPlistMatrixRep );;
gap> InstallTagBasedMethod( NewMatrix, filt, function( filt, R, ncols, list )
>      local M;
>      M:= NewMatrix( IsPlistMatrixRep, R, ncols, list );
>      SetFilterObj( M, filt );
>      return M;
>    end );
gap> for x in [ [ GL, 3, 5 ], [ SL, 3, 5 ], [ Sp, 4, 5 ], [ CSp, 4, 5 ],
>               [ GU, 3, 5 ], [ SU, 3, 5 ], [ CU, 3, 5 ], [ GO, 3, 5 ],
>               [ SO, 3, 5 ], [ Omega, 3, 5 ], [ CO, 3, 5 ],
>               [ GammaL, 2, 9 ], [ SigmaL, 2, 9 ] ] do
>      G:= x[1]( filt, x[2], x[3] );
>      if not ForAll( GeneratorsOfGroup( G ), filt ) then
>        Print( x, "\n" );
>      fi;
>    od;

# filters that imply 'IsMatrixObj' but do not describe a representation
gap> Sp( IsMatrixObj, 4, 5 );
Error, no default installed for tag based operation <oper>

# filters that do not imply 'IsMatrixObj'
gap> Sp( IsPlistRep, 4, 5 );
Error, no method found! For debugging hints type ?Recovery from NoMethodFound
Error, no 1st choice method found for `SymplecticGroupCons' on 3 arguments

# not supported over the integers
gap> for f in [ GL, SL ] do
>      for filt in filts do
>        f( filt, 2, Integers );
>      od;
>    od;
Error, matrix objects are not supported in GL(n,Integers) and SL(n,Integers)
gap> SL( 2, Integers : ConstructingFilter:= IsPlistMatrixRep );
Error, matrix objects are not supported in GL(n,Integers) and SL(n,Integers)

# The representation of matrices does not matter for permutation groups.
gap> for filt in filts do
>      PushOptions( rec( ConstructingFilter:= filt ) );
>      Print( List( [ GL( IsPermGroup, 2, 5 ), SL( IsPermGroup, 2, 5 ),
>          Sp( IsPermGroup, 4, 3 ), CSp( IsPermGroup, 4, 3 ),
>          GU( IsPermGroup, 3, 2 ), SU( IsPermGroup, 3, 2 ),
>          CU( IsPermGroup, 3, 2 ), GO( IsPermGroup, 3, 5 ),
>          SO( IsPermGroup, 3, 5 ), Omega( IsPermGroup, 3, 5 ),
>          CO( IsPermGroup, 3, 5 ), GammaL( IsPermGroup, 2, 9 ),
>          SigmaL( IsPermGroup, 2, 9 ) ], Size ), "\n" );
>      Print( List( [ PGL( 2, 5 ), PSL( 2, 5 ), PSp( 4, 3 ), PCSp( 4, 3 ),
>          PGU( 3, 2 ), PSU( 3, 2 ), PGO( 3, 5 ), PSO( 3, 5 ), POmega( 3, 5 ),
>          PCO( 3, 5 ), PGammaL( 2, 9 ), PSigmaL( 2, 9 ) ], Size ), "\n" );
>      PopOptions();
>    od;
[ 480, 120, 51840, 103680, 648, 216, 648, 240, 120, 60, 480, 11520, 1440 ]
[ 120, 60, 25920, 51840, 216, 72, 120, 120, 60, 120, 1440, 720 ]
[ 480, 120, 51840, 103680, 648, 216, 648, 240, 120, 60, 480, 11520, 1440 ]
[ 120, 60, 25920, 51840, 216, 72, 120, 120, 60, 120, 1440, 720 ]
[ 480, 120, 51840, 103680, 648, 216, 648, 240, 120, 60, 480, 11520, 1440 ]
[ 120, 60, 25920, 51840, 216, 72, 120, 120, 60, 120, 1440, 720 ]

# prescribed invariant forms
#@if IsPackageMarkedForLoading( "forms", "1.3.1" )
gap> result:= [];;
gap> for x in [ [ Sp, [ 4, 3 ], 3 ], [ CSp, [ 4, 3 ], 3 ],
>               [ GO, [ 1, 4, 3 ], 3 ], [ SO, [ 1, 4, 3 ], 3 ],
>               [ Omega, [ 1, 4, 3 ], 3 ], [ CO, [ 1, 4, 3 ], 3 ],
>               [ GO, [ 3, 3 ], 3 ], [ SO, [ 3, 3 ], 3 ],
>               [ Omega, [ 3, 3 ], 3 ], [ CO, [ 3, 3 ], 3 ],
>               [ GU, [ 3, 2 ], 4 ], [ SU, [ 3, 2 ], 4 ],
>               [ CU, [ 3, 2 ], 4 ] ] do
>      f:= x[1];
>      R:= GF( x[3] );
>      G:= CallFuncList( f, x[2] );
>      G:= G^Product( GeneratorsOfGroup( GL( DimensionOfMatrixGroup( G ), R ) ) );
>      for args in [ [ G ], Concatenation( x[2], [ G ] ) ] do
>        D:= CallFuncList( f, args );
>        for filt in [ IsPlistMatrixRep, IsGenericMatrixRep ] do
>          H:= CallFuncList( f, Concatenation( [ filt ], args ) );
>          if Difference1( H, D, filt, R ) <> fail then
>            Add( result, [ f, args, filt ] );
>          fi;
>        od;
>      od;
>    od;
gap> result;
[  ]

#@fi

#
gap> STOP_TEST( "ClassicalGroups.tst" );
