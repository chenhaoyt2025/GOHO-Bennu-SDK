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
"$CXX" -std=c++11 -Wall -Wextra -Werror -I. tests/port_performance.cc -o "$D/port_performance"
"$D/port_performance"
printf 'port_performance: PASS\n'
"$CXX" -std=c++11 -Wall -Wextra -Werror -I. tests/engine_indicator.cc -o "$D/engine_indicator"
"$D/engine_indicator"
printf 'engine_indicator: PASS\n'
"$CXX" -std=c++11 -Wall -Wextra -Werror -Wno-unused-local-typedefs -Wno-unused-parameter -DTEST \
  -Igoho_modules -Igoho_dsp/include -Ithird_party/mutable_instruments \
  tests/bennu_board_reverb.cc -o "$D/bennu_board_reverb"
"$D/bennu_board_reverb"
printf 'bennu_board_reverb: PASS\n'
