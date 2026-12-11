// SPDX-License-Identifier: GPL-3.0-only
using System;using System.Collections.Generic;using System.Drawing;using System.IO;using System.Windows.Forms;
// The melodic parts' plugins (20 November 2026; on the Parts page since the UI pass, 11 December 2026): each melodic part
// (the Drone, Sequence, Lead, Sequence 2) has a slot. With Surge XT as the engine each slot holds NightClaw's own Surge;
// another VST3 instrument (RipplerX, any other) can take a part's place. For the part chosen in the mixer: the plugin
// (NightClaw's Surge, the ones installed in Windows' VST3 folders, or any .vst3 file), its own editor, its Gain against
// the other sounds and its bend range (as set in the plugin, so the Lead's pitch bend and vibrato reach it in tune), and
// its octave (25 November 2026: its notes moved, -2..+2; Sequence 2 starts one up, as Surge's basses play under the note
// they're given). Everything is kept with the project, each scene's sound too.
partial class NightClaw {
 ComboBox plugPick,plugBend,plugOct;Button plugEdit;Fader plugGain;Label plugGainText,plugStatus;readonly Form[] plugEditors=new Form[4];
 readonly List<string> plugFound=new List<string>();CheckBox plugLevels;
 static Engine.PlugResize plugResize;   // (kept: the engine holds it)
 static readonly string[] OctNames={"−2 oct","−1 oct","0 oct","+1 oct","+2 oct"};
 const string PlugNone="(empty)",PlugBrowse="Browse for a .vst3…",PlugOwnSurge="Surge XT (NightClaw's)";
 // the Sound card's plugin rows (the card's rows 1 and 5 to 8; LayoutVoiceRow shows them for a melodic part)
 void BuildPluginRows(){
  ScanPlugins();
  var pickRow=Columns(114,-100);pickRow.Controls.Add(TextLabel("Plugin",12,Bone),0,0);plugPick=Combo();plugPick.AccessibleName="Plugin";pickRow.Controls.Add(plugPick,1,0);right.Controls.Add(pickRow,0,1);soundRowControls[1]=pickRow;
  plugPick.SelectedIndexChanged+=(o,e)=>{if(!refreshing&&selected<4)PickPlugin(selected);};Tip(plugPick,"The instrument this part plays: NightClaw's own Surge XT, one installed in Windows' VST3 folders, or Browse for any .vst3. Changing it starts the new plugin on its own first sound.");
  var editRow=Columns(114,-100);plugEdit=Btn("Open editor");plugEdit.Dock=DockStyle.Fill;plugEdit.Click+=(o,e)=>{if(selected<4)OpenPlugEditor(selected);};editRow.Controls.Add(plugEdit,1,0);right.Controls.Add(editRow,0,5);soundRowControls[5]=editRow;
  Tip(plugEdit,"Open this part's plugin in its own window (Surge: its patch browser, oscillators, filters, envelopes and effects). What you set there is kept with the scene and the project.");
  var gainRow=Columns(114,-100,70);gainRow.Controls.Add(TextLabel("Gain",12,Bone),0,0);plugGain=new Fader{Minimum=-24,Maximum=12,Value=0,Dock=DockStyle.Fill,Margin=new Padding(4,2,4,2),AccessibleName="Plugin gain",Accent=Bone};plugGainText=TextLabel("0 dB",12,Ui.Muted);plugGainText.TextAlign=ContentAlignment.MiddleRight;
  plugGain.ValueChanged+=(o,e)=>{plugGainText.Text=(plugGain.Value>0?"+":"")+plugGain.Value+" dB";if(!refreshing&&selected<4){Engine.pc_plug_gain_set(selected,plugGain.Value);Changed();}};gainRow.Controls.Add(plugGain,1,0);gainRow.Controls.Add(plugGainText,2,0);right.Controls.Add(gainRow,0,6);soundRowControls[6]=gainRow;
  Tip(plugGain,"Its level against the other parts, -24 to +12 dB: patches differ, so level one here. The part's own mixer fader still sets the part.");
  var octRow=Columns(114,-50,114,-50);octRow.Controls.Add(TextLabel("Octave",12,Bone),0,0);plugOct=Combo();plugOct.AccessibleName="Octave";foreach(var o in OctNames)plugOct.Items.Add(o);plugOct.SelectedIndex=2;octRow.Controls.Add(plugOct,1,0);
  plugOct.SelectedIndexChanged+=(o,e)=>{if(!refreshing&&plugOct.SelectedIndex>=0&&selected<4){Engine.pc_plug_octave_set(selected,plugOct.SelectedIndex-2);Changed();RefreshPlugins();}};
  Tip(plugOct,"Where this part's notes reach its plugin: as written, or up to two octaves up or down. Surge's basses mostly play an octave or more under the note they get, so Sequence 2 starts one up. Notes held let go when it changes; the patch's level is measured again. Kept with the scene's sound and the project.");
  octRow.Controls.Add(TextLabel("Bend range",12,Bone),2,0);plugBend=Combo();plugBend.AccessibleName="Bend range";octRow.Controls.Add(plugBend,3,0);right.Controls.Add(octRow,0,7);soundRowControls[7]=octRow;
  plugBend.SelectedIndexChanged+=(o,e)=>{if(!refreshing&&plugBend.SelectedIndex>=0&&selected<4){Engine.pc_plug_bend_set(selected,plugBend.SelectedIndex+1);Changed();}};
  Tip(plugBend,"The plugin's own pitch-bend range in semitones (st), as its patch sets it (Surge XT: the patch's Bend Up and Down, often 2). Set it the same here and the bend and vibrato reach it in tune.");
  plugStatus=Hint("");right.Controls.Add(plugStatus,0,8);soundRowControls[8]=plugStatus;
  plugLevels.CheckedChanged+=(o,e)=>{if(refreshing)return;Engine.pc_plug_level_on_set(plugLevels.Checked?1:0);Changed();RefreshPlugins();};   /* (22 November 2026: the switch beside the part's name, for every part) */
  Tip(plugLevels,"For every melodic part: each patch's level is measured when you choose it (a held note on a hidden copy) and its part's level moved to match the part's first patch, at most 24 dB down or 12 up; each part's Gain still goes on top. A patch that dies away while held stays quiet on the Drone after its first seconds. Kept with the project.");
 }
 void FinishPlugins(){plugResize=(parent,w,h)=>{try{var f=Control.FromHandle(parent) as Form;if(f!=null)f.ClientSize=new Size(w,h);}catch(Exception){}};Engine.pc_plug_editor_resized(plugResize);}
 // The installed plugins: Windows' VST3 folders (Common Files\VST3, the user's own), their .vst3 bundles and files,
 // one folder deep (vendors keep them in their own folder)
 void ScanPlugins(){plugFound.Clear();
  var roots=new List<string>{Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.CommonProgramFiles),"VST3"),Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"Programs","Common","VST3")};
  foreach(var r in roots){try{if(!Directory.Exists(r))continue;foreach(var e in Directory.GetFileSystemEntries(r)){AddFound(e);if(Directory.Exists(e)&&!e.EndsWith(".vst3",StringComparison.OrdinalIgnoreCase))foreach(var e2 in Directory.GetFileSystemEntries(e))AddFound(e2);}}catch(Exception){}}
  plugFound.Sort((a,b)=>string.Compare(Path.GetFileName(a),Path.GetFileName(b),StringComparison.OrdinalIgnoreCase));
 }
 void AddFound(string p){if(p.EndsWith(".vst3",StringComparison.OrdinalIgnoreCase)&&!plugFound.Contains(p))plugFound.Add(p);}
 static string PlugTitle(string p){return Path.GetFileNameWithoutExtension(p.TrimEnd('\\','/'));}
 void PickPlugin(int s){var pick=plugPick;string chosen=(string)pick.SelectedItem;string path;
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
  var f=new Form{Text=tracks[s]+" — "+Engine.PlugName(s),FormBorderStyle=FormBorderStyle.FixedSingle,MaximizeBox=false,MinimizeBox=true,ShowInTaskbar=true,StartPosition=FormStartPosition.CenterParent,BackColor=Dark,ClientSize=new Size(800,500),KeyPreview=false};
  plugEditors[s]=f;
  f.Shown+=(o,e)=>{int w,h;if(Engine.pc_plug_editor_open(s,f.Handle,out w,out h)!=0){MessageBox.Show(this,Engine.PlugName(s)+" has no editor NightClaw can show.",tracks[s]);f.Close();return;}if(w>0&&h>0)f.ClientSize=new Size(w,h);Changed();};   // (its patch may change: the project too)
  f.FormClosing+=(o,e)=>{Engine.pc_plug_editor_close(s);};
  f.FormClosed+=(o,e)=>{plugEditors[s]=null;Engine.pc_plug_pull(s);RefreshKnobs();};   // (its patch and controls may have changed there)
  f.Show(this);}
 void ClosePlugEditor(int s){var f=plugEditors[s];if(f!=null){f.Close();plugEditors[s]=null;}}
 void ClosePlugEditors(){for(int s=0;s<4;s++)ClosePlugEditor(s);}
 bool IsOwnSurge(string p){return p!=""&&string.Equals(Path.GetFullPath(p).TrimEnd('\\','/'),Path.GetFullPath(SurgePlugin).TrimEnd('\\','/'),StringComparison.OrdinalIgnoreCase);}
 void RefreshPlugins(){if(plugPick==null)return;bool was=refreshing;refreshing=true;bool own=Directory.Exists(SurgePlugin);
  plugLevels.Checked=Engine.pc_plug_level_on()!=0;
  for(int k=0;k<4;k++)if(Engine.pc_plug_status(k)!=1&&plugEditors[k]!=null)ClosePlugEditor(k);
  int s=selected;if(s>=4){refreshing=was;return;}   /* (the plugin rows are hidden for the other parts) */
  int status=Engine.pc_plug_status(s);string path=Engine.PlugPath(s);bool ownSurge=IsOwnSurge(path);
  plugPick.BeginUpdate();plugPick.Items.Clear();if(!SurgeOn)plugPick.Items.Add(PlugNone);if(own)plugPick.Items.Add(PlugOwnSurge);foreach(var p in plugFound)plugPick.Items.Add(PlugTitle(p));
  if(path!=""&&!ownSurge&&!plugFound.Contains(path))plugPick.Items.Add(PlugTitle(path));
  plugPick.Items.Add(PlugBrowse);plugPick.EndUpdate();plugPick.SelectedItem=path==""?(SurgeOn?null:PlugNone):ownSurge?PlugOwnSurge:PlugTitle(path);
  plugEdit.Enabled=status==1;plugEdit.Text=ownSurge?"Open Surge editor":"Open plugin editor";
  plugGain.Value=Engine.pc_plug_gain_get(s);plugGainText.Text=(plugGain.Value>0?"+":"")+plugGain.Value+" dB";
  int most=Engine.pc_plug_mapped(s)!=0?24:48;   /* (Surge's own bend range: at most 24) */
  if(plugBend.Items.Count!=most){plugBend.BeginUpdate();plugBend.Items.Clear();for(int st=1;st<=most;st++)plugBend.Items.Add(st+" st");plugBend.EndUpdate();}
  plugBend.SelectedIndex=Math.Max(1,Math.Min(most,Engine.pc_plug_bend_get(s)))-1;
  plugOct.SelectedIndex=Math.Max(0,Math.Min(4,Engine.pc_plug_octave_get(s)+2));
  bool plays=Engine.pc_get(Engine.pc_voice_param(s))==Engine.pc_plug_voice(s)||SurgeOn;string patch=status==1?Engine.PlugPatch(s):"";
  double trim=Engine.pc_plug_trim(s);string evened=status==1&&Engine.pc_plug_level_on()!=0&&trim>-998?" · level evened "+(trim>0?"+":trim<0?"−":"")+Math.Abs(trim).ToString("0.0")+" dB":"";
  plugStatus.ForeColor=status==2?Red:Ui.Muted;
  plugStatus.Text=status==0?(SurgeOn?"Empty: silent. Choose Surge XT or another plugin.":"Empty: choose a plugin."):status==2?"Not loaded: "+Engine.PlugError(s)+". Its saved sound is kept; install it, or choose it again.":
   Engine.PlugName(s)+(Engine.PlugVendor(s)!=""?" by "+Engine.PlugVendor(s):"")+(patch!=""?" · "+patch:"")+evened+(plays?" · playing":"")+(Engine.pc_plug_has_bend(s)==0?" · takes no pitch bend":"");
  refreshing=was;}
}
