# UNCLASSIFIED
# Copyright (c) 2026 Salt City Software
"""Report first-party function execution from a dedicated GCC coverage build."""

import argparse
from collections import Counter
import json
from pathlib import Path
import subprocess
import sys

PROJECT = Path(__file__).resolve().parents[1]


def collect(aBuild, aGcov):
   """Sum execution counts across targets that share an implementation."""
   tFunctions = Counter()
   tSources = {PROJECT / "inc", PROJECT / "src"}
   for tNotes in sorted(aBuild.rglob("*.gcno")):
      tProcess = subprocess.run([aGcov, "-jt", str(tNotes)], capture_output=True, text=True, check=True)
      tReport = json.loads(tProcess.stdout)
      for tFile in tReport["files"]:
         tPath = (Path(tReport["current_working_directory"]) / tFile["file"]).resolve()
         if tPath.parent not in tSources:
            continue
         for tFunction in tFile["functions"]:
            tName = tFunction["demangled_name"]
            if tName.startswith(("std::", "QtPrivate::")):
               continue
            tKey = (str(tPath.relative_to(PROJECT)), tFunction["start_line"], tName)
            tFunctions[tKey] += tFunction["execution_count"]
   return tFunctions


def main():
   """Return failure for missing instrumentation or unexecuted functions."""
   tParser = argparse.ArgumentParser(description=__doc__)
   tParser.add_argument("build", type=Path)
   tParser.add_argument("--gcov", default="gcov")
   tParser.add_argument("--list", action="store_true", help="include executed functions")
   tArguments = tParser.parse_args()
   tFunctions = collect(tArguments.build.resolve(), tArguments.gcov)
   if not tFunctions:
      tParser.error("No project functions found. Use a fresh GCC build with --coverage.")
   tHit = 0
   for (tFile, tLine, tName), tCount in sorted(tFunctions.items()):
      if tCount:
         tHit += 1
      if tArguments.list or not tCount:
         print(f"{tFile}:{tLine}  {tCount:8d}  {tName}")
   print(f"Executed {tHit}/{len(tFunctions)} functions ({100 * tHit / len(tFunctions):.2f}%)")
   return int(tHit != len(tFunctions))


if __name__ == "__main__":
   sys.exit(main())

# UNCLASSIFIED
