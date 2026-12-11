// SPDX-License-Identifier: GPL-3.0-only
using System;using System.Collections.Generic;using System.Windows.Forms;
partial class NightClaw {
 static readonly Dictionary<string,string> hints=new Dictionary<string,string>(StringComparer.OrdinalIgnoreCase){
 {"Master","Overall volume."},{"Level","How loud this part is. 0 silences it."},{"Filter","Darker or brighter. Low is muffled and warm; high is bright and open."},{"Movement","How much this part's tone slowly wobbles and moves by itself."},{"LFO","How much this part's tone slowly wobbles and moves by itself."},{"Ghosts","How many soft in-between hits the drummer adds."},{"Auto chance","How often a creature calls by itself, once Automatic calls is on."},{"Creature answers","How often another creature of the scene's cast answers a call, or the Lead's phrase. Off: none answer. For the whole project."},{"Creatures","The scene's cast: its own creature near, a second in the middle distance and a third far off. They call in the Lead's gaps and answer one another."},{"Reverb","How much sound goes into the reverb, giving it a sense of distance."},
 {"Attack","How slowly a note fades in. Low starts immediately; high makes a slow swell. Voice keeps the instrument's own setting."},{"Decay","How quickly a note falls from its first peak to its held level. Voice keeps the instrument's own setting. On drums, this controls how long the skins ring."},{"Sustain","How loud a note stays while held. Voice keeps the instrument's own setting."},{"Release","How long a note rings after it ends. Voice keeps the instrument's own setting."},
 {"Focus","When one part is in front, how much the others step back."},{"Closing space","How much the music thins out in the final Release stage."},{"Development","How much the music changes between stages: busier patterns, Lead phrases and variations. 0 keeps development steady. Your mix and held-note lengths stay yours."},{"Lead bank","How often the Lead takes a written phrase from the bank instead of inventing a fresh idea. Off means never. Three phrases in four are the scene's own, written for it from real music; the rest are shared by every scene (in the western scenes, mostly western ones)."},{"Sequence bank","How often the Sequence (the accompaniment) plays a written phrase from the bank in place of its loop for a bar or two, in its turn in front. Three in four are the scene's own. Off means never."},{"Sequence 2 bank","How often Sequence 2 (the bass) plays a written phrase from the bank in place of its loop for a bar or two, in its turn in front. Three in four are the scene's own. Off means never."},{"Chord bank","How often the chords follow a written progression from the chord bank instead of the walk's single steps: shapes that land home on a phrase line, some holding Sequence 2 on the home note under them. Seven-note scales only (a pentatonic scene keeps the walk). Off means never."},{"Skin drums bank","How often the Skin drums play a written phrase or fill from the bank in place of the beat. Three in four are the scene's own. Off means never."},
 {"Tempo","Speed, in beats per minute."},{"Root","The key's home note."},{"Mode","The scale's flavour. Minor is sad, Phrygian dark and Spanish-sounding, Dorian moody and Major bright. Harmonic minor is minor with a raised seventh, the spaghetti western's tense pull home; Phrygian dominant is its Spanish, flamenco-sounding cousin."},{"Motion","How much the piece moves by itself, and how quickly its sections change."},{"Echo","How much music goes into the echo."},{"Cloud","A soft, grainy haze of sound behind the music."},{"Lead In","How many bars the piece plays before the Lead may enter."},{"Bridge","How far bridge sections open or close each part's filter."},{"Arc","The Sequence's long, slow rise, in bars. 0 turns it off."},{"Memory","High keeps the Lead close to remembered melodies. Low lets it invent more new ones."},
 {"Filter macro","Down muffles the whole mix; up thins it to the bright top. The middle is off."},{"Dub macro","Less or more echo, with shorter or longer repeats, on everything. The middle is off."},{"Energy macro","Sparser or busier: fewer or more notes and hits. The middle is off."},{"Space macro","A smaller or bigger room: reverb, haze and plate together. The middle is off."},
 {"Next chord","Move to the next chord on the next bar."},{"Grow new patterns","Discard the current sequences and grow fresh ones."},{"Forget Lead theme","Let the Lead forget its remembered melody and start fresh."},{"Rewalk chords","Pick a new path through the chord progression."},{"Reset scene to factory","Put this scene back to how it shipped. Asks before resetting."},{"Stop creature call","Cut off a creature call that is playing."},{"Release all performance","Release every held effect and move, and reset mutes, solos and macros."},{"Hold / Freeze","Hold the current chord and patterns until switched off."},{"Lock patterns","Keep current rhythms and patterns repeating instead of varying."},{"Automatic calls","Let creatures call by themselves occasionally."},
 {"Repeat","Hold to throw the Sequence into the echo so it repeats."},{"Time","Hold to double the echo time, or halve it if it is already long."},{"Tape stop","Hold to slow the echo like a tape machine winding down."},{"Shimmer","Hold for reverb that climbs in octaves."},{"Low-pass","Hold to muffle everything."},{"High-pass","Hold to thin everything to the top end."},{"Sweep","Hold to sweep the Sequence's tone up and down."},{"Phaser","Hold for a swirling, whooshing tone."},{"Take-off","Hold for a crash of noise falling into the echo."},{"Freeze","Hold to freeze the haze into a cloud of sound."},{"Wash","Hold to wash the music into reverb."},{"Octave","Hold to play the Sequence an octave higher."},{"Return","Hold to loop the sequences back over their first four steps."},{"Twitter","Hold for bird-like bleeps into the echo."},{"Supernova","Hold to push the echo beyond full so it builds and swells. Let go to return."},{"Rise","Hold to open each part's filter and brighten the sound."},{"Close","Hold to close each part's filter and darken the sound."},{"Transpose","Hold to shift both sequences up three scale steps."},{"Drop sequences","Hold to drop the sequences out."},{"Echo move","Hold to throw the music into the echo."},{"Sweep move","Hold to sweep the filters."},{"Open move","Hold to open the filters."},{"Close move","Hold to close the filters."},
 {"Motion and evolution","How much the piece moves and changes by itself."},{"Space","The size and character of the room around the music."},{"Repeats","The two echo taps: their spacing and how they repeat."},{"Pattern","Choose or write the sequence's rhythm and note pattern."},{"Pattern lanes","Write the sixteen on/off steps of each sequence lane."},{"Key","Tempo, home note and transposition."},{"Custom scale","Choose which notes the music may use."},{"Chord progression","Choose how the harmony moves between chords."},
 {"Call","The shape of each note: Tuned holds steady in tune; the others are SAURUS's calls (bellow, roar, bark, hoot...), each rising and falling over Call length."},{"Body size","How big the animal is. High is a huge, dark throat; low a small, brighter one."},{"Swoop","How far a call's pitch rises and falls. No effect on Tuned, which holds its pitch."},{"Call length","How long a call takes to run its course. No effect on Tuned, which holds."},{"Growl","How much the throat growls and flutters under the note."},{"Breath","How much breathy air is in the voice."},{"Mouth","How far the mouth opens. Open is brighter and more vocal; closed is a muffled hum."},{"Wild","How much each note strays: its pitch, timing and roughness. Low stays in tune."},
 {"LFO rate","How fast the LFO moves, when LFO sync is off."},{"LFO wave","The LFO's shape: smooth sine, triangle, ramp, on-off square or random steps."},{"LFO sync","Lock the LFO to the scene's tempo, one cycle per note value. Off uses LFO rate."},{"LFO fade in","How long the LFO takes to reach full depth after a note starts."},{"LFO to pitch","How far the LFO bends the pitch, up or down. Small amounts give a slow wobble."},{"LFO to mouth","How much the LFO opens and closes the mouth: a talking, wah-like movement."},{"LFO to level","How much the LFO dips the volume: a tremolo."},{"Env to mouth","How much each note's envelope opens the mouth as it starts, then lets it close."},
 {"Voice's own","Bring every SAURUS control on this voice or creature back to its own settings."},{"SAURUS","SAURUS's own controls for the dinosaur voices: Sauropod on the Drone, Rex Roar on the Lead, and each creature of the scene's cast on the Creature calls."}, };
 static string HelpText(string name){string s;if(hints.TryGetValue(name,out s))return s;string n=name.ToLowerInvariant();
  if(n.StartsWith("solo "))return "Hold to hear only "+name.Substring(5)+". Let go to bring the other parts back.";
  if(n.Contains("chord slot"))return "Write this step of the chord progression: its root and chord colour.";
  if(n.Contains("sound"))return "Shape this part's tone and how its notes ring.";
  if(n.Contains("move"))return "Shape this part's slow filter wandering: its range, speed and chance.";
  if(n.Contains("oct"))return "Shift this part down or up in octaves. Lower values sound deeper.";
  if(n.Contains("density")||n.Contains("chance"))return "How often this part plays. Lower values leave more silence.";
  if(n.Contains("length")||n.Contains("gate"))return "How long this part holds its notes before letting go.";
  if(n.Contains("voice"))return "Choose the instrument sound this part plays.";
  if(n.Contains("tone")||n.Contains("cutoff")||n.Contains("colour")||n.Contains("color"))return "Shape this part's tone, from darker and softer to brighter and more open.";
  if(n.Contains("level")||n.Contains("mix"))return "Set how much of this sound is heard in the mix.";
  if(n.Contains("verb")||n.Contains("plate"))return "How much of this sound rings into the surrounding space.";
  if(n.Contains("feedback"))return "How much echo is fed back for another repeat. Higher values ring for longer.";
  if(n.Contains("rate")||n.Contains("speed"))return "How quickly this part's repeating movement runs.";
  if(n.Contains("depth")||n.Contains("amount"))return "How strongly this movement changes the sound.";
  if(n.Contains("root")||n.Contains("transpose"))return "Move the home pitch or shift this part within the current harmony.";
  if(n.Contains("phrase"))return "Shape the Lead's musical phrases and how they return or change.";
  if(n.Contains("drum"))return "Shape the hand drums: their rhythm, tone and ring.";
  if(n.Contains("call")||n.Contains("creature"))return "Shape the creatures' voices and how often they call.";
  if(n.Contains("atmos"))return "Shape the texture behind the musical parts.";
  if(n.Contains("seq"))return "Shape this sequence's notes, rhythm and movement.";
  if(n.Contains("drone"))return "Shape the held foundation beneath the music.";
  if(n.Contains("lead"))return "Shape the melody in front of the music.";
  return "Explore "+name+". Its named setting and value are saved with the scene; use the part editor for the main sound controls.";
 }
 static string ParamHelp(int p){
  if(p>=64&&p<=71)return "Choose the home note for this chord slot.";
  if(p>=72&&p<=79)return "Choose this chord slot's named chord quality.";
  if(p>=80&&p<=87)return "Choose the additional chord type for this slot.";
  switch(p){
   case 0:return "How loud the Drone chord is.";case 1:case 2:case 3:return "How loud this musical part is. 0 silences it.";
   case 4:return "How busy the first Sequence is. Lower values leave more gaps.";
   case 5:return "How readily the sequences develop new variations instead of repeating unchanged.";
   case 6:return "How many bars a chord lasts before the progression may move on. Off stops the automatic chord drift.";
   case 7:case 27:return "How much of this delayed sequence repeat is heard.";
   case 9:return "The echo's repeat spacing. The named value follows the music's timing.";
   case 11:return "How much echo feeds into another repeat. Higher values ring for longer.";
   case 12:case 112:return HelpText("Filter");case 13:case 56:return "How quickly this sequence's notes fade after their attack.";
   case 14:return "The stored Sequence sweep setting: how much its tone is swept.";
   case 16:return "Fine-tune the instrument's pitch, in cents. 100 cents is one semitone.";
   case 17:return "External MIDI output routing is not available in this PC interface yet.";
   case 21:case 23:case 44:return "Move this part down or up in octaves.";
   case 22:case 33:case 34:case 35:return "Choose this part's instrument sound.";
   case 24:return "Choose the rhythmic grid the Sequence follows.";
   case 25:return "Transpose the music's pitch by the amount shown.";
   case 26:case 30:return "Choose the spacing of this sequence repeat tap.";
   case 28:case 116:return "How long the sequence pattern runs before it repeats.";
   case 29:return "How much background atmosphere is heard.";
   case 31:return "The size setting of the surrounding space and haze.";
   case 36:case 61:return HelpText("Attack");case 37:case 106:case 115:return HelpText("Filter");
   case 38:return "How strongly the Drone's filter rings around its cutoff.";
   case 39:return HelpText("Release");case 40:return "Adds the Drone chord's root an octave below, as a low pedal note.";
   case 41:case 43:case 49:case 114:case 122:case 135:case 140:return "How much this part sends into reverb or plate, so it rings farther away.";
   case 42:case 46:case 50:case 51:case 123:return "How much this part sends into the echo.";
   case 45:return "How much the Lead's held pitch gently wavers.";
   case 47:return "How smoothly the Lead slides between pitches.";
   case 48:case 53:case 57:case 62:case 102:return "How long this part's filter takes to glide toward a new tone.";
   case 52:case 60:case 98:case 124:return "How far this part's filter can wander from its main tone setting.";
   case 54:case 58:case 63:case 103:case 127:return "How often this part chooses a new filter destination, in bars.";
   case 55:case 59:case 96:case 97:case 128:return "How many opening bars this part takes to brighten from its closed-down intro.";
   case 88:return "Choose how the chord progression walks, or loops through its written slots.";
   case 89:case 90:return "Write the sequence's sixteen note-on steps.";
   case 91:case 92:return "Choose which of the sixteen steps use the octave variation.";
   case 93:return "Choose the sequence steps marked for skipping.";
   case 94:case 95:return "Choose which sequence steps receive an accent.";
   case 99:case 100:return "The chance that this sequence plays its next eligible step.";
   case 104:return "How strongly the sequence's accented notes stand out.";
   case 105:return "Choose the Sequence's generated or written-pattern behavior.";
   case 107:return "How thickly the atmosphere's noise grains arrive.";
   case 108:return "How airy and roomy the atmospheric texture feels.";
   case 109:return "How much the atmosphere drifts and changes over time.";
   case 110:return "Choose the atmosphere's noise character.";
   case 111:return "How strongly the phaser swirls through the sound.";
   case 113:return "How often the Lead starts a fresh melodic phrase.";
   case 117:return "How much the echo smears its repeats rather than making clean copies.";
   case 118:return "How dark or bright the sound entering the echo is.";
   case 119:return "How widely the echo spreads between the speakers. Low moves toward mono.";
   case 120:return "Tune the ringing colour within the atmosphere.";
   case 121:return "How widely the atmosphere spreads between the speakers.";
   case 125:return "How much the atmosphere's tone slowly wobbles.";
   case 131:case 136:return "How loud the drums or creature calls are. 0 silences this part.";
   case 132:return HelpText("Ghosts");case 133:case 139:return "Shape the drums' or creature's tone, from darker to brighter.";
   case 134:return "How long the drum skins ring after a hit.";
   case 137:return HelpText("Auto chance");case 138:return "Choose the creature voice used for automatic calls.";
   default:return HelpText(Engine.ParamName(p));
  }
 }
 void InstallHelp(){foreach(TabPage page in tabs.TabPages)DescribeChildren(page);}
 void SetupHelpTypography(){help.OwnerDraw=true;help.Popup+=(o,e)=>{string text=help.GetToolTip(e.AssociatedControl);var measured=TextRenderer.MeasureText(text,Ui.Font(12),new System.Drawing.Size(500,0),TextFormatFlags.WordBreak|TextFormatFlags.NoPrefix);e.ToolTipSize=new System.Drawing.Size(measured.Width+24,measured.Height+24);};help.Draw+=(o,e)=>{using(var back=new System.Drawing.SolidBrush(Ui.Card))e.Graphics.FillRectangle(back,e.Bounds);var r=e.Bounds;r.Inflate(-12,-12);Ui.Text(e.Graphics,e.ToolTipText,Ui.Font(12),Ui.Ink,r,TextFormatFlags.WordBreak);};}
 void DescribeChildren(Control parent){foreach(Control c in parent.Controls){if(string.IsNullOrEmpty(help.GetToolTip(c))&&(c is Button||c is CheckBox||c is Fader||c is ComboBox))Tip(c,HelpText(string.IsNullOrEmpty(c.AccessibleName)?c.Text:c.AccessibleName));DescribeChildren(c);}}
}
