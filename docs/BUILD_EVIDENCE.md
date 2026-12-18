# Build evidence / 构建记录

This source SDK preserves the tested B06 application. Directly verified on
macOS M5 using GNU Arm Embedded GCC 10.3.1, with two desktop tests passing and
three independently built ARM images:

| Command | Firmware | SHA-256 |
| --- | --- | --- |
| `bash scripts/build.sh baseline` | B06 | `c05943007ccea129f3e778563f2854f7ce2f920906e69b35e9329bc057607588` |
| `bash scripts/build.sh swap` | DSP02 | `dc529acbd1da8018e4d4ab791f5669ce306d0884fa75efc3f8339e9ad1c3b4c7` |
| `bash scripts/build.sh lowpass` | LOWPASS | `8f8ffc71ea36baa762f01be068a2256466f09360733cd3a01a0c5baac5e74539` |

B06 and DSP02 match the previously tested BINs, including their exact routed
wet/dry behavior. This release run did not operate hardware. The low-pass
behavior was exercised on the host but is not independently tested on a physical
board. Windows and Linux remain unverified for this repository.

Bennu baseline source identity: `b4f81243ca8d0b49c5a0759b904794d94bdaf425`;
TinyUSB pin: `a93ffac9a407e9a1438bc4532b97e74dc5d09430`.
