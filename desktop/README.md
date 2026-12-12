# NightClaw PC 0.5.0 - MIDI input testing build

Requires Windows x64 and .NET Framework 4.8 (part of Windows 10 since May 2019 and of Windows 11); no browser or music hardware is needed. Choose a scene and press Play. The app starts stopped.

**Installer:** run **NightClaw-Setup** (the build's `NightClaw-PC-Windows-x64-Setup` artifact). It installs for your Windows user only, in `AppData\Local\Programs\NightClaw`, with no admin prompt, and adds NightClaw to the Start menu (a desktop shortcut if you tick it) and to Windows' installed apps, where it can be uninstalled. It is not code-signed, so Windows SmartScreen may say "Windows protected your PC": choose **More info**, then **Run anyway**. A newer installer updates NightClaw in place. Your settings and SAURUS designs are kept outside the app's folder and are never touched; your own Surge patches and Surge's settings (in `Surge\SurgeXTUserData`) are kept by updates and by uninstalling. The shipped presets and Surge's factory data are replaced by each update and removed by uninstalling. A folder you extracted from a ZIP before is separate: copy any Surge patches of your own from its `Surge\SurgeXTUserData\Patches` into the installed one.

**ZIP:** extract it and open **NightClaw.exe**. Keep its DLL and configuration beside it.

## MIDI keyboard and knob input

Open **Audio & MIDI**, select your keyboard input and click **Connect**. Inputs are opened only when you connect. MIDI notes play the existing monophonic Lead, follow the selected scale and the engine's pitch range, and have last-note priority: release the newest key to return to an older held key. Note-on with zero velocity is treated as note-off. Sustain CC64 is tracked per MIDI channel. Keyboard playing starts the audio output without starting generative transport; Play starts the composition as before.

Select All channels or one Lead channel. **Play MIDI in the background** allows keyboard and learned knobs to keep working while you use another app. With it off, leaving the app releases MIDI-held notes and ignores background input. Mouse pads and MIDI take Lead ownership from each other; re-articulate a key after playing a mouse pad. Release keyboard clears incoming held notes and sustain without stopping the composition.

**Creature pads** optionally routes MIDI channel 10 notes 48-55 to the existing eight calls. It is off by default. Program your controller's pad notes if its current preset uses other numbers. Other channel-10 notes are ignored while this option is enabled. This option is generic and does not depend on a controller brand.

To map a knob or fader, choose one of four macros, seven track levels, master level, three conductor controls, tempo, a track's tone, movement or reverb, or a phrase bank (the Lead's, the Sequence's, Sequence 2's or the Skin drums'), press Learn next knob, then move the control. Pedal and panic CCs are reserved. Each target has one mapping, and each channel/CC pair controls one target. Macros are bipolar (-50 to +50, centred near CC64); track levels use 0-100. Save map and Load map transfer assignments in a separate XML file. Controller maps are not embedded in project files. Learned level changes are saved as scene edits, while macro moves remain temporary.

**MPK mini Plus (37 keys):** connecting it with an empty map applies the recommended map, and the Audio & MIDI page's *MPK recommended* button applies it at any time: K1 Filter, K2 Energy, K3 Space, K4 Dub, K5 Lead level, K6 Drone level, K7 Sequence level, K8 Master, from the factory program's CC 70-77 on channel 1. Keys play the Lead, pads stay creature calls, and Learn changes any knob. Neither recommended map has a free knob for the phrase banks; learn them onto any spare control.

**Akai MIDImix:** connecting it with an empty map, or the *MIDImix recommended* button, applies its map (factory preset, channel 1). Strips 1-7 are Drone, Sequence, Lead, Sequence 2, Atmosphere, Skin drums and Creature calls: top knob tone, middle knob movement (Ghosts for the drums, Auto chance for the calls), bottom knob reverb, fader level. Strip 8: knobs Focus, Closing space and Development, fader Energy. Master fader: Master. Bank Left/Right: previous/next scene; Solo: Conductor on/off; strip 8 Rec Arm: play/stop; strip 8 Mute: silence. Its other buttons do nothing (they never play the Lead). Only one MIDI input is open at a time, so the MPK and the MIDImix can't be used together yet.

Use normal absolute 7-bit CC messages. Relative encoders, velocity response, pitch bend, aftertouch/MPE, clock/transport input, generic effect-button learning, MIDI output/LED feedback and simultaneous input from multiple devices are not implemented in this first MIDI pass. The MPK can currently be used as the selected input; a future second control surface will require multi-device input and additional mappings.

Device list changes release keyboard notes; when the MIDI input list changes, select an input and reconnect. Refresh inputs closes the current connection safely. Hardware drivers and the application must still be checked with the user's physical controller: automated checks inject messages and simulate focus/device-change handling, not a real cable-unplug test.

The audio-engine DLL is byte-identical to the approved 0.4 build. MIDI changes sound only through the notes and controls you explicitly send.

## Restored NightClaw controls

**Engine** exposes the existing engine controls through the original page groups: sequence density/length/octave/grid, Lead phrases/glide/vibrato, repeats, echo and space, five filter-motion pages, atmosphere sound, arc, Skin drums and creature controls. Additional engine parameters appear under Other engine controls. All 141 parameter entries are reachable; MIDI output is labelled Pending and cannot be edited; input is configured separately on the MIDI page.

**Pattern lanes** provides 16 numbered switches for both gate, octave and accent lanes plus skips. Set Pattern mode as in the original instrument to hear manual lanes. All sixteen bits, including bit 16, save correctly. Each **Chord slot** exposes its root, kind and voicing; Chord progression includes the existing walk/loop setting and Drift. **Custom scale** lets you select allowed notes while keeping the root and at least two others.

**Perform** restores Filter, Dub, Energy and Space macros; the sixteen press-and-hold effects; Rise, Close, Transpose and the existing performance moves; Hold/Freeze, Lock, mutes and held solos. Next chord, Grow new patterns, Forget Lead theme, Rewalk chords and scene factory reset use the original engine actions. Automatic calls are off at startup as before; enable them explicitly here. Macros, mutes, holds and effects are temporary performance state, not saved scene settings. Held effects release on mouse capture loss or when leaving the application.

This is a control-restoration pass, not a claim of complete desktop feature parity. Hardware LED/display options and physical button shortcuts do not map directly to this front end; MIDI output, broader action mappings and remote control remain unimplemented. The expanded offline sound collection remains unintegrated.

## Conductor development

Enable the Conductor on the Conductor page to hear the piece built in forms of four-bar stages (Statement, Build, Lead, Drive, Contrast, Return, Climax and Release). There are seven forms, 16 to 64 bars: Journey (the eight stages in that order, the only form before 11 December 2026), Brief, Ballad, Long arc, Two peaks, Slow build and Engine. Every 64 bars is filled by one or more of them, the order chosen by the seed (the same seed, the same order). The plan strip shows the form playing, eight stages at a time; the status line names it. The original motif and sequence generators still write the notes. This revision adds positive activity and development instead of mostly removing entries.

- **Development** controls staged lifts to sequence density, Lead phrase opportunities and existing drum ghost-note density. It also asks the existing sequence developer for changes at section boundaries, restores the opening sequences at Return, and can vary an automatic Lead motif at new-pair boundaries during Drive and Climax. Additional Lead variation keeps its note durations; player-captured themes are excluded from this additional mutation. At zero, these new lifts and development actions are disabled.
- **Focus** reduces supporting entries by up to 35%, rather than silencing them at maximum. Resting or muted foreground parts still yield to the ensemble; a manually held Lead takes the foreground outside Release.
- **Closing space** reduces new entries by up to 45% in Release. Existing notes and complete Lead continuations can ring through.
- **Seed** controls foreground exchanges and the new sequence-development choices. It does not reseed the entire original generator.

Saved mix levels, envelopes and the core drum pattern are not changed. Manual Pattern mode, written sequences and Lock prevent the additional automatic sequence edits. Existing Lead In and filter intros still apply; voices or density controls set to zero are not automatically switched on. Section labels describe direction, not a guaranteed note score. Return to classic (formerly Original generator) disables the conductor and turns every phrase bank off.

The new director remains a testing feature. Three 96-second scene comparisons produced more musical entries than 0.3 and 21-23 pattern/motif changes each; automated counts do not establish musical quality. The restored toolset can also be used with the original generator.

## Instrument and scene controls

Select a track on the left, choose its instrument or beat, and edit the large sliders. ADSR set to **Voice** uses the voice's original envelope. Skin drums retain their percussion decay model. Hold the lower numbered pads to play Lead manually; click the creature buttons to trigger calls. Manual Lead retains the original engine's priority and motif capture behavior.

**Creature calls** has a cast for each scene: its **Creatures** row holds its own creature (near), Creature 2 in the middle distance and Creature 3 far off (quieter and wetter, the top of the call cut away while its body stays, as a roar sounds across a valley; Creature 2 halfway; None leaves one out). **Creature answers**, on the Conductor page, sets how often another creature answers a call or the end of a Lead phrase (Off: none). With Automatic calls on they call in the Lead's gaps, never over one another; a pad press is answered too. The list holds 43 creatures: SAURUS's whole Classic set (20), then Layered SAURUS 2's (22, named with a 2: up to three throats a call, layered like a film roar), then **Big Rex**, a T-rex call matched by measurement to one Dylan layered from roars in Dehumanizer (a rough, dark body, a rumble an octave under it and a breathy rasp high up; bright as it opens, darkening into the rumble as it dies). Its call shape is SAURUS 2's **Rex** (Call, on the SAURUS page), so any SAURUS 2 creature can take it; the pads stay the first eight. The cast is saved with each scene, Answers with the project; Reset scene brings back the factory cast and Return to classic clears every cast.

Forty-two scenes, fourteen beats and all existing native voices are available. The first twenty are the factory scenes as they were (the hardware's twenty); the next ten, desktop only, each have a palette of their own: a mode no other scene uses (Lydian, Mixolydian, major pentatonic, Ionian; THUNDER VALLEY Aeolian), the modelled instruments, a beat, and the moods the phrase banks draw from in place of the mode's. They are FIRST LIGHT, OPEN PLAINS, GREAT MIGRATION, THUNDER VALLEY, NEW WORLD, SUMMIT, RIVER CROSSING, STARFALL, HOMEWARD and LONG HORIZON; the four at 116 BPM and up are the fast cinematic ones. The last twelve, desktop only, are western scenes after Dylan's list of spaghetti western scores, built from what those recordings measure (tempo, key and scale, the lead's instrument and register, how each builds): GOLD FEVER, THREE GRAVES, ARENA, WIDOW'S LAND, BLOOD GALLOP, DAY OF WRATH, VENGEANCE ROAD, LAST NOD, POCKET WATCH, LONE GUN, BEGGARS' MARCH and CHEYENNE. Five use the desktop's two added scales, harmonic minor and Phrygian dominant. With the phrase banks on they play western phrase families written for them (fifths and octave calls, the leap that falls back by step, singing sixths, the gallop), the idioms and never the tunes: `desktop/phrases/western/prints.py` checks no family shares a run of seven notes with the recordings' lead lines. The separate expanded sound collection is paused and is **not integrated in this executable**. Scene & space contains tempo, scale, Motion, Lead In, Bridge, Arc, Memory, echo, reverb, cloud and audio output selection; Master is beside Play and the phrase banks are on Conductor.

**Lead bank** (0-100, Off by default) is the share of the Lead's fresh ideas taken from the phrase bank instead of the generator. The bank is two pools: the hand-written families every scene shares (`desktop/phrases/bank`, 303 for the Lead) and the scene's own (`desktop/phrases/gen`, 4,000 Lead families for each scene, written for it from its own share of real music by `desktop/phrases/corpus`). Three draws in four come from the scene's own. At Off the Lead plays exactly as before. A bank idea is chosen for the arc's moment, the tempo, the scale and the mode, and its form (restrained, the idea or intense) by intensity; from there the Lead remembers, varies, answers and brings it back as it does its own ideas. While the Lead's ideas are growing from a theme played on the keys, those come first. A bank idea's answer is its family's written answer, in the same octave. It waits until the Lead has the foreground (two bars at most), and some calls are left unanswered, an arrival or withdrawal more often than a statement, with a silence after at least as long as the call, never twice running; the form grows restrained, then the idea, then intense, one step at a time (desktop/phrases/RULES.md). Its written articulation is played as the voice can sound it: slurred notes glide legato, other notes take their own attack, short notes sound for half their length, accents at full level (other bank notes a little under), scoops rise into the note from two semitones below, a breath leaves a sixteenth's gap, and a blown or bowed model's note ends at that instrument's longest held note. A plucked or struck voice never slurs. It applies to every scene and is saved with the project.

**Sequence bank**, **Sequence 2 bank** and **Skin drums bank** (0-100, Off by default) do the same for the other parts: the Sequence as the accompaniment (40 hand-written families), Sequence 2 as the bass (48) and the Skin drums (40), each with 2,000 of the scene's own as well, drawn three times in four. At Off a part plays exactly as before. Above Off, at the start of a four-bar stretch, the part sometimes plays a written phrase of a bar or two in place of its loop or beat, then its loop comes back where it would have been. With the Conductor on, a Sequence starts a phrase only in its turn in front or when everyone plays, never in the closing space; drum fills come at the end of a four-bar stretch. The phrase follows the chord as the loop does, through the same Transpose setting, and rings by the part's Decay. Parts also answer each other: a Sequence's phrase can be answered a beat later by the Lead, the other Sequence or the drums, and a Lead call that the Lead leaves unanswered is sometimes answered by one of the others. The rules are in desktop/phrases/RULES.md.

**Chord bank** (0-100, Off by default) draws the chords from 88 written progressions (`desktop/phrases/PROGRESSIONS.md`) in place of the walk's single steps: shapes of three to eight chords that land home on a phrase line, some holding a chord or keeping Sequence 2 on the home note under it (a pedal). At each phrase line the share is the chance a progression is drawn; the walk takes the chords between them. They are drawn for the mode, the tempo and the scene's moods; the western scenes mostly draw the western ones. Five-note scales and Loop keep the walk. At Off the chords are exactly as before. Return to classic turns it Off.

Rest stops transport and permits tails; Silence stops notes and effects.

## Modelled instruments

The Drone, Sequence, Lead and Sequence 2 voice lists end with instruments synthesized from recordings: each one
measured from every note and dynamic layer of its recordings (the partials' levels over time, a plucked string's
stiffness, the breath, bow and hammer noise between the partials, vibrato, drift and the instrument's body), and
played back by additive synthesis. No recording ships with the app.

- **Drone (8):** Cellos, Tremolo, SoloCello, Harmonica, Special20, Super 64, Timp Roll, Gong.
- **Sequence and Sequence 2 (18):** Pizz, Spiccato, Cello Stc, Cello Plk, Nylon Gtr, Bass VI, VI Flat, VI Mute,
  VI Finger, Tpt Stac, Timpani, Bass Drum, Frame Drm, Tom, Log Drum, Anvil, Gong, Slapstick.
- **Lead (19, one note at a time, legato):** Trumpet, Tpt Vib, Tpt Mute, Harmon, Tpt Stac, Harmonica, Special20,
  Spec Vib, Super 64, Super Vib, Cellos, Tremolo, SoloCello, Cello Stc, Cello Plk, Nylon Gtr, Bass VI, VI Flat,
  Whistler.

The **Whistler** is a human whistle, built rather than recorded (no free recordings of a whistler exist to measure):
an almost pure tone with breath around it, a slow vibrato that comes in after about half a second, and a breath
every 6 s or so on a long held note. Its notes reach from C4 to C6, lower than most people can whistle, so the Lead
can sit low, and it sits about 3 dB under the other modelled Lead voices.

The five electric guitars that followed the Whistler from 20 November to 10 December 2026 (MetalGtr, Std Gtr, Emily
Gtr, Shiny Gtr and DI Gtr, each through a built-in amp and cabinet) are gone: their recordings and cabinet impulse
responses may not be redistributed. For an electric guitar, use the Lead's Surge (Surge XT's guitar patches, or Lead
Guitar among the User presets). A project saved while they were there (versions 10 to 16) opens with Rex Roar and
the Surge where they were chosen, and a scene that played a guitar plays the Lead's Surge on Lead Guitar; with Surge
not running or the Lead's slot holding another plugin, the Nylon Gtr instead.

After the modelled instruments, the Drone and the Lead each end with a **dinosaur voice**, played from Layered SAURUS 2's
throats held steady enough to play in tune: **Sauropod** on the Drone (a big, slow bellow with a soft growl under it,
playing chords like the other Drone voices) and **Rex Roar** on the Lead (a rougher roar, one note at a time, legato).
Both are dark and quiet to start with, and take the track's controls and effects like their neighbours: Attack and
Release, Tone and Movement, reverb, echo, mute and the meters.

The **SAURUS** page (after MIDI) holds SAURUS's own controls for them and for the creature calls: pick **Drone**,
**Lead** or **Creature calls** at the top (for the calls, then which of the scene's cast: its own creature, Creature 2
or Creature 3, each with its own settings; a pad of a creature in the cast plays that slot's, a creature not in the
cast its own). On
the left is the throat: **Call** (Tuned holds steady and in tune; the others are SAURUS's call shapes, which rise and
fall over each note), **Body size**, **Swoop** and **Call length** (how a call's pitch moves and how long it takes:
nothing on Tuned), **Growl**, **Breath**, **Mouth** and **Wild**. On the right is its motion: an LFO with its **rate**,
**wave**, **sync** to the scene's tempo and **fade in**, sent to the **pitch**, the **mouth** and the **level**, and
the envelope to the mouth. Each starts at the voice's own; a change reaches the notes as they play, is kept with the
scene in the project, and **Voice's own** (or Reset scene) brings the voice's settings back; a creature's take effect
from its next call, and putting another creature in a slot starts it at its own. A Classic creature's Call goes up to
Keys (its kit), a SAURUS 2 creature's up to Tuned. Every control is a MIDI Learn target (Parts → Drone, Lead or
Creature calls → SAURUS), and Open SAURUS is a page target.

The **Creatures** page has two views. **Classic** is the page above (SAURUS's own controls). **Designer** designs your own creatures from
recordings. NightClaw keeps them in **Documents\NightClaw\SAURUS** (made on first run; **Open folder** opens it):
copy recordings (WAV, MP3 or FLAC) into **Library**; mic takes go into **Takes**; each creature is a `.saurus` file in
**Creatures**, shared by every project, with its last render beside it in Creatures\Renders.

- **+ New creature** names one; the list shows each creature's state (Not rendered, Changed since its last render,
  Missing).
- A creature has four layers, **Body**, **Character**, **Detail** and **Breath**, shown as lanes. Click a lane to open
  it. **Source**: a Library recording (a stereo file's channels mixed, or the left or right), a mic take, the **SAURUS
  throat** (a legacy creature's call, with its note, hold and length) or noise (white, pink or brown). On the open lane,
  drag to choose the stretch (at most 30 s), drag the red lines to move the in and out points, turn the wheel to zoom;
  ◀ and ▶ jump to the loud events marked in yellow. **Reverse** plays it backwards; **Follow shape** lets the call shape
  move it as it moves the Character layer. **Sound**: Level, Offset, Gate, Limit, Pitch and Cents (keeping the size),
  Size (over 1 a bigger animal, its resonances lower; the pitch kept), Varispeed (pitch and size together, tape-style;
  Size is then not used), Low cut and High cut. **Call shape**: the call's pitch, loudness, size and brightness over its
  length; click to add a point, right-click to make it glide or jump.
- **Render** makes 1 to 8 **takes** in the background; **Variation** sets how much they differ (take 1 is the design
  exactly; the same settings always make the same takes). What plays is always the last render. **Audition** plays a
  take on its own, outside the scene, through the Master level.
- **Mic**: choose an input to see its level while the page is open; **Record** and **Stop** save a take (at most ten
  minutes) as a WAV in Takes. Nothing is played back while recording.

A rendered creature is chosen under **Designed** in the creature lists (the Creature calls' own creature, Creature 2
and Creature 3). Each call plays a whole take at its own pitch, never the same take twice in a row, through the calls'
level, distance, reverb, mute, Stop, Freeze, Automatic calls and answers, one call at a time; the Call tone does not
apply to it. A project keeps each slot's creature by name; a creature whose file is gone shows **Missing** and stays
silent. The 43 synthesized creatures are **Legacy**: the **Show legacy creatures** switch at the top of the Creatures page
shows or hides them in the lists (NightClaw remembers it); a scene using one still plays it while hidden, and the pads
stay the first eight. MIDI Learn has each slot's designed creature (Parts → Creature calls → Designed) and **Audition
designed creature**.

They behave like the track's other voices:

- **ADSR.** The track's envelope shapes them; *Voice* is the instrument's own. On a bowed or blown instrument the
  envelope is a dynamic, not a volume knob: a slow attack is a crescendo from nothing (darker while it is quiet,
  without the recording's tongued or bowed start), and the release darkens as it dies. Plucked and struck ones ring
  down at their measured rate.
- **Breath and bow.** A blown instrument held past its longest note breathes: a short silence, then it is tongued
  again (the trumpets after about 9 s, Tpt Vib 5.5 s, the harmonicas 4.5 s). A bowed one changes bow after about 9 s,
  a brief dip with a little bow noise, never a silence. Each next one comes a little earlier or later, and the Drone's
  held instruments do it too. A note let go first never breathes, and a note let go mid-breath stays over.
- **Legato.** On the Lead, a slurred note takes the new note's own sound from the recordings around it, without a new
  attack.
- **Velocity** moves through the recorded dynamic layers, softer and darker, on every track (the Lead's key
  velocity too).
- **Tone** on the Sequences and the Lead is a 24 dB-per-octave low-pass on each note, a little dark at the middle,
  moved by Movement (and Sweep on the Sequence). The Drone's Colour and Reso filter them as they filter the Drone's
  other Paleotone sounds.
- **Lead:** the Vibrato knob scales the recorded vibrato (40 plays it as recorded, 0 removes it; on instruments
  recorded without vibrato, turning past 40 adds some). Glide slides between held notes. Pitch bend reaches them.
- Level, mute, Drop (on the Sequences), the meters and the reverb and echo sends work as for every voice. Projects save the choice as
  the track's voice.
- On the Drone, the cellos and the timpani roll sound an octave below the chord, where they were recorded.

`desktop/sound-library/model/` holds the measurement (`manifest.py`: which recordings make each instrument;
`analyze.py`: the measuring; `verify.py`: each instrument played back and measured again against its recordings) and
`report.md`, the numbers. Played back on 156 of their recorded notes and layers and measured again, the partials come
within 2.4 dB of the recordings' over the note's life (median; the worst instrument, the slapstick, 7 dB) and the noise
within 4.2 dB. `sound-library/acquisition/fetch.sh` fetches the CC0 recordings at pinned commits
(`sound-library/acquisition/PROVENANCE.md`).

Not modelled: VCSL's harmonica release samples, the solo cello's noises and the bass drum and tom rolls. Noise bands
stay at the recorded frequencies when an instrument is played away from its recorded notes.

## Surge XT, the melodic tracks' engine

NightClaw PC ships with Surge XT in its own folder (`Surge\Surge XT.vst3`, with Surge's `SurgeXTData` and
`SurgeXTUserData` folders beside it, Surge's portable layout: nothing is installed in Windows). When NightClaw starts it
loads a copy of Surge on each melodic track: the **Drone** (its chords too), the **Sequence**, the **Lead** and
**Sequence 2**. NightClaw still writes the music (the Conductor, the phrases, the scenes); Surge makes those tracks'
sound. The Atmosphere, the Skin drums and the Creature calls keep NightClaw's own sounds.

A track that has no patch yet (a new project, or one saved before Surge) starts on a dark factory patch, not Surge's
own bare saw (Init Saw): the Drone on **Pad 1**, the Sequence on **Calm**, the Lead on **Classical** and Sequence 2 on
**Sub 1**. A project that chose its patches keeps them.

On a Surge track NightClaw's knobs are Surge's own controls: one value, kept in Surge's patch (so each scene and the
project keep it), shown in Surge's units. The **Tone** (the Drone's Colour) is the cutoff of the patch's first low-pass
filter (else its first filter that is on), the Drone's **Reso** that filter's resonance, **Attack**, **Decay**,
**Sustain** and **Release** Surge's Amp EG, the Lead's **Glide** Surge's Portamento, and the Parts page's bend range
Surge's Pitch Bend Up and Down (at most 24). Surge's scene B moves with scene A. Choosing a patch, changing scene, or
setting something in Surge's own window moves the knobs to match. The **Movement** and the performance sweeps move
Surge's cutoff while the music plays (not while that track's Surge window is open: what you set there stays as set).
NightClaw's own filter and envelope are not used on Surge tracks. The Level stays NightClaw's mix fader; the Vibrato
reaches Surge as pitch bend.
Of Surge's 3,563 factory and third-party patches, 2,716 have a low-pass for the Tone, 544 another kind of filter (the
Tone moves that one), and 303 none in scene A (the Tone does nothing on them).

On the Parts page a melodic part's **Patch** row is its **Surge patch**: a category, then a patch (Surge's factory patches,
the third-party sets that come with it, and your own under User). Choosing a patch loads it at once. **Editor** opens
that track's Surge in its own window, in NightClaw's colours (Surge's dark skin, recoloured), where everything Surge has
is there: its own patch browser, oscillators, filters, envelopes, modulation and effects. The row follows a patch chosen
in Surge's own browser.

Each scene keeps its own patches: what each track's Surge sounds like when you leave a scene is what it plays when you
come back, and the project keeps every scene's patches. A project saved with Surge in another folder opens with the Surge
beside this NightClaw and keeps its sounds. If the `Surge` folder is missing, the tracks play NightClaw's own voices and
the Parts page says so.

### The space: Surge's effects

The space every track shares is made of Surge's effects, from **Surge XT Effects** (Surge's effects as a plugin of their
own, shipped beside Surge as `Surge\Surge XT Effects.vst3`). NightClaw loads four copies of it:

- the **echo** is Surge's **Delay**. Its time is NightClaw's Time knob, in beats of the scene's tempo. Feedback sets
  how long its repeats last, Width makes them ping-pong between left and right (at 0 they sit in the middle), Tone sets
  how dark they are, Motion and Blur add a slow wow.
- the **reverb** is Surge's **Reverb 2**. Size sets its decay (about 0.7 s to 11 s) and its room, Motion its modulation.
  It starts dark: its highs are damped more than its lows.
- the **Cloud** is Surge's **Nimbus** (its granular mode). Cloud sets how many grains there are and how much goes round
  again.
- the Drone's **Phaser** is Surge's **Phaser**, six stages, turning once in about 14 seconds.

Every track's Reverb and Echo sends go into it as before, the Atmosphere, Skins and Calls included, and so do the
performance effects: **Repeat** throws the Sequence in and raises the feedback, the grid's **Time** doubles the echo,
**Tape stop** slows it, **Supernova** pushes its feedback, **Reverb** and **Wash** push more into the reverb, **Freeze**
holds the Cloud, the **Shimmer** climbs in the reverb, and dub hold holds the echo, the reverb (64 s) and the Cloud. The
sweeps stay on each track's own cutoff. Quiet lets the space ring out; a new project starts it silent. The patches' own
effects are not changed. The knobs stay NightClaw's: scenes and projects keep them as before, and Surge's effects follow.

Its levels were matched by measurement to about 2 dB under NightClaw's old space. The wet sound is about 0.7 ms later
than before (Surge works in blocks of 32 samples). Supernova goes up to full feedback, not past it as the old tape echo
could, and Blur is a wow on the repeats rather than the old smearing. If `Surge XT Effects.vst3` is missing, NightClaw's
own space plays.

### The Skins' beats

The Skin drums play the taiko recordings, as on the hardware. On the Parts page, choose **Skin drums**: the
**Beat** list has the hardware's fourteen, then 24 more on the PC:

- **TRAIN**, **SHUFFLE**, **BACKBEAT**, **TWOSTEP**, **MARCH**, **STOMP**;
- trip-hop, half-time and swung (each off sixteenth a little late): **DRIFT**, **SMOKE**, **HAZE**, **MURK**,
  **SLUMP**, **ASH**;
- sparse, a few hits a bar: **EMBER**, **STILL**, **SIGH**, **CAVERN**, **DRIP**, **MOSS**;
- laid-back two-bar grooves: **AMBLE**, **ROAM**, **GRAZE**, **TIDE**, **NOMAD** (in six), **LOPE**.

Only the trip-hop six swing, and only the Skins swing with them; everything else stays on the straight grid. Ghosts
adds its random light hits on top of any beat, and every beat rolls into its downbeat now and then, as the hardware's
do. Each scene keeps its beat and the project keeps them all (the hardware keeps its fourteen).

Your own Surge patches and settings are saved inside `Surge\SurgeXTUserData` in NightClaw's folder. Copy that folder
somewhere safe before replacing NightClaw's folder with a new build.

On the Parts page, a melodic part's **Sound** card shows its plugin. A part can play another VST3 instrument
instead of NightClaw's Surge (RipplerX, or anything installed in `C:\Program Files\Common Files\VST3` or your own
`AppData\Local\Programs\Common\VST3`, or **Browse for a .vst3…**). For the part chosen in the mixer:

- **Open Surge editor** (or **Open plugin editor**) opens the plugin's own window.
- **Gain** (-24 to +12 dB) levels the plugin against the other tracks.
- **Bend range** (1 to 48 semitones, shown as st) must match the patch's own pitch-bend range, so that bends, the pitch wheel and
  the vibrato land in tune (most Surge patches use 2).

What reaches a track's plugin: its notes and their velocity (the Drone's chords as chords; the Lead one line, legato
notes overlapping by a moment, as a mono synth expects), pitch bend and the Lead's vibrato, the mod wheel (CC 1, when
no MIDI map uses it), and the scene's tempo for a patch's synced LFOs and delays. NightClaw then still applies the
track's Level, mute, meter, Tone, reverb and echo sends, and its ADSR when it is set off *Voice*. Stop and Silence stop
its notes and its tails.

Still to come (the Surge plan's next steps): NightClaw's controls moving Surge's own (Tone onto Surge's filter, the
ADSR onto its envelope, Movement, the Conductor's filter motion, the Perform macros), Surge's effects in place of
NightClaw's reverb and echo, and the old voices removed from the PC.

## Projects

Version-1 and version-2 projects open with their original scenes and settings, stopped. They receive Development 70 when first loaded into this build. Legacy experimental Lead planner projects retain that mode until Original generator or Conductor is selected.

Projects saved by the builds that had recorded instruments (versions 4 and 5) open with everything but their recorded-instrument choices, which are gone with the player. New saves use version 17 (version 16's layout, the Lead's list without the electric guitars), or version 18 when the Chord bank is above Off (version 17's, then the Chord bank's share): all forty-two scenes, each with its own beat (any of the 38), with the phrase banks (the Lead's, the Sequence's, Sequence 2's and the Skin drums'), the conductor, each scene's creature cast, SAURUS controls and designed creatures, Answers, and each track's plugin, its sound, level and octave in every scene; they need this build or newer. Versions 7 to 15 hold thirty scenes and open with the twelve western scenes at their recipes and beats (and, from version 8, their factory cast); version 15 kept the designed creatures, 14 the octaves, 13 the patches' levels, 12 the PC beats, 11 the plugin slots, 10 added the guitars, 9 kept SAURUS's controls, 8 the cast and Answers, and version-7 projects open with no cast and Answers 0, as they sounded. Projects saved by the western scenes' test builds (marked version 10, forty-two scenes, no plugins) open with their scenes as saved. Projects from versions 1 to 6 hold the first twenty scenes and open with the rest at their recipes. Version-3 projects open with every phrase bank off; version-6 projects saved before the other parts' banks open with them off. All scene parameters, custom scale, pattern lanes, envelopes and the existing planner state are preserved; performance macros, mutes and held effects remain temporary. Snapshots preserve settings and motif material, not an exact playback cursor.

## Build and checks

Run desktop/build.ps1 -Gcc C:/path/to/gcc.exe with native MinGW-w64 GCC. Without -Gcc, the existing WSL cross-compiler route is used. The interface compiler ships with Windows .NET Framework. Both routes produce build/nightclaw-pc/NightClaw.exe.

NightClaw.exe --self-test OUTPUT_DIRECTORY checks all forty-two scenes both with and without direction, legacy planner, envelopes, project validation, conductor and phrase bank persistence (all four parts), the Lead bank's ideas in all forty-two scenes, every part's bank phrases in all forty-two scenes, every scene's beat kept with the project, and muted WASAPI output. --smoke OUTPUT.png renders the Instrument and Composer forms.

desktop/test_plugins.c checks the VST3 host and the melodic tracks' plugin slots against a test instrument (desktop/vst3/test_synth.c), and, given a Surge XT build as its second argument, Surge on all four tracks (a patch by its file, a project from another folder); given Surge XT Effects as its third, the space from it (desktop/pc_space.c: each bus heard, each knob and performance effect on the Surge control it moves, scenes, saving). The self-test loads the test instrument from qa\ beside the exe when the build made one, and Surge from Surge\ when the build ships it. The CI builds Surge XT for Windows from a pinned commit and adds NightClaw's skin (desktop/surge/nightclaw_skin.py).

desktop/test_conductor.c checks direction permissions and seeds. The Python integration check takes baseline DLL, new DLL, a real version-1 project and output folder; it compares original audio, directed output and project migration. It uses Python standard-library modules only. Automated checks establish behavior and compatibility, not a human listening assessment.

GPL-3.0 source and original synthesis credits remain in the repository. Included taiko assets have separate CC BY-SA 4.0 attribution in TAIKO-ATTRIBUTION.md.

Activity regression checks: run desktop/test_responsive.py with baseline DLL, new DLL and output directory. Run desktop/test_ui.ps1 in Windows PowerShell STA mode to check buffered live playback, bounded redraws and no hidden-tab repainting.

Additional tests: desktop/test_tools.py validates parameter persistence, signed pattern masks, custom scales, macros and effects. desktop/test_ui.ps1 checks all control entries are reachable, a real bit-16 checkbox edit, held effect routing/release, and bounded playback redraws.

Run NightClaw.exe --midi-test OUTPUT_DIRECTORY for deterministic MIDI routing, sustain, channel, map validation, callback-queue and native held-note checks. The regular --self-test includes these checks.


## Layout (UI pass, December 2026)
The window has a top bar (the scene, **Play**/**Rest**, **Silence**, **Master**, **Open**, **Save**, **Save as**), a page
rail on the left, and the Lead and creature pads along the bottom. Under the rail, **Now** shows whether it is playing,
the scene, the Conductor's form, stage, part in front and bar (or the generator playing), and the audio load.

The pages, grouped in the rail:

- **Sound: Parts.** The mixer (each part's level, and what it plays under its name), then the chosen part's **Sound**
  (its plugin, Surge patch or voice, editor, gain, octave and bend range; the Creature calls' Creature 2 and 3),
  **Tone** (Filter, Movement, Reverb) and **Envelope** (drawn, with Attack, Decay, Sustain, Release).
  **Even out patch levels** is beside the part's name. This page replaces the Instrument and Plugins pages.
- **Sound: Creatures.** The **Designer** and **Classic** views (was the SAURUS tab).
- **Music: Conductor.** On or off with its form, the seed, **Return to classic…**, the plan of the form as a row of
  stages with a ruler and a red line where the music is, then **Shape** and **Phrase banks**.
- **Music: Scene.** **Key & tempo** (Tempo, the root as twelve keys, the mode as a list), **Space**, and **How the
  piece moves**.
- **Play: Perform.** Macros (upright), each part's **Mute** and **Solo**, all 24 effect and move pads at once,
  the scene's switches and the one-click actions.
- **Setup: Audio & MIDI.** The audio output (moved here from Scene & space), the MIDI input and how it plays, and the
  controller assignments (List or MIDImix).
- **Setup: Engine.** Every engine control in its groups (was NightClaw tools).

Saved MIDI maps keep working: the pages keep their numbers inside, so an "Open page" action opens the same page under
its new name.

## Redesigned PC interface
The `codex/nightclaw-pc-interface` branch rebuilds the six pages with rounded controls, the FM-1's Clayborn typeface for all text and plain-language hover help. Master is beside Play; the Lead bank is on Conductor. Scene & effects is now Scene & space. Performance actions, toggles and holds are grouped separately. Pattern lanes use a lane picker and a full sixteen-step row. Controller maps remain on MIDI. Details and validation are in [UI-REDESIGN.md](UI-REDESIGN.md).

