#!/usr/bin/env python3
import argparse
import ast
import re
import sys

import clingo

ANSWER = re.compile(r"\bAnswer Set (\[.*\])\s*$")


def main() -> int:
    ap = argparse.ArgumentParser(description="Check an amoclingo (AIJ version) answer set.")
    ap.add_argument("-p", "--program", required=True, help="checker encoding")
    ap.add_argument("output", help="output file of amoclingo")
    args = ap.parse_args()

    atoms = None
    unsat = False
    with open(args.output) as fh:
        for line in fh:
            match = ANSWER.search(line)
            if match:
                atoms = ast.literal_eval(match.group(1))
            elif line.strip() == "UNSAT":
                unsat = True

    if atoms is None:
        print("RESULT: UNSAT, not checked" if unsat else "RESULT: no answer set in the output")
        return 0 if unsat else 2

    ctl = clingo.Control(["--warn=none"])
    ctl.load(args.program)
    ctl.add("answer", [], "\n".join(f"{a}." for a in atoms if not a.startswith("__")))
    ctl.ground([("base", []), ("answer", [])])
    passed = ctl.solve().satisfiable
    print("RESULT: PASSED" if passed else "RESULT: FAILED")
    return 0 if passed else 1


if __name__ == "__main__":
    sys.exit(main())
