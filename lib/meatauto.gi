#############################################################################
##
##  This file is part of GAP, a system for computational discrete algebra.
##  This file's authors include Michael Smith, Alexander Hulpke.
##
##  Copyright of GAP belongs to its developers, whose names are too numerous
##  to list here. Please refer to the COPYRIGHT file for details.
##
##  SPDX-License-Identifier: GPL-2.0-or-later
##
##  This file contains meataxe type routines to compute module homomorphisms
##  for modules that are not necessarily irreducible. They are mainly a
##  conversion of the module routines in the GAP3 package `autag' by the
##  first author.
##

InstallGlobalFunction(TestModulesFitTogether,function(m1,m2);
  if m1.field<>m2.field then
    Error("different fields");
  fi;
  if Length(m1.generators)<>Length(m2.generators) then
    Error("generators are different lengths");
  fi;
end);

# basis for homomorphism space, efficient only for small dimensions
BindGlobal("SmalldimHomomorphismsModules",function(m1,m2)
local f, d1, d2, e, z, g1, g2, r, b, n, a, gp, i, j, k;
  f:=m1.field;
  d1:=m1.dimension;
  d2:=m2.dimension;
  e:=[];
  z:=ListWithIdenticalEntries(d1*d2,Zero(f));
  z:=ImmutableVector(f,z);
  for gp in [1..Length(m1.generators)] do
    g1:=m1.generators[gp];
    g2:=m2.generators[gp];
    for i in [1..d1] do
      for j in [1..d2] do
        # calculate equation for i-th row, j-th column
        r:=ShallowCopy(z);
        # the entry in g*hom is the i-th row of g with the variables in the
        # j-th column
        for k in [1..d1] do
          b:=(k-1)*d2+j;
          r[b]:=r[b]+g1[i][k];
        od;
        # the entry in hom*g is the variables in the i-th row of hom with the
        # j-th column of g
        for k in [1..d2] do
          b:=(i-1)*d2+k;
          r[b]:=r[b]-g2[k][j];
        od;
        Add(e,r);
      od;
    od;
  od;
  n:=NullspaceMat(TransposedMat(e));
  b:=[];
  for i in n do
    # convert back to d1 x d2 matrix
    a:=[];
    for j in [1..d1] do
      Add(a,i{[(j-1)*d2+1..(j-1)*d2+d2]});
    od;
    a:=ImmutableMatrix(f,a);
    Add(b,a);
  od;
  return b;
end);


# <base> is a list of vectors over the field <F> in semi-echelon form with
# pivot positions <piv>: <base>[i] has the entry 1 at <piv>[i], and the
# later vectors have 0 there. Subtracts from the mutable vector <v>, in
# place, the combination of <base> that makes its entries at <piv> zero,
# and returns the coefficients of that combination.
BindGlobal("SMTX_SiftVector", function(base, piv, v, F)
local coeffs, z, i;
  coeffs:=ListWithIdenticalEntries(Length(base), Zero(F));
  for i in [1..Length(base)] do
    z:=v[piv[i]];
    if not IsZero(z) then
      AddVector(v, base[i], -z);
      coeffs[i]:=z;
    fi;
  od;
  ConvertToVectorRep(coeffs, F);
  return coeffs;
end);

# <c> = [c_0, ..., c_{d-1}, 1] is the coefficient list of a monic
# polynomial f of degree d >= 1, <A> a square matrix, and <v> a row vector
# or One(<A>). Returns <v>*f(A), which for <v> = One(<A>) is the matrix
# f(A). Horner's rule makes this d products with <A>, which are
# vector-matrix products if <v> is a vector.
BindGlobal("SMTX_ValuePol", function(c, A, v)
local d, w, i;
  d:=Length(c) - 1;
  if IsMatrix(v) then
    w:=A + c[d] * v;
  else
    w:=v * A + c[d] * v;
  fi;
  for i in [d-1, d-2 .. 1] do
    w:=w * A + c[i] * v;
  od;
  return w;
end);

# <R> is a univariate polynomial ring over a finite field with q elements,
# <chi> a monic polynomial in <R> of positive degree, and <maxdeg> a
# positive integer. Returns the list of the monic irreducible factors of
# <chi> of least degree d if d <= <maxdeg>, else fail. For d = 1, 2, ...,
# the product of the irreducible factors of degree d is the gcd of <chi>
# and x^(q^d) - x, as <chi> has no factors of smaller degree; we stop at
# the first d with a factor.
BindGlobal("SMTX_FactorsLeastDegree", function(R, chi, maxdeg)
local x, pow, d, g;
  x:=IndeterminatesOfPolynomialRing(R)[1];
  if IsZero(CoefficientsOfUnivariatePolynomial(chi)[1]) then
    return [x];
  fi;
  pow:=x;
  for d in [1..maxdeg] do
    if 2*d > DegreeOfLaurentPolynomial(chi) then
      return [chi];
    fi;
    # the product of the irreducible factors of degree d
    pow:=PowerMod(pow, Size(CoefficientsRing(R)), chi);
    g:=Gcd(R, chi, pow - x);
    if DegreeOfLaurentPolynomial(g) > 0 then
      return FactorsCommonDegreePol(R, g, d);
    fi;
  od;
  return fail;
end);

BindGlobal("SpinHomFindVector",function (r, homs)
local V, W, U, echu, F, nv, nw, zero, k, g1, g2, A, c, m, i, j, nonpiv, Q,
      fac, B, piv, N, y, v0, coeffs, t, pre, res, x, a, rel, imgs;

# <r> is a record with the G-modules <r>.V and <r>.W and a submodule U of
# V, given by the list <r>.U of basis vectors in semi-echelon form with
# pivot positions <r>.echu; we store further data in <r> for later calls.
# <homs> is a basis of Hom(U,W), each element given as the list of its
# images of the vectors in <r>.U.
#
# Returns [v0, rel, imgs] for a vector v0 of V outside U, zero at the
# pivots of U. Let U' be the submodule generated by U and v0. The
# restriction of each hom on U' to the span of U and v0 is a linear
# combination of these candidates:
#   - for i <= m, the hom rel[i] * <homs> on U, extended by v0 -> imgs[i];
#     if rel = fail, it is <homs>[i] instead, and m = Length(<homs>),
#     otherwise m = Length(rel);
#   - for i > m, the map that vanishes on U and sends v0 to imgs[i].
#
# We take a group algebra element B with u0 = v0*B in U. A hom phi on U'
# satisfies phi(v0)*B = phi(u0), and phi(u0) depends only on the
# restriction psi of phi to U. So psi(u0) lies in the image of B on W,
# which restricts psi to the combinations rel of <homs>, and phi(v0) is a
# solution w of w*B = psi(u0), unique up to the nullspace of B on W.

  V:=r.V;    nv:=V.dimension;
  W:=r.W;    nw:=W.dimension;
  U:=r.U;    echu:=r.echu;
  F:=V.field;
  zero:=Zero(F);

  # B = f(A) for a random element A of the group algebra, kept for later
  # calls, and an irreducible factor f of least degree of the
  # characteristic polynomial of A on V/U. Then B is singular on V/U, so
  # some v0 outside U has v0*B in U. As in the MeatAxe, we try a new A
  # rather than use a factor of large degree, and allow twice the degree
  # for each new A.
  if not IsBound(r.mats) then
    # pairs of matrices of group algebra elements, on V and W
    r.mats:=List([1..Length(V.generators)],
                 i -> [V.generators[i], W.generators[i]]);
    r.R:=PolynomialRing(F);
    r.A:=fail;
    r.maxdeg:=2;
  fi;

  nonpiv:=Difference([1..nv], echu);
  repeat
    if r.A = fail then
      # extend the list of group algebra elements by products of two of
      # them: ten before the first A, one before each later A
      for i in [1..Maximum(1, Length(V.generators) + 10 - Length(r.mats))] do
        k:=Length(r.mats);
        g1:=Random(1, k);
        g2:=g1;
        while g2 = g1 and k > 1 do
          g2:=Random(1, k);
        od;
        Add(r.mats, [r.mats[g1][1]*r.mats[g2][1],
                     r.mats[g1][2]*r.mats[g2][2]]);
      od;
      A:=[Zero(r.mats[1][1]), Zero(r.mats[1][2])];
      for m in r.mats do
        c:=Random(F);
        if not IsZero(c) then
          A:=[A[1] + c*m[1], A[2] + c*m[2]];
        fi;
      od;
      r.A:=A;
      r.B:=[];
      r.maxdeg:=2 * r.maxdeg;
    fi;

    # Q is the matrix of A on V/U, with respect to the unit vectors at the
    # positions that are not pivots of U; they span a complement of U
    Q:=List(nonpiv, function(j)
      local x;
      x:=ShallowCopy(r.A[1][j]);
      SMTX_SiftVector(U, echu, x, F);
      return x{nonpiv};
    end);
    Q:=ImmutableMatrix(F, Q);

    # f = x if A is singular on V/U, as often over small fields; this
    # spares the characteristic polynomial
    N:=NullspaceMat(Q);
    if Length(N) > 0 then
      fac:=[IndeterminatesOfPolynomialRing(r.R)[1]];
    else
      fac:=SMTX_FactorsLeastDegree(r.R,
               CharacteristicPolynomialMatrixNC(F, Q, 1), r.maxdeg);
      if fac = fail then
        Info(InfoMtxHom,2,"no factor of degree at most ", r.maxdeg);
        r.A:=fail;
      fi;
    fi;
  until fac <> fail;

  # B is the matrix f(A) on W in semi-echelon form with transformation;
  # r.B keeps one for each factor f used with the current A. Its relations
  # are a basis of the nullspace of f(A) on W.
  fac:=List(fac, CoefficientsOfUnivariatePolynomial);
  B:=First(r.B, b -> b.c in fac);
  if B = fail then
    c:=fac[1];
    B:=ShallowCopy(SemiEchelonMatTransformation(
           ImmutableMatrix(F, SMTX_ValuePol(c, r.A[2], One(r.A[2])))));
    piv:=[];
    for j in [1..nw] do
      if B.heads[j] > 0 then
        piv[B.heads[j]]:=j;
      fi;
    od;
    B.piv:=piv;
    B.c:=c;
    Add(r.B, B);
  fi;
  c:=B.c;

  # for f = x, N is the nullspace of Q from above
  if c <> [zero, One(F)] then
    N:=NullspaceMat(SMTX_ValuePol(c, Q, One(Q)));
  fi;
  Info(InfoMtxHom,2,"factor of degree ", Length(c) - 1,
       ", kernel of dimension ", Length(N), " on V/U and ",
       Length(B.relations), " on W");

  # v0 is a random vector of the nullspace of f(A) on V/U, with zeros at
  # the pivots of U
  y:=Sum(N, n -> Random(F) * n);
  if IsZero(y) then
    y:=N[1];
  fi;
  v0:=ListWithIdenticalEntries(nv, zero);
  v0{nonpiv}:=y;
  v0:=ImmutableVector(F, v0);

  # t[i] is the image under <homs>[i] of u0 = v0*f(A), which lies in U
  if Length(homs) > 0 then
    x:=ShallowCopy(SMTX_ValuePol(c, r.A[1], v0));
    coeffs:=SMTX_SiftVector(U, echu, x, F);
    t:=List(homs, h -> coeffs * h);
  else
    t:=[];
  fi;

  # t[i] = pre[i]*f(A) + res[i] on W, where res[i] = 0 if and only if
  # t[i] lies in the image of f(A)
  pre:=[];
  res:=[];
  for x in t do
    x:=ShallowCopy(x);
    a:=SMTX_SiftVector(B.vectors, B.piv, x, F);
    if Length(a) = 0 then
      Add(pre, ZeroMutable(x));
    else
      Add(pre, a * B.coeffs);
    fi;
    Add(res, x);
  od;

  # the combinations a of <homs> with a*res = 0 send u0 into the image of
  # f(A), and v0 to a*pre
  if ForAll(res, IsZero) then
    rel:=fail;
    imgs:=pre;
  else
    ConvertToMatrixRep(res, F);
    rel:=SemiEchelonMatTransformation(res).relations;
    imgs:=List(rel, b -> b * pre);
  fi;
  return [v0, rel, Concatenation(imgs, B.relations)];

end);

# compute a semi-echelonised basis for a matrix algebra
# If a linearly dependent set of elements is supplied, this
# routine will trim it down to a basis.
BindGlobal("SMTX_EcheloniseMats",function (gens, F)
local n, m, zero, ech, k, i, j, l, entry;

  if Length(gens) = 0 then
    return [ [], [] ];
  fi;
  # copy the list to avoid destroying the original list
  gens:=List(gens, MutableCopyMatrix);

  n:=NrRows(gens[1]);
  m:=NrCols(gens[1]);
  zero:=Zero(F);

  ech:=[];
  k:=1;

  while k <= Length(gens) do
    for i in [1..n] do
      j:=PositionNonZero(gens[k][i]);
      if j <= m then
        break;
      fi;
    od;

    if j <= m then

      # Now basis element k will have echelonisation index [i,j]
      Add(ech, [i,j]);

      # First normalise the [i,j] position to 1
      entry := gens[k][i,j];
      if not IsOne(entry) then
        MultMatrix(gens[k], 1/entry);
      fi;

      # Now zero position [i,j] in all further generators
      for l in [k+1..Length(gens)] do
        if (gens[l][i,j] <> zero) then
          AddMatrix(gens[l], gens[k], -gens[l][i,j]);
        fi;
      od;
      k:=k + 1;
    else
      # no non-zero element found, delete from list
      Remove(gens, k);
    fi;
  od;
  return [List(gens,i->ImmutableMatrix(F,i)), ech];
end);

# <cand> is a list of candidate homomorphisms into W, each a list of r
# vectors in W: its images of the same r basis vectors. <rel> is a list of
# coefficient vectors, each of length Length(<cand>). For each a in <rel>,
# this returns the candidate whose l-th image is
#   Sum([1 .. Length(<cand>)], j -> a[j] * <cand>[j][l]).
# The vectors in <rel> come from SemiEchelonMatTransformation and have few
# nonzero entries, so only those terms are added.
BindGlobal("SMTX_CombineCandidates", function(cand, rel, F)
local res, z, img, pos, l;

  res:=[];
  for z in rel do
    img:=List(cand[1], ZeroMutable);
    pos:=PositionNonZero(z);
    while pos <= Length(z) do
      for l in [1..Length(img)] do
        AddVector(img[l], cand[pos][l], z[pos]);
      od;
      pos:=PositionNonZero(z, pos);
    od;
    Add(res, img);
  od;
  return res;
end);

# The SpinHom routine in this file was written during August 1996. The
# basic idea comes from a discussion I had with Charles Leedham-Green early
# in 1995. He gave me a rough sketch of the algorithm that he and John
# Cannon developed for Magma. Some details were missing, and this is my
# attempt at filling in some of them.
#
# Many improvements were made on my earlier version, in large part due to a
# discussion I had with Alice Niemeyer in early 1996. She relayed to me
# some comments of Klaus Lux on my earlier version. This is a combination
# of the suggestions of Klaus and Alice and my own ideas.
#
# Note: This provides an enormous speed-up on the default GAP routine,
# and on my own naive intertwining routine, especially when the module is
# large enough and/or it is irreducible. However, this routine is nowhere
# near as good as the Magma algorithm, and I do not know how to improve it.
#
# The code is heavily commented, and I appreciate suggestions on how to
# improve it (particularly bits of code).
BindGlobal("SpinHom",function (V, W)
local nv, nw, F, zero, zeroW, gV, gW, k, U, echu, homs, work, ans, r,
      x, pos, z, cand, img, i, j, l, y, coeffs, e;

# Compute Hom(V,W) for G-modules <V> and <W>. The algorithm starts with
# the trivial submodule <U> of <V> for which Hom(U,W) is trivial.  It
# then computes Hom(U',W) for U' a submodule generated by <U> and a
# single element <v0> in <V>. This U' becomes the next <U> as the process
# is iterated, ending when <U'> = <V>. The element <v0> is chosen in the
# kernel of a group algebra element B on V/U in order to restrict its
# possible images in <W>.
#
# A hom on U' is determined by its restriction to U and its value at v0.
# SpinHomFindVector returns candidates such that each hom on U' is a
# linear combination of them: combinations of the elements of a basis of
# Hom(U,W), each with a value at v0, and maps that vanish on U, each with
# a value at v0. Each candidate is stored as the list of its images of the
# basis vectors of U' found so far.
#
# The basis of U' grows by multiplying a basis vector u by a generator g
# and reducing u*g by the basis so far. If the remainder is nonzero, it is
# the next basis vector; its image under a candidate phi is phi(u)*g minus
# the images of the subtracted multiples of basis vectors. If the
# remainder is zero, u*g is a combination of basis vectors, and a hom must
# send it to the same combination of their images. Usually all candidates
# do, which costs two vector-matrix products per candidate to check;
# otherwise we replace the candidates by a basis of their linear
# combinations that do. Once U' is closed under the generators, the
# candidates form a basis of Hom(U',W).

  nv:=V.dimension;
  nw:=W.dimension;

  TestModulesFitTogether(V,W);
  F:=V.field;
  zero:=Zero(F);
  zeroW:=ImmutableVector(F, ListWithIdenticalEntries(nw, zero));

  # group generating sets acting on each module
  gV:=V.generators;
  gW:=W.generators;
  k:=Length(gV);

  # <U> is a semi-echelonised basis of the submodule found so far, with
  # pivots <echu>. Each element of <homs> is the list of images of <U>
  # under an element of a basis of Hom(U,W).
  U:=[];
  echu:=[];
  homs:=[];

  # SpinHomFindVector sees <U> grow, as we change these lists in place
  work:=rec(V:=V, W:=W, U:=U, echu:=echu);

  repeat
    ans:=SpinHomFindVector(work, homs);
    r:=Length(U);

    # v0 is zero at the pivots of U, so scaled to have first nonzero entry
    # 1, it is the next basis vector of U'
    x:=ShallowCopy(ans[1]);
    pos:=PositionNonZero(x);
    z:=Inverse(x[pos]);
    MultVector(x, z);

    if ans[2] = fail then
      cand:=List(homs, ShallowCopy);
    elif Length(ans[2]) = 0 then
      cand:=[];
    else
      cand:=SMTX_CombineCandidates(homs, ans[2], F);
    fi;
    for l in [1..Length(ans[3])] do
      if l <= Length(cand) then
        Add(cand[l], z * ans[3][l]);
      else
        img:=ListWithIdenticalEntries(r, zeroW);
        Add(img, z * ans[3][l]);
        ConvertToMatrixRep(img, F);
        Add(cand, img);
      fi;
    od;

    Add(U, x);
    Add(echu, pos);

    # close U + <x> under the generators
    i:=r + 1;
    while i <= Length(U) do
      for j in [1..k] do
        y:=ShallowCopy(U[i] * gV[j]);
        coeffs:=SMTX_SiftVector(U, echu, y, F);

        # phi(u)*g minus the images of the subtracted multiples of basis
        # vectors, for each candidate phi
        if Length(cand) > 0 then
          e:=List(cand, img -> img[i] * gW[j] - coeffs * img);
        fi;

        pos:=PositionNonZero(y);
        if pos <= nv then
          # new basis vector
          z:=Inverse(y[pos]);
          MultVector(y, z);
          Add(U, y);
          Add(echu, pos);
          for l in [1..Length(cand)] do
            Add(cand[l], z * e[l]);
          od;
        elif Length(cand) > 0 and not ForAll(e, IsZero) then
          # some candidates are not homs: keep the linear combinations of
          # candidates for which e vanishes
          ConvertToMatrixRep(e, F);
          e:=SemiEchelonMatTransformation(e).relations;
          if Length(e) = 0 then
            cand:=[];
          else
            cand:=SMTX_CombineCandidates(cand, e, F);
          fi;
        fi;
      od;
      i:=i + 1;
    od;

    homs:=cand;
    Info(InfoMtxHom,1,"U is now dimension ", Length(U),
         " and dim(Hom(U,W)) = ", Length(homs));

  until Length(U) = nv;

  if Length(homs)=0 then
    return homs;
  fi;

  # change basis on <V> from <U> to the usual one
  U:=ImmutableMatrix(F,U)^-1;
  return List(homs, hom -> U * ImmutableMatrix(F,hom));

end);


# module isomorphism and decomposition routines
#
# These are functions for computing with modules, including:
#
#   (1) computing a direct sum decomposition of a module into
#   indecomposable summands.
#
#   (2) deciding module isomorphism using the decomposition.
#
# The algorithm for deciding indecomposability is based on the algorithm
# described by G. Schneider in the Journal of Symbolic Computation,
# Volume 9, Numbers 5 & 6, 1990


# Take a Fitting element and use it to split M into a direct sum
# of submodules. Return the submodules.
# r is the rank of a (which might be known before
BindGlobal("FittingSplitModule",function (a,r,F)
local n, ro;

  # do we have a fitting matrix?
  # a matrix is a fitting matrix if it is singular but not nilpotent.
  # case
  n:=Length(a);
  if r=n or r=0 then
    # not singular or zero.
    return fail;
  fi;
  # now square repeatedly until the rank stays the same and >0
  repeat
    ro:=r;
    a:=a^2;
    r:=RankMat(a);
  until ro=r or r=0;
  if r=0 then
    return fail;
  fi;
  # otherwise a is a power of a fitting matrix, the space will split in
  # Kern(a) \oplus Image(a)

  Info(InfoMeatAxe,2,"Decomposition ",r,":",n-r," found");

  return [ImmutableMatrix(F,BaseMat(a)),NullspaceMat(a)];
end);

# Take a module and break it into two pieces if possible.
# The function searches for a decomposition of the module M while
# attempting to prove indecomposability at the same time.  Of course,
# only one of these will succeed.
BindGlobal("ProperModuleDecomp",function (M)
local proveIndecomposability, addnilpotent, n, F, zero, basis, enddim,
      echelon, nildim, p, q, maxorder, maxa, nilbase, nilech, cnt, remain,
      coeffs, a, rk, order, fit, pos, newa, lastdim, i, fac, f;

  # Check whether we have found the indecomposability proof. That is,
  # see whether our regular element generates a subalgebra which
  # complements the current nilpotent ideal (the approximation to
  # radical)
  proveIndecomposability:=function ()
  local maxaord;
  # NB: <maxa> is not local

    if enddim - nildim = LogInt(maxorder + 1,q) then
      # Yes, found the residue field root and proved indecomposability!
      maxaord:=Order(maxa);
      while maxaord > maxorder do
        maxa:=maxa^p;
        maxaord:=maxaord / p;
      od;
      SMTX.SetEndAlgResidue(M, [maxa, maxaord]);
      Info(InfoMtxHom,3,"proved ",Length(nilbase));
      SMTX.SetBasisEndomorphismsRadical(M, nilbase);
      return true;
    fi;
    return false;
  end;

  # take a new nilpotent element and sift against current nilpotent
  # ideal basis. If it does not lie in the space spanned so far,
  # add it to nilbasis
  addnilpotent:=function (a)
  local i, r, c, k, done, l;
  # NB: <remain> and <nildim> and <cnt> are not local

    a := MutableCopyMatrix(a);
    for i in [1..nildim] do
      r:=echelon[nilech[i]][1];
      c:=echelon[nilech[i]][2];
      if a[r,c] <> zero then
        AddMatrix(a, nilbase[i], -a[r,c] / nilbase[i][r,c]);
      fi;
    od;

    # find which echelon index to remove due to this new element
    k:=1; done:=false;
    while not done and k <= Length(remain) do
      l:=remain[k];
      r:=echelon[l][1];
      c:=echelon[l][2];
      if a[r,c] <> zero then
        done:=true;
      else
        k:=k + 1;
      fi;
    od;

    if k > Length(remain) then
      # in nilpotent ideal already, return
      return false;
    fi;

    # We now know this nilpotent element is a new one
    Add(nilbase, a);

    # the k-th basis element was used to make the new element a. So
    # remove it from future random element calculations
    #
    Add(nilech, remain[k]);
    remain:=Difference(remain, [remain[k]]);
    nildim:=nildim + 1;
    cnt:=1;
    return true;
  end;

  if not M.IsOverFiniteField then
    return Error ("Argument of ProperModuleDecomp is not over a finite field.");
  fi;
  n:=M.dimension;
  F:=M.field;

  zero:=Zero(F);
  Info(InfoMtxHom,2,"ProperModuleDecomp for module of dimension ", n);

  if n = 1 then
    # A 1-dimensional module is always indecomposable
    Info(InfoMtxHom,3,"1dimensional");
    SMTX.SetEndAlgResidue(M, [[[ PrimitiveRoot(F) ]], Size(F) - 1]);
    SMTX.SetBasisEndomorphismsRadical(M, []);
    return fail;
  fi;

  basis:=SMTX.BasisModuleEndomorphisms(M);
  if Length(basis) = 1 then
    # if endomorphism algebra has dimension 1 then indecomposable
    #SMTX.SetEndAlgResidueFlag(M, F.root * GModOps.EndAlgBasisFlag(M)[1], F.size - 1);
    SMTX.SetEndAlgResidue(M, [PrimitiveRoot(F)*One(basis[1]), Size(F) - 1]);
    Info(InfoMtxHom,3,"basislength 1");
    SMTX.SetBasisEndomorphismsRadical(M, []);
    return fail;
  fi;

  enddim:=Length(basis);            # dim of endo algebra
  echelon:=SMTX_EcheloniseMats(basis,F)[2]; # echelon indices for endalg basis
  nildim:=0;                        # dim of current approx to radical
  p:=Characteristic(F);
  q:=Size(F);
  maxorder:=1;                      # order of largest order regular elmt
                                    #   found so far
  maxa:=IdentityMat(n,F);           # the regular elmt with order maxorder
  nilbase:=[];                      # basis for approx to radical
  nilech:=[];

  cnt:=1;

  # We will "quotient" out the nilpotent subspace as we go. The elements
  # of remain tell us which (echelonised) basis elements of the
  # endomorphism algebra we will use in our random linear
  # combination.
  #
  remain:=[1..enddim];

  repeat
    # we will loop until too many passes without an improvement in knowledge
    repeat
      # randomly sample endomorphism algebra
      repeat
        coeffs:=List([1..enddim], x -> Random(F));
      until ForAny(remain,x->not IsZero(coeffs[x]));

      a:=LinearCombination(basis,coeffs);

      rk:=RankMat(a);
      if rk=n then
        # a regular element, check to see whether its order is
        # larger than previously known, and if so whether it
        # generates the residue field modulo current nilpotent ideal
        order:=Order(a);

        while (order mod p = 0) do
            order:=order / p;
        od;
        if order > maxorder then
          maxorder:=order;
          maxa:=a;
          if proveIndecomposability() then
            return fail;
          fi;
          cnt:=1;
        else
          cnt:=cnt + 1;
        fi;

        # Compute the order polynomial of `a` with respect to a random vector,
        # i.e., a (cheap) factor of the minimal polynomial, then pick any
        # factor of that (in practice, we pick one with minimal degree for
        # efficiency) and evaluate it at a. The resulting matrix will be
        # non-zero and non-regular, giving us a chance to find a splitting in
        # the next step.
        coeffs:=List([1..n], x -> Random(F));
        ConvertToVectorRep(coeffs);
        f := Matrix_OrderPolynomialSameField( F, a, coeffs, 1 );
        fac := Factors(f);
        if Length(fac) > 1 then # not irreducible?
          f := Set(fac)[1]; # pick factor with minimal degree
          a := f(a);
          rk := RankMat(a);
        fi;
      fi;

      if rk < n then
        fit:=FittingSplitModule(a,rk,F);
        if fit<>fail then
          return fit;
        elif addnilpotent(a) then
          # new nilpotent element, added to nilbasis. Now close nilbasis to
          # basis for an ideal.

          # keep a pointer to the first new element added to nilbase
          pos:=nildim; # a was just added

          # first add powers of a
          newa:=a^2;
          repeat
            lastdim:=nildim;
            addnilpotent(newa);
            newa:=newa * a;
          until lastdim = nildim or IsZero(newa);

          # now close nilbase to make ideal basis
          repeat
            for i in [1..enddim] do
              a:=nilbase[pos] * basis[i];
              fit:=FittingSplitModule(a,RankMat(a),F);
              if fit <> fail then
                return fit;
              fi;
              addnilpotent(a);
            od;
            pos:=pos + 1;
          until pos = nildim + 1;
        fi;
      fi;

      if proveIndecomposability() then
        return fail;
      fi;
    until (cnt >= 20000);
    Error("Unable to ascertain module decomposition within time limits.\n",
          "Call `return;' to try again.");
    cnt:=0;
  until false;
end);


BindGlobal("SMTX_Indecomposition",function(m)
local n, F, stack, i, d, d2, md, b, binv, endo, sel, e1, e2;
  if not IsBound(m.indecomposition) then
    n:=m.dimension;
    F:=m.field;
    stack:=[[IdentityMat(n,F),m]];
    i:=1;
    while i<=Length(stack) do
      d:=ProperModuleDecomp(stack[i][2]);
      if d<>fail then
        if Length(stack[i][1])<n then
          d2:=List(d,j->j*stack[i][1]);
        else
          d2:=d;
        fi;
        md:=List(d2,i->SMTX.InducedActionSubmodule(m,i));
        Assert(1,ForAll(md,i->i<>fail));
        # Translate endomorphism rings
        b:=Concatenation(d[1],d[2]); # local new basis
        binv := b^-1;
        # basechange
        endo:=List(stack[i][2].basisModuleEndomorphisms,
                   mat->b*mat*binv);
        sel:=[1..Length(d[1])];
        e1:=List(endo,i->i{sel}{sel});
        e1:=SMTX_EcheloniseMats(e1,F)[1];
        Assert(1,ForAll(md[1].generators,i->ForAll(e1,j->i*j=j*i)));
        md[1].basisModuleEndomorphisms:=e1;
        sel:=[Length(d[1])+1..stack[i][2].dimension];
        e2:=List(endo,i->i{sel}{sel});
        e2:=SMTX_EcheloniseMats(e2,F)[1];
        Assert(1,ForAll(md[2].generators,i->ForAll(e2,j->i*j=j*i)));
        md[2].basisModuleEndomorphisms:=e2;
        stack[i]:=[d2[1],md[1]];
        Add(stack,[d2[2],md[2]]);
      else
        SMTX.SetIsIndecomposable(stack[i][2],true);
        i:=i+1;
      fi;
    od;
    m.indecomposition:=stack;
  fi;
  return m.indecomposition;
end);

SMTX.Indecomposition:=SMTX_Indecomposition;


# Check isomorphism of indecomposable modules.
#
# If they are isomorphic then the homomorphism space between them is a
# disguised copy of the endomorphism algebra. This is a local algebra,
# and hence all singular elements are nilpotent. Certainly it cannot
# have a basis consisting entirely of nilpotent elements (a theorem of
# Wedderburn), so at least one basis element for Hom(M1,M2) must be an
# isomorphism if they are isomorphic.
BindGlobal("IsomIndecModules",function (M1, M2)
local base, i,n;

  if not (SMTX.IsIndecomposable(M1) and SMTX.IsIndecomposable(M2)) then
    Error("IsomIndecModules: requires indecomposable modules");
  fi;

  n:=M1.dimension;
  # module dimensions certainly must match
  if n<>M2.dimension or

    # their endomorphism algebras must have same dimension
     Length(SMTX.BasisModuleEndomorphisms(M1)) <>
     Length(SMTX.BasisModuleEndomorphisms(M2)) or

    (SMTX.BasisEndomorphismsRadical(M1)<>fail  and
     SMTX.BasisEndomorphismsRadical(M2)<>fail  and
     Length(SMTX.BasisEndomorphismsRadical(M1))<>
     Length(SMTX.BasisEndomorphismsRadical(M2)) ) then
    return fail;
  fi;
  # the easy options have run out

  # Last case, both modules are indecomposable but not necessarily irreducible.
  # In this case, compute Hom and look for isom in the basis.

  base:=SMTX.BasisModuleHomomorphisms(M1, M2);

  for i in base do
    if RankMat(i) = n then
      return i;
    fi;
  od;

  return fail;

end);

BindGlobal("SMTX_HomogeneousComponents",function(m)
local d, h, found, i, m1, idx, imgs, hom, j;
  d:=SMTX.Indecomposition(m);
  h:=[];
  found:=[];
  i:=1;
  while Length(found)<Length(d) do
    if not i in found then
      m1:=d[i][2];
      idx:=[i];
      AddSet(found,i);
      imgs:=[];
      for j in [i+1..Length(d)] do
        if not j in found and m1.dimension=d[j][2].dimension then
          hom:=IsomIndecModules(d[j][2],m1);
          if hom<>fail then
            Add(idx,j);
            AddSet(found,j);
            Add(imgs,rec(component:=d[j],isomorphism:=hom^-1));
          fi;
        fi;
      od;
      Add(h,rec(component:=d[i],images:=imgs,indices:=idx));
    fi;
    i:=i+1;
  od;
  return h;
end);

SMTX.HomogeneousComponents:=SMTX_HomogeneousComponents;


# Test for isomorphism of modules. Will return one of:
#
# (1) the isomorphism as an F-matrix between M1 and M2
# (2) fail if the two modules are definitely not isomorphic
#
# Note that the isomorphism X is such that conjugating each generator
# acting on M1 by X gives the corresponding action on M2. Therefore
# X^-1 is a matrix whose rows correspond to a new basis of M1 that
# duplicates the action of M2 on M1.
#
# If necessary, uses the decomposition into indecomposable summands.  A
# homogeneous component is a direct sum of multiple copies of a single
# indecomposable summand. The homogeneous components must match between
# each module, with their multiplicities.
BindGlobal("SMTX_IsomorphismModules",function (M1, M2)
local n, hc1, hc2, nc, b1, b2, map, remain, j, found, hom, i, k;

  TestModulesFitTogether(M1,M2);
  n:=M1.dimension;

  if n <> M2.dimension then
    # Modules have different dimensions
    return fail;
  elif (SMTX.BasisEndomorphismsRadical(M1)<>fail  and
    SMTX.BasisEndomorphismsRadical(M2)<>fail  and
    Length(SMTX.BasisEndomorphismsRadical(M1))<>
    Length(SMTX.BasisEndomorphismsRadical(M2)) ) then
    # different endomorphism algebra dimensions
    return fail;
  elif MTX.IsIrreducible(M1) and MTX.IsIrreducible(M2) then
    return MTX.IsomorphismIrred(M1, M2);
  elif MTX.IsIrreducible(M1) <> MTX.IsIrreducible(M2) then
    return fail;
  fi;

  hc1:=SMTX.HomogeneousComponents(M1);
  hc2:=SMTX.HomogeneousComponents(M2);

  nc:=Length(hc1);
  if nc <> Length(hc2) then
    return fail;
  fi;

  # build bases that must be mapped to each other iteratively
  b1:=[];
  b2:=[];
  map:=[];

  remain:=[1..nc];
  for i in [1..nc] do
    j:=1;found:=false;
    while j<=nc and not found do
      if j in remain and Length(hc1[i].indices)=Length(hc2[j].indices) then
        # test: i isomorphic j?
        hom:=IsomIndecModules(hc1[i].component[2],hc2[j].component[2]);
        if hom<>fail then
          # the homogeneous components are isomorphic
          found:=true;
          Append(b1,hc1[i].component[1]);
          Append(b2,hc2[j].component[1]);
          Add(map,hom);
          for k in [1..Length(hc1[i].images)] do
            Append(b1,hc1[i].images[k].component[1]);
            Append(b2,hc2[j].images[k].component[1]);
            Add(map,hc1[i].images[k].isomorphism^-1*hom*
                    hc2[j].images[k].isomorphism);
          od;
        fi;
      fi;
      j:=j+1;
    od;
    if found=false then
      # one homogeneous component has no image -- the modules cannot be
      # isomorphic
      return fail;
    fi;
  od;
  b1:=ImmutableMatrix(M1.field,b1);
  b2:=ImmutableMatrix(M1.field,b2);
  return b1^-1*ImmutableMatrix(M1.field,DirectSumMat(map))*b2;
end);

SMTX.IsomorphismModules:=SMTX_IsomorphismModules;

# Note: matalg is a basis for a nilpotent matrix algebra whose elements
# are all in lower diagonal form (zeros on the main diagonal).
#
# Echelonisation indices are chosen as the earliest non-zero entries
# running down diagonals below the main diagonal:
#   [2,1], [3,2], [4,3], ..., [3,1], [4,2], ..., [n-1,1], [n, 2], [n,1]
BindGlobal("SMTX_EcheloniseNilpotentMatAlg",function (matalg, F)
local zero, n, base, ech, k, diff, i, j, found, l, entry;

  zero:=Zero(F);
  n := NrCols(matalg[1]);

  base := List(matalg, MutableCopyMatrix);
  ech := [];
  k := 1;

  while k <= Length(base) do
    diff := 1;
    i := 2;
    found := false;
    while not found and diff < n do
      j := i - diff;
      if base[k][i,j] <> zero then
        found := true;
      else
        i := i + 1;
        if i > n then
          diff := diff + 1;
          i := diff + 1;
        fi;
      fi;
    od;

    if found then

      # Now basis element k will have echelonisation index [i,j]
      Add(ech, [i,j]);

      # First normalise the [i,j] position to 1
      entry := base[k][i,j];
      if not IsOne(entry) then
        MultMatrix(base[k], 1/entry);
      fi;

      # Now zero position [i,j] in all other basis elements
      for l in [1..Length(base)] do
        if (l <> k) and (base[l][i,j] <> zero) then
          AddMatrix(base[l], base[k], -base[l][i,j]);
        fi;
      od;
      k := k + 1;

    else
      # no non-zero element found, delete from list
      base := base{ Concatenation([1..k-1], [k+1..Length(base)])};
    fi;
  od;
  return [base, ech];
end);

# compute a change of basis that exhibits the matrix algebra
# defined by the basis 'matalg' in triangular form.
BindGlobal("SMTX_NilpotentBasis",function (matalg,field)
local decompose, Y, mats, newbase;

  decompose := function ( m, b )
  local n, subs, vs, vsi,rep, newm,j,ran;

    if Length(m) = 0 then
      # all action is now zero, so append current full basis and
      # finish up
      Append(Y, b);
    else

      n := NrCols(m[1]);

      # find the intersection of the nullspaces
      subs:=NullspaceMat(m[1]);
      for j in [2..Length(m)] do
        subs:=SumIntersectionMat(subs,NullspaceMat(m[j]))[2];
      od;


      # Use matrix group routine to compute action of nilpotent
      # matrices on the quotient vectorspace
      vs := BaseSteinitzVectors(IdentityMat(n,field),subs);
      vs:=Concatenation(vs.subspace,vs.factorspace);
      vs:=ImmutableMatrix(field,vs);
      vsi:=vs^-1;
      ran:=[Length(subs)+1..n];
      rep:=List(m,i->vs*i*vsi);
      rep:=List(rep,i->i{ran}{ran});

      # Take a copy of the non-zero matrices acting on the quotient space
      #
      newm := Filtered(rep,x->not IsZero(x));

      Append(Y, subs * b);
      decompose( newm, vs{ran} * b );

    fi;
  end;

  # return empty list if empty matrix list
  if Length(matalg) = 0 then return []; fi;

  Y   := [];

  decompose( matalg, IdentityMat(NrCols(matalg[1]), field));
  #
  # Y is the change of basis matrix

  if Length(matalg) > 0 then
      mats := Y * matalg / Y;
  fi;
  #
  # mats is now a list of matrices in lower triangular form

  # echelonise them along lower diagonals
  #
  newbase := SMTX_EcheloniseNilpotentMatAlg(mats, field)[1];

  return [newbase, Y];

end);


# module automorphism group
BindGlobal("SMTX_ModuleAutomorphisms",function(m)
  local f, h, hb, hbi, bas, auts, autorder, dim, nb, nbi, r, q, w, Fqr, gl, a, subm, nilbase, homs, i, j, g, k;
  f:=m.field;
  h:=MTX.HomogeneousComponents(m);
  # construct basis for each homogeneous component
  hb:=[];
  for i in h do
    # basis of component
    bas:=ShallowCopy(i.component[1]);
    for j in i.images do
      #Append(bas,LeftQuotient(j.isomorphism,j.component[1]));
      Append(bas,j.isomorphism*j.component[1]);
    od;
    #bas:=MTX.NormedBasisAndBaseChange(bas)[1];
    Add(hb,bas);
  od;

  # each homogeneous component separately
  auts:=[];
  autorder:=1;
  for i in [1..Length(h)] do
    # basis of component
    bas:=hb[i];
    dim:=h[i].component[2].dimension;
    nb:=Concatenation(bas,Concatenation(hb{Difference([1..Length(h)],[i])}));
    nb:=ImmutableMatrix(f,nb);
    nbi:=nb^-1;

    # start by building those automorphisms that fix the homogeneous
    # components - ie, do not involve maps from M_i to M_j unless
    # M_i is the same isomorphism type as M_j
    r:=Length(h[i].indices);
    # first the subgroup GL(multiplicity, residue field)
    q:=SMTX.EndAlgResidue(h[i].component[2]);
    w:=q[1];
    q:=q[2]+1;
    Fqr:=Z(q);
    gl:=GL(r,q);
    autorder:=autorder*Size(gl);
    Info(InfoMtxHom,3,"increase by gl",Size(gl)," ",autorder);
    for g in GeneratorsOfGroup(gl) do
      a:=IdentityMat(m.dimension,f);
      for j in [1..r] do
        for k in [1..r] do
          if IsZero(g[j,k]) then
            subm:=w*0;
          else
            subm:=w^LogFFE(g[j,k],Fqr);
          fi;
          a{[(j-1)*dim+1..j*dim]}{[(k-1)*dim+1..k*dim]}:=subm;
        od;
      od;
      a:=nbi*a*nb;
      Assert(1,ForAll(m.generators,i->i*a=a*i));
      Add(auts,a);
    od;

    # now the subgroup { I + Y | Y in S } where S generates the radical
    # of the endomorphism algebra as a circle group
    nilbase:=SMTX.BasisEndomorphismsRadical(h[i].component[2]);
    if Length(nilbase)>0 then
      nilbase:=SMTX_NilpotentBasis(nilbase,f);
      nilbase:=nilbase[2]^-1*nilbase[1]*nilbase[2];
    fi;
    a:=(Size(f)^Length(nilbase))^(r^2);
    autorder := autorder * a;
    Info(InfoMtxHom,3,"increase by radical",a," ",autorder);

    # as a group, the radical needs a basis over the prime field
    for j in nilbase do
      for k in [0..DegreeOverPrimeField(f)-1] do
        a:=IdentityMat(m.dimension,f);
        subm:=IdentityMat(dim,f)+PrimitiveRoot(f)^k*j;
        a{[1..dim]}{[1..dim]}:=subm;
        a:=nbi*a*nb;
        Assert(1,ForAll(m.generators,i->i*a=a*i));
        Add(auts,a);
      od;
    od;

    # Now the automorphisms that act trivially when restricted to
    # each homogeneous component, but which include action between
    # homogeneous components via elements of Hom(M_i, M_j)
    for j in [1..Length(h)] do
      if i <> j then
        homs:=SMTX.BasisModuleHomomorphisms(h[i].component[2],
                                            h[j].component[2]);
        if Length(homs) > 0 then
          hbi:=0;
          for k in [1..j-1] do
            hbi:=hbi+Length(hb[k]);
          od;
          if i>j then
            hbi:=hbi+Length(hb[i]);
          fi;
          hbi:=hbi+[1..h[j].component[2].dimension];

          a:=(Size(f)^Length(homs))^(r*Length(h[j].indices));
          autorder:=autorder*a;
          Info(InfoMtxHom,3,"increase by mixing ",j,":",a," ",autorder);
          for k in homs do
            a:=IdentityMat(m.dimension,f);
            a{[1..dim]}{hbi}:=k;
            a:=nbi*a*nb;
            Assert(1,ForAll(m.generators,i->i*a=a*i));
            Add(auts,a);
          od;
        fi;
      fi;
    od;
  od;

  if Length(auts)=0 then
    return Group(auts,IdentityMat(m.dimension,f));
  else
    a:=Group(auts);
    Assert(1,Size(a)=autorder);
    SetSize(a,autorder);
    return a;
  fi;

end);

SMTX.ModuleAutomorphisms:=SMTX_ModuleAutomorphisms;

SMTX.SetIsIndecomposable:=function(m,b)
  m.isIndecomposable:=b;
end;

SMTX.HasIsIndecomposable:=function(m)
  return IsBound(m.isIndecomposable);
end;

SMTX.IsIndecomposable:=function(m)
  if not SMTX.HasIsIndecomposable(m) then
    m.isIndecomposable:=Length(SMTX.Indecomposition(m))=1;
  fi;
  return m.isIndecomposable;
end;


SMTX.BasisModuleHomomorphisms:=function(m1,m2)
local b;
  TestModulesFitTogether(m1,m2);
  if MTX.IsIrreducible(m1) then
    b:=MTX.Homomorphisms(m1,m2);
  elif m1.dimension>5 then
    b:= SpinHom(m1,m2);
    Assert(1,Length(b)=Length(SmalldimHomomorphismsModules(m1,m2)));
  else
    b:= SmalldimHomomorphismsModules(m1,m2);
  fi;
  Assert(1,ForAll([1..Length(m1.generators)],
           i->ForAll(b,j->m1.generators[i]*j=j*m2.generators[i])));
  return b;
end;

SMTX.BasisModuleEndomorphisms:=function(m)
  if not IsBound(m.basisModuleEndomorphisms) then
    m.basisModuleEndomorphisms:=Immutable(SMTX.BasisModuleHomomorphisms(m,m));
  fi;
  return m.basisModuleEndomorphisms;
end;

SMTX.SetBasisEndomorphismsRadical:=SMTX.Setter("basisEndoRad");
SMTX.BasisEndomorphismsRadical:=SMTX.Getter("basisEndoRad");

SMTX.SetEndAlgResidue:=SMTX.Setter("endAlgResidue");
SMTX.EndAlgResidue:=SMTX.Getter("endAlgResidue");

if IsHPCGAP then
    MakeReadOnlyObj(SMTX);
fi;
