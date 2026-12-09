# Benchmarks for `TransitiveClosureBinaryRelation`

Timings of `TransitiveClosureBinaryRelation` for the relation on the states
of `GrigorchukMachine^i` from the package FR, for i = 5, 6 and 7, in which
a state is related to its successors. Building the relation is not timed.

## Usage

    benchmark/run.py transclosure --timeout 600 -o before.json
    # change the code
    benchmark/run.py transclosure --timeout 600 -o after.json
    benchmark/compare.py before.json after.json

`../README.md` describes the options. The cases need the package fr, and
i = 7 takes more than the default limit of 120 seconds.

The result of a case is the number of pairs in the closure.
