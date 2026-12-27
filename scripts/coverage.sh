#!/usr/bin/env bash
# Write an lcov report covering every .c file in src/. The coverage_report
# target in CMakeLists.txt runs this after the host tests.
#
# Files the tests didn't run are listed with no lines covered. Their lines come
# from a build with the Pico compiler (the coverage_lines target), as some of them
# only compile for the Pico. They can differ slightly from the host's, so files
# the tests did run don't use them.
#
# Usage: coverage.sh <host test build> <coverage_lines objects> <Pico gcov> <report>

set -euo pipefail
src="$(cd "$(dirname "$0")/../src" && pwd)"
host_tests=$1 pico_objects=$2 pico_gcov=$3 report=$4

lcov --quiet --capture --directory "$host_tests" \
    --include "$src/*" --output-file "$report.tested"

mapfile -t exclude_tested < <(sed -n 's/^SF:/--exclude=/p' "$report.tested")
lcov --quiet --capture --initial --directory "$pico_objects" --gcov-tool "$pico_gcov" \
    --include "$src/*" "${exclude_tested[@]}" --output-file "$report.untested"

lcov --quiet --add-tracefile "$report.tested" --add-tracefile "$report.untested" \
    --output-file "$report"
