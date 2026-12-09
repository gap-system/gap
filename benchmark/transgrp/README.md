# Benchmarks for constructing transitive groups

Timings of `MakeTransitiveGroups( n )` from `examine4`, which constructs
all transitive groups of degree n, for n = 12, 16 and 20. `examine4`,
`pnormea.g` and `mintransind.g` are the code with which the library of
transitive groups was built. They exercise normalizers, subgroup lattices
and conjugacy tests in permutation groups.

## Usage

    benchmark/run.py transgrp --timeout 600 -o before.json
    # change the code
    benchmark/run.py transgrp --timeout 600 -o after.json
    benchmark/compare.py before.json after.json

`../README.md` describes the options. The cases need the packages transgrp
and primgrp. Degrees 16 and 20 take about 90 seconds each, close to the
default limit of 120.

The result of a case is the number of groups constructed, which
`expected.json` has from `NrTransitiveGroups`.
