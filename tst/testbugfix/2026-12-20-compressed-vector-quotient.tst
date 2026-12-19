# Dividing a compressed vector by a scalar outside its field raised an error.
gap> v := [ Z(2)^0, 0*Z(2) ];;  ConvertToVectorRep( v, 2 );;
gap> v / Z(4);
[ Z(2^2)^2, 0*Z(2) ]
gap> v / Z(2^9) = v * Z(2^9)^-1;
true
gap> v := [ Z(3)^0, Z(3) ];;  ConvertToVectorRep( v, 3 );;
gap> v / Z(9);
[ Z(3^2)^7, Z(3^2)^3 ]
gap> v := [ Z(4), Z(2)^0 ];;  ConvertToVectorRep( v, 4 );;
gap> v / Z(8) = v * Z(8)^-1;
true

# Quotients by scalars in the field stay compressed, but the quotient of an
# immutable vector was mutable.
gap> Is8BitVectorRep( v / Z(4) );
true
gap> IsMutable( v / Z(4) );
true
gap> IsMutable( Immutable( v ) / Z(4) );
false
