# NightClaw offline patch library

232 original factory patch definitions toward the 384 target: foundation 28, basses 48, leads 48, pads 60, keys/bells/plucks 48. These are candidate settings and audition DSP, not patches integrated into the native application. Patches are deliberate variants within shared architectures; engine and articulation counts are separate.

The four original acoustic auditions remain the accepted quality benchmark. Preserve the existing composer and signature Theremin behavior. SAURUS Classic and historical Layered SAURUS 2 retain separate identities; this folder does not replace their source. MIDI stays after PC musical expansion.

`batches/` preserves the five banks and their DSP revisions. `audition/` contains original MIT renderer/DSP sources. New procedural patch data and generated sound previews are CC0. The existing application source retains its GPL license.

For the Batch 5 audio preview, run `npm install --ignore-scripts` followed by `npm run preview:05`. The optional `NIGHTCLAW_LAMEJS` environment variable can point at a pinned encoder bundle instead. lamejs 1.2.1 is a separate LGPL-3.0 dependency; no encoder code or musical samples are vendored here.

Batch 5 has 48 settings, full-rate source renders, a 48 kHz stereo 192 kbps MP3 reel, embedded chapter names, and 96 real register-edge renders. Encoded audio was independently decoded with minimp3. Automated checks establish technical renderability, not listening approval or native-app CPU performance.

Remaining batches: sequences/pulses 40; percussion/impacts 48; drones/textures 64. Application integration, project persistence and instrument-aware composer profiles remain separate work.
