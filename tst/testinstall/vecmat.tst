#@local F,F9,TestReadMatEntry,dim,m,v,w,checkShift,testlens,types,vecs,i,j
#@local v1,v2,G,lev,sig,mi,mut,mm,mx,r,ok,enum
gap> START_TEST("vecmat.tst");

#
# construct finite field of size 9 that is not GF(9)
gap> F9 := AlgebraicExtension(GF(3), CyclotomicPolynomial(GF(3), 4));;

#
# ImmutableVector
#

# zero vector over rationals
gap> F := Rationals;; v := ListWithIdenticalEntries( 3, Zero(F) );
[ 0, 0, 0 ]
gap> w := ImmutableVector( F, v );
[ 0, 0, 0 ]
gap> v = w;
true
gap> IsMutable(w);
false
gap> w := ImmutableVector( F, v, true );
[ 0, 0, 0 ]
gap> v = w;
true
gap> IsMutable(w);
false

# zero vector over GF(2)
gap> F := GF(2);; v := ListWithIdenticalEntries( 3, Zero(F) );
[ 0*Z(2), 0*Z(2), 0*Z(2) ]
gap> w := ImmutableVector( 2, v );
<an immutable GF2 vector of length 3>
gap> v = w;
true
gap> IsMutable(w);
false
gap> w := ImmutableVector( F, v );
<an immutable GF2 vector of length 3>
gap> v = w;
true
gap> IsMutable(w);
false
gap> w := ImmutableVector( F, v, true );
<an immutable GF2 vector of length 3>
gap> v = w;
true
gap> IsMutable(w);
false

# zero vector over GF(9)
gap> F := GF(9);; v := ListWithIdenticalEntries( 3, Zero(F) );
[ 0*Z(3), 0*Z(3), 0*Z(3) ]
gap> w := ImmutableVector( 9, v );
[ 0*Z(3), 0*Z(3), 0*Z(3) ]
gap> v = w;
true
gap> IsMutable(w);
false
gap> w := ImmutableVector( F, v );
[ 0*Z(3), 0*Z(3), 0*Z(3) ]
gap> v = w;
true
gap> IsMutable(w);
false
gap> w := ImmutableVector( F, v, true );
[ 0*Z(3), 0*Z(3), 0*Z(3) ]
gap> v = w;
true
gap> IsMutable(w);
false

# zero vector over GF(9) but not in internal format
gap> F := F9;; v := ListWithIdenticalEntries( 3, Zero(F) );
[ !0*Z(3), !0*Z(3), !0*Z(3) ]
gap> IsIdenticalObj( BaseDomain( v ), F );
true
gap> w := ImmutableVector( 9, v );
[ !0*Z(3), !0*Z(3), !0*Z(3) ]
gap> v = w;
true
gap> IsMutable(w);
false
gap> w := ImmutableVector( F, v );
[ !0*Z(3), !0*Z(3), !0*Z(3) ]
gap> v = w;
true
gap> IsMutable(w);
false
gap> w := ImmutableVector( F, v, true );
[ !0*Z(3), !0*Z(3), !0*Z(3) ]
gap> v = w;
true
gap> IsMutable(w);
false

# zero vector over a ring with zero divisors
gap> F := Integers mod 6;; v := ListWithIdenticalEntries( 3, Zero(F) );
[ ZmodnZObj( 0, 6 ), ZmodnZObj( 0, 6 ), ZmodnZObj( 0, 6 ) ]
gap> w := ImmutableVector( F, v );
[ ZmodnZObj( 0, 6 ), ZmodnZObj( 0, 6 ), ZmodnZObj( 0, 6 ) ]
gap> v = w;
true
gap> IsMutable(w);
false
gap> w := ImmutableVector( F, v, true );
[ ZmodnZObj( 0, 6 ), ZmodnZObj( 0, 6 ), ZmodnZObj( 0, 6 ) ]
gap> v = w;
true
gap> IsMutable(w);
false

# empty vectors
gap> v := ImmutableVector( Rationals, [] );
[  ]
gap> IsMutable(v);
false
gap> v := ImmutableVector( GF(2), [] );
[  ]
gap> IsMutable(v);
false
gap> v := ImmutableVector( GF(7), [] );
[  ]
gap> IsMutable(v);
false
gap> v := ImmutableVector( Integers mod 4, [] );
[  ]
gap> IsMutable(v);
false

#
# ImmutableMatrix
#

# identity matrix over rationals
gap> F := Rationals;; m := IdentityMat( 3, F );
[ [ 1, 0, 0 ], [ 0, 1, 0 ], [ 0, 0, 1 ] ]
gap> w := ImmutableMatrix( F, m );
[ [ 1, 0, 0 ], [ 0, 1, 0 ], [ 0, 0, 1 ] ]
gap> m = w;
true
gap> IsMutable(w);
false
gap> w := ImmutableMatrix( F, m, true );
[ [ 1, 0, 0 ], [ 0, 1, 0 ], [ 0, 0, 1 ] ]
gap> m = w;
true
gap> IsMutable(w);
false

# identity matrix over GF(2)
gap> F := GF(2);; m := IdentityMat( 3, F );
[ <a GF2 vector of length 3>, <a GF2 vector of length 3>, 
  <a GF2 vector of length 3> ]
gap> w := ImmutableMatrix( 2, m );
<an immutable 3x3 matrix over GF2>
gap> m = w;
true
gap> IsMutable(w);
false
gap> w := ImmutableMatrix( F, m );
<an immutable 3x3 matrix over GF2>
gap> m = w;
true
gap> IsMutable(w);
false
gap> w := ImmutableMatrix( F, m, true );
<an immutable 3x3 matrix over GF2>
gap> m = w;
true
gap> IsMutable(w);
false

# identity matrix over GF(9)
gap> F := GF(9);; m := IdentityMat( 3, F );
[ [ Z(3)^0, 0*Z(3), 0*Z(3) ], [ 0*Z(3), Z(3)^0, 0*Z(3) ], 
  [ 0*Z(3), 0*Z(3), Z(3)^0 ] ]
gap> w := ImmutableMatrix( 9, m );
[ [ Z(3)^0, 0*Z(3), 0*Z(3) ], [ 0*Z(3), Z(3)^0, 0*Z(3) ], 
  [ 0*Z(3), 0*Z(3), Z(3)^0 ] ]
gap> m = w;
true
gap> IsMutable(w);
false
gap> w := ImmutableMatrix( F, m );
[ [ Z(3)^0, 0*Z(3), 0*Z(3) ], [ 0*Z(3), Z(3)^0, 0*Z(3) ], 
  [ 0*Z(3), 0*Z(3), Z(3)^0 ] ]
gap> m = w;
true
gap> IsMutable(w);
false
gap> w := ImmutableMatrix( F, m, true );
[ [ Z(3)^0, 0*Z(3), 0*Z(3) ], [ 0*Z(3), Z(3)^0, 0*Z(3) ], 
  [ 0*Z(3), 0*Z(3), Z(3)^0 ] ]
gap> m = w;
true
gap> IsMutable(w);
false

# identity matrix over GF(9) but not in internal format
gap> F := F9;; m := IdentityMat( 3, F );
[ [ !Z(3)^0, !0*Z(3), !0*Z(3) ], [ !0*Z(3), !Z(3)^0, !0*Z(3) ], 
  [ !0*Z(3), !0*Z(3), !Z(3)^0 ] ]
gap> IsIdenticalObj( BaseDomain( m ), F );
true
gap> w := ImmutableMatrix( 9, m );
[ [ !Z(3)^0, !0*Z(3), !0*Z(3) ], [ !0*Z(3), !Z(3)^0, !0*Z(3) ], 
  [ !0*Z(3), !0*Z(3), !Z(3)^0 ] ]
gap> m = w;
true
gap> IsMutable(w);
false
gap> w := ImmutableMatrix( F, m );
[ [ !Z(3)^0, !0*Z(3), !0*Z(3) ], [ !0*Z(3), !Z(3)^0, !0*Z(3) ], 
  [ !0*Z(3), !0*Z(3), !Z(3)^0 ] ]
gap> m = w;
true
gap> IsMutable(w);
false
gap> w := ImmutableMatrix( F, m, true );
[ [ !Z(3)^0, !0*Z(3), !0*Z(3) ], [ !0*Z(3), !Z(3)^0, !0*Z(3) ], 
  [ !0*Z(3), !0*Z(3), !Z(3)^0 ] ]
gap> m = w;
true
gap> IsMutable(w);
false
gap> DefaultFieldOfMatrix( m ) = F;
true
gap> CharacteristicPolynomial( m );
x_1^3-!Z(3)^0

# identity matrix over a ring with zero divisors
gap> F := Integers mod 6;; m := IdentityMat( 3, F );
[ [ ZmodnZObj( 1, 6 ), ZmodnZObj( 0, 6 ), ZmodnZObj( 0, 6 ) ], 
  [ ZmodnZObj( 0, 6 ), ZmodnZObj( 1, 6 ), ZmodnZObj( 0, 6 ) ], 
  [ ZmodnZObj( 0, 6 ), ZmodnZObj( 0, 6 ), ZmodnZObj( 1, 6 ) ] ]
gap> w := ImmutableMatrix( F, m );;

#  these "=" tests contradict the definition of "=" in matobj.gi
#  there is no method for IsPlist and IsMatrixObj in general
#gap> m = w;
#true
gap> IsMutable(w);
false
gap> w := ImmutableMatrix( F, m, true );;

#gap> m = w;
#true
gap> IsMutable(w);
false

# matrix object
gap> m:= Matrix( IsPlistMatrixRep, GF(2), [ [ Z(2) ] ] );
<1x1 plist matrix over GF(2)>
gap> w:= ImmutableMatrix( GF(4), m );
<immutable 1x1 plist matrix over GF(2^2)>
gap> IsMutable( w );
false
gap> IsMatrixObj( w );
true
gap> w:= ImmutableMatrix( GF(2), m, true );
<immutable 1x1 plist matrix over GF(2)>
gap> IsMutable( w );
false
gap> IsIdenticalObj( m, w );
true

# empty matrix
gap> m := ImmutableMatrix( Rationals, [] );
[  ]
gap> IsMutable(m);
false
gap> m := ImmutableMatrix( GF(2), [] );
[  ]
gap> IsMutable(m);
false
gap> m := ImmutableMatrix( GF(7), [] );
[  ]
gap> IsMutable(m);
false
gap> m := ImmutableMatrix( Integers mod 4, [] );
[  ]
gap> IsMutable(m);
false

#
# Test matrix access functions (see also listindex.tst)
#
gap> TestReadMatEntry := function(m)
>     local dim;
>     dim := DimensionsMat(m);
>     dim := [ [1..dim[1]], [1..dim[2]] ];
>     return ForAll(dim[1], row->ForAll(dim[2], col-> m[row,col] = m[row][col]));
> end;;

#
gap> F := GF(2);; m := IdentityMat( 3, F );;
gap> TestReadMatEntry(m);
true
gap> m[1,4];
Error, List Element: <list>[4] must have an assigned value
gap> m[4,1];
Error, List Element: <list>[4] must have an assigned value

#
gap> m := ImmutableMatrix( 2, m );
<an immutable 3x3 matrix over GF2>
gap> TestReadMatEntry(m);
true
gap> m[1,4];
Error, column index 4 exceeds 3, the number of columns
gap> m[4,1];
Error, row index 4 exceeds 3, the number of rows

#
gap> F := GF(9);; m := IdentityMat( 3, F );;
gap> TestReadMatEntry(m);
true
gap> m[1,4];
Error, List Element: <list>[4] must have an assigned value
gap> m[4,1];
Error, List Element: <list>[4] must have an assigned value

#
gap> m := ImmutableMatrix( 9, m );;
gap> TestReadMatEntry(m);
true
gap> m[1,4];
Error, column index 4 exceeds 3, the number of columns
gap> m[4,1];
Error, row index 4 exceeds 3, the number of rows

#
# some tests for GF(2) rep
#
gap> F := GF(2);;
gap> m := ImmutableMatrix( F, IdentityMat( 3, F ) );
<an immutable 3x3 matrix over GF2>
gap> v := ImmutableVector( F, [1,0,1] * One(F) );
<an immutable GF2 vector of length 3>
gap> m * v = v;
true
gap> v * m = v;
true
gap> v * v;
0*Z(2)
gap> m * m = m;
true

# GF(2) and GF(4) vectors written over a larger field
gap> v := [ 1, 0, 1 ] * Z(2);;  ConvertToVectorRep( v, 2 );;
gap> w := CopyToVectorRep( v, 4 );;  Q_VEC8BIT( w );  w = v;  IsGF2VectorRep( v );
4
true
true
gap> Q_VEC8BIT( CopyToVectorRep( w, 16 ) );  Q_VEC8BIT( CopyToVectorRep( w, 8 ) );
16
8
gap> IsMutable( CopyToVectorRep( Immutable( v ), 4 ) );
false
gap> w := ShallowCopy( v );;  ConvertToVectorRep( w, 4 );  Q_VEC8BIT( w );  w = v;
4
4
true
gap> w := ShallowCopy( v );;  ConvertToVectorRep( w, GF(256) );  Q_VEC8BIT( w );
256
256

# test greased matrix mult
gap> m := ImmutableMatrix( F, IdentityMat( 150, F ) );
<an immutable 150x150 matrix over GF2>
gap> m * m = m;
true
gap> PROD_GF2MAT_GF2MAT_SIMPLE(m,m) = m;
true
gap> PROD_GF2MAT_GF2MAT_ADVANCED(m,m,8,1) = m;
true

#
#
#
gap> F:=GF(3);;
gap> v:=[ Z(3)^0, Z(3), Z(3)^0, 0*Z(3), Z(3)^0, Z(3)^0, Z(3)^0, Z(3)^0 ];;
gap> vecs:=[ 
>   [ Z(3)^0, 0*Z(3), Z(3)^0, 0*Z(3), 0*Z(3), 0*Z(3), 0*Z(3), 0*Z(3) ], 
>   [ 0*Z(3), Z(3)^0, 0*Z(3), Z(3)^0, 0*Z(3), 0*Z(3), 0*Z(3), 0*Z(3) ], 
>   [ 0*Z(3), 0*Z(3), Z(3)^0, 0*Z(3), Z(3)^0, 0*Z(3), 0*Z(3), 0*Z(3) ], 
>   [ 0*Z(3), 0*Z(3), 0*Z(3), Z(3)^0, 0*Z(3), Z(3)^0, 0*Z(3), 0*Z(3) ], 
>   [ 0*Z(3), 0*Z(3), 0*Z(3), 0*Z(3), Z(3)^0, 0*Z(3), Z(3)^0, 0*Z(3) ], 
>   [ 0*Z(3), 0*Z(3), 0*Z(3), 0*Z(3), 0*Z(3), Z(3)^0, 0*Z(3), Z(3)^0 ] ];;
gap> AClosestVectorCombinationsMatFFEVecFFE(vecs,F,v,1,1);
[ 0*Z(3), 0*Z(3), 0*Z(3), 0*Z(3), 0*Z(3), Z(3)^0, 0*Z(3), Z(3)^0 ]
gap> AClosestVectorCombinationsMatFFEVecFFECoords(vecs,F,v,1,1);
[ [ 0*Z(3), 0*Z(3), 0*Z(3), 0*Z(3), 0*Z(3), Z(3)^0, 0*Z(3), Z(3)^0 ], 
  [ 0*Z(3), 0*Z(3), 0*Z(3), 0*Z(3), 0*Z(3), Z(3)^0 ] ]
gap> DistancesDistributionMatFFEVecFFE(vecs,F,v);
[ 0, 4, 6, 60, 109, 216, 192, 112, 30 ]
gap> DistancesDistributionVecFFEsVecFFE(vecs,v);
[ 0, 0, 0, 0, 0, 4, 0, 1, 1 ]

#
gap> v1:=[ Z(3)^0, Z(3), Z(3)^0, 0*Z(3), Z(3)^0, Z(3)^0, Z(3)^0, Z(3)^0 ];;
gap> v2:=[ Z(3), Z(3)^0, Z(3)^0, 0*Z(3), Z(3)^0, Z(3)^0, Z(3)^0, Z(3)^0 ];;
gap> DistanceVecFFE(v1,v2);
2

#
gap> checkShift := function(filt, field, length, shift)
> local w;
> w := NewVector(filt, field, List([1..length], x -> Random(field)));
> v := StructuralCopy(w);
> LeftShiftRowVector(v, shift);
> if Length(v) <> Maximum(0, length - shift) then
>   Print("failed left shift\n");
> fi;
> if ForAny([1..length-shift], i -> (w[i+shift] <> v[i])) then
>   Print("failed left shift\n");
> fi;
> v := StructuralCopy(w);
> RightShiftRowVector(v, shift, Zero(field));
> if Length(v) <> length + shift then
>   Print("failed right shift\n");
> fi;
> if ForAny([1..length], i -> (w[i] <> v[i+shift])) then
>   Print("failed right shift\n");
> fi;
> if ForAny([1..shift], i -> (v[i] <> Zero(field))) then
>   Print("failed right shift\n");
> fi;
> end;;

# Check around powers of two
gap> testlens := [0,1,2,7,8,9,15,16,17,31,32,33,62,63,64,65,66,126,127,128,129];;
gap> for types in [[IsGF2VectorRep, GF(2)],
>                  [IsPlistVectorRep, Integers],
>                  [Is8BitVectorRep, GF(2)],
>                  [Is8BitVectorRep, GF(9)]] do
>      for i in testlens do
>        for j in testlens do
>          checkShift(IsGF2VectorRep, GF(2), i, j);
>        od;
>      od;
>    od;

# Check the change of the base domain.
gap> v:= Vector( IsPlistVectorRep, GF(4), [ 0, 1 ] * Z(2) );;
gap> ImmutableVector( GF(2), v );
<immutable plist vector over GF(2) of length 2>

# ImmutableVector is not allowed to return non-lists when called with lists.
gap> v:= [ 0, 1 ] * Z(5)^0;;
gap> IsList( v );
true
gap> IsList( ImmutableVector( GF(5^6), v ) );
true
gap> ConvertToVectorRep( v );;  IsList( v );
true
gap> IsList( ImmutableVector( GF(5^6), v ) );
true

# CopyToVectorRepNC from compressed vectors to a larger field
gap> v:= [ Z(2), 0*Z(2) ];;  ConvertToVectorRep( v, 2 );;
gap> w:= CopyToVectorRepNC( v, 4 );;  Q_VEC8BIT( w );  w = v;
4
true
gap> w:= CopyToVectorRepNC( w, 16 );;  Q_VEC8BIT( w );  w = v;
16
true
gap> IsMutable( CopyToVectorRepNC( Immutable( v ), 4 ) );
false

# Check that the vector representations fit in the computation of the
# nice monomorphism.
gap> G:= Group([ [ [ Z(5^6)^6944, 0*Z(5) ], [ 0*Z(5), Z(5^2)^20 ] ] ]);;
gap> Size( G );;

# CopyToVectorRep and ConvertToVectorRep with an invalid field size; at
# assertion level 2 an Assert catches it first
gap> v:= [ Z(2), 0*Z(2) ];;  ConvertToVectorRep( v, 2 );;
gap> w:= ShallowCopy( v );;
gap> lev:= AssertionLevel();;  SetAssertionLevel( 0 );
gap> CopyToVectorRep( v, 1 );
Error, CopyToVectorRep: Vector cannot be written over GF(1)
gap> ConvertToVectorRep( w, 1 );
Error, ConvertToVectorRepNC: Vector cannot be written over GF(1)
gap> SetAssertionLevel( lev );

# CopyToVectorRep(NC) must not return a mutable empty input as the copy
gap> v:= [];;
gap> w:= CopyToVectorRep( v, 2 );;
gap> IsIdenticalObj( v, w );
false
gap> IsGF2VectorRep( w ) and IsMutable( w );
true
gap> Add( w, Z(2) );; v;
[  ]
gap> v:= [];;
gap> w:= CopyToVectorRepNC( v, 4 );;
gap> IsIdenticalObj( v, w );
false
gap> Is8BitVectorRep( w ) and Q_VEC8BIT( w ) = 4 and IsMutable( w );
true
gap> Add( w, Z(2) );; v;
[  ]
gap> IsMutable( CopyToVectorRep( Immutable( [] ), 3 ) );
false
gap> IsMutable( CopyToVectorRepNC( Immutable( [] ), 3 ) );
false
gap> CopyToVectorRep( [], 257 );
fail
gap> CopyToVectorRep( [], 6 );
Error, CopyToVectorRep: Vector cannot be written over GF(6)
gap> IsGF2VectorRep( CopyToVectorRepNC( [], 2 ) );
true

# identity matrices of each mutability for IsGF2MatrixRep
gap> m := MutableCopyMatrix(ImmutableMatrix(GF(2), [[1, 1], [0, 1]] * Z(2)));;
gap> sig := o -> [IsGF2MatrixRep(o), IsMutable(o), List(o, IsMutable),
>   ForAll(o, IsLockedRepresentationVector), IsOne(o)];;
gap> sig(OneMutable(m));
[ true, true, [ true, true ], true, true ]
gap> sig(m ^ 0);
[ true, true, [ true, true ], true, true ]
gap> sig(One(m));
[ true, false, [ false, false ], true, true ]
gap> mi := MutableCopyMatrix(m);; mi[1] := Immutable(mi[1]);;
gap> sig(mi ^ 0);
[ true, true, [ false, false ], true, true ]
gap> sig(Immutable(m) ^ 0);
[ true, false, [ false, false ], true, true ]

# InverseMutable of an immutable 1x1 matrix
gap> sig(InverseMutable(ImmutableMatrix(GF(2), [[Z(2)]])));
[ true, true, [ true ], true, true ]

# scalar multiples keep the mutability of the matrix and its rows
gap> mut := function(o)
>   Assert(0, IsGF2MatrixRep(o) and ForAll(o, IsLockedRepresentationVector));
>   return Concatenation([IsMutable(o)], List(o, IsMutable));
> end;;
gap> m := ImmutableMatrix(GF(2), [[1, 1], [0, 1]] * Z(2));;
gap> mm := MutableCopyMatrix(m);; mx := MutableCopyMatrix(m);;
gap> mx[1] := Immutable(mx[1]);;
gap> List([m, mm, mx], x -> mut(Z(2) * x));
[ [ false, false, false ], [ true, true, true ], [ true, false, true ] ]
gap> List([m, mm, mx], x -> mut(x * Z(2)));
[ [ false, false, false ], [ true, true, true ], [ true, false, true ] ]
gap> List([m, mm, mx], x -> mut(0 * Z(2) * x));
[ [ false, false, false ], [ true, true, true ], [ true, false, false ] ]
gap> List([m, mm, mx], x -> Z(2) * x = x and IsZero(x * 0 * Z(2)));
[ true, true, true ]
gap> r := Z(4) * mm;;
gap> [IsPlistRep(r), r = List(mm, v -> Z(4) * v), r = mm * Z(4)];
[ true, true, true ]
gap> r := Z(2^20) * m;; [r = m * Z(2^20), r[1][1] = Z(2^20)];
[ true, true ]
gap> List([One(Z(2^20)), Zero(Z(2^20))],
>   s -> [IsGF2MatrixRep(s * m), IsGF2MatrixRep(m * s)]);
[ [ true, true ], [ true, true ] ]
gap> enum := n -> EnumeratorByFunctions(CollectionsFamily(FamilyObj(1)),
>   rec(ElementNumber := {e, i} -> i, NumberElement := {e, x} -> x,
>       Length := e -> n));;
gap> r := ExtractSubMatrix(m, enum(2), enum(1));;
gap> [IsGF2MatrixRep(r), r = m{[1, 2]}{[1]}];
[ true, true ]
gap> List([m, mm, mx], x -> mut(-x));
[ [ false, false, false ], [ true, true, true ], [ true, false, true ] ]
gap> List([m, mm, mx], x -> mut(AdditiveInverse(x)));
[ [ false, false, false ], [ false, false, false ], [ false, false, false ] ]
gap> List([m, mm, mx], x -> mut(AdditiveInverseMutable(x)));
[ [ true, true, true ], [ true, true, true ], [ true, true, true ] ]
gap> List([m, mm, mx], x -> mut(x ^ 1));
[ [ false, false, false ], [ true, true, true ], [ true, false, true ] ]
gap> List([m, mm, mx], x -> mut(ZeroSameMutability(x)));
[ [ false, false, false ], [ true, true, true ], [ true, false, false ] ]

# rows of new matrices do not inherit a stored IsZero
gap> m := ImmutableMatrix(GF(2), [[0, 0], [1, 0]] * Z(2));;
gap> IsZero(m[1]) and HasIsZero(m[1]);
true
gap> ok := x -> ForAll(x, v -> IsZero(v) = ForAll(v, IsZero));;
gap> ForAll([One(m), m ^ 0, OneMutable(m), Z(2) * MutableCopyMatrix(m),
>   -m, AdditiveInverseMutable(m), MutableCopyMatrix(m), m ^ 1], ok);
true

#
gap> STOP_TEST("vecmat.tst");
