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
