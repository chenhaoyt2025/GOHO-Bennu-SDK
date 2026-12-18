# Port performance / 移植演奏接口

These are optional new port facilities; a legacy product that opts into none
retains its installed audio calibration, USB, and bare diagnostic behavior.
No project should activate a new control merely because the facility exists.

- Build with GOHO_SDK_ENGINE_CONTROL=1 and bind one EngineSelection instance
  to HardwareEventMonitor::SetEngineSelection before USB/audio start.
  The engine names live for the life of the firmware. Both the panel and CDC
  write this selection; DSP and the board-RGB renderer read it. No provider
  means group 9 and +/- stay as in the stock diagnostic firmware.
  EngineIndicator is an allocation-free RGB pattern renderer. Drive the
  actual onboard RGB through the existing UI/dedicated port hook; this helper
  does not touch GPIO, factory/boot indications, or an external strip.
- GOHO_SDK_ABSOLUTE_MIDI=1 binds note pitch and Gate/Trigger to the standard
  synth path. A new Note On sets the exact MIDI note plus its explicit MIDI
  Pitch Bend, without adding panel pitch or calibrated CV. Keep the last note
  as the pitch while MIDI owns it, even when released. Gate remains high while
  other keys are held. Note Off does not retune or cut tails. Significant
  knob or patched-CV movement restores physical pitch. Ignore unpatched CV
  noise. Defaults are 0.5% knob travel and 0.2 semitones of calibrated CV.
  Compile-time GOHO_SDK_MIDI_CHANNEL defaults to 1 (range 1–16).
  Ports replacing the synth can use MidiNoteControl directly. Use its
  separate gate/trigger flags; velocity is available but is not mapped to
  volume by the SDK. The existing USB MIDI send/receive and update commands
  remain unchanged.
- Set GOHO_SDK_DJ_FILTER_POT to the port's available PotsAdcChannel (not
  hard-coded to any particular panel control). Omit it for an unbound/bypassed
  filter. The path is mixed engine output → stereo DJ filter → pre-reverb
  limiter → board reverb → final safety limiter. Left is low-pass, middle
  bypass, right high-pass. A port with its own render chain can reuse DjFilter
  directly. Do not steal an original mapped control to enable this option.
- Deliver a diagram and control list using numbered GOHO controls on the GOHO
  side, original control names only on the original side, with real panel
  positions and any unavoidable departures documented. Do not use an
  external WS2812B strip as the sole engine indicator.

- 多引擎用一个 EngineSelection，面板与 CDC 共用，DSP 与板载 RGB 读同一档；
  板载 RGB 颜色和闪法按原版，灯条可选。未绑定引擎就不虚报档位。
- MIDI 音高默认按绝对值接管（启用的移植），只叠加 MIDI Pitch Bend。
  新 Note On 触发，Note Off 不改音高、不截尾；实体音高旋钮或已插的 CV
  有明确动作时夺回。默认旋钮门槛全程 0.5%，校准 CV 门槛 0.2 半音。
- DJ Filter 可绑定任何空闲旋钮；不绑定就旁路，原版占满就不抢。
  合并后的声音先过 DJ Filter，再进板载混响。左低通，中间直通，右高通。
- 每个移植交付编号面板对应图和功能表；原版名字只放图的原版一侧。

### Required Bennu onboard reverb / 必须保留的 Bennu 板载混响

Every audio DSP port retains the Bennu board reverb by default. A port's
native reverb is not a replacement. Only an explicit user request can omit
the board effect; record that exception in the port's control list. Reverb
amount zero is the normal control position, not a build-level opt-out.
At zero the stock Bennu stops sending new input to the reverb. Its existing
return decays naturally and the block's dry gain still interpolates. Zero is
not an instant hard bypass or a promise of bit-identical output after a
live tail. A separately authorized hard-bypass policy for a custom port
must be described and tested separately; do not put it in the stock helper.

- A wet-only SDK callback returns its wet block to the existing Processor.
  It already gets the original board post-mix reverb; do not add a second
  board pass or change its gain, media profile, or limiting path.
- A port replacing the full DSP callback calls `ProcessBennuBoardReverb` (the
  shared Bennu digital post-reverb helper), or the equivalent existing stock
  post stage, exactly once on each valid stereo block. Initialize its
  32768-sample state at the callback sample rate; never alias native reverb
  memory. Pass the existing board amount (the stock reverb control and
  assigned CV, overridden by CDC REV 0–100; OFF restores normal control).
  Give native effect parameters their own bindings; do not silently use the
  board reverb control to change both effects.
- Complete native DSP, native effect, mix and any pre-reverb DJ filter first.
  The board reverb must be on the shared output before final limiting and
  before the block splits to analog DAC and USB capture. Do not put it in
  the native feedback loop, on only one source, or after a gate replaces
  an audio channel. Check a valid LINE/USB or SYNTH block as applicable.

所有音频移植都默认保留 Bennu 板载混响，原生混响不能替代；只有用户明确要求才可去掉。
只换湿声 DSP 时，沿用现有 Processor 的后级混响，不重复处理。替换整条 DSP 时，
在原生效果、干湿合成和 DJ Filter 之后、最终限幅及实体／USB 输出前跑一次，
保留板载旋钮、原有 CV 分配及 CDC REV 优先级。原生混响必须有独立绑定和独立状态内存。
将混响调到 0 不送入新信号，但不会立即截掉已经存在的尾音，干声增益仍按块平滑。
如有明确要求让某个固件在 0 时硬旁路，单独说明并验证，不改 Bennu 的默认规则。
