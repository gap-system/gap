# NormalizerPermGroup with a known subgroup L of the normalizer
#@local S, E, T
gap> START_TEST("2026-12-09-NormalizerPermGroup.tst");

# transitive S
gap> S := SymmetricGroup(7);;
gap> E := Group((1,2,3,4,5,6,7), (2,3,5)(4,7,6));;
gap> Size(NormalizerPermGroup(S, E, TrivialSubgroup(S)));
42
gap> Size(NormalizerPermGroup(S, E, E));
42

# intransitive S
gap> S := Group((1,2), (1,2,3), (4,5), (4,5,6));;
gap> E := Group((1,2,3), (4,5,6));;
gap> Size(NormalizerPermGroup(S, E, TrivialSubgroup(S)));
36

# E not contained in S
gap> T := Group((1,2,3,4,5,6));;
gap> Size(NormalizerPermGroup(S, T, TrivialSubgroup(S)));
2
gap> Size(NormalizerPermGroup(S, T));
2

#
gap> STOP_TEST("2026-12-09-NormalizerPermGroup.tst");
