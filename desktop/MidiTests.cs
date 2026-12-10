// SPDX-License-Identifier: GPL-3.0-only
using System;using System.Collections.Generic;using System.IO;using System.Reflection;using System.Runtime.InteropServices;using System.Text;
static class MidiTests {
 static void Check(bool value,string why){if(!value)throw new Exception(why);}
 static uint M(int status,int a,int b){return (uint)(status|a<<8|b<<16);}
 static void Render(int frames){var data=new float[256];while(frames>0){int n=Math.Min(128,frames);Engine.pc_render(data,n);foreach(float v in data)Check(!float.IsNaN(v)&&!float.IsInfinity(v)&&Math.Abs(v)<=1.05,"finite MIDI audio");frames-=n;}}
 public static int Run(string dir){var log=new StringBuilder();try{
  var events=new List<string>();var r=new MidiRouter();r.Note=(n,on)=>events.Add((on?"+":"-")+n);
  r.Packet(M(0x90,60,100));r.Packet(M(0x90,64,100));r.Packet(M(0x80,64,0));r.Packet(M(0x90,60,0));
  Check(string.Join(",",events.ToArray())=="+60,-60,+64,-64,+60,-60","last-note priority and fallback");
  events.Clear();r.Packet(M(0x90,60,100));r.Packet(M(0x90,60,100));Check(events.Count==3,"same-note retrigger");r.Reset();
  events.Clear();r.Packet(M(0x90,60,100));r.Packet(M(0xb0,64,127));r.Packet(M(0x80,60,0));Check(r.ActiveNote==60&&events.Count==1,"sustain held");r.Packet(M(0xb0,64,0));Check(r.ActiveNote==-1&&events.Count==2,"pedal release");
  events.Clear();r.Packet(M(0x90,60,100));r.Packet(M(0x91,60,100));int count=events.Count;r.Packet(M(0x80,60,0));Check(events.Count==count&&r.ActiveNote==60,"channel-aware same-pitch release");r.Packet(M(0x81,60,0));Check(r.ActiveNote==-1,"second channel release");
  r.Packet(M(0x90,60,100));r.Packet(M(0xb0,64,127));r.Packet(M(0x80,60,0));r.Packet(M(0x91,64,100));r.Packet(M(0x81,64,0));Check(r.ActiveNote==60,"channel-specific sustain");r.Packet(M(0xb0,121,0));Check(r.ActiveNote==-1,"reset controllers releases pedal");
  r.Packet(M(0x90,60,100));r.Packet(M(0xb0,64,127));r.Packet(M(0xb0,123,0));Check(r.ActiveNote==60,"all notes off honors sustain");r.Packet(M(0xb0,120,0));Check(r.ActiveNote==-1,"all sound off clears keyboard ownership");
  r.Channel=1;r.Packet(M(0x90,62,100));Check(r.ActiveNote==-1,"channel filter");r.Packet(M(0x91,64,100));Check(r.ActiveNote==64,"selected channel accepted");r.Channel=-1;Check(r.ActiveNote==-1,"filter change releases old notes");
  int creatures=0;r.Creature=n=>creatures++;r.CreaturePads=true;for(int i=48;i<56;i++){r.Packet(M(0x99,i,100));r.Packet(M(0x89,i,0));}Check(creatures==8&&r.ActiveNote==-1,"eight creature pads do not claim Lead");r.Packet(M(0x90,48,100));Check(r.ActiveNote==48,"keyboard remains melodic");r.Reset();
  r.Packet(M(0x90,60,100));r.Packet(0xff);Check(r.ActiveNote==-1,"system reset releases keys");
  int controls=0;r.Control=(ch,cc,v)=>controls++;r.Packet(M(0xb0,21,127));r.Packet(M(0xb0,64,127));r.Packet(0xf8);Check(controls==1,"reserved and realtime messages not learned");r.Reset();
  r.Reset();r.Channel=-1;r.Packet(M(0x90,60,90));Check(r.ActiveVelocity==90,"velocity kept");r.Packet(M(0x90,64,30));Check(r.ActiveVelocity==30,"newest key's velocity");r.Packet(M(0x80,64,0));Check(r.ActiveNote==60&&r.ActiveVelocity==90,"fallback keeps its own velocity");r.Reset();Check(r.ActiveVelocity==0,"no velocity at rest");
  int bend=99,bends=0;r.Bend=(ch,v)=>{bend=v;bends++;};r.Packet(M(0xe0,0,64));Check(bend==0,"bend centre");r.Packet(M(0xe0,127,127));Check(bend==8191,"bend top");r.Packet(M(0xe0,0,0));Check(bend==-8192,"bend bottom");
  r.Channel=2;r.Packet(M(0xe0,0,100));Check(bend==-8192&&bends==3,"bend follows channel filter");r.Channel=-1;
  var pressed=new List<string>();r.Button=(ch,n,v)=>{if(n!=40)return false;pressed.Add(ch+":"+n+":"+v);return true;};events.Clear();
  r.Packet(M(0x99,40,110));Check(pressed.Count==1&&pressed[0]=="9:40:110"&&r.ActiveNote==-1&&events.Count==0,"learned pad does not play Lead");
  r.Packet(M(0x90,60,100));r.Packet(M(0x89,40,0));Check(r.ActiveNote==60,"pad release leaves the held key");r.Packet(M(0x90,61,100));r.Packet(M(0x80,61,0));Check(r.ActiveNote==60,"other notes still play");r.Button=null;r.Bend=null;r.Reset();
  var acts=new MidiBindings();acts.Assign(16,9,40,1);acts.Assign(17,0,30);acts.Assign(0,0,21);Check(acts.FindNote(9,40)==16&&acts.Find(9,40)==-1&&acts.Find(0,30)==17,"note and CC bindings kept apart");
  bool rejected=false;try{acts.Assign(3,0,41,1);}catch(InvalidDataException){rejected=true;}Check(rejected,"notes only learn actions");
  var acopy=new MidiBindings();acopy.Import(acts.Export());Check(acopy.FindNote(9,40)==16&&acopy.Find(0,30)==17&&acopy.Find(0,21)==0,"action map round trip");
  var old=new MidiBindings();old.Import("<NightClawMidiMap version='1'><Binding target='0' channel='0' cc='21'/><Binding target='15' channel='0' cc='22'/></NightClawMidiMap>");Check(old.Find(0,21)==0&&old.Find(0,22)==15,"0.5.0 maps still load");
  rejected=false;try{old.Import("<NightClawMidiMap version='1'><Binding target='16' channel='0' cc='21' note='40'/></NightClawMidiMap>");}catch(InvalidDataException){rejected=true;}Check(rejected&&old.Find(0,21)==0,"binding with both cc and note rejected");
  var map=new MidiBindings();map.Assign(0,0,21);map.Assign(1,0,21);Check(map.ForTarget(0)==null&&map.Find(0,21)==1,"one control has one target");map.Assign(1,1,22);Check(map.Find(0,21)==-1,"reassignment removes old control");
  var mpk=MidiBindings.MpkRecommended();Check(mpk.Items.Count==8&&mpk.Find(0,70)==0&&mpk.Find(0,71)==2&&mpk.Find(0,72)==3&&mpk.Find(0,73)==1&&mpk.Find(0,74)==6&&mpk.Find(0,75)==4&&mpk.Find(0,76)==5&&mpk.Find(0,77)==11,"MPK recommended map");
  Check(MidiBindings.IsMpk("MPK mini Plus")&&MidiBindings.IsMpk("2- MPK mini Plus")&&!MidiBindings.IsMpk("Other"),"MPK port name");var mcopy=new MidiBindings();mcopy.Assign(9,0,30);mcopy.CopyFrom(mpk);Check(mcopy.Export()==mpk.Export()&&mcopy.Find(0,30)<0,"preset replaces the map");
  Check(MidiBindings.SceneTargets==Engine.pc_scene_count()&&MidiBindings.ValidTarget(4300+Engine.pc_scene_count()-1)&&!MidiBindings.ValidTarget(4300+Engine.pc_scene_count()),"a MIDI scene target for every scene");
  var mix=MidiBindings.MidimixRecommended();Check(mix.Items.Count==38&&mix.Find(0,16)==MidiBindings.TrackControl(0,1)&&mix.Find(0,19)==4&&mix.Find(0,30)==MidiBindings.TrackControl(3,3)&&mix.Find(0,57)==10&&mix.Find(0,58)==12&&mix.Find(0,61)==2&&mix.Find(0,62)==11&&mix.FindNote(0,25)==19&&mix.FindNote(0,26)==18&&mix.FindNote(0,27)==20&&mix.FindNote(0,24)==16&&mix.FindNote(0,22)==17,"MIDImix recommended map");
  Check(MidiBindings.IsMidimix("MIDI Mix")&&MidiBindings.IsMidimix("2- MIDImix")&&!MidiBindings.IsMidimix("MPK mini Plus")&&!MidiBindings.IsAction(MidiBindings.TrackControl(0,1))&&MidiBindings.TrackControl(6,3)==MidiBindings.TrackControlEnd-1&&MidiBindings.LeadBank==42&&MidiBindings.DrumBank==MidiBindings.TargetCount-1&&!MidiBindings.IsAction(MidiBindings.LeadBank)&&!MidiBindings.IsAction(MidiBindings.DrumBank)&&MidiBindings.Scaled(MidiBindings.LeadBank,0)==0&&MidiBindings.Scaled(MidiBindings.LeadBank,127)==100&&MidiBindings.Scaled(MidiBindings.SequenceBank,127)==100&&MidiBindings.Scaled(MidiBindings.Sequence2Bank,64)==50,"MIDImix name and track targets");
  var mixcopy=new MidiBindings();mixcopy.Import(mix.Export());Check(mixcopy.Export()==mix.Export(),"MIDImix map round trip");
  var copy=new MidiBindings();copy.Import(map.Export());Check(copy.Find(1,22)==1,"controller map round trip");string before=copy.Export();
  foreach(string bad in new[]{"<wrong/>","<!DOCTYPE a [<!ENTITY x SYSTEM 'file:///nope'>]><NightClawMidiMap version='1'/>","<NightClawMidiMap version='1'><Binding target='0' channel='0' cc='64'/></NightClawMidiMap>","<NightClawMidiMap version='1'><Binding target='0' channel='0' cc='21'/><Binding target='0' channel='0' cc='22'/></NightClawMidiMap>"}){bool failed=false;try{copy.Import(bad);}catch(Exception){failed=true;}Check(failed&&copy.Export()==before,"invalid map atomic rejection");}
  var learn=new MidiLearnDetector();Check(!learn.Offer(3,0,21,100),"one message does not learn");
  for(int v=60;v<=62;v++)Check(!learn.Offer(3,0,1,v),"joystick jitter does not learn");
  Check(!learn.Offer(3,0,74,40)&&!learn.Offer(3,0,74,46)&&learn.Offer(3,0,74,52),"deliberate turn learns that knob");
  Check(!learn.Offer(4,0,74,52),"new target starts fresh");Check(!learn.Offer(4,0,64,0)&&!learn.Offer(4,0,64,127),"pedal never learns");
  Check(MidiBindings.Scaled(0,0)==-50&&MidiBindings.Scaled(0,127)==50&&MidiBindings.Scaled(4,0)==0&&MidiBindings.Scaled(4,127)==100,"CC scaling");Check(MidiBindings.Scaled(11,0)==0&&MidiBindings.Scaled(11,127)==4096,"master scaling");
  int wakes=0;using(var input=new MidiInput(()=>wakes++)){
   var flags=BindingFlags.Instance|BindingFlags.NonPublic;typeof(MidiInput).GetField("accepting",flags).SetValue(input,true);var receive=typeof(MidiInput).GetMethod("Receive",flags);
   Action<uint> inject=raw=>receive.Invoke(input,new object[]{IntPtr.Zero,(uint)0x3c3,UIntPtr.Zero,(UIntPtr)raw,UIntPtr.Zero});
   inject(M(0x90,60,100));inject(M(0x80,60,0));string fault;var batch=input.Drain(out fault);Check(batch.Length==2&&fault==null&&wakes==1,"callback batching");
   for(int i=0;i<2052;i++)inject(M(0xb0,21,i%128));batch=input.Drain(out fault);Check(fault!=null&&batch.Length<=2048,"overflow fails safely");input.Close();inject(M(0x90,60,100));batch=input.Drain(out fault);Check(batch.Length==0,"closed input rejects stale packets");
  }
  var hf=typeof(MidiInput).GetField("handle",BindingFlags.Instance|BindingFlags.NonPublic);var stop=MidiInput.StopDriver;var reset=MidiInput.ResetDriver;var close=MidiInput.CloseDriver;
  try{int closes=0,resets=0;MidiInput.StopDriver=h=>0;MidiInput.ResetDriver=h=>{resets++;return 0;};
   MidiInput.CloseDriver=h=>++closes==1?67u:0u;var retry=new MidiInput(null);hf.SetValue(retry,(IntPtr)1);Check(retry.Close()==null&&closes==2&&resets==2&&!retry.Connected&&MidiInput.StrandedCount==0,"close retried after reset");
   MidiInput.CloseDriver=h=>67u;var stuck=new MidiInput(null);typeof(MidiInput).GetField("accepting",BindingFlags.Instance|BindingFlags.NonPublic).SetValue(stuck,true);hf.SetValue(stuck,(IntPtr)1);
   string failure=stuck.Close();Check(failure!=null&&!stuck.Connected&&MidiInput.StrandedCount==1,"close failure reported and callback kept alive");
   var rx=typeof(MidiInput).GetMethod("Receive",BindingFlags.Instance|BindingFlags.NonPublic);rx.Invoke(stuck,new object[]{IntPtr.Zero,(uint)0x3c3,UIntPtr.Zero,(UIntPtr)M(0x90,60,100),UIntPtr.Zero});string f2;Check(stuck.Drain(out f2).Length==0,"stranded input ignores late callbacks");
  }finally{MidiInput.StopDriver=stop;MidiInput.ResetDriver=reset;MidiInput.CloseDriver=close;}
  var same=new List<MidiInput.Port>{new MidiInput.Port{Id=0,Name="MPK mini Plus",Mid=0x47,Pid=0x5f},new MidiInput.Port{Id=1,Name="Other",Mid=1,Pid=2},new MidiInput.Port{Id=2,Name="MPK mini Plus",Mid=0x47,Pid=0x5f}};MidiInput.AssignKeys(same);
  Check(same[0].Key!=same[2].Key&&same[0].Key.EndsWith("#0")&&same[2].Key.EndsWith("#1"),"identical devices get distinct keys");
  var moved=new List<MidiInput.Port>{new MidiInput.Port{Id=0,Name="Other",Mid=1,Pid=2},new MidiInput.Port{Id=1,Name="MPK mini Plus",Mid=0x47,Pid=0x5f}};MidiInput.AssignKeys(moved);
  Check(moved[1].Key==same[0].Key&&moved[1].Id!=same[0].Id,"port key survives an id change");Check(MidiInput.Signature(same)!=MidiInput.Signature(moved),"topology change detected");
  Engine.pc_init();Engine.pc_master(0);r=new MidiRouter();r.Note=(n,on)=>Engine.pc_note(n,on?1:0);r.Packet(M(0x90,60,100));Render(4410);int notes=Engine.pc_direction_stat(10);r.Packet(M(0xb0,64,127));r.Packet(M(0x80,60,0));Render(44100);Check(Engine.pc_direction_stat(10)==notes,"native sustained note not retriggered");r.Reset();Render(4410);Engine.pc_panic();
  var ports=MidiInput.Ports();log.AppendLine("Enumerated "+ports.Count+" MIDI input(s); physical controller note/unplug test not performed.");foreach(var p in ports)log.AppendLine(p.ToString());
  log.AppendLine("PASS: last-note priority, channel isolation, sustain, note-zero, retrigger, reserved CCs, pads, learning maps, callback queue, overflow and native held-note integration.");Directory.CreateDirectory(dir);File.WriteAllText(Path.Combine(dir,"midi-tests.log"),log.ToString());return 0;
 }catch(Exception ex){Directory.CreateDirectory(dir);log.AppendLine("FAIL "+ex);File.WriteAllText(Path.Combine(dir,"midi-tests.log"),log.ToString());return 1;}}
}
