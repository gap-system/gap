# InducedPcgsByPcSequence for a tail of a permutation group pcgs that is not
# known to belong to an elementary abelian series ran into a "no method found"
# error for EANormalSeriesByPcgs; see GitHub issue #6782
gap> s := Socle( SymmetricGroup( 4 ) );;
gap> ind := InducedPcgsByPcSequence( Pcgs( s ), [ (1,4)(2,3), (1,2)(3,4) ] );
Pcgs([ (1,4)(2,3), (1,2)(3,4) ])
gap> ForAll( s, x -> PcElementByExponents( ind, ExponentsOfPcElement( ind, x ) ) = x );
true
gap> ExponentsOfPcElement( ind, (1,3)(2,4) );
[ 1, 1 ]
gap> pcgs := Pcgs( SymmetricGroup( 4 ) );;
gap> ind := InducedPcgsByPcSequence( pcgs, pcgs{ [ 2 .. 4 ] } );;
gap> Group( ind ) = AlternatingGroup( 4 );
true
gap> ForAll( AlternatingGroup( 4 ),
>      x -> PcElementByExponents( ind, ExponentsOfPcElement( ind, x ) ) = x );
true
