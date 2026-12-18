#!/usr/bin/env bash
set -euo pipefail
die() { printf 'Error: %s\n' "$*" >&2; exit 1; }
[[ $# -le 1 ]] || die 'usage: bash scripts/build.sh [baseline|swap|lowpass|custom]'
mode=${1:-baseline}
S="$(cd "$(dirname "$0")/.." && pwd -P)"
T=${GOHO_TOOLCHAIN_PATH:-/Library/DaisyToolchain/0.2.0/arm}
[[ -x "$T/bin/arm-none-eabi-g++" || -x "$T/bin/arm-none-eabi-g++.exe" ]] || die 'Set GOHO_TOOLCHAIN_PATH to the GNU Arm 10.3.1 directory containing bin/.'
T="$(cd "$T" && pwd -P)"
banner="$("$T/bin/arm-none-eabi-g++" --version)"
[[ "$banner" == *10.3.1* ]] || die 'Use GNU Arm Embedded 10.3.1 to reproduce this SDK.'
D="$(mktemp -d "${TMPDIR:-/tmp}/goho-bennu-sdk.XXXXXX")"; D="$(cd "$D" && pwd -P)"
[[ "$D" != *[[:space:]]* && "$T" != *[[:space:]]* ]] || die 'Use a temporary and toolchain path without spaces.'
mkdir "$D/tree"
cd "$S"
for item in goho_core goho_dsp goho_lib goho_modules third_party; do cp -R "$item" "$D/tree/"; done
# For an offline build, provide the pinned original resources.cc file.
waves_url=https://raw.githubusercontent.com/pichenettes/eurorack/f4cfa7697095a28d292bff758beb51deb49b5a86/beads/resources.cc
waves_source=${GOHO_WAVETABLE_SOURCE:-}
if [[ -z "$waves_source" ]]; then
  waves_source="$D/beads-upstream-resources.cc"
  curl --proto '=https' -fsSL --max-time 45 "$waves_url" -o "$waves_source"
fi
[[ -f "$waves_source" ]] || die 'Provide the pinned official resources.cc file.'
waves_source="$(cd "$(dirname "$waves_source")" && pwd -P)/$(basename "$waves_source")"
"${PYTHON3:-python3}" "$S/scripts/unpack-wavetable.py" "$waves_source" "$D/tree/goho_modules/bennu/generated_wavetable.inc"
cd "$D/tree"
case "$mode" in
 baseline) : ;;
 swap) cp "$S/examples/01-wet-stereo-swap/user_dsp.h" goho_modules/bennu/dsp/user_dsp.h
       tag=DSP02 ;;
 lowpass) cp "$S/examples/02-shape-low-pass/user_dsp.h" goho_modules/bennu/dsp/user_dsp.h
          tag=LOWPASS ;;
 custom) tag=${GOHO_DSP_TAG:-USERDSP}
         [[ "$tag" =~ ^[A-Z0-9]{1,12}$ && "$tag" != B06 && "$tag" != DSP02 && "$tag" != LOWPASS ]] || die 'Choose 1–12 uppercase letters/numbers; B06, DSP02 and LOWPASS are reserved.'
         grep -q 'define GOHO_BENNU_CUSTOM_WET_PROCESS' goho_modules/bennu/dsp/user_dsp.h || die 'Define the wet callback in goho_modules/bennu/dsp/user_dsp.h.' ;;
 *) die 'usage: bash scripts/build.sh [baseline|swap|lowpass|custom]' ;;
esac
if [[ "$mode" != baseline ]]; then
  sed "s/-B06/-$tag/g" goho_modules/bennu/makefile > "$D/sdk-example.make"
  cat "$D/sdk-example.make" > goho_modules/bennu/makefile
fi
build="$D/tree/build/goho-bennu-original-cal-init-001/bennu/"
make -j4 -f goho_modules/bennu/makefile GOHO_USB_BACKEND=tinyusb GOHO_BENNU_ORIGINAL_CAL_INIT_BETA=1 ROOT_DIR="$D/tree" BUILD_DIR="$build" TOOLCHAIN_PATH="$T/" all >"$D/build.log" 2>&1 || { tail -40 "$D/build.log"; die "See $D/build.log"; }
firmware="$build/goho_bennu_0.4.0-${tag:-B06}.bin"
[[ -f "$firmware" ]] || die 'Firmware .bin missing'
digest() { if command -v sha256sum >/dev/null; then sha256sum "$1"; else shasum -a 256 "$1"; fi | awk '{print $1}'; }
printf 'Mode: %s\nFirmware: %s\nSHA-256: %s\nLog: %s\n' "$mode" "$firmware" "$(digest "$firmware")" "$D/build.log"
case "$mode" in
 baseline) [[ "$(digest "$firmware")" == c05943007ccea129f3e778563f2854f7ce2f920906e69b35e9329bc057607588 ]] || die 'B06 parity mismatch';;
 swap) [[ "$(digest "$firmware")" == dc529acbd1da8018e4d4ab791f5669ce306d0884fa75efc3f8339e9ad1c3b4c7 ]] || die 'DSP02 parity mismatch';;
 lowpass) [[ "$(digest "$firmware")" == 8f8ffc71ea36baa762f01be068a2256466f09360733cd3a01a0c5baac5e74539 ]] || die 'LOWPASS parity mismatch';;
esac
