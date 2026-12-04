#@local G, M, A, sizes
# MTX.ModuleAutomorphisms over non-prime fields: the residue field of the
# endomorphism ring of a summand could be computed too large, giving a wrong
# group order or the error "Z: <q> must be a positive prime power", and the
# generators of the radical part generated a subgroup that was too small.
# The automorphism group of the regular module is the unit group of the
# group algebra.
gap> sizes := function(G, F)
>      local M, A;
>      M := RegularModule(G, F)[2];
>      A := MTX.ModuleAutomorphisms(M);
>      return [Size(A), Size(Group(GeneratorsOfGroup(A)))];
>    end;;
gap> G := CyclicGroup(IsPermGroup, 2);;
gap> Set([1..10], i -> sizes(G, GF(4)));
[ [ 12, 12 ] ]
gap> Set([1..10], i -> sizes(G, GF(8)));
[ [ 56, 56 ] ]
gap> G := CyclicGroup(IsPermGroup, 3);;
gap> Set([1..10], i -> sizes(G, GF(9)));
[ [ 648, 648 ] ]
gap> G := SymmetricGroup(3);;
gap> Set([1..3], i -> sizes(G, GF(4)));
[ [ 2160, 2160 ] ]
