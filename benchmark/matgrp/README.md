# Benchmarks for `IsFinite` of matrix groups

Timings of `IsFinite` in `lib/grpramat.gi` for 153 groups of cyclotomic
matrices. It reduces such a group modulo a prime, builds a presentation of
the image and evaluates its relators in the group.

## Usage

    benchmark/run.py matgrp --seeds 4 -o before.json
    # change the code
    benchmark/run.py matgrp --seeds 4 -o after.json
    benchmark/compare.py before.json after.json

`../README.md` describes the options. The cases need the package smallgrp.

Both the reduction and the presentation are random, and the spread is
large: one of these groups took between 1.0 and 7.2 seconds on the same
code, depending only on the seed. So use several seeds. The seed is set
right before `IsFinite`, after the group is built.

## What is timed

| family         | groups                                                    |
|----------------|-----------------------------------------------------------|
| `imf`          | the irreducible maximal finite subgroups `ImfMatrixGroup( n, q, z )` of GL(n,Z), all for n up to 9 and some up to 13 |
| `cyc`          | an `imf` group with a scalar root of unity added: finite, not rational |
| `rep`          | the image of the last irreducible representation of a small group |
| `randsub`      | two random elements of an `imf` group                     |
| `infinite`     | SL(2,Z), SL(3,Z), a free group, the Heisenberg group, a scaling, and `imf` groups with a transvection or 2I added |
| `cyc-infinite` | the group of issue #6563, and groups of its shape: infinite, not rational |

The result of a case is the value of `IsFinite`. The answers in
`expected.json` follow from how each group is built, not from a run of GAP.
