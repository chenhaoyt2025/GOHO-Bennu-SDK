# Source provenance and third-party notices

This SDK is based on the tested GOHO Bennu B06 application, not the legacy
standalone GOHO SDK. GOHO's own added examples, scripts and onboarding material
use MIT; existing source preserves its original grants. The code shipped here
is the application and its compile dependencies, not board manufacturing
files, device calibration records or the bootloader firmware.

- **Mutable Instruments Beads**: © Émilie Gillet, with Fred's Lab and other
  credits as marked in the files. Original MIT notices remain intact. See
  [published Beads source](https://github.com/pichenettes/eurorack/tree/f4cfa7697095a28d292bff758beb51deb49b5a86/beads).
  To keep original waveform assets out of this repository, the build downloads
  the [pinned official resources source](https://raw.githubusercontent.com/pichenettes/eurorack/f4cfa7697095a28d292bff758beb51deb49b5a86/beads/resources.cc),
  verifies both its SHA-256 and the table SHA-256, and extracts the table
  locally in a temporary directory. It does not execute the downloaded file.
- **stmlib**: preserve the per-file MIT notices and
  [stmlib license](third_party/mutable_instruments/stmlib/LICENSE).
  The included [UI event queue](third_party/mutable_instruments/stmlib/ui/event_queue.h)
  declares GPL-3.0-or-later and is compiled into Bennu, not an optional runtime
  dependency. See [GPL-3.0](LICENSES/GPL-3.0.txt); a distributed build of the
  combined application must meet the GPL conditions, including corresponding
  source. This doesn't convert every file's independent license to GPL.
- **STMicroelectronics STM32H7 HAL and device/startup code**: original
  copyright and [BSD 3-Clause](LICENSES/BSD-3-Clause.txt) notices in the vendored files apply. **Arm CMSIS
  core** headers keep their original Apache-2.0 notices; see
  [Apache-2.0](LICENSES/Apache-2.0.txt).
- **TinyUSB**: the pinned [a7v7 fork](https://github.com/a7v7/tinyusb/tree/a93ffac9a407e9a1438bc4532b97e74dc5d09430)
  retains its [MIT license](third_party/tinyusb/LICENSE) and per-file notices.
- **libDaisy**: the GOHO audio adapter retains the upstream
  [libDaisy MIT notice](goho_core/usb/tinyusb/LICENSE-libDaisy).
