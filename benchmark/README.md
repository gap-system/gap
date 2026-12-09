# Benchmarks

Timings of GAP library code on many inputs, to measure a change before and
after. This directory is not part of the release archives.

## Layout

Each directory with a `runcase.g` is a suite of timed cases, with a
`README.md` of its own:

| suite          | what is timed                                            |
|----------------|----------------------------------------------------------|
| `pbt`          | the partition backtrack in `lib/stbcbckt.gi`             |
| `matgrp`       | `IsFinite` for groups of cyclotomic matrices             |
| `transgrp`     | constructing the transitive groups of degree 12, 16, 20  |
| `transclosure` | `TransitiveClosureBinaryRelation`                        |

`run.py` runs a suite and `compare.py` compares two runs. `matobj` holds
micro-benchmarks of MatrixObj operations; each of its `bench-*.g` files is
read into GAP on its own and prints the time per operation. `grpauto` holds
older tests of `IsomorphismGroups`, run by `Test`.

## Usage

In a GAP checkout that has been built:

    benchmark/run.py pbt -o before.json
    # change the code
    benchmark/run.py pbt -o after.json
    benchmark/compare.py before.json after.json

The first argument of `run.py` is the suite, a directory relative to
`benchmark/` or to the working directory; without `-o` the results go to
`<suite>.json`. `run.py` prints a line for each case, with its time in
milliseconds and its result. `compare.py` lists the cases whose time
changed by more than 10% and by more than 20 ms, or whose result or status
changed, with both times and the factor, and sums up each family of cases,
the part of the name before the slash. With `--top N` it lists only the N
cases that gained and the N that lost the most time. `--markdown` prints
Markdown tables instead, with the lower of two times in bold where they are
not about the same. Options of `run.py`:

- `--list` prints the names of the cases.
- `--filter REGEX` runs only the cases whose name matches, for example
  `--filter ^wreath/`.
- `--seeds N` runs each case with N different random seeds; `compare.py`
  takes the fastest run.
- `--timeout SECONDS` is the time limit for each run, 120 by default.
- `--jobs N` runs N cases at once.
- `--check` exits with an error unless every case finishes with the result
  recorded in the suite's `expected.json`. `--update` records the results
  of the run there.
- `--gaproot DIR --gap EXE` times the library of the GAP root `DIR` with
  the executable `EXE`. That root need neither be built nor contain these
  files, so one built checkout can time others whose kernel is the same.

## How a case is run

`run.py` starts a new GAP in the directory of the suite for every case and
seed:

    gap -q -A --quitonbreak \
        -c 'BENCHMARK_CASE := "<name>";; BENCHMARK_SEED := <seed>;;' runcase.g

So no case profits from what another computed, and one that exceeds the
time limit is stopped and reported as `timeout`. `runcase.g` builds the
input of the case, which is not timed, resets the random sources to the
seed, times the computation with `Runtime` and prints

    @RESULT <ms> <result>

with tabs between the fields. With `BENCHMARK_CASE := fail` it prints a
line `@CASE <name>` for each case instead. As GAP starts with `-A`, a suite
loads the packages it needs itself.

## Adding a suite

A suite needs a `runcase.g` as above, a `cases.g` that defines the cases,
an `expected.json` with the result of every case, and a `README.md`. Start
from the files of an existing suite, such as `transgrp`.
