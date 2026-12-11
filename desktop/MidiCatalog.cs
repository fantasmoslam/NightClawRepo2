// SPDX-License-Identifier: GPL-3.0-only
using System;using System.Collections.Generic;using System.Linq;using System.Runtime.InteropServices;
enum MidiFeature {Parameter,Macro,Master,Conductor,Envelope,Beat,Command,Flag,Effect,Solo,Move,Lead,Call,Page,Part,Tool,Scene,PatternBit,ScaleBit,Setting,Cast,Saurus,Designed}
sealed class MidiDestination {
 public int Id,Index,Part=-1,Param=-1,Low,High=100;public string Name,Label,Category,Description,Unavailable="";public MidiFeature Feature;   // Label: the name, plus the part or group when the name alone is shared (six envelopes have an "Attack")
 public bool Enabled{get{return Unavailable=="";}}
 public override string ToString(){return Label??Name;}
 public MidiBindings.Response[] Responses {get{
  if(Feature==MidiFeature.Lead)return new[]{MidiBindings.Response.Hold};
  if(Feature==MidiFeature.Solo)return new[]{MidiBindings.Response.Hold};
  if(Feature==MidiFeature.Effect||Feature==MidiFeature.Move)return new[]{MidiBindings.Response.Hold,MidiBindings.Response.Toggle};
  if(Feature==MidiFeature.Flag)return new[]{MidiBindings.Response.Toggle,MidiBindings.Response.Hold,MidiBindings.Response.Absolute};
  if(Feature==MidiFeature.Command||Feature==MidiFeature.Call||Feature==MidiFeature.Page||Feature==MidiFeature.Part||Feature==MidiFeature.Tool||Feature==MidiFeature.Scene)return new[]{MidiBindings.Response.Trigger};
  return new[]{MidiBindings.Response.Absolute,MidiBindings.Response.Toggle,MidiBindings.Response.StepUp,MidiBindings.Response.StepDown};}}
 public bool Supports(MidiBindings.Response mode){foreach(var m in Responses)if(m==mode)return true;return false;}
}
sealed class MidiCatalog {
 public readonly List<MidiDestination> All=new List<MidiDestination>();readonly Dictionary<int,MidiDestination> byId=new Dictionary<int,MidiDestination>();readonly Dictionary<int,int> parameter=new Dictionary<int,int>();
 static readonly string[] Parts={"Drone","Sequence","Lead","Sequence 2","Atmosphere","Skin drums","Creature calls"};
 public MidiDestination Get(int id){MidiDestination d;return byId.TryGetValue(id,out d)?d:null;}
 public int ParameterTarget(int p){return parameter[p];}
 void Add(int id,string name,string category,MidiFeature feature,int index,int low,int high,string description){var d=new MidiDestination{Id=id,Name=name,Category=category,Feature=feature,Index=index,Low=low,High=high,Description=description};byId.Add(id,d);All.Add(d);}
 public MidiCatalog(string[] legacy,Func<int,string> parameterHelp){
  for(int i=0;i<MidiBindings.TargetCount;i++){int low=i<4?-50:0,high=i==11?4096:100;MidiFeature f=i<4?MidiFeature.Macro:i==11?MidiFeature.Master:i>=12&&i<=14?MidiFeature.Conductor:i>=16&&i<=20?MidiFeature.Command:i>=42?MidiFeature.Conductor:MidiFeature.Parameter;int index=i<4?i:i>=12&&i<=14?(i==14?4:i-11):i>=42?5+i-42:1000+i-16;
   string cat=i<4?"Performance/Macros":i==11?"System/Output":i>=12&&i<=14||i==20?"Composition/Conductor":i>=16&&i<=19?"Performance/Transport":i==42?"Parts/Lead/Phrases":i==43?"Parts/Sequence/Phrases":i==44?"Parts/Sequence 2/Phrases":i==45?"Parts/Skin drums/Phrases":"Parts";
   Add(i,legacy[i],cat,f,index,low,high,i<4?"Temporary performance macro. Centre is off.":"Control "+legacy[i]+".");
  }
  var groups=new Dictionary<int,string>();for(int g=0;g<Engine.pc_tool_group_count();g++){string name=Marshal.PtrToStringAnsi(Engine.pc_tool_group_name(g));for(int j=0;j<12;j++){int p=Engine.pc_tool_group_param(g,j);if(p>=0&&!groups.ContainsKey(p))groups.Add(p,Category(name));}}
  var aliases=new Dictionary<int,int>();for(int t=0;t<7;t++){aliases[Engine.pc_track_param(t,0)]=4+t;for(int c=1;c<=3;c++)aliases[Engine.pc_track_param(t,c)]=21+3*t+c-1;}aliases[Engine.pc_global_id(0)]=15;
  for(int p=0;p<Engine.pc_param_count();p++){int id;bool existing=aliases.TryGetValue(p,out id);if(!existing)id=1000+p;parameter[p]=id;string group;groups.TryGetValue(p,out group);group=group??"Composition/Other controls";
   for(int t=0;t<7;t++){for(int c=0;c<4;c++)if(Engine.pc_track_param(t,c)==p)group="Parts/"+Parts[t]+(c==0?"/Mix":c==2?"/Movement":"/Sound");if(Engine.pc_voice_param(t)==p)group="Parts/"+Parts[t]+"/Instrument";}
   if(!existing)Add(id,Engine.ParamName(p),group,MidiFeature.Parameter,p,Engine.pc_min(p),Engine.pc_max(p),parameterHelp(p));var d=Get(id);d.Feature=MidiFeature.Parameter;d.Index=d.Param=p;d.Category=group;d.Low=Engine.pc_param_is_mask(p)!=0?0:Engine.pc_min(p);d.High=Engine.pc_param_is_mask(p)!=0?65535:Engine.pc_max(p);d.Description=parameterHelp(p);if(Engine.pc_param_is_midi(p)!=0)d.Unavailable="External MIDI output is not implemented in this build. The synth parameter is listed for completeness.";
   if(Engine.pc_param_is_mask(p)!=0)for(int bit=0;bit<16;bit++){int key=6000+16*p+bit;Add(key,Engine.ParamName(p)+" / step "+(bit+1),"Composition/Pattern steps/"+Engine.ParamName(p),MidiFeature.PatternBit,bit,0,1,"Switch this individual pattern step on or off, preserving every other step.");Get(key).Param=p;}
  }
  for(int t=0;t<7;t++)if(t!=5)for(int e=0;e<4;e++){int id=2000+t*4+e;Add(id,new[]{"Attack","Decay","Sustain","Release"}[e],"Parts/"+Parts[t]+"/Envelope",MidiFeature.Envelope,e,-1,127,"Envelope override. The minimum keeps the instrument's own setting.");Get(id).Part=t;}
  Add(2200,"Seed","Composition/Conductor",MidiFeature.Conductor,3,1,int.MaxValue,"A number guiding the Conductor's choices. Does not fix every detail of playback.");Add(2201,"Beat","Parts/Skin drums/Rhythm",MidiFeature.Beat,0,0,37,"Choose the hand-drum rhythm: the hardware's fourteen, then the PC's 24 (TRAIN to LOPE).");
  Add(2208,"Chord bank","Composition/Conductor",MidiFeature.Conductor,9,0,100,"How often the chords follow a written progression from the bank instead of the walk's single steps. 0: the walk alone.");Add(2202,"Creature answers","Parts/Creature calls/Cast",MidiFeature.Cast,0,0,100,"How often another creature of the scene's cast answers a call, or the Lead's phrase. 0: none answer.");for(int s=1;s<=2;s++)Add(2202+s,"Creature "+(s+1),"Parts/Creature calls/Cast",MidiFeature.Cast,s,-1,Engine.pc_creature_count()-1,s==1?"The scene's Creature 2, in the middle distance. The minimum is none.":"The scene's Creature 3, far off. The minimum is none.");
  foreach(int t in new[]{0,2})for(int k=0;k<Engine.pc_saurus_count();k++){int id=2300+t*16+k;Add(id,NightClaw.SaurusNames[k],"Parts/"+Parts[t]+"/SAURUS",MidiFeature.Saurus,k,Engine.pc_saurus_min(t,k),Engine.pc_saurus_max(t,k),"SAURUS's "+NightClaw.SaurusNames[k]+" on the "+Parts[t]+"'s dinosaur voice ("+(t==0?"Sauropod":"Rex Roar")+"). Kept with the scene.");Get(id).Part=t;}   // (2300 + track x 16 + control: the Drone's 2300-2315, the Lead's 2332-2347)
  for(int s=0;s<3;s++)for(int k=0;k<Engine.pc_saurus_count();k++){int id=2400+s*16+k;Add(id,NightClaw.SaurusSlots[s]+": "+NightClaw.SaurusNames[k],"Parts/Creature calls/SAURUS",MidiFeature.Saurus,k,Engine.pc_saurus_min(-1,k),Engine.pc_saurus_max(-1,k),"SAURUS's "+NightClaw.SaurusNames[k]+" on the scene's "+(s==0?"own creature":NightClaw.SaurusSlots[s])+", its next call. A Classic creature's Call stops at KEYS. Kept with the scene.");Get(id).Part=4+s;}   // (2400 + slot x 16 + control: the scene's creature's 2400-2415, Creature 2's 2416-2431, Creature 3's 2432-2447)
  for(int s=0;s<3;s++)Add(2205+s,new[]{"Scene's creature","Creature 2","Creature 3"}[s]+": designed","Parts/Creature calls/Designed",MidiFeature.Designed,s,-1,Math.Max(0,Designs.Choosable().Count-1),s==0?"One of your designed creatures as the scene's creature, in the order of the list on the Creatures page. The minimum gives it its legacy creature back.":"One of your designed creatures for this slot, in the order of the list on the Creatures page. The minimum leaves the slot empty (None).");
  string[] actions={"Next chord","Grow new patterns","Forget Lead theme","Rewalk chords","Reset scene to factory","Stop creature call","Release all performance","Save project","Save project as","Open project","Return to classic","Save controller map","Load controller map","Apply MPK map","Apply MIDImix map","Refresh MIDI inputs","Connect / disconnect MIDI","Release keyboard notes","Refresh audio outputs"};for(int i=0;i<actions.Length;i++)Add(3000+i,actions[i],i>=15?(i==18?"System/Audio":"System/MIDI"):i>=11?"System/Controller maps":i>=7&&i<=9?"System/Projects":"Composition/Actions",MidiFeature.Command,i,0,1,i==4?"Reset this scene. Asks for confirmation first.":i>=7&&i<=9?"Use the normal project file dialog and unsaved-change rules.":"Run "+actions[i]+" once per press.");
  Add(3019,"Audition designed creature","Parts/Creature calls/Designed",MidiFeature.Command,19,0,1,"Play a take of the creature open in the Creatures page's Designer on its own, as its Audition button does. Press again to stop.");
  for(int i=0;i<16;i++)Add(3100+i,Marshal.PtrToStringAnsi(Engine.pc_fx_name(i)),"Space & effects/Held effects",MidiFeature.Effect,i,0,1,"Hold to apply this effect; release to restore. Toggle is also available.");
  string[] moves={"Rise","Close","Transpose","Drop sequences","Echo move","Sweep move","Open move","Close move"};for(int i=0;i<8;i++)Add(3120+i,moves[i],"Performance/Moves",MidiFeature.Move,i,0,1,"Hold to make this performance move; release to restore.");
  string[] mute={"Drone","Sequence","Lead","Sequence 2","Atmosphere","Drums / calls"};for(int i=0;i<6;i++){Add(3140+i,"Mute "+mute[i],"Performance/Mutes",MidiFeature.Flag,i,0,1,"Silence this part until switched back on.");Add(3150+i,"Solo "+mute[i],"Performance/Solos",MidiFeature.Solo,i,0,1,"Hold to hear this part alone, restoring the other parts on release.");}
  string[] flags={"Hold / Freeze","Lock patterns","Automatic calls"};for(int i=0;i<3;i++)Add(3160+i,flags[i],"Composition/Switches",MidiFeature.Flag,10+i,0,1,"Switch "+flags[i]+" on or off.");
  string[] calls={"Herd","Raptor","Hoot","Moan","Nest","Croak","Hadro","Snort"};for(int i=0;i<8;i++){Add(3180+i,"Lead pad "+(i+1),"Performance/Lead pads",MidiFeature.Lead,i,0,1,"Hold this Lead scale note; release to stop. Respects the scene's scale.");Add(3200+i,calls[i],"Parts/Creature calls/Trigger",MidiFeature.Call,i,0,1,"Trigger this creature call once.");}
  string[] pages={"Parts","Conductor","Scene","Engine","Perform","Audio & MIDI","Creatures"};   /* (the page numbers saved maps keep; the names the pages have had since the UI pass) */for(int i=0;i<7;i++)Add(4000+i,"Open "+pages[i],"Navigation/Pages",MidiFeature.Page,i,0,1,"Open this page without changing the music.");for(int i=0;i<7;i++)Add(4100+i,"Edit "+Parts[i],"Navigation/Parts",MidiFeature.Part,i,0,1,"Open the Instrument page and select this part.");
  for(int i=0;i<Engine.pc_tool_group_count()+2;i++){string name=i<Engine.pc_tool_group_count()?Marshal.PtrToStringAnsi(Engine.pc_tool_group_name(i)):i==Engine.pc_tool_group_count()?"Other engine controls":"Custom scale";Add(4200+i,"Open "+name,"Navigation/Editors",MidiFeature.Tool,i,0,1,"Open this engine editor.");}
  for(int i=0;i<Engine.pc_scene_count();i++)Add(4300+i,Engine.SceneName(i),"Composition/Scenes",MidiFeature.Scene,i,0,1,"Choose this factory scene, using the same behavior as the scene selector.");
  string[] settings={"Lead input channel","Background MIDI","Creature pads enabled","Lead velocity enabled","Pitch bend range","Audio output"};int[] lows={-1,0,0,0,0,0},highs={15,1,1,1,4,Math.Max(0,Engine.pc_audio_devices())};for(int i=0;i<settings.Length;i++)Add(4400+i,settings[i],i==5?"System/Audio":"System/MIDI",MidiFeature.Setting,i,lows[i],highs[i],i==0?"All channels at the minimum, then channels 1 to 16. Changing channel releases held notes.":i==4?"Off, 2, 5, 7 or 12 semitones.":"Change this setting using the same behavior as its on-screen control.");
  for(int i=0;i<12;i++){Add(30000+i,i==0?"Root (fixed)":"Scale step "+i,"Composition/Custom scale",MidiFeature.ScaleBit,i,0,1,"Allow this relative note in the scale. The root and two other notes must remain.");if(i==0)Get(30000+i).Unavailable="The home note must stay in the scale.";}
  NameShared();
 }
 // A name that several destinations share is labelled with the shortest part of its category that
 // tells it apart: "Drone: Attack", then "Lead sound: Attack" or "Lead Envelope: Attack" where the part
 // alone is not enough. Unique names stay as they are.
 void NameShared(){foreach(var group in All.GroupBy(x=>x.Name)){var list=group.ToList();if(list.Count==1){list[0].Label=list[0].Name;continue;}
   Func<MidiDestination,int,string> pick=(dest,depth)=>{var a=dest.Category.Split('/');string part=a.Length>1?a[1]:a[0],last=a[a.Length-1];return depth==0?part:depth==1?last:depth==2?(part==last?part:part+" "+last):dest.Category.Replace("/"," / ");};
   foreach(var d in list){for(int level=0;level<4;level++){string mine=pick(d,level);if(level==3||list.Count(o=>pick(o,level)==mine)==1){d.Label=mine+": "+d.Name;break;}}}}
  foreach(var group in All.GroupBy(x=>x.Label))if(group.Count()>1)foreach(var d in group)d.Label=d.Category+": "+d.Name;}
 static string Category(string n){if(n=="Drone"||n=="Drone sound"||n=="Drone move")return "Parts/Drone/"+n;if(n=="Sequence"||n=="Seq sound"||n=="Seq move")return "Parts/Sequence/"+n;if(n=="Sequence 2"||n=="Seq2 sound"||n=="Seq2 move")return "Parts/Sequence 2/"+n;if(n=="Lead"||n=="Lead sound"||n=="Lead move"||n=="Arc")return "Parts/Lead/"+n;if(n.StartsWith("Atmos"))return "Parts/Atmosphere/"+n;if(n=="Skin drums"||n=="Creature calls")return "Parts/"+n;if(n.StartsWith("Chord"))return "Composition/Harmony/"+n;if(n.StartsWith("Pattern"))return "Composition/Patterns";if(n=="Key")return "Composition/Key";if(n=="Space"||n=="Echo"||n=="Repeats")return "Space & effects/"+n;if(n=="Setup")return "System/Tuning & output";return "Composition/"+n;}
 public void Validate(MidiBindings map){foreach(var b in map.Items){var d=Get(b.Target);if(d==null||!d.Enabled||!d.Supports(MidiBindings.Effective(b)))throw new System.IO.InvalidDataException("Unavailable or incompatible destination: "+(d==null?b.Target.ToString():d.Name));}}
}

// Bitfield leases are shared by mouse and MIDI. Overlapping solos/effects restore correctly,
// and changing a mute while another gesture is held changes the underlying state.
sealed class GestureLeases {
 sealed class Lease {public string Source;public int Kind,Mask,Value;}
 readonly List<Lease> leases=new List<Lease>();readonly Dictionary<int,int> basis=new Dictionary<int,int>();readonly Func<int,int> read;readonly Action<int,int> write;
 public GestureLeases(Func<int,int> get,Action<int,int> set){read=get;write=set;}
 public int Base(int kind){int v;return basis.TryGetValue(kind,out v)?v:read(kind);}
 void Apply(int kind){int v=Base(kind);foreach(var l in leases)if(l.Kind==kind)v=(v&~l.Mask)|(l.Value&l.Mask);write(kind,v);if(!leases.Exists(l=>l.Kind==kind))basis.Remove(kind);}
 public void SetBase(int kind,int value){if(leases.Exists(l=>l.Kind==kind)){basis[kind]=value;Apply(kind);}else write(kind,value);}
 public void Acquire(string source,int kind,int mask,int value){Release(source);if(!basis.ContainsKey(kind))basis[kind]=read(kind);leases.Add(new Lease{Source=source,Kind=kind,Mask=mask,Value=value});Apply(kind);}
 public void Release(string source){var kinds=new HashSet<int>();leases.RemoveAll(l=>{if(l.Source!=source)return false;kinds.Add(l.Kind);return true;});foreach(int k in kinds)Apply(k);}
 public void ReleasePrefix(string prefix){var ids=leases.Where(l=>l.Source.StartsWith(prefix,StringComparison.Ordinal)).Select(l=>l.Source).Distinct().ToArray();foreach(string id in ids)Release(id);}
 public void Clear(){foreach(var k in basis.Keys.ToArray())write(k,basis[k]);leases.Clear();basis.Clear();}
}
