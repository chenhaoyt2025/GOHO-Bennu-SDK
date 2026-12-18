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

## Engine/mode controls for ports / 移植时的引擎与模式控制

[SDK integration notes / 编译与绑定说明](PORT-PERFORMANCE.md)

**Preserve how the original is played.** Map the original controls by function
and gesture, not by whatever the template happens to do. If the original uses
buttons to select engines or banks, use the available GOHO buttons for that
job. Preserve bank order, short/long press behavior, and visible model feedback
where the available controls allow it. Don't use Feedback as a model selector
just because a template does; retain the original role of knobs. If the
hardware cannot match an original gesture, document that specific exception
and the substitute. Keep existing platform diagnostics and audio-source
controls intact.

**CDC contract for multi-engine firmware:** `9` opens the engine/mode group and
reports the current index, total count and name (where defined). While group 9
is open, bare `+` and `-` select the next and previous engine/mode. Elsewhere
they retain the existing monitor navigation. `E<number>` and `M<number>` are
aliases for direct selection of the same zero-based list, e.g. `E0` or `M0`.
Do not use `+1`, `-1`, `E+` or `M-` for stepping. Panel and CDC controls must
agree on the current selection. `0` remains the audio-source group. Firmware
without selectable engines/modes must not invent a list. This is a porting
requirement, not a claim that the stock baseline implements engine switching.

**移植优先保留原机的操作习惯。** 原版用按键选引擎或分组，就优先用 GOHO 的可用按键；
尽量保留分组顺序、短按／长按和灯光提示。不要照搬范本，把 Feedback 旋钮拿来选引擎。
只有控件确实不够才调整，并说明哪里不一样、改用什么操作。

**多引擎固件的 CDC 约定：** `9` 显示当前序号、总数和名称（如有）；在第 9 组内，
只输一个 `+` 或 `-` 就切到下一档或上一档；在其他组仍用于诊断组导航。
`E数字` 和 `M数字` 是同一功能，直接跳到该档，从 0 开始。面板切换和 CDC 显示
必须一致。`0` 仍是音源组。没有可切换引擎的固件不虚报档位。这是移植规范，
不代表当前发布的基线固件已经有引擎切换功能。

### Engine indicator / 引擎灯

Use the board's built-in RGB as the primary engine indicator. Match original
colors and patterns where practical. The optional eight WS2812B LEDs may
mirror or enhance the indication, but must not be required. For larger lists
use distinct colors combined with steady, slow blink or fast blink. Three
colors across three patterns plus fully off support ten distinct states.
If off represents an engine, provide a visible acknowledgment on selection
and keep its identity readable via CDC `9`. Document the mapping per port.

板载 RGB 是主引擎指示，尽量还原原版颜色和闪法；额外 8 颗 WS2812B 只能做增强，
没有灯条也要能辨认档位。多引擎可用颜色配合常亮、慢闪、快闪。3 色 × 3 种状态加全灭
共 10 档；全灭如果用于某档，切入时给一个可见确认，且 CDC `9` 仍要能查到该档。
每个移植项目记录自己的对应表。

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

See the [required Bennu board-reverb contract](PORT-PERFORMANCE.md#required-bennu-onboard-reverb--必须保留的-bennu-板载混响)
for ports replacing the full DSP path.

运行时 U1 进 GOHO 更新盘，U2 进系统 DFU；CDC 的 `XXX` 会重启进入更新盘。
`0` 显示当前音源组，切换音源用 `USB` / `LINE` / `SYNTH`；`OFF` 恢复 AUTO 和旋钮混响。
新算法只处理湿声，不控制固定混响或干湿比，也不重写 USB、校准或按键灯。
若要接额外硬件，先核自己的板型和可用引脚，不把所有 MCU 未占用位假定为已引出。
