// SPDX-License-Identifier: GPL-3.0-only
using System;using System.Collections.Generic;using System.Drawing;using System.IO;using System.Windows.Forms;
// The PLUGINS page (20 November 2026): each melodic track's instrument, one slot a track (the Drone, Sequence, Lead,
// Sequence 2). With Surge XT as the engine each slot holds NightClaw's own Surge; another VST3 instrument (RipplerX, any
// other) can take a track's place. For each: the plugin (NightClaw's Surge, the ones installed in Windows' VST3 folders,
// or any .vst3 file), its own editor, its Gain against the other sounds and its bend range (as set in the plugin, so
// the Lead's pitch bend and vibrato reach it in tune), and its octave (25 November 2026: its notes moved, -2..+2;
// Sequence 2 starts one up, as Surge's basses play under the note they're given). Everything is kept with the project,
// each scene's sound too.
partial class NightClaw {
 TabPage plugTab;readonly ComboBox[] plugPick=new ComboBox[4];readonly Button[] plugEdit=new Button[4];
 readonly Fader[] plugGain=new Fader[4];readonly Label[] plugGainText=new Label[4],plugStatus=new Label[4];
 readonly NumericUpDown[] plugBend=new NumericUpDown[4];readonly ComboBox[] plugOct=new ComboBox[4];readonly Form[] plugEditors=new Form[4];
 readonly List<string> plugFound=new List<string>();CheckBox plugLevels;
 static Engine.PlugResize plugResize;   // (kept: the engine holds it)
 static readonly string[] OctNames={"−2 oct","−1 oct","±0 oct","+1 oct","+2 oct"};
 const string PlugNone="(empty)",PlugBrowse="Browse for a .vst3…",PlugOwnSurge="Surge XT (NightClaw's)";
 void BuildPlugins(){
  plugTab=new TabPage("PLUGINS"){BackColor=Dark};tabs.TabPages.Add(plugTab);
  var root=Card(1);root.RowCount=7;root.RowStyles.Add(new RowStyle(SizeType.Absolute,46));for(int i=0;i<4;i++)root.RowStyles.Add(new RowStyle(SizeType.Absolute,68));root.RowStyles.Add(new RowStyle(SizeType.Absolute,44));   /* (all of it within the smallest window's 390 px; the footer's 9 pt line needs 36 at 200%) */root.RowStyles.Add(new RowStyle(SizeType.Percent,100));plugTab.Controls.Add(root);
  AddHeading(root,0,"PLUGINS","The instrument each melodic track plays.");
  ScanPlugins();
  for(int s=0;s<4;s++){int slot=s;string name=tracks[s];
   var row=Table(8);row.Padding=new Padding(0,2,0,2);row.RowCount=2;row.RowStyles.Add(new RowStyle(SizeType.Absolute,44));   /* (a button's text needs 36 px inside its margins) */row.RowStyles.Add(new RowStyle(SizeType.Absolute,20));
   foreach(int w in new[]{110,0,96,58,130,70,70,104})row.ColumnStyles.Add(w==0?new ColumnStyle(SizeType.Percent,100):new ColumnStyle(SizeType.Absolute,w));
   row.Controls.Add(TextLabel(name,12,Bone),0,0);
   var pick=Combo();pick.AccessibleName=name+": plugin";plugPick[s]=pick;row.Controls.Add(pick,1,0);
   pick.SelectedIndexChanged+=(o,e)=>{if(!refreshing)PickPlugin(slot);};Tip(pick,"The instrument "+name+" plays: NightClaw's own Surge XT, one installed in Windows' VST3 folders, or Browse for any .vst3. Changing it starts the new plugin on its own first sound.");
   var edit=Btn("Editor");edit.Dock=DockStyle.Fill;edit.Click+=(o,e)=>OpenPlugEditor(slot);plugEdit[s]=edit;row.Controls.Add(edit,2,0);Tip(edit,"Open "+name+"'s plugin in its own window: choose its patch there and shape it. What you set is kept with the scene and the project.");
   row.Controls.Add(TextLabel("Gain",10,Ui.Muted),3,0);
   var gain=new Fader{Minimum=-24,Maximum=12,Value=0,Dock=DockStyle.Fill,Margin=new Padding(4,6,4,6),AccessibleName=name+": gain",Accent=Bone};var gt=TextLabel("0 dB",10,Ui.Muted);
   gain.ValueChanged+=(o,e)=>{gt.Text=(gain.Value>0?"+":"")+gain.Value+" dB";if(!refreshing){Engine.pc_plug_gain_set(slot,gain.Value);Changed();}};plugGain[s]=gain;plugGainText[s]=gt;row.Controls.Add(gain,4,0);row.Controls.Add(gt,5,0);
   Tip(gain,"Its level against the other tracks, -24 to +12 dB: patches differ, so level one here. "+name+"'s own Level still sets the part.");
   var bend=new NumericUpDown{Minimum=1,Maximum=48,Value=2,Dock=DockStyle.Fill,BackColor=PanelColor,ForeColor=Bone,Font=Ui.Font(10),Margin=new Padding(4,8,4,4),AccessibleName=name+": bend range"};
   bend.ValueChanged+=(o,e)=>{if(!refreshing){Engine.pc_plug_bend_set(slot,(int)bend.Value);Changed();}};plugBend[s]=bend;row.Controls.Add(bend,6,0);
   Tip(bend,"The plugin's own pitch-bend range in semitones, as its patch sets it (Surge XT: the patch's Bend Up and Down, often 2). Set it the same here and the bend and vibrato reach it in tune.");
   var oct=Combo();oct.AccessibleName=name+": octave";foreach(var o in OctNames)oct.Items.Add(o);oct.SelectedIndex=2;plugOct[s]=oct;row.Controls.Add(oct,7,0);
   oct.SelectedIndexChanged+=(o,e)=>{if(!refreshing&&oct.SelectedIndex>=0){Engine.pc_plug_octave_set(slot,oct.SelectedIndex-2);Changed();RefreshPlugins();}};
   Tip(oct,"Where "+name+"'s notes reach its plugin: as written, or up to two octaves up or down. Surge's basses mostly play an octave or more under the note they get, so Sequence 2 starts one up. Notes held let go when it changes; the patch's level is measured again. Kept with the scene's sound and the project.");
   var st=TextLabel("",9,Ui.Muted);st.Margin=new Padding(3,0,3,0);   /* (one 9 pt line needs the whole 20 px row) */plugStatus[s]=st;row.Controls.Add(st,1,1);row.SetColumnSpan(st,7);
   root.Controls.Add(row,0,1+s);}
  var footRow=Table(2);footRow.Padding=new Padding(0);footRow.ColumnStyles.Add(new ColumnStyle(SizeType.Absolute,260));   /* (its text 188 px at 150%, beside its box) */footRow.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,100));
  plugLevels=new SoftToggle{Text="Even out patch levels",ForeColor=Bone,Font=Ui.Font(10),AutoSize=false,Dock=DockStyle.Fill,Checked=true,AccessibleName="Even out patch levels"};   /* (22 November 2026) */
  plugLevels.CheckedChanged+=(o,e)=>{if(refreshing)return;Engine.pc_plug_level_on_set(plugLevels.Checked?1:0);Changed();RefreshPlugins();};
  Tip(plugLevels,"Each patch's level is measured when you choose it (a held note on a hidden copy) and its track's level moved to match the track's first patch, at most 24 dB down or 12 up; each track's Gain still goes on top. A patch that dies away while held stays quiet on the Drone after its first seconds. Kept with the project.");
  footRow.Controls.Add(plugLevels,0,0);
  var foot=TextLabel("Level, Tone, envelope, sends, bend, Vibrato and the mod wheel reach each plugin.",9,Ui.Muted);   /* (one line beside the switch) */footRow.Controls.Add(foot,1,0);root.Controls.Add(footRow,0,5);
  plugResize=(parent,w,h)=>{try{var f=Control.FromHandle(parent) as Form;if(f!=null)f.ClientSize=new Size(w,h);}catch(Exception){}};
  Engine.pc_plug_editor_resized(plugResize);
  tabs.SelectedIndexChanged+=(o,e)=>{if(tabs.SelectedTab==plugTab)RefreshPlugins();};
 }
 // The installed plugins: Windows' VST3 folders (Common Files\VST3, the user's own), their .vst3 bundles and files,
 // one folder deep (vendors keep them in their own folder)
 void ScanPlugins(){plugFound.Clear();
  var roots=new List<string>{Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.CommonProgramFiles),"VST3"),Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"Programs","Common","VST3")};
  foreach(var r in roots){try{if(!Directory.Exists(r))continue;foreach(var e in Directory.GetFileSystemEntries(r)){AddFound(e);if(Directory.Exists(e)&&!e.EndsWith(".vst3",StringComparison.OrdinalIgnoreCase))foreach(var e2 in Directory.GetFileSystemEntries(e))AddFound(e2);}}catch(Exception){}}
  plugFound.Sort((a,b)=>string.Compare(Path.GetFileName(a),Path.GetFileName(b),StringComparison.OrdinalIgnoreCase));
 }
 void AddFound(string p){if(p.EndsWith(".vst3",StringComparison.OrdinalIgnoreCase)&&!plugFound.Contains(p))plugFound.Add(p);}
 static string PlugTitle(string p){return Path.GetFileNameWithoutExtension(p.TrimEnd('\\','/'));}
 void PickPlugin(int s){var pick=plugPick[s];string chosen=(string)pick.SelectedItem;string path;
  if(chosen==PlugNone)path="";
  else if(chosen==PlugOwnSurge)path=SurgePlugin;
  else if(chosen==PlugBrowse){using(var d=new OpenFileDialog{Filter="VST3 plugin|*.vst3",Title=tracks[s]+": a VST3 instrument"}){if(d.ShowDialog(this)!=DialogResult.OK){RefreshPlugins();return;}path=d.FileName;var dir=Path.GetDirectoryName(path);  // (a bundle's module: the bundle itself)
    for(var up=dir;up!=null;up=Path.GetDirectoryName(up))if(up.EndsWith(".vst3",StringComparison.OrdinalIgnoreCase)){path=up;break;}}}
  else{path=plugFound.Find(p=>PlugTitle(p)==chosen)??Engine.PlugPath(s);}
  if(path==Engine.PlugPath(s)&&Engine.pc_plug_status(s)==1){RefreshPlugins();return;}
  ClosePlugEditor(s);Cursor=Cursors.WaitCursor;
  try{if(path=="")Engine.pc_plug_clear(s);else if(Engine.PlugLoad(s,path)!=0)MessageBox.Show(this,PlugTitle(path)+": "+Engine.PlugError(s),tracks[s]+"'s plugin could not load");}
  finally{Cursor=Cursors.Default;}
  Changed();RefreshPlugins();RefreshEditor();}
 void OpenPlugEditor(int s){
  if(plugEditors[s]!=null){plugEditors[s].Activate();return;}
  if(Engine.pc_plug_status(s)!=1)return;
  var f=new Form{Text=tracks[s]+" — "+Engine.PlugName(s),Icon=Ui.AppIcon,FormBorderStyle=FormBorderStyle.FixedSingle,MaximizeBox=false,MinimizeBox=true,ShowInTaskbar=true,StartPosition=FormStartPosition.CenterParent,BackColor=Dark,ClientSize=new Size(800,500),KeyPreview=false};
  plugEditors[s]=f;
  f.Shown+=(o,e)=>{int w,h;if(Engine.pc_plug_editor_open(s,f.Handle,out w,out h)!=0){MessageBox.Show(this,Engine.PlugName(s)+" has no editor NightClaw can show.",tracks[s]);f.Close();return;}if(w>0&&h>0)f.ClientSize=new Size(w,h);Changed();};   // (its patch may change: the project too)
  f.FormClosing+=(o,e)=>{Engine.pc_plug_editor_close(s);};
  f.FormClosed+=(o,e)=>{plugEditors[s]=null;Engine.pc_plug_pull(s);RefreshKnobs();};   // (its patch and controls may have changed there)
  f.Show(this);}
 void ClosePlugEditor(int s){var f=plugEditors[s];if(f!=null){f.Close();plugEditors[s]=null;}}
 void ClosePlugEditors(){for(int s=0;s<4;s++)ClosePlugEditor(s);}
 bool IsOwnSurge(string p){return p!=""&&string.Equals(Path.GetFullPath(p).TrimEnd('\\','/'),Path.GetFullPath(SurgePlugin).TrimEnd('\\','/'),StringComparison.OrdinalIgnoreCase);}
 void RefreshPlugins(){if(plugTab==null)return;bool was=refreshing;refreshing=true;bool own=Directory.Exists(SurgePlugin);
  plugLevels.Checked=Engine.pc_plug_level_on()!=0;
  for(int s=0;s<4;s++){
   int status=Engine.pc_plug_status(s);string path=Engine.PlugPath(s);var pick=plugPick[s];bool ownSurge=IsOwnSurge(path);
   pick.Items.Clear();if(!SurgeOn)pick.Items.Add(PlugNone);if(own)pick.Items.Add(PlugOwnSurge);foreach(var p in plugFound)pick.Items.Add(PlugTitle(p));
   if(path!=""&&!ownSurge&&!plugFound.Contains(path))pick.Items.Add(PlugTitle(path));
   pick.Items.Add(PlugBrowse);pick.SelectedItem=path==""?(SurgeOn?null:PlugNone):ownSurge?PlugOwnSurge:PlugTitle(path);
   plugEdit[s].Enabled=status==1;
   plugGain[s].Value=Engine.pc_plug_gain_get(s);plugGainText[s].Text=(plugGain[s].Value>0?"+":"")+plugGain[s].Value+" dB";
   plugBend[s].Maximum=Engine.pc_plug_mapped(s)!=0?24:48;   /* (Surge's own bend range: at most 24) */
   plugBend[s].Value=Math.Max(1,Math.Min((int)plugBend[s].Maximum,Engine.pc_plug_bend_get(s)));
   plugOct[s].SelectedIndex=Math.Max(0,Math.Min(4,Engine.pc_plug_octave_get(s)+2));
   bool plays=Engine.pc_get(Engine.pc_voice_param(s))==Engine.pc_plug_voice(s)||SurgeOn;string patch=status==1?Engine.PlugPatch(s):"";
   double trim=Engine.pc_plug_trim(s);string evened=status==1&&Engine.pc_plug_level_on()!=0&&trim>-998?" · level evened "+(trim>0?"+":trim<0?"−":"")+Math.Abs(trim).ToString("0.0")+" dB":"";
   plugStatus[s].ForeColor=status==2?Red:Ui.Muted;
   plugStatus[s].Text=status==0?(SurgeOn?"Empty: silent. Choose Surge XT or another plugin.":"Empty: choose a plugin."):status==2?"Not loaded: "+Engine.PlugError(s)+". Its saved sound is kept; install it, or choose it again.":
    Engine.PlugName(s)+(Engine.PlugVendor(s)!=""?" by "+Engine.PlugVendor(s):"")+(patch!=""?" · "+patch:"")+evened+(plays?" · playing":"")+(Engine.pc_plug_has_bend(s)==0?" · takes no pitch bend":"");
   if(status!=1&&plugEditors[s]!=null)ClosePlugEditor(s);}
  refreshing=was;}
}
