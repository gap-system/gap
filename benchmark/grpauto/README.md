# Benchmarks for automorphism groups and isomorphism tests

Timings of `AutomorphismGroup` and `IsomorphismGroups` for finite groups,
which run through `lib/morpheus.gi`, `lib/autsr.gi`, `lib/grppcaut.gi`
and `lib/grppcext.gi`, and through the autpgrp package for p-groups. A
change there easily makes one input much faster and another much slower,
or a computation that took seconds take hours, as in issue #6940; so
measure it on all of these, before and after.

## Usage

In a GAP checkout that has been built:

    benchmark/run.py grpauto -o before.json
    # change the code
    benchmark/run.py grpauto -o after.json
    benchmark/compare.py before.json after.json

The options of `run.py` and the output of `compare.py` are described in
`benchmark/pbt/README.md`. The cases need the packages smallgrp, transgrp,
primgrp, perfgrp and autpgrp; anupq is not loaded, so p-groups of order
above 2000 go through `PatheticIsomorphism` as well.

A few cases take more than the default time limit of 120 seconds, so run
with `--timeout 300`. Both functions use random choices, and some cases
take twice as long for one seed as for another. Before trusting a change
of less than that, run with `--seeds 4` or more.

## What is timed

For most inputs G there are two cases:

| case                 | computation                                       |
|----------------------|---------------------------------------------------|
| `.AutomorphismGroup` | `Size( AutomorphismGroup( G ) )`                  |
| `.IsomorphismGroups` | `IsomorphismGroups( G, H )` for a copy H of G     |

The copy H is a conjugate of G by a random permutation or matrix, or for a
pc group the pc group that `IsomorphismPcGroup` makes from a permutation
group, in each case given by random generators. Cases for two given groups
G and H have only the second computation. A case is called
`<family>/<input>.<computation>`.

| family        | groups                                                     |
|---------------|------------------------------------------------------------|
| `simple`      | alternating groups, groups of Lie type of small rank, Mathieu groups, J1, J2, HS |
| `almost`      | symmetric groups, PGL(2,q), other almost simple groups, also in other actions |
| `products`    | direct products and powers of almost simple groups, also with abelian groups |
| `wreath`      | wreath products in their imprimitive actions             |
| `affine`      | the affine primitive groups of degree 8, 16, 25 and 27 that are not solvable |
| `radical`     | perfect groups of order 960 to 7680 and products, with a nontrivial solvable radical |
| `solvable`    | solvable groups as pc and permutation groups: AGL(1,q), products, wreath products, groups from the small groups library |
| `pgroup`      | extraspecial groups, p-quotients of free groups, Sylow subgroups, groups of order 64 to 3125 |
| `abelian`     | abelian groups as pc and permutation groups              |
| `nilpotent`   | products of p-groups for different primes                 |
| `matrix`      | classical matrix groups over small fields                 |
| `transitive`  | transitive groups of degree 12 to 40                      |
| `pairs`       | groups that are not isomorphic but agree in the invariants that `IsomorphismGroups` checks first, and isomorphic groups in different representations |
| `issue`       | inputs from issues: slow computations, wrong results, errors |
| `hulpke`      | pairs of pc groups of order 6272 to 29160 that are not isomorphic, collected by Alexander Hulpke for the tests that were in this directory before; also the first group of each pair against its own pc presentation |
| `batch`       | all groups of an order or degree in one case, to show the overhead per call |

The result of a case is the order of the automorphism group, or `iso` if
`IsomorphismGroups` returns an isomorphism and `fail` if it returns `fail`.
Before `iso` is recorded, the map is checked to be an isomorphism, outside
of the timing. A batch case records the number of groups and two sums over
the orders of their automorphism groups, or how many isomorphisms it found.

## How a case is run

`run.py` starts a new GAP for every case and seed:

    gap -q -A --quitonbreak \
        -c 'BENCHMARK_CASE := "<name>";; BENCHMARK_SEED := <seed>;;' \
        runcase.g

`runcase.g` builds the input of the case with the seed 1, resets the random
sources to the seed of the run and times the computation with `Runtime`.

## Expected results

`expected.json` holds the result of every case, and `run.py --check` exits
with an error unless each case finishes with it. These results do not just
repeat what GAP said: an `iso` is checked when it is recorded, and
`verify.py` computes the other results, where it can, without
`AutomorphismGroup` and `IsomorphismGroups`, and compares them with
`expected.json` or with a file written by `run.py`:

    benchmark/grpauto/verify.py --jobs 8

`verify.g` describes the methods: formulas for simple, almost simple,
abelian and extraspecial groups and for wreath products of simple groups,
the direct factors of a group, a search over the images of generators,
the small groups library, and invariants that tell groups apart.

Some inputs have no isomorphism case because `IsomorphismGroups` took more
than two minutes for them, most more than five, in December 2026: p-groups
(most p-quotients, extraspecial groups of order 2^9 and 5^5, Sylow
subgroups of S_27, a group of order 512), the direct powers A5^4 and
L2(7)^3, S3^6, four transitive groups, the two pairs of order 15552 of the
earlier tests, and four inputs from issues and `tst/testextra/grpauto.tst`.
For `PrimitiveGroup(16,20)` it ran into an error. The extraspecial group of
order 3^7 and exponent 3 is left out altogether, as `AutomorphismGroup`
took more than five minutes for it as well.

## fuzz.g

`fuzz.g` is not a benchmark but a randomized correctness test. For random
groups of order at most 200 from the small groups library, as pc groups
and as permutation groups, it compares the order of the automorphism group
with brute force, and checks `IsomorphismGroups` and `PatheticIsomorphism`
for a random copy and for another group of the same order:

    cd benchmark/grpauto
    ../../gap -q -A --quitonbreak -c 'AUTB_FUZZ := [ 1, 20 ];;' fuzz.g

The first number is the seed, the second the number of groups. Most groups
take a second or two, some a few minutes.

## Adding a case

In `cases.g`, call `AUTB_Group( family, name, make )` with a function
`make` returning the group to get both cases above, `AUTB_Pair( family,
name, makeG, makeH )` for an isomorphism test of two given groups, or
`AUTB_AddCase` for anything else. The comments there say more. Then run
`run.py grpauto --filter <name> --update` and `verify.py --filter <name>`.
