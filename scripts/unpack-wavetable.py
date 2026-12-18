#!/usr/bin/env python3
"""Extract the exact upstream Beads table; never executes the downloaded source."""
import hashlib
from pathlib import Path
import re
import sys

if len(sys.argv) != 3:
    raise SystemExit("usage: unpack-wavetable.py <official resources.cc> <output.inc>")
source = Path(sys.argv[1]).read_bytes()
EXPECTED_SOURCE = "65bd67ca50cbed0b45939d0f02b4932964d211abc4723e58544676b9315618d7"
if hashlib.sha256(source).hexdigest() != EXPECTED_SOURCE:
    raise SystemExit("Unexpected upstream SHA-256; stopped without writing.")
match = re.search(rb"const int16_t wav_integrated_waves\[\] = \{(.*?)\n\};", source, re.S)
if not match:
    raise SystemExit("Expected table not present.")
values = [int(token) for token in re.findall(rb"-?\d+", match.group(1))]
if len(values) != 49920 or hashlib.sha256(",".join(map(str, values)).encode("ascii")).hexdigest() != "96e5d43985dd307fb0fd58c9e84a1baf85577af6692e9aad3f3e48dd3448c22e":
    raise SystemExit("Unexpected waveform table.")
Path(sys.argv[2]).write_bytes(match.group(1) + b"\n")
