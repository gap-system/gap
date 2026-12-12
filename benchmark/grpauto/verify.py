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
"""Check the results of the grpauto cases against verify.g, see README.md.

Runs verify.g, which computes results without AutomorphismGroup and
IsomorphismGroups, once for each case of cases.g, and compares them with
expected.json or with the results in a JSON file written by run.py. The
exit code is 1 if a result differs.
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


def verify(args, name):
    """The method and result verify.g computes for a case, or None."""
    try:
        out = gap(args, f'AUTB_VERIFY := "{name}";;', "verify.g",
                  args.timeout)
    except subprocess.TimeoutExpired:
        return None, "timeout"
    found = re.search(r"^@VERIFY\t[^\t]*\t([^\t]*)\t(.*)$", out, re.MULTILINE)
    error = re.search(r"^Error, .*$", out, re.MULTILINE)
    return (found[1], found[2]) if found else None, \
        error[0] if error else None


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
                   help="time limit for each case (default: 600)")
    p.add_argument("--jobs", type=int, default=1, metavar="N",
                   help="number of GAP processes to run at once (default: 1)")
    p.add_argument("-o", "--output", metavar="FILE",
                   help="also write the computed results to this JSON file")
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

    families = {}
    methods = {}
    computed = {}
    wrong = 0
    failed = 0
    with concurrent.futures.ThreadPoolExecutor(args.jobs) as pool:
        for name, (found, error) in zip(
                names, pool.map(lambda x: verify(args, x), names)):
            family = families.setdefault(name.split("/")[0], [0, 0, 0])
            family[0] += 1
            if error:
                failed += 1
                print(f"{name}: {error}", flush=True)
            if found is None:
                continue
            method, result = found
            computed[name] = {"method": method, "result": result}
            family[1] += 1
            methods[method] = methods.get(method, 0) + 1
            if results.get(name) != result:
                family[2] += 1
                wrong += 1
                print(f"{name}: recorded {results.get(name)}, "
                      f"verified {result} ({method})", flush=True)
    if args.output:
        with open(args.output, "w", encoding="utf-8") as f:
            json.dump(computed, f, indent=1)
            f.write("\n")
    print(f"\n{'family':14} {'cases':>5} {'verified':>8} {'differ':>6}")
    for family, (k, v, w) in families.items():
        print(f"{family:14} {k:5} {v:8} {w:6}")
    print("\nmethods: " + ", ".join(f"{m} {k}" for m, k in
                                     sorted(methods.items())))
    print(f"{len(names)} cases, {sum(methods.values())} verified, "
          f"{wrong} differ; verify.g failed for {failed}")
    sys.exit(1 if wrong else 0)


if __name__ == "__main__":
    main()
