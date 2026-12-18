# GOHO SDK

[简体中文](README.zh-CN.md) · [Copy a prompt for your AI](START-HERE.md) ·
[Hardware and DSP bindings](docs/INTERFACES.md) · [Port performance controls](docs/PORT-PERFORMANCE.md)

Use GOHO SDK to build custom firmware for your GOHO module. Describe the sound and controls you want; your AI can implement and build it using this repository.

1. **Prepare the board.** On a new board, connect the core board's USB 1, enter STM32 DFU, and flash the [Combo BIN](https://github.com/chenhaoyt2025/GOHO-SDK/releases/download/v0.1.0-beta.1/GOHO-BENNU-v0.4.0-B06-BL1.1.0-RAM768-DFU-COMBO-TEST.bin) at `0x08000000`. See the [first-install guide](docs/FIRST-INSTALL.md#english). Skip this step if a compatible GOHO Bootloader is already installed.
2. **Create your firmware.** [Copy the starter prompt](START-HERE.md), describe what you want, and ask your AI to read this repository and build your custom application BIN.
3. **Try it.** Use the [control-board USB 2 update procedure](docs/FIRST-INSTALL.md#english) for the custom application BIN, not the Combo.

## First build

Clone this repository or download the full source for **v0.1.0-beta.1**,
then open its root in Bash. Use Git, GNU Make, a host C++ compiler, Python 3,
curl, and **GNU Arm Embedded 10.3-2021.10 (GCC 10.3.1)**. The ARM toolchain
directory must contain `bin/`; point `GOHO_TOOLCHAIN_PATH` to that directory
without `bin/` in the value. Use the setup notes below, then run:

```sh
bash scripts/test.sh
bash scripts/build.sh baseline
bash scripts/build.sh swap
bash scripts/build.sh lowpass
```

The first firmware build downloads only a pinned official Beads source file
to extract the exact wavetable; its SHA-256 is checked. For offline builds,
set `GOHO_WAVETABLE_SOURCE` to that downloaded file. Each build prints the
path, SHA-256 and log. It never connects to or flashes hardware.

| Target | What it does | Evidence |
| --- | --- | --- |
| baseline | Unmodified B06 behavior | macOS M5: byte-identical reference BIN |
| swap | Switch left/right wet channels | macOS M5: Host and reference BIN; prior matching image board-tested |
| lowpass | SHAPE knob sets stereo wet low-pass cutoff | macOS M5: Host and H743 build; not board-tested |

For your own DSP, edit just `goho_modules/bennu/dsp/user_dsp.h`, then run
`GOHO_DSP_TAG=MYDSP bash scripts/build.sh custom`. Read the binding guide first.

## Host setup status

- **macOS:** M5 with the exact toolchain passed. Use Xcode Command Line Tools
  for the host compiler and [Daisy's macOS setup](https://docs.daisy.audio/tutorials/toolchain-mac/)
  for the pinned compiler. With the verified Daisy installation, the default
  arm directory is `/Library/DaisyToolchain/0.2.0/arm`. A new, blank Mac tool
  installation was not separately exercised.
- **Windows 11:** proposed, not verified on Windows. Use
  [MSYS2 UCRT64](https://www.msys2.org/) with Bash, GNU Make, C++ compiler,
  Python 3 and curl available on PATH. Install the official 10.3-2021.10
  Windows ARM compiler separately and use an MSYS-style directory such as
  `/c/arm/gcc-10.3` without spaces. Confirm both compilers and Python work
  before running the same Bash commands.
- **Linux:** not yet validated for this standalone SDK.

Version or download help: [Arm older toolchain releases](https://support.arm.com/documentation/ka005611/1-0).
[License and notices](LICENSE) · [Report an issue](https://github.com/chenhaoyt2025/GOHO-SDK/issues).
