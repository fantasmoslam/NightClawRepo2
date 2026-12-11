// SPDX-License-Identifier: GPL-3.0-only
using System;using System.IO;using System.Text;using System.Linq;using System.Drawing;using System.Drawing.Drawing2D;using System.Windows.Forms;
using System.Collections.Generic;using System.Collections.Concurrent;using System.Threading;
// The Creatures page's Designer (stage 1, 5 December 2026; the SAURUS tab's Creatures view until the UI pass): the creature designer.
//  Left: your creatures (each a .saurus file in Documents\NightClaw\SAURUS\Creatures), + New creature, the sources (the
//  Library's recordings and the mic's Takes; the SAURUS throat and noise are made), Open folder, and the mic (its input,
//  meter, Record and Stop; a take is saved as a WAV in Takes, nothing monitored).
//  Middle: the four layers (Body, Character, Detail, Breath), each a lane with its stretch of its source; the chosen one
//  open, its waveform zoomed with the wheel, its in and out points dragged. Below, the chosen layer's Source and Sound, and
//  the Call shape (pitch, loudness, size, brightness over the call; the Character layer and those that follow it).
//  Right: the render (Takes, Variation, Render with its progress) and Audition (a take on its own, outside the scene).
// A design is saved as it changes. Rendering and decoding run on one thread of their own, never the window's.
partial class NightClaw {
 SoftTabs saurusViews;TabPage creaturesPage,classicPage;SoftToggle legacyToggle;
 ListBox creatureList;Label micStatus,renderStatus,takesLabel,variationLabel;Button newCreature,openFolder,recordButton,renderButton,auditionButton,onsetBack,onsetNext;
 SoftCombo micDevice,auditionTake,layerKind,layerItem,layerChannel;MeterBar micMeter,renderBar;Fader takesFader,variationFader;LaneView lanes;SoftTabs layerViews;CurveView curveView;
 readonly StepToggle[] curveButtons=new StepToggle[4];SoftToggle reverseToggle,followToggle,varispeedToggle;
 readonly List<DesignRow> designRows=new List<DesignRow>();
 sealed class DesignRow {public SliderRow Row;public int Field;public Func<int,int> ToField,FromField;}
 Designs.Entry editing;int desH=-1,selLayer=Designs.Character;bool rendering,designDirty,recording;System.Windows.Forms.Timer saveTimer;
 readonly Dictionary<string,Designs.Audio> sourceAudio=new Dictionary<string,Designs.Audio>();readonly HashSet<string> sourceLoading=new HashSet<string>();readonly bool[] freshSource=new bool[4];
 SdWorker sdWorker;Designs.Entry renderingEntry;string renderMessage="";
 sealed class SdWorker {   // (one thread, in order: a source freed after any render that reads it)
  readonly BlockingCollection<Action> jobs=new BlockingCollection<Action>();
  public SdWorker(){var t=new Thread(()=>{foreach(var job in jobs.GetConsumingEnumerable())try{job();}catch{}}){IsBackground=true,Name="SAURUS designer"};t.Start();}
  public void Post(Action job){jobs.Add(job);}
 }
 void OnWindow(Action a){try{if(!IsDisposed&&IsHandleCreated)BeginInvoke(a);}catch(InvalidOperationException){}}
 // ---- the Creatures page: its header (the two views and the legacy switch), the Designer and Classic (SAURUS's own controls)
 TabPage BuildSaurusShell(){
  saurusTab=new TabPage("Creatures"){BackColor=Dark};tabs.TabPages.Add(saurusTab);
  var shell=Card(1);shell.RowCount=2;shell.RowStyles.Add(new RowStyle(SizeType.Absolute,44));shell.RowStyles.Add(new RowStyle(SizeType.Percent,100));saurusTab.Controls.Add(shell);
  saurusViews=new SoftTabs{Dock=DockStyle.Fill,AccessibleName="Creatures views"};saurusViews.HideHeaders();creaturesPage=new TabPage("Designer"){BackColor=PanelColor};classicPage=new TabPage("Classic"){BackColor=PanelColor};saurusViews.TabPages.AddRange(new[]{creaturesPage,classicPage});
  var head=Table(3);head.Padding=new Padding(0);head.ColumnStyles.Add(new ColumnStyle(SizeType.Absolute,250));head.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,100));head.ColumnStyles.Add(new ColumnStyle(SizeType.Absolute,270));PercentRows(head,1);
  var strip=new PageStrip(saurusViews){Dock=DockStyle.Fill,AccessibleName="Creatures views",Margin=new Padding(3,2,3,2)};head.Controls.Add(strip,0,0);Tip(strip,"Designer: design your own creatures from recordings, your mic, the SAURUS throat and noise. Classic: SAURUS's controls on the dinosaur voices and the legacy creatures.");
  legacyToggle=new SoftToggle{Text="Show legacy creatures",Dock=DockStyle.Fill,Checked=AppSettings.Get("show_legacy","0")=="1"};legacyToggle.CheckedChanged+=(o,e)=>{AppSettings.Set("show_legacy",legacyToggle.Checked?"1":"0");if(!refreshing)RefreshCast();};head.Controls.Add(legacyToggle,2,0);Tip(legacyToggle,"Show the 43 synthesized creatures from before the designer in the creature lists (the Creature calls' creature, Creature 2 and Creature 3). Scenes that use one still play it while they are hidden. The pads always play the first eight. NightClaw remembers this.");
  shell.Controls.Add(head,0,0);shell.Controls.Add(saurusViews,0,1);
  saurusViews.SelectedIndexChanged+=(o,e)=>{if(saurusViews.SelectedTab==classicPage)RefreshSaurus();else RefreshDesigner();MicFollowPage();};
  BuildCreatures();return classicPage;}
 bool ShowLegacy{get{return legacyToggle==null||legacyToggle.Checked;}}
 // ---- the creature lists' entries: none, a legacy creature, a designed one (by its engine id), and the two headings
 sealed class CreatureItem {public int Kind,Value;public string Text;public override string ToString(){return Text;}}   // (Kind 0 none, 1 legacy, 2 designed, 3 a heading)
 void FillCreatures(ComboBox c,int slot){bool was=refreshing;refreshing=true;c.BeginUpdate();try{c.Items.Clear();
  int des=Engine.pc_des_slot_get(slot),legacy=slot==0?Engine.pc_get(Engine.pc_voice_param(6)):Engine.pc_cast_get(slot);object pick=null;
  if(slot>0){var none=new CreatureItem{Kind=0,Value=-1,Text="None"};c.Items.Add(none);if(des<0&&legacy<0)pick=none;}
  var designed=Designs.Choosable();var missing=des>=0&&Designs.ById(des)!=null&&!Designs.ById(des).HasFile?Designs.ById(des):null;
  if(designed.Count>0||missing!=null)c.Items.Add(new CreatureItem{Kind=3,Value=-1,Text="Designed"});
  foreach(var d in designed){var it=new CreatureItem{Kind=2,Value=d.Id,Text=d.Name+(d.State=="Not rendered"?" (not rendered)":"")};c.Items.Add(it);if(d.Id==des)pick=it;}
  if(missing!=null){var it=new CreatureItem{Kind=2,Value=missing.Id,Text=missing.Name+" (Missing)"};c.Items.Add(it);pick=it;}
  bool listAll=ShowLegacy;if(listAll||des<0&&legacy>=0)c.Items.Add(new CreatureItem{Kind=3,Value=-1,Text="Legacy"});
  for(int k=0;k<Engine.pc_creature_count();k++)if(listAll||des<0&&k==legacy){var it=new CreatureItem{Kind=1,Value=k,Text=Engine.CreatureName(k)};c.Items.Add(it);if(des<0&&k==legacy)pick=it;}
  c.SelectedItem=pick;c.Tag=pick;}finally{c.EndUpdate();refreshing=was;}}
 // a choice in a creature list: a heading puts the list back; else the slot takes it (Changed, the lists again)
 void ChooseCreature(ComboBox c,int slot){var it=c.SelectedItem as CreatureItem;if(refreshing||it==null)return;
  if(it.Kind==3){bool was=refreshing;refreshing=true;c.SelectedItem=c.Tag;refreshing=was;return;}
  if(it.Kind==2)Engine.pc_des_slot_set(slot,it.Value);else if(slot==0)Engine.pc_set(Engine.pc_voice_param(6),it.Value);else Engine.pc_cast_set(slot,it.Kind==0?-1:it.Value);
  c.Tag=it;Changed();BeginInvoke((Action)RefreshCast);}   /* (the lists filled again once this choice is done with) */
 string SlotCreatureName(int slot){int des=Engine.pc_des_slot_get(slot);if(des>=0){var e=Designs.ById(des);return Engine.DesName(des)+(e!=null&&!e.HasFile?" (Missing)":"");}int c=slot==0?Engine.pc_get(Engine.pc_voice_param(6)):Engine.pc_cast_get(slot);return c>=0?Engine.CreatureName(c):"None";}
 // ---- the Creatures sub-tab
 static Label Heading(string text){var l=TextLabel(text,12,Bone);l.Font=Ui.Font(12,true);return l;}
 void BuildCreatures(){
  sdWorker=new SdWorker();string folderError=Designs.Ensure();Designs.Scan();
  saveTimer=new System.Windows.Forms.Timer{Interval=600};saveTimer.Tick+=(o,e)=>{saveTimer.Stop();SaveDesignNow();};
  var page=Table(3);page.Padding=new Padding(0);page.ColumnStyles.Add(new ColumnStyle(SizeType.Absolute,174));page.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,100));page.ColumnStyles.Add(new ColumnStyle(SizeType.Absolute,174));   /* (the side columns narrower since the page rail: the middle's layer rows need the room) */PercentRows(page,1);creaturesPage.Controls.Add(page);
  // the left: creatures, sources, mic
  var left=Table(1);left.Padding=new Padding(0,0,6,0);left.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,100));int[] rows={24,-1,36,36,24,36,12,36};left.RowCount=rows.Length;foreach(int h in rows)left.RowStyles.Add(h<0?new RowStyle(SizeType.Percent,100):new RowStyle(SizeType.Absolute,h));page.Controls.Add(left,0,0);
  left.Controls.Add(Heading("Your creatures"),0,0);
  creatureList=new SoftList{Dock=DockStyle.Fill,AccessibleName="Your creatures"};creatureList.DrawItem+=DrawCreatureItem;creatureList.SelectedIndexChanged+=(o,e)=>{if(!refreshing)OpenDesign(creatureList.SelectedItem as Designs.Entry);};left.Controls.Add(creatureList,0,1);Tip(creatureList,"Your designed creatures, each a .saurus file in the SAURUS folder's Creatures, shared by every project. Choose one to edit it. Not rendered: render it to hear it. Changed: edited since its last render, which is what plays. Missing: a project uses it but its file is gone; it stays silent.");
  newCreature=Btn("+ New creature");newCreature.Dock=DockStyle.Fill;newCreature.Click+=(o,e)=>NewCreature();left.Controls.Add(newCreature,0,2);Tip(newCreature,"Start a new creature: give it a name, then choose a source for its layers.");
  openFolder=Btn("Open folder");openFolder.Dock=DockStyle.Fill;openFolder.Click+=(o,e)=>{Designs.Ensure();try{System.Diagnostics.Process.Start(Designs.Root);}catch(Exception x){MessageBox.Show(this,x.Message,"Could not open the folder");}};left.Controls.Add(openFolder,0,3);Tip(openFolder,"Open the SAURUS folder (Documents\\NightClaw\\SAURUS): copy recordings (WAV, MP3 or FLAC) into Library; your mic takes are in Takes, your creatures in Creatures. A layer's Source lists them, with the SAURUS throat and noise. Nothing in it goes into the project file.");
  var micHead=Table(2);micHead.Padding=new Padding(0);micHead.ColumnStyles.Add(new ColumnStyle(SizeType.Absolute,48));micHead.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,100));PercentRows(micHead,1);micHead.Controls.Add(Heading("Mic"),0,0);micStatus=TextLabel("",9,Ui.Muted);micStatus.TextAlign=ContentAlignment.MiddleRight;micHead.Controls.Add(micStatus,1,0);left.Controls.Add(micHead,0,4);
  micDevice=new SoftCombo{Dock=DockStyle.Fill,AccessibleName="Mic input"};micDevice.SelectedIndexChanged+=(o,e)=>{if(!refreshing&&!recording)MicFollowPage();};left.Controls.Add(micDevice,0,5);Tip(micDevice,"The input to record from. Choosing one starts its level meter while this page is open. Off: the mic is closed.");
  micMeter=new MeterBar{Dock=DockStyle.Fill,AccessibleName="Mic level",Margin=new Padding(4,3,4,3)};left.Controls.Add(micMeter,0,6);
  recordButton=Btn("Record");recordButton.Dock=DockStyle.Fill;recordButton.Click+=(o,e)=>ToggleRecord();left.Controls.Add(recordButton,0,7);ReloadMics();Tip(recordButton,"Record a take from the mic (at most ten minutes). Stop saves it as a WAV in Takes, where it is listed as a source. Nothing is played while you record.");
  // the middle: the lanes, then the chosen layer's Source and Sound, and the Call shape
  var mid=Table(1);mid.Padding=new Padding(0);mid.RowCount=3;mid.RowStyles.Add(new RowStyle(SizeType.Percent,100));mid.RowStyles.Add(new RowStyle(SizeType.Absolute,34));mid.RowStyles.Add(new RowStyle(SizeType.Absolute,124));page.Controls.Add(mid,1,0);
  lanes=new LaneView{Dock=DockStyle.Fill,AccessibleName="Layers",Info=LaneOf,Margin=new Padding(3)};lanes.SelectedChanged+=l=>{selLayer=l;RefreshLayerControls();};lanes.Trimmed+=(l,a,b)=>{if(desH<0)return;Engine.pc_sd_set(desH,l,Designs.In,a);Engine.pc_sd_set(desH,l,Designs.Out,b);DesignChanged(false);};mid.Controls.Add(lanes,0,0);
  Tip(lanes,"The creature's four layers, each a stretch of its source. Click a layer to open it. On the open layer: drag to choose the stretch (at most 30 s), drag its red lines to move the in and out points, turn the wheel to zoom, Shift and the wheel to move along, double-click to see all of it. The yellow ticks mark loud events.");
  layerViews=new SoftTabs{Dock=DockStyle.Fill,AccessibleName="Layer views"};layerViews.HideHeaders();var srcPage=new TabPage("Source"){BackColor=PanelColor};var levelPage=new TabPage("Level"){BackColor=PanelColor};var pitchPage=new TabPage("Pitch"){BackColor=PanelColor};var shapePage=new TabPage("Call shape"){BackColor=PanelColor};layerViews.TabPages.AddRange(new[]{srcPage,levelPage,pitchPage,shapePage});
  var strip=new PageStrip(layerViews){Dock=DockStyle.Fill,AccessibleName="Layer views",Margin=new Padding(3,2,3,2)};mid.Controls.Add(strip,0,1);mid.Controls.Add(layerViews,0,2);Tip(strip,"The open layer's Source, its Level (and cuts, gate and limit) and Pitch (and size), and the creature's Call shape.");
  BuildSourcePage(srcPage);BuildLevelPage(levelPage);BuildPitchPage(pitchPage);BuildShapePage(shapePage);
  // the right: the render and Audition
  var right=Table(1);right.Padding=new Padding(6,0,0,0);right.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,100));int[] rr={22,26,22,26,36,10,-1,36,36};right.RowCount=rr.Length;foreach(int h in rr)right.RowStyles.Add(h<0?new RowStyle(SizeType.Percent,100):new RowStyle(SizeType.Absolute,h));page.Controls.Add(right,2,0);
  takesLabel=TextLabel("",10,Bone);right.Controls.Add(takesLabel,0,0);takesFader=new Fader{Minimum=1,Maximum=8,Value=4,Dock=DockStyle.Fill,Accent=Bone,AccessibleName="Takes",Margin=new Padding(0,2,0,2)};takesFader.ValueChanged+=(o,e)=>{takesLabel.Text="Takes: "+takesFader.Value;if(!refreshing&&desH>=0){Engine.pc_sd_set(desH,-1,Designs.TakesField,takesFader.Value);DesignChanged(false);}};right.Controls.Add(takesFader,0,1);Tip(takesFader,"How many takes to render, 1 to 8. In a scene each call plays one, never the same twice in a row.");
  variationLabel=TextLabel("",10,Bone);right.Controls.Add(variationLabel,0,2);variationFader=new Fader{Minimum=0,Maximum=100,Value=25,Dock=DockStyle.Fill,Accent=Bone,AccessibleName="Variation",Margin=new Padding(0,2,0,2)};variationFader.ValueChanged+=(o,e)=>{variationLabel.Text="Variation: "+variationFader.Value+"%";if(!refreshing&&desH>=0){Engine.pc_sd_set(desH,-1,Designs.Variation,variationFader.Value);DesignChanged(false);}};right.Controls.Add(variationFader,0,3);Tip(variationFader,"How much the takes differ from each other: small changes of pitch, timing and the layers' balance. Take 1 is always the design exactly. The same settings always render the same takes.");
  renderButton=Btn("Render");renderButton.Dock=DockStyle.Fill;renderButton.ForeColor=Red;renderButton.Click+=(o,e)=>RenderOrCancel();right.Controls.Add(renderButton,0,4);Tip(renderButton,"Render the creature's takes (in the background; the music plays on). What plays in the scenes is always the last render. Press again to cancel.");
  renderBar=new MeterBar{Dock=DockStyle.Fill,AccessibleName="Render progress",Margin=new Padding(2,3,2,3)};right.Controls.Add(renderBar,0,5);
  renderStatus=TextLabel("",9,Ui.Muted);renderStatus.TextAlign=ContentAlignment.TopLeft;renderStatus.AutoEllipsis=false;right.Controls.Add(renderStatus,0,6);
  auditionTake=new SoftCombo{Dock=DockStyle.Fill,AccessibleName="Take to audition"};right.Controls.Add(auditionTake,0,7);Tip(auditionTake,"Which take Audition plays: any (one at random, never the one before) or a take by number.");
  auditionButton=Btn("Audition");auditionButton.Dock=DockStyle.Fill;auditionButton.Click+=(o,e)=>Audition();right.Controls.Add(auditionButton,0,8);Tip(auditionButton,"Play a take on its own, outside the scene (no distance, reverb or Call tone), through the Master level. Press again to stop.");
  if(folderError!="")renderMessage="The SAURUS folder could not be made: "+folderError;
  RefreshDesignList();var first=Designs.Choosable().FirstOrDefault();if(first!=null)SelectDesign(first);else RefreshDesigner();}
 void BuildSourcePage(TabPage p){var t=Table(1);t.Padding=new Padding(0,3,0,0);t.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,100));t.RowCount=3;t.RowStyles.Add(new RowStyle(SizeType.Absolute,38));t.RowStyles.Add(new RowStyle(SizeType.Absolute,28));t.RowStyles.Add(new RowStyle(SizeType.Absolute,38));   /* (within the page's 109 px at every size) */p.Controls.Add(t);
  var row=Table(3);row.Padding=new Padding(0);row.ColumnStyles.Add(new ColumnStyle(SizeType.Absolute,160));row.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,100));row.ColumnStyles.Add(new ColumnStyle(SizeType.Absolute,104));PercentRows(row,1);t.Controls.Add(row,0,0);
  layerKind=new SoftCombo{Dock=DockStyle.Fill,AccessibleName="Layer source"};layerKind.Items.AddRange(new object[]{"No source","Library","Takes","SAURUS throat","Noise"});layerKind.SelectedIndexChanged+=(o,e)=>{if(!refreshing&&desH>=0&&layerKind.SelectedIndex>=0)SetSourceKind(layerKind.SelectedIndex);};row.Controls.Add(layerKind,0,0);Tip(layerKind,"Where this layer's sound comes from: a recording in the Library, a mic take, the SAURUS throat (a legacy creature's call, played by the synth) or noise.");
  layerItem=new SoftCombo{Dock=DockStyle.Fill,AccessibleName="Layer source item"};layerItem.SelectedIndexChanged+=(o,e)=>{if(!refreshing&&desH>=0&&layerItem.SelectedIndex>=0)SetSourceItem();};row.Controls.Add(layerItem,1,0);Tip(layerItem,"The recording or take, the legacy creature whose throat sings, or the noise's colour (white, pink or brown).");
  layerChannel=new SoftCombo{Dock=DockStyle.Fill,AccessibleName="Layer channel"};layerChannel.Items.AddRange(new object[]{"Mixed","Left","Right"});layerChannel.SelectedIndexChanged+=(o,e)=>{if(!refreshing&&desH>=0&&layerChannel.SelectedIndex>=0){Engine.pc_sd_set(desH,selLayer,Designs.Channel,layerChannel.SelectedIndex);DesignChanged(true);}};row.Controls.Add(layerChannel,2,0);Tip(layerChannel,"A stereo recording: both channels mixed, or only the left or the right.");
  var throat=Table(3);throat.Padding=new Padding(0);foreach(float w in new[]{30f,33f,37f})throat.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,w));PercentRows(throat,1);t.Controls.Add(throat,0,1);
  string[] names={"Note","Hold","Length"};int[] fields={Designs.Note,Designs.Hold,Designs.Length};string[] help={"The throat's note: how high the legacy creature calls.","How long the throat holds its call before letting go.","Noise: how long it lasts. The throat: the longest its call may ring."};
  int[] labelW={56,56,76},valueW={48,64,64};for(int i=0;i<3;i++){var cell=CompactTable(labelW[i],1,valueW[i]);throat.Controls.Add(cell,i,0);int f=fields[i];AddDesignRow(cell,0,names[i],f,null,null,f==Designs.Note?(Func<int,string>)(v=>NoteName(v)):v=>Seconds(v));Tip(designRows[designRows.Count-1].Row.Bar,help[i]);}
  var bottom=Table(4);bottom.Padding=new Padding(0);bottom.ColumnStyles.Add(new ColumnStyle(SizeType.Absolute,130));bottom.ColumnStyles.Add(new ColumnStyle(SizeType.Absolute,176));bottom.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,100));bottom.ColumnStyles.Add(new ColumnStyle(SizeType.Absolute,96));PercentRows(bottom,1);t.Controls.Add(bottom,0,2);
  reverseToggle=new SoftToggle{Text="Reverse",Dock=DockStyle.Fill};reverseToggle.CheckedChanged+=(o,e)=>{if(!refreshing&&desH>=0){Engine.pc_sd_set(desH,selLayer,Designs.Reverse,reverseToggle.Checked?1:0);DesignChanged(false);}};bottom.Controls.Add(reverseToggle,0,0);Tip(reverseToggle,"Play this layer's stretch backwards.");
  followToggle=new SoftToggle{Text="Follow shape",Dock=DockStyle.Fill};followToggle.CheckedChanged+=(o,e)=>{if(!refreshing&&desH>=0){Engine.pc_sd_set(desH,selLayer,Designs.Follow,followToggle.Checked?1:0);DesignChanged(false);}};bottom.Controls.Add(followToggle,1,0);Tip(followToggle,"Let the call shape move this layer as it moves the Character layer (which always follows it).");
  var jumps=Table(2);jumps.Padding=new Padding(0);jumps.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,50));jumps.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,50));PercentRows(jumps,1);bottom.Controls.Add(jumps,3,0);
  onsetBack=Btn("◀");onsetBack.AccessibleName="Previous loud event";onsetBack.Dock=DockStyle.Fill;onsetBack.Click+=(o,e)=>JumpOnset(-1);jumps.Controls.Add(onsetBack,0,0);onsetNext=Btn("▶");onsetNext.AccessibleName="Next loud event";onsetNext.Dock=DockStyle.Fill;onsetNext.Click+=(o,e)=>JumpOnset(1);jumps.Controls.Add(onsetNext,1,0);Tip(onsetBack,"Move the stretch to the loud event before it (its length kept).");Tip(onsetNext,"Move the stretch to the next loud event (its length kept).");}
 // Level: the layer's level, offset, gate and limit, and its cuts. Pitch: its pitch and cents, size, varispeed.
 void BuildLevelPage(TabPage p){var t=Table(2);t.Padding=new Padding(0,4,0,0);t.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,50));t.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,50));PercentRows(t,1);p.Controls.Add(t);
  var a=CompactTable(72,3,84);var c=CompactTable(88,3,84);t.Controls.Add(a,0,0);t.Controls.Add(c,1,0);
  AddDesignRow(a,0,"Level",Designs.Level,null,null,v=>(v/10.0).ToString("+0.0;-0.0;0.0")+" dB");
  AddDesignRow(a,1,"Offset",Designs.Offset,null,null,v=>Seconds(v));
  AddDesignRow(a,2,"Gate",Designs.Gate,null,null,v=>v<=-96?"Off":v+" dB");
  AddDesignRow(c,0,"Limit",Designs.Limit,null,null,v=>v>=0?"Off":v+" dB");
  AddDesignRow(c,1,"Low cut",Designs.LowCut,hz=>(int)Math.Round(200*Math.Log(hz/20.0)/Math.Log(100.0)),pos=>(int)Math.Round(20*Math.Pow(100.0,pos/200.0)),v=>v<=20?"Off":Hz(v));
  AddDesignRow(c,2,"High cut",Designs.HighCut,hz=>(int)Math.Round(200*Math.Log(hz/200.0)/Math.Log(100.0)),pos=>(int)Math.Round(200*Math.Pow(100.0,pos/200.0)),v=>v>=20000?"Off":Hz(v));
  string[] help={"How loud this layer is in the call.","Where the layer starts in the call.","Silence under this level is shut out: below it the layer is quiet. Off: all of it.","Peaks over this level are held down. Off: none.","Low frequencies under this are cut. Off: none.","High frequencies over this are cut. Off: none."};
  for(int i=0;i<help.Length;i++){var r=designRows[designRows.Count-help.Length+i].Row;Tip(r.Bar,help[i]);Tip(r.Name,help[i]);}}
 void BuildPitchPage(TabPage p){var t=Table(2);t.Padding=new Padding(0,4,0,0);t.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,60));t.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,40));PercentRows(t,1);p.Controls.Add(t);
  var b=CompactTable(64,3,70);t.Controls.Add(b,0,0);
  AddDesignRow(b,0,"Pitch",Designs.Pitch,v=>(int)Math.Round(v/100.0),null,v=>(v>0?"+":"")+v+" st");designRows[designRows.Count-1].Row.Bar.Minimum=-24;designRows[designRows.Count-1].Row.Bar.Maximum=24;
  AddDesignRow(b,1,"Cents",Designs.Pitch,v=>v-100*(int)Math.Round(v/100.0),null,v=>(v>0?"+":"")+v+" ct");designRows[designRows.Count-1].Row.Bar.Minimum=-50;designRows[designRows.Count-1].Row.Bar.Maximum=50;
  AddDesignRow(b,2,"Size",Designs.Size,null,null,v=>"x"+(v/100.0).ToString("0.00"));
  var side=Table(1);side.Padding=new Padding(8,0,0,0);side.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,100));side.RowCount=2;side.RowStyles.Add(new RowStyle(SizeType.Absolute,32));side.RowStyles.Add(new RowStyle(SizeType.Percent,100));t.Controls.Add(side,1,0);
  varispeedToggle=new SoftToggle{Text="Varispeed",Dock=DockStyle.Fill};varispeedToggle.CheckedChanged+=(o,e)=>{if(!refreshing&&desH>=0){Engine.pc_sd_set(desH,selLayer,Designs.Varispeed,varispeedToggle.Checked?1:0);DesignChanged(false);RefreshLayerControls();}};side.Controls.Add(varispeedToggle,0,0);Tip(varispeedToggle,"Tape-style: pitch and size move together, and the stretch gets shorter as it goes higher. Size is not used. Off: pitch and size apart, the length kept.");
  string[] help={"How far the layer's pitch moves, in semitones, keeping its size (its resonances) where they are.","Fine pitch, in cents.","How big the animal sounds: over 1 a bigger body, its resonances lower; under 1 smaller. Pitch stays."};
  for(int i=0;i<help.Length;i++){var r=designRows[designRows.Count-help.Length+i].Row;Tip(r.Bar,help[i]);Tip(r.Name,help[i]);}}
 void BuildShapePage(TabPage p){var t=Table(1);t.Padding=new Padding(0,2,0,0);t.RowCount=2;t.RowStyles.Add(new RowStyle(SizeType.Absolute,32));t.RowStyles.Add(new RowStyle(SizeType.Percent,100));p.Controls.Add(t);
  var row=Table(4);row.Padding=new Padding(0);for(int i=0;i<4;i++)row.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,25));PercentRows(row,1);t.Controls.Add(row,0,0);
  for(int i=0;i<4;i++){int c=i;var b=new StepToggle{Text=Designs.CurveNames[i],Dock=DockStyle.Fill,Margin=new Padding(2),Checked=i==0};b.Click+=(o,e)=>{for(int k=0;k<4;k++)curveButtons[k].Checked=k==c;curveView.Curve=c;curveView.Invalidate();};curveButtons[i]=b;row.Controls.Add(b,i,0);}
  Tip(curveButtons[0],"The call's pitch over its length, in semitones.");Tip(curveButtons[1],"The call's loudness over its length.");Tip(curveButtons[2],"The animal's size over the call.");Tip(curveButtons[3],"The call's brightness over its length: a low-pass that closes as it falls.");
  curveView=new CurveView{Dock=DockStyle.Fill,AccessibleName="Call shape",Handle_=()=>desH,CallMs=CallLengthMs,Margin=new Padding(3)};curveView.Changed+=()=>DesignChanged(false);t.Controls.Add(curveView,0,1);Tip(curveView,"The call shape: how the Character layer, and the layers that follow it, move over the call. Click to add a point, drag it, right-click a point to make it glide to the next or jump, double-click to remove it.");}
 TableLayoutPanel CompactTable(int label,int rows,int value){var t=Table(3);t.Padding=new Padding(0);t.ColumnStyles.Add(new ColumnStyle(SizeType.Absolute,label));t.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,100));t.ColumnStyles.Add(new ColumnStyle(SizeType.Absolute,value));t.RowCount=rows;for(int i=0;i<rows;i++)t.RowStyles.Add(new RowStyle(SizeType.Absolute,26));return t;}
 // a design's field on a fader; to/from: the fader's position from the field and back (null: the same)
 void AddDesignRow(TableLayoutPanel t,int row,string name,int field,Func<int,int> to,Func<int,int> from,Func<int,string> text){
  int lo=Engine.pc_sd_field_min(0,field),hi=Engine.pc_sd_field_max(0,field);var dr=new DesignRow{Field=field,ToField=from,FromField=to};
  Func<int,string> shown=pos=>text(name=="Cents"||name=="Pitch"?pos:from!=null?from(pos):pos);
  dr.Row=AddSlider(t,row,name,to!=null?to(lo):lo,to!=null?to(hi):hi,to!=null?to(lo):lo,Bone,pos=>DesignRowMoved(dr,name,pos),shown,false);dr.Row.Bar.AccessibleName=name;designRows.Add(dr);}
 void DesignRowMoved(DesignRow dr,string name,int pos){if(desH<0)return;int v;
  if(name=="Pitch"||name=="Cents"){int now=Engine.pc_sd_get(desH,selLayer,Designs.Pitch),st=(int)Math.Round(now/100.0),ct=now-100*st;if(name=="Pitch")st=pos;else ct=pos;v=Math.Max(-2400,Math.Min(2400,st*100+ct));}
  else v=dr.ToField!=null?dr.ToField(pos):pos;
  Engine.pc_sd_set(desH,selLayer,dr.Field,v);bool source=dr.Field==Designs.Note||dr.Field==Designs.Hold||dr.Field==Designs.Length;DesignChanged(source);if(name=="Pitch"||name=="Cents")RefreshLayerControls();}
 static string Seconds(int ms){return ms<1000?ms+" ms":(ms/1000.0).ToString(ms<10000?"0.00":"0.0")+" s";}
 static string Hz(int hz){return hz<1000?hz+" Hz":(hz/1000.0).ToString("0.0")+" kHz";}
 static string NoteName(int n){return new[]{"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"}[n%12]+(n/12-1);}
 // ---- the creatures
 void RefreshDesignList(){bool was=refreshing;refreshing=true;try{creatureList.BeginUpdate();creatureList.Items.Clear();foreach(var e in Designs.All)creatureList.Items.Add(e);if(editing!=null&&creatureList.Items.Contains(editing))creatureList.SelectedItem=editing;creatureList.EndUpdate();
   if(midiCatalog!=null)for(int s=0;s<3;s++){var d=midiCatalog.Get(2205+s);if(d!=null)d.High=Math.Max(0,Designs.Choosable().Count-1);}}finally{refreshing=was;}}
 void DrawCreatureItem(object sender,DrawItemEventArgs e){if(e.Index<0)return;var d=(Designs.Entry)creatureList.Items[e.Index];bool sel=(e.State&DrawItemState.Selected)!=0;using(var b=new SolidBrush(sel?Color.FromArgb(65,25,40):Ui.Card))e.Graphics.FillRectangle(b,e.Bounds);
  string state=d.State;int sw=state==""?0:TextRenderer.MeasureText(state,creatureList.Font,Size.Empty,TextFormatFlags.NoPrefix|TextFormatFlags.NoPadding).Width+8;var r=e.Bounds;r.X+=8;r.Width-=16;
  Ui.Text(e.Graphics,d.Name,creatureList.Font,Ui.Ink,new Rectangle(r.X,r.Y,Math.Max(1,r.Width-sw),r.Height),TextFormatFlags.VerticalCenter|TextFormatFlags.EndEllipsis);if(state!="")Ui.Text(e.Graphics,state,creatureList.Font,state=="Missing"||state=="Unreadable"?Red:Ui.Muted,new Rectangle(r.Right-sw+8,r.Y,sw,r.Height),TextFormatFlags.VerticalCenter);}
 void NewCreature(){string name=AskName();if(name==null)return;string err=Designs.NewDesign(name);if(err!=""){MessageBox.Show(this,err,"New creature");return;}RefreshDesignList();var e=Designs.Find(name);if(e!=null)SelectDesign(e);RefreshCast();}
 string AskName(){using(var f=new Form{Text="New creature",FormBorderStyle=FormBorderStyle.FixedDialog,StartPosition=FormStartPosition.CenterParent,ClientSize=new Size(420,150),MinimizeBox=false,MaximizeBox=false,ShowInTaskbar=false,BackColor=PanelColor,ForeColor=Bone,Font=Ui.Font(10)}){
  var t=Table(2);t.BackColor=PanelColor;t.Padding=new Padding(14);t.RowCount=3;t.RowStyles.Add(new RowStyle(SizeType.Absolute,30));t.RowStyles.Add(new RowStyle(SizeType.Absolute,40));t.RowStyles.Add(new RowStyle(SizeType.Percent,100));t.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,50));t.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,50));f.Controls.Add(t);
  var l=TextLabel("Its name (also its file's, in Creatures):",10,Bone);t.Controls.Add(l,0,0);t.SetColumnSpan(l,2);var box=new TextBox{Dock=DockStyle.Fill,Font=Ui.Font(12),BackColor=Ui.Card,ForeColor=Bone,BorderStyle=BorderStyle.FixedSingle,MaxLength=60,Text="Creature "+(Designs.Choosable().Count+1)};var field=new SoftField{Dock=DockStyle.Fill};field.Controls.Add(box);t.Controls.Add(field,0,1);t.SetColumnSpan(field,2);
  var ok=Btn("Make it");ok.Dock=DockStyle.Fill;ok.DialogResult=DialogResult.OK;var cancel=Btn("Cancel");cancel.Dock=DockStyle.Fill;cancel.DialogResult=DialogResult.Cancel;t.Controls.Add(ok,0,2);t.Controls.Add(cancel,1,2);f.AcceptButton=ok;f.CancelButton=cancel;f.HandleCreated+=(o,e)=>Ui.DarkChrome(f);
  return f.ShowDialog(this)==DialogResult.OK&&box.Text.Trim()!=""?box.Text.Trim():null;}}
 void SelectDesign(Designs.Entry e){bool was=refreshing;refreshing=true;creatureList.SelectedItem=e;refreshing=was;OpenDesign(e);}
 // edit e: its file read into the design being edited (the one before saved first)
 void OpenDesign(Designs.Entry e){if(e==editing&&desH>=0)return;SaveDesignNow();if(desH>=0){Engine.pc_sd_free(desH);desH=-1;}editing=e;renderMessage="";
  if(e!=null&&e.HasFile){string text;try{text=File.ReadAllText(Designs.DesignPath(e.Name),Encoding.UTF8);}catch(Exception x){text="";renderMessage=x.Message;}
   desH=Engine.pc_sd_new();if(desH>=0&&Engine.SdParse(desH,text)!=0){Engine.pc_sd_free(desH);desH=-1;renderMessage="This design file could not be read: "+e.Name+".saurus.";}
   if(desH>=0)Engine.SdStrSet(desH,Designs.NameStr,0,e.Name);}
  else if(e!=null)renderMessage="Missing: its .saurus file is not in Creatures. It stays silent.";
  for(int l=0;l<4;l++)freshSource[l]=false;lanes.ResetViews();RequestSources();RefreshDesigner();}
 void SaveDesignNow(){saveTimer.Stop();if(!designDirty||desH<0||editing==null)return;designDirty=false;try{Designs.SaveDesign(editing,Engine.SdWrite(desH));}catch(Exception x){renderMessage="Not saved: "+x.Message;}creatureList.Invalidate();}
 // a change to the design: saved shortly; sources: the layers' audio may need making again
 void DesignChanged(bool sources){designDirty=true;saveTimer.Stop();saveTimer.Start();if(sources)RequestSources();if(editing!=null)editing.Key=Designs.KeyOf(Engine.SdWrite(desH));RefreshRenderPanel();lanes.Invalidate();curveView.Invalidate();creatureList.Invalidate();}
 // ---- the layers' sources: made on the worker, kept by key while a layer uses them
 Designs.Audio AudioOf(int l){if(desH<0)return null;string k=Designs.SourceKey(desH,l);Designs.Audio a;return k!=""&&sourceAudio.TryGetValue(k,out a)?a:null;}
 void RequestSources(){var keep=new HashSet<string>();
  for(int l=0;l<4&&desH>=0;l++){string k=Designs.SourceKey(desH,l);if(k=="")continue;keep.Add(k);if(sourceAudio.ContainsKey(k)||sourceLoading.Contains(k))continue;sourceLoading.Add(k);string key=k,sum=Engine.SdStr(desH,Designs.SumStr,l);
   sdWorker.Post(()=>{var a=Designs.Load(key,sum);OnWindow(()=>SourceLoaded(key,a));});}
  foreach(var k in sourceAudio.Keys.Where(k=>!keep.Contains(k)).ToList()){int h=sourceAudio[k].Handle;sourceAudio.Remove(k);if(h>=0)sdWorker.Post(()=>Engine.pc_sd_audio_free(h));}
  lanes.Invalidate();}
 void SourceLoaded(string key,Designs.Audio a){sourceLoading.Remove(key);bool used=false;
  for(int l=0;l<4&&desH>=0;l++)if(Designs.SourceKey(desH,l)==key){used=true;
   if(a.Error==""&&key.StartsWith("file|")){if(a.Found!=""){Engine.SdStrSet(desH,Designs.FileStr,l,a.Found);renderMessage=LayerName(l)+": found as "+Designs.Shown(a.Found)+".";}if(Engine.SdStr(desH,Designs.SumStr,l)!=a.Sum){Engine.SdStrSet(desH,Designs.SumStr,l,a.Sum);DesignChanged(false);}}
   if(freshSource[l]&&a.Error==""){freshSource[l]=false;Engine.pc_sd_set(desH,l,Designs.In,0);Engine.pc_sd_set(desH,l,Designs.Out,Math.Min(a.Length,Designs.MaxStretch));DesignChanged(false);}}
  if(!used||a.Found!=""){if(a.Handle>=0){int h=a.Handle;sdWorker.Post(()=>Engine.pc_sd_audio_free(h));}if(a.Found!="")RequestSources();return;}
  sourceAudio[key]=a;lanes.Invalidate();RefreshLayerControls();RefreshRenderPanel();}
 static string LayerName(int l){return Designs.LayerNames[l];}
 LaneView.Lane LaneOf(int l){var lane=new LaneView.Lane{Name=LayerName(l)};if(desH<0){lane.Message="";return lane;}
  int kind=Engine.pc_sd_get(desH,l,Designs.Source);var a=AudioOf(l);string k=Designs.SourceKey(desH,l);
  lane.Source=kind==Designs.SrcNone?"No source":kind==Designs.SrcThroat?"Throat: "+Engine.CreatureName(Engine.pc_sd_get(desH,l,Designs.Throat)):kind==Designs.SrcNoise?new[]{"White","Pink","Brown"}[Engine.pc_sd_get(desH,l,Designs.NoiseColor)]+" noise":Designs.Shown(Engine.SdStr(desH,Designs.FileStr,l));
  if(kind!=Designs.SrcNone&&k=="")lane.Message="Choose a file";else if(a==null&&k!="")lane.Message="Loading...";else if(a!=null&&a.Error!="")lane.Message=a.Error;
  if(a!=null&&a.Error==""){lane.Handle=a.Handle;lane.Length=a.Length;lane.Onsets=a.Onsets;lane.In=Engine.pc_sd_get(desH,l,Designs.In);int o=Engine.pc_sd_get(desH,l,Designs.Out);lane.Out=o<=0||o>a.Length?a.Length:o;lane.Reverse=Engine.pc_sd_get(desH,l,Designs.Reverse)!=0;}
  return lane;}
 void SetSourceKind(int kind){int l=selLayer;Engine.pc_sd_set(desH,l,Designs.Source,kind);Engine.SdStrSet(desH,Designs.FileStr,l,"");Engine.SdStrSet(desH,Designs.SumStr,l,"");Engine.pc_sd_set(desH,l,Designs.In,0);Engine.pc_sd_set(desH,l,Designs.Out,0);
  if(kind==Designs.SrcLibrary||kind==Designs.SrcTake){var files=Designs.Files(kind);if(files.Count>0){Engine.SdStrSet(desH,Designs.FileStr,l,files[0]);}}
  freshSource[l]=true;lanes.ResetView(l);DesignChanged(true);RefreshLayerControls();}
 void SetSourceItem(){int l=selLayer,kind=Engine.pc_sd_get(desH,l,Designs.Source),i=layerItem.SelectedIndex;
  if(kind==Designs.SrcLibrary||kind==Designs.SrcTake){var files=Designs.Files(kind);if(i<files.Count){Engine.SdStrSet(desH,Designs.FileStr,l,files[i]);Engine.SdStrSet(desH,Designs.SumStr,l,"");}}
  else if(kind==Designs.SrcThroat)Engine.pc_sd_set(desH,l,Designs.Throat,i);else if(kind==Designs.SrcNoise)Engine.pc_sd_set(desH,l,Designs.NoiseColor,i);else return;
  Engine.pc_sd_set(desH,l,Designs.In,0);Engine.pc_sd_set(desH,l,Designs.Out,0);freshSource[l]=true;lanes.ResetView(l);DesignChanged(true);}
 void JumpOnset(int dir){var a=AudioOf(selLayer);if(a==null||a.Onsets.Length==0||desH<0)return;int i0=Engine.pc_sd_get(desH,selLayer,Designs.In),o=Engine.pc_sd_get(desH,selLayer,Designs.Out);if(o<=0||o>a.Length)o=a.Length;int len=Math.Max(SD_Min,o-i0),to=-1;
  foreach(int on in dir>0?a.Onsets:a.Onsets.Reverse())if(dir>0?on>i0+441:on<i0-441){to=on;break;}if(to<0)return;to=Math.Max(0,to-2205);   /* (50 ms before it, its start kept whole) */
  Engine.pc_sd_set(desH,selLayer,Designs.In,to);Engine.pc_sd_set(desH,selLayer,Designs.Out,Math.Min(a.Length,to+len));lanes.Show(selLayer,to,Math.Min(a.Length,to+len));DesignChanged(false);}
 const int SD_Min=441;
 double CallLengthMs(){if(desH<0)return 0;var src=new int[4];for(int l=0;l<4;l++){var a=AudioOf(l);src[l]=a!=null&&a.Error==""?a.Handle:-1;}return Engine.pc_sd_call_length(desH,src)*1000.0/Designs.Rate;}
 // ---- what the page shows
 void RefreshDesigner(){if(creatureList==null)return;bool on=desH>=0;foreach(Control c in new Control[]{lanes,layerViews,takesFader,variationFader,renderButton})c.Enabled=on;
  bool was=refreshing;refreshing=true;if(on){takesFader.Value=Engine.pc_sd_get(desH,-1,Designs.TakesField);variationFader.Value=Engine.pc_sd_get(desH,-1,Designs.Variation);}takesLabel.Text="Takes: "+takesFader.Value;variationLabel.Text="Variation: "+variationFader.Value+"%";refreshing=was;
  lanes.Selected=selLayer;RefreshLayerControls();RefreshRenderPanel();lanes.Invalidate();curveView.Invalidate();}
 void RefreshLayerControls(){if(creatureList==null)return;bool was=refreshing;refreshing=true;try{bool on=desH>=0;int l=selLayer,kind=on?Engine.pc_sd_get(desH,l,Designs.Source):0;
  layerKind.SelectedIndex=kind;layerItem.Items.Clear();int pick=-1;
  if(kind==Designs.SrcLibrary||kind==Designs.SrcTake){string f=Engine.SdStr(desH,Designs.FileStr,l);var files=Designs.Files(kind);for(int i=0;i<files.Count;i++){layerItem.Items.Add(Designs.Shown(files[i]));if(string.Equals(files[i],f,StringComparison.OrdinalIgnoreCase))pick=i;}if(pick<0&&f!=""){layerItem.Items.Add(Designs.Shown(f)+" (missing)");pick=layerItem.Items.Count-1;}((SoftCombo)layerItem).Placeholder=kind==Designs.SrcLibrary?"The Library is empty":"No takes yet";}
  else if(kind==Designs.SrcThroat){for(int k=0;k<Engine.pc_creature_count();k++)layerItem.Items.Add(Engine.CreatureName(k));pick=Engine.pc_sd_get(desH,l,Designs.Throat);}
  else if(kind==Designs.SrcNoise){layerItem.Items.AddRange(new object[]{"White","Pink","Brown"});pick=Engine.pc_sd_get(desH,l,Designs.NoiseColor);}
  else ((SoftCombo)layerItem).Placeholder="";
  layerItem.SelectedIndex=pick<layerItem.Items.Count?pick:-1;layerItem.Enabled=on&&kind!=Designs.SrcNone;layerChannel.Enabled=on&&(kind==Designs.SrcLibrary||kind==Designs.SrcTake);layerChannel.SelectedIndex=on?Engine.pc_sd_get(desH,l,Designs.Channel):0;
  reverseToggle.Checked=on&&Engine.pc_sd_get(desH,l,Designs.Reverse)!=0;followToggle.Checked=on&&(l==Designs.Character||Engine.pc_sd_get(desH,l,Designs.Follow)!=0);followToggle.Enabled=on&&l!=Designs.Character;varispeedToggle.Checked=on&&Engine.pc_sd_get(desH,l,Designs.Varispeed)!=0;
  var a=AudioOf(l);onsetBack.Enabled=onsetNext.Enabled=a!=null&&a.Onsets.Length>0;
  foreach(var dr in designRows){int v=on?Engine.pc_sd_get(desH,l,dr.Field):Engine.pc_sd_field_default(0,dr.Field),pos;string n=dr.Row.Bar.AccessibleName;
   if(n=="Pitch")pos=(int)Math.Round(v/100.0);else if(n=="Cents")pos=v-100*(int)Math.Round(v/100.0);else pos=dr.FromField!=null?dr.FromField(v):v;dr.Row.Set(dr.Row.Bar.Minimum,dr.Row.Bar.Maximum,pos);
   bool use=on&&(dr.Field==Designs.Note||dr.Field==Designs.Hold?kind==Designs.SrcThroat:dr.Field==Designs.Length?kind==Designs.SrcThroat||kind==Designs.SrcNoise:dr.Field==Designs.Size?!varispeedToggle.Checked:true);dr.Row.Bar.Enabled=dr.Row.Name.Enabled=dr.Row.Value.Enabled=use;if(!use&&on&&(dr.Field==Designs.Note||dr.Field==Designs.Hold||dr.Field==Designs.Length))dr.Row.Value.Text="—";}
 }finally{refreshing=was;}}
 void RefreshRenderPanel(){if(renderStatus==null)return;
  string state=editing==null?"":editing.State;int takes=editing!=null&&editing.Id>=0?Engine.pc_des_takes(editing.Id):0;
  renderButton.Text=rendering?"Cancel":"Render";renderButton.Enabled=desH>=0&&(!rendering||renderingEntry==editing);
  string s=renderMessage!=""?renderMessage:rendering?"Rendering "+editing.Name+"...":editing==null?"Make a creature with + New creature.":state=="Not rendered"?"Not rendered yet.":state=="Changed"?"Changed since its last render, which is what plays.":state=="Missing"?"Missing: silent.":takes>0?editing.Name+": "+takes+(takes==1?" take, ":" takes, ")+"longest "+Seconds(LongestTake(editing.Id))+".":"";
  if(renderStatus.Text!=s)renderStatus.Text=s;
  bool was=refreshing;refreshing=true;int want=takes+1;if(auditionTake.Items.Count!=want){int sel=auditionTake.SelectedIndex;auditionTake.Items.Clear();auditionTake.Items.Add("Any take");for(int t=1;t<=takes;t++)auditionTake.Items.Add("Take "+t);auditionTake.SelectedIndex=sel>=0&&sel<want?sel:0;}refreshing=was;
  auditionButton.Enabled=takes>0;auditionTake.Enabled=takes>0;auditionButton.Text=editing!=null&&Engine.pc_des_auditioning()==editing.Id?"Stop":"Audition";}
 static int LongestTake(int id){int m=0;for(int t=0;t<Engine.pc_des_takes(id);t++)m=Math.Max(m,Engine.pc_des_take_length(id,t));return (int)(m*1000L/Designs.Rate);}
 // ---- the render, on the worker; its takes cached and given to the engine
 void RenderOrCancel(){if(rendering){Engine.pc_sd_cancel();return;}if(desH<0||editing==null)return;SaveDesignNow();
  var src=new int[4];bool any=false;for(int l=0;l<4;l++){src[l]=-1;if(Engine.pc_sd_get(desH,l,Designs.Source)==Designs.SrcNone)continue;var a=AudioOf(l);
   if(a==null){renderMessage=LayerName(l)+"'s source is "+(Designs.SourceKey(desH,l)==""?"not chosen yet.":"still loading.");RefreshRenderPanel();return;}
   if(a.Error!=""){renderMessage=LayerName(l)+": "+a.Error;RefreshRenderPanel();return;}src[l]=a.Handle;any=true;}
  if(!any){renderMessage="Choose a source for a layer first.";RefreshRenderPanel();return;}
  string text=Engine.SdWrite(desH),key=Designs.KeyOf(text);var entry=editing;rendering=true;renderingEntry=entry;renderMessage="";RefreshRenderPanel();
  sdWorker.Post(()=>{int rc;var takes=Designs.Render(text,src,out rc);OnWindow(()=>RenderDone(entry,key,takes,rc));});}
 void RenderDone(Designs.Entry e,string key,float[][] takes,int rc){rendering=false;renderingEntry=null;renderBar.Value=0;
  if(rc>0){try{Designs.SaveCache(e,key,takes);}catch(Exception x){renderMessage="Rendered, but not cached: "+x.Message;}Designs.SetTakes(e.Id,takes);}
  else renderMessage=rc==-3?"Cancelled. The last render still plays.":rc==-2?"Out of memory: the render stopped.":"The render failed: check the layers' sources.";
  RefreshRenderPanel();creatureList.Invalidate();RefreshCast();}
 void Audition(){if(editing==null||editing.Id<0)return;if(Engine.pc_des_auditioning()==editing.Id){Engine.pc_des_audition(-1,0);RefreshRenderPanel();return;}if(!StartAudio())return;Engine.pc_des_audition(editing.Id,auditionTake.SelectedIndex-1);RefreshRenderPanel();}
 // ---- the mic: open while this page shows and an input is chosen (or a take records); Record, Stop and the take saved
 void ReloadMics(){bool was=refreshing;refreshing=true;micDevice.Items.Clear();micDevice.Items.Add("Mic off");int n=Engine.pc_mic_devices();if(n>0)micDevice.Items.Add("Windows default mic");for(int i=0;i<n;i++){var s=new StringBuilder(256);Engine.pc_mic_name(i,s,256);micDevice.Items.Add(s.ToString());}micDevice.SelectedIndex=0;refreshing=was;
  micStatus.Text=n==0?"None found":"";recordButton.Enabled=n>0;}
 int MicIndex{get{return micDevice.SelectedIndex<=1?-1:micDevice.SelectedIndex-2;}}
 bool CreaturesShowing{get{return tabs.SelectedTab==saurusTab&&saurusViews.SelectedTab==creaturesPage&&Visible;}}
 void MicFollowPage(){if(micDevice==null||recording)return;bool want=CreaturesShowing&&micDevice.SelectedIndex>0;
  if(want){int r=Engine.pc_mic_open(MicIndex);micStatus.Text=r==0?"":"Not opened";if(r!=0)Engine.pc_mic_close();}else Engine.pc_mic_close();}
 void ToggleRecord(){if(!recording){if(micDevice.SelectedIndex<=0&&micDevice.Items.Count>1){bool was=refreshing;refreshing=true;micDevice.SelectedIndex=1;refreshing=was;}
   int r=Engine.pc_mic_open(MicIndex);if(r!=0){Engine.pc_mic_close();micStatus.Text="Not opened";MessageBox.Show(this,"Could not open this mic (0x"+r.ToString("X8")+"). Check Windows' microphone privacy settings, or choose another input.","Mic");return;}
   Engine.pc_mic_record(1);recording=true;recordButton.Text="Stop";recordButton.ForeColor=Red;micDevice.Enabled=false;return;}
  StopRecording();}
 void StopRecording(){Engine.pc_mic_record(0);recording=false;recordButton.Text="Record";recordButton.ForeColor=Bone;micDevice.Enabled=true;int n=Engine.pc_mic_length();
  if(n>0){var x=new float[n];n=Engine.pc_mic_copy(x,0,n);string name="Take "+DateTime.Now.ToString("yyyy-MM-dd HH-mm-ss")+".wav";
   try{Designs.Ensure();Designs.WriteWav(Path.Combine(Designs.TakesDir,name),x,n);micStatus.Text="Saved "+Seconds((int)(n*1000L/Designs.Rate));}catch(Exception e){MessageBox.Show(this,e.Message,"Could not save the take");}}
  MicFollowPage();RefreshDesignList();RefreshLayerControls();}
 // (the window's timer, every 100 ms: the meters, the render's progress, Audition's end)
 void DesignerTick(){if(creatureList==null)return;
  if(Engine.pc_mic_open_now()!=0){float pk=Engine.pc_mic_level();micMeter.Value=pk<=0.001f?0:Math.Min(1f,1+(float)(20*Math.Log10(pk))/60f);micMeter.Hot=pk>=0.99f;
   if(recording){int n=Engine.pc_mic_length();micStatus.Text=Seconds((int)(n*1000L/Designs.Rate));if(Engine.pc_mic_full()!=0){StopRecording();micStatus.Text="10 min: saved";}}}
  else if(micMeter.Value!=0)micMeter.Value=0;
  if(rendering)renderBar.Value=Engine.pc_sd_progress()/1000f;
  if(editing!=null&&auditionButton.Text=="Stop"&&Engine.pc_des_auditioning()!=editing.Id)RefreshRenderPanel();}
}
// ---- the page's own controls (presentation only)
sealed class SoftList:ListBox {
 public SoftList(){DrawMode=DrawMode.OwnerDrawFixed;ItemHeight=28;BackColor=Ui.Card;ForeColor=Ui.Ink;BorderStyle=BorderStyle.None;Font=Ui.Font(10);IntegralHeight=false;Margin=new Padding(3);}
 protected override void OnHandleCreated(EventArgs e){base.OnHandleCreated(e);Ui.DarkScroll(this);}
}
sealed class MeterBar:Control {   // a level or a progress, 0..1
 float value;public bool Hot;public float Value{get{return value;}set{float v=Math.Max(0,Math.Min(1,value));if(v==this.value)return;this.value=v;Invalidate();}}
 public MeterBar(){SetStyle(ControlStyles.UserPaint|ControlStyles.AllPaintingInWmPaint|ControlStyles.OptimizedDoubleBuffer|ControlStyles.ResizeRedraw,true);AccessibleRole=AccessibleRole.ProgressBar;}
 protected override void OnPaint(PaintEventArgs e){var g=e.Graphics;g.SmoothingMode=SmoothingMode.AntiAlias;g.Clear(Parent==null?Ui.Card:Parent.BackColor);float h=Math.Min(6,Height-1),y=(Height-h)/2;Ui.Fill(g,new RectangleF(0,y,Width-1,h),Ui.Line,h/2);if(value>0)Ui.Fill(g,new RectangleF(0,y,Math.Max(h,(Width-1)*value),h),Hot?Ui.Active:Ui.Ink,h/2);}
}
// The four layers: each a lane, the chosen one open (its waveform, zoomable, its stretch dragged), the others a line each.
sealed class LaneView:Control {
 public sealed class Lane {public string Name="",Source="",Message="";public int Handle=-1,Length,In,Out;public int[] Onsets=new int[0];public bool Reverse;}
 public Func<int,Lane> Info;public event Action<int> SelectedChanged;public event Action<int,int,int> Trimmed;
 public int Selected=1;const int Closed=30,NameW=118;readonly long[] vFrom=new long[4],vTo=new long[4];int drag=-1;int dragFixed;bool panning;int panX;long panFrom,panTo;
 public LaneView(){SetStyle(ControlStyles.UserPaint|ControlStyles.AllPaintingInWmPaint|ControlStyles.OptimizedDoubleBuffer|ControlStyles.ResizeRedraw|ControlStyles.Selectable,true);Font=Ui.Font(10);TabStop=true;Cursor=Cursors.Hand;}
 public void ResetViews(){for(int i=0;i<4;i++)vFrom[i]=vTo[i]=0;Invalidate();}
 public void ResetView(int l){vFrom[l]=vTo[l]=0;Invalidate();}
 public void Show(int l,int a,int b){long w=Math.Max(4410,vTo[l]-vFrom[l]);if(a<vFrom[l]||b>vTo[l]){vFrom[l]=Math.Max(0,a-w/8);vTo[l]=vFrom[l]+Math.Max(w,(long)(b-a)*5/4);}Invalidate();}
 Rectangle LaneRect(int i){int open=Math.Max(Closed,Height-3*(Closed+4));int y=0;for(int k=0;k<i;k++)y+=(k==Selected?open:Closed)+4;return new Rectangle(0,y,Width-1,(i==Selected?open:Closed));}
 Rectangle WaveRect(int i){var r=LaneRect(i);return new Rectangle(r.X+NameW,r.Y+3,Math.Max(1,r.Width-NameW-6),Math.Max(1,r.Height-6));}
 void View(int i,Lane l,out long a,out long b){if(vTo[i]<=vFrom[i]||vTo[i]>l.Length){vFrom[i]=0;vTo[i]=l.Length;}if(i==Selected){a=vFrom[i];b=vTo[i];}else{a=l.In;b=l.Out;}if(b<=a)b=a+1;}
 protected override void OnPaint(PaintEventArgs e){var g=e.Graphics;g.SmoothingMode=SmoothingMode.AntiAlias;g.Clear(Parent==null?Ui.Card:Parent.BackColor);if(Info==null)return;
  for(int i=0;i<4;i++){var l=Info(i);var r=LaneRect(i);bool sel=i==Selected;Ui.Fill(g,r,sel?Ui.Bg:Color.FromArgb(18,12,16),8);Ui.Outline(g,r,sel&&Enabled?(Focused?Ui.Active:Ui.Muted):Ui.Line,8);
   int th=TextRenderer.MeasureText("Ag",Font,Size.Empty,TextFormatFlags.NoPadding).Height;
   Ui.Text(g,l.Name,Font,Enabled?Ui.Ink:Ui.Line,new Rectangle(r.X+10,sel?r.Y+6:r.Y,NameW-14,sel?th:r.Height),TextFormatFlags.VerticalCenter|TextFormatFlags.EndEllipsis);
   if(sel&&r.Height>=2*th+10)Ui.Text(g,l.Source,Font,Ui.Muted,new Rectangle(r.X+10,r.Y+8+th,NameW-14,r.Height-12-th),TextFormatFlags.WordBreak|TextFormatFlags.EndEllipsis);
   var w=WaveRect(i);if(l.Handle<0||l.Length<=0){Ui.Text(g,l.Message!=""?l.Message:l.Source,Font,Ui.Muted,w,TextFormatFlags.VerticalCenter|TextFormatFlags.EndEllipsis);continue;}
   long a,b;View(i,l,out a,out b);int cols=Math.Max(1,w.Width);var mm=new float[2*cols];Engine.pc_sd_peaks(l.Handle,(int)a,(int)b,cols,mm);float pk=1e-6f;for(int k=0;k<2*cols;k++)pk=Math.Max(pk,Math.Abs(mm[k]));float scale=(w.Height/2f-1)/Math.Max(pk,0.05f),mid=w.Y+w.Height/2f;
   Func<long,float> X=s=>w.X+(float)((s-a)*(double)w.Width/(b-a));float xi=Math.Max(w.X,X(l.In)),xo=Math.Min(w.Right,X(l.Out));
   if(sel&&xo>xi)using(var tint=new SolidBrush(Color.FromArgb(40,255,40,78)))g.FillRectangle(tint,xi,w.Y,xo-xi,w.Height);
   using(var pin=new Pen(Ui.Ink)){using(var dim=new Pen(Ui.Line))for(int k=0;k<cols;k++){float x=w.X+k+0.5f;long s=a+(long)((b-a)*(double)k/cols);g.DrawLine(sel&&(s<l.In||s>=l.Out)?dim:pin,x,mid-Math.Max(0.5f,mm[2*k+1]*scale),x,mid-Math.Min(-0.5f,mm[2*k]*scale));}}
   if(sel){using(var tick=new Pen(Ui.Sulfur,1.5f))foreach(int on in l.Onsets)if(on>=a&&on<b){float x=X(on);g.DrawLine(tick,x,w.Y,x,w.Y+6);}
    using(var line=new Pen(Ui.Active,2)){if(l.In>=a&&l.In<=b)g.DrawLine(line,X(l.In),w.Y,X(l.In),w.Bottom);if(l.Out>=a&&l.Out<=b)g.DrawLine(line,X(l.Out),w.Y,X(l.Out),w.Bottom);}
    string span=Seconds(l.In)+" – "+Seconds(l.Out)+(l.Reverse?", reversed":"");Ui.Text(g,span,Font,Ui.Muted,new Rectangle(r.X+10,r.Bottom-th-4,NameW-14,th),TextFormatFlags.EndEllipsis);}}}
 static string Seconds(long s){return (s/44100.0).ToString("0.00")+" s";}
 int LaneAt(Point p){for(int i=0;i<4;i++)if(LaneRect(i).Contains(p))return i;return -1;}
 long SampleAt(int x,Lane l){var w=WaveRect(Selected);long a,b;View(Selected,l,out a,out b);return Math.Max(0,Math.Min(l.Length,a+(long)((x-w.X)*(double)(b-a)/w.Width)));}
 protected override void OnMouseDown(MouseEventArgs e){base.OnMouseDown(e);Focus();int i=LaneAt(e.Location);if(i<0)return;if(i!=Selected){Selected=i;Invalidate();if(SelectedChanged!=null)SelectedChanged(i);return;}
  var l=Info(i);if(l.Handle<0||!WaveRect(i).Contains(e.Location))return;if(e.Button==MouseButtons.Middle||e.Button==MouseButtons.Left&&ModifierKeys==Keys.Shift){panning=true;panX=e.X;panFrom=vFrom[i];panTo=vTo[i];Capture=true;return;}if(e.Button!=MouseButtons.Left)return;
  long a,b;View(i,l,out a,out b);var w=WaveRect(i);float xi=w.X+(float)((l.In-a)*(double)w.Width/(b-a)),xo=w.X+(float)((l.Out-a)*(double)w.Width/(b-a));
  if(Math.Abs(e.X-xi)<=6){drag=0;dragFixed=l.Out;}else if(Math.Abs(e.X-xo)<=6){drag=1;dragFixed=l.In;}else{drag=2;dragFixed=(int)SampleAt(e.X,l);}Capture=true;}
 protected override void OnMouseMove(MouseEventArgs e){base.OnMouseMove(e);if(panning){var l=Info(Selected);var w=WaveRect(Selected);long span=panTo-panFrom,d=(long)((panX-e.X)*(double)span/w.Width);long f=Math.Max(0,Math.Min(l.Length-span,panFrom+d));vFrom[Selected]=f;vTo[Selected]=f+span;Invalidate();return;}
  if(drag<0)return;var lane=Info(Selected);int s=(int)SampleAt(e.X,lane),a=Math.Min(s,dragFixed),b=Math.Max(s,dragFixed);if(b-a<441)return;if(b-a>30*44100){if(s<dragFixed)a=b-30*44100;else b=a+30*44100;}if(Trimmed!=null)Trimmed(Selected,a,b);}
 protected override void OnMouseUp(MouseEventArgs e){base.OnMouseUp(e);drag=-1;panning=false;Capture=false;}
 protected override void OnMouseDoubleClick(MouseEventArgs e){base.OnMouseDoubleClick(e);if(LaneAt(e.Location)==Selected){vFrom[Selected]=vTo[Selected]=0;Invalidate();}}
 protected override void OnMouseWheel(MouseEventArgs e){base.OnMouseWheel(e);var l=Info(Selected);if(l.Handle<0||l.Length<=0)return;long a,b;View(Selected,l,out a,out b);var w=WaveRect(Selected);long span=b-a;
  if(ModifierKeys==Keys.Shift){long d=-Math.Sign(e.Delta)*span/8;long f=Math.Max(0,Math.Min(l.Length-span,a+d));vFrom[Selected]=f;vTo[Selected]=f+span;}
  else{double at=Math.Max(0,Math.Min(1,(e.X-w.X)/(double)w.Width));long c=a+(long)(span*at);long ns=Math.Max(441,Math.Min(l.Length,(long)(span*(e.Delta>0?0.8:1.25))));long f=Math.Max(0,Math.Min(l.Length-ns,c-(long)(ns*at)));vFrom[Selected]=f;vTo[Selected]=f+ns;}
  Invalidate();}
 protected override bool IsInputKey(Keys k){return k==Keys.Up||k==Keys.Down||base.IsInputKey(k);}
 protected override void OnKeyDown(KeyEventArgs e){if(e.KeyCode==Keys.Up||e.KeyCode==Keys.Down){int i=(Selected+(e.KeyCode==Keys.Down?1:3))%4;Selected=i;Invalidate();if(SelectedChanged!=null)SelectedChanged(i);e.Handled=true;return;}base.OnKeyDown(e);}
 protected override void OnGotFocus(EventArgs e){Invalidate();base.OnGotFocus(e);}protected override void OnLostFocus(EventArgs e){Invalidate();base.OnLostFocus(e);}
}
// The call shape: one curve at a time, drawn as the render reads it (the engine's own sd_curve_at), its points edited.
sealed class CurveView:Control {
 public Func<int> Handle_;public Func<double> CallMs;public event Action Changed;public int Curve;int drag=-1,hover=-1;
 public CurveView(){SetStyle(ControlStyles.UserPaint|ControlStyles.AllPaintingInWmPaint|ControlStyles.OptimizedDoubleBuffer|ControlStyles.ResizeRedraw|ControlStyles.Selectable,true);Font=Ui.Font(10);TabStop=true;Cursor=Cursors.Cross;}
 int H{get{return Handle_==null?-1:Handle_();}}
 struct Pt {public int T,V,Glide;}
 List<Pt> Points(){var p=new List<Pt>();int h=H;if(h<0)return p;for(int i=0;i<Engine.pc_sd_curve_count(h,Curve);i++)p.Add(new Pt{T=Engine.pc_sd_curve_point(h,Curve,i,0),V=Engine.pc_sd_curve_point(h,Curve,i,1),Glide=Engine.pc_sd_curve_point(h,Curve,i,2)});return p;}
 void Write(List<Pt> p){int h=H;if(h<0)return;p.Sort((x,y)=>x.T.CompareTo(y.T));Engine.pc_sd_curve_set(h,Curve,p.Count,p.Select(x=>x.T).ToArray(),p.Select(x=>x.V).ToArray(),p.Select(x=>x.Glide).ToArray());if(Changed!=null)Changed();Invalidate();}
 double Span(List<Pt> p){double ms=CallMs==null?0:CallMs();foreach(var x in p)ms=Math.Max(ms,x.T+200);return Math.Max(1000,ms);}
 Rectangle Plot{get{return new Rectangle(70,6,Math.Max(1,Width-80),Math.Max(1,Height-12));}}
 int Lo{get{return Engine.pc_sd_curve_min(Curve);}}int Hi{get{return Engine.pc_sd_curve_max(Curve);}}
 PointF At(Pt x,double span){var r=Plot;return new PointF(r.X+(float)(x.T/span*r.Width),r.Bottom-(float)((x.V-Lo)/(double)(Hi-Lo)*r.Height));}
 string ValueText(int v){return Curve==0?(v/100.0).ToString("+0;-0;0")+" st":Curve==1?(v/10.0).ToString("+0;-0;0")+" dB":Curve==2?"x"+(v/100.0).ToString("0.0"):v+"%";}
 protected override void OnPaint(PaintEventArgs e){var g=e.Graphics;g.SmoothingMode=SmoothingMode.AntiAlias;g.Clear(Parent==null?Ui.Card:Parent.BackColor);var r=Plot;Ui.Fill(g,r,Ui.Bg,6);int h=H;if(h<0)return;var p=Points();double span=Span(p);
  float ny=r.Bottom-(float)((Engine.pc_sd_curve_neutral(Curve)-Lo)/(double)(Hi-Lo)*r.Height);using(var n=new Pen(Ui.Line){DashStyle=DashStyle.Dash})g.DrawLine(n,r.X,ny,r.Right,ny);
  double call=CallMs==null?0:CallMs();if(call>0){float cx=r.X+(float)(call/span*r.Width);using(var end=new Pen(Ui.Line))g.DrawLine(end,cx,r.Y,cx,r.Bottom);}
  var line=new List<PointF>();for(int x=0;x<=r.Width;x++){double v=Engine.pc_sd_curve_at(h,Curve,x*span/r.Width);line.Add(new PointF(r.X+x,r.Bottom-(float)((v-Lo)/(Hi-Lo)*r.Height)));}
  using(var pen=new Pen(Enabled?Ui.Active:Ui.Line,2))g.DrawLines(pen,line.ToArray());
  for(int i=0;i<p.Count;i++){var c=At(p[i],span);using(var b=new SolidBrush(i==hover||i==drag?Ui.Ink:Ui.Active))g.FillEllipse(b,c.X-4,c.Y-4,8,8);if(p[i].Glide==0)using(var o=new Pen(Ui.Ink))g.DrawRectangle(o,c.X-5,c.Y-5,10,10);}
  int th=TextRenderer.MeasureText("Ag",Font,Size.Empty,TextFormatFlags.NoPadding).Height;Ui.Text(g,ValueText(Hi),Font,Ui.Muted,new Rectangle(0,r.Y,66,th),TextFormatFlags.Right);Ui.Text(g,ValueText(Lo),Font,Ui.Muted,new Rectangle(0,r.Bottom-th,66,th),TextFormatFlags.Right);
  if(hover>=0&&hover<p.Count)Ui.Text(g,ValueText(p[hover].V)+" at "+(p[hover].T/1000.0).ToString("0.00")+" s"+(p[hover].Glide!=0?", glides":", jumps"),Font,Ui.Ink,new Rectangle(r.X+8,r.Y+2,r.Width-16,th),TextFormatFlags.EndEllipsis);}
 int Near(List<Pt> p,Point m){double span=Span(p);for(int i=p.Count-1;i>=0;i--){var c=At(p[i],span);if(Math.Abs(c.X-m.X)<=7&&Math.Abs(c.Y-m.Y)<=7)return i;}return -1;}
 Pt FromMouse(Point m,double span,int glide){var r=Plot;return new Pt{T=(int)Math.Round(Math.Max(0,Math.Min(30000,(m.X-r.X)*span/r.Width))),V=(int)Math.Round(Math.Max(Lo,Math.Min(Hi,Lo+(r.Bottom-m.Y)*(double)(Hi-Lo)/r.Height))),Glide=glide};}
 protected override void OnMouseDown(MouseEventArgs e){base.OnMouseDown(e);Focus();if(H<0)return;var p=Points();int i=Near(p,e.Location);
  if(e.Button==MouseButtons.Right){if(i>=0){var x=p[i];x.Glide=x.Glide!=0?0:1;p[i]=x;Write(p);}return;}if(e.Button!=MouseButtons.Left)return;
  if(i<0){if(p.Count>=32||!Plot.Contains(e.Location))return;var np=FromMouse(e.Location,Span(p),1);p.Add(np);Write(p);p=Points();for(int k=0;k<p.Count;k++)if(p[k].T==np.T&&p[k].V==np.V){i=k;break;}}
  drag=i;Capture=true;}
 protected override void OnMouseMove(MouseEventArgs e){base.OnMouseMove(e);var p=Points();if(drag>=0&&drag<p.Count){double span=Span(p);var np=FromMouse(e.Location,span,p[drag].Glide);p[drag]=np;Write(p);var q=Points();for(int k=0;k<q.Count;k++)if(q[k].T==np.T&&q[k].V==np.V){drag=k;break;}return;}
  int h=Near(p,e.Location);if(h!=hover){hover=h;Invalidate();}}
 protected override void OnMouseUp(MouseEventArgs e){base.OnMouseUp(e);drag=-1;Capture=false;}
 protected override void OnMouseDoubleClick(MouseEventArgs e){base.OnMouseDoubleClick(e);var p=Points();int i=Near(p,e.Location);if(i>=0){p.RemoveAt(i);hover=-1;Write(p);}}
 protected override void OnMouseLeave(EventArgs e){base.OnMouseLeave(e);hover=-1;Invalidate();}
 protected override void OnKeyDown(KeyEventArgs e){if(e.KeyCode==Keys.Delete&&hover>=0){var p=Points();if(hover<p.Count){p.RemoveAt(hover);hover=-1;Write(p);}e.Handled=true;return;}base.OnKeyDown(e);}
}
