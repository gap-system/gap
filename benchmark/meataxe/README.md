# Benchmarks for the MeatAxe

Timings of the MeatAxe in `lib/meataxe.gi` and `lib/meatauto.gi`:
irreducibility, composition factors, homomorphisms and endomorphisms,
decompositions, automorphisms, submodule lattices, invariant forms and
isomorphism tests, on modules of many kinds, and of library functions that
use it. A change to that code easily makes one input much faster and
another much slower, so measure it on all of these, before and after.

## Usage

In a GAP checkout that has been built:

    benchmark/run.py meataxe -o before.json
    # change the code
    benchmark/run.py meataxe -o after.json
    benchmark/compare.py before.json after.json

The options of `run.py` and the output of `compare.py` are described in
`benchmark/pbt/README.md`. The cases need the packages primgrp, smallgrp
and classicalmaximals.

The MeatAxe is randomized, and one seed is one random path through it:
two versions of the code can differ on a case by a factor of 1.5 only
because they consume random numbers differently. Before trusting a change
of less than that, run with `--seeds 8` or more.

## What is timed

Most cases apply one MeatAxe function to one module; they are named
`<family>/<module>.<operation>`. The operations are the entries of
`MTXB_OPS` in `cases.g`, such as `CompositionFactors` (`MTX.CollectedFactors`),
`Endomorphisms` (`MTX.BasisModuleEndomorphisms`) or `Indecomposition`.
Each records an invariant of the answer, such as the dimensions of the
summands, after checking what is cheap to check: that homomorphisms are
homomorphisms and independent, that summands are submodules whose sum is
direct and the whole module, that forms are invariant. Inputs are given in
a random basis.

| family | modules |
|---|---|
| `perm` | permutation modules of Mathieu groups, J2, HS, L2(11), L3(4), U3(3), A7 and S8 on 3-sets, over GF(p) for each p dividing the group order and one not |
| `perm-large` | permutation modules of degree 77 to 759 of M22, M23, M24, J2, HS, McL and Co3 over GF(2), GF(3) and GF(5) |
| `regular` | regular modules of groups of order 8 to 360 |
| `maximals` | the natural modules of all maximal subgroups of eleven classical groups of dimension 3 to 8 from classicalmaximals, of all Aschbacher classes; each case does all of them |
| `natural` | natural modules of classical groups up to dimension 56, some with ten more generators as in issue #6281, and of SL(n, q^e) written over GF(q) |
| `tensor` | tensor squares and cubes, V ⊗ V* and exterior squares |
| `sympow` | symmetric powers of the natural module of SL(2,q), which are not semisimple from degree p on |
| `cyclic` | modules for one matrix: Jordan blocks, transpositions, and uniserial modules whose endomorphism ring has a large residue field |
| `sums` | direct sums of copies of a module, as in issue #6281, and non-split extensions |
| `lattice` | small modules with up to 212 submodules |
| `isomorphism` | isomorphism tests and homomorphism spaces between two modules |
| `callers` | `AutomorphismGroup` of groups of order 256 to 960, `IrreducibleModules` |
| `issue` | modules from reports; their generators are in `data/` |

## Expected results

`expected.json` holds the result of every case, and `run.py --check` exits
with an error unless each case finishes with it. These results do not just
repeat what the MeatAxe said: `verify.py` computes the results of 666 of the
1048 cases by other means and compares them with `expected.json`, or with a
file written by `run.py`:

    benchmark/meataxe/verify.py --jobs 8

`verify.g` describes the methods. Composition factors of modules of groups
with a character table in CTblLib come from their Brauer characters, and
the projective indecomposable modules from the decomposition matrix. The
endomorphism ring of a permutation module has the dimension of the rank of
the group. Modules built for their structure, such as Jordan blocks or
sums of copies of an absolutely irreducible module, have results given by
formulas. Homomorphisms of small modules come from solving linear
equations, and submodule lattices of small modules from sums of cyclic
submodules.

`fuzz.g` is not a benchmark but a randomized correctness test. It builds
random modules with at most 1024 vectors over fields of order 2 to 7, from
random matrices, extensions, direct sums and scalars, and checks the
submodule lattice, socle, radical, composition factors, endomorphisms,
absolute irreducibility, bilinear forms, decomposition, automorphism group
and isomorphisms against brute force:

    cd benchmark/meataxe
    ../../gap -q -A --quitonbreak -c 'MTXB_FUZZ := [ 1, 100 ];;' fuzz.g
