// SPDX-License-Identifier: GPL-3.0-only
using System;using System.IO;using System.Text;using System.Linq;using System.Collections.Generic;
// The SAURUS designer's files (stage 1, 5 December 2026): no window, no controls, so the self-test drives it as the page does.
//  - The folder: Documents\NightClaw\SAURUS, with Library (recordings), Takes (mic takes, as WAV) and Creatures (each design a
//    .saurus file, shared by every project). Renders\<name> beside the designs caches each creature's last render: its
//    takes as 32-bit float WAVs and the key of the design they came from, so opening a project never re-renders.
//  - The designed creatures: every .saurus file, each registered with the engine by its name; a name a project uses with
//    no file is Missing (silent). What plays is always a creature's last render; a design changed since shows as such.
//  - A layer's source as the engine renders it (sd.h): a file decoded (a source found by its checksum if it moved), the
//    SAURUS throat or noise, each a handle of the engine's audio.
static class Designs {
 public const int Layers=4,MaxTakes=8,Rate=44100,MaxStretch=30*44100;
 // the design's fields (sd.h SD_L_*, SD_C_*), the strings (SD_S_*), the sources (SD_SRC_*) and the curves (SD_CV_*)
 public const int Source=0,Channel=1,Throat=2,Note=3,Hold=4,NoiseColor=5,Length=6,In=7,Out=8,Reverse=9,Level=10,Offset=11,Pitch=12,Size=13,Varispeed=14,Follow=15,LowCut=16,HighCut=17,Gate=18,Limit=19;
 public const int TakesField=0,Variation=1,NameStr=0,FileStr=1,SumStr=2,Character=1;
 public const int SrcNone=0,SrcLibrary=1,SrcTake=2,SrcThroat=3,SrcNoise=4;
 public static readonly string[] LayerNames={"Body","Character","Detail","Breath"};
 public static readonly string[] CurveNames={"Pitch","Loudness","Size","Brightness"};
 public static string RootOverride;   // (the self-test's own folder)
 public static string Root{get{return RootOverride??Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments),"NightClaw","SAURUS");}}
 public static string LibraryDir{get{return Path.Combine(Root,"Library");}}
 public static string TakesDir{get{return Path.Combine(Root,"Takes");}}
 public static string CreaturesDir{get{return Path.Combine(Root,"Creatures");}}
 static string RendersDir{get{return Path.Combine(CreaturesDir,"Renders");}}
 public static string Ensure(){try{Directory.CreateDirectory(LibraryDir);Directory.CreateDirectory(TakesDir);Directory.CreateDirectory(CreaturesDir);return "";}catch(Exception e){return e.Message;}}
 // ---- files: by their path under the folder, '/' between its parts ("Library/gator.wav")
 static readonly string[] AudioExt={".wav",".mp3",".flac"};
 public static List<string> Files(int kind){var list=new List<string>();string dir=kind==SrcLibrary?LibraryDir:TakesDir;
  try{if(Directory.Exists(dir))foreach(string f in Directory.GetFiles(dir,"*",SearchOption.AllDirectories))if(AudioExt.Contains(Path.GetExtension(f).ToLowerInvariant()))list.Add(Relative(f));}catch{}
  list.Sort(StringComparer.OrdinalIgnoreCase);return list;}
 public static string Relative(string full){string root=Path.GetFullPath(Root).TrimEnd(Path.DirectorySeparatorChar)+Path.DirectorySeparatorChar;full=Path.GetFullPath(full);return full.StartsWith(root,StringComparison.OrdinalIgnoreCase)?full.Substring(root.Length).Replace(Path.DirectorySeparatorChar,'/'):full;}
 public static string Full(string rel){return Path.Combine(Root,rel.Replace('/',Path.DirectorySeparatorChar));}
 public static string Shown(string rel){int s=rel.IndexOf('/');return Path.GetFileNameWithoutExtension(s>=0?rel.Substring(s+1):rel);}   // (a file as the lists show it)
 public static string Sum(byte[] b){return ((ulong)Engine.pc_sd_checksum(b,b.Length)).ToString("x16");}
 // ---- WAV: 32-bit float, mono, 44.1 kHz (the takes and the render cache); written whole, then put in place
 public static void WriteWav(string path,float[] x,int n){
  var b=new byte[58+4*n];Action<int,string> tag=(at,s)=>Encoding.ASCII.GetBytes(s,0,4,b,at);Action<int,int> u32=(at,v)=>BitConverter.GetBytes(v).CopyTo(b,at);
  tag(0,"RIFF");u32(4,50+4*n);tag(8,"WAVE");tag(12,"fmt ");u32(16,18);BitConverter.GetBytes((short)3).CopyTo(b,20);BitConverter.GetBytes((short)1).CopyTo(b,22);u32(24,Rate);u32(28,Rate*4);BitConverter.GetBytes((short)4).CopyTo(b,32);BitConverter.GetBytes((short)32).CopyTo(b,34);BitConverter.GetBytes((short)0).CopyTo(b,36);
  tag(38,"fact");u32(42,4);u32(46,n);tag(50,"data");u32(54,4*n);Buffer.BlockCopy(x,0,b,58,4*n);
  Directory.CreateDirectory(Path.GetDirectoryName(path));string tmp=path+".tmp";File.WriteAllBytes(tmp,b);if(File.Exists(path))File.Delete(path);File.Move(tmp,path);}
 public static float[] ReadWav(string path){   // (one this wrote; anything else: null)
  try{byte[] b=File.ReadAllBytes(path);if(b.Length<58||Encoding.ASCII.GetString(b,0,4)!="RIFF"||Encoding.ASCII.GetString(b,8,4)!="WAVE"||BitConverter.ToInt16(b,20)!=3||BitConverter.ToInt16(b,22)!=1||BitConverter.ToInt32(b,24)!=Rate||Encoding.ASCII.GetString(b,50,4)!="data")return null;
   int n=BitConverter.ToInt32(b,54)/4;if(n<=0||n>MaxStretch||58+4*n>b.Length)return null;var x=new float[n];Buffer.BlockCopy(b,58,x,0,4*n);return x;}catch{return null;}}
 static void WriteText(string path,string text){Directory.CreateDirectory(Path.GetDirectoryName(path));string tmp=path+".tmp";File.WriteAllText(tmp,text,new UTF8Encoding(false));if(File.Exists(path))File.Delete(path);File.Move(tmp,path);}
 // ---- the designed creatures
 public sealed class Entry {public string Name="",Key="",CachedKey="";public int Id=-1;public bool HasFile,Unreadable;
  public override string ToString(){return Name;}
  public string State{get{return !HasFile?"Missing":Unreadable?"Unreadable":Engine.pc_des_takes(Id)==0?"Not rendered":Key!=CachedKey?"Changed":"";}}}
 public static readonly List<Entry> All=new List<Entry>();
 public static Entry Find(string name){foreach(var e in All)if(string.Equals(e.Name,name,StringComparison.OrdinalIgnoreCase))return e;return null;}
 public static Entry ById(int id){foreach(var e in All)if(e.Id==id)return e;return null;}
 public static string DesignPath(string name){return Path.Combine(CreaturesDir,name+".saurus");}
 public static bool NameOk(string name){int h=Engine.pc_sd_new();if(h<0)return false;try{return name.Trim()==name&&name!=""&&Engine.SdStrSet(h,NameStr,0,name)==0;}finally{Engine.pc_sd_free(h);}}
 // a design's text as written (its key's): the file's, parsed and written again; "" not a design
 public static string Normal(string text,string name){int h=Engine.pc_sd_new();if(h<0)return "";try{if(Engine.SdParse(h,text)!=0)return "";if(name!=null)Engine.SdStrSet(h,NameStr,0,name);return Engine.SdWrite(h);}finally{Engine.pc_sd_free(h);}}
 public static string KeyOf(string text){return Sum(Encoding.UTF8.GetBytes(text));}
 // Every design in the folder, known to the engine with its last render's takes (loaded once); the names a project
 // uses without a file, Missing. Sorted by name.
 public static void Scan(){var seen=new HashSet<int>();
  string[] files;try{files=Directory.Exists(CreaturesDir)?Directory.GetFiles(CreaturesDir,"*.saurus"):new string[0];}catch{files=new string[0];}
  foreach(string f in files){string name=Path.GetFileNameWithoutExtension(f);if(!NameOk(name))continue;int id=Engine.DesRegister(name);if(id<0)continue;seen.Add(id);
   var e=Find(name)??new Entry();if(!All.Contains(e))All.Add(e);e.Name=Engine.DesName(id);e.Id=id;e.HasFile=true;
   string text;try{text=Normal(File.ReadAllText(f,Encoding.UTF8),name);}catch{text="";}e.Unreadable=text=="";e.Key=text==""?"":KeyOf(text);
   if(Engine.pc_des_takes(id)==0)LoadCache(e);else e.CachedKey=CachedKey(name);}
  for(int id=0;id<Engine.pc_des_count();id++)if(!seen.Contains(id)){string name=Engine.DesName(id);var e=Find(name)??new Entry();if(!All.Contains(e))All.Add(e);e.Name=name;e.Id=id;e.HasFile=File.Exists(DesignPath(name));}
  All.Sort((a,b)=>string.Compare(a.Name,b.Name,StringComparison.OrdinalIgnoreCase));}
 // the creatures that can be chosen (those with a file), sorted: the lists' "Designed" entries and MIDI's
 public static List<Entry> Choosable(){return All.Where(e=>e.HasFile).ToList();}
 public static string NewDesign(string name){   // ("" made; else why not)
  if(!NameOk(name))return "A creature's name can't contain \\ / : * ? \" < > | or be a name Windows keeps for itself.";
  if(File.Exists(DesignPath(name))||Find(name)!=null&&Find(name).HasFile)return "There is already a creature called "+name+".";
  int h=Engine.pc_sd_new();if(h<0)return "Too many designs open.";try{Engine.SdStrSet(h,NameStr,0,name);Ensure();WriteText(DesignPath(name),Engine.SdWrite(h));}catch(Exception x){return x.Message;}finally{Engine.pc_sd_free(h);}
  Scan();return "";}
 public static void SaveDesign(Entry e,string text){WriteText(DesignPath(e.Name),text);e.HasFile=true;e.Unreadable=false;e.Key=KeyOf(text);}
 // ---- the render cache: Renders\<name>\take N.wav and key.txt (the key of the design rendered)
 static string RenderDir(string name){return Path.Combine(RendersDir,name);}
 public static string CachedKey(string name){try{string k=Path.Combine(RenderDir(name),"key.txt");return File.Exists(k)?File.ReadAllText(k).Trim():"";}catch{return "";}}
 public static void SaveCache(Entry e,string key,float[][] takes){string dir=RenderDir(e.Name);Directory.CreateDirectory(dir);
  for(int t=0;t<MaxTakes;t++){string f=Path.Combine(dir,"take "+(t+1)+".wav");if(t<takes.Length)WriteWav(f,takes[t],takes[t].Length);else if(File.Exists(f))File.Delete(f);}
  WriteText(Path.Combine(dir,"key.txt"),key);e.CachedKey=key;}
 public static int LoadCache(Entry e){string dir=RenderDir(e.Name);var takes=new List<float[]>();
  for(int t=0;t<MaxTakes;t++){float[] x=ReadWav(Path.Combine(dir,"take "+(t+1)+".wav"));if(x==null)break;takes.Add(x);}
  e.CachedKey=takes.Count>0?CachedKey(e.Name):"";SetTakes(e.Id,takes.ToArray());return takes.Count;}
 public static void SetTakes(int id,float[][] takes){Engine.pc_des_clear(id);for(int t=0;t<takes.Length;t++)Engine.pc_des_set_take(id,t,takes[t],takes[t].Length);}
 // ---- a layer's source, as a key (the same key, the same audio) and as the engine's audio
 public static string SourceKey(int h,int l){int kind=Engine.pc_sd_get(h,l,Source);
  if(kind==SrcLibrary||kind==SrcTake){string f=Engine.SdStr(h,FileStr,l);return f==""?"":"file|"+f+"|"+Engine.pc_sd_get(h,l,Channel);}
  if(kind==SrcThroat)return "throat|"+Engine.pc_sd_get(h,l,Throat)+"|"+Engine.pc_sd_get(h,l,Note)+"|"+Engine.pc_sd_get(h,l,Hold)+"|"+Engine.pc_sd_get(h,l,Length);
  if(kind==SrcNoise)return "noise|"+Engine.pc_sd_get(h,l,NoiseColor)+"|"+Engine.pc_sd_get(h,l,Length)+"|"+(l+1);
  return "";}
 public sealed class Audio {public int Handle=-1,Length;public int[] Onsets=new int[0];public string Error="",Sum="",Found="";}   // (Found: the file it was found as, if it moved)
 // The audio a key names (any thread; the engine's decode and the throat lock themselves). sum: the checksum the design
 // holds for a file ("" none yet): a file not where the design says is looked for by it in Library and Takes.
 public static Audio Load(string key,string sum){var a=new Audio();string[] p=key.Split('|');try{
  if(p[0]=="file"){string rel=p[1];int channel=int.Parse(p[2]);string path=Full(rel);
   if(!File.Exists(path)&&sum!="")foreach(int k in new[]{SrcLibrary,SrcTake}){if(a.Found!="")break;foreach(string f in Files(k)){try{if(new FileInfo(Full(f)).Length>0&&Sum(File.ReadAllBytes(Full(f)))==sum){path=Full(f);a.Found=f;break;}}catch{}}}
   if(!File.Exists(path)){a.Error=Shown(rel)+" is missing.";return a;}
   byte[] b=File.ReadAllBytes(path);a.Sum=Sum(b);var info=new int[4];a.Handle=Engine.pc_sd_decode(b,b.Length,channel,info);
   if(a.Handle<0){a.Error=a.Handle==-2?Shown(rel)+" is longer than 20 minutes.":Shown(rel)+" is not a WAV, MP3 or FLAC file NightClaw can read.";a.Handle=-1;return a;}}
  else if(p[0]=="throat"){a.Handle=Engine.pc_sd_throat(int.Parse(p[1]),int.Parse(p[2]),int.Parse(p[3]),int.Parse(p[4]));if(a.Handle<0){a.Error=a.Handle==-2?"The SAURUS throat (nightclaw-throat.dll) did not load.":"The SAURUS throat made no sound with these settings.";a.Handle=-1;return a;}}
  else if(p[0]=="noise"){a.Handle=Engine.pc_sd_noise(int.Parse(p[1]),int.Parse(p[2]),int.Parse(p[3]));if(a.Handle<0){a.Error="No noise made.";a.Handle=-1;return a;}}
  else{a.Error="No source.";return a;}
  a.Length=Engine.pc_sd_length(a.Handle);var on=new int[256];int n=Engine.pc_sd_onsets(a.Handle,on,on.Length);a.Onsets=on.Take(Math.Max(0,n)).ToArray();}catch(Exception e){a.Error=e.Message;}return a;}
 // ---- the render: design text and the layers' audio (handles, -1 none) to its takes. rc: the takes made, or -1 a bad
 // design, -2 out of memory, -3 cancelled
 public static float[][] Render(string text,int[] src,out int rc){rc=-1;int h=Engine.pc_sd_new();if(h<0)return new float[0][];
  try{if(Engine.SdParse(h,text)!=0)return new float[0][];var o=new int[MaxTakes];rc=Engine.pc_sd_render(h,src,o);var takes=new List<float[]>();
   for(int t=0;t<MaxTakes;t++)if(o[t]>=0){if(rc>0){var x=new float[Engine.pc_sd_length(o[t])];Engine.pc_sd_copy(o[t],0,x,x.Length);takes.Add(x);}Engine.pc_sd_audio_free(o[t]);}
   return rc>0?takes.ToArray():new float[0][];}finally{Engine.pc_sd_free(h);}}
}
// ---- settings the app keeps for itself (%APPDATA%\NightClaw\settings.txt, key=value lines): the SAURUS tab's legacy switch
static class AppSettings {
 public static string PathOverride;
 static string FilePath{get{return PathOverride??Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData),"NightClaw","settings.txt");}}
 static Dictionary<string,string> values;
 static void Read(){if(values!=null)return;values=new Dictionary<string,string>();try{if(File.Exists(FilePath))foreach(string line in File.ReadAllLines(FilePath)){int i=line.IndexOf('=');if(i>0)values[line.Substring(0,i).Trim()]=line.Substring(i+1).Trim();}}catch{}}
 public static string Get(string key,string fallback){Read();string v;return values.TryGetValue(key,out v)?v:fallback;}
 public static void Set(string key,string value){Read();values[key]=value;try{Directory.CreateDirectory(Path.GetDirectoryName(FilePath));File.WriteAllLines(FilePath,values.Select(kv=>kv.Key+"="+kv.Value).ToArray());}catch{}}
 public static void Forget(){values=null;}   // (the self-test's: read again)
}
