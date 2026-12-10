# NightClaw PC 0.5.0 testing milestone

Full roadmap (done, in progress, left): [ROADMAP.md](ROADMAP.md).

Adds generic Windows MIDI input above the approved 0.4 musical engine. The engine DLL is byte-identical to 0.4; source audio/DSP, factory scenes, conductor and project format remain unchanged.

One selectable MIDI input; last-held-note priority with return to previous keys; channel filter; per-channel sustain; note-on-zero and panic/reset handling; optional channel-10 creature pads for notes 48-55. MIDI Learn maps absolute 7-bit CCs to four macros, seven track levels, master level, three conductor controls and tempo. Assignments save/load separately with validated XML. Live controls reflect mapped levels and macros. Input is cleared on disconnect/device change, overflow, project/scene change, stop/panic and focus loss unless background playing is enabled.

Driver callback only queues short packets. UI dispatch is bounded; no WinMM stop/reset/close or synthesis occurs in the callback. Actual MIDI device opening is explicit. No controller-specific development was done.

Checks: synthetic MIDI routing, sustain, channel isolation, same-pitch ownership, key fallback, retransmitted notes, reserved CCs, creature pads, maps and invalid XML, callback batching/overflow/stale events, native held-note rendering; live UI mapping, project dirty-state semantics, background hold and focus/device-change release; existing 141-control and bounded-redraw UI checks; native twenty-scene/project/WASAPI regression suite. DLL hash matches 0.4 exactly.

Follow-up fixes after 0.5.0 (CI-tested, not yet in a delivered package): version-2 projects must have the exact version-2 size; MIDI close failures are reported and the stuck input is kept alive for late driver callbacks; ports are reselected by name, maker/product id and position among identical devices rather than WinMM index; the legacy Lead planner now waits for the next bar line (en_bars counts sixteenths). These touch desktop/pc_engine.c, so the engine DLL is no longer byte-identical to 0.4. firmware/src/dsp/amb.c is unchanged, and Conductor/original-composer audio paths are untouched; only the legacy planner's mid-playback entry timing differs.

Physical validation (14 November 2026, user test on an Akai MPK Mini Plus with the CI build at a652ba6): connect, playing with last-note priority and fallback, sustain, channel filter, MIDI Learn across all of the controller's knobs, map save/restart/load, panic/stop, and cable unplug/replug with reselection all passed. The first attempt found that Learn took the first controller message after arming, so every knob learned the same CC; Learn now waits for a turn of at least 12 steps (fixed in a652ba6). Listening approval of 0.5 is still pending.

MIDI expression and actions (after the MPK test, CI-tested, not yet heard by the user): key velocity scales the Lead's level (toggle on the MIDI page; full velocity is exactly the old level); pitch bend moves the synth and Paleotone Lead voices with a selectable range of off, 2, 5, 7 or 12 semitones (Piano is not bent); MIDI Learn adds play/stop, silence, next/previous scene and conductor on/off as targets 16-20, learnable from a pad, key or CC button. At rest the engine renders exactly as before: firmware and desktop golden renders and pad-note renders match the pre-change build (desktop/test_expression.c, run in CI).

Listening approval of the expression build: given by Dylan, 15 November 2026.

Long-session checks (15 November 2026): engine soak with desktop/test_soak.c, four hours of audio for each of the twenty scenes with the Conductor off and again on (160 hours): no non-finite or out-of-range samples, no silent 10-minute window, RMS steady within each scene, peak memory unchanged, slowest window 84x real time on one core. Windows CI also renders two hours through the app (NightClaw.exe --soak): every scene audible, private memory about 16 MB and 173 handles throughout, slowest minute 79x real time. Not yet covered: a live-audio session with WASAPI and the MPK attached on Dylan's PC.

Remaining: a live-audio long session on Dylan's PC, aftertouch, simultaneous MIDI inputs for a keyboard plus control surface, full action/pad mappings and MIDI output feedback. Tablet remote and expanded offline soundbank integration remain pending. Controller purchases and device-specific integration are deferred; see BACKLOG.md.
