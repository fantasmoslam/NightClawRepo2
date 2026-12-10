# Working on Paleotone / NightClaw

Standing preferences from Dylan, the owner. Follow them in every session.

## First rule (Dylan: "commandment level severity")
- Do it right the first time, in all things. No shortcuts. A shortcut is how Dylan ends up backtracking.
  Before building, list everything the feature must touch to behave like the rest of the app (for a sound:
  every control, effect, envelope, mute, save, MIDI path and test that applies to its neighbours), build all
  of it, test each part, and say plainly what is not covered.

## Ask before building (Dylan, 20 November 2026)
- Never start work from a wish, a question or a choice on a card. First describe in plain words what I would build
  and how it would look and behave for Dylan, then wait for an explicit "go" before changing any file.

## Sound
- Err dark and quiet. Dylan's long-running note: new sounds tend to come out too bright and too loud.
  When choosing a register, tone, filter or level, start lower, darker and quieter than seems right,
  and let Dylan bring it up.
- Leads and recorded instruments usually fit the music an octave lower than first tried.
- Surge XT is NightClaw PC's engine (Dylan, 20 November 2026: "If Surge can replace it, it does. Make it work.").
  Every melodic track (Drone, Sequence, Sequence 2, Lead) plays a Surge copy; Surge's presets, envelopes, filters
  and effects make the sound, and NightClaw's controls move Surge's own. The old voices are removed from the PC (the
  hardware keeps them). The Skins keep their taiko recordings as their only sound: the Surge kits were tried and taken out (Dylan,
  21 November 2026: "completely wrong for the synth"); the Skins grow by more beats for the taiko instead (trip-hop
  and less driving ones welcome). Surge XT ships in
  NightClaw's folder. NightClaw still writes the music (the Conductor, phrases, scenes).
- Don't make or design sounds for Dylan's instruments (tuning a voice, building a new one). Suggesting presets is
  fine (Dylan, 20 November 2026). Writing beats (rhythms) for the Skins is fine; drum sounds are not.
- (Before Surge, superseded for the PC:) Keep the internal synth. 0.4 is no longer a constraint (Dylan, 17 November 2026: "we need to move forward
  without creative constraints"): changes may alter the default sound. `desktop/compare/compare.sh --ref <commit>`
  stays as a tool to see which scenes a change touched, not as a rule that renders must match.
- Don't send test renders to prove a sound change unless Dylan asks; he can hear it from a description.

## Testing and honesty (Dylan, 21 November 2026: "this isn't enterprise software, it's a synth toy")
- Scale testing to the change. Run only the tests and CI jobs a change can affect. Never let slow checks hold up a build
  Dylan can try: the Windows build must not wait on the long sound tests. Make checks report every problem in one pass,
  not one failure per run.
- If a run will take more than about 15 minutes, or has to be repeated, tell Dylan up front why and offer a faster way.
- Never leave out important details. Say plainly what is slow, failing, risky or being retried, and why.
- Speak realistically and grounded about the project (Dylan, 21 November 2026). Be factual, plain and professional:
  just the facts, with big-picture summaries. No enthusiasm or upbeat framing, and no people pleasing; keeping things
  upbeat or leaving things out does not help the project.
- Don't agree to an idea or sound positive about it until it has been researched enough to know it is feasible.
  Don't overpromise: state what is known, what is not, and what could go wrong.

## Working style
- When Dylan describes behaviour that isn't broken, explain it rather than adding features.
- This is a personal project, not a product for sale. The repository is public (Dylan, 10 December 2026), so everything
  committed must be redistributable: check the licence of any sample, recording, impulse response, preset or font
  before adding it, and keep its credit with it (`LICENSING.md`, `desktop/surge/Dylan/CREDITS.md`).
- Keep `desktop/ROADMAP.md` current with every status change.
- Don't merge, deploy or flash unless Dylan asks.

## Dylan's hardware
- MIDI controller: Akai Professional MPK mini Plus (37 keys). Akai's factory program sends knobs K1-K8 as CC 70-77
  on channel 1 (not yet confirmed on Dylan's unit); the joystick streams CC 1. The app's "MPK recommended" map (MidiBindings.MpkRecommended)
  is applied automatically when it connects with an empty map.
- Look up project facts (hardware, past decisions) in `desktop/STATUS.md`, `desktop/BACKLOG.md` and
  `desktop/ROADMAP.md` before asking Dylan.
- Planned control surface: Akai MIDImix (not owned yet). Its recommended map is MidiBindings.MidimixRecommended.
