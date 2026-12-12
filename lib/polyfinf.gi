#############################################################################
##
##  This file is part of GAP, a system for computational discrete algebra.
##  This file's authors include Frank Celler, Alexander Hulpke.
##
##  Copyright of GAP belongs to its developers, whose names are too numerous
##  to list here. Please refer to the COPYRIGHT file for details.
##
##  SPDX-License-Identifier: GPL-2.0-or-later
##
##  This file contains functions for polynomials over finite fields
##


#############################################################################
##
#F  ELEMENT_ENUMERATION_POLYFINF( <F> ) . . . . . . .  numbering of a field
##
##  Returns a bijection from [0..q-1] to the finite field <F> with q elements.
##
BindGlobal( "ELEMENT_ENUMERATION_POLYFINF", function( F )
local one, omega;

  one := One(F);
  if IsPrimeInt(Size(F)) then
    return i -> i * one;
  fi;
  omega := PrimitiveRoot(F);
  return function( i )
    if i = 0 then
      return Zero(F);
    fi;
    return omega^(i-1);
  end;
end );


#############################################################################
##
#F  EQUAL_DEGREE_FACTORS_POLYFINF( <F>, <fc>, <d> ) . . equal degree factors
##
##  <fc> is the coefficient list of a monic squarefree product of
##  irreducible polynomials of degree <d> over the finite field <F>,
##  compressed if |F| <= 256. Returns the coefficient lists of the factors.
##
##  For random u of degree less than 2d and odd q, gcd(g, u^((q^d-1)/2) - 1)
##  is a proper divisor of g with probability about 1/2; for q = 2^k the
##  trace u + u^2 + ... + u^(2^(kd-1)) takes the place of the power. The
##  random numbers come from a source of their own, so that the results do
##  not depend on, and do not change, the global random state.
##
BindGlobal( "EQUAL_DEGREE_FACTORS_POLYFINF", function( F, fc, d )
local q, one, elm, rs, todo, res, g, u, t, w, i, h;

  if Length(fc) - 1 <= d then
    return [fc];
  fi;
  q := Size(F);
  one := One(F);
  elm := ELEMENT_ENUMERATION_POLYFINF(F);
  rs := RandomSource(IsMersenneTwister, 1);
  todo := [fc];
  res := [];
  while Length(todo) > 0 do
    g := Remove(todo);
    if Length(g) - 1 <= d then
      Add(res, g);
      continue;
    fi;

    u := List([1..2*d], i -> elm(Random(rs, 0, q-1)));
    if q <= 256 and IsFFECollection(u) then
      ConvertToVectorRep(u, q);
    fi;
    ShrinkRowVector(u);
    if IsOddInt(q) then
      t := ShallowCopy(PowerModCoeffs(u, (q^d-1)/2, g));
      if Length(t) > 0 then
        t[1] := t[1] - one;
      fi;
    else
      t := u;
      w := ShallowCopy(u);
      for i in [2..Log2Int(q)*d] do
        t := ProductCoeffs(t, t);
        ReduceCoeffs(t, g);
        ShrinkRowVector(t);
        AddCoeffs(w, t);
      od;
      t := w;
    fi;
    ShrinkRowVector(t);

    h := GcdCoeffs(g, t);
    if 1 < Length(h) and Length(h) < Length(g) then
      Add(todo, h);
      g := QUOTREM_LAURPOLS_LISTS(ShallowCopy(g), h)[1];
      ShrinkRowVector(g);
    fi;
    Add(todo, g);
  od;
  return res;
end );


#############################################################################
##
#F  FROBENIUS_MATRIX_POLYFINF( <q>, <fc> )  . . . . .  matrix of u -> u^q
##
##  <fc> is the coefficient list of a monic polynomial f of degree n > 1
##  over a field with <q> elements. Row i+1 of the result is x^(q*i) modulo
##  f, padded to length n: the matrix of the Frobenius map of F[x]/(f).
##  A row is the previous one times the matrix X of the multiplication by
##  x^q. On plain lists the product skips zero entries of the row, unlike
##  the kernel's vector-matrix product; the rows for divisors of x^n - 1
##  are sparse. On compressed lists with q <= n, the previous row is
##  shifted by q and reduced instead.
##
BindGlobal( "FROBENIUS_MATRIX_POLYFINF", function( q, fc )
local n, reduce, useX, w, X, rows, i, v, j;

  n := Length(fc) - 1;
  useX := q > n or not (IsGF2VectorRep(fc) or Is8BitVectorRep(fc));

  # <w> shifted by <k> modulo f, of length n
  reduce := function( w, k )
    w := ShiftedCoeffs(w, k);
    ReduceCoeffs(w, fc);
    PadCoeffs(w, n);
    if Length(w) > n then
      w := w{[1..n]};
    fi;
    return w;
  end;

  if useX then
    w := ShallowCopy(PowerModCoeffs(ShiftedCoeffs(fc{[n+1]}, 1), q, fc));
    PadCoeffs(w, n);
    X := [w];
    for i in [2..n] do
      w := reduce(w, 1);
      Add(X, w);
    od;
    if q <= 256 then
      ConvertToMatrixRep(X, q);
    fi;
  fi;

  w := fc{[n+1]};
  PadCoeffs(w, n);
  rows := [w];
  for i in [2..n] do
    if not useX then
      w := reduce(w, q);
    elif q <= 256 then
      w := w * X;
    else
      v := ZeroMutable(w);
      for j in [1..n] do
        if not IsZero(w[j]) then
          AddRowVector(v, X[j], w[j]);
        fi;
      od;
      w := v;
    fi;
    Add(rows, w);
  od;
  return rows;
end );


#############################################################################
##
#F  BERLEKAMP_FACTORS_POLYFINF( <F>, <fc> ) . . . .  factors by Berlekamp
##
##  <fc> is the coefficient list of a monic squarefree polynomial f of
##  positive degree n over the finite field <F>, compressed if |F| <= 256.
##  Returns the coefficient lists of the monic irreducible factors of f.
##
##  The v with v^q = v modulo f form an F-algebra B isomorphic to F^r, r the
##  number of irreducible factors of f: the kernel of Q - 1 for the matrix Q
##  of the Frobenius map. Each v in B is a constant c_i modulo the i-th
##  factor, and for random v the c_i are independent and uniform. For odd
##  q, gcd(g, v^((q-1)/2) - 1) collects the factors of g with c_i a nonzero
##  square; for q = 2^k, the trace v + v^2 + ... + v^(2^(k-1)) is 0 or 1
##  modulo each factor. Either separates two factors with probability about
##  1/2. The random numbers come from a source of their own, so that the
##  results do not depend on, and do not change, the global random state.
##
BindGlobal( "BERLEKAMP_FACTORS_POLYFINF", function( F, fc )
local q, n, one, M, i, rank, pivots, cols, basis, j, v, r, elm, rs,
      rem, quo, parts, new, g, w, t, h, rest;

  q := Size(F);
  n := Length(fc) - 1;
  if n <= 1 then
    return [fc];
  fi;
  one := One(F);

  # B = { v : v (Q - 1) = 0 }, from the reduced echelon form of the
  # transposed matrix: one basis vector for each column without pivot.
  # Column 1 is zero and gives the constants, which are added separately.
  M := FROBENIUS_MATRIX_POLYFINF(q, fc);
  if q <= 256 and IsFFECollection(fc) then
    ConvertToMatrixRep(M, q);
  fi;
  M := MutableCopyMat(TransposedMat(M));
  for i in [1..n] do
    M[i,i] := M[i,i] - one;
  od;
  TriangulizeMat(M);
  rank := n;
  while rank > 0 and IsZero(M[rank]) do
    rank := rank - 1;
  od;
  r := n - rank;
  if r = 1 then
    return [fc];
  fi;
  pivots := List([1..rank], i -> PositionNonZero(M[i]));
  cols := TransposedMat(M);
  basis := [];
  for j in Difference([2..n], pivots) do
    v := ZeroMutable(cols[1]);
    v{pivots} := -cols[j]{[1..rank]};
    v[j] := one;
    Add(basis, v);
  od;
  if q <= 256 and IsFFECollection(fc) then
    ConvertToMatrixRep(basis, q);
  fi;

  rem := function( u, g )
    u := ShallowCopy(u);
    ReduceCoeffs(u, g);
    ShrinkRowVector(u);
    return u;
  end;
  quo := function( u, g )
    u := QUOTREM_LAURPOLS_LISTS(ShallowCopy(u), g)[1];
    ShrinkRowVector(u);
    return u;
  end;

  elm := ELEMENT_ENUMERATION_POLYFINF(F);
  rs := RandomSource(IsMersenneTwister, 1);

  # split the parts by random elements of B until there are r of them
  parts := [fc];
  while Length(parts) < r do
    v := List([1..r-1], i -> elm(Random(rs, 0, q-1)));
    if q <= 256 and IsFFECollection(fc) then
      ConvertToVectorRep(v, q);
    fi;
    v := v * basis;
    v[1] := elm(Random(rs, 0, q-1));
    new := [];
    for g in parts do
      w := rem(v, g);
      if Length(g) = 2 or Length(w) <= 1 then
        Add(new, g);
      elif IsOddInt(q) then
        t := ShallowCopy(PowerModCoeffs(w, (q-1)/2, g));
        t[1] := t[1] - one;
        ShrinkRowVector(t);
        h := GcdCoeffs(g, t);
        rest := quo(g, h);
        if Length(t) > 0 then
          t[1] := t[1] + 2*one;
          ShrinkRowVector(t);
        fi;
        t := GcdCoeffs(rest, t);
        Append(new, Filtered([h, t, quo(rest, t)], u -> Length(u) > 1));
      else
        t := w;
        for i in [2..Log2Int(q)] do
          t := rem(ProductCoeffs(t, t), g);
          AddCoeffs(w, t);
        od;
        ShrinkRowVector(w);
        h := GcdCoeffs(g, w);
        Append(new, Filtered([h, quo(g, h)], u -> Length(u) > 1));
      fi;
    od;
    parts := new;
  od;
  return parts;
end );


#############################################################################
##
#F  FactorsCommonDegreePol( <R>, <f>, <d> ) . . . . . . . . . . . . . factors
##
##  <f> must be a  square free product of  irreducible factors of  degree <d>
##  and leading coefficient 1.  <R>  must be a polynomial  ring over a finite
##  field of size p^k.
##
InstallGlobalFunction(FactorsCommonDegreePol,function( R, f, d )
local   c,  br,  fc,  fam,  ind,  dou;

  # if <f> has degree 0, return f
  dou:=DegreeOfLaurentPolynomial(f);
  if dou<d then
      return [];
  # if <f> has degree <d>, return irreducible <f>
  elif dou=d  then
      return [f];
  fi;

  c   := CoefficientsOfLaurentPolynomial(f);
  ind := IndeterminateNumberOfLaurentPolynomial(f);
  br  := CoefficientsRing(R);

  # if <f> has a trivial constant term signal an error
  if c[2] <> 0  then
      Error("<f> must have a non-trivial constant term");
  fi;

  fc := ShallowCopy(c[1]);
  if Size(br) <= 256 and IsFFECollection(fc) then
    ConvertToVectorRep(fc, Size(br));
  fi;
  fam := FamilyObj(One(br));
  return List(EQUAL_DEGREE_FACTORS_POLYFINF(br, fc, d),
              h -> LaurentPolynomialByCoefficients(fam, h, 0, ind));
end);


#############################################################################
##
#M  FactorsSquarefree( <R>, <f>, <opt> )  . . . . . . . . . . . . . . factors
##
##  <f> must be square free and must have  leading coefficient 1. <R> must be
##  a polynomial ring over a finite field of size q.
##
##  After the factors of degree less than d are removed from f, those of
##  degree d are the gcd of f and x^(q^d) - x. Without opt.onlydegs, this
##  is done for d up to n/256, n = deg f, and Berlekamp's algorithm splits
##  the rest. A step costs about 1/50 n of Berlekamp's algorithm, over GF(2)
##  1/10 n, which allows d up to n/64 there. The steps finish f if all its
##  factors have small degree. With opt.onlydegs, they are done for d up to
##  its maximum, so that the factors of these degrees are irreducible and
##  their product with the rest, of larger degrees, is f.
##
InstallMethod( FactorsSquarefree,"univariate polynomial over finite field",
    true, [ IsFiniteFieldPolynomialRing, IsUnivariatePolynomial, IsRecord ],0,
function( R, f, opt )
local   br,  q,  one,  ind,  c,  fc,  maxdeg,  x,  pow,  facs,  d,  w,
        g,  fam;

  br  := CoefficientsRing(R);
  ind := IndeterminateNumberOfLaurentPolynomial(f);
  c   := CoefficientsOfLaurentPolynomial(f);

  # if <f> has a trivial constant term signal an error
  if c[2] <> 0  then
      Error("<f> must have a non-trivial constant term");
  fi;

  q   := Size(br);
  one := One(br);
  fc  := ShallowCopy(c[1]);
  if q <= 256 and IsFFECollection(fc) then
    ConvertToVectorRep(fc, q);
  fi;

  if IsBound(opt.onlydegs) then
    maxdeg := Maximum(Concatenation([0], opt.onlydegs));
  else
    if q = 2 then
      maxdeg := Maximum(1, QuoInt(Length(fc) - 1, 64));
    else
      maxdeg := Maximum(1, QuoInt(Length(fc) - 1, 256));
    fi;
  fi;

  # <pow> = x^(q^d) modulo the current <fc>
  x   := ShiftedCoeffs(fc{[Length(fc)]}, 1);
  pow := x;
  facs := [];
  d := 0;
  while d < maxdeg and 2*(d+1) <= Length(fc)-1  do
    d := d + 1;
    pow := PowerModCoeffs(pow, q, fc);
    w := ShallowCopy(pow);
    AddCoeffs(w, x, -one);
    ShrinkRowVector(w);
    g := GcdCoeffs(fc, w);
    if Length(g) > 1 then
      Info(InfoPoly,3,"Factor Common Deg.",d);
      Append(facs, EQUAL_DEGREE_FACTORS_POLYFINF(br, g, d));
      fc := QUOTREM_LAURPOLS_LISTS(ShallowCopy(fc), g)[1];
      ShrinkRowVector(fc);
      pow := ShallowCopy(pow);
      ReduceCoeffs(pow, fc);
      ShrinkRowVector(pow);
    fi;
  od;

  # <fc> has no factors of degree d or less
  if 2*(d+1) <= Length(fc)-1 and not IsBound(opt.onlydegs) then
    Append(facs, BERLEKAMP_FACTORS_POLYFINF(br, fc));
  elif Length(fc) > 1 then
    Add(facs, fc);
  fi;
  fam := FamilyObj(one);
  return List(facs, h -> LaurentPolynomialByCoefficients(fam, h, 0, ind));
end );

#############################################################################
##
#F  RootsRepresentativeFFPol( <R>, <f>, <n> )
##
InstallGlobalFunction(RootsRepresentativeFFPol,function( R, f, n )
local   r,  br,  nu,  ind,  p,  d,  z,  v,  o,  i,  e;

  r   := [];
  br  := CoefficientsRing(R);
  nu  := Zero(br);
  ind := IndeterminateNumberOfLaurentPolynomial(f);

  p := Characteristic(br);
  d := DegreeOverPrimeField(br);
  f := CoefficientsOfLaurentPolynomial(f);
  v := f[2];
  f := f[1];
  if n = p then
      # the p-th root is the inverse of the Frobenius automorphism, that
      # is, the p^(d-1)-th power. This avoids computing discrete
      # logarithms, which is infeasible in large fields.
      o := p^(d-1);
      for i  in [0..(Length(f)-1)/n] do
          r[i+1] := f[i*n+1]^o;
      od;
  else
      z := PrimitiveRoot(br);
      o := p^d-1;
      for i  in [0..(Length(f)-1)/n] do
          e := f[i*n+1];
          if e = nu then
              r[i+1] := nu;
          else
              r[i+1] := z ^ ((LogFFE(e,z) / n) mod o);
          fi;
      od;
  fi;
  return LaurentPolynomialByCoefficients(
              FamilyObj(nu), r, v/n, ind );

end);


#############################################################################
##
#M  Factors( <R>, <f>  )  . . . . . . . . . . . . . .  factors of <f>
##
InstallMethod( Factors, "polynomial over a finite field",
    IsCollsElms, [ IsFiniteFieldPolynomialRing, IsUnivariatePolynomial ],0,

function(R,f)
local   cr,  opt,  irf,  i,  ind,  v,  l,  g,  k,  d,
        facs,  h,  q,  char,  r,
        gc, hc, fam, val;

  # parse the arguments
  cr := CoefficientsRing(R);

  opt:=ValueOption("factoroptions");
  PushOptions(rec(factoroptions:=rec())); # options do not hold for
                                          # subsequent factorizations
  if opt=fail then
    opt:=rec();
  fi;

  # check if we already know a factorisation
  irf := IrrFacsPol(f);
  i   := PositionProperty( irf, i -> i[1] = cr );
  if i <> fail  then
    PopOptions();
    return ShallowCopy(irf[i][2]);
  fi;

  # handle the trivial cases
  ind := IndeterminateNumberOfLaurentPolynomial(f);
  v   := CoefficientsOfLaurentPolynomial(f);
  #fam := FamilyObj(v[1][1]);

  if DegreeOfLaurentPolynomial(f) < 2
    or DegreeOfLaurentPolynomial(f)=DEGREE_ZERO_LAURPOL  then
      Add( irf, [cr,[f]] );
      PopOptions();
      return [f];

  elif Length(v[1]) = 1  then
      l:= ListWithIdenticalEntries( v[2],
              IndeterminateOfUnivariateRationalFunction( f ) );
      l[1] := l[1]*v[1][1];
      Add( irf, [cr,l] );
      PopOptions();
      return l;
  fi;

  # make the polynomial normed, remember the leading coefficient for later
  l:=LeadingCoefficient(f);
  #g   := StandardAssociate(R,f);
  #l   := Quotient(f,g);

  v   := CoefficientsOfLaurentPolynomial(f);
  if v[2]=0 then
    k:=1/l*f;
  else
    k:=LaurentPolynomialByExtRepNC( FamilyObj(f), 1/l*v[1],0, ind );
  fi;
  v   := v[2];

  # compute the derivative
  d := Derivative(k);

  # if the derivative is nonzero then $k / Gcd(k,d)$ is squarefree
  if not IsZero(d)  then

    # compute the gcd of <k> and the derivative <d>
    g := GcdOp( k, d );
    if DegreeOfLaurentPolynomial(g)>0 then

      # factor the squarefree quotient and the remainder
      facs := FactorsSquarefree( R, Quotient(k,g), opt );
    else
      facs := FactorsSquarefree( R, k, opt );
    fi;

    if not (IsBound(opt.onlydegs) or IsBound(opt.stopdegs)) then
      # tell the factors they are factors
      for h in facs  do
        StoreFactorsPol(cr,h,[h]);
      od;
    fi;

    if DegreeOfLaurentPolynomial(g)>0 then
      # Above w computed a square free factorization of k/g = k/k' in facs.
      # Now determine how often each factor h in facs divides g, by repeatedly
      # dividing g by h.
      #
      # The code for this is basically equivalent to the commented out code
      # snippet below; however, it avoids converting coefficient lists to
      # polynomials and back again during each loop iteration. This has a
      # significant performance effect if the polynomial is divided by a
      # larger power of a given divisor polynomial.
      #
      # for h in ShallowCopy(facs)  do
      #   q := Quotient( g, h );
      #   while q <> fail  do
      #     Add( facs, h );
      #     g := q;
      #     q := Quotient( g, h );
      #   od;
      # od;

      # convert g to coefficients list
      fam := FamilyObj( g );
      gc := CoefficientsOfLaurentPolynomial( g );
      if gc[2] > 0 then
        gc := ShiftedCoeffs(gc[1],gc[2]);
      else
        # the call to ShallowCopy below is necessary to ensure gc is mutable,
        # so that QUOTREM_LAURPOLS_LISTS can modify it
        gc := ShallowCopy(gc[1]);
      fi;

      # perform repeated divisions by the factors in facs
      for h in ShallowCopy(facs)  do
        # convert h to coefficients list
        hc := CoefficientsOfLaurentPolynomial(h);
        if hc[2] > 0 then
          hc := ShiftedCoeffs(hc[1], hc[2]);
        else
          # calling ShallowCopy here is not necessary, but results in a
          # considerable speed boost
          hc := ShallowCopy(hc[1]);
        fi;

        # divide g by h as long as there is no remainder
        while true do
          # perform the actual division; since QUOTREM_LAURPOLS_LISTS modifies
          # its first argument, we pass a copy of gc in; this is necessary to
          # correctly handle the final iteration, in which division by h fails
          q := QUOTREM_LAURPOLS_LISTS( ShallowCopy(gc), hc );
          if not IsZero( q[2] ) then break; fi;
          Add( facs, h );
          gc := q[1];
        od;
      od;

      # convert coefficients list back into a polynomial
      val := RemoveOuterCoeffs( gc, fam!.zeroCoefficient );
      g := LaurentPolynomialByExtRepNC( fam, gc, val, ind );

    fi;
    if 0=DegreeOfLaurentPolynomial(g) then
      if not IsOne(g) then
        facs[1]:=facs[1]*g;
      fi;
    else
#T how shall this ever happen?
      Append( facs, Factors(R,g:factoroptions:=opt) );
    fi;

  # otherwise <k> is the <p>-th power of another polynomial <r>
  else

    # compute the <p>-th root of <f>
    char := Characteristic(cr);
    r    := RootsRepresentativeFFPol( R, k, char );

    # factor this polynomial
    h := Factors( R, r: factoroptions:=opt );

    # each factor appears <p> times in <k>
    facs := [];
    for i  in [ 1 .. char ]  do
      Append( facs, h );
    od;

  fi;

  # Sort the factorization
  Sort(facs);
  if v>0 then
    ind := IndeterminateOfUnivariateRationalFunction(f);
    facs:=Concatenation(List( [ 1 .. v ], x -> ind ),facs );
  fi;

  # return the factorization and store it
  if not IsOne(l) then
    facs[1] := facs[1]*l;
  fi;
  if not (IsBound(opt.onlydegs) or IsBound(opt.stopdegs))  then
    StoreFactorsPol(cr,f,facs);
  fi;
  Assert(2,Product(facs)=f);
  PopOptions();
  return facs;

end);

#############################################################################
##
#F  ProductPP( <l>, <r> ) . . . . . . . . . . . . product of two prime powers
##
BindGlobal("ProductPP",function( l, r )
    local   res, p1, p2, ps, p, i, n;

    if IsEmpty(l)  then
        return r;
    elif IsEmpty(r)  then
        return l;
    fi;
    res := [];
    p1  := l{ 2 * [ 1 .. Length( l ) / 2 ] - 1 };
    p2  := r{ 2 * [ 1 .. Length( r ) / 2 ] - 1 };
    ps  := Set( Union( p1, p2 ) );
    for p  in ps  do
        n := 0;
        Add( res, p );
        i := Position( p1, p );
        if i <> fail   then
            n := l[ 2*i ];
        fi;
        i := Position( p2, p );
        if i <> fail  then
            n := n + r[ 2*i ];
        fi;
        Add( res, n );
    od;
    return res;

end);


#############################################################################
##
#F  LcmPP( <l>, <r> ) . . . . . . . . . . . . lcm of prime powers <l> and <r>
##
BindGlobal("LcmPP",function( l, r )
    local   res, p1, p2, ps, p, i, n;

    if l = []  then
        return r;
    elif r = []  then
        return l;
    fi;
    res := [];
    p1  := l{ 2 * [ 1 .. Length( l ) / 2 ] - 1 };
    p2  := r{ 2 * [ 1 .. Length( r ) / 2 ] - 1 };
    ps  := Set( Union( p1, p2 ) );
    for p  in ps  do
        n := 0;
        Add( res, p );
        i := Position( p1, p );
        if i <> false   then
            n := l[ 2*i ];
        fi;
        i := Position( p2, p );
        if i <> false and n < r[ 2*i ]  then
            n := r[ 2*i ];
        fi;
        Add( res, n );
    od;
    return res;

end);


#############################################################################
##
#F  FFPPowerModCheck(<g>, <pp>, <f> ) . . . . . . . . . . . . . . local
##
BindGlobal("FFPPowerModCheck",function( g, pp, f )
local   qq,  i;

  qq := [];
  for i  in [ 1 .. Length(pp)/2 ]  do
      Add( qq, pp[2*i-1] );
      Add( qq, pp[2*i] );
      g := PowerMod( g, pp[2*i-1] ^ pp[2*i], f );
      if DegreeOfLaurentPolynomial(g) = 0  then
          return [ g, qq ];
      fi;
  od;
  return [ g, qq ];

end);


#############################################################################
##
#F  OrderKnownDividendList( <l>, <pp> ) . . . . . . . . . . . . . . . . local
##
##  Computes  an  integer  n  such  that  OnSets( <l>, n ) contains  only one
##  element e.  <pp> must be a list of prime powers of an integer d such that
##  n divides d. The functions returns the integer n and the element e.
##
InstallGlobalFunction(OrderKnownDividendList,function( l, pp )
local   pp1,        # first half of <pp>
        pp2,        # second half of <pp>
        a,          # half exponent of first prime power
        k,          # power of <l>
        o,  o1,     # computed order of <k>
        i;          # loop

  # if <pp> contains no element return order 1
  if Length(pp) = 0  then
      return [ 1, l[1] ];

  # if <l> contains only one element return order 1
  elif Length(l) = 1  then
      return [ 1, l[1] ];

  # if the dividend is a prime return
  elif Length(pp) = 2 and pp[2] = 1  then
      return [ pp[1], l[1]^pp[1] ];

  # if the dividend is a prime power divide and conquer
  elif Length(pp) = 2  then
      pp := ShallowCopy(pp);
      a  := QuoInt( pp[2], 2 );
      k  := OnSets( l, pp[1]^a );

      # if <k> is trivial try smaller dividend
      if Length(k) = 1  then
          pp[2] := a;
          return OrderKnownDividendList( l, pp );

      # otherwise try to find order of <h>
      else
          pp[2] := pp[2] - a;
          o := OrderKnownDividendList( k, pp );
          return [ pp[1]^a*o[1], o[2] ];
      fi;

  # split different primes into two parts
  else
      a   := 2 * QuoInt( Length(pp), 4 );
      pp1 := pp{[ 1 .. a ]};
      pp2 := pp{[ a+1 .. Length(pp) ]};

      # compute the order of <l>^<pp1>
      k := l;
      for i  in [ 1 .. Length(pp2)/2 ]  do
          k := OnSets( k, pp2[2*i-1]^pp2[2*i] );
      od;
      o1 := OrderKnownDividendList( k, pp1 );

      # compute the order of <l>^<o1> and return
      o := OrderKnownDividendList( OnSets( l, o1[1] ), pp2 );
      return [ o1[1]*o[1], o[2] ];
  fi;

end);


#############################################################################
##
#F  FFPOrderKnownDividend( <R>, <g>, <f>, <pp> )  . . . . . . . . . . . local
##
##  Computes an integer n such that <g>^n = const  mod <f> where <g>  and <f>
##  are polynomials in <R> and <pp> is list  of prime powers of  an integer d
##  such that n divides  d.   The  functions  returns  the integer n  and the
##  element const.
##
InstallGlobalFunction(FFPOrderKnownDividend,function ( R, g, f, pp )
local   l,  a,  h,  n1,  pp1,  pp2,  k,  o,  q;

  #Info( InfoPoly, 3, "FFPOrderKnownDividend started with:" );
  #Info( InfoPoly, 3, "  <g>  = ", g );
  #Info( InfoPoly, 3, "  <f>  = ", f );
  #Info( InfoPoly, 3, "  <pp> = ", pp );

  # if <g> is constant return order 1
  if 0 = DegreeOfLaurentPolynomial(g)  then
      #Info( InfoPoly, 3, "  <g> is constant" );
      l := CoefficientsOfUnivariatePolynomial(g);
      l := [ 1, l[1] ];
      #Info( InfoPoly, 3, "FFPOrderKnownDividend returns ", l );
      return l;

  # if the dividend is a prime, we must compute g^pp[1] to get the constant
  elif Length(pp) = 2 and pp[2] = 1  then
      k := PowerMod( g, pp[1], f );
      l := CoefficientsOfUnivariatePolynomial(k);
      l := [ pp[1], l[1] ];
      #Info( InfoPoly, 3, "FFPOrderKnownDividend returns ", l );
      return l;

  # if the dividend is a prime power find the necessary power
  elif Length(pp) = 2  then
      #Info( InfoPoly, 3, "prime power, divide and conquer" );
      pp := ShallowCopy( pp );
      a  := QuoInt( pp[2], 2 );
      q  := pp[1] ^ a;
      h  := PowerMod( g, q, f );

      # if <h> is constant try again with smaller dividend
      if 0 = DegreeOfLaurentPolynomial(h)  then
          pp[2] := a;
          o := FFPOrderKnownDividend( R, g, f, pp );
      else
          pp[2] := pp[2] - a;
          l := FFPOrderKnownDividend( R, h, f, pp );
          o := [ q*l[1], l[2] ];
      fi;
      #Info( InfoPoly, 3, "FFPOrderKnownDividend returns ", o );
      return o;

  # split different primes.
  else

    # divide primes
    #Info( InfoPoly, 3, "  ", Length(pp)/2, " different primes" );
    n1  := QuoInt( Length(pp), 4 );
    pp1 := pp{[ n1*2+1 .. Length(pp) ]};
    pp2 := pp{[ 1 .. n1*2 ]};
    #Info( InfoPoly, 3, "    <pp1> = ", pp1 );
    #Info( InfoPoly, 3, "    <pp2> = ", pp2 );

      # raise <g> to the power <pp2>
      k   := FFPPowerModCheck( g, pp2, f );
      pp2 := k[2];
      k   := k[1];

      # compute order for <pp1>
      o := FFPOrderKnownDividend( R, k, f, pp1 );

      # compute order for <pp2>
      k := PowerMod( g, o[1], f );
      l := FFPOrderKnownDividend( R, k, f, pp2 );
      o := [ o[1]*l[1], l[2] ];
      #Info( InfoPoly, 3, "FFPOrderKnownDividend returns ", o );
      return o;
  fi;

end);


#############################################################################
##
#F  FFPUpperBoundOrder( <R>, <f> )  . . . . . . . . . . . . . . . . . . local
##
##  Computes the  irreducible factors f_i  of a polynomial  <f>  over a field
##  with  p^n  elements. It returns a list l of quadruples (f_i,a_i,pp_i,pb_i) such
##  that the p-part  of x  mod  f_i is p^a_i and  the p'-part divides d_i for
##  which the prime powers pp_i and not-yet-prime powers pb_i (in case
##  factorization fails) are given.
##
BindGlobal("FFPUpperBoundOrder",function( R, f )
local   fs,  F,  L,  phi,  B,  i,  d,  pp,  a,  deg,t,pb;

  # factorize <f> into irreducible factors
  fs := Collected( Factors( R, f ) );

  # get the field over which the polynomials are written
  F := CoefficientsRing(R);

  # <phi>(m) gives ( minpol of 1^(1/m) )( F.char )
  # cache values
  if not IsBound(F!.FFPUBOVAL) then
    F!.FFPUBOVAL:=[ [PrimePowersInt( Characteristic(F)-1 ),[]] ];
  fi;

  L:=F!.FFPUBOVAL;
  phi := function( m )
      local x, pp, a, good,bad, d, i,primes;
      if not IsBound( L[m] )  then
          bad:=[];
          x := Characteristic(F)^m-1;
          primes:=PrimeDivisors(x); # use the Cunningham tables, and then store the prime
          # factors such that they end up cached below. In fact, since we
          # only divide off some known primes, this factorization really
          # shouldn't be harder than the one below.
          for d  in Difference( DivisorsInt( m ), [m] )  do
              pp := phi( d );
              if Length(pp[2])>0 then
                bad:=ProductPP(pp[2],bad);
              fi;
              pp:=pp[1]; # nothing bad can happen here as d is small
              for i  in [ 1 .. Length(pp)/2 ]  do
                  x := x / pp[2*i-1]^pp[2*i];
              od;
          od;
          a := PrimePowersInt( x:quiet );
          good:=[];
          for i in [1,3..Length(a)-1] do
            if a[i] in primes # we assume that the factorization above really gave
              # prime factors.
              or IsPrimeInt(a[i]) then
              Add(good,a[i]);
              Add(good,a[i+1]);
            else
              Add(bad,a[i]);
              Add(bad,a[i+1]);
            fi;
          od;
          good:=[good,bad];
          if Length(good[1])<Length(a) then
            Info(InfoWarning,1,"disregarded nonfactorable",bad);
          else
            L[m]:=good;
          fi;
      else
        good:=L[m];
      fi;
      return good;
  end;

  # compute a_i and pp_i
  B := [];
  for i  in [ 1 .. Length(fs) ]  do

      # p-part is p^Roof(Log_p(e_i)) where e_i is the multiplicity of f_i
      a := 0;
      if fs[i][2] > 1  then
          a := 1+LogInt(fs[i][2]-1,Characteristic(F));
      fi;

      # p'-part: (p^n)^d_i-1/(p^n-1) where d_i is the degree of f_i
      d   := DegreeOfLaurentPolynomial(fs[i][1]);
      pp  := [];
      pb:=[];
      deg := DegreeOverPrimeField(F);
      for f  in DivisorsInt( d*deg )  do
          if deg mod f <> 0  then
              t:=phi(f);
              pp := ProductPP( t[1], pp );
              pb := ProductPP( t[2], pb );
          fi;
      od;

      # add <a> and <pp> to <B>
      Add( B, [fs[i][1],a,pp,pb] );
  od;

  # OK, that's it
  return B;

end);


#############################################################################
##
#M  ProjectiveOrder( <f> )  . . . . . . . . . . . . . projective order of <f>
##
##  Return an  integer n  and a finite field element  const  such that x^n  =
##  const mod <f>.
##
InstallOtherMethod( ProjectiveOrder,
    "divide and conquer for univariate polynomials", true,
    [ IsUnivariatePolynomial ],0,
function( f )
local   v,  R,  U,  x,  O,  n,  g,  q,  o,  bas;

  # <f> must not be divisible by x.
  v := CoefficientsOfLaurentPolynomial(f);
  if 0 < v[2]  then
      Error( "<f> must have a non zero constant term" );
  fi;

  # if degree is zero, return
  if 0 = DegreeOfLaurentPolynomial(f)  then
      return [ 1, v[1][1] ];
  fi;

  # use 'UpperBoundOrder' to split <f> into irreducibles
  #R := DefaultRing(f);
  R:=PolynomialRing(
        DefaultField(CoefficientsOfUnivariateLaurentPolynomial(f)[1]),
       [IndeterminateNumberOfLaurentPolynomial(f)]);
  U := FFPUpperBoundOrder( R, f );

  # run through the irreducibles and compute their order
  x := IndeterminateOfUnivariateRationalFunction(f);
  O := [];
  n := 1;
  for g  in U  do
      if Length(g[3])=0 and Length(g[4])>0 then
        # in this case `FFPOrderKnownDividend' might run in an infinite
        # recursion.
        Error("cannot compute order due to limits in the integer factorization!");
      fi;
      #o := FFPOrderKnownDividend(R,EuclideanRemainder(R,x,g[1]),g[1],g[3]);
      bas:=QuotRemLaurpols(x,g[1],2);
      o := FFPOrderKnownDividend(R,bas,g[1],g[3]);
      if Length(g[4])>0 then
        q:=DegreeOfLaurentPolynomial(PowerMod(bas,o[1],g[1]));
        if not(q=0 or q=DEGREE_ZERO_LAURPOL) then
          # in fact x^o[1] is not congruent to a constant -- we really need the
          # primes.
          Error("cannot compute order due to limits in the integer factorization!");
        fi;
      fi;
      q := Characteristic(CoefficientsRing(R))^g[2];
      n := LcmInt( n, o[1]*q );
      Add( O, [ o[1]*q, o[2]^q ] );
  od;

  # try to get the same constant in each block
  U := [];
  q := Size( CoefficientsRing(R) ) - 1;
  for g  in O  do
      AddSet( U, g[2]^((n/g[1]) mod q) );
  od;

  # return the order <n> times the order of <U>
  o := OrderKnownDividendList( U, PrimePowersInt(q) );
  return [ n*o[1], o[2] ];

end );

RedispatchOnCondition(ProjectiveOrder,true,
  [IsRationalFunction],[IsUnivariatePolynomial],0);

#############################################################################
##
#M  SplittingField( <f> )
##
InstallMethod( SplittingField,"finite field polynomials",true,
    [ IsUnivariatePolynomial ],0,
function( f )
local c,b,l;
  if Characteristic(f)=0 then
    TryNextMethod();
  fi;
  c:=CoefficientsOfUnivariatePolynomial(f);
  if Length(c)=0 then
    return GF(Characteristic(f));
  fi;
  b:=DefaultField(c);
  l:=List(Factors(PolynomialRing(b),f),DegreeOfLaurentPolynomial);
  l:=Filtered(l,i->i>0); # lcm otherwise returns 0
  if IsEmpty(l) then
    # nonzero constant polynomial, its splitting field is the field of
    # its coefficient
    l:=1;
  else
    l:=Lcm(l);
  fi;
  return GF(Characteristic(f)^(l*DegreeOverPrimeField(b)));
end);

#############################################################################
##
#M  Resultant( <f>, <g>, <ind> )  . . . . . . . . . . . . over a finite field
##
##  Euclid on the coefficient lists: for f of degree m and g of degree n > 0
##  with leading coefficient b, and r = f mod g, the resultant of f and g is
##  (-1)^(mn) b^(m - deg r) times that of g and r.
##
InstallMethod( Resultant, "univariate polynomials over a finite field",
    IsFamFamX, [ IsUnivariatePolynomial, IsUnivariatePolynomial, IsPosInt ],
    0,
function( f, g, ind )
local one, fc, gc, l, res, m, n, r;

  one := FamilyObj(f)!.oneCoefficient;
  if not IsFFE(one)
     or ( DegreeOfLaurentPolynomial(f) > 0 and
          IndeterminateNumberOfUnivariateRationalFunction(f) <> ind )
     or ( DegreeOfLaurentPolynomial(g) > 0 and
          IndeterminateNumberOfUnivariateRationalFunction(g) <> ind ) then
    TryNextMethod();
  fi;

  fc := CoefficientsOfUnivariatePolynomial(f);
  gc := CoefficientsOfUnivariatePolynomial(g);
  if Length(fc) = 0 or Length(gc) = 0 then
    return Zero(one);
  fi;
  l := COPY_TO_COMMON_FIELD([fc, gc]);
  fc := l[1];
  gc := l[2];

  res := one;
  while Length(gc) > 1 do
    m := Length(fc) - 1;
    n := Length(gc) - 1;
    r := ShallowCopy(fc);
    ReduceCoeffs(r, gc);
    ShrinkRowVector(r);
    if Length(r) = 0 then
      return Zero(one);
    fi;
    res := res * gc[n+1]^(m - Length(r) + 1);
    if IsOddInt(m*n) then
      res := -res;
    fi;
    fc := gc;
    gc := r;
  od;
  return res * gc[1]^(Length(fc) - 1);
end );
