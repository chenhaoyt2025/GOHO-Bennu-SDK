# GOHO SDK interface / GOHO SDK 接口（Bennu B06 基线）

The application runs under an existing compatible GOHO Bootloader; the SDK
does not install or replace that bootloader. The H743 app starts at
`0x08020000`. Use a firmware BIN only with the matching board and update
method described by its bootloader. Do not change flash layout or calibration.

- U1 (application running): request the GOHO virtual update disk. U2: request
  STM32 system DFU. Read the board labels; do not confuse either with NRST.
- CDC: `help`, `status`, `boot info` are read-only; `XXX` switches to the
  virtual update disk by rebooting. Do not send it while monitoring or recording
  unless a user asked to enter update mode.
- CDC monitor digits `1`–`9` select the existing groups; `0` selects the
  source status group. Explicit `USB`, `LINE`, and `SYNTH` select sources; `OFF` restores AUTO
  and clears the serial reverb override; monitor `+`/`-` advance/retreat groups in this baseline.
  Custom DSP does not claim it has implemented a separate global engine
  selector. Type `help` for the command list.
- Native USB Audio, MIDI, and CDC remain part of the application. VBUS, codec,
  and board wiring are not responsibilities of the DSP callback.

## DSP-only entry / 只换 DSP 的入口

Edit `goho_modules/bennu/dsp/user_dsp.h` only for a basic wet DSP. The
macro `GOHO_BENNU_CUSTOM_WET_PROCESS` receives read-only interleaved stereo
FloatFrame input, a separate output, sample count and rate, media, seed/trigger,
freeze, density, converted knob/CV parameters, feedback, and mono state (see the
two examples); it returns true if it supplied all wet frames. Returning false
keeps original processing. Do not mutate input or dynamically allocate in the
audio callback. Keep output finite and in the normal audio range; this callback
does not promise the raw normalized CV voltage range. The synthesizer's separate
rendering mode does not run through this wet callback.

| Interface | SDK argument | Meaning |
| --- | --- | --- |
| TIME, SIZE, SHAPE | `parameters.time/size/shape.base` | Existing normalized knobs, nominal 0–1 |
| TIME, SIZE, SHAPE CV and attenuverters | `.cv`, `.attenuverter`, `.has_cv` | Converted values and patch state after the existing ADC/normalization handling; not raw volts |
| PITCH | `parameters.pitch` | Existing pitch settings, with the original MIDI override applied to the base |
| DENSITY | `density` | Existing knob and scaled CV; unpatched CV is forced to zero |
| Seed, Freeze, media | Callback arguments | Keep existing event and light handling; consume the state in DSP where needed |
| Feedback | `feedback` | Existing control at the wet processing boundary |
| Mix and Reverb | Outside user DSP | Keep separate knobs and native behavior; fixed board reverb is applied after the dry/wet merge |

运行时 U1 进 GOHO 更新盘，U2 进系统 DFU；CDC 的 `XXX` 会重启进入更新盘。
`0` 显示当前音源组，切换音源用 `USB` / `LINE` / `SYNTH`；`OFF` 恢复 AUTO 和旋钮混响。
新算法只处理湿声，不控制固定混响或干湿比，也不重写 USB、校准或按键灯。
若要接额外硬件，先核自己的板型和可用引脚，不把所有 MCU 未占用位假定为已引出。
