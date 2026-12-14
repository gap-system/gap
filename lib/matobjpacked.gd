#############################################################################
##
##  This file is part of GAP, a system for computational discrete algebra.
##
##  SPDX-License-Identifier: GPL-2.0-or-later
##
##  Copyright of GAP belongs to its developers, whose names are too numerous
##  to list here. Please refer to the COPYRIGHT file for details.
##

#############################################################################
#
# Packed matrix and vector objects: all entries in one bag, for base
# domains GF(p) and Integers mod n with n < 2^64, and GF(q) with q <= 2^16.
# The kernel module src/packmat.c implements them on the core in
# src/packmat/.
#

#############################################################################
##
##  <#GAPDoc Label="IsPackedMatrixRep">
##  <ManSection>
##  <Filt Name="IsPackedMatrixRep" Arg='obj' Type="Representation"/>
##
##  <Description>
##  An object <A>obj</A> in <Ref Filt="IsPackedMatrixRep"/> describes
##  a matrix object (see <Ref Filt="IsMatrixObj"/>) whose base domain
##  (see <Ref Attr="BaseDomain" Label="for a matrix object"/>) is a prime
##  field <C>GF(</C><M>p</M><C>)</C> with <M>p &lt; 2^{64}</M>, a finite
##  field <C>GF(</C><M>q</M><C>)</C> with <M>q \leq 2^{16}</M>, or a residue
##  class ring <C>Integers mod </C><M>n</M> with <M>2 \leq n &lt; 2^{64}</M>
##  (see <Ref Func="ZmodnZ"/>).
##  Its dimensions and entries are stored in one data object, row by row.
##  It has no row objects, so <M>M[i]</M> is not supported; the operations
##  from Section <Ref Sect="Basic operations for row/column reductions"/>
##  replace row access.
##  <P/>
##  The result of <C>+</C>, <C>-</C>, <C>*</C> and of powers is immutable
##  if and only if all operands are; scalars count as immutable.
##  <Ref Attr="Zero"/>, <Ref Attr="One"/>, <Ref Attr="Inverse"/>,
##  <Ref Attr="AdditiveInverse"/> and their variants follow the general
##  rules (see <Ref Sect="Mutability Status and List Arithmetic"/>).
##  <P/>
##  <C>=</C> and <C>&lt;</C> compare packed objects only if their base
##  domains are identical: otherwise <C>=</C> returns <K>false</K>, and
##  <C>&lt;</C> raises an error. For a prime <M>p &lt; 2^{16}</M>,
##  <C>Integers mod </C><M>p</M> and <C>GF(</C><M>p</M><C>)</C> are
##  different objects, so packed objects over them are never equal; for
##  larger primes they are the same object.
##  <P/>
##  <Example><![CDATA[
##  gap> M := Matrix( IsPackedMatrixRep, GF(2), [ [ 1, 1 ], [ 0, 1 ] ] * Z(2) );
##  <2x2 packed matrix over GF(2)>
##  gap> Display( M^2 );
##  <2x2 packed matrix over GF(2):
##  [[ Z(2)^0, 0*Z(2) ]
##   [ 0*Z(2), Z(2)^0 ]
##  ]>
##  gap> IsMutable( M * Immutable( M ) );
##  true
##  gap> IsMutable( Immutable( M ) * Immutable( M ) );
##  false
##  gap> R := Integers mod 2;;
##  gap> M = Matrix( IsPackedMatrixRep, R, [ [ 1, 1 ], [ 0, 1 ] ] * One( R ) );
##  false
##  ]]></Example>
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareRepresentation( "IsPackedMatrixRep",
        IsMatrixObj and IsDataObjectRep
    and IsCopyable
    and IsNoImmediateMethodsObject
    and HasNumberRows and HasNumberColumns
    and HasBaseDomain and HasOneOfBaseDomain and HasZeroOfBaseDomain );

#############################################################################
##
##  <#GAPDoc Label="IsPackedVectorRep">
##  <ManSection>
##  <Filt Name="IsPackedVectorRep" Arg='obj' Type="Representation"/>
##
##  <Description>
##  An object <A>obj</A> in <Ref Filt="IsPackedVectorRep"/> describes
##  a vector object (see <Ref Filt="IsVectorObj"/>) whose length and entries
##  are stored in one data object. It is the
##  <Ref Attr="CompatibleVectorFilter" Label="for a matrix object"/> of
##  <Ref Filt="IsPackedMatrixRep"/>, whose base domains, mutability rules
##  and comparisons it shares.
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareRepresentation( "IsPackedVectorRep",
        IsVectorObj and IsDataObjectRep
    and IsCopyable
    and IsNoImmediateMethodsObject
    and HasBaseDomain and HasOneOfBaseDomain and HasZeroOfBaseDomain );


#############################################################################
##
#A  PackedRepContext( <R> )
##
##  The types of packed matrices and vectors over the base domain <R>, as a
##  record with the components matrix, immutableMatrix, vector and
##  immutableVector. Their data hold the kernel's field context, so every
##  base domain object gets its own. An error for unsupported <R>.
##
DeclareAttribute( "PackedRepContext", IsSemiring );
