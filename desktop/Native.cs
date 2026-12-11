// SPDX-License-Identifier: GPL-3.0-only
using System;using System.Text;using System.Runtime.InteropServices;
internal static class Engine {
 [DllImport("nightclaw-engine.dll",CallingConvention=CallingConvention.Cdecl)] public static extern int pc_direction_get(int p);
 [DllImport("nightclaw-engine.dll",CallingConvention=CallingConvention.Cdecl)] public static extern void pc_direction_set(int p,int v);
 [DllImport("nightclaw-engine.dll",CallingConvention=CallingConvention.Cdecl)] public static extern int pc_direction_stat(int p);
 [DllImport("nightclaw-engine.dll",CallingConvention=CallingConvention.Cdecl)] public static extern int pc_direction_preview(int bar);
 [DllImport("nightclaw-engine.dll",CallingConvention=CallingConvention.Cdecl)] public static extern int pc_direction_where(int bar,int field);
 [DllImport("nightclaw-engine.dll",CallingConvention=CallingConvention.Cdecl)] public static extern int pc_prog_get();
 [DllImport("nightclaw-engine.dll",CallingConvention=CallingConvention.Cdecl)] public static extern void pc_prog_set(int v);
 [DllImport("nightclaw-engine.dll",CallingConvention=CallingConvention.Cdecl)] public static extern int pc_prog_stat(int field);
 [DllImport("nightclaw-engine.dll",CallingConvention=CallingConvention.Cdecl)] static extern IntPtr pc_direction_form_name(int form);
 public static string FormName(int form){return Marshal.PtrToStringAnsi(pc_direction_form_name(form));}
 [DllImport("nightclaw-engine.dll",CallingConvention=CallingConvention.Cdecl)] public static extern int pc_bank_get(int part);
 [DllImport("nightclaw-engine.dll",CallingConvention=CallingConvention.Cdecl)] public static extern void pc_bank_set(int part,int v);
 [DllImport("nightclaw-engine.dll",CallingConvention=CallingConvention.Cdecl)] public static extern int pc_bank_stat(int field);
 [DllImport("nightclaw-engine.dll",CallingConvention=CallingConvention.Cdecl)] public static extern int pc_bank_own(int scene);
 [DllImport("nightclaw-engine.dll",CallingConvention=CallingConvention.Cdecl)] public static extern int pc_tool_group_count();
 [DllImport("nightclaw-engine.dll",CallingConvention=CallingConvention.Cdecl)] public static extern IntPtr pc_tool_group_name(int i);
 [DllImport("nightclaw-engine.dll",CallingConvention=CallingConvention.Cdecl)] public static extern int pc_tool_group_param(int i,int j);
 [DllImport("nightclaw-engine.dll",CallingConvention=CallingConvention.Cdecl)] public static extern int pc_tool_state(int kind);
 [DllImport("nightclaw-engine.dll",CallingConvention=CallingConvention.Cdecl)] public static extern void pc_tool_set(int kind,int value);
 [DllImport("nightclaw-engine.dll",CallingConvention=CallingConvention.Cdecl)] public static extern void pc_tool_action(int action);
 [DllImport("nightclaw-engine.dll",CallingConvention=CallingConvention.Cdecl)] public static extern int pc_macro_get(int i);
 [DllImport("nightclaw-engine.dll",CallingConvention=CallingConvention.Cdecl)] public static extern void pc_macro_set(int i,int value);
 [DllImport("nightclaw-engine.dll",CallingConvention=CallingConvention.Cdecl)] public static extern IntPtr pc_fx_name(int i);
 [DllImport("nightclaw-engine.dll",CallingConvention=CallingConvention.Cdecl)] public static extern int pc_param_is_mask(int p);
 [DllImport("nightclaw-engine.dll",CallingConvention=CallingConvention.Cdecl)] public static extern int pc_param_is_midi(int p);
 [DllImport("nightclaw-engine.dll",CallingConvention=CallingConvention.Cdecl)] public static extern int pc_pool_get();
 [DllImport("nightclaw-engine.dll",CallingConvention=CallingConvention.Cdecl)] public static extern int pc_pool_set(int mask);
 [DllImport("nightclaw-engine.dll",CallingConvention=CallingConvention.Cdecl)] public static extern IntPtr pc_pool_note_name(int step);
 const string D="nightclaw-engine.dll";
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern void pc_init();
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_scene_count();
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] static extern IntPtr pc_scene_name(int i);
 public static string SceneName(int i){return Marshal.PtrToStringAnsi(pc_scene_name(i));}
 // The creature cast (18 November 2026): each scene's Creature 2 (middle distance) and 3 (far), slot 1 or 2, -1 none;
 // Answers 0..100, the project's; Return to classic clears every scene's cast and sets Answers to 0.
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_cast_get(int slot);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern void pc_cast_set(int slot,int creature);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_answers_get();
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern void pc_answers_set(int v);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern void pc_cast_clear();
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_creature_count();
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] static extern IntPtr pc_creature_name(int k);
 public static string CreatureName(int k){return Marshal.PtrToStringAnsi(pc_creature_name(k));}
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_scene_current();
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern void pc_scene(int i);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_param_count();
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] static extern IntPtr pc_param_name(int p);
 public static string ParamName(int p){return Marshal.PtrToStringAnsi(pc_param_name(p));}
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_get(int p);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_min(int p);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_max(int p);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern void pc_set(int p,int v);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_track_param(int t,int c);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_voice_param(int t);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] static extern void pc_value_text(int p,int v,StringBuilder s);
 public static string ValueText(int p,int v){var s=new StringBuilder(128);pc_value_text(p,v,s);return s.ToString();}
 // SAURUS's controls on a dinosaur voice (pc_engine.c pc_saurus_*), by set: 0-3 the tracks (the Drone's Sauropod, the
 // Lead's Rex Roar), 4-6 the creature calls' cast slots (the scene's creature, Creature 2, Creature 3). min/max with set -1:
 // any creature's range. pc_saurus_sound: the set's voice in its track's list, or its creature; -1 none.
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_saurus_count();
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_saurus_sets();
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_saurus_active(int set);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_saurus_sound(int set);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_saurus_min(int set,int k);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_saurus_max(int set,int k);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_saurus_custom(int set,int k);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_saurus_get(int set,int k);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern void pc_saurus_set(int set,int k,int v);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern void pc_saurus_reset(int set);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] static extern void pc_saurus_text(int set,int k,int v,StringBuilder s);
 public static string SaurusText(int set,int k,int v){var s=new StringBuilder(64);pc_saurus_text(set,k,v,s);return s.ToString();}
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern uint pc_envelope_ms10(int value);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_master_get();
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_envelope_get(int t,int s);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern void pc_envelope_set(int t,int s,int v);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_beat();
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] static extern IntPtr pc_beat_name(int i);
 public static string BeatName(int i){return Marshal.PtrToStringAnsi(pc_beat_name(i));}
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern void pc_beat_set(int i);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_beat_count();   // (the hardware's 14, then the PC's 24)
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_percussion_decay_id();
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_global_id(int i);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern void pc_master(int v);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern void pc_play(int on);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_playing();
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_pad_note(int degree);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern void pc_note(int n,int on);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern void pc_call(int n);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern void pc_panic();
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_planner_get(int p);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern void pc_planner_set(int p,int v);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern void pc_replan();
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_plan_count();
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_plan_event(int i,int f);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_tick();
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern void pc_note_velocity(int note,int velocity);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern void pc_bend(int cents);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_sixteenth();
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_cycle();
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern float pc_peak();
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern void pc_render([Out]float[] output,int frames);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_save_size();
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_save([Out]byte[] data,int n);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_load(byte[] data,int n);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_audio_devices();
 [DllImport(D,CallingConvention=CallingConvention.Cdecl,CharSet=CharSet.Unicode)] public static extern void pc_audio_name(int i,StringBuilder name,int cap);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_audio_start(int index);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_audio_stop();
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_audio_error();
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern float pc_audio_load();
 // Each melodic track's plugin slot (20 November 2026, pc_plugins.c): slot t is track t's (the Drone, Sequence, Lead,
 // Sequence 2), its Surge XT, last on the track's list. Paths and labels go across as UTF-8. Status: 0 empty, 1 playing a
 // plugin, 2 its plugin would not load (its saved sound kept). Surge as the engine: SurgeStart loads the bundled Surge
 // into every empty slot and every melodic track plays its slot (returns how many are left without one).
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_plug_slots();
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] static extern int pc_surge_start(byte[] path);
 public static int SurgeStart(string path){return pc_surge_start(Utf8z(path));}
 // the shared space from Surge XT Effects (step 3, 21 November 2026, pc_space.c): Surge's Delay, Reverb 2 and Nimbus as
 // NightClaw's echo, reverb and Cloud, its Phaser on the Drone; 0 started, -1 not (SpaceError says why; NightClaw's own
 // space plays). Value and text: bus b's control k as Surge has it (b 0 echo, 1 reverb, 2 Cloud, 3 phaser)
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] static extern int pc_space_start(byte[] path);
 public static int SpaceStart(string path){return pc_space_start(Utf8z(path));}
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern void pc_space_stop();
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_space_surge();
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] static extern IntPtr pc_space_error();
 public static string SpaceError(){return Utf8(pc_space_error());}
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] static extern IntPtr pc_space_text(int b,int k);
 public static string SpaceText(int b,int k){return Utf8(pc_space_text(b,k));}
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern double pc_space_rms(int b);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_surge_engine();
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern void pc_surge_stop();
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_plug_param(int slot);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] static extern int pc_plug_preset(int slot,byte[] path);
 public static int PlugPreset(int slot,string path){return pc_plug_preset(slot,Utf8z(path));}
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] static extern IntPtr pc_plug_patch(int slot);
 public static string PlugPatch(int s){return Utf8(pc_plug_patch(s));}
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_plug_voice(int slot);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] static extern int pc_plug_load(int slot,byte[] path);
 public static int PlugLoad(int slot,string path){return pc_plug_load(slot,Utf8z(path));}
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern void pc_plug_clear(int slot);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_plug_status(int slot);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] static extern IntPtr pc_plug_path(int slot);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] static extern IntPtr pc_plug_name(int slot);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] static extern IntPtr pc_plug_vendor(int slot);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] static extern IntPtr pc_plug_error(int slot);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] static extern IntPtr pc_plug_label(int slot);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] static extern IntPtr pc_plug_shown(int slot);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] static extern void pc_plug_label_set(int slot,byte[] text);
 public static string PlugPath(int s){return Utf8(pc_plug_path(s));}
 public static string PlugName(int s){return Utf8(pc_plug_name(s));}
 public static string PlugVendor(int s){return Utf8(pc_plug_vendor(s));}
 public static string PlugError(int s){return Utf8(pc_plug_error(s));}
 public static string PlugLabel(int s){return Utf8(pc_plug_label(s));}
 public static string PlugShown(int s){return Utf8(pc_plug_shown(s));}
 public static void PlugLabelSet(int s,string t){pc_plug_label_set(s,Utf8z(t));}
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_plug_bend_get(int slot);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern void pc_plug_bend_set(int slot,int semis);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_plug_octave_get(int slot);   // (25 November 2026: its notes this many octaves up or down, -2..2)
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern void pc_plug_octave_set(int slot,int octaves);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_plug_pull(int slot);    // (Surge's controls read: 1 if a knob moved)
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_plug_mapped(int slot);  // (1: NightClaw's knobs are its Surge's)
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_plug_gain_get(int slot);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern void pc_plug_gain_set(int slot,int db);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_plug_level_on();   // (22 November 2026: the patches' levels evened, the project's switch)
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern void pc_plug_level_on_set(int on);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern double pc_plug_trim(int slot);   // (dB; -999: not measured)
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_plug_has_bend(int slot);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern void pc_plug_mod(int value);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_plug_editor_open(int slot,IntPtr parent,out int w,out int h);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern void pc_plug_editor_close(int slot);
 [UnmanagedFunctionPointer(CallingConvention.Cdecl)] public delegate void PlugResize(IntPtr parent,int w,int h);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern void pc_plug_editor_resized(PlugResize fn);
 // Designed creatures (5 December 2026, pc_designer.c): the registry by name (UTF-8), each with its rendered takes; each
 // scene's slots (0 the scene's creature, 1 Creature 2, 2 Creature 3) holding one, -1 the slot's legacy creature; Audition.
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_des_count();
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] static extern int pc_des_register(byte[] name);
 public static int DesRegister(string name){return pc_des_register(Utf8z(name));}
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] static extern int pc_des_name(int id,byte[] o,int cap);
 public static string DesName(int id){var b=new byte[256];int n=pc_des_name(id,b,b.Length);return n<0?"":Encoding.UTF8.GetString(b,0,n);}
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_des_takes(int id);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_des_take_length(int id,int t);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern void pc_des_clear(int id);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_des_set_take(int id,int t,float[] x,int n);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_des_slot_get(int slot);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_des_scene_slot(int scene,int slot);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern void pc_des_slot_set(int slot,int id);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern void pc_des_audition(int id,int t);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_des_auditioning();
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_des_calls(int over);
 // The designer's offline work (desktop/saurus/sd.h): designs and audio by handle; layer -1 the creature's own fields.
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_sd_new();
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern void pc_sd_free(int h);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] static extern int pc_sd_parse(int h,byte[] text,int n);
 public static int SdParse(int h,string text){var b=Encoding.UTF8.GetBytes(text);return pc_sd_parse(h,b,b.Length);}
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] static extern int pc_sd_write(int h,byte[] o,int cap);
 public static string SdWrite(int h){int n=pc_sd_write(h,null,0);if(n<=0)return "";var b=new byte[n+1];n=pc_sd_write(h,b,b.Length);return n<=0?"":Encoding.UTF8.GetString(b,0,n);}
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_sd_get(int h,int layer,int f);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_sd_set(int h,int layer,int f,int v);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_sd_field_min(int layer,int f);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_sd_field_max(int layer,int f);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_sd_field_default(int layer,int f);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] static extern int pc_sd_str_get(int h,int which,int layer,byte[] o,int cap);
 public static string SdStr(int h,int which,int layer){var b=new byte[512];int n=pc_sd_str_get(h,which,layer,b,b.Length);return n<0?"":Encoding.UTF8.GetString(b,0,n);}
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] static extern int pc_sd_str_set(int h,int which,int layer,byte[] s);
 public static int SdStrSet(int h,int which,int layer,string s){return pc_sd_str_set(h,which,layer,Utf8z(s));}
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_sd_curve_count(int h,int c);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_sd_curve_point(int h,int c,int i,int field);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_sd_curve_set(int h,int c,int n,int[] t,int[] v,int[] glide);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern double pc_sd_curve_at(int h,int c,double ms);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_sd_curve_min(int c);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_sd_curve_max(int c);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_sd_curve_neutral(int c);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_sd_decode(byte[] data,int n,int channel,[Out]int[] info);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_sd_from(float[] x,int n);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_sd_noise(int color,int ms,int seed);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_sd_throat(int creature,int note,int hold_ms,int len_ms);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_sd_length(int h);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_sd_copy(int h,int from,[Out]float[] o,int n);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern void pc_sd_peaks(int h,int from,int to,int cols,[Out]float[] minmax);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_sd_onsets(int h,[Out]int[] o,int max);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern void pc_sd_audio_free(int h);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern long pc_sd_checksum(byte[] p,int n);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_sd_render(int h,int[] src,[Out]int[] o);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_sd_call_length(int h,int[] src);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_sd_progress();
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern void pc_sd_cancel();
 // The mic (pc_capture.c): capture devices by index (-1 Windows' default); open starts the meter, record keeps a take.
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_mic_devices();
 [DllImport(D,CallingConvention=CallingConvention.Cdecl,CharSet=CharSet.Unicode)] public static extern void pc_mic_name(int i,StringBuilder name,int cap);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_mic_open(int index);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_mic_close();
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern void pc_mic_record(int on);
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_mic_open_now();
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern float pc_mic_level();
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_mic_length();
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_mic_full();
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_mic_error();
 [DllImport(D,CallingConvention=CallingConvention.Cdecl)] public static extern int pc_mic_copy([Out]float[] o,int from,int n);
 static byte[] Utf8z(string s){return Encoding.UTF8.GetBytes((s??"")+"\0");}
 static string Utf8(IntPtr p){if(p==IntPtr.Zero)return "";int n=0;while(Marshal.ReadByte(p,n)!=0)n++;var b=new byte[n];Marshal.Copy(p,b,0,n);return Encoding.UTF8.GetString(b);}
}
