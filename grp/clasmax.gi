#############################################################################
##
##  This file is part of GAP, a system for computational discrete algebra.
##  This file's authors include Alexander Hulpke, Colva Roney-Dougal, Derek Holt.
##
##  Copyright of GAP belongs to its developers, whose names are too numerous
##  to list here. Please refer to the COPYRIGHT file for details.
##
##  SPDX-License-Identifier: GPL-2.0-or-later
##
##  This file contains the operations for the construction of maximal subgroups
##  of classical groups in small dimensions.
##
##  So far it is very rudimentary

# Maximal subgroups of classical groups
# this should become, in the fulness of time, proper code, based on what has
# been written by Colva Roney-Dougal and Derek Holt. At the moment it is a
# simple lookup of data, precomputed with this code, for small degrees/prime
# powers for certain classes of groups

# clasmax.grp holds 3.5 MB of data; read it on first access, not at startup
AUTO( ReadGrp, "clasmax.grp", "CLASMAXDATA" );

BindGlobal("CompresStrMat",function(m,p)
local s,r,sz,i;
  m:=Concatenation(m);
  sz:=0;
  for i in m do
    sz:=sz*p+i;
  od;
  #Print("sz=",sz,"\n");
  # now sz is a number representing m
  s:="";
  for i in Reversed(CoefficientsQadic(sz,80)) do
    Add(s,CHAR_INT(i+42));
  od;
  return s;
end);

BindGlobal("UncompressStrMat",function(s,p)
local m,r,sz,i;
  sz:=0;
  for i in s do
    sz:=sz*80+INT_CHAR(i)-42;
  od;
  #Print("sz=",sz,"\n");
  # now sz is a number representing m
  m:=CoefficientsQadic(sz,p);
  r:=RootInt(Length(m),2);
  if r^2<Length(m) then
    r:=r+1;
    while Length(m)<r^2 do
      Add(m,0);
    od;
  fi;
  m:=Reversed(m);
  return List([1..r],x->m{[(x-1)*r+1..x*r]});
end);


BindGlobal("ClassicalMaximalsLookup",function(type,d,q)
local a,start,f,l,i,j,b,mats,p;
  a:=First(CLASMAXDATA,x->x[1]=type and x[2]=d and x[3]=q);
  if a=fail then
    # not yet listed
    return fail;
  fi;
  if type="L" then
    p:=SL(d,q);
  elif type="D" then
    p:=SO(1,2*d,q);
    p:=DerivedSubgroup(p);
  elif type="2D" then
    p:=SO(-1,2*d,q);
    p:=DerivedSubgroup(p);
  elif type="B" then
    p:=SO(0,2*d+1,q);
    p:=DerivedSubgroup(p);
  elif type="C" then
    p:=SP(2*d,q);
  else
    Error("not yet done");
  fi;
  start:=4; # maybe later other data inserted
  f:=GF(q);
  l:=[];
  for i in [start..Length(a)] do
    mats:=[];
    for j in a[i] do
      b:=UncompressStrMat(j,q);
      b:=b*One(f);
      Add(mats,ImmutableMatrix(f,b));
    od;
    Add(l,SubgroupNC(p,mats));
  od;
  return l;
end);

# the ClassicalMaximals package's lists are complete up to this dimension
BindGlobal("CLASMAX_PACKAGE_MAXDIM",12);

# Maximal subgroups from the ClassicalMaximals package, inside the same
# classical group as `ClassicalMaximalsLookup` and `EpimorphismFromClassical`
# use, or fail if the package does not cover the group.
BindGlobal("ClassicalMaximalsFromPackage",function(type,d,q)
local t,n,e,l,F,x;
  e:=fail; # sign of the quadratic form, for orthogonal groups
  if type="L" then
    t:="L"; n:=d;
  elif type="2A" then
    t:="U"; n:=d+1;
  elif type="C" then
    t:="S"; n:=2*d;
  elif type="B" and IsOddInt(q) then
    t:="O"; n:=2*d+1; e:=0;
  elif type="D" then
    t:="O+"; n:=2*d; e:=1;
  elif type="2D" then
    t:="O-"; n:=2*d; e:=-1;
  else
    return fail;
  fi;

  if n>CLASMAX_PACKAGE_MAXDIM then
    return fail;
  fi;

  # the package rejects groups that are not quasisimple
  if (t="L" and (n<2 or (n=2 and q<=3)))
    or (t="U" and (n<3 or (n=3 and q=2)))
    or (t="S" and (n<4 or (n=4 and q=2)))
    or (t="O" and (n<3 or (n=3 and q<=3)))
    or (t="O+" and n<6)
    or (t="O-" and n<4) then
    return fail;
  fi;

  l:=ValueGlobal("ClassicalMaximalsGeneric")(t,n,q);
  if e=fail then
    return l;
  fi;

  # The package's groups preserve the form of `Omega`, those here the form
  # of `SO`. The Forms package is a dependency of the package.
  F:=GF(q);
  x:=List([Omega(e,n,q),SO(e,n,q)],
    G->ValueGlobal("BaseChangeToCanonical")(
      ValueGlobal("QuadraticFormByMatrix")(InvariantQuadraticForm(G).matrix,F)));
  x:=x[1]^-1*x[2];
  return List(l,G->ConjugateGroup(G,x));
end);

BindGlobal("ClassicalMaximals",function(type,d,q)
local l;
  l:=ClassicalMaximalsLookup(type,d,q);
  # ClassicalMaximals 1.1 returns wrong subgroups, e.g. for SU(3,8)
  if l=fail and IsPackageMarkedForLoading("ClassicalMaximals",">= 1.2")=true
    and ValueOption(NO_PRECOMPUTED_DATA_OPTION)<>true then
    l:=ClassicalMaximalsFromPackage(type,d,q);
  fi;
  return l;
end);
