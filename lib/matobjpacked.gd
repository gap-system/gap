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
# Matrix and vector objects over GF(p) and Integers mod n which store all
# entries in one object. See src/packmat.cc for the memory layout.
#

#############################################################################
##
##  <#GAPDoc Label="IsPackedMatrixRep">
##  <ManSection>
##  <Filt Name="IsPackedMatrixRep" Arg='obj' Type="Representation"/>
##
##  <Description>
##  An object <A>obj</A> in <Ref Filt="IsPackedMatrixRep"/> describes
##  a matrix object (see <Ref Filt="IsMatrixObj"/>) which stores all its
##  entries together in one block of memory, with 1, 2 or 4 bytes per entry.
##  Such matrices are created only on request, for example by
##  <C>Matrix( IsPackedMatrixRep, R, list )</C>
##  (see <Ref Oper="Matrix" Label="for filter, base domain, list, ncols"/>).
##  The base domain <C>R</C> must be
##  a field with <M>p</M> elements for a prime <M>p &lt; 2^{32}</M>,
##  or a residue class ring <C>Integers mod </C><M>n</M> with
##  <M>n \leq 2^{32}</M> (see <Ref Func="ZmodnZ"/>).
##  Anything else, such as <C>GF(9)</C>, is an error.
##  <P/>
##  This representation is not a row list matrix, so direct row access via
##  <M>M[i]</M> is not supported. The operations from
##  Section <Ref Sect="Basic operations for row/column reductions"/>
##  can be used instead.
##  <P/>
##  Two such matrices are equal if and only if they have identical base
##  domains, the same dimensions and the same entries. For example, matrices
##  over <C>GF(7)</C>, <C>Integers mod 7</C> and <C>Field( Z(7) )</C> are
##  never equal, although the three fields are equal and look alike when
##  printed. The comparison with <C>&lt;</C> requires identical base domains,
##  and orders the matrices like the lists of their rows.
##  <P/>
##  These matrices need less memory than those in
##  <Ref Filt="IsGenericMatrixRep"/>. For fields with at most <M>256</M>
##  elements, <Ref Filt="IsGF2MatrixRep"/> and <Ref Filt="Is8BitMatrixRep"/>
##  can need even less. Products of matrices, inverses, transposed matrices
##  and submatrices are not computed faster so far, because this is done by
##  converting to <Ref Filt="IsGenericMatrixRep"/> and back.
##  <P/>
##  This representation is new in &GAP; 4.18.
##  <P/>
##  <Example><![CDATA[
##  gap> M:= Matrix( IsPackedMatrixRep, GF(5), [ [ 1, 2 ], [ 3, 4 ] ] * Z(5)^0 );
##  <2x2 packed matrix over GF(5)>
##  gap> M[2,1]:= M[1,2];;
##  gap> Display( M );
##  <2x2 packed matrix over GF(5):
##  [[ Z(5)^0, Z(5) ]
##   [ Z(5), Z(5)^2 ]
##  ]>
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
##  a vector object (see <Ref Filt="IsVectorObj"/>) which stores its entries
##  like a matrix in <Ref Filt="IsPackedMatrixRep"/>. The same base domains
##  are possible, and the same rules hold for comparisons.
##  <P/>
##  This representation is new in &GAP; 4.18.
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
#A  PackedTypes( <R> )
##
##  A record with the types of mutable packed objects over the base domain
##  <R>, in the components 'matrix' and 'vector'.
##
DeclareAttribute( "PackedTypes", IsSemiring );
