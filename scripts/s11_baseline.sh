#!/bin/sh
# Regenerate — then verify — the S11 refusal-rate baseline report
# (ADR-0051) with the test suite's own harness.
#
#   sh scripts/s11_baseline.sh [preset]      (default: linux-gcc-release)
#
# 1. configures and builds CAD_0_tests with the preset (the CI's own flags);
# 2. runs the S11 harness with CAD_0_S11_WRITE_REPORT, which rewrites
#    tests/corpus/report/baseline_v1.md from the current kernel;
# 3. runs the harness again WITHOUT the variable: the TU compares the
#    report it just wrote with a fresh, complete classification — the
#    committed report must be the one the current kernel produces.
#
# Only the harness is rebuilt and run here: the oracle dumps are NOT
# regenerated (that needs OCCT on the developer's machine — see
# scripts/occt_oracle/oracle.py --verify for the byte-identical check).
set -eu

root=$(git rev-parse --show-toplevel)
cd "$root"
preset="${1:-linux-gcc-release}"
export CPM_SOURCE_CACHE="${CPM_SOURCE_CACHE:-$HOME/.cache/CPM}"

cmake --preset "$preset" > /dev/null
cmake --build --preset "$preset" --target CAD_0_tests

report="tests/corpus/report/baseline_v1.md"
CAD_0_S11_WRITE_REPORT="$report" "build/$preset/bin/CAD_0_tests" -tc='S11*'
echo "s11_baseline: wrote $report — verifying it against a fresh run"
"build/$preset/bin/CAD_0_tests" -tc='S11*'
