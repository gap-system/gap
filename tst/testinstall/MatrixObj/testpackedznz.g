# Differential tests of IsPackedMatrixRep and IsPackedVectorRep against
# IsZmodnZMatrixRep and IsZmodnZVectorRep over Integers mod n; see
# matobjpackedznz.tst. Needs testpacked.g and testpackedops.g. Each test
# returns true, or prints what failed and returns false.

# [ true, value ] if f( args ) returns a value, [ false, message ] if it
# raises an error, with the first line of the message
PackedZnZCall := function( f, args )
  local s, out, saved, r, lines;
  s := "";
  out := OutputTextString( s, false );
  MakeReadWriteGlobal( "ERROR_OUTPUT" );
  saved := ERROR_OUTPUT;
  ERROR_OUTPUT := out;
  MakeReadOnlyGlobal( "ERROR_OUTPUT" );
  r := CALL_WITH_CATCH( f, args );
  MakeReadWriteGlobal( "ERROR_OUTPUT" );
  ERROR_OUTPUT := saved;
  MakeReadOnlyGlobal( "ERROR_OUTPUT" );
  CloseStream( out );
  if r[1] = true then
    return r;
  fi;
  lines := Filtered( SplitString( s, "\n" ),
                     l -> StartsWith( l, "Error, " ) and
                          not StartsWith( l, "Error, no method found!" ) );
  Add( lines, "" );
  return [ false, lines[1] ];
end;

# Packed result p against Z/nZ result z: the same entries, shape, base
# domain and mutability, with the packed rep where Z/nZ has its own
PackedZnZSame := function( z, p )
  local c;
  if IsZmodnZMatrixRep( z ) then
    return IsPackedMatrixRep( p ) and NrRows( p ) = NrRows( z ) and
           NrCols( p ) = NrCols( z ) and Unpack( p ) = Unpack( z ) and
           IsMutable( p ) = IsMutable( z ) and
           IsIdenticalObj( BaseDomain( p ), BaseDomain( z ) ) and
           PackedOpsClean( p );
  elif IsZmodnZVectorRep( z ) then
    return IsPackedVectorRep( p ) and Unpack( p ) = Unpack( z ) and
           IsMutable( p ) = IsMutable( z ) and
           IsIdenticalObj( BaseDomain( p ), BaseDomain( z ) ) and
           PackedOpsClean( p );
  elif IsList( z ) and not IsString( z ) then
    return IsList( p ) and
           Length( p ) = Length( z ) and IsMutable( p ) = IsMutable( z ) and
           ForAll( [ 1 .. Length( z ) ],
                   c -> PackedZnZSame( z[c], p[c] ) );
  fi;
  return z = p;
end;

# Objects for the representations rep = "z" or "p" with the entries in d
PackedZnZObjects := function( rep, R, d )
  local o, mat, vec, i;
  if rep = "z" then
    mat := IsZmodnZMatrixRep;
    vec := IsZmodnZVectorRep;
  else
    mat := IsPackedMatrixRep;
    vec := IsPackedVectorRep;
  fi;
  o := rec( R := R, n := Size( R ), mat := mat, vec := vec,
            m := d.m, k := d.k, l := d.l, s := d.s,
            sc := d.sc, unit := d.unit );
  for i in [ "A", "B", "C", "S", "T", "U" ] do
    o.( i ) := NewMatrix( mat, R, d.( Concatenation( i, "cols" ) ),
                          d.( i ) );
  od;
  for i in [ "v", "w", "u", "x" ] do
    o.( i ) := NewVector( vec, R, d.( i ) );
  od;
  return o;
end;

# Random entries for A, B (m x k), C (k x l), S, T, U (s x s, U
# invertible), v, w (length k), u (length m), x (length s), a scalar sc
# and a unit
PackedZnZData := function( rs, R, m, k, l, s )
  local d, list, mat, L, i, j;
  list := len -> PackedTestList( rs, R, len );
  mat := { r, c } -> List( [ 1 .. r ], i -> list( c ) );
  d := rec( m := m, k := k, l := l, s := s );
  d.A := mat( m, k ); d.Acols := k;
  d.B := mat( m, k ); d.Bcols := k;
  d.C := mat( k, l ); d.Ccols := l;
  d.S := mat( s, s ); d.Scols := s;
  d.T := mat( s, s ); d.Tcols := s;
  # unit lower triangular times its transpose: determinant 1
  L := IdentityMat( s, R );
  for i in [ 1 .. s ] do
    for j in [ 1 .. i - 1 ] do
      L[i][j] := PackedTestEntry( rs, R );
    od;
  od;
  if s = 0 then
    d.U := [];
  else
    d.U := L * TransposedMat( L );
  fi;
  d.Ucols := s;
  d.v := list( k ); d.w := list( k ); d.u := list( m ); d.x := list( s );
  d.sc := PackedTestEntry( rs, R : uniform );
  repeat
    d.unit := PackedTestEntry( rs, R : uniform );
  until IsUnit( R, d.unit );
  return d;
end;

PackedZnZPrime := o -> IsPrimeInt( o.n );

# Operations with the same result in both representations: [ name,
# function of the objects, condition on the objects or true ]
PackedZnZOps := function()
  local cm, cv, ops, ip;
  cm := o -> MutableCopyMatrix( o.A );
  cv := o -> ShallowCopy( o.v );
  # in-place operation f( X, args... ) on a copy, returning the copy
  ip := { copy, f, args } -> function( o )
    local X;
    X := copy( o );
    CallFuncList( f, Concatenation( [ X ], args( o ) ) );
    return X;
  end;
  ops := [
  # attributes and constructors
  [ "ConstructingFilter", o -> [ ConstructingFilter( o.A ) = o.mat,
        ConstructingFilter( o.v ) = o.vec,
        CompatibleVectorFilter( o.A ) = o.vec ], true ],
  [ "BaseDomain", o -> List( [ o.A, o.v ], BaseDomain ), true ],
  [ "OneOfBaseDomain", o -> [ OneOfBaseDomain( o.A ),
        ZeroOfBaseDomain( o.v ) ], true ],
  [ "dimensions", o -> [ NrRows( o.A ), NrCols( o.A ), Length( o.v ),
        DimensionsMat( o.A ), Length( o.A ) ], true ],
  [ "IsEmptyMatrix", o -> IsEmptyMatrix( o.A ), true ],
  [ "Characteristic", o -> [ Characteristic( o.A ),
        Characteristic( o.v ) ], true ],
  [ "DegreeFFE", o -> [ DegreeFFE( o.A ), DegreeFFE( o.v ) ], PackedZnZPrime ],
  [ "NewZeroMatrix", o -> NewZeroMatrix( o.mat, o.R, o.m, o.k ), true ],
  [ "NewIdentityMatrix", o -> NewIdentityMatrix( o.mat, o.R, o.s ), true ],
  [ "NewZeroVector", o -> NewZeroVector( o.vec, o.R, o.k ), true ],
  [ "NewMatrix", o -> NewMatrix( o.mat, o.R, o.k, Unpack( o.A ) ), true ],
  [ "NewMatrix(flat)", o -> NewMatrix( o.mat, o.R, o.k,
        Concatenation( Unpack( o.A ) ) ), o -> o.k > 0 ],
  [ "NewMatrix(vectors)", o -> NewMatrix( o.mat, o.R, o.k, [ o.v, o.w ] ),
    true ],
  [ "NewVector", o -> NewVector( o.vec, o.R, Unpack( o.v ) ), true ],
  [ "ZeroVector", o -> [ ZeroVector( o.k, o.v ), ZeroVector( o.k, o.A ) ],
    true ],
  [ "ZeroMatrix", o -> ZeroMatrix( o.m, o.l, o.A ), true ],
  [ "IdentityMatrix", o -> IdentityMatrix( o.s, o.A ), true ],
  [ "Matrix(list,ncols,M)", o -> Matrix( Unpack( o.C ), o.l, o.A ), true ],
  [ "Matrix(list,M)", o -> Matrix( Unpack( o.C ), o.A ), o -> o.k > 0 ],
  [ "Matrix(vectors,ncols,M)", o -> Matrix( [ o.v, o.w ], o.k, o.A ), true ],
  [ "Vector(list,v)", o -> Vector( Unpack( o.u ), o.v ), true ],
  [ "Vector(v,v)", o -> Vector( o.u, o.v ), true ],
  [ "CompatibleVector", o -> CompatibleVector( o.A ), true ],
  [ "CompanionMatrix", o -> CompanionMatrix( UnivariatePolynomial( o.R,
        Concatenation( Unpack( o.x ), [ One( o.R ) ] ) ), o.A ),
    o -> o.s > 0 ],
  [ "DiagonalMatrix", o -> DiagonalMatrix( Unpack( o.x ), o.A ), true ],
  # entries
  [ "MatElm", o -> [ o.A[o.m, o.k], MatElm( o.A, 1, 1 ) ],
    o -> o.m * o.k > 0 ],
  [ "SetMatElm", ip( cm, SetMatElm, o -> [ o.m, 1, o.sc ] ),
    o -> o.m * o.k > 0 ],
  [ "v[i]", o -> [ o.v[1], o.v[o.k] ], o -> o.k > 0 ],
  [ "v[i]:=", ip( cv, ASS_LIST, o -> [ o.k, o.sc ] ), o -> o.k > 0 ],
  [ "v{l}", o -> o.v{ Reversed( [ 1 .. o.k ] ) }, true ],
  [ "ExtractSubVector", o -> ExtractSubVector( o.v,
        Filtered( [ 1 .. o.k ], IsOddInt ) ), true ],
  [ "CopySubVector", ip( cv, CopySubVector,
        o -> [ o.w, [ 1 .. o.k ], Reversed( [ 1 .. o.k ] ) ] ), true ],
  [ "Unpack", o -> [ Unpack( o.v ), Unpack( o.A ) ], true ],
  [ "List(v)", o -> [ List( o.v ), List( o.v, y -> y + One( o.R ) ) ], true ],
  [ "PositionNonZero", o -> [ PositionNonZero( o.v ),
        PositionNonZero( o.v, 1 ), PositionNonZero( o.v, o.k + 2 ),
        PositionLastNonZero( o.v ) ], true ],
  [ "WeightOfVector", o -> [ WeightOfVector( o.v ),
        DistanceOfVectors( o.v, o.w ) ], true ],
  [ "PositionNonZeroInRow", o -> [ PositionNonZeroInRow( o.A, o.m ),
        PositionNonZeroInRow( o.A, 1, 1 ),
        PositionNonZeroInRow( o.A, 1, o.k + 2 ) ], o -> o.m > 0 ],
  [ "RowsOfMatrix", o -> RowsOfMatrix( o.A ), true ],
  # copies
  [ "copies", o -> [ ShallowCopy( o.v ), StructuralCopy( o.v ),
        Immutable( o.v ), Immutable( o.A ),
        MutableCopyMatrix( Immutable( o.A ) ),
        StructuralCopy( o.A ) ], true ],
  [ "ShallowCopy(M)", o -> ShallowCopy( o.A ), true ],
  [ "ExtractSubMatrix", o -> ExtractSubMatrix( o.A, Reversed( [ 1 .. o.m ] ),
        Filtered( [ 1 .. o.k ], IsOddInt ) ), true ],
  [ "CopySubMatrix", ip( cm, CopySubMatrix,
        o -> [ o.B, [ 1 .. o.m ], Reversed( [ 1 .. o.m ] ), [ 1 .. o.k ],
               Reversed( [ 1 .. o.k ] ) ] ), true ],
  # vector arithmetic
  [ "v+w", o -> [ o.v + o.w, o.v + Immutable( o.w ), Immutable( o.v ) + o.w,
        Immutable( o.v ) + Immutable( o.w ) ], true ],
  [ "v-w", o -> [ o.v - o.w, Immutable( o.v ) - Immutable( o.w ) ], true ],
  [ "v=w", o -> [ o.v = o.w, o.v = ShallowCopy( o.v ) ], true ],
  [ "-v", o -> [ -o.v, AdditiveInverseMutable( Immutable( o.v ) ),
        AdditiveInverseImmutable( o.v ),
        AdditiveInverseSameMutability( Immutable( o.v ) ),
        AdditiveInverseSameMutability( o.v ) ], true ],
  [ "Zero(v)", o -> [ ZeroMutable( Immutable( o.v ) ), ZeroImmutable( o.v ),
        ZeroSameMutability( Immutable( o.v ) ), Zero( o.v ) ], true ],
  [ "IsZero(v)", o -> [ IsZero( o.v ), IsZero( Zero( o.v ) ) ], true ],
  [ "v*s", o -> [ o.v * o.sc, o.sc * o.v, o.v * 2, -1 * o.v,
        Immutable( o.v ) * o.sc, o.sc * Immutable( o.v ), o.v / o.unit,
        o.v / -1 ], true ],
  [ "v*w", o -> [ o.v * o.w, ScalarProduct( o.v, o.w ) ], true ],
  [ "AddRowVector(v,w)", ip( cv, AddRowVector, o -> [ o.w ] ), true ],
  [ "AddRowVector(v,w,s)", ip( cv, AddRowVector, o -> [ o.w, o.sc ] ), true ],
  [ "AddRowVector(v,w,-1)", ip( cv, AddRowVector, o -> [ o.w, -1 ] ), true ],
  [ "AddRowVector(v,w,2^70)", ip( cv, AddRowVector, o -> [ o.w, 2^70 ] ),
    true ],
  [ "AddRowVector(v,w,s,i,j)", ip( cv, AddRowVector,
        o -> [ o.w, o.sc, 2, o.k ] ), o -> o.k > 1 ],
  [ "AddVector(v,w)", ip( cv, AddVector, o -> [ o.w ] ), true ],
  [ "AddVector(v,w,s)", ip( cv, AddVector, o -> [ o.w, o.sc ] ), true ],
  [ "AddVector(v,s,w)", ip( cv, AddVector, o -> [ o.sc, o.w ] ), true ],
  [ "AddVector(v,w,s,i,j)", ip( cv, AddVector, o -> [ o.w, o.sc, 1, o.k ] ),
    o -> o.k > 0 ],
  [ "MultVectorLeft(v,s)", ip( cv, MultVectorLeft, o -> [ o.sc ] ), true ],
  [ "MultVectorLeft(v,-1)", ip( cv, MultVectorLeft, o -> [ -1 ] ), true ],
  [ "MultVectorRight(v,s)", ip( cv, MultVectorRight, o -> [ o.sc ] ), true ],
  [ "MultVector(v,s)", ip( cv, MultVector, o -> [ o.sc ] ), true ],
  [ "MultVectorLeft(v,s,i,j)", ip( cv, MultVectorLeft, o -> [ o.sc, 1, o.k ] ),
    true ],
  [ "ProductCoeffs", o -> [ ProductCoeffs( o.v, o.w ),
        ProductCoeffs( o.v, o.u ) ], true ],
  # row and column operations
  [ "MultMatrixRowLeft", ip( cm, MultMatrixRowLeft, o -> [ o.m, o.sc ] ),
    o -> o.m > 0 ],
  [ "MultMatrixRowRight", ip( cm, MultMatrixRowRight, o -> [ 1, -2 ] ),
    o -> o.m > 0 ],
  [ "MultMatrixColumnLeft", ip( cm, MultMatrixColumnLeft, o -> [ o.k, o.sc ] ),
    o -> o.k > 0 ],
  [ "MultMatrixColumnRight", ip( cm, MultMatrixColumnRight, o -> [ 1, 2^70 ] ),
    o -> o.k > 0 ],
  [ "AddMatrixRowsLeft", ip( cm, AddMatrixRowsLeft, o -> [ 1, o.m, o.sc ] ),
    o -> o.m > 0 ],
  [ "AddMatrixRowsRight", ip( cm, AddMatrixRowsRight, o -> [ o.m, 1, -1 ] ),
    o -> o.m > 0 ],
  [ "AddMatrixColumnsLeft", ip( cm, AddMatrixColumnsLeft,
        o -> [ 1, o.k, o.sc ] ), o -> o.k > 0 ],
  [ "AddMatrixColumnsRight", ip( cm, AddMatrixColumnsRight,
        o -> [ o.k, 1, 3 ] ), o -> o.k > 0 ],
  [ "SwapMatrixRows", ip( cm, SwapMatrixRows, o -> [ 1, o.m ] ), o -> o.m > 0 ],
  [ "SwapMatrixColumns", ip( cm, SwapMatrixColumns, o -> [ 1, o.k ] ),
    o -> o.k > 0 ],
  [ "AddMatrix(M,N)", ip( cm, AddMatrix, o -> [ o.B ] ), true ],
  [ "AddMatrix(M,N,s)", ip( cm, AddMatrix, o -> [ o.B, o.sc ] ), true ],
  [ "MultMatrixLeft", ip( cm, MultMatrixLeft, o -> [ o.sc ] ), true ],
  [ "MultMatrixRight", ip( cm, MultMatrixRight, o -> [ -1 ] ), true ],
  # matrix arithmetic
  [ "M+N", o -> [ o.A + o.B, o.A + Immutable( o.B ),
        Immutable( o.A ) + Immutable( o.B ) ], true ],
  [ "M-N", o -> [ o.A - o.B, Immutable( o.A ) - Immutable( o.B ) ], true ],
  [ "M*N", o -> [ o.A * o.C, o.A * Immutable( o.C ),
        Immutable( o.A ) * Immutable( o.C ) ], true ],
  [ "M*s", o -> [ o.A * o.sc, o.sc * o.A, o.A * 2, -1 * o.A, o.A / o.unit ],
    o -> o.m > 0 ],
  [ "M=N", o -> [ o.A = o.B, o.A = MutableCopyMatrix( o.A ),
        o.A = Immutable( o.A ) ], true ],
  # Z/nZ orders FFEs by residue
  [ "M<N", o -> [ o.A < o.B, o.v < o.w ],
    o -> not IsInternalRep( One( o.R ) ) ],
  [ "-M", o -> [ -o.A, AdditiveInverseMutable( Immutable( o.A ) ),
        AdditiveInverseImmutable( o.A ),
        AdditiveInverseSameMutability( Immutable( o.A ) ),
        AdditiveInverseSameMutability( o.A ) ], true ],
  [ "Zero(M)", o -> [ ZeroMutable( Immutable( o.A ) ), ZeroImmutable( o.A ),
        ZeroSameMutability( Immutable( o.A ) ), Zero( o.A ) ], true ],
  [ "IsZero(M)", o -> [ IsZero( o.A ), IsZero( Zero( o.A ) ) ], true ],
  [ "One(S)", o -> [ OneMutable( Immutable( o.S ) ), OneImmutable( o.S ),
        OneSameMutability( Immutable( o.S ) ), OneSameMutability( o.S ),
        One( o.S ), IsOne( o.S ), IsOne( One( o.S ) ) ], true ],
  [ "TransposedMat", o -> [ TransposedMatMutable( Immutable( o.A ) ),
        TransposedMatImmutable( o.A ), TransposedMat( o.A ) ], true ],
  [ "v*M", o -> [ o.u * o.A, Immutable( o.u ) * Immutable( o.A ),
        o.u * Immutable( o.A ), o.x ^ o.S ], o -> o.k > 0 ],
  [ "M^k", o -> [ o.S ^ 2, o.S ^ 3, o.S ^ 0, Immutable( o.S ) ^ 2 ],
    o -> o.s > 0 ],
  [ "KroneckerProduct", o -> KroneckerProduct( o.S, o.A ), o -> o.m > 0 ],
  [ "DirectSumMat", o -> DirectSumMat( o.S, o.A ), o -> o.s + o.m > 0 ],
  [ "TraceMat", o -> [ TraceMatrix( o.S ), TraceMat( o.S ), Trace( o.S ) ],
    true ],
  [ "IsDiagonalMat", o -> List( [ IsDiagonalMat, IsUpperTriangularMat,
        IsLowerTriangularMat, IsSymmetricMat, IsAntisymmetricMat ],
        f -> [ f( o.S ), f( One( o.S ) ) ] ), true ],
  # determinants, inverses, rank and polynomials
  [ "DeterminantMat", o -> [ DeterminantMat( o.S ), DeterminantMat( o.U ),
        DeterminantMatrix( o.T ), Determinant( o.S ) ], o -> o.s > 0 ],
  [ "Inverse(U)", o -> [ Inverse( o.U ), InverseMutable( Immutable( o.U ) ),
        InverseImmutable( o.U ), InverseSameMutability( Immutable( o.U ) ),
        InverseSameMutability( o.U ), o.U ^ -1, Immutable( o.U ) ^ -2 ],
    o -> o.s > 0 ],
  [ "Inverse(S)", o -> [ Inverse( o.S ), Inverse( Zero( o.S ) ) ],
    o -> PackedZnZPrime( o ) and o.s > 0 ],
  [ "RankMat", o -> [ RankMat( o.A ), RankMat( o.U ),
        RankMat( Zero( o.A ) ) ], PackedZnZPrime ],
  [ "RankMatrixDestructive", o -> RankMatrixDestructive(
        MutableCopyMatrix( o.A ) ), PackedZnZPrime ],
  [ "CharacteristicPolynomial", o -> [ CharacteristicPolynomial( o.S ),
        CharacteristicPolynomialMatrixNC( o.R, o.S, 1 ) ],
    o -> PackedZnZPrime( o ) and o.s > 0 ],
  [ "MinimalPolynomial", o -> [ MinimalPolynomial( o.S ),
        MinimalPolynomial( o.R, o.U, 1 ) ],
    o -> PackedZnZPrime( o ) and o.s > 0 ],
  [ "Order", o -> Order( o.U ), o -> o.n < 1000 and o.s > 0 ],
  ];
  return ops;
end;

# All operations of PackedZnZOps over R for the shapes ( m, k, l, s ) with
# each entry 0, 1 or larger
PackedZnZRing := function( R, seed )
  local rs, ops, shape, d, oz, op, e, rz, rp, ok;
  rs := RandomSource( IsMersenneTwister, seed );
  ops := PackedZnZOps();
  ok := true;
  for shape in [ [ 0, 0, 0, 0 ], [ 0, 1, 3, 1 ], [ 1, 0, 1, 3 ],
                 [ 1, 1, 0, 0 ], [ 1, 4, 1, 1 ], [ 3, 1, 4, 3 ],
                 [ 3, 4, 3, 3 ], [ 2, 3, 0, 2 ] ] do
    d := CallFuncList( PackedZnZData, Concatenation( [ rs, R ], shape ) );
    oz := PackedZnZObjects( "z", R, d );
    op := PackedZnZObjects( "p", R, d );
    for e in ops do
      if e[3] <> true and not e[3]( oz ) then
        continue;
      fi;
      rz := PackedZnZCall( e[2], [ oz ] );
      rp := PackedZnZCall( e[2], [ op ] );
      if not rz[1] then
        ok := PackedTestFail( e[1], " over ", R, ", shape ", shape,
                              ", Z/nZ: ", rz[2] );
      elif not rp[1] then
        ok := PackedTestFail( e[1], " over ", R, ", shape ", shape,
                              ", packed: ", rp[2] );
      elif not PackedZnZSame( rz[2], rp[2] ) then
        ok := PackedTestFail( e[1], " over ", R, ", shape ", shape, ": ",
                              rz[2], " <> ", rp[2] );
      fi;
    od;
  od;
  return ok;
end;

# Where packed objects differ from Z/nZ on purpose: results of immutable
# operands are immutable, division by a non-unit raises an error, < is
# that of Unpack, and the destructive determinant exists; DegreeFFE needs
# a prime field
PackedZnZOwn := function( R, seed )
  local rs, d, oz, op, ok, X, Y, c, q, s;
  rs := RandomSource( IsMersenneTwister, seed );
  d := PackedZnZData( rs, R, 3, 4, 2, 3 );
  oz := PackedZnZObjects( "z", R, d );
  op := PackedZnZObjects( "p", R, d );
  ok := true;
  # x / q = x * unit
  q := 1 / ( Int( op.unit ) + Size( R ) );
  for c in [ [ Immutable( op.A ) * op.sc, Immutable( oz.A ) * oz.sc ],
             [ op.sc * Immutable( op.A ), oz.sc * Immutable( oz.A ) ],
             [ Immutable( op.A ) / op.unit, oz.A / oz.unit ],
             [ Immutable( op.v ) / op.unit, oz.v / oz.unit ],
             [ Immutable( op.v ) / -1, -oz.v ],
             [ Immutable( op.A ) / q, oz.A * oz.unit ],
             [ Immutable( op.v ) / q, oz.v * oz.unit ] ] do
    if IsMutable( c[1] ) or Unpack( c[1] ) <> Unpack( c[2] ) then
      ok := PackedTestFail( "scalar product or quotient of immutable ",
                            "object over ", R, ": ", c[1] );
    fi;
  od;
  if not IsMutable( op.v / q ) or Unpack( op.v / q ) <> Unpack( oz.v * oz.unit )
  then
    ok := PackedTestFail( "quotient of mutable vector over ", R );
  fi;
  if not IsPrimeInt( Size( R ) ) then
    for s in [ Zero( R ), 0, Size( R ), FactorsInt( Size( R ) )[1],
               FactorsInt( Size( R ) )[1] * One( R ) ] do
      for X in [ op.v, Immutable( op.A ), Zero( op.x ) ] do
        if PackedZnZCall( \/, [ X, s ] ) <>
           [ false, "Error, /: <s> must be invertible in the base domain" ]
        then
          ok := PackedTestFail( X, " / ", s, " over ", R );
        fi;
      od;
    od;
  fi;
  if ( op.A < op.B ) <> ( Unpack( op.A ) < Unpack( op.B ) ) or
     ( op.v < op.w ) <> ( Unpack( op.v ) < Unpack( op.w ) ) then
    ok := PackedTestFail( "< over ", R );
  fi;
  if DeterminantMatDestructive( MutableCopyMatrix( op.S ) ) <>
     DeterminantMat( oz.S ) then
    ok := PackedTestFail( "DeterminantMatDestructive over ", R );
  fi;
  X := PackedZnZCall( DegreeFFE, [ op.v ] );
  Y := PackedZnZCall( DegreeFFE, [ op.A ] );
  if IsPrimeInt( Size( R ) ) <> ( X = [ true, 1 ] and Y = [ true, 1 ] ) then
    ok := PackedTestFail( "DegreeFFE over ", R );
  fi;
  return ok;
end;

# Elimination: over Integers mod n, n composite, each echelon operation
# raises the same error; over GF(p) none raises it, and none fails after
# a method that only checks the base domain
PackedZnZNotField := function( R )
  local M, v, ops, e, err, field, ok;
  M := NewMatrix( IsPackedMatrixRep, R, 3,
                  [ [ 1, 2, 3 ], [ 0, 1, 4 ], [ 5, 0, 1 ] ] * One( R ) );
  v := NewVector( IsPackedVectorRep, R, [ 1, 0, 1 ] * One( R ) );
  ops := [
    [ "RankMatrix", RankMat, [ M ] ],
    [ "RankMatrix", RankMat, [ ZeroMatrix( IsPackedMatrixRep, R, 0, 3 ) ] ],
    [ "RankMatrixDestructive", RankMatrixDestructive,
      [ MutableCopyMatrix( M ) ] ],
    [ "SemiEchelonMat", SemiEchelonMat, [ M ] ],
    [ "SemiEchelonMatDestructive", SemiEchelonMatDestructive,
      [ MutableCopyMatrix( M ) ] ],
    [ "SemiEchelonMats", SemiEchelonMats, [ [ M ] ] ],
    [ "SemiEchelonMatsDestructive", SemiEchelonMatsDestructive,
      [ [ MutableCopyMatrix( M ) ] ] ],
    [ "SemiEchelonMatTransformation", SemiEchelonMatTransformation, [ M ] ],
    [ "SemiEchelonMatTransformationDestructive",
      SemiEchelonMatTransformationDestructive, [ MutableCopyMatrix( M ) ] ],
    [ "TriangulizeMat", TriangulizeMat, [ MutableCopyMatrix( M ) ] ],
    [ "TriangulizedMat", TriangulizedMat, [ M ] ],
    [ "NullspaceMat", NullspaceMat, [ M ] ],
    [ "NullspaceMatDestructive", NullspaceMatDestructive,
      [ MutableCopyMatrix( M ) ] ],
    [ "TriangulizedNullspaceMat", TriangulizedNullspaceMat, [ M ] ],
    [ "TriangulizedNullspaceMatDestructive",
      TriangulizedNullspaceMatDestructive, [ MutableCopyMatrix( M ) ] ],
    [ "TriangulizedNullspaceMatNT", TriangulizedNullspaceMatNT, [ M ] ],
    [ "SolutionMat", SolutionMat, [ M, v ] ],
    [ "SolutionMatDestructive", SolutionMatDestructive,
      [ MutableCopyMatrix( M ), ShallowCopy( v ) ] ],
    [ "SolutionMatNoCo", SolutionMatNoCo, [ M, v ] ],
    [ "BaseMat", BaseMat, [ M ] ],
    [ "BaseMatDestructive", BaseMatDestructive, [ MutableCopyMatrix( M ) ] ],
    [ "BaseOrthogonalSpaceMat", BaseOrthogonalSpaceMat, [ M ] ],
    [ "SumIntersectionMat", SumIntersectionMat, [ M, M ] ],
    [ "SumIntersectionMat", SumIntersectionMat, [ Unpack( M ), M ] ],
  ];
  field := IsPrimeInt( Size( R ) );
  ok := true;
  for e in ops do
    err := PackedZnZCall( e[2], e[3] );
    if field then
      if not err[1] and
         ( EndsWith( err[2], "must be a field" ) or
           PositionSublist( err[2], "2nd choice" ) <> fail ) then
        ok := PackedTestFail( e[1], " over ", R, ": ", err );
      fi;
    elif err <> [ false, Concatenation( "Error, ", e[1],
                            ": the base domain must be a field" ) ] then
      ok := PackedTestFail( e[1], " over ", R, ": ", err );
    fi;
  od;
  # lists without packed matrices
  if not field and not ForAll( [ Unpack( M ),
           NewMatrix( IsZmodnZMatrixRep, R, 3, Unpack( M ) ) ],
           N -> PackedZnZCall( SemiEchelonMats, [ [ N ] ] )[1] ) then
    ok := PackedTestFail( "SemiEchelonMats of other matrices over ", R );
  fi;
  return ok;
end;
