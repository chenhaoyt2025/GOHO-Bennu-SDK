#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
D="$(mktemp -d "${TMPDIR:-/tmp}/goho-bennu-test.XXXXXX")"
CXX="${CXX:-c++}"
for spec in wet_stereo_swap:01-wet-stereo-swap shape_low_pass:02-shape-low-pass; do
  test=${spec%%:*}; example=${spec#*:}
  "$CXX" -std=c++11 -Wall -Wextra -Werror -I"examples/$example" "tests/$test.cc" -o "$D/$test"
  "$D/$test"
  printf '%s: PASS\n' "$test"
done
