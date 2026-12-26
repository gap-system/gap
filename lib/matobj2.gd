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
##  This file together with 'matobj1.gd' formally define the interface to
##  those vector and matrix objects in GAP that are not represented
##  by plain lists.
##  In this file all the operations and attributes are defined.
##  It is read later in the GAP library reading process.
##  The concepts and rules are stated in 'doc/ref/matobj.xml'.
##


#############################################################################
##
#A  Length( <v> )
##
##  <#GAPDoc Label="Length_IsVectorObj">
##  <ManSection>
##  <Attr Name="Length" Arg='v' Label="for a vector object"/>
##
##  <Description>
##  returns the length of the vector object <A>v</A>,
##  which is defined to be the number of entries of <A>v</A>.
##  <Example><![CDATA[
##  gap> v:= Vector( IsPlistVectorRep, Rationals, [ 1, 2, 3 ] );;
##  gap> Length( v );
##  3
##  ]]></Example>
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareAttribute( "Length", IsVectorObj );


#############################################################################
##
#A  ConstructingFilter( <v> )
#A  ConstructingFilter( <M> )
##
##  <#GAPDoc Label="ConstructingFilter">
##  <ManSection>
##  <Heading>ConstructingFilter</Heading>
##  <Attr Name="ConstructingFilter" Arg="v" Label="for a vector object"/>
##  <Attr Name="ConstructingFilter" Arg="M" Label="for a matrix object"/>
##
##  <Returns>a filter</Returns>
##  <Description>
##  Called with a vector object <A>v</A> or a matrix object <A>M</A>,
##  respectively,
##  <Ref Attr="ConstructingFilter" Label="for a vector object"/> returns
##  the filter <C>f</C> such that <Ref Oper="NewVector"/> or
##  <Ref Oper="NewMatrix"/>, respectively, called with <C>f</C> returns an
##  object in the representation of the argument.
##  Two vector or matrix objects have the same representation
##  if and only if they have the same
##  <Ref Attr="ConstructingFilter" Label="for a vector object"/> value.
##  For a list vector or list matrix,
##  the value is <Ref Filt="IsPlistRep"/> or the filter of its compressed
##  representation.
##  <P/>
##  If the value implies <Ref Filt="IsCopyable"/> then
##  mutable objects in this representation can be created,
##  otherwise all of them are immutable.
##  <P/>
##  <Example><![CDATA[
##  gap> M:= Matrix( IsGenericMatrixRep, GF(5), Z(5)^0 * [ [ 1, 2 ], [ 3, 4 ] ] );;
##  gap> ConstructingFilter( M );
##  <Representation "IsGenericMatrixRep">
##  gap> ConstructingFilter( IdentityMatrix( GF(4), 2 ) );
##  <Representation "Is8BitMatrixRep">
##  ]]></Example>
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareAttribute( "ConstructingFilter", IsVecOrMatObj );


#############################################################################
##
#A  CompatibleVectorFilter( <M> )
##
##  <#GAPDoc Label="CompatibleVectorFilter">
##  <ManSection>
##  <Heading>CompatibleVectorFilter</Heading>
##  <Attr Name="CompatibleVectorFilter" Arg="M" Label="for a matrix object"/>
##
##  <Returns>a filter</Returns>
##  <Description>
##  Called with a matrix or matrix object <A>M</A>,
##  <Ref Attr="CompatibleVectorFilter" Label="for a matrix object"/> returns
##  the representation of the vector objects that can be multiplied with
##  <A>M</A>,
##  as a <Ref Attr="ConstructingFilter" Label="for a vector object"/> value.
##  The constructors that take <A>M</A> as an example object for a vector,
##  such as <C>ZeroVector( n, </C><A>M</A><C> )</C>,
##  <C>Vector( list, </C><A>M</A><C> )</C>, and
##  <C>RowOfMatrix( </C><A>M</A><C>, i )</C>,
##  return vectors in this representation.
##  <P/>
##  The value is never <K>fail</K>:
##  a default method returns <Ref Filt="IsPlistVectorRep"/> for matrix
##  objects and <Ref Filt="IsPlistRep"/> for list matrices,
##  and a representation with its own vectors overrides it.
##  <P/>
##  <Example><![CDATA[
##  gap> M:= Matrix( IsGenericMatrixRep, GF(5), Z(5)^0 * [ [ 1, 2 ], [ 3, 4 ] ] );;
##  gap> CompatibleVectorFilter( M );
##  <Representation "IsPlistVectorRep">
##  gap> CompatibleVectorFilter( [ [ 1, 2 ], [ 3, 4 ] ] );
##  <Representation "IsPlistRep">
##  ]]></Example>
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareAttribute( "CompatibleVectorFilter", IsMatrixOrMatrixObj );


#############################################################################
##
##  List Like Operations for Vector Objects
##


#############################################################################
##
#O  \[\]( <v>, <i> )
#O  \[\]\:\=( <v>, <i>, <obj> )
#O  \{\}( <v>, <list> )
##
##  <#GAPDoc Label="ElementAccessVectorObj">
##  <ManSection>
##  <Heading>Element Access and Assignment for Vector Objects</Heading>
##
##  <Oper Name="\[\]" Arg="v,i" Label="for a vector object and an integer"/>
##  <Oper Name="\[\]\:\=" Arg="v,i,obj"
##   Label="for a vector object and an integer"/>
##  <Oper Name="\{\}" Arg="v,list" Label="for a vector object and a list"/>
##
##  <Description>
##  For a vector object <A>v</A> and a positive integer <A>i</A> that is
##  not larger than the length of <A>v</A>
##  (see <Ref Attr="Length" Label="for a vector object"/>),
##  <A>v</A><C>[</C><A>i</A><C>]</C> is the entry at position <A>i</A>.
##  <P/>
##  If <A>v</A> is mutable, <A>i</A> is as above, and <A>obj</A> is an object
##  from the base domain of <A>v</A> then
##  <A>v</A><C>[</C><A>i</A><C>]:= </C><A>obj</A> assigns <A>obj</A> to the
##  <A>i</A>-th position of <A>v</A>.
##  The representation and the base domain of <A>v</A> do not change.
##  <P/>
##  If <A>list</A> is a list of positive integers that are not larger than
##  the length of <A>v</A> then
##  <A>v</A><C>{</C><A>list</A><C>}</C> returns a new mutable vector object
##  in the same representation as <A>v</A>
##  (see <Ref Attr="ConstructingFilter" Label="for a vector object"/>)
##  that contains the <A>list</A><M>[ k ]</M>-th entry of <A>v</A> at
##  position <M>k</M>.
##  <P/>
##  If the global option <C>check</C> is set to <K>false</K> then
##  <Ref Oper="\[\]\:\=" Label="for a vector object and an integer"/>
##  need not perform consistency checks.
##  <P/>
##  There is no sublist assignment <Ref Oper="\{\}\:\="/>,
##  since <C>v{ [ 1 .. 3 ] }:= w{ [ 4 .. 6 ] }</C> creates an intermediate
##  object; use <Ref Oper="CopySubVector"/> instead.
##  <P/>
##  <Example><![CDATA[
##  gap> v:= Vector( IsPlistVectorRep, Rationals, [ 1, 2, 3 ] );;
##  gap> v[2];
##  2
##  gap> v[2]:= 5;;  Unpack( v );
##  [ 1, 5, 3 ]
##  gap> Unpack( v{ [ 3, 1 ] } );
##  [ 3, 1 ]
##  ]]></Example>
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareOperation( "[]", [ IsVectorObj, IsPosInt ] );

DeclareOperation( "[]:=", [ IsVectorObj, IsPosInt, IsObject ] );

DeclareOperation( "{}", [ IsVectorObj, IsList ] );


#############################################################################
##
##  <#GAPDoc Label="MatObj_PositionNonZero">
##  <ManSection>
##  <Oper Name="PositionNonZero" Arg="v" Label="for a vector object"/>
##
##  <Returns>An integer</Returns>
##  <Description>
##  Returns the index of the first entry in the vector object <A>v</A>
##  that is not zero.
##  If all entries are zero,
##  the function returns <C>Length(<A>v</A>) + 1</C>.
##  <Example><![CDATA[
##  gap> v:= Vector( IsPlistVectorRep, Rationals, [ 0, 0, 3 ] );;
##  gap> PositionNonZero( v );  PositionNonZero( ZeroVector( 3, v ) );
##  3
##  4
##  ]]></Example>
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareOperation( "PositionNonZero", [ IsVectorObj ] );


#############################################################################
##
##  <#GAPDoc Label="MatObj_PositionLastNonZero">
##  <ManSection>
##  <Oper Name="PositionLastNonZero" Arg="v"
##   Label="for a vector object"/>
##
##  <Returns>An integer</Returns>
##  <Description>
##  Returns the index of the last entry in the vector object <A>v</A>
##  that is not zero.
##  If all entries are zero, the function returns <M>0</M>.
##  <P/>
##  This operation is deprecated: it has no counterpart for list vectors.
##  For both kinds of vectors,
##  <C>First( [ Length( v ), Length( v ) - 1 .. 1 ], i -> not IsZero( v[i] ) )</C>
##  returns the same position, and <K>fail</K> for a zero vector.
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareOperation( "PositionLastNonZero", [ IsVectorObj ] );


#############################################################################
##
#O  ListOp( <v>[, <func>] )
##
##  <#GAPDoc Label="MatObj_ListOp">
##  <ManSection>
##  <Oper Name="ListOp" Arg="v[, func]"
##   Label="for vector object and function"/>
##
##  <Returns>A plain list</Returns>
##  <Description>
##  Applies the function <A>func</A> to each entry of the vector object
##  <A>v</A> and returns the results as a mutable plain list.
##  This allows for calling <Ref Func="List" Label="for a collection"/>
##  on vector objects.
##  <P/>
##  If the argument <A>func</A> is not given,
##  applies  <Ref Func="IdFunc"/> to all entries.
##  <Example><![CDATA[
##  gap> v:= Vector( IsPlistVectorRep, Rationals, [ 1, 2, 3 ] );;
##  gap> List( v, x -> x^2 );
##  [ 1, 4, 9 ]
##  ]]></Example>
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareOperation( "ListOp", [ IsVectorObj ] );
DeclareOperation( "ListOp", [ IsVectorObj, IsFunction ] );


#############################################################################
##
#O  Unpack( <v> )
#O  Unpack( <M> )
##
##  <#GAPDoc Label="Unpack">
##  <ManSection>
##  <Heading>Unpack</Heading>
##  <Oper Name="Unpack" Arg="v" Label="for a vector object"/>
##  <Oper Name="Unpack" Arg="M" Label="for a matrix object"/>
##
##  <Returns>A plain list</Returns>
##  <Description>
##  Returns a new mutable plain list (see <Ref Filt="IsPlistRep"/>)
##  containing the entries of the vector or vector object <A>v</A>
##  or of the matrix or matrix object <A>M</A>, respectively.
##  In the case of a matrix, the result is a plain list of plain lists.
##  <P/>
##  Changing the result does not change <A>v</A> or <A>M</A>, respectively.
##  The entries themselves are not copied.
##  <P/>
##  This is the way to turn a vector or matrix object into a list vector or
##  list matrix,
##  see Section <Ref Sect="How to Write Code for Vector and Matrix Objects"/>.
##  <Example><![CDATA[
##  gap> M:= Matrix( IsGenericMatrixRep, Rationals, [ [ 1, 2 ], [ 3, 4 ] ] );;
##  gap> L:= Unpack( M );
##  [ [ 1, 2 ], [ 3, 4 ] ]
##  gap> IsPlistRep( L );  IsMatrix( L );
##  true
##  true
##  ]]></Example>
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
##  Note that 'AsList' would not be suitable in the case of vector objects
##  because its result would be immutable.
##
DeclareOperation( "Unpack", [ IsVecOrMatObj ] );
#DeclareOperation( "Unpack", [ IsVectorObj ] );
#DeclareOperation( "Unpack", [ IsMatrixOrMatrixObj ] );


#############################################################################
##
##  <#GAPDoc Label="MatObj_ConcatenationOfVectors">
##  <ManSection>
##  <Heading>ConcatenationOfVectors</Heading>
##  <Func Name="ConcatenationOfVectors" Arg="v1,v2,..."
##   Label="for arbitrary many vector objects"/>
##  <Func Name="ConcatenationOfVectors" Arg="vlist"
##   Label="for a list of vector objects"/>
##
##  <Returns>a vector object</Returns>
##
##  <Description>
##  Returns a new mutable vector object in the representation and over the
##  base domain of <A>v1</A>
##  or of the first entry of the nonempty list <A>vlist</A>,
##  respectively,
##  whose entries are those of the given vector objects, one after the other.
##  The given vector objects must have the same representation and equal
##  base domains.
##  <P/>
##  (Note that <Ref Func="Concatenation" Label="for several lists"/>
##  is a function for which no methods can be installed.)
##  <Example><![CDATA[
##  gap> v:= Vector( IsPlistVectorRep, Rationals, [ 1, 2 ] );;
##  gap> Unpack( ConcatenationOfVectors( v, Vector( [ 3 ], v ), v ) );
##  [ 1, 2, 3, 1, 2 ]
##  ]]></Example>
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareGlobalFunction( "ConcatenationOfVectors" );


#############################################################################
##
##  <#GAPDoc Label="MatObj_ExtractSubVector">
##  <ManSection>
##  <Oper Name="ExtractSubVector" Arg="v,l"/>
##
##  <Returns>a vector object</Returns>
##
##  <Description>
##  Returns a new mutable vector object of the same vector representation
##  as <A>v</A>, containing the entries of <A>v</A> at the positions in
##  the list <A>l</A>.
##  <P/>
##  This is the same as <A>v</A><C>{</C><A>l</A><C>}</C>,
##  the name <Ref Oper="ExtractSubVector"/> was introduced in analogy to
##  <Ref Oper="ExtractSubMatrix"/>, for which no equivalent syntax using
##  curly brackets is available.
##  <Example><![CDATA[
##  gap> v:= Vector( IsPlistVectorRep, Rationals, [ 1, 2, 3, 4 ] );;
##  gap> Unpack( ExtractSubVector( v, [ 2 .. 4 ] ) );
##  [ 2, 3, 4 ]
##  ]]></Example>
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareOperationKernel( "ExtractSubVector",
    [ IsRowVectorOrVectorObj, IsList ], EXTRACT_SUB_VECTOR );


#############################################################################
##
##  Arithmetical operations for vector objects
##


#############################################################################
##
#O  AddVector( <dst>, <src>[, <mul>[, <from>, <to>]] )
#O  AddVector( <dst>, <mul>, <src>[, <from>, <to>] )
##
##  <#GAPDoc Label="MatObj_AddVector">
##  <ManSection>
##  <Oper Name="AddVector" Arg='dst, src[, mul[, from, to]]'
##   Label="for two vector objects"/>
##  <Oper Name="AddVector" Arg='dst, mul, src[, from, to]'
##   Label="for two vector objects and a scalar"/>
##
##  <Returns>nothing</Returns>
##
##  <Description>
##  Called with two vector objects <A>dst</A> and <A>src</A>,
##  this function replaces the entries of <A>dst</A> in-place
##  by the entries of the sum <A>dst</A><C> + </C><A>src</A>.
##  <P/>
##  If a scalar <A>mul</A> is given as the third or second argument,
##  respectively, then the entries of <A>dst</A> get replaced by those of
##  <A>dst</A><C> + </C><A>src</A><C> * </C><A>mul</A> or
##  <A>dst</A><C> + </C><A>mul</A><C> * </C><A>src</A>, respectively.
##  <P/>
##  If the optional parameters <A>from</A> and <A>to</A> are given then
##  only the index range <C>[<A>from</A>..<A>to</A>]</C> is guaranteed to be
##  affected.
##  Other indices <E>may</E> be affected, if it is more convenient to do so.
##  This can be helpful if entries of <A>src</A> are known to be zero.
##  <P/>
##  If <A>from</A> is bigger than <A>to</A>, the operation does nothing.
##  <P/>
##  As for <C>+</C>, the two vectors must be of one kind, and vector objects
##  must have the same representation and equal base domains.
##  <Example><![CDATA[
##  gap> v:= Vector( IsPlistVectorRep, Rationals, [ 1, 2, 3 ] );;
##  gap> w:= Vector( [ 1, 1, 1 ], v );;
##  gap> AddVector( v, w, 2 );  Unpack( v );
##  [ 3, 4, 5 ]
##  gap> AddVector( v, -1, w );  Unpack( v );
##  [ 2, 3, 4 ]
##  ]]></Example>
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareOperation( "AddVector",
  [ IsVectorObj and IsMutable, IsVectorObj ] );
DeclareOperation( "AddVector",
  [ IsVectorObj and IsMutable,  IsVectorObj, IsObject ] );
DeclareOperation( "AddVector",
  [ IsVectorObj and IsMutable, IsObject, IsVectorObj ] );
DeclareOperation( "AddVector",
  [ IsVectorObj and IsMutable, IsVectorObj, IsObject, IsPosInt, IsPosInt ] );
DeclareOperation( "AddVector",
  [ IsVectorObj and IsMutable, IsObject, IsVectorObj, IsPosInt, IsPosInt ] );


#############################################################################
##
#O  MultVector( <v>, <mul>[, <from>, <to>] )
#O  MultVectorLeft( <v>, <mul>[, <from>, <to>] )
#O  MultVectorRight( <v>, <mul>[, <from>, <to>] )
##
##  <#GAPDoc Label="MatObj_MultVectorLeft">
##  <ManSection>
##  <Oper Name="MultVector" Arg='v, mul[, from, to]'
##   Label="for a vector object"/>
##  <Oper Name="MultVectorLeft" Arg='v, mul[, from, to]'
##   Label="for a vector object"/>
##  <Oper Name="MultVectorRight" Arg='v, mul[, from, to]'
##   Label="for a vector object"/>
##
##  <Returns>nothing</Returns>
##
##  <Description>
##  These operations multiply <A>v</A> by <A>mul</A> in-place
##  where <Ref Oper="MultVectorLeft" Label="for a vector object"/>
##  multiplies with <A>mul</A> from the left
##  and <Ref Oper="MultVectorRight" Label="for a vector object"/>
##  does so from the right.
##  <P/>
##  <Ref Oper="MultVector" Label="for a vector object"/>
##  is a synonym for
##  <Ref Oper="MultVectorLeft" Label="for a vector object"/>,
##  because scalars are usually applied to row vectors from the left:
##  <M>a \cdot v = a \cdot [v_1, ..., v_n] = [a \cdot v_1, ..., a \cdot v_n]</M>.
##  <P/>
##  If the optional parameters <A>from</A> and <A>to</A> are given then
##  only the index range <C>[<A>from</A>..<A>to</A>]</C> is guaranteed to be
##  affected. Other indices <E>may</E> be affected, if it is more convenient
##  to do so.
##  This can be helpful if entries of <A>v</A> are known to be zero.
##  If <A>from</A> is bigger than <A>to</A>, the operation does nothing.
##  <Example><![CDATA[
##  gap> v:= Vector( IsPlistVectorRep, Rationals, [ 1, 2, 3 ] );;
##  gap> MultVector( v, 2 );  Unpack( v );
##  [ 2, 4, 6 ]
##  ]]></Example>
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareOperation( "MultVectorLeft",
  [ IsVectorObj and IsMutable, IsObject ] );
DeclareOperation( "MultVectorLeft",
  [ IsVectorObj and IsMutable, IsObject, IsInt, IsInt ] );

DeclareOperation( "MultVectorRight",
  [ IsVectorObj and IsMutable, IsObject ] );
DeclareOperation( "MultVectorRight",
  [ IsVectorObj and IsMutable, IsObject, IsInt, IsInt ] );


# This is defined for two vectors of equal length,
# it returns the standard scalar product.
# (The documentation is in the section about arithm. operations.)
DeclareOperation( "ScalarProduct", [ IsVectorObj, IsVectorObj ] );


#############################################################################
##
#O  ZeroVector( <filt>, <R>, <len> )
#O  ZeroVector( <R>, <len> )
#O  ZeroVector( <len>, <v> )
#O  ZeroVector( <len>, <M> )
##
##  <#GAPDoc Label="VectorObj_ZeroVector">
##  <ManSection>
##  <Heading>ZeroVector</Heading>
##  <Oper Name="ZeroVector" Arg="len,v" Label="for length and vector object"/>
##  <Oper Name="ZeroVector" Arg="len,M" Label="for length and matrix object"/>
##  <Oper Name="ZeroVector" Arg="filt,R,len" Label="for filter, base domain and length"/>
##  <Oper Name="ZeroVector" Arg="R,len" Label="for base domain and length"/>
##
##  <Returns>a vector object</Returns>
##  <Description>
##  For a vector or vector object <A>v</A> and a nonnegative integer
##  <A>len</A>,
##  this operation returns a new zero vector of length <A>len</A>
##  of the same kind, in the same representation, and over the same base
##  domain as <A>v</A>.
##  <P/>
##  For a matrix or matrix object <A>M</A> and a nonnegative integer
##  <A>len</A>,
##  this operation returns a new zero vector of length <A>len</A>
##  over the base domain of <A>M</A>, in the representation given by the
##  <Ref Attr="CompatibleVectorFilter" Label="for a matrix object"/> value
##  of <A>M</A>.
##  For <A>len</A> equal to the number of rows of <A>M</A>,
##  the result can be multiplied with <A>M</A> from the left.
##  <P/>
##  For a filter <A>filt</A>, a semiring <A>R</A> and a nonnegative integer
##  <A>len</A>,
##  this operation returns a new zero vector object of length <A>len</A>
##  over <A>R</A> in the representation <A>filt</A>.
##  If only <A>R</A> and <A>len</A> are given,
##  then &GAP; chooses a representation.
##  <P/>
##  If the <Ref Attr="ConstructingFilter" Label="for a vector object"/>
##  value of the result implies <Ref Filt="IsCopyable"/> then the result is
##  mutable.
##  <P/>
##  Default methods for
##  <Ref Oper="ZeroVector" Label="for filter, base domain and length"/>
##  delegate to <Ref Oper="NewZeroVector"/>.
##  <Example><![CDATA[
##  gap> M:= Matrix( IsGenericMatrixRep, GF(5), Z(5)^0 * [ [ 1, 2 ], [ 3, 4 ] ] );;
##  gap> v:= ZeroVector( 2, M );
##  <plist vector over GF(5) of length 2>
##  gap> v[1]:= Z(5)^0;;  Unpack( v * M );
##  [ Z(5)^0, Z(5) ]
##  gap> ZeroVector( 3, Unpack( M ) );  # compressed, as 5 <= 256
##  [ 0*Z(5), 0*Z(5), 0*Z(5) ]
##  ]]></Example>
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareOperation( "ZeroVector", [ IsOperation, IsSemiring, IsInt ] );
DeclareOperation( "ZeroVector", [ IsSemiring, IsInt ] );
DeclareOperation( "ZeroVector", [ IsInt, IsVecOrMatObj ] );
#DeclareOperation( "ZeroVector", [ IsInt, IsVectorObj ] );
#DeclareOperation( "ZeroVector", [ IsInt, IsMatrixOrMatrixObj ] );


#############################################################################
##
#O  StandardBasisVector( <filt>, <R>, <len>, <i> )
#O  StandardBasisVector( <R>, <len>, <i> )
#O  StandardBasisVector( <len>, <v>, <i> )
#O  StandardBasisVector( <len>, <M>, <i> )
##
##  <#GAPDoc Label="StandardBasisVector">
##  <ManSection>
##  <Oper Name="StandardBasisVector" Arg="len,v,i"
##   Label="for length and vector object"/>
##  <Oper Name="StandardBasisVector" Arg="len,M,i"
##   Label="for length and matrix object"/>
##  <Oper Name="StandardBasisVector" Arg="filt,R,len,i"
##   Label="for filter, base domain, length, and position"/>
##  <Oper Name="StandardBasisVector" Arg="R,len,i"
##   Label="for base domain, length, and position"/>
##
##  <Returns>a vector object</Returns>
##  <Description>
##  These operations return a new vector of length <A>len</A>
##  containing the identity at position <A>i</A>
##  and zeros at the other positions.
##  The kind, the representation and the base domain of the result
##  are determined as for <Ref Oper="ZeroVector" Label="for length and vector object"/>:
##  from the vector or vector object <A>v</A>,
##  from the matrix or matrix object <A>M</A>
##  (via <Ref Attr="CompatibleVectorFilter" Label="for a matrix object"/>),
##  or from the filter <A>filt</A> and the semiring <A>R</A>.
##  If only <A>R</A>, <A>len</A>, and <A>i</A> are given,
##  then &GAP; chooses a representation.
##  <P/>
##  If the <Ref Attr="ConstructingFilter" Label="for a vector object"/>
##  value of the result implies <Ref Filt="IsCopyable"/> then the result is
##  mutable.
##  <P/>
##  <Example><![CDATA[
##  gap> v:= StandardBasisVector( IsZmodnZVectorRep, Integers mod 6, 5, 3 );
##  <vector mod 6: [ 0, 0, 1, 0, 0 ]>
##  gap> StandardBasisVector( 4, v, 1 );
##  <vector mod 6: [ 1, 0, 0, 0 ]>
##  gap> v:= StandardBasisVector( IsPlistRep, GF(2), 5, 3 );
##  [ 0*Z(2), 0*Z(2), Z(2)^0, 0*Z(2), 0*Z(2) ]
##  gap> StandardBasisVector( 4, v, 1 );
##  <a GF2 vector of length 4>
##  gap> M:= IdentityMatrix( IsGenericMatrixRep, Rationals, 3 );;
##  gap> Unpack( StandardBasisVector( 3, M, 2 ) * M );
##  [ 0, 1, 0 ]
##  ]]></Example>
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareOperation( "StandardBasisVector",
    [ IsOperation, IsSemiring, IsPosInt, IsPosInt ] );
DeclareOperation( "StandardBasisVector", [ IsSemiring, IsPosInt, IsPosInt ] );
DeclareOperation( "StandardBasisVector",
    [ IsPosInt, IsVecOrMatObj, IsPosInt ] );


#############################################################################
##
#O  Vector( <filt>, <R>, <list> )
#O  Vector( <filt>, <R>, <v> )
#O  Vector( <R>, <list> )
#O  Vector( <R>, <v> )
#O  Vector( <list>, <v> )
#O  Vector( <v1>, <v2> )
##
##  <#GAPDoc Label="Vector">
##  <ManSection>
##  <Heading>Vector</Heading>
##  <Oper Name="Vector" Arg='list,example_vecobj'
##   Label="for a list and a vector object"/>
##  <Oper Name="Vector" Arg='vecobj,example_vecobj'
##   Label="for two vector objects"/>
##  <Oper Name="Vector" Arg='list,example_mat'
##   Label="for a list and a matrix or matrix object"/>
##  <Oper Name="Vector" Arg='vecobj,example_mat'
##   Label="for a vector object and a matrix or matrix object"/>
##  <Oper Name="Vector" Arg='[filt,]R,list'
##   Label="for filter, base domain, and list"/>
##  <Oper Name="Vector" Arg='[filt,]R,vecobj'
##   Label="for filter, base domain, and vector object"/>
##  <Oper Name="Vector" Arg='list'
##   Label="for a list"/>
##
##  <Returns>a vector object</Returns>
##  <Description>
##  If a vector or vector object <A>example_vecobj</A> is given as the
##  second argument,
##  then the result has the entries given by the first argument
##  (a list <A>list</A> or a vector object <A>vecobj</A>),
##  and the kind, the
##  <Ref Attr="ConstructingFilter" Label="for a vector object"/> value, and
##  the <Ref Attr="BaseDomain" Label="for a vector object"/> value of
##  <A>example_vecobj</A>.
##  <P/>
##  If a matrix or matrix object <A>example_mat</A> is given as the second
##  argument, then the result has the entries given by the first argument,
##  the base domain of <A>example_mat</A>, and the
##  <Ref Attr="CompatibleVectorFilter" Label="for a matrix object"/> value of
##  <A>example_mat</A> as its
##  <Ref Attr="ConstructingFilter" Label="for a vector object"/> value,
##  so that it can be multiplied with <A>example_mat</A>.
##  <P/>
##  If the second argument is a plain list over a finite field then the
##  result is a compressed vector, unless this would need a field with more
##  than 256 elements.
##  The same holds for the vectors returned by
##  <Ref Oper="ZeroVector" Label="for length and vector object"/> and
##  <Ref Oper="StandardBasisVector" Label="for length and vector object"/>,
##  and for the rows of the matrices returned by
##  <Ref Oper="Matrix" Label="for a list, ncols, and a matrix object"/> and
##  <Ref Oper="ZeroMatrix" Label="for dimensions and matrix object"/>.
##  <P/>
##  The variants without an example object are meant for creating the first
##  object of a computation.
##  The base domain of the result is the given semiring <A>R</A>,
##  or it is guessed from <A>list</A>;
##  the representation is the given filter <A>filt</A>,
##  or &GAP; chooses one.
##  Note that <C>Vector( BaseDomain( </C><A>v</A><C> ), </C><A>list</A><C> )</C>
##  need not return a vector in the representation of <A>v</A>,
##  see the example below.
##  <P/>
##  An error is raised if an entry does not lie in the base domain of the
##  result.
##  The exception is a plain list matrix <A>example_mat</A>,
##  whose base domain is known only after looking at all its entries:
##  if it is over a finite field then the entries need only be finite field
##  elements of its characteristic, otherwise they are not checked.
##  If the global option <C>check</C> is set to <K>false</K> then
##  <Ref Oper="Vector" Label="for filter, base domain, and list"/>
##  need not perform consistency checks.
##  <P/>
##  The result is always a new object: later changes of <A>list</A> or
##  <A>vecobj</A> do not affect it.
##  It is mutable, also if <A>list</A> or <A>vecobj</A> is immutable,
##  except if its
##  <Ref Attr="ConstructingFilter" Label="for a vector object"/> value
##  does not imply <Ref Filt="IsCopyable"/>.
##  Use <Ref Func="MakeImmutable"/> to make it immutable.
##  <P/>
##  Default methods for
##  <Ref Oper="Vector" Label="for filter, base domain, and list"/>
##  delegate to <Ref Oper="NewVector"/>.
##  <P/>
##  <Example><![CDATA[
##  gap> R:= Integers mod 8;;
##  gap> v:= Vector( IsZmodnZVectorRep, R, [ 1, 2, 3 ] );
##  <vector mod 8: [ 1, 2, 3 ]>
##  gap> Vector( [ 4, 5, 6 ], v );
##  <vector mod 8: [ 4, 5, 6 ]>
##  gap> Vector( BaseDomain( v ), [ 4, 5, 6 ] * One( R ) );
##  <plist vector over (Integers mod 8) of length 3>
##  gap> M:= Matrix( IsGenericMatrixRep, GF(5), Z(5)^0 * [ [ 1, 2 ], [ 3, 4 ] ] );;
##  gap> w:= Vector( Z(5)^0 * [ 1, 0 ], M );
##  <plist vector over GF(5) of length 2>
##  gap> Unpack( w * M );
##  [ Z(5)^0, Z(5) ]
##  ]]></Example>
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareOperation( "Vector", [ IsOperation, IsSemiring, IsList ] );
DeclareOperation( "Vector", [ IsOperation, IsSemiring, IsVectorObj ] );
DeclareOperation( "Vector", [ IsSemiring, IsList ] );
DeclareOperation( "Vector", [ IsSemiring, IsVectorObj ] );
DeclareOperation( "Vector", [ IsList, IsVectorObj ] );
DeclareOperation( "Vector", [ IsVectorObj, IsVectorObj ] );
DeclareOperation( "Vector", [ IsList ] );


#############################################################################
##
#O  NewVector( <filt>, <R>, <list> )
#O  NewZeroVector( <filt>, <R>, <n> )
##
##  <#GAPDoc Label="NewVector">
##  <ManSection>
##  <Heading>NewVector and NewZeroVector</Heading>
##  <Oper Name="NewVector" Arg='filt,R,list'/>
##  <Oper Name="NewZeroVector" Arg='filt,R,n'/>
##
##  <Description>
##  For a filter <A>filt</A>, a semiring <A>R</A>, and a list <A>list</A>
##  of elements that belong to <A>R</A>,
##  <Ref Oper="NewVector"/> returns a vector object which has
##  the <Ref Attr="ConstructingFilter" Label="for a vector object"/>
##  <A>filt</A>,
##  the <Ref Attr="BaseDomain" Label="for a vector object"/> <A>R</A>,
##  and the entries in <A>list</A>.
##  The list <A>list</A> is guaranteed not to be changed by this operation.
##  <P/>
##  If the global option <C>check</C> is set to <K>false</K> then
##  <Ref Oper="NewVector"/> need not perform consistency checks.
##  <P/>
##  Similarly, <Ref Oper="NewZeroVector"/> returns a vector object
##  of length <A>n</A> which has <A>filt</A> and <A>R</A> as
##  <Ref Attr="ConstructingFilter" Label="for a vector object"/> and
##  <Ref Attr="BaseDomain" Label="for a vector object"/> values,
##  and contains the zero of <A>R</A> in each position.
##  <P/>
##  The returned object is mutable if and only if <A>filt</A> implies
##  <Ref Filt="IsCopyable"/>.
##  <P/>
##  These are tag based operations (see <Ref Func="InstallTagBasedMethod"/>)
##  that representations install methods for;
##  other code calls <Ref Oper="Vector" Label="for a list and a vector object"/>
##  and <Ref Oper="ZeroVector" Label="for length and vector object"/>.
##  <Example><![CDATA[
##  gap> NewVector( IsPlistVectorRep, Rationals, [ 1, 2 ] );
##  <plist vector over Rationals of length 2>
##  ]]></Example>
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareTagBasedOperation( "NewVector", [ IsOperation, IsSemiring, IsList ] );

DeclareTagBasedOperation( "NewZeroVector",
    [ IsOperation, IsSemiring, IsInt ] );


#############################################################################
##
#O  NewMatrix( <filt>, <R>, <ncols>, <list> )
#O  NewZeroMatrix( <filt>, <R>, <m>, <n> )
#O  NewIdentityMatrix( <filt>, <R>, <n> )
##
##  <#GAPDoc Label="NewMatrix">
##  <ManSection>
##  <Heading>NewMatrix, NewZeroMatrix, NewIdentityMatrix</Heading>
##  <Oper Name="NewMatrix" Arg='filt,R,ncols,list'/>
##  <Oper Name="NewZeroMatrix" Arg='filt,R,m,n'/>
##  <Oper Name="NewIdentityMatrix" Arg='filt,R,n'/>
##
##  <Description>
##  For a filter <A>filt</A>, a semiring <A>R</A>,
##  a nonnegative integer <A>ncols</A>, and a list <A>list</A>,
##  <Ref Oper="NewMatrix"/> returns a matrix object which has
##  the <Ref Attr="ConstructingFilter" Label="for a matrix object"/>
##  <A>filt</A>,
##  the <Ref Attr="BaseDomain" Label="for a matrix object"/> <A>R</A>,
##  <A>ncols</A> columns
##  (see <Ref Attr="NumberColumns" Label="for a matrix object"/>),
##  and the entries described by <A>list</A>,
##  which can be either a plain list of vector objects of length <A>ncols</A>
##  or a plain list of plain lists of length <A>ncols</A>
##  or a plain list of length a multiple of <A>ncols</A> containing the
##  entries in row major order.
##  The list <A>list</A> is guaranteed not to be changed by this operation.
##  <P/>
##  The entries must lie in <A>R</A>.
##  If <A>list</A> contains vector objects, they are copied.
##  <P/>
##  If the global option <C>check</C> is set to <K>false</K> then
##  <Ref Oper="NewMatrix"/> need not perform consistency checks.
##  <P/>
##  Similarly, <Ref Oper="NewZeroMatrix"/> returns a zero matrix
##  object with <A>m</A> rows and <A>n</A> columns
##  which has <A>filt</A> and <A>R</A> as
##  <Ref Attr="ConstructingFilter" Label="for a matrix object"/> and
##  <Ref Attr="BaseDomain" Label="for a matrix object"/> values.
##  <P/>
##  Similarly, <Ref Oper="NewIdentityMatrix"/> returns an identity
##  matrix object with <A>n</A> rows and columns
##  which has <A>filt</A> and <A>R</A> as
##  <Ref Attr="ConstructingFilter" Label="for a matrix object"/> and
##  <Ref Attr="BaseDomain" Label="for a matrix object"/> values,
##  and contains the identity element of <A>R</A> in the diagonal
##  and the zero of <A>R</A> in each off-diagonal position.
##  <P/>
##  The returned object is mutable if and only if <A>filt</A> implies
##  <Ref Filt="IsCopyable"/>.
##  <P/>
##  These are tag based operations (see <Ref Func="InstallTagBasedMethod"/>)
##  that representations install methods for;
##  other code calls
##  <Ref Oper="Matrix" Label="for a list, ncols, and a matrix object"/>,
##  <Ref Oper="ZeroMatrix" Label="for dimensions and matrix object"/>, and
##  <Ref Oper="IdentityMatrix" Label="for dimension and matrix object"/>.
##  <Example><![CDATA[
##  gap> NewMatrix( IsGenericMatrixRep, Rationals, 2, [ 1, 2, 3, 4 ] );
##  <2x2 generic matrix over Rationals>
##  gap> NewZeroMatrix( IsGenericMatrixRep, Rationals, 0, 2 );
##  <0x2 generic matrix over Rationals>
##  ]]></Example>
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareTagBasedOperation( "NewMatrix",
    [ IsOperation, IsSemiring, IsInt, IsList] );

DeclareTagBasedOperation( "NewZeroMatrix",
    [ IsOperation, IsSemiring, IsInt, IsInt ] );

DeclareTagBasedOperation( "NewIdentityMatrix",
    [ IsOperation, IsSemiring, IsInt ] );


#############################################################################
##
#O  ChangedBaseDomain( <v>, <R> )
#O  ChangedBaseDomain( <M>, <R> )
##
##  <#GAPDoc Label="ChangedBaseDomain">
##  <ManSection>
##  <Heading>ChangedBaseDomain</Heading>
##  <Oper Name="ChangedBaseDomain" Arg='v,R' Label="for a vector object"/>
##  <Oper Name="ChangedBaseDomain" Arg='M,R' Label="for a matrix object"/>
##
##  <Description>
##  For a vector object <A>v</A> (a matrix object <A>M</A>)
##  and a semiring <A>R</A>,
##  <Ref Oper="ChangedBaseDomain" Label="for a vector object"/> returns
##  a new vector object (matrix object)
##  with <Ref Attr="BaseDomain" Label="for a vector object"/> value <A>R</A>
##  and the same entries as <A>v</A> (<A>M</A>).
##  An error is raised if an entry does not lie in <A>R</A>.
##  The result has the representation of <A>v</A> (<A>M</A>)
##  if this representation admits the base domain <A>R</A>.
##  Otherwise &GAP; chooses a representation of the same kind:
##  the result is a matrix object if and only if <A>M</A> is one.
##  A list matrix is compressed if <A>R</A> is a field with at most 256
##  elements, and becomes a plain list otherwise.
##  <P/>
##  The result is mutable if and only if <A>v</A> (<A>M</A>) is mutable.
##  <P/>
##  To change the base domain to that of another object <C>B</C>,
##  together with the representation,
##  use <C>Matrix( </C><A>M</A><C>, B )</C> or
##  <C>Vector( </C><A>v</A><C>, B )</C>.
##  <Example><![CDATA[
##  gap> M:= Matrix( IsGenericMatrixRep, GF(2), Z(2) * [ [ 1, 0 ], [ 1, 1 ] ] );;
##  gap> N:= ChangedBaseDomain( M, GF(4) );
##  <2x2 generic matrix over GF(2^2)>
##  gap> Unpack( N ) = Unpack( M );
##  true
##  ]]></Example>
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareOperation( "ChangedBaseDomain", [ IsVecOrMatObj, IsSemiring ] );
#DeclareOperation( "ChangedBaseDomain", [ IsVectorObj, IsSemiring ] );
#DeclareOperation( "ChangedBaseDomain", [ IsMatrixOrMatrixObj, IsSemiring ] );


#############################################################################
##
#O  Randomize( [Rs, ]v )
#O  Randomize( [Rs, ]M )
##
##  <#GAPDoc Label="Randomize">
##  <ManSection>
##  <Heading>Randomize</Heading>
##  <Oper Name="Randomize" Arg="[Rs,]v" Label="for a vector object"/>
##  <Oper Name="Randomize" Arg="[Rs,]M" Label="for a matrix object"/>
##  <Description>
##  Replaces every entry in the mutable vector object <A>v</A>
##  or matrix object <A>M</A>, respectively, with
##  a random one from the base domain of <A>v</A> or <A>M</A>,
##  respectively, and returns the argument.
##  <P/>
##  If given, the random source <A>Rs</A> is used to compute the
##  random elements.
##  Note that in this case,
##  a <Ref Oper="Random" Label="for random source and collection"/>
##  method must be available that takes a random source as its first
##  argument and the base domain as its second argument.
##  <Example><![CDATA[
##  gap> M:= ZeroMatrix( IsGenericMatrixRep, GF(5), 2, 3 );;
##  gap> Randomize( RandomSource( IsMersenneTwister, 1 ), M );;
##  gap> ForAll( Concatenation( Unpack( M ) ), x -> x in GF(5) );
##  true
##  ]]></Example>
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareOperation( "Randomize", [ IsVectorObj and IsMutable ] );
DeclareOperation( "Randomize", [ IsRandomSource, IsVectorObj and IsMutable ] );
DeclareOperation( "Randomize", [ IsMatrixOrMatrixObj and IsMutable ] );
DeclareOperation( "Randomize", [ IsRandomSource, IsMatrixOrMatrixObj and IsMutable ] );


#############################################################################
##
#O  CopySubVector( <src>, <dst>, <scols>, <dcols> )
##
##  <#GAPDoc Label="CopySubVector">
##  <ManSection>
##  <Oper Name="CopySubVector" Arg='src, dst, scols, dcols'/>
##
##  <Returns>nothing</Returns>
##
##  <Description>
##  For two vectors or vector objects <A>src</A> and <A>dst</A>
##  of one kind,
##  such that <A>dst</A> is mutable,
##  and two lists <A>scols</A> and <A>dcols</A> of positions,
##  <Ref Oper="CopySubVector"/> assigns the entries
##  <A>src</A><C>{ </C><A>scols</A><C> }</C>
##  (see <Ref Oper="ExtractSubVector"/>)
##  to the positions <A>dcols</A> in <A>dst</A>,
##  without creating an intermediate object.
##  Vector objects must have the same representation and equal base
##  domains.
##  <P/>
##  For some representations, such as compressed vectors,
##  this is much faster if <A>scols</A> and <A>dcols</A> are ranges
##  with increment 1.
##  <P/>
##  If the global option <C>check</C> is set to <K>false</K> then
##  <Ref Oper="CopySubVector"/> need not perform consistency checks.
##  <Example><![CDATA[
##  gap> v:= Vector( IsPlistVectorRep, Rationals, [ 1, 2, 3, 4 ] );;
##  gap> w:= ZeroVector( 4, v );;
##  gap> CopySubVector( v, w, [ 1 .. 2 ], [ 3 .. 4 ] );  Unpack( w );
##  [ 0, 0, 1, 2 ]
##  ]]></Example>
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareOperationKernel( "CopySubVector",
    [ IsRowVectorOrVectorObj, IsRowVectorOrVectorObj and IsMutable,
      IsList, IsList ], COPY_SUB_VECTOR );


#############################################################################
##
##  <#GAPDoc Label="MatObj_WeightOfVector">
##  <ManSection>
##  <Oper Name="WeightOfVector" Arg="v" Label="for a vector object"/>
##  <Returns>an integer</Returns>
##  <Description>
##  returns the Hamming weight of the vector object <A>v</A>,
##  i.e., the number of nonzero entries in <A>v</A>.
##  <Example><![CDATA[
##  gap> v:= Vector( IsPlistVectorRep, GF(3), Z(3) * [ 1, 0, 2, 0 ] );;
##  gap> WeightOfVector( v );
##  2
##  ]]></Example>
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareOperation( "WeightOfVector", [ IsVectorObj ] );


#############################################################################
##
##  <#GAPDoc Label="MatObj_DistanceOfVectors">
##  <ManSection>
##  <Oper Name="DistanceOfVectors" Arg="v1,v2"
##   Label="for two vector objects"/>
##  <Returns>an integer</Returns>
##  <Description>
##  returns the Hamming distance of the vector objects <A>v1</A> and
##  <A>v2</A>, i.e., the number of entries in which the vectors differ.
##  The vectors must have equal length,
##  the same representation, and equal base domains.
##  <Example><![CDATA[
##  gap> v:= Vector( IsPlistVectorRep, GF(3), Z(3) * [ 1, 0, 2, 0 ] );;
##  gap> DistanceOfVectors( v, ZeroVector( 4, v ) );
##  2
##  ]]></Example>
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareOperation( "DistanceOfVectors", [ IsVectorObj, IsVectorObj ] );


#############################################################################
##
#O  ExtractSubMatrix( <M>, <rows>, <cols> )
##
##  <#GAPDoc Label="ExtractSubMatrix">
##  <ManSection>
##  <Oper Name="ExtractSubMatrix" Arg='M, rows, cols'/>
##
##  <Description>
##  Returns a new matrix with the entries of <A>M</A> in the rows at the
##  positions in the list <A>rows</A> and the columns at the positions in
##  the list <A>cols</A>, in the given order.
##  For a list matrix, this is <A>M</A><C>{</C><A>rows</A><C>}{</C><A>cols</A><C>}</C>.
##  The result has the kind, representation and base domain of <A>M</A>.
##  Removing rows or columns from a matrix object is done this way.
##  <P/>
##  If the <Ref Attr="ConstructingFilter" Label="for a matrix object"/>
##  value of the result implies <Ref Filt="IsCopyable"/> then the result is
##  fully mutable.
##  <Example><![CDATA[
##  gap> M:= Matrix( IsGenericMatrixRep, Rationals, [ [ 1, 2, 3 ], [ 4, 5, 6 ] ] );;
##  gap> Unpack( ExtractSubMatrix( M, [ 2 ], [ 3, 1 ] ) );
##  [ [ 6, 4 ] ]
##  ]]></Example>
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareOperationKernel( "ExtractSubMatrix",
    [ IsMatrixOrMatrixObj, IsList, IsList ], EXTRACT_SUB_MATRIX );


#############################################################################
##
#O  MutableCopyMatrix( <M> )
##
##  <#GAPDoc Label="MutableCopyMatrix">
##  <ManSection>
##  <Oper Name="MutableCopyMatrix" Arg='M' Label="for a matrix object"/>
##
##  <Description>
##  For a matrix or matrix object <A>M</A>, this operation returns a fully
##  mutable copy of <A>M</A>, with the same
##  <Ref Attr="ConstructingFilter" Label="for a matrix object"/> and
##  <Ref Attr="BaseDomain" Label="for a matrix object"/> values.
##  <Example><![CDATA[
##  gap> M:= Matrix( IsGenericMatrixRep, Rationals, [ [ 1, 2 ], [ 3, 4 ] ] );;
##  gap> MakeImmutable( M );;  N:= MutableCopyMatrix( M );;
##  gap> N[1,1]:= 0;;  Unpack( N );  M[1,1];
##  [ [ 0, 2 ], [ 3, 4 ] ]
##  1
##  ]]></Example>
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareOperation( "MutableCopyMatrix", [ IsMatrixOrMatrixObj ] );


#############################################################################
##
#O  CopySubMatrix( <src>, <dst>, <srows>, <drows>, <scols>, <dcols> )
##
##  <#GAPDoc Label="CopySubMatrix">
##  <ManSection>
##  <Oper Name="CopySubMatrix" Arg='src, dst, srows, drows, scols, dcols'/>
##
##  <Returns>nothing</Returns>
##
##  <Description>
##  Assigns the entries of <A>src</A> in the rows <A>srows</A> and the
##  columns <A>scols</A> to the rows <A>drows</A> and the columns
##  <A>dcols</A> of the mutable matrix <A>dst</A>,
##  without creating an intermediate object.
##  For list matrices, this is
##  <C><A>dst</A>{<A>drows</A>}{<A>dcols</A>} :=
##  <A>src</A>{<A>srows</A>}{<A>scols</A>}</C>.
##  The two matrices must be of one kind,
##  and matrix objects must have the same representation and equal base
##  domains.
##  <P/>
##  For some representations, such as compressed matrices,
##  this is much faster if <A>scols</A> and <A>dcols</A> are ranges with
##  increment 1.
##  <P/>
##  If the global option <C>check</C> is set to <K>false</K> then
##  <Ref Oper="CopySubMatrix"/> need not perform consistency checks.
##  <Example><![CDATA[
##  gap> M:= Matrix( IsGenericMatrixRep, Rationals, [ [ 1, 2 ], [ 3, 4 ] ] );;
##  gap> D:= ZeroMatrix( 3, 3, M );;
##  gap> CopySubMatrix( M, D, [ 1, 2 ], [ 2, 3 ], [ 1, 2 ], [ 2, 3 ] );
##  gap> Unpack( D );
##  [ [ 0, 0, 0 ], [ 0, 1, 2 ], [ 0, 3, 4 ] ]
##  ]]></Example>
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareOperationKernel( "CopySubMatrix",
    [ IsMatrixOrMatrixObj, IsMatrixOrMatrixObj, IsList, IsList, IsList, IsList ],
    COPY_SUB_MATRIX );
#T We intentionally keep the second argument declaration broad, mirroring
#T the pre-existing operation declaration for compatibility with packages.


#############################################################################
##
#O  MatElm( <M>, <row>, <col> )  . . . . . .  select an entry from a matrix
#O  <M>[ <row>, <col> ]  . . . . . . . . . .  select an entry from a matrix
##
##  <#GAPDoc Label="MatObj_MatElm">
##  <ManSection>
##  <Oper Name="MatElm" Arg='M, row, col'/>
##
##  <Returns>an entry of the matrix object</Returns>
##
##  <Description>
##  For a matrix or matrix object <A>M</A>, this operation returns the entry
##  in row <A>row</A> and column <A>col</A>.
##  <P/>
##  Also the syntax <A>M</A><C>[ </C><A>row</A><C>, </C><A>col</A><C> ]</C>
##  is supported.
##  <P/>
##  Note that this is <E>not</E> equivalent to
##  <A>M</A><C>[ </C><A>row</A><C> ][ </C><A>col</A><C> ]</C>,
##  which would first try to access <A>M</A><C>[ </C><A>row</A><C> ]</C>,
##  and this is not possible for most matrix objects.
##  <Example><![CDATA[
##  gap> M:= Matrix( IsGenericMatrixRep, Rationals, [ [ 1, 2 ], [ 3, 4 ] ] );;
##  gap> M[2,1];  MatElm( M, 1, 2 );
##  3
##  2
##  ]]></Example>
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareOperationKernel( "[,]", [ IsMatrixOrMatrixObj, IS_INT, IS_INT ], ELM_MAT );
DeclareSynonym( "MatElm", ELM_MAT );


#############################################################################
##
#O  SetMatElm( <M>, <row>, <col>, <obj> )  . . . . set an entry in a matrix
#O  <M>[ <row>, <col> ]:= <obj>  . . . . . . . . . set an entry in a matrix
##
##  <#GAPDoc Label="MatObj_SetMatElm">
##  <ManSection>
##  <Oper Name="SetMatElm" Arg='M, row, col, obj'/>
##
##  <Returns>nothing</Returns>
##
##  <Description>
##  For a mutable matrix or matrix object <A>M</A>, this operation assigns
##  the object <A>obj</A> to the position in row <A>row</A> and column
##  <A>col</A>.
##  For a matrix object, <A>obj</A> must lie in the
##  <Ref Attr="BaseDomain" Label="for a matrix object"/> value of <A>M</A>,
##  and the representation and the base domain of <A>M</A> do not change.
##  <P/>
##  Also the syntax
##  <A>M</A><C>[ </C><A>row</A><C>, </C><A>col</A><C> ]:= </C><A>obj</A>
##  is supported.
##  <P/>
##  Note that this is <E>not</E> equivalent to
##  <A>M</A><C>[ </C><A>row</A><C> ][ </C><A>col</A><C> ]:= </C><A>obj</A>,
##  which would first try to access <A>M</A><C>[ </C><A>row</A><C> ]</C>,
##  and this is not possible for most matrix objects.
##  <P/>
##  If the global option <C>check</C> is set to <K>false</K> then
##  <Ref Oper="SetMatElm"/> need not perform consistency checks.
##  <Example><![CDATA[
##  gap> M:= Matrix( IsGenericMatrixRep, GF(2), Z(2) * [ [ 1, 0 ], [ 0, 1 ] ] );;
##  gap> M[1,2]:= Z(2);;  Unpack( M );
##  [ [ Z(2)^0, Z(2)^0 ], [ 0*Z(2), Z(2)^0 ] ]
##  gap> M[1,2]:= Z(4);
##  Error, <val> must lie in the base domain of <M>
##  ]]></Example>
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareOperationKernel( "[,]:=", [ IsMatrixOrMatrixObj, IsInt, IsInt, IsObject ],
    ASS_MAT );
#T We want to require also 'IsMutable' for the first argument,
#T but some package may have installed methods without this requirement.
#T Note that if we declare the operation twice, once with requirement
#T 'IsMutable' and once without, each method installation will show
#T a complaint that it matches more than one declaration.
DeclareSynonym( "SetMatElm", ASS_MAT );


#############################################################################
##
#O  ZeroMatrix( <m>, <n>, <M> )
#O  ZeroMatrix( <R>, <m>, <n> )
#O  ZeroMatrix( <filt>, <R>, <m>, <n> )
##
##  <#GAPDoc Label="MatObj_ZeroMatrix">
##  <ManSection>
##  <Heading>ZeroMatrix</Heading>
##  <Oper Name="ZeroMatrix" Arg="m, n, M"
##   Label="for dimensions and matrix object"/>
##  <Oper Name="ZeroMatrix" Arg="filt, R, m, n"
##   Label="for filter, base domain, and dimensions"/>
##  <Oper Name="ZeroMatrix" Arg="R, m, n"
##   Label="for base domain and dimensions"/>
##
##  <Returns>a matrix object</Returns>
##  <Description>
##  For a matrix or matrix object <A>M</A> and two nonnegative integers
##  <A>m</A> and <A>n</A>, this operation returns a new zero matrix
##  with <A>m</A> rows and <A>n</A> columns
##  of the kind, in the representation, and over the base domain of
##  <A>M</A>.
##  <P/>
##  If a filter <A>filt</A> and a semiring <A>R</A> are given as the first
##  and second argument, they are taken as the values of
##  <Ref Attr="ConstructingFilter" Label="for a matrix object"/> and
##  <Ref Attr="BaseDomain" Label="for a matrix object"/> of the result.
##  If only <A>R</A> is given, &GAP; chooses a representation.
##  <P/>
##  If the <Ref Attr="ConstructingFilter" Label="for a matrix object"/>
##  value of the result implies <Ref Filt="IsCopyable"/> then the result is
##  fully mutable.
##  <P/>
##  Default methods for
##  <Ref Oper="ZeroMatrix" Label="for dimensions and matrix object"/>
##  delegate to <Ref Oper="NewZeroMatrix"/>.
##  <Example><![CDATA[
##  gap> M:= Matrix( IsGenericMatrixRep, Rationals, [ [ 1, 2 ] ] );;
##  gap> ZeroMatrix( 2, 3, M );
##  <2x3 generic matrix over Rationals>
##  gap> ZeroMatrix( 2, 3, Unpack( M ) );
##  [ [ 0, 0, 0 ], [ 0, 0, 0 ] ]
##  ]]></Example>
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareOperation( "ZeroMatrix", [ IsInt, IsInt, IsMatrixOrMatrixObj ] );
DeclareOperation( "ZeroMatrix", [ IsSemiring, IsInt, IsInt ] );
DeclareOperation( "ZeroMatrix", [ IsOperation, IsSemiring, IsInt, IsInt ] );


#############################################################################
##
#O  IdentityMatrix( <n>, <M> )
#O  IdentityMatrix( <R>, <n> )
#O  IdentityMatrix( <filt>, <R>, <n> )
##
##  <#GAPDoc Label="MatObj_IdentityMatrix">
##  <ManSection>
##  <Heading>IdentityMatrix</Heading>
##  <Oper Name="IdentityMatrix" Arg="n, M"
##   Label="for dimension and matrix object"/>
##  <Oper Name="IdentityMatrix" Arg="filt, R, n"
##   Label="for filter, base domain, and dimension"/>
##  <Oper Name="IdentityMatrix" Arg="R, n"
##   Label="for base domain and dimension"/>
##
##  <Returns>a matrix object</Returns>
##  <Description>
##  For a matrix or matrix object <A>M</A> and a nonnegative integer
##  <A>n</A>, this operation returns a new identity matrix
##  with <A>n</A> rows and columns
##  of the kind, in the representation, and over the base domain of
##  <A>M</A>.
##  <P/>
##  If a filter <A>filt</A> and a semiring <A>R</A> are given as the first
##  and second argument, they are taken as the values of
##  <Ref Attr="ConstructingFilter" Label="for a matrix object"/> and
##  <Ref Attr="BaseDomain" Label="for a matrix object"/> of the result.
##  If only <A>R</A> is given, &GAP; chooses a representation.
##  <P/>
##  If the <Ref Attr="ConstructingFilter" Label="for a matrix object"/>
##  value of the result implies <Ref Filt="IsCopyable"/> then the result is
##  fully mutable.
##  <P/>
##  Default methods for
##  <Ref Oper="IdentityMatrix" Label="for dimension and matrix object"/>
##  delegate to <Ref Oper="NewIdentityMatrix"/>.
##  <Example><![CDATA[
##  gap> M:= Matrix( IsGenericMatrixRep, Rationals, [ [ 1, 2 ], [ 3, 4 ] ] );;
##  gap> Unpack( IdentityMatrix( 3, M ) );
##  [ [ 1, 0, 0 ], [ 0, 1, 0 ], [ 0, 0, 1 ] ]
##  ]]></Example>
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareOperation( "IdentityMatrix", [ IsInt, IsMatrixOrMatrixObj ] );
DeclareOperation( "IdentityMatrix", [ IsSemiring, IsInt ] );
DeclareOperation( "IdentityMatrix", [ IsOperation, IsSemiring, IsInt ] );


#############################################################################
##
#O  CompanionMatrix( <pol>, <M> )
#O  CompanionMatrix( [<filt>, ]<pol>, <R> )
##
##  <#GAPDoc Label="MatObj_CompanionMatrix">
##  <ManSection>
##  <Heading>CompanionMatrix</Heading>
##  <Oper Name="CompanionMatrix" Arg='pol, M'
##   Label="for polynomial and matrix object"/>
##  <Oper Name="CompanionMatrix" Arg='filt, pol, R'
##   Label="for filter, polynomial, and semiring"/>
##  <Oper Name="CompanionMatrix" Arg='pol, R'
##   Label="for polynomial and semiring"/>
##
##  <Returns>a matrix object</Returns>
##  <Description>
##  For a monic, univariate polynomial <A>pol</A> whose coefficients lie in
##  the base domain of the matrix or matrix object <A>M</A>,
##  <Ref Oper="CompanionMatrix" Label="for polynomial and matrix object"/>
##  returns the companion matrix of <A>pol</A>,
##  of the kind, in the representation, and over the base domain of
##  <A>M</A>.
##  <P/>
##  We use column convention, that is, the negatives of the coefficients of
##  <A>pol</A> appear in the last column of the result.
##  <P/>
##  If a filter <A>filt</A> and a semiring <A>R</A> are given then the
##  companion matrix is returned as a matrix object with
##  <Ref Attr="ConstructingFilter" Label="for a matrix object"/> value
##  <A>filt</A> and
##  <Ref Attr="BaseDomain" Label="for a matrix object"/> value <A>R</A>.
##  If only <A>pol</A> and <A>R</A> are given,
##  &GAP; chooses a representation.
##  <P/>
##  If the <Ref Attr="ConstructingFilter" Label="for a matrix object"/>
##  value of the result implies <Ref Filt="IsCopyable"/> then the result is
##  fully mutable.
##  <P/>
##  <Example><![CDATA[
##  gap> x:= X( GF(5) );;  pol:= x^3 + x^2 + 2*x + 3;;
##  gap> M:= CompanionMatrix( IsPlistMatrixRep, pol, GF(25) );;
##  gap> Display( M );
##  <3x3 plist matrix over GF(5^2):
##  [[ 0*Z(5), 0*Z(5), Z(5) ]
##   [ Z(5)^0, 0*Z(5), Z(5)^3 ]
##   [ 0*Z(5), Z(5)^0, Z(5)^2 ]
##  ]>
##  gap> CompanionMatrix( x^2 + 1, M );
##  <2x2 plist matrix over GF(5^2)>
##  ]]></Example>
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareOperation( "CompanionMatrix",
    [ IsUnivariatePolynomial, IsMatrixOrMatrixObj ] );
DeclareOperation( "CompanionMatrix",
    [ IsOperation, IsUnivariatePolynomial, IsSemiring ] );
DeclareOperation( "CompanionMatrix",
    [ IsUnivariatePolynomial, IsSemiring ] );


#############################################################################
##
#O  Matrix( <filt>, <R>, <list>, <ncols> )
#O  Matrix( <filt>, <R>, <list> )
#O  Matrix( <filt>, <R>, <M> )
#O  Matrix( <R>, <list>, <ncols> )
#O  Matrix( <R>, <list> )
#O  Matrix( <R>, <M> )
#O  Matrix( <list>, <ncols>, <M> )
#O  Matrix( <list>, <M> )
#O  Matrix( <M1>, <M2> )
#O  Matrix( <list>, <ncols> )
#O  Matrix( <list> )
##
##  <#GAPDoc Label="MatObj_Matrix">
##  <ManSection>
##  <Heading>Matrix</Heading>
##  <Oper Name="Matrix" Arg='list[,ncols],example_matobj' Label="for a list, ncols, and a matrix object"/>
##  <Oper Name="Matrix" Arg='matobj,example_matobj' Label="for two matrix objects"/>
##  <Oper Name="Matrix" Arg='[filt,]R,list[,ncols]' Label="for filter, base domain, list, ncols"/>
##  <Oper Name="Matrix" Arg='[filt,]R,matobj' Label="for filter, base domain, and matrix object"/>
##  <Oper Name="Matrix" Arg='list[,ncols]' Label="for a list and ncols"/>
##
##  <Returns>a matrix object</Returns>
##  <Description>
##  If a matrix or matrix object <A>example_matobj</A> is given as the last
##  argument, then the result has the entries given by the first argument
##  (a list <A>list</A>, together with <A>ncols</A> if applicable,
##  or a matrix or matrix object <A>matobj</A>),
##  and the kind, the
##  <Ref Attr="ConstructingFilter" Label="for a matrix object"/> value,
##  and the <Ref Attr="BaseDomain" Label="for a matrix object"/> value
##  of <A>example_matobj</A>.
##  Here <A>list</A> is a list of rows, given as lists or vector objects,
##  or a flat list of the entries in row major order,
##  where <A>ncols</A> is the number of columns.
##  <P/>
##  <C>Matrix( </C><A>matobj</A><C>, </C><A>example_matobj</A><C> )</C>
##  converts between kinds, representations and base domains,
##  see Section <Ref Sect="How to Write Code for Vector and Matrix Objects"/>.
##  <P/>
##  The variants without an example object are meant for creating the first
##  object of a computation.
##  The base domain of the result is the given semiring <A>R</A>,
##  or it is guessed from <A>list</A>;
##  the representation is the given filter <A>filt</A>,
##  or &GAP; chooses one.
##  Note that <C>Matrix( BaseDomain( </C><A>M</A><C> ), </C><A>list</A><C> )</C>
##  need not return a matrix in the representation of <A>M</A>,
##  see the example below.
##  <P/>
##  An error is raised if an entry does not lie in the base domain of the
##  result.
##  If <A>example_matobj</A> is a plain list matrix then the same exception
##  holds as for
##  <Ref Oper="Vector" Label="for a list and a matrix or matrix object"/>:
##  over a finite field, only the characteristic of the entries is checked,
##  otherwise the entries are not checked.
##  If the global option <C>check</C> is set to <K>false</K> then
##  <Ref Oper="Matrix" Label="for filter, base domain, list, ncols"/>
##  need not perform consistency checks.
##  <P/>
##  The result is always a new object: later changes of <A>list</A>, of its
##  rows, or of <A>matobj</A> do not affect it.
##  It is mutable, also if <A>list</A> or <A>matobj</A> is immutable,
##  except if its
##  <Ref Attr="ConstructingFilter" Label="for a matrix object"/> value
##  does not imply <Ref Filt="IsCopyable"/>.
##  Use <Ref Func="MakeImmutable"/> to make it immutable.
##  <P/>
##  Default methods for
##  <Ref Oper="Matrix" Label="for filter, base domain, list, ncols"/>
##  delegate to <Ref Oper="NewMatrix"/>.
##  <P/>
##  <Example><![CDATA[
##  gap> R:= Integers mod 8;;
##  gap> M:= Matrix( IsZmodnZMatrixRep, R, [ [ 1, 2 ], [ 3, 4 ] ] );
##  <matrix mod 8: [ [ 1, 2 ], [ 3, 4 ] ]>
##  gap> Matrix( [ [ 5, 6 ], [ 7, 0 ] ], M );
##  <matrix mod 8: [ [ 5, 6 ], [ 7, 0 ] ]>
##  gap> Matrix( [ 5, 6, 7, 0 ], 2, M );
##  <matrix mod 8: [ [ 5, 6 ], [ 7, 0 ] ]>
##  gap> Matrix( BaseDomain( M ), [ [ 5, 6 ], [ 7, 0 ] ] * One( R ) );
##  <2x2 plist matrix over (Integers mod 8)>
##  ]]></Example>
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareOperation( "Matrix", [ IsOperation, IsSemiring, IsList, IsInt ] );
DeclareOperation( "Matrix", [ IsOperation, IsSemiring, IsList ] );
DeclareOperation( "Matrix", [ IsOperation, IsSemiring, IsMatrixOrMatrixObj ] );
DeclareOperation( "Matrix", [ IsSemiring, IsList, IsInt ] );
DeclareOperation( "Matrix", [ IsSemiring, IsList ] );
DeclareOperation( "Matrix", [ IsSemiring, IsMatrixOrMatrixObj ] );
DeclareOperation( "Matrix", [ IsList, IsInt, IsMatrixOrMatrixObj ] );
DeclareOperation( "Matrix", [ IsList, IsMatrixOrMatrixObj ] );
DeclareOperation( "Matrix", [ IsMatrixOrMatrixObj, IsMatrixOrMatrixObj ] );
DeclareOperation( "Matrix", [ IsList, IsInt ] );
DeclareOperation( "Matrix", [ IsList ]);


#############################################################################
##
#A  CompatibleVector( <M> )
##
##  <#GAPDoc Label="CompatibleVector">
##  <ManSection>
##  <Oper Name="CompatibleVector" Arg='M' Label="for a matrix object"/>
##
##  <Returns>a vector object</Returns>
##
##  <Description>
##  Called with a matrix or matrix object <A>M</A> with <M>m</M> rows,
##  this operation returns a mutable zero vector of length <M>m</M>
##  that can be multiplied with <A>M</A>.
##  <P/>
##  This operation is deprecated.
##  Use <C>ZeroVector( NrRows( </C><A>M</A><C> ), </C><A>M</A><C> )</C>
##  instead, or <C>Vector( list, </C><A>M</A><C> )</C> for a vector with
##  given entries,
##  see <Ref Oper="ZeroVector" Label="for length and matrix object"/> and
##  <Ref Oper="Vector" Label="for a list and a matrix or matrix object"/>.
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareOperation( "CompatibleVector", [ IsMatrixOrMatrixObj ] );


#############################################################################
##
#A  RowsOfMatrix( <M> )
##
##  <#GAPDoc Label="RowsOfMatrix">
##  <ManSection>
##  <Attr Name="RowsOfMatrix" Arg='M' Label="for a matrix object"/>
##
##  <Returns>a plain list</Returns>
##
##  <Description>
##  Called with a matrix or matrix object <A>M</A>, this attribute
##  returns an immutable plain list of immutable vectors over the base
##  domain of <A>M</A>, in the representation given by the
##  <Ref Attr="CompatibleVectorFilter" Label="for a matrix object"/> value
##  of <A>M</A>,
##  where the <M>i</M>-th entry has the entries of the <M>i</M>-th row of
##  <A>M</A>.
##  Later changes of <A>M</A> do not change the result.
##  To get one row, or a row that can be changed,
##  use <Ref Oper="RowOfMatrix"/>.
##  <Example><![CDATA[
##  gap> M:= Matrix( IsGenericMatrixRep, Rationals, [ [ 1, 2 ], [ 3, 4 ] ] );;
##  gap> rows:= RowsOfMatrix( M );;
##  gap> List( rows, Unpack );
##  [ [ 1, 2 ], [ 3, 4 ] ]
##  ]]></Example>
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
##  This function is used for creating an isomorphic permutation group
##  of a matrix group that consists of matrix objects.
##  <!-- If 'NicomorphismOfGeneralMatrixGroup' would be documented then
##  one could insert a reference to it. -->
##
##  We assume that the matrix knows how to create suitable vector objects;
##  entering a template vector as the second argument is not an option
##  in this situation.
##
DeclareAttribute( "RowsOfMatrix", IsMatrixOrMatrixObj );


#############################################################################
##
#O  RowOfMatrix( <M>, <i> )
##
##  <#GAPDoc Label="RowOfMatrix">
##  <ManSection>
##  <Oper Name="RowOfMatrix" Arg='M, i'/>
##
##  <Returns>a vector</Returns>
##
##  <Description>
##  For a matrix or matrix object <A>M</A> and a row number <A>i</A>,
##  this operation returns a new vector with the entries of the
##  <A>i</A>-th row of <A>M</A>,
##  over the base domain of <A>M</A> and in the representation given by
##  the <Ref Attr="CompatibleVectorFilter" Label="for a matrix object"/>
##  value of <A>M</A>, so that it can be multiplied with <A>M</A>.
##  For a list matrix <A>M</A>, it is a shallow copy of
##  <A>M</A><C>[</C><A>i</A><C>]</C>.
##  The result is mutable, also if <A>M</A> is immutable,
##  and changing it does not change <A>M</A>.
##  <P/>
##  Unlike <A>M</A><C>[</C><A>i</A><C>]</C>, this works for every matrix
##  object, and unlike
##  <Ref Attr="RowsOfMatrix" Label="for a matrix object"/>, which returns
##  immutable rows, it copies only one row.
##  <P/>
##  <Example><![CDATA[
##  gap> M:= Matrix( IsGenericMatrixRep, GF(5), Z(5)^0 * [ [ 1, 2 ], [ 3, 4 ] ] );;
##  gap> v:= RowOfMatrix( M, 2 );
##  <plist vector over GF(5) of length 2>
##  gap> Unpack( v );
##  [ Z(5)^3, Z(5)^2 ]
##  gap> RowOfMatrix( Unpack( M ), 2 );
##  [ Z(5)^3, Z(5)^2 ]
##  ]]></Example>
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##


#############################################################################
##
#F  VerticalJoin( <M1>, <M2>, ... )
#F  VerticalJoin( <list> )
#F  HorizontalJoin( <M1>, <M2>, ... )
#F  HorizontalJoin( <list> )
##
##  <#GAPDoc Label="VerticalJoin">
##  <ManSection>
##  <Heading>VerticalJoin</Heading>
##  <Func Name="VerticalJoin" Arg='M1, M2, ...'
##   Label="for several matrices"/>
##  <Func Name="VerticalJoin" Arg='list'
##   Label="for a list of matrices"/>
##
##  <Returns>a matrix</Returns>
##
##  <Description>
##  For matrices <A>M1</A>, <A>M2</A>, <M>\ldots</M>, or a nonempty list
##  <A>list</A> of matrices, with the same number of columns,
##  <Ref Func="VerticalJoin" Label="for several matrices"/> returns a new
##  mutable matrix whose rows are those of <A>M1</A>, followed by those of
##  <A>M2</A>, and so on.
##  The matrices must be of one kind,
##  and matrix objects must have the same representation and equal base
##  domains;
##  the result has the kind, the representation and the base domain of
##  the arguments.
##  <P/>
##  Adding the rows of a matrix <C>B</C> to <C>A</C> is
##  <C>A:= VerticalJoin( A, B )</C>,
##  and adding one vector <C>v</C> as a row is
##  <C>A:= VerticalJoin( A, Matrix( [ v ], A ) )</C>.
##  <P/>
##  <Example><![CDATA[
##  gap> A:= Matrix( IsGenericMatrixRep, Rationals, [ [ 1, 2 ] ] );;
##  gap> B:= Matrix( [ [ 3, 4 ], [ 5, 6 ] ], A );;
##  gap> Unpack( VerticalJoin( A, B ) );
##  [ [ 1, 2 ], [ 3, 4 ], [ 5, 6 ] ]
##  gap> VerticalJoin( Unpack( A ), Unpack( B ) );
##  [ [ 1, 2 ], [ 3, 4 ], [ 5, 6 ] ]
##  ]]></Example>
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
##  <#GAPDoc Label="HorizontalJoin">
##  <ManSection>
##  <Heading>HorizontalJoin</Heading>
##  <Func Name="HorizontalJoin" Arg='M1, M2, ...'
##   Label="for several matrices"/>
##  <Func Name="HorizontalJoin" Arg='list'
##   Label="for a list of matrices"/>
##
##  <Returns>a matrix</Returns>
##
##  <Description>
##  For matrices <A>M1</A>, <A>M2</A>, <M>\ldots</M>, or a nonempty list
##  <A>list</A> of matrices, with the same number of rows,
##  <Ref Func="HorizontalJoin" Label="for several matrices"/> returns a new
##  mutable matrix whose columns are those of <A>M1</A>, followed by those
##  of <A>M2</A>, and so on.
##  The same conditions as for
##  <Ref Func="VerticalJoin" Label="for several matrices"/> hold.
##  <P/>
##  <Example><![CDATA[
##  gap> A:= Matrix( IsGenericMatrixRep, Rationals, [ [ 1 ], [ 2 ] ] );;
##  gap> B:= IdentityMatrix( 2, A );;
##  gap> Unpack( HorizontalJoin( A, B ) );
##  [ [ 1, 1, 0 ], [ 2, 0, 1 ] ]
##  ]]></Example>
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##


#############################################################################
##
#F  DefaultVectorRepForBaseDomain( <D> )
#F  DefaultMatrixRepForBaseDomain( <D> )
##
##  currently undocumented
##
DeclareGlobalFunction( "DefaultVectorRepForBaseDomain" );
DeclareGlobalFunction( "DefaultMatrixRepForBaseDomain" );


#############################################################################
##
##  Operations for Row List Matrix Objects
##


#############################################################################
##
#O  <M>[ <pos> ]<v>
##
##  <#GAPDoc Label="RowListMatObj_[]">
##  <ManSection>
##  <Heading>List Access for a Row List Matrix</Heading>
##  <Oper Name="\[\]" Arg='M, pos' Label="for a row list matrix"/>
##
##  <Returns>a vector object</Returns>
##
##  <Description>
##  If <A>M</A> is a row list matrix and if <A>pos</A> is a
##  positive integer not larger than the number of rows of <A>M</A>,
##  this operation returns the <A>pos</A>-th row of <A>M</A>.
##  <P/>
##  It is not specified what happens if <A>pos</A> is larger.
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareOperation( "[]", [ IsRowListMatrix, IsPosInt ] );


#############################################################################
##
#O  <M>[ <pos> ]:= <v>
##
##  <#GAPDoc Label="RowListMatObj_[]_ASS">
##  <ManSection>
##  <Heading>List Assignment for a Row List Matrix</Heading>
##  <Oper Name="\[\]\:\=" Arg='M, pos, v'
##   Label="for a row list matrix and a vector object"/>
##
##  <Returns>nothing</Returns>
##
##  <Description>
##  If <A>M</A> is a row list matrix, <A>v</A> is a vector object
##  that can occur as a row in <A>M</A>
##  (that is, <A>v</A> has the same base domain, the right length,
##  and the right vector representation),
##  and if <A>pos</A> is a positive integer not larger than
##  the number of rows of <A>M</A> plus 1,
##  this operation sets <A>v</A> as the <A>pos</A>-th row of
##  <A>M</A>.
##  <P/>
##  In all other situations, it is not specified what happens.
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareOperation( "[]:=", [ IsRowListMatrix, IsPosInt, IsVectorObj ] );


#############################################################################
##
#O  <M>{ <pos> }
##
##  <#GAPDoc Label="RowListMatObj_{}">
##  <ManSection>
##  <Heading>Sublist Access for a Row List Matrix</Heading>
##  <Oper Name="\{\}" Arg='M, poss' Label="for a row list matrix"/>
##
##  <Returns>a row list matrix</Returns>
##
##  <Description>
##  For a row list matrix <A>M</A> and a list <A>poss</A> of positions,
##  <A>M</A><C>{ </C><A>poss</A><C> }</C> returns a new mutable
##  row list matrix with the same representation as <A>M</A>,
##  whose rows are identical to the rows at the positions
##  in the list <A>poss</A> in <A>M</A>.
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareOperation( "{}", [IsRowListMatrix,IsList] );


#############################################################################
##
#O  <M>{ <poss> }:= <M2>
##
##  <#GAPDoc Label="RowListMatObj_{}_ASS">
##  <ManSection>
##  <Heading>Sublist Assignment for a Row List Matrix</Heading>
##  <Oper Name="\{\}\:\=" Arg='M, poss, M2' Label="for row list matrices"/>
##
##  <Returns>nothing</Returns>
##
##  <Description>
##  For a mutable row list matrix <A>M</A>, a list <A>poss</A> of
##  positions, and a row list matrix <A>M2</A> of the same vector type
##  and with the same base domain,
##  <A>M</A><C>{ </C><A>poss</A><C> }:= </C><A>M2</A> assigns the rows
##  of <A>M2</A> to the positions <A>poss</A> in the list of rows of
##  <A>M</A>.
##  <P/>
##  It is not specified what happens if the resulting range of row positions
##  is not dense.
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareOperation( "{}:=", [IsRowListMatrix,IsList,IsRowListMatrix] );


#############################################################################
##
#O  IsBound\[\]( <M>, <pos> )
##
##  <#GAPDoc Label="RowListMatObj_IsBound">
##  <ManSection>
##  <Oper Name="IsBound\[\]" Arg='M, pos' Label="for a row list matrix"/>
##
##  <Returns><K>true</K> or <K>false</K></Returns>
##
##  <Description>
##  For a row list matrix <A>M</A> and a positive integer <A>pos</A>,
##  <C>IsBound( </C><A>M</A><C>[ </C><A>pos</A><C> ] )</C> returns
##  <K>true</K> if <A>pos</A> is at most the number of rows of <A>M</A>,
##  and <K>false</K> otherwise.
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareOperation( "IsBound[]", [ IsRowListMatrix, IsPosInt ] );


#############################################################################
##
#O  Unbind\[\]( <M>, <pos> )
##
##  <#GAPDoc Label="RowListMatObj_Unbind">
##  <ManSection>
##  <Oper Name="Unbind\[\]" Arg='M, pos' Label="for a row list matrix"/>
##
##  <Returns>nothing</Returns>
##
##  <Description>
##  For a mutable row list matrix <A>M</A> with <A>pos</A> rows,
##  <C>Unbind( </C><A>M</A><C>[ </C><A>pos</A><C> ] )</C> removes the last
##  row.
##  It is not specified what happens if <A>pos</A> has another value.
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareOperation( "Unbind[]", [ IsRowListMatrix, IsPosInt ] );


#############################################################################
##
#O  Add( <M>, <v>[, <pos>] )
##
##  <#GAPDoc Label="RowListMatObj_Add">
##  <ManSection>
##  <Oper Name="Add" Arg='M, v[, pos]'
##   Label="for a row list matrix and a vector object"/>
##
##  <Returns>nothing</Returns>
##
##  <Description>
##  For a mutable row list matrix <A>M</A> and a vector object <A>v</A>
##  that is compatible with the rows of <A>M</A>,
##  the two argument version adds <A>v</A> at the end of the list of rows
##  of <A>M</A>.
##  <P/>
##  If a positive integer <A>pos</A> is given then <A>v</A> is added in
##  position <A>pos</A>, and all later rows are shifted up by one position.
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareOperation( "Add", [ IsRowListMatrix, IsVectorObj ] );
DeclareOperation( "Add", [ IsRowListMatrix, IsVectorObj, IsPosInt ] );


#############################################################################
##
#O  Remove( <M>[, <pos>] )
##
##  <#GAPDoc Label="RowListMatObj_Remove">
##  <ManSection>
##  <Oper Name="Remove" Arg='M[, pos]' Label="for a row list matrix"/>
##
##  <Returns>a vector object if the removed row exists,
##   otherwise nothing</Returns>
##
##  <Description>
##  For a mutable row list matrix <A>M</A>,
##  this operation removes the <A>pos</A>-th row and shifts the later rows
##  down by one position.
##  The default for <A>pos</A> is the number of rows of <A>M</A>.
##  <P/>
##  If the <A>pos</A>-th row existed in <A>M</A> then it is returned,
##  otherwise nothing is returned.
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareOperation( "Remove", [ IsRowListMatrix ] );
DeclareOperation( "Remove", [ IsRowListMatrix, IsPosInt ] );


#############################################################################
##
#O  Append( <rowlistmat1>, <rowlistmat2> )
##
##  <#GAPDoc Label="RowListMatObj_Append">
##  <ManSection>
##  <Oper Name="Append" Arg='M1, M2' Label="for two row list matrices"/>
##
##  <Returns>nothing</Returns>
##
##  <Description>
##  For two row list matrices <A>M1</A>, <A>M2</A>
##  such that <A>M1</A> is mutable and such that the
##  <Ref Attr="ConstructingFilter" Label="for a matrix object"/> and
##  <Ref Attr="BaseDomain" Label="for a matrix object"/> values are equal,
##  this operation appends the rows of <A>M2</A> to the
##  rows of <A>M1</A>.
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareOperation( "Append", [ IsRowListMatrix, IsRowListMatrix ] );


#############################################################################
##
#O  ShallowCopy( <M> )
##
##  <#GAPDoc Label="RowListMatObj_ShallowCopy">
##  <ManSection>
##  <Oper Name="ShallowCopy" Arg='M' Label="for a row list matrix"/>
##
##  <Returns>a matrix object</Returns>
##
##  <Description>
##  For a row list matrix <A>M</A>,
##  this operation returns a new mutable matrix with the same
##  <Ref Attr="ConstructingFilter" Label="for a matrix object"/> and
##  <Ref Attr="BaseDomain" Label="for a matrix object"/> values as <A>M</A>,
##  which shares its rows with <A>M</A>.
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##


#############################################################################
##
#O  ListOp( <M>[ <func> ] )
##
##  <#GAPDoc Label="RowListMatObj_ListOp">
##  <ManSection>
##  <Oper Name="ListOp" Arg='M[, func]' Label="for a row list matrix"/>
##
##  <Returns>a plain list</Returns>
##
##  <Description>
##  For a row list matrix <A>M</A>,
##  the variant with one argument returns the plain list
##  (see <Ref Filt="IsPlistRep"/>) of its rows,
##  and the variant with two arguments returns the plain list of values
##  of these rows under the function <A>func</A>.
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareOperation( "ListOp", [ IsRowListMatrix ] );
DeclareOperation( "ListOp", [ IsRowListMatrix, IsFunction ] );


#############################################################################
##
##  IsEmptyMatrix( <matobj> )
##
##  <#GAPDoc Label="MatObj_IsEmptyMatrix">
##  <ManSection>
##    <Prop Name="IsEmptyMatrix" Arg='M' Label="for a matrix object"/>
##    <Returns>A boolean</Returns>
##    <Description>
##      Is <K>true</K> if the matrix object <A>M</A> either has zero columns
##      or zero rows, and <K>false</K> otherwise.
##      In other words, a matrix object is empty if it has no entries.
##    </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareProperty( "IsEmptyMatrix", IsMatrixOrMatrixObj );


#############################################################################
##
##  TODO:
##
##  Do we REALLY want to support and document the following feature?
##  If yes then it is intended as permanent,
##  although it contradicts the intended use of matrix objects.
##
##  Is this a feature with a generic solution,
##  such that the implementors of new kinds of matrix objects need not
##  care about it?
##  If not then it will be very annoying to be forced to support something
##  which will not be used at all as long as the code is used as intended.
##  (In particular, the documentation claims on the one hand that it is not
##  compulsory to provide a compatible vector object representation for one's
##  matrix object implementation, but the ``row access'' will force one to
##  provide one.)

#############################################################################
# In the following sense matrices behave like lists:
#############################################################################

DeclareOperation( "[]", [IsMatrixOrMatrixObj,IsPosInt] );  # <mat>, <pos>
# This is guaranteed to return a vector object that has the property
# that changing it changes <pos>th row (?) of the matrix <mat>!
# A matrix which is not a row-lists internally has to create an intermediate object that refers to some
# row within it to allow the old GAP syntax M[i][j] for read and write
# access to work. Note that this will never be particularly efficient
# for matrices which are not row-lists. Efficient code will have to use MatElm and
# SetMatElm instead.

# TODO:   ... resp. it will use M[i,j]
# TODO: provide a default method which creates a proxy object for the given row
# and translates accesses to it to corresponding MatElm / SetMatElm calls;
#  creating such a proxy object prints an InfoWarning;
# but for the method for plist matrices, no warning is shown, as it is efficient
# anyway

# TODO: maybe also add GetRow(mat, i) and GetColumn(mat, i) ???
#  these return IsVectorObj objects.
# these again must be objects which are "linked" to the original matrix, as above...
# TODO: perhaps also have ExtractRow(mat, i) and ExtractColumn(mat, i)


#############################################################################
##
##  Backwards compatibility
##
##  We have to declare the operations/synonyms because otherwise
##  the method installations in some packages may not work.
##  We should remove them as soon as they are not used anymore.
##

#############################################################################
##
#C  IsRowVectorObj( <obj> )
##
##  Existing code which uses this name (most notably, the cvec package)
##  should be supported for some time.
##
DeclareSynonym( "IsRowVectorObj", IsVectorObj );


#############################################################################
##
#A  DimensionsMat( <matobj> )
##
##  only for backwards compatibility with existing code:
##  <matobj> -> [ NrRows( <matobj> ), NrCols( <matobj> ) ]
##
DeclareAttribute( "DimensionsMat", IsMatrixOrMatrixObj );


#############################################################################
##
#A  Length( <matobj> )
##
##  They had been used in older versions.
##
DeclareAttribute( "Length", IsMatrixOrMatrixObj );


#############################################################################
##
#O  NewCompanionMatrix( <filt>, <pol>, <R> )
##
##  This operation is intended for the installation of tag based methods for
##  'CompanionMatrix', such that 'CompanionMatrix' admits method dispatch
##  based on <filt>.
##
##  (Currently 'NewCompanionMatrix' is undocumented.
##  Perhaps we can simply declare 'CompanionMatrix' itself as a tag based
##  operation for the given requirement.
##  This would work also for `DiagonalMatrix`, `RandomMatrix`,
##  `ReflectionMatrix`, etc.
##  We could even get rid of `NewMatrix`, `NewZeroMatrix`,
##  `NewIdentityMatrix`, by declaring `Matrix`, `ZeroMatrix`,
##  `IdentityMatrix` as tag based operations for the requirements in
##  question, except that the ordering of the arguments for the four
##  argument versions of `NewMatrix` and `Matrix` does not fit.)
##
DeclareTagBasedOperation( "NewCompanionMatrix",
    [ IsOperation, IsUnivariatePolynomial, IsSemiring ] );


#############################################################################
##
#O  NewRowVector( ... )
##
DeclareSynonym( "NewRowVector", NewVector );


#############################################################################
##
#O  Randomize( ... )
##
##  for backwards compatibility with the cvec package
##
DeclareOperation( "Randomize", [ IsVectorObj and IsMutable, IsRandomSource ] );
DeclareOperation( "Randomize", [ IsMatrixOrMatrixObj and IsMutable, IsRandomSource ] );


#############################################################################
##
#O  <matobj>[ <i>, <j> ]
#O  <matobj>[ <i>, <j> ]:= <obj>
##
DeclareOperation( "[]", [ IsMatrixOrMatrixObj, IsPosInt, IsPosInt ] );
DeclareOperation( "[]:=", [ IsMatrixOrMatrixObj, IsPosInt, IsPosInt, IsObject ] );


#############################################################################
# Elementary matrix operations
#############################################################################
#
#############################################################################
##
##  <#GAPDoc Label="MultMatrixRow">
##  <ManSection>
##  <Oper Name="MultMatrixRowLeft" Arg='mat,i,elm'/>
##  <Oper Name="MultMatrixRow" Arg='mat,i,elm'/>
##
##  <Returns>nothing</Returns>
##
##  <Description>
##  <P/>
##  Multiplies the <A>i</A>-th row of the mutable matrix <A>mat</A> with the scalar
##  <A>elm</A> from the left in-place.
##  <P/>
##  <Ref Oper="MultMatrixRow"/> is a synonym of <Ref Oper="MultMatrixRowLeft"/>. This was chosen
##  because linear combinations of rows of matrices are usually written as
##  <M> v \cdot A = [v_1, ... ,v_n] \cdot A</M> which multiplies scalars from the left.
##  <Example><![CDATA[
##  gap> M:= Matrix( IsGenericMatrixRep, Rationals, [ [ 1, 2 ], [ 3, 4 ] ] );;
##  gap> MultMatrixRow( M, 2, 1/3 );  Unpack( M );
##  [ [ 1, 2 ], [ 1, 4/3 ] ]
##  gap> MultMatrixColumn( M, 1, -1 );  Unpack( M );
##  [ [ -1, 2 ], [ -1, 4/3 ] ]
##  ]]></Example>
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareOperation( "MultMatrixRowLeft", [ IsMatrixOrMatrixObj and IsMutable, IsInt, IsObject ] );
DeclareSynonym( "MultMatrixRow", MultMatrixRowLeft);

#############################################################################
##
##  <#GAPDoc Label="MultMatrixRowRight">
##  <ManSection>
##  <Oper Name="MultMatrixRowRight" Arg='M,i,elm'/>
##
##  <Returns>nothing</Returns>
##
##  <Description>
##  <P/>
##  Multiplies the <A>i</A>-th row of the mutable matrix <A>M</A> with the scalar
##  <A>elm</A> from the right in-place.
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareOperation( "MultMatrixRowRight", [ IsMatrixOrMatrixObj and IsMutable, IsInt, IsObject ]);

#############################################################################
##
##  <#GAPDoc Label="MultMatrixColumn">
##  <ManSection>
##  <Oper Name="MultMatrixColumnRight" Arg='M,i,elm'/>
##  <Oper Name="MultMatrixColumn" Arg='M,i,elm'/>
##
##  <Returns>nothing</Returns>
##
##  <Description>
##  <P/>
##  Multiplies the <A>i</A>-th column of the mutable matrix <A>M</A> with the scalar
##  <A>elm</A> from the right in-place.
##  <P/>
##  <Ref Oper="MultMatrixColumn"/> is a synonym of <Ref Oper="MultMatrixColumnRight"/>. This was
##  chosen because linear combinations of columns of matrices are usually written as
##  <M>A \cdot v^T = A \cdot [v_1, ... ,v_n]^T</M> which multiplies scalars from the right.
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareOperation( "MultMatrixColumnRight", [ IsMatrixOrMatrixObj and IsMutable, IsInt, IsObject ] );
DeclareSynonym( "MultMatrixColumn",  MultMatrixColumnRight);

#############################################################################
##
##  <#GAPDoc Label="MultMatrixColumnLeft">
##  <ManSection>
##  <Oper Name="MultMatrixColumnLeft" Arg='M,i,elm'/>
##
##  <Returns>nothing</Returns>
##
##  <Description>
##  <P/>
##  Multiplies the <A>i</A>-th column of the mutable matrix <A>M</A> with the scalar
##  <A>elm</A> from the left in-place.
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareOperation( "MultMatrixColumnLeft", [ IsMatrixOrMatrixObj and IsMutable, IsInt, IsObject ] );

#############################################################################
##
##  <#GAPDoc Label="AddMatrixRows">
##  <ManSection>
##  <Oper Name="AddMatrixRowsLeft" Arg='M,i,j,elm'/>
##  <Oper Name="AddMatrixRows" Arg='M,i,j,elm'/>
##
##  <Returns>nothing</Returns>
##
##  <Description>
##  <P/>
##  Adds the product of <A>elm</A> with the <A>j</A>-th row of the mutable matrix <A>M</A> to its <A>i</A>-th
##  row in-place. The <A>j</A>-th row is multiplied with <A>elm</A> from the left.
##  <P/>
##  <Ref Oper="AddMatrixRows"/> is a synonym of <Ref Oper="AddMatrixRowsLeft"/>. This was chosen
##  because linear combinations of rows of matrices are usually written as
##  <M> v \cdot A = [v_1, ... ,v_n] \cdot A</M> which multiplies scalars from the left.
##  <Example><![CDATA[
##  gap> M:= Matrix( IsGenericMatrixRep, Rationals, [ [ 1, 2 ], [ 3, 4 ] ] );;
##  gap> AddMatrixRows( M, 2, 1, -3 );  Unpack( M );
##  [ [ 1, 2 ], [ 0, -2 ] ]
##  gap> AddMatrixColumns( M, 2, 1, -2 );  Unpack( M );
##  [ [ 1, 0 ], [ 0, -2 ] ]
##  ]]></Example>
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareOperation( "AddMatrixRowsLeft", [ IsMatrixOrMatrixObj and IsMutable, IsInt, IsInt, IsObject ] );
DeclareSynonym( "AddMatrixRows", AddMatrixRowsLeft);

#############################################################################
##
##  <#GAPDoc Label="AddMatrixRowsRight">
##  <ManSection>
##  <Oper Name="AddMatrixRowsRight" Arg='M,i,j,elm'/>
##
##  <Returns>nothing</Returns>
##
##  <Description>
##  <P/>
##  Adds the product of <A>elm</A> with the <A>j</A>-th row of the mutable matrix <A>M</A> to its <A>i</A>-th
##  row in-place. The <A>j</A>-th row is multiplied with <A>elm</A> from the right.
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareOperation( "AddMatrixRowsRight", [ IsMatrixOrMatrixObj and IsMutable, IsInt, IsInt, IsObject ] );

#############################################################################
##
##  <#GAPDoc Label="AddMatrixColumns">
##  <ManSection>
##  <Oper Name="AddMatrixColumnsRight" Arg='M,i,j,elm'/>
##  <Oper Name="AddMatrixColumns" Arg='M,i,j,elm'/>
##
##  <Returns>nothing</Returns>
##
##  <Description>
##  <P/>
##  Adds the product of <A>elm</A> with the <A>j</A>-th column of the mutable matrix <A>M</A> to its <A>i</A>-th
##  column in-place. The <A>j</A>-th column is multiplied with <A>elm</A> from the right.
##  <P/>
##  <Ref Oper="AddMatrixColumns"/> is a synonym of <Ref Oper="AddMatrixColumnsRight"/>. This was
##  chosen because linear combinations of columns of matrices are usually written as
##  <M>A \cdot v^T = A \cdot [v_1, ... ,v_n]^T</M> which multiplies scalars from the right.
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareOperation( "AddMatrixColumnsRight", [ IsMatrixOrMatrixObj and IsMutable, IsInt, IsInt, IsObject ] );
DeclareSynonym( "AddMatrixColumns", AddMatrixColumnsRight);

#############################################################################
##
##  <#GAPDoc Label="AddMatrixColumnsLeft">
##  <ManSection>
##  <Oper Name="AddMatrixColumnsLeft" Arg='M,i,j,elm'/>
##
##  <Returns>nothing</Returns>
##
##  <Description>
##  <P/>
##  Adds the product of <A>elm</A> with the <A>j</A>-th column of the mutable matrix <A>M</A> to its <A>i</A>-th
##  column in-place. The <A>j</A>-th column is multiplied with <A>elm</A> from the left.
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareOperation( "AddMatrixColumnsLeft", [ IsMatrixOrMatrixObj and IsMutable, IsInt, IsInt, IsObject ] );

#############################################################################
##
##  <#GAPDoc Label="PositionNonZeroInRow">
##  <ManSection>
##  <Oper Name="PositionNonZeroInRow" Arg='M,i[,from]'/>
##
##  <Returns>a positive integer</Returns>
##
##  <Description>
##  <P/>
##  Returns the position of the first nonzero entry in the <A>i</A>-th row of
##  the matrix <A>M</A>, or <C>NrCols( M ) + 1</C> if the row is zero.
##  If the optional argument <A>from</A> is given, the search starts after
##  position <A>from</A>.
##  <Example><![CDATA[
##  gap> M:= Matrix( IsGenericMatrixRep, Rationals, [ [ 0, 2, 3 ], [ 0, 0, 0 ] ] );;
##  gap> PositionNonZeroInRow( M, 1 );  PositionNonZeroInRow( M, 1, 2 );
##  2
##  3
##  gap> PositionNonZeroInRow( M, 2 );
##  4
##  ]]></Example>
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareOperation( "PositionNonZeroInRow", [ IsMatrixOrMatrixObj, IsPosInt ] );
DeclareOperation( "PositionNonZeroInRow", [ IsMatrixOrMatrixObj, IsPosInt, IsInt ] );

#############################################################################
##
##  <#GAPDoc Label="SwapMatrixRows">
##  <ManSection>
##  <Oper Name="SwapMatrixRows" Arg='M,i,j'/>
##
##  <Returns>nothing</Returns>
##
##  <Description>
##  <P/>
##  Swaps the <A>i</A>-th row and <A>j</A>-th row of a mutable matrix <A>M</A>.
##  <Example><![CDATA[
##  gap> M:= Matrix( IsGenericMatrixRep, Rationals, [ [ 1, 2 ], [ 3, 4 ] ] );;
##  gap> SwapMatrixRows( M, 1, 2 );  Unpack( M );
##  [ [ 3, 4 ], [ 1, 2 ] ]
##  gap> SwapMatrixColumns( M, 1, 2 );  Unpack( M );
##  [ [ 4, 3 ], [ 2, 1 ] ]
##  ]]></Example>
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareOperationKernel( "SwapMatrixRows", [ IsMatrixOrMatrixObj and IsMutable, IsInt, IsInt ], SWAP_MAT_ROWS );

#############################################################################
##
##  <#GAPDoc Label="SwapMatrixColumns">
##  <ManSection>
##  <Oper Name="SwapMatrixColumns" Arg='M,i,j'/>
##
##  <Returns>nothing</Returns>
##
##  <Description>
##  <P/>
##  Swaps the <A>i</A>-th column and <A>j</A>-th column of a mutable matrix <A>M</A>.
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareOperationKernel( "SwapMatrixColumns", [ IsMatrixOrMatrixObj and IsMutable, IsInt, IsInt ], SWAP_MAT_COLS );

#############################################################################
##
##  <#GAPDoc Label="AddMatrix">
##  <ManSection>
##  <Oper Name="AddMatrix" Arg='M, N[, c]'/>
##
##  <Returns>nothing</Returns>
##
##  <Description>
##  Computes the calculation <M>M + N \cdot c</M> in-place, storing the result in <A>M</A>.
##  If the optional argument <A>c</A> is omitted, then <A>N</A> is added directly.
##  The matrices must have the same dimensions, otherwise the result is undefined.
##  As for <C>+</C>, the two matrices must be of one kind, and matrix objects
##  must have the same representation and equal base domains.
##  If both of the matrices are lists-of-lists, then the operation is delegated
##  row by row to <Ref Oper="AddRowVector"/>.
##  <Example><![CDATA[
##  gap> mat1 := [ [ 1, 2 ], [ 3, 4 ] ];
##  [ [ 1, 2 ], [ 3, 4 ] ]
##  gap> mat2 := [ [ 1, 0 ], [ 3, -1 ] ];
##  [ [ 1, 0 ], [ 3, -1 ] ]
##  gap> AddMatrix( mat1, mat2, 2 );
##  gap> mat1;
##  [ [ 3, 2 ], [ 9, 2 ] ]
##  gap> mat2;
##  [ [ 1, 0 ], [ 3, -1 ] ]
##  gap> AddMatrix( mat1, [ [ 1, 0], [ 3, -1] ] );
##  gap> mat1;
##  [ [ 4, 2 ], [ 12, 1 ] ]
##  ]]></Example>
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareOperation( "AddMatrix", [ IsMatrixOrMatrixObj and IsMutable, IsMatrixOrMatrixObj ] );
DeclareOperation( "AddMatrix", [ IsMatrixOrMatrixObj and IsMutable, IsMatrixOrMatrixObj, IsScalar ] );

#############################################################################
##
##  <#GAPDoc Label="MultMatrix">
##  <ManSection>
##  <Oper Name="MultMatrix" Arg='mat, c'/>
##  <Oper Name="MultMatrixLeft" Arg='mat, c'/>
##  <Oper Name="MultMatrixRight" Arg='mat, c'/>
##
##  <Returns>nothing</Returns>
##
##  <Description>
##  These functions multiply the entries of <A>mat</A> by <A>c</A> in-place.
##  <Ref Oper="MultMatrixRight"/> performs the operation <A>mat</A><C>*</C><A>c</A>,
##  whereas <Ref Oper="MultMatrixLeft"/> performs the operation <A>c</A><C>*</C><A>mat</A>
##  and <Ref Oper="MultMatrix"/> is an alias for <Ref Oper="MultMatrixLeft"/>.
##  In all of these, if the matrix <A>mat</A> is a lists-of-lists, then the
##  operation is delegated row by row to <Ref Oper="MultVectorRight"/> and
##  <Ref Oper="MultVectorLeft"/>.
##  <Example><![CDATA[
##  gap> mat1 := [ [ 1, 2 ], [ 3, 4 ] ];
##  [ [ 1, 2 ], [ 3, 4 ] ]
##  gap> MultMatrixRight(mat1, -2);
##  gap> mat1;
##  [ [ -2, -4 ], [ -6, -8 ] ]
##  gap> MultMatrix(mat1, -2); # Note that this is the same as calling MultMatrixLeft(mat1, -2)
##  gap> mat1;
##  [ [ 4, 8 ], [ 12, 16 ] ]
##  gap> A := FreeAssociativeAlgebra(Rationals, 2);
##  <algebra over Rationals, with 2 generators>
##  gap> mat2 := [ [ A.1, A.2 ], [ A.1 * 2, A.2 * 3 ] ];
##  [ [ (1)*x.1, (1)*x.2 ], [ (2)*x.1, (3)*x.2 ] ]
##  gap> MultMatrixLeft(mat2, A.1);
##  gap> mat2;
##  [ [ (1)*x.1^2, (1)*x.1*x.2 ], [ (2)*x.1^2, (3)*x.1*x.2 ] ]
##  gap> mat2 := [ [ A.1, A.2 ], [ A.1 * 2, A.2 * 3 ] ];
##  [ [ (1)*x.1, (1)*x.2 ], [ (2)*x.1, (3)*x.2 ] ]
##  gap> MultMatrixRight(mat2, A.1);
##  gap> mat2;
##  [ [ (1)*x.1^2, (1)*x.2*x.1 ], [ (2)*x.1^2, (3)*x.2*x.1 ] ]
##  ]]></Example>
##  </Description>
##  </ManSection>
##  <#/GAPDoc>
##
DeclareOperation( "MultMatrixRight", [ IsMatrixOrMatrixObj and IsMutable, IsScalar ] );
DeclareOperation( "MultMatrixLeft", [ IsMatrixOrMatrixObj and IsMutable, IsScalar ] );
DeclareSynonym( "MultMatrix", MultMatrixLeft );
