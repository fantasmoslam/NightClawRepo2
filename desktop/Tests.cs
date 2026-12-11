// SPDX-License-Identifier: GPL-3.0-only
using System;using System.IO;using System.Linq;using System.Text;using System.Threading;
static class Tests {
 static void Check(bool ok,string message){if(!ok)throw new Exception(message);}
 static string Plan(){var s=new StringBuilder();for(int i=0;i<Engine.pc_plan_count();i++)for(int f=0;f<4;f++)s.Append(Engine.pc_plan_event(i,f)).Append(',');return s.ToString();}
 static float Render(int frames){float peak=0;var b=new float[256];while(frames>0){int n=Math.Min(128,frames);Engine.pc_render(b,n);for(int i=0;i<n*2;i++){Check(!float.IsNaN(b[i])&&!float.IsInfinity(b[i])&&Math.Abs(b[i])<=1.05f,"finite bounded audio");peak=Math.Max(peak,Math.Abs(b[i]));}frames-=n;}return peak;}
 // Long-session check: an offline render through the app's engine calls, a scene a minute
 // with the Conductor switched every ten minutes, MIDI-style notes with velocity and bend,
 // and a project save/load every ten minutes. Fails on non-finite or unbounded audio, a
 // scene falling silent, or memory/handle growth after warm-up.
 static int SoakCreature(){int h=Engine.pc_sd_new();if(h<0)return -1;try{Engine.SdStrSet(h,Designs.NameStr,0,"Soak creature");Engine.pc_sd_set(h,0,Designs.Source,Designs.SrcNoise);Engine.pc_sd_set(h,0,Designs.NoiseColor,2);Engine.pc_sd_set(h,0,Designs.Length,1500);Engine.pc_sd_set(h,-1,Designs.TakesField,2);
  int n=Engine.pc_sd_noise(2,1500,1);if(n<0)return -1;Engine.pc_sd_set(h,0,Designs.Out,Engine.pc_sd_length(n));int rc;var takes=Designs.Render(Engine.SdWrite(h),new[]{n,-1,-1,-1},out rc);Engine.pc_sd_audio_free(n);if(rc<=0)return -1;
  int id=Engine.DesRegister("Soak creature");if(id>=0)Designs.SetTakes(id,takes);return id;}finally{Engine.pc_sd_free(h);}}
 public static int Soak(string dir,int minutes){Directory.CreateDirectory(dir);var log=new StringBuilder();try{
  var proc=System.Diagnostics.Process.GetCurrentProcess();long mem0=0;int handles0=0;var clock=System.Diagnostics.Stopwatch.StartNew();
  Engine.pc_init();Engine.pc_master(2048);int frames=44100*60;var b=new float[256];double slowest=1e9;
  // designed creatures calling (a noise creature rendered here): the scene's creature and Creature 2 in every scene, Auto calls on
  int sid=SoakCreature();Check(sid>=0&&Engine.pc_des_takes(sid)==2,"the soak's designed creature rendered");int calls0=Engine.pc_des_calls(0),over0=Engine.pc_des_calls(1);
  for(int m=0;m<minutes;m++){
   if(m%10==0){Engine.pc_direction_set(0,(m/10)%2);var data=new byte[Engine.pc_save_size()];Check(Engine.pc_save(data,data.Length)==data.Length,"soak save");Check(Engine.pc_load(data,data.Length)==0,"soak load");}
   Engine.pc_scene(m%Engine.pc_scene_count());Engine.pc_des_slot_set(0,sid);Engine.pc_des_slot_set(1,sid);Engine.pc_set(Engine.pc_track_param(6,2),100);Engine.pc_tool_set(6,1);Engine.pc_play(1);float peak=0;long t0=clock.ElapsedMilliseconds;
   for(int f=0,k=0;f<frames;f+=128,k++){
    if(k%2000==700)Engine.pc_note_velocity(60+(k/2000)%12,40+(k*7)%88);
    if(k%2000==900)Engine.pc_bend(((k/2000)%5-2)*100);
    if(k%2000==1400){Engine.pc_note_velocity(60+(k/2000)%12,0);Engine.pc_bend(0);}
    Engine.pc_render(b,128);for(int i=0;i<256;i++){if(float.IsNaN(b[i])||float.IsInfinity(b[i])||Math.Abs(b[i])>1.05f)Check(false,"finite bounded audio at minute "+m);peak=Math.Max(peak,Math.Abs(b[i]));}}
   Check(peak>.0001,"scene "+m%Engine.pc_scene_count()+" audible at minute "+m);
   double rt=60000.0/Math.Max(1,clock.ElapsedMilliseconds-t0);slowest=Math.Min(slowest,rt);
   proc.Refresh();GC.Collect();if(m==2){mem0=proc.PrivateMemorySize64;handles0=proc.HandleCount;}
   if(m%10==9||m==minutes-1)log.AppendLine("minute "+(m+1)+" scene "+m%Engine.pc_scene_count()+" peak "+peak.ToString("0.000")+" realtime x"+rt.ToString("0")+" private "+(proc.PrivateMemorySize64>>10)+" KB handles "+proc.HandleCount);
  }
  Engine.pc_panic();proc.Refresh();
  if(minutes>3){Check(proc.PrivateMemorySize64-mem0<16L<<20,"memory grew "+((proc.PrivateMemorySize64-mem0)>>10)+" KB");Check(proc.HandleCount-handles0<32,"handles grew "+(proc.HandleCount-handles0));}
  Check(slowest>2,"render slower than twice real time");
  int dcalls=Engine.pc_des_calls(0)-calls0;Check(dcalls>0,"designed creatures called ("+dcalls+" calls in "+minutes+" minutes)");Check(Engine.pc_des_calls(1)==over0,"designed calls one at a time ("+(Engine.pc_des_calls(1)-over0)+" over another)");log.AppendLine("Designed calls: "+dcalls+".");
  log.AppendLine("PASS: "+minutes+" minutes rendered; slowest minute x"+slowest.ToString("0")+" real time.");File.WriteAllText(Path.Combine(dir,"soak.log"),log.ToString());return 0;
 }catch(Exception e){log.AppendLine("FAIL "+e);File.WriteAllText(Path.Combine(dir,"soak.log"),log.ToString());return 1;}}
 // ---- designed creatures (the SAURUS tab's Creatures, 5 December 2026): technical facts on generated signals only
 // (a 16-bit stereo 48 kHz WAV written here: two tone bursts on the left, the right silent). Every check runs; the
 // failures are listed together.
 internal static void TestWav(string path,int rate,int frames,Func<int,double> left){var b=new byte[44+frames*4];Action<int,string> tag=(at,t)=>Encoding.ASCII.GetBytes(t,0,4,b,at);Action<int,int> u32=(at,v)=>BitConverter.GetBytes(v).CopyTo(b,at);Action<int,int> u16=(at,v)=>BitConverter.GetBytes((short)v).CopyTo(b,at);
  tag(0,"RIFF");u32(4,36+frames*4);tag(8,"WAVE");tag(12,"fmt ");u32(16,16);u16(20,1);u16(22,2);u32(24,rate);u32(28,rate*4);u16(32,4);u16(34,16);tag(36,"data");u32(40,frames*4);
  for(int i=0;i<frames;i++)u16(44+4*i,(int)Math.Round(32767*Math.Max(-1,Math.Min(1,left(i)))));Directory.CreateDirectory(Path.GetDirectoryName(path));File.WriteAllBytes(path,b);}
 internal static double Burst(int i,int rate,double at){double t=(double)i/rate-at;if(t<0||t>0.3)return 0;double env=Math.Min(1,t/0.01)*Math.Exp(-t/0.08);double w=2*Math.PI*110*t;return 0.5*env*(Math.Sin(w)+0.5*Math.Sin(2*w)+0.25*Math.Sin(3*w))/1.75;}
 static float PeakOf(float[] x){float p=0;foreach(float v in x){if(float.IsNaN(v)||float.IsInfinity(v))return float.NaN;p=Math.Max(p,Math.Abs(v));}return p;}
 static float[] AudioOf(int h){var x=new float[Math.Max(0,Engine.pc_sd_length(h))];if(x.Length>0)Engine.pc_sd_copy(h,0,x,x.Length);return x;}
 static bool Same(float[] a,float[] b){if(a==null||b==null||a.Length!=b.Length)return false;for(int i=0;i<a.Length;i++)if(a[i]!=b[i])return false;return true;}
 static void DesignerChecks(StringBuilder log){var fails=new System.Collections.Generic.List<string>();Action<bool,string> ok=(c,m)=>{if(!c)fails.Add(m);};
  Check(Designs.Ensure()=="","the SAURUS folder made ("+Designs.Root+")");ok(Directory.Exists(Designs.LibraryDir)&&Directory.Exists(Designs.TakesDir)&&Directory.Exists(Designs.CreaturesDir),"Library, Takes and Creatures made");
  const int rate=48000,frames=72000;TestWav(Path.Combine(Designs.LibraryDir,"self-test bursts.wav"),rate,frames,i=>Burst(i,rate,0.1)+Burst(i,rate,0.8));
  ok(Designs.Files(Designs.SrcLibrary).Contains("Library/self-test bursts.wav"),"the Library lists the file ("+string.Join(", ",Designs.Files(Designs.SrcLibrary).ToArray())+")");
  // the importer: resampled to 44.1 kHz, a channel picked or both mixed, its loud events marked
  var left=Designs.Load("file|Library/self-test bursts.wav|1","");var right=Designs.Load("file|Library/self-test bursts.wav|2","");var mixed=Designs.Load("file|Library/self-test bursts.wav|0","");
  ok(left.Error==""&&right.Error==""&&mixed.Error=="","the file decoded ("+left.Error+right.Error+mixed.Error+")");
  float pl=left.Handle>=0?PeakOf(AudioOf(left.Handle)):0,pr=right.Handle>=0?PeakOf(AudioOf(right.Handle)):1,pm=mixed.Handle>=0?PeakOf(AudioOf(mixed.Handle)):0;
  ok(Math.Abs(left.Length-(int)(frames*44100L/rate))<=2,"resampled from 48 kHz to 44.1 kHz: "+left.Length+" samples for "+frames);
  ok(Math.Abs(pl-0.349f)<0.02f&&pr<1e-4f&&Math.Abs(pm/pl-0.5f)<0.02f,"the channels: left peak "+pl+", right "+pr+", mixed "+pm+" (half the left)");
  ok(left.Onsets.Length>=2&&Math.Abs(left.Onsets[0]-4410)<1323&&left.Onsets.Any(o=>Math.Abs(o-35280)<1323),"loud events marked at the bursts (0.1 s and 0.8 s): "+string.Join(", ",left.Onsets.Select(o=>o.ToString()).ToArray()));
  foreach(var a in new[]{right,mixed})if(a.Handle>=0)Engine.pc_sd_audio_free(a.Handle);
  // the SAURUS throat (nightclaw-throat.dll beside the engine) and noise as sources
  var throat=Designs.Load("throat|0|48|500|2000","");float tp=throat.Handle>=0?PeakOf(AudioOf(throat.Handle)):0;ok(throat.Error==""&&throat.Length>0&&throat.Length<=2000*44100/1000+1&&!float.IsNaN(tp)&&tp>1e-4f&&tp<=1f,"the SAURUS throat made a call ("+throat.Error+", "+throat.Length+" samples, peak "+tp+")");if(throat.Handle>=0)Engine.pc_sd_audio_free(throat.Handle);
  var noise=Designs.Load("noise|1|1000|1","");ok(noise.Error==""&&noise.Length==44100,"pink noise, 1 s ("+noise.Error+", "+noise.Length+")");if(noise.Handle>=0)Engine.pc_sd_audio_free(noise.Handle);
  // a design: made, its layer on the left channel, three takes rendered; the same settings render the same takes
  string name="Self-test creature";if(File.Exists(Designs.DesignPath(name)))File.Delete(Designs.DesignPath(name));Designs.Scan();
  ok(Designs.NewDesign(name)=="","a creature made");var e=Designs.Find(name);Check(e!=null&&e.Id>=0&&e.HasFile,"the creature registered");ok(e.State=="Not rendered","a new creature not rendered ("+e.State+")");
  int h=Engine.pc_sd_new();Check(h>=0&&Engine.SdParse(h,File.ReadAllText(Designs.DesignPath(name)))==0,"the creature's file read");
  Engine.pc_sd_set(h,0,Designs.Source,Designs.SrcLibrary);Engine.SdStrSet(h,Designs.FileStr,0,"Library/self-test bursts.wav");Engine.SdStrSet(h,Designs.SumStr,0,left.Sum);Engine.pc_sd_set(h,0,Designs.Channel,1);Engine.pc_sd_set(h,0,Designs.In,0);Engine.pc_sd_set(h,0,Designs.Out,left.Length);
  Engine.pc_sd_set(h,-1,Designs.TakesField,3);Engine.pc_sd_set(h,-1,Designs.Variation,25);string text=Engine.SdWrite(h),key=Designs.KeyOf(text);
  int rc,rc2;var takes=Designs.Render(text,new[]{left.Handle,-1,-1,-1},out rc);var again=Designs.Render(text,new[]{left.Handle,-1,-1,-1},out rc2);
  ok(rc==3&&takes.Length==3,"three takes rendered (rc "+rc+")");
  if(takes.Length==3){for(int t=0;t<3;t++){float p=PeakOf(takes[t]);ok(takes[t].Length>0&&!float.IsNaN(p)&&p<=1.0f&&p>1e-3f,"take "+(t+1)+" finite, within full scale, not silent (peak "+p+", "+takes[t].Length+" samples)");}
   ok(again.Length==3&&Same(takes[0],again[0])&&Same(takes[1],again[1])&&Same(takes[2],again[2]),"the same settings render the same takes");ok(!Same(takes[0],takes[1]),"Variation 25: take 2 differs from take 1");}
  // saved and cached; a fresh scan uses the cache (no render); an edit shows Changed
  Designs.SaveDesign(e,text);Designs.SaveCache(e,key,takes);Designs.SetTakes(e.Id,takes);ok(Engine.pc_des_takes(e.Id)==3&&e.State=="","the takes given to the engine ("+Engine.pc_des_takes(e.Id)+", "+e.State+")");
  Engine.pc_des_clear(e.Id);ok(e.State=="Not rendered","cleared");Designs.Scan();e=Designs.Find(name);
  ok(e!=null&&Engine.pc_des_takes(e.Id)==3&&e.State==""&&e.CachedKey==key,"the cache reused by a fresh scan, no render ("+(e==null?"gone":Engine.pc_des_takes(e.Id)+" takes, "+e.State)+")");
  if(takes.Length==3)ok(Same(Designs.ReadWav(Path.Combine(Designs.CreaturesDir,"Renders",name,"take 1.wav")),takes[0])&&Engine.pc_des_take_length(e.Id,0)==takes[0].Length,"the cached take 1 is the render, sample for sample");
  Engine.pc_sd_set(h,-1,Designs.TakesField,4);Designs.SaveDesign(e,Engine.SdWrite(h));ok(e.State=="Changed","an edit after the render shows Changed ("+e.State+")");Designs.SaveDesign(e,text);ok(e.State=="","the design as rendered again");Engine.pc_sd_free(h);
  if(left.Handle>=0)Engine.pc_sd_audio_free(left.Handle);
  // in a scene: the scene's creature designed, Auto calls on: it calls, one at a time, the audio bounded; saved by name
  Engine.pc_init();Engine.pc_master(2048);Engine.pc_scene(0);Engine.pc_cast_clear();Engine.pc_answers_set(0);Engine.pc_set(Engine.pc_track_param(6,0),100);Engine.pc_set(Engine.pc_track_param(6,2),100);Engine.pc_tool_set(6,1);
  Engine.pc_des_slot_set(0,e.Id);Engine.pc_des_slot_set(1,e.Id);ok(Engine.pc_des_slot_get(0)==e.Id&&Engine.pc_des_slot_get(1)==e.Id,"the slots hold the designed creature");
  int c0=Engine.pc_des_calls(0),o0=Engine.pc_des_calls(1);Engine.pc_play(1);float sp=Render(44100*90);Engine.pc_play(0);
  ok(Engine.pc_des_calls(0)-c0>=2,"the designed creature called in 90 s ("+(Engine.pc_des_calls(0)-c0)+" calls)");ok(Engine.pc_des_calls(1)==o0,"calls one at a time ("+(Engine.pc_des_calls(1)-o0)+" over another)");ok(sp>1e-4f,"the scene audible");
  var data=new byte[Engine.pc_save_size()];ok(Engine.pc_save(data,data.Length)==data.Length&&data[4]==17,"saved as v17");Engine.pc_init();ok(Engine.pc_load(data,data.Length)==0&&Engine.pc_des_slot_get(0)==e.Id&&Engine.pc_des_slot_get(1)==e.Id,"the designed slots kept by name");
  // Audition: take 1 on its own through the master level, the transport stopped, ending by itself
  Engine.pc_init();Engine.pc_master(2048);Render(4410);Engine.pc_des_audition(e.Id,0);ok(Engine.pc_des_auditioning()==e.Id,"Audition started");float ap=Render(44100/2);
  if(takes.Length==3){float want=PeakOf(takes[0])*2048f/4096f;ok(Math.Abs(ap-want)<=0.05f*want,"Audition plays take 1 at the master level (peak "+ap+", the take's x 0.5 "+want+")");
   Render(takes[0].Length);ok(Engine.pc_des_auditioning()==-1,"Audition ended with its take");}
  Engine.pc_des_audition(e.Id,0);Engine.pc_des_audition(-1,0);ok(Engine.pc_des_auditioning()==-1,"Audition stopped");
  // the mic: listed; with none, opening fails cleanly
  int mics=Engine.pc_mic_devices();log.AppendLine("Mic inputs: "+mics);if(mics==0){int r=Engine.pc_mic_open(-1);ok(r!=0&&Engine.pc_mic_open_now()==0,"no mic: opening fails cleanly ("+r+")");Engine.pc_mic_close();}
  Engine.pc_init();
  if(fails.Count>0)throw new Exception("designed creatures: "+fails.Count+" failed: "+string.Join("; ",fails.ToArray()));
  log.AppendLine("PASS: designed creatures: the folder, a generated 48 kHz WAV imported (resampled, channels, loud events), three takes rendered the same twice, cached and reused, Changed after an edit, calling in a scene one at a time, kept by name, Audition, the mic list.");}
 public static int Run(string dir){Directory.CreateDirectory(dir);var log=new StringBuilder();try{
  Engine.pc_init();Check(Engine.pc_scene_count()==42,"42 scenes (the 20 factory scenes, the ten with palettes and the twelve western)");Check(Engine.pc_playing()==0,"silent transport on startup");
  for(int i=0;i<Engine.pc_scene_count();i++){Engine.pc_scene(i);Engine.pc_play(1);float p=Render(44100*3);Check(p>.0001,"scene audible "+i);Engine.pc_play(0);log.AppendLine("scene "+i+" "+Engine.SceneName(i)+" peak "+p);}
  Engine.pc_scene(2);Engine.pc_planner_set(0,1);Engine.pc_planner_set(5,12345);string a=Plan();Engine.pc_planner_set(5,12345);Check(a==Plan(),"reproducible lookahead");
  Check(Engine.pc_plan_count()>30,"nonempty developed plan");int prior=-1;
  for(int i=0;i<Engine.pc_plan_count();i++){int tick=Engine.pc_plan_event(i,0);Check(tick>prior&&tick<512,"ordered plan");prior=tick;Check(Engine.pc_plan_event(i,2)>=0&&Engine.pc_plan_event(i,2)<=6,"diatonic notes");}
  int last=Engine.pc_plan_count()-1;Check(Engine.pc_plan_event(last,0)==500&&Engine.pc_plan_event(last,2)==0,"tonic resolution");
  Engine.pc_planner_set(0,0);Engine.pc_play(1);for(int g=0;g<4000&&Engine.pc_sixteenth()%16!=5;g++)Render(128);Check(Engine.pc_sixteenth()%16==5,"reached mid-bar");
  Engine.pc_planner_set(0,1);for(int g=0;g<4000&&Engine.pc_tick()==0;g++)Render(128);int entry=Engine.pc_sixteenth()%16;Check(Engine.pc_tick()>0&&entry<=1,"planner enabled mid-bar waits for the next bar line (entered at sixteenth "+entry+")");
  Engine.pc_play(1);Check(Render(44100*15)>.001,"expanded composer audible");
  Engine.pc_set(Engine.pc_global_id(0),160);int cycle=Engine.pc_cycle();Render(44100*52);Check(Engine.pc_cycle()>cycle,"full 32-bar form completes and develops another plan");
  Engine.pc_note(60,1);Render(4410);Engine.pc_note(60,0);Engine.pc_play(0);Render(4410);
  Engine.pc_envelope_set(2,0,100);Engine.pc_envelope_set(2,3,95);
  var data=new byte[Engine.pc_save_size()];Check(Engine.pc_save(data,data.Length)==data.Length,"save snapshot");
  File.WriteAllBytes(Path.Combine(dir,"test-project.nightclaw"),data);
  Engine.pc_init();Check(Engine.pc_load(data,data.Length)==0,"load project");Check(Engine.pc_envelope_get(2,0)==100,"ADSR persisted");Check(Engine.pc_planner_get(5)==12345,"seed persisted");Check(Engine.pc_planner_get(0)==1,"planner mode persisted");
  byte[] bad=(byte[])data.Clone();bad[bad.Length-4]^=1;Check(Engine.pc_load(bad,bad.Length)!=0,"corrupt file rejected");Check(Engine.pc_envelope_get(2,0)==100,"failed load leaves current project intact");
  byte[] mislabeled=(byte[])data.Clone();mislabeled[4]=2;Check(Engine.pc_load(mislabeled,mislabeled.Length)!=0,"version-3-sized file labeled version 2 rejected");Check(Engine.pc_envelope_get(2,0)==100,"rejected version label leaves current project intact");
  Engine.pc_direction_set(0,1);Check(Engine.pc_planner_get(0)==0,"conductor restores original Lead generator");
  Engine.pc_direction_set(1,93);Engine.pc_direction_set(2,77);Engine.pc_direction_set(3,123456);
  data=new byte[Engine.pc_save_size()];Check(Engine.pc_save(data,data.Length)==data.Length,"save conductor");
  Engine.pc_init();Check(Engine.pc_load(data,data.Length)==0,"load conductor");
  Check(Engine.pc_direction_get(0)==1&&Engine.pc_direction_get(1)==93&&Engine.pc_direction_get(2)==77&&Engine.pc_direction_get(3)==123456,"direction persisted");
  Engine.pc_bank_set(0,75);Engine.pc_bank_set(1,40);Engine.pc_bank_set(2,60);Engine.pc_bank_set(3,25);data=new byte[Engine.pc_save_size()];Check(Engine.pc_save(data,data.Length)==data.Length,"save bank");
  Engine.pc_init();for(int p=0;p<4;p++)Check(Engine.pc_bank_get(p)==0,"a new project's phrase bank "+p+" is off");Check(Engine.pc_load(data,data.Length)==0&&Engine.pc_bank_get(0)==75&&Engine.pc_bank_get(1)==40&&Engine.pc_bank_get(2)==60&&Engine.pc_bank_get(3)==25,"every part's phrase bank persisted");
  Check(Engine.pc_prog_get()==0,"the Chord bank Off after a v17 load");Engine.pc_prog_set(40);data=new byte[Engine.pc_save_size()];Check(Engine.pc_save(data,data.Length)==data.Length&&data[4]==18,"save the Chord bank (version 18)");Engine.pc_init();Check(Engine.pc_prog_get()==0,"a new project's Chord bank is Off");Check(Engine.pc_load(data,data.Length)==0&&Engine.pc_prog_get()==40&&Engine.pc_prog_stat(0)==40,"the Chord bank persisted");Engine.pc_prog_set(0);
  {int forms=0;bool[] seen=new bool[7];for(int bar=0;bar<64*200;bar+=4){int f=Engine.pc_direction_where(bar,1);if(f>=0&&f<7&&!seen[f]){seen[f]=true;forms++;}Check(Engine.pc_direction_where(bar,0)>=0&&Engine.pc_direction_where(bar,0)<8&&bar>=Engine.pc_direction_where(bar,4)&&bar<Engine.pc_direction_where(bar,4)+4*Engine.pc_direction_where(bar,3),"bar "+bar+" in its form");}Check(forms==7&&Engine.FormName(0)=="Journey","the seven Conductor forms reached through the DLL");}
  for(int p=1;p<4;p++)Engine.pc_bank_set(p,0);
  Check(Engine.pc_bank_own(-1)>0,"the scenes' own phrase families are built into the engine ("+Engine.pc_bank_own(-1)+")");
  for(int i=0;i<Engine.pc_scene_count();i++)Check(Engine.pc_bank_own(i)>0,"scene "+i+" has phrase families of its own");
  Engine.pc_bank_set(0,100);int banked=0;
  for(int i=0;i<Engine.pc_scene_count();i++){Engine.pc_scene(i);Engine.pc_play(1);Check(Render(44100*3)>.0001,"directed scene audible "+i);banked+=Engine.pc_bank_stat(1);Engine.pc_play(0);}
  Check(banked>0,"the Lead takes ideas from the phrase bank");Engine.pc_bank_set(0,0);
  log.AppendLine("PASS: conductor and Lead bank persisted; all "+Engine.pc_scene_count()+" directed scenes finite, bounded and audible with the bank on ("+banked+" bank ideas).");
  // Every part's bank on: each scene twenty seconds (a window the Conductor gives a sequence comes by then).
  int[] taken=new int[4];for(int p=0;p<4;p++)Engine.pc_bank_set(p,100);
  for(int i=0;i<Engine.pc_scene_count();i++){Engine.pc_scene(i);Engine.pc_play(1);Check(Render(44100*20)>.0001,"every bank on: scene audible "+i);for(int p=1;p<4;p++)taken[p]+=Engine.pc_bank_stat(20+p);taken[0]+=Engine.pc_bank_stat(20);Engine.pc_play(0);}
  Check(taken[1]+taken[2]>0,"the sequences play phrases from their banks");Check(taken[3]>0,"the Skin drums play phrases from their bank");
  for(int p=0;p<4;p++)Engine.pc_bank_set(p,0);
  log.AppendLine("PASS: every part's phrase bank persisted; all "+Engine.pc_scene_count()+" scenes finite, bounded and audible with every bank on (bass "+taken[1]+", accompaniment "+taken[2]+", drums "+taken[3]+" phrases; the Lead's answers "+taken[0]+").");
  // The creature cast: a new project has each scene's own and Answers 40; a project keeps a scene's choice and Answers;
  // Return to classic's clear empties every scene.
  Engine.pc_init();Check(Engine.pc_answers_get()==40&&Engine.pc_cast_get(1)>=0,"a new project's cast");Engine.pc_scene(4);Engine.pc_cast_set(1,Engine.pc_creature_count()-1);Engine.pc_cast_set(2,-1);Engine.pc_answers_set(65);data=new byte[Engine.pc_save_size()];Check(Engine.pc_save(data,data.Length)==data.Length,"save cast");
  Engine.pc_init();Check(Engine.pc_load(data,data.Length)==0&&Engine.pc_scene_current()==4&&Engine.pc_cast_get(1)==Engine.pc_creature_count()-1&&Engine.pc_cast_get(2)==-1&&Engine.pc_answers_get()==65,"the cast persisted");
  for(int k=0;k<Engine.pc_creature_count();k++)Check(!string.IsNullOrEmpty(Engine.CreatureName(k))&&Engine.CreatureName(k).Length<=9,"creature name "+k);Check(Engine.pc_creature_count()==43&&Engine.CreatureName(42)=="Big Rex","43 creatures: Classic's 20, Layered SAURUS 2's 22, then Big Rex");
  Engine.pc_cast_clear();Check(Engine.pc_cast_get(1)==-1&&Engine.pc_cast_get(2)==-1&&Engine.pc_answers_get()==0,"Return to classic clears the cast");Engine.pc_scene(0);Check(Engine.pc_cast_get(1)==-1,"Return to classic clears every scene's cast");
  log.AppendLine("PASS: the creature cast persisted per scene, Answers per project; Return to classic clears them.");
  // Each scene's beat its own, any of the 38, kept with the project (v16, 9 December 2026: all 42, the western twelve too).
  {Engine.pc_init();Engine.pc_scene(36);int own36=Engine.pc_beat();int[] sc={5,25,35,41};int[] bt={2,20,30,Engine.pc_beat_count()-1};for(int k=0;k<sc.Length;k++){Engine.pc_scene(sc[k]);Engine.pc_beat_set(bt[k]);}Engine.pc_scene(2);data=new byte[Engine.pc_save_size()];Check(Engine.pc_save(data,data.Length)==data.Length&&data[4]==17,"save beats (version 17)");
   Engine.pc_init();Check(Engine.pc_load(data,data.Length)==0,"load beats");for(int k=0;k<sc.Length;k++){Engine.pc_scene(sc[k]);Check(Engine.pc_beat()==bt[k],"scene "+(sc[k]+1)+"'s beat persisted");}Engine.pc_scene(36);Check(Engine.pc_beat()==own36,"a western scene left alone keeps its own beat");
   log.AppendLine("PASS: every scene's beat kept with the project (version 17), the western scenes' and the PC beats too.");}
  // SAURUS's controls: the voice's own in a new project; a project keeps each scene's (v9 and on), the scene's creature's with
  // the Drone's; Reset scene brings the voice's own back.
  {Engine.pc_init();int dv=Engine.pc_voice_param(0);Engine.pc_scene(5);Engine.pc_set(dv,Engine.pc_max(dv)-1);   /* (the Sauropod, before the Drone's Surge) */Check(Engine.pc_saurus_active(0)!=0&&Engine.pc_saurus_custom(0,1)==0&&Engine.pc_saurus_get(0,0)==14,"Sauropod's own SAURUS controls");Engine.pc_saurus_set(0,1,20);Engine.pc_saurus_set(0,12,-30);Engine.pc_saurus_set(4,6,9);data=new byte[Engine.pc_save_size()];Check(Engine.pc_save(data,data.Length)==data.Length&&data[4]==17,"save SAURUS");
   Engine.pc_init();Check(Engine.pc_load(data,data.Length)==0&&Engine.pc_scene_current()==5&&Engine.pc_saurus_get(0,1)==20&&Engine.pc_saurus_get(0,12)==-30&&Engine.pc_saurus_get(4,6)==9&&Engine.pc_saurus_custom(5,6)==0,"SAURUS persisted");Engine.pc_scene(6);Check(Engine.pc_saurus_custom(0,1)==0,"SAURUS kept per scene");Engine.pc_scene(5);Engine.pc_tool_action(4);Check(Engine.pc_saurus_custom(0,1)==0,"Reset scene did not bring the voice's own SAURUS controls back");Check(Engine.SaurusText(0,0,14)=="TUNED"&&Engine.SaurusText(0,10,5)=="1/4","SAURUS value text");
   log.AppendLine("PASS: SAURUS's controls: the voice's own, kept per scene in the project (the creatures' too), back to the voice's own on Reset scene.");}
  // The instruments modelled on recordings (the last voices of the Drone, Sequence, Lead and Sequence 2 lists; on the
  // Drone and the Lead, the dinosaur voice after them): each track on its last three plays audibly, finite and bounded,
  // and a project keeps the choice.
  Engine.pc_direction_set(0,0);Engine.pc_scene(2);
  for(int tr=0;tr<4;tr++){int p=Engine.pc_voice_param(tr),top=Engine.pc_max(p)-1;   /* (each melodic track's list ends in its Surge) */for(int v=top;v>top-3;v--){Engine.pc_set(p,v);Engine.pc_play(1);if(tr==2){Engine.pc_note(57,1);}Check(Render(44100*3)>.0001,"last voices audible: "+Engine.ValueText(p,v));if(tr==2)Engine.pc_note(57,0);Engine.pc_play(0);Render(4410);}
   var md=new byte[Engine.pc_save_size()];Check(Engine.pc_save(md,md.Length)==md.Length,"save a last voice");Engine.pc_set(p,0);Check(Engine.pc_load(md,md.Length)==0&&Engine.pc_get(p)==top-2,"last voice persisted: "+Engine.ValueText(p,top-2));Engine.pc_set(p,0);}
  log.AppendLine("PASS: the modelled instruments and the dinosaur voices play on the Drone, Sequence, Lead and Sequence 2 and are saved.");
  // Each melodic track's plugin slot on Windows (vst_host.c through the DLL; slot t is track t's, the Lead's slot 2): the
  // self-test's own instrument from qa\ beside the exe (build-engine.sh builds it) plays on the Lead, keeps its patch and
  // settings in a project, and a missing one keeps its slot; skipped, and said so, when the build has no qa folder.
  {string ts=Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"qa","NightClaw Test Synth.vst3");int lp=Engine.pc_voice_param(2);
   Check(Engine.pc_plug_slots()==4,"a plugin slot for each melodic track");
   for(int t=0;t<4;t++)Check(Engine.pc_plug_voice(t)==Engine.pc_max(Engine.pc_voice_param(t))&&Engine.pc_plug_param(t)==Engine.pc_voice_param(t),"track "+t+"'s Surge last on its list");
   Check(Engine.PlugLoad(1,Path.Combine(dir,"no such plugin.vst3"))!=0&&Engine.pc_plug_status(1)==2&&Engine.PlugError(1).Length>0,"a missing plugin says why");Engine.pc_plug_clear(1);Check(Engine.pc_plug_status(1)==0,"cleared slot empty");
   if(Directory.Exists(ts)){
    Check(Engine.PlugLoad(2,ts)==0&&Engine.pc_plug_status(2)==1&&Engine.PlugName(2)=="NightClaw Test Synth"&&Engine.pc_plug_has_bend(2)!=0,"test plugin loads: "+Engine.PlugError(2));
    Engine.pc_set(lp,Engine.pc_plug_voice(2));Check(Engine.ValueText(lp,Engine.pc_plug_voice(2)).IndexOf("NightClaw",StringComparison.OrdinalIgnoreCase)>=0,"the Lead names the plugin: "+Engine.ValueText(lp,Engine.pc_plug_voice(2)));
    Engine.pc_play(1);Engine.pc_note(57,1);float on=Render(44100);Engine.pc_note(57,0);Engine.pc_play(0);Render(4410);Check(on>.001f,"the plugin plays on the Lead ("+on+")");   /* (letting go, tails and every control: test_plugins.c) */
    Engine.pc_plug_gain_set(2,-6);Engine.pc_plug_bend_set(2,12);
    var pd=new byte[Engine.pc_save_size()];Check(Engine.pc_save(pd,pd.Length)==pd.Length&&pd[4]==17,"save with a plugin");Engine.pc_plug_clear(2);Engine.pc_set(lp,0);
    Check(Engine.pc_load(pd,pd.Length)==0&&Engine.pc_plug_status(2)==1&&Engine.pc_get(lp)==Engine.pc_plug_voice(2)&&Engine.pc_plug_gain_get(2)==-6&&Engine.pc_plug_bend_get(2)==12,"the plugin and its settings persisted");
    Engine.pc_plug_clear(2);Engine.pc_set(lp,0);log.AppendLine("PASS: a VST3 instrument on the Lead's slot: loads, plays, saved with its settings; a missing one says why.");}
   else log.AppendLine("No qa\\NightClaw Test Synth.vst3 beside the exe: the plugin playback test skipped (the slots and a missing plugin checked).");}
  // Surge XT as the engine on Windows (when the build ships it, Surge\ beside the exe): it starts on all four melodic
  // tracks, each plays it, a factory patch loads by its file and is named, NightClaw's skin is Surge's default; then
  // the engine is set back to the tracks' own voices for the tests after
  {string sp=Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"Surge","Surge XT.vst3");
   if(Directory.Exists(sp)){Engine.pc_init();
    Check(Engine.SurgeStart(sp)==0&&Engine.pc_surge_engine()!=0,"Surge starts on every melodic track: "+Engine.PlugError(0));
    for(int t=0;t<4;t++){Check(Engine.pc_plug_status(t)==1&&Engine.PlugName(t)=="Surge XT","track "+t+" on Surge XT ("+Engine.PlugName(t)+")");Check(Engine.pc_plug_mapped(t)!=0,"track "+t+"'s knobs are its Surge's");}
    {int tone=Engine.pc_track_param(2,1);string tx=Engine.ValueText(tone,Engine.pc_get(tone));Check(tx.EndsWith("Hz"),"the Lead's Tone reads Surge's cutoff ("+tx+")");   /* (step 2: the knobs Surge's own controls) */
     Engine.pc_plug_bend_set(2,30);Check(Engine.pc_plug_bend_get(2)==24,"Surge's bend range at most 24 ("+Engine.pc_plug_bend_get(2)+")");Engine.pc_plug_bend_set(2,2);}
    string tolk=Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"Surge","SurgeXTData","patches_factory","Leads","Tolk.fxp");
    Check(Engine.PlugPreset(2,tolk)==0&&Engine.PlugPatch(2)=="Tolk","a factory patch on the Lead: "+Engine.PlugPatch(2));
    {string dy=Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"Surge","SurgeXTUserData","Patches","Dylan");int nd=Directory.Exists(dy)?Directory.GetFiles(dy,"*.fxp").Length:0;   /* (Dylan's presets, shipped: the User category) */
     Check(nd==15,"Dylan's 15 presets beside Surge ("+nd+")");
     Check(nd>0&&Engine.PlugPreset(0,Path.Combine(dy,"Ocean Floor Pad.fxp"))==0&&Engine.PlugPatch(0)=="Ocean Floor Pad","one of Dylan's presets on the Drone: "+Engine.PlugPatch(0));}
    {for(int t=0;t<4;t++)Check(Engine.pc_plug_trim(t)>-998,"track "+t+"'s patch level measured ("+Engine.pc_plug_trim(t)+")");   /* (22 November 2026: the patches' levels evened) */
     double tr=Engine.pc_plug_trim(0);Check(Engine.pc_plug_level_on()==1,"levels evened by default");
     Engine.pc_plug_level_on_set(0);var lvd=new byte[Engine.pc_save_size()];Check(Engine.pc_save(lvd,lvd.Length)==lvd.Length&&lvd[4]==17,"save with the levels switched off");
     Engine.pc_plug_level_on_set(1);Check(Engine.pc_load(lvd,lvd.Length)==0&&Engine.pc_plug_level_on()==0&&Math.Abs(Engine.pc_plug_trim(0)-tr)<0.05,"the levels' switch and the Drone's trim kept ("+Engine.pc_plug_trim(0)+", was "+tr+")");
     Check(Engine.pc_plug_octave_get(3)==1&&Engine.pc_plug_octave_get(0)==0&&Engine.pc_plug_octave_get(2)==0,"Sequence 2 an octave up, the others as written ("+Engine.pc_plug_octave_get(3)+")");   /* (25 November 2026: each track's octave) */
     Engine.pc_plug_octave_set(3,-1);var ocd=new byte[Engine.pc_save_size()];Check(Engine.pc_save(ocd,ocd.Length)==ocd.Length&&ocd[4]==17,"save with Sequence 2 at -1");
     Engine.pc_plug_octave_set(3,2);Check(Engine.pc_load(ocd,ocd.Length)==0&&Engine.pc_plug_octave_get(3)==-1&&Engine.pc_plug_trim(3)>-998,"Sequence 2's octave kept ("+Engine.pc_plug_octave_get(3)+")");Engine.pc_plug_octave_set(3,1);
     Engine.pc_plug_level_on_set(1);Engine.SurgeStart(sp);}
    Engine.pc_play(1);Engine.pc_note(57,1);float on=Render(44100*2);Engine.pc_note(57,0);Engine.pc_play(0);Render(44100);Check(on>.001f,"Surge plays on the Lead ("+on+")");
    string ud=Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"Surge","SurgeXTUserData","SurgeXTUserDefaults.xml");
    Check(File.Exists(ud)&&File.ReadAllText(ud).Contains("NightClaw.surge-skin")&&Directory.Exists(Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"Surge","SurgeXTData","skins","NightClaw.surge-skin")),"NightClaw's skin is Surge's default");
    // step 3: Surge XT Effects as the shared space (its four buses, each control read back as Surge writes it), heard
    {string fx=Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"Surge","Surge XT Effects.vst3");
     Check(Directory.Exists(fx),"Surge XT Effects ships beside Surge");
     if(Directory.Exists(fx)){Check(Engine.SpaceStart(fx)==0&&Engine.pc_space_surge()!=0,"the space is Surge XT Effects: "+Engine.SpaceError());
      Check(Engine.SpaceText(0,1).EndsWith("s")&&Engine.SpaceText(1,2).EndsWith("s")&&Engine.SpaceText(2,0)=="Granularizer"&&Engine.SpaceText(3,4)=="6 stages","the buses are Delay, Reverb 2, Nimbus and Phaser ("+Engine.SpaceText(0,1)+", "+Engine.SpaceText(1,2)+", "+Engine.SpaceText(2,0)+", "+Engine.SpaceText(3,4)+")");
      for(int p=0;p<Engine.pc_param_count();p++)if(Engine.ParamName(p)=="Reverb")Engine.pc_set(p,70);Engine.pc_play(1);Engine.pc_note(57,1);Render(44100*2);double rv=Engine.pc_space_rms(1);Engine.pc_note(57,0);Engine.pc_play(0);Render(44100);
      Check(rv>1e-5,"Surge's reverb heard ("+rv+")");
      Engine.pc_space_stop();Check(Engine.pc_space_surge()==0,"the space back to NightClaw's own");}}
    Engine.pc_surge_stop();for(int t=0;t<4;t++)Engine.pc_plug_clear(t);Engine.pc_init();Render(256);
    log.AppendLine("PASS: Surge XT beside the exe: on every melodic track, a factory patch by its file, it plays, NightClaw's skin its default; Surge XT Effects the space, heard.");}
   else log.AppendLine("No Surge beside the exe: the Surge engine test skipped.");}
  DesignerChecks(log);
  Engine.pc_master(0);int hr=Engine.pc_audio_start(-1);log.AppendLine("WASAPI default output "+hr.ToString("X8"));
  if(hr==0){Engine.pc_play(1);Thread.Sleep(350);Check(Engine.pc_audio_error()==0,"WASAPI streaming");Check(Engine.pc_audio_stop()==0,"WASAPI stop");Engine.pc_play(0);}
  else{Engine.pc_audio_stop();log.AppendLine("No output device available: live audio test skipped.");}
  Check(MidiTests.Run(dir)==0,"MIDI regression checks (see midi-tests.log)");
  log.AppendLine("PASS: native Windows engine, twenty scenes, lookahead, manual notes, ADSR, save/load/corruption, audio lifecycle.");
  File.WriteAllText(Path.Combine(dir,"self-test.log"),log.ToString());return 0;
 }catch(Exception e){log.AppendLine("FAIL "+e);File.WriteAllText(Path.Combine(dir,"self-test.log"),log.ToString());return 1;}}
}
