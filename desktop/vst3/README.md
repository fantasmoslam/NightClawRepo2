# VST3 for the Lead's plugin slots

- `vst3_c_api.h`: Steinberg's generated C API of the VST3 SDK, as it is in github.com/steinbergmedia/vst3_c_api at
  93a116f (11 August 2026), with that repository's `LICENSE` beside it as `LICENSE-vst3_c_api.txt`. The host
  (`../vst_host.c`) is written against it alone; nothing else of the SDK is used.
- `test_synth.c`: a small VST3 instrument of our own, for the tests: eight sine voices, a Level, pitch bend and mod
  wheel parameters, a separate processor and controller that message each other, and probes (`ts_probe`) that report
  what reached it. `desktop/test_plugins.c` (Linux, CI) and `NightClaw.exe --self-test` (Windows, from `qa\` beside
  the exe; `build-engine.sh` builds it) load it through the host.
