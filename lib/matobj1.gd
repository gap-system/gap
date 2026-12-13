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
##
##  This file together with 'matobj2.gd' formally define the interface to
##  those vector and matrix objects in GAP that are not represented
##  by plain lists.
##  In this file the categories are defined, it is read earlier in the
##  GAP library reading process.
##


# This is an internal filter mostly meant for declarations of methods that
# are meant to apply to both VectorObj and MatrixObj implementations;
# and possibly even old-style vector and matrix objects. We need this
# because if we defined e.g. BaseDomain twice for IsVectorObj and for
# IsMatrixObj, then the first definition incurs a "hidden implication"
# which then later leads to "method matches more than one declaration" messages.
# The proper fix is to remove hidden implication
DeclareCategory( "IsVecOrMatObj", IsObject );


#############################################################################
##
##  <#GAPDoc Label="IsVectorObj">
##  <ManSection>
##  <Filt Name="IsVectorObj" Arg='obj' Type="Category"/>
##
##  <Description>
##  A <E>vector object</E> <M>v</M> is a vector of fixed length over a fixed
##  domain <M>R</M>, its <E>base domain</E>, which is not a list in the sense
##  of <Ref Filt="IsList"/>.
##  It knows its
##  <Ref Attr="BaseDomain" Label="for a vector object"/> value <M>R</M>,
##  its <Ref Attr="ConstructingFilter" Label="for a vector object"/> value,
##  which describes its representation,
##  and its <Ref Attr="Length" Label="for a vector object"/>.
##  The entries <M>v[i]</M>, for
##  <M>1 \leq i \leq</M><C> Length</C><M>( v )</M>, lie in <M>R</M>.
##  A vector object is copyable (see <Ref Filt="IsCopyable"/>)
##  and lies in <Ref Filt="IsVector"/>.
##  <P/>
##  <M>R</M> is a domain (see Chapter <Ref Chap="Domains"/>),
##  typically at least a semiring,
##  with methods for
##  <Ref Attr="Zero"/>,
##  <Ref Attr="One"/>,
##  <Ref Oper="\in" Label="for a collection"/>,
##  <Ref Attr="Characteristic"/>, and
##  <Ref Prop="IsFinite"/>.
##  <P/>
##  The rules for list arithmetic
##  (see the sections <Ref Sect="Additive Arithmetic for Lists"/>
##  and <Ref Sect="Multiplicative Arithmetic for Lists"/>)
##  do not apply to vector objects.
##  Sums and comparisons are defined only for vector objects of the same
##  representation, base domain, and length
##  (see Section <Ref Sect="Concepts and Rules for Vector and Matrix Objects"/>),
##  a plain list of vector objects is not a matrix,
##  and entries cannot be unbound.
##  Scalar multiplication is defined with elements from <M>R</M>;
##  it is not specified what happens with scalars or entries outside
##  <M>R</M>.
##  <P/>
##  The family of <M>v</M> (see <Ref Func="FamilyObj"/>) is the same as
##  the family of its base domain <M>R</M>.
##  <P/>
##  List vectors (see <Ref Filt="IsRowVector"/>),
##  including the compressed vectors over small finite fields,
##  are not in <Ref Filt="IsVectorObj"/>.
##  <P/>
##  <Example><![CDATA[
##  gap> v:= Vector( IsPlistVectorRep, GF(5), Z(5)^0 * [ 1, 2, 3 ] );
##  <plist vector over GF(5) of length 3>
##  gap> IsVectorObj( v );  IsList( v );
##  true
##  false
##  gap> IsVectorObj( Unpack( v ) );  IsVectorObj( Z(2) * [ 1, 0, 1 ] );
##  false
##  false
##  ]]></Example>
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareCategory( "IsVectorObj", IsVector and IsVecOrMatObj and IsRowVectorOrVectorObj );


#############################################################################
##
##  <#GAPDoc Label="IsMatrixOrMatrixObj">
##  <ManSection>
##  <Filt Name="IsMatrixOrMatrixObj" Arg='obj' Type="Category"/>
##
##  <Description>
##  <Ref Filt="IsMatrixOrMatrixObj"/> is the union of the disjoint filters
##  <Ref Filt="IsMatrix"/> of list matrices and <Ref Filt="IsMatrixObj"/>
##  of matrix objects.
##  The operations in Chapter <Ref Chap="Vector and Matrix Objects"/> are
##  declared for it;
##  use it as the requirement of a method that serves both kinds.
##  <P/>
##  <Example><![CDATA[
##  gap> C:= IdentityMatrix( GF(2), 2 );;
##  gap> IsMatrix( C );  IsMatrixObj( C );  IsMatrixOrMatrixObj( C );
##  true
##  false
##  true
##  gap> M:= IdentityMatrix( IsGenericMatrixRep, GF(2), 2 );;
##  gap> IsMatrix( M );  IsMatrixObj( M );  IsMatrixOrMatrixObj( M );
##  false
##  true
##  true
##  ]]></Example>
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
# FIXME: why is this in the `IsVector` filter? That makes perhaps sense for
# row matrices, but not in general?! So perhaps move it to IsRowListMatrix?
DeclareCategory( "IsMatrixOrMatrixObj", IsVector and IsScalar and IsVecOrMatObj );


#############################################################################
##
##  Note that we cannot get this implication already in the declaration of
##  'IsMatrix' because both 'IsVector' and 'IsMatrix' are declared in
##  'lib/arith.gd',
##  and 'IsMatrixOrMatrixObj' --which shall be in the middle--
##  is declared in 'lib/matobj1.gd'.)
##
#T Do we want an analogous setup also for objects in 'IsRowVector' (which are
#T plain lists) and objects in 'IsVectorObj'?
#T (For some operations, such as 'WeightOfVector' or 'DistanceOfVectors',
#T this implication would make sense, but in fact the default methods for
#T 'WeightVecFFE' and 'DistanceVecFFE' are installed with requirement
#T 'IsList'.)
##
InstallTrueMethod( IsMatrixOrMatrixObj, IsMatrix );


#############################################################################
##
##  <#GAPDoc Label="IsMatrixObj">
##  <ManSection>
##  <Filt Name="IsMatrixObj" Arg='obj' Type="Category"/>
##
##  <Description>
##  A <E>matrix object</E> <M>M</M> is an <M>m</M> by <M>n</M> array over a
##  fixed domain <M>R</M>, its <E>base domain</E>,
##  which is not a list in the sense of <Ref Filt="IsList"/>.
##  It knows its
##  <Ref Attr="BaseDomain" Label="for a matrix object"/> value <M>R</M>,
##  its <Ref Attr="ConstructingFilter" Label="for a matrix object"/> value,
##  which describes its representation,
##  <Ref Attr="NumberRows" Label="for a matrix object"/> (with value
##  <M>m</M>), and
##  <Ref Attr="NumberColumns" Label="for a matrix object"/> (with value
##  <M>n</M>);
##  all of them are fixed when <M>M</M> is created.
##  The entries <M>M[i,j]</M>, for <M>1 \leq i \leq m</M> and
##  <M>1 \leq j \leq n</M>, lie in <M>R</M>.
##  A matrix object is copyable (see <Ref Filt="IsCopyable"/>)
##  and lies in <Ref Filt="IsVector"/> and <Ref Filt="IsScalar"/>.
##  <P/>
##  <M>R</M> is a domain (see Chapter <Ref Chap="Domains"/>),
##  typically at least a semiring,
##  with methods for
##  <Ref Attr="Zero"/>,
##  <Ref Attr="One"/>,
##  <Ref Oper="\in" Label="for a collection"/>,
##  <Ref Attr="Characteristic"/>, and
##  <Ref Prop="IsFinite"/>.
##  <P/>
##  The rules for list arithmetic
##  (see the sections <Ref Sect="Additive Arithmetic for Lists"/>
##  and <Ref Sect="Multiplicative Arithmetic for Lists"/>)
##  do not apply to matrix objects.
##  Rows are accessible as <M>M[i]</M> only if <M>M</M> is in
##  <Ref Filt="IsRowListMatrix"/>,
##  sums and comparisons are defined only for matrix objects of the same
##  representation, base domain, and dimensions
##  (see Section <Ref Sect="Concepts and Rules for Vector and Matrix Objects"/>),
##  and entries cannot be unbound.
##  Scalar multiplication is defined with elements from <M>R</M>;
##  it is not specified what happens with scalars or entries outside
##  <M>R</M>.
##  <P/>
##  The multiplication in <M>R</M> need not be associative,
##  and then the <M>k</M>-th power of a matrix object is not defined,
##  for positive integers <M>k</M>
##  (although a default powering method is available).
##  <Ref Filt="IsMatrixObj"/> alone does <E>not</E> imply that the
##  multiplication is the usual matrix multiplication;
##  the filter <Ref Filt="IsOrdinaryMatrix"/> states this,
##  and together with the associativity of <M>R</M> it implies
##  that the multiplication of matrices is associative.
##  For example,
##  elements of matrix Lie algebras (see <Ref Attr="LieObject"/>)
##  are not in <Ref Filt="IsOrdinaryMatrix"/>.
##  <P/>
##  The family of <M>M</M> (see <Ref Func="FamilyObj"/>) is the
##  collections family (see <Ref Attr="CollectionsFamily"/>) of the family
##  of its base domain <M>R</M>.
##  <P/>
##  List matrices (see <Ref Filt="IsMatrix"/>),
##  including the compressed matrices over small finite fields,
##  are not in <Ref Filt="IsMatrixObj"/>.
##  <P/>
##  <Example><![CDATA[
##  gap> M:= Matrix( IsGenericMatrixRep, GF(5), Z(5)^0 * [ [ 1, 2 ], [ 3, 4 ] ] );;
##  gap> IsMatrixObj( M );  IsList( M );  IsRowListMatrix( M );
##  true
##  false
##  false
##  ]]></Example>
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareCategory( "IsMatrixObj", IsMatrixOrMatrixObj );


#############################################################################
##
##  <#GAPDoc Label="IsRowListMatrix">
##  <ManSection>
##  <Filt Name="IsRowListMatrix" Arg='obj' Type="Category"/>
##
##  <Description>
##  A <E>row list matrix</E> is a matrix object
##  (see <Ref Filt="IsMatrixObj"/>) <M>M</M> that gives access to its rows:
##  <M>M[i]</M> (see <Ref Oper="\[\]" Label="for a row list matrix"/>) is
##  the <M>i</M>-th row of <M>M</M>,
##  for <M>1 \leq i \leq</M> <C>NumberRows( </C><M>M</M><C> )</C>.
##  <P/>
##  All rows are vector objects in the same representation.
##  Row access returns the row object itself, without copying it;
##  several rows of a row list matrix can be identical objects,
##  and different row list matrices may share rows.
##  <P/>
##  Row list matrices are not in <Ref Filt="IsList"/>
##  and need not obey the rules for lists,
##  see Section <Ref Sect="Operations for Row List Matrix Objects"/>.
##  List matrices are lists of rows but not in
##  <Ref Filt="IsRowListMatrix"/>, which implies <Ref Filt="IsMatrixObj"/>.
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareCategory( "IsRowListMatrix", IsMatrixObj );


#############################################################################
##
#A  BaseDomain( <vector> )
#A  BaseDomain( <matrix> )
##
##  <#GAPDoc Label="BaseDomain">
##  <ManSection>
##  <Heading>BaseDomain</Heading>
##  <Attr Name="BaseDomain" Arg='vector' Label="for a vector object"/>
##  <Attr Name="BaseDomain" Arg='matrix' Label="for a matrix object"/>
##
##  <Description>
##  The vector object <A>vector</A> or matrix object <A>matrix</A>,
##  respectively, is defined over the domain given by its
##  <Ref Attr="BaseDomain" Label="for a vector object"/> value.
##  This value is set when the object is created and does not change;
##  the entries lie in it,
##  and results of operations have the same base domain
##  (see Section <Ref Sect="Concepts and Rules for Vector and Matrix Objects"/>).
##  <P/>
##  For a list vector or list matrix,
##  the value is computed from the entries,
##  see <Ref Attr="DefaultFieldOfMatrix"/>;
##  for a compressed vector or matrix,
##  it is the field over which it is compressed.
##  <P/>
##  <Example><![CDATA[
##  gap> M:= Matrix( IsGenericMatrixRep, GF(25), Z(5)^0 * [ [ 1, 2 ], [ 3, 4 ] ] );;
##  gap> BaseDomain( M );
##  GF(5^2)
##  gap> BaseDomain( Unpack( M ) );
##  GF(5)
##  ]]></Example>
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareAttribute( "BaseDomain", IsVecOrMatObj );
#DeclareAttribute( "BaseDomain", IsVectorObj );
#DeclareAttribute( "BaseDomain", IsMatrixOrMatrixObj );


#############################################################################
##
#A  NumberRows( <M> )
#A  NrRows( <M> )
#A  NumberColumns( <M> )
#A  NrCols( <M> )
##
##  <#GAPDoc Label="NumberRowsNumberColumns">
##  <ManSection>
##  <Heading>NumberRows and NumberColumns</Heading>
##  <Attr Name="NumberRows" Arg='M' Label="for a matrix object"/>
##  <Attr Name="NrRows" Arg='M' Label="for a matrix object"/>
##  <Attr Name="NumberColumns" Arg='M' Label="for a matrix object"/>
##  <Attr Name="NrCols" Arg='M' Label="for a matrix object"/>
##
##  <Description>
##  For a matrix object <A>M</A>,
##  <Ref Attr="NumberRows" Label="for a matrix object"/> and
##  <Ref Attr="NumberColumns" Label="for a matrix object"/> store the
##  number of rows and columns of <A>M</A>, respectively.
##  They are set when <A>M</A> is created;
##  a matrix object may have zero rows or zero columns,
##  and still knows both numbers.
##  For a list matrix, they are the length of the list and the length of
##  its rows.
##  <P/>
##  <Ref Attr="NrRows" Label="for a matrix object"/> and
##  <Ref Attr="NrCols" Label="for a matrix object"/> are synonyms of
##  <Ref Attr="NumberRows" Label="for a matrix object"/> and
##  <Ref Attr="NumberColumns" Label="for a matrix object"/>, respectively.
##  <P/>
##  <Example><![CDATA[
##  gap> M:= Matrix( IsGenericMatrixRep, Rationals, [ [ 1, 2, 3 ] ] );;
##  gap> NrRows( M );  NrCols( M );
##  1
##  3
##  gap> N:= ZeroMatrix( 0, 3, M );;
##  gap> NrRows( N );  NrCols( N );
##  0
##  3
##  ]]></Example>
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareAttributeKernel( "NumberRows", IsMatrixOrMatrixObj, NUMBER_ROWS );
DeclareSynonymAttr( "NrRows", NumberRows );
InstallTrueMethod( HasNumberRows, IsMatrixOrMatrixObj and IsPlistRep);

DeclareAttributeKernel( "NumberColumns", IsMatrixOrMatrixObj, NUMBER_COLUMNS );
DeclareSynonymAttr( "NrCols", NumberColumns );
InstallTrueMethod( HasNumberColumns, IsMatrixOrMatrixObj and IsPlistRep );


#############################################################################
##
#A  OneOfBaseDomain( <v> )
#A  OneOfBaseDomain( <M> )
#A  ZeroOfBaseDomain( <v> )
#A  ZeroOfBaseDomain( <M> )
##
##  <#GAPDoc Label="OneOfBaseDomain">
##  <ManSection>
##  <Heading>OneOfBaseDomain and ZeroOfBaseDomain</Heading>
##  <Attr Name="OneOfBaseDomain" Arg='v' Label="for a vector object"/>
##  <Attr Name="OneOfBaseDomain" Arg='M' Label="for a matrix object"/>
##  <Attr Name="ZeroOfBaseDomain" Arg='v' Label="for a vector object"/>
##  <Attr Name="ZeroOfBaseDomain" Arg='M' Label="for a matrix object"/>
##
##  <Description>
##  These attributes return the identity element and the zero element
##  of the <Ref Attr="BaseDomain" Label="for a vector object"/> value
##  of the vector object <A>v</A> or the matrix object <A>M</A>,
##  respectively.
##  <P/>
##  For a list vector or list matrix,
##  computing the <Ref Attr="BaseDomain" Label="for a vector object"/> value
##  can be expensive,
##  whereas <Ref Attr="OneOfBaseDomain" Label="for a vector object"/>
##  and <Ref Attr="ZeroOfBaseDomain" Label="for a vector object"/>
##  are cheap.
##  For vector and matrix objects, both are cheap.
##  <P/>
##  <Example><![CDATA[
##  gap> M:= Matrix( IsGenericMatrixRep, GF(5), Z(5)^0 * [ [ 1, 2 ], [ 3, 4 ] ] );;
##  gap> OneOfBaseDomain( M );  ZeroOfBaseDomain( Unpack( M ) );
##  Z(5)^0
##  0*Z(5)
##  ]]></Example>
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareAttribute( "OneOfBaseDomain", IsVecOrMatObj );
#DeclareAttribute( "OneOfBaseDomain", IsVectorObj );
#DeclareAttribute( "OneOfBaseDomain", IsMatrixOrMatrixObj );

DeclareAttribute( "ZeroOfBaseDomain", IsVecOrMatObj );
#DeclareAttribute( "ZeroOfBaseDomain", IsVectorObj );
#DeclareAttribute( "ZeroOfBaseDomain", IsMatrixOrMatrixObj );


#############################################################################
##
#V  ConstructingFiltersForMatrixGroupElements
##
##  <#GAPDoc Label="ConstructingFiltersForMatrixGroupElements">
##  <ManSection>
##  <Var Name="ConstructingFiltersForMatrixGroupElements"/>
##
##  <Description>
##  This is a list of filters <C>f</C> that are supported as
##  the first argument of group constructors such as
##  <Ref Func="SymplecticGroup" Label="for dimension and a ring"/>,
##  meaning that one asks for a matrix group whose elements are in <C>f</C>.
##  <P/>
##  If one creates a new representation of matrix objects such that it makes
##  sense to create matrix groups from them then the underlying filter
##  should be added to <Ref Var="ConstructingFiltersForMatrixGroupElements"/>.
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
BIND_GLOBAL( "ConstructingFiltersForMatrixGroupElements", [] );
