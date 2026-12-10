# NightClaw desktop control audit - 0.5.0

Compared against firmware/src/app/ui.c (VIEW_NAME / VIEW_KNOB) and the existing engine interface, not a future feature wish list.

| Area | Desktop 0.3 | This testing build |
| --- | --- | --- |
| Track mix, voices and envelopes | Basic controls | Retained |
| Sequence density, lengths, grid and octaves | Mostly absent | Original parameters exposed |
| Lead phrases, glide, vibrato, octave | Partial | Original parameters exposed |
| Repeats and timing | Absent | Repeats tool group |
| Per-layer filter motion, rate, time and intro | Width only | All five Move groups |
| Echo blur, tone, width and full sends | Partial | Echo, Space and Sound groups |
| Atmosphere grain, width, drift, room, tune and sends | Partial | Atmosphere and sound groups |
| Chord walk/loop and eight written chord slots | Absent | Chord progression and eight slot groups |
| Custom note pool | Named modes only | Custom scale editor |
| Manual pattern gates, octaves, accents and skips | Absent | Sixteen-switch lane editor |
| Four performance macros | Absent | Perform sliders with heard values |
| Sixteen held effects | Absent | Perform effect grid |
| Hold, Lock, mutes and solos | Absent | Perform controls |
| Rise, Close, Transpose and other moves | Absent | Held move buttons |
| Next chord, Regrow, Forget, Rewalk, factory reset | Absent | Original engine actions |
| Automatic creature calls | No control | Explicit toggle, default off |
| Engine parameter coverage | Small subset | All 141 reachable; MIDI routing control disabled |
| FM-1 hardware LEDs, display and button gestures | Not represented | Hardware-specific; no direct PC equivalent |
| MIDI keyboard/controller input | Unimplemented | One input, sustain, channel filter, knob learning and optional creature pads |
| Multi-device MIDI, general button mapping, MIDI output and tablet remote | Unimplemented | Still unimplemented |
| Offline expanded sound collection | Unintegrated | Still unintegrated; sound expansion paused |
| Positive conductor development | Unimplemented | Staged activity, pattern development and returns, testing feature |

The original generators remain, with an optional development layer. The conductor revision addresses the purely subtractive behavior, but the musical outcome still needs listening assessment. Tool groups retain original engine parameter names and formatting. Large groups and the performance action area scroll on smaller windows.
