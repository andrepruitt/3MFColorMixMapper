# UNCLASSIFIED
# Copyright (c) 2026 Salt City Software
#------------------------------------------------------------------------------
# @file FunctionCoverage.py
# @brief Report function coverage for the mapper.
# @date 2026-12-25
# @details Read GCC coverage data from the build directory after running the tests.
#          Combine functions compiled into several targets before counting hits.
# @param None. Command-line options are parsed in main.
# @return The process exits successfully when every reported function ran.
#------------------------------------------------------------------------------
"""Report first-party function execution from a dedicated GCC coverage build."""

import argparse
from collections import Counter
import json
from pathlib import Path
import subprocess
import sys

PROJECT = Path(__file__).resolve().parents[1]


#------------------------------------------------------------------------------
# @brief Collect execution counts from all instrumented targets.
# @details Match functions by relative path, source line and demangled signature.
# @param aBuild Root of the instrumented build tree.
# @param aGcov Path or command name for the matching GCC coverage tool.
# @return A counter of executions for each project function.
#------------------------------------------------------------------------------
def collect(aBuild, aGcov):
   """Sum execution counts across targets that share an implementation."""
   tFunctions = Counter()
   tSources = {PROJECT / "inc", PROJECT / "src"}
   for tNotes in sorted(aBuild.rglob("*.gcno")):
      tProcess = subprocess.run([aGcov, "-jt", str(tNotes)], capture_output=True, text=True, check=True)
      tReport = json.loads(tProcess.stdout)
      for tFile in tReport["files"]:
         # Resolve relative paths from the compilation directory recorded by GCC.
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


#------------------------------------------------------------------------------
# @brief Print a coverage summary and optionally list all functions.
# @details Reject an empty report so a missing coverage build cannot pass.
# @param None. Arguments come from the command line.
# @return Zero for full coverage or one when a function was missed.
#------------------------------------------------------------------------------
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
   # Count every hit even when the listing only shows missed functions.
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
