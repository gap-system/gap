#!/usr/bin/env python3
#############################################################################
##
##  This file is part of GAP, a system for computational discrete algebra.
##
##  Copyright of GAP belongs to its developers, whose names are too numerous
##  to list here. Please refer to the COPYRIGHT file for details.
##
##  SPDX-License-Identifier: GPL-2.0-or-later
##
"""Check the results of the MeatAxe cases against verify.g, see README.md.

Runs verify.g, which computes results without the MeatAxe, once for each
module of cases.g, and compares them with expected.json or with the results
in a JSON file written by run.py. The exit code is 1 if a result differs.
"""

import argparse
import concurrent.futures
import json
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))


def gap(args, variables, script, timeout=None):
    out = subprocess.run(
        [args.gap, "-q", "-A", "--quitonbreak", "-l", args.gaproot + ";",
         "-c", variables, script],
        cwd=HERE, capture_output=True, text=True, stdin=subprocess.DEVNULL,
        timeout=timeout, check=False)
    return out.stdout + out.stderr


def module(name):
    """The prefix shared by the cases of the module of a case."""
    head, dot, _ = name.rpartition(".")
    return head + dot if dot and "/" in head else name


def verify(args, prefix):
    """The results verify.g computes for the cases starting with prefix."""
    try:
        out = gap(args, f'MTXB_VERIFY := "{prefix}";;', "verify.g",
                  args.timeout)
    except subprocess.TimeoutExpired:
        return {}, "timeout"
    found = dict(re.findall(r"^@VERIFY\t([^\t]*)\t(.*)$", out, re.MULTILINE))
    error = re.search(r"^Error, .*$", out, re.MULTILINE)
    return found, error[0] if error else None


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("results", nargs="?",
                   default=os.path.join(HERE, "expected.json"),
                   help="expected.json (default) or a file from run.py")
    p.add_argument("--gap", default=os.path.join(ROOT, "gap"),
                   help="GAP executable (default: %(default)s)")
    p.add_argument("--gaproot", default=ROOT,
                   help="GAP root directory (default: %(default)s)")
    p.add_argument("--filter", default="", metavar="REGEX",
                   help="only the cases whose name matches")
    p.add_argument("--timeout", type=int, default=600, metavar="SECONDS",
                   help="time limit for each module (default: 600)")
    p.add_argument("--jobs", type=int, default=1, metavar="N",
                   help="number of GAP processes to run at once (default: 1)")
    args = p.parse_args()
    args.gap = os.path.abspath(args.gap)
    args.gaproot = os.path.abspath(args.gaproot)

    with open(args.results, encoding="utf-8") as f:
        results = json.load(f)
    if "cases" in results:
        results = {name: case["result"] if case["status"] == "ok"
                   else case["status"]
                   for name, case in results["cases"].items()}

    names = re.findall(r"^@CASE\t(.*)$",
                       gap(args, "BENCHMARK_CASE := fail;;", "runcase.g"),
                       re.MULTILINE)
    names = [name for name in names if re.search(args.filter, name)]
    prefixes = list(dict.fromkeys(module(name) for name in names))

    computed = {}
    failed = 0
    with concurrent.futures.ThreadPoolExecutor(args.jobs) as pool:
        for prefix, (found, error) in zip(
                prefixes, pool.map(lambda x: verify(args, x), prefixes)):
            computed.update(found)
            if error:
                failed += 1
                print(f"{prefix}: {error}", flush=True)

    families = {}
    wrong = 0
    for name in names:
        family = families.setdefault(name.split("/")[0], [0, 0, 0])
        family[0] += 1
        if name not in computed:
            continue
        family[1] += 1
        if results.get(name) != computed[name]:
            family[2] += 1
            wrong += 1
            print(f"{name}: recorded {results.get(name)}, "
                  f"verified {computed[name]}")
    print(f"\n{'family':14} {'cases':>5} {'verified':>8} {'differ':>6}")
    for family, (k, v, w) in families.items():
        print(f"{family:14} {k:5} {v:8} {w:6}")
    print(f"\n{len(names)} cases, {len(computed)} verified, {wrong} differ; "
          f"verify.g failed for {failed} of {len(prefixes)} modules")
    sys.exit(1 if wrong else 0)


if __name__ == "__main__":
    main()
