// SPDX-License-Identifier: GPL-3.0-only
using System;using System.IO;using System.Text;using System.Drawing;using System.Windows.Forms;
using System.Collections.Generic;using System.Runtime.InteropServices;
partial class NightClaw : Form {
 static readonly Color Bone=Color.FromArgb(230,220,194),Red=Color.FromArgb(255,40,78),Yellow=Color.FromArgb(234,255,0),Purple=Color.FromArgb(166,58,255),Dark=Color.FromArgb(5,5,8),PanelColor=Color.FromArgb(27,18,24);
 readonly string[] tracks={"Drone","Sequence","Lead","Sequence 2","Atmosphere","Skin drums","Creature calls"};
 TableLayoutPanel planRoot;readonly Control[] soundRowControls=new Control[10];
 ComboBox scene,voice,device;Label state,voiceLabel,nowTitle,formLabel,planHint;PartLabel trackName;Button play;TableLayoutPanel mixer,compose;
 Panel planView;PageRail rail;TabControl tabs;EnvelopeView envelopeView;
 readonly Caption[] stripPatch=new Caption[7];readonly StripCard[] stripCards=new StripCard[7];readonly SliderRow[] levelRows=new SliderRow[7];SliderRow masterSlider;NumericUpDown seed;CheckBox expanded;Timer timer;
 bool refreshing,dirty,audio;int selected=2,seenCycle,lastPaintedBar=-1,uiTicks;string path="";
 TableLayoutPanel right,voiceRow;readonly ComboBox[] castCombos=new ComboBox[2];SliderRow answersRow;   // (the Creature calls' cast: Creature 2 and 3 beside its own creature; Creature answers on the Conductor page)
 readonly List<SliderRow> soundRows=new List<SliderRow>(),globalRows=new List<SliderRow>(),composerRows=new List<SliderRow>();readonly SliderRow[] bankRows=new SliderRow[4];SliderRow chordRow;
 // The phrase Banks as the Conductor page lists them (Lead, Sequence, Sequence 2, Skin drums) and the engine's parts
 // they set (0 the Lead, 1 the bass: Sequence 2, 2 the accompaniment: the Sequence, 3 the drums: the Skin drums).
 static readonly int[] BankPart={0,2,1,3};static readonly string[] BankName={"Lead bank","Sequence bank","Sequence 2 bank","Skin drums bank"};
 readonly List<Fader> levels=new List<Fader>();
 readonly List<Button> trackButtons=new List<Button>();
 // Buffer the surfaces we paint and the containers whose children update.
 // Avoid whole-window compositing: it adds latency to native sliders.
 sealed class BufferedPanel : Panel {
  public BufferedPanel(){SetStyle(ControlStyles.UserPaint|ControlStyles.AllPaintingInWmPaint|ControlStyles.OptimizedDoubleBuffer|ControlStyles.ResizeRedraw,true);}
 }
 sealed class BufferedTable : TableLayoutPanel {
  public BufferedTable(){DoubleBuffered=true;}
  protected override void OnPaintBackground(PaintEventArgs e){if(BackColor==PanelColor){e.Graphics.SmoothingMode=System.Drawing.Drawing2D.SmoothingMode.AntiAlias;e.Graphics.Clear(Parent==null?Dark:Parent.BackColor);Ui.Fill(e.Graphics,new RectangleF(0,0,Width-1,Height-1),PanelColor,16);}else base.OnPaintBackground(e);}
 }
 sealed class BufferedLabel : Label {
  public BufferedLabel(){SetStyle(ControlStyles.OptimizedDoubleBuffer|ControlStyles.AllPaintingInWmPaint,true);}
 }
 sealed class SliderRow {
  public Fader Bar;public Label Value,Name;public Func<int,string> Format;public Action<int> Show;   // Show: a setting drawn another way (the Scene page's Root keys and Mode list), with no Bar
  public void Set(int lo,int hi,int v){v=Math.Max(lo,Math.Min(hi,v));if(Bar!=null){Bar.Minimum=lo;Bar.Maximum=hi;Bar.Value=v;v=Bar.Value;}if(Value!=null)Value.Text=Format(v);if(Show!=null)Show(v);}
 }
 static Label TextLabel(string text,int size,Color color){return new BufferedLabel{Text=text,AutoSize=false,Font=Ui.Font(size,size>=16),ForeColor=color,Dock=DockStyle.Fill,TextAlign=ContentAlignment.MiddleLeft,AutoEllipsis=true,UseMnemonic=false,Margin=new Padding(3)};}
 static Button Btn(string text){return new SoftButton{Text=text};}
 static ComboBox Combo(){return new SoftCombo{Dock=DockStyle.Fill};}
 static TableLayoutPanel Table(int cols){return new BufferedTable{ColumnCount=cols,Dock=DockStyle.Fill,BackColor=Dark,Padding=new Padding(4),Margin=new Padding(0)};}
 static TableLayoutPanel Card(int cols){var t=Table(cols);t.BackColor=PanelColor;t.Padding=new Padding(12);t.Margin=new Padding(5);return t;}
 static void PercentRows(TableLayoutPanel t,int n){t.RowStyles.Clear();t.RowCount=n;for(int i=0;i<n;i++)t.RowStyles.Add(new RowStyle(SizeType.Percent,100f/n));}
 void Tip(Control c,string text){help.SetToolTip(c,text);if(string.IsNullOrEmpty(c.AccessibleName))c.AccessibleName=c.Text;c.AccessibleDescription=text;}
 readonly ToolTip help=new ToolTip{AutoPopDelay=14000,InitialDelay=450,ReshowDelay=150,ShowAlways=true,BackColor=PanelColor,ForeColor=Bone};
 static Color PartColor(int tr){return tr==1||tr==3?Purple:tr>=5?Yellow:Bone;}
 void Changed(){if(!refreshing){dirty=true;Text="NightClaw PC 0.5.0 — "+(path==""?"Untitled":Path.GetFileName(path))+" *";}}
 SliderRow AddSlider(TableLayoutPanel table,int row,string name,int lo,int hi,int v,Color color,Action<int> change,Func<int,string> format,bool markDirty=true){
  var sr=MakeSlider(name,lo,hi,v,color,change,format,markDirty);
  table.RowStyles.Add(new RowStyle(SizeType.Percent,1));table.Controls.Add(sr.Name,0,row);table.Controls.Add(sr.Bar,1,row);table.Controls.Add(sr.Value,2,row);table.RowCount=Math.Max(table.RowCount,row+1);return sr;
 }
 // a slider's name, bar and value, routed, not yet placed (AddSlider puts them in a row; the Perform page's macros stand upright)
 SliderRow MakeSlider(string name,int lo,int hi,int v,Color color,Action<int> change,Func<int,string> format,bool markDirty=true){
  var label=TextLabel(name,10,Bone);var bar=new Fader{Minimum=lo,Maximum=hi,Value=Math.Max(lo,Math.Min(hi,v)),Dock=DockStyle.Fill,Margin=new Padding(4,2,4,2),AccessibleName=name,Accent=color};
  var value=TextLabel("",10,Ui.Muted);value.TextAlign=ContentAlignment.MiddleRight;var sr=new SliderRow{Bar=bar,Value=value,Name=label,Format=format};value.Text=format(bar.Value);
  bar.ValueChanged+=(o,e)=>{value.Text=sr.Format(bar.Value);if(!refreshing){change(bar.Value);if(markDirty)Changed();}};
  Tip(bar,HelpText(name));Tip(label,HelpText(name));Tip(value,HelpText(name));return sr;
 }
 TableLayoutPanel Sliders(){var t=Table(3);t.ColumnStyles.Add(new ColumnStyle(SizeType.Absolute,140));t.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,100));t.ColumnStyles.Add(new ColumnStyle(SizeType.Absolute,100));return t;}
 public NightClaw(){
  DoubleBuffered=true;Engine.pc_init();Text="NightClaw PC 0.5.0 — Untitled";Font=Ui.Font(10);ForeColor=Bone;BackColor=Dark;
  AutoScaleDimensions=new SizeF(96,96);AutoScaleMode=AutoScaleMode.Dpi;ClientSize=new Size(1280,820);MinimumSize=new Size(1024,768);StartPosition=FormStartPosition.CenterScreen;
  // The frame (UI pass, 11 December 2026): the top bar (scene, transport, master, files), the page rail on the left with
  // what is playing under it, the page itself, and the pads along the bottom.
  var root=Table(1);root.Padding=new Padding(8,4,8,4);root.RowCount=3;
  root.RowStyles.Add(new RowStyle(SizeType.Absolute,56));root.RowStyles.Add(new RowStyle(SizeType.Percent,100));root.RowStyles.Add(new RowStyle(SizeType.Absolute,84));Controls.Add(root);
  var top=Table(8);top.Padding=new Padding(0,6,0,6);top.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,100));foreach(int w in new[]{190,80,92,266,70,64,86})top.ColumnStyles.Add(new ColumnStyle(SizeType.Absolute,w));
  top.Controls.Add(TextLabel("NIGHTCLAW",16,Bone),0,0);   /* (the wordmark takes what the rest leaves) */
  scene=Combo();for(int i=0;i<Engine.pc_scene_count();i++)scene.Items.Add(Engine.SceneName(i));scene.SelectedIndex=Engine.pc_scene_current();top.Controls.Add(scene,1,0);Tip(scene,"Pick one of the "+Engine.pc_scene_count()+" scenes. Each has its own key, tempo, sounds and mood; scenes 21 to 30 use the modelled instruments and the brighter modes, and the last twelve are western scenes, after the spaghetti western scores.");
  play=Btn("Play");play.ForeColor=Red;play.Dock=DockStyle.Fill;play.Click+=(o,e)=>TogglePlay();top.Controls.Add(play,2,0);Tip(play,"Play starts the music. Rest stops it gently and lets echoes and reverb ring out.");
  var stop=Btn("Silence");stop.Dock=DockStyle.Fill;stop.Click+=(o,e)=>{ResetMidiNotes();ReleaseHeldTools();Engine.pc_panic();RefreshTools();UpdateStatus();};top.Controls.Add(stop,3,0);Tip(stop,"Stop everything at once: every note, echo and held effect.");
  var master=Table(3);master.Padding=new Padding(8,0,0,0);master.ColumnStyles.Add(new ColumnStyle(SizeType.Absolute,80));master.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,100));master.ColumnStyles.Add(new ColumnStyle(SizeType.Absolute,56));masterSlider=AddSlider(master,0,"Master",0,4096,2400,Bone,v=>Engine.pc_master(v),v=>(v*100/4096)+"%");masterSlider.Name.ForeColor=Ui.Muted;PercentRows(master,1);top.Controls.Add(master,4,0);
  var open=Btn("Open");open.Dock=DockStyle.Fill;open.Click+=(o,e)=>OpenProject();top.Controls.Add(open,5,0);
  var save=Btn("Save");save.Dock=DockStyle.Fill;save.Click+=(o,e)=>SaveProject(false);top.Controls.Add(save,6,0);
  var saveAs=Btn("Save as");saveAs.Dock=DockStyle.Fill;saveAs.Click+=(o,e)=>SaveProject(true);top.Controls.Add(saveAs,7,0);foreach(var c in new[]{save,saveAs,open})Tip(c,"Save or open your scene edits, envelopes, seed and remembered Lead themes. MIDI maps save separately.");
  PercentRows(top,1);root.Controls.Add(top,0,0);
  // The pages: kept in their old order inside (saved MIDI maps open pages by number), shown in the rail by group.
  tabs=new SoftTabs{Dock=DockStyle.Fill,Margin=new Padding(0)};var instrument=new TabPage("Parts"){BackColor=Dark};var composer=new TabPage("Conductor"){BackColor=Dark};var controls=new TabPage("Scene"){BackColor=Dark};tabs.TabPages.AddRange(new[]{instrument,composer,controls});((SoftTabs)tabs).HideHeaders();
  var body=Table(2);body.Padding=new Padding(0);body.ColumnStyles.Add(new ColumnStyle(SizeType.Absolute,140));body.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,100));PercentRows(body,1);root.Controls.Add(body,0,1);
  rail=new PageRail(tabs,new[]{"Sound","Music","Play","Setup"},new[]{new[]{0,6},new[]{1,2},new[]{4},new[]{5,3}}){Dock=DockStyle.Top};Tip(rail,"The pages. Up and Down arrows move between them.");
  var nav=new Panel{Dock=DockStyle.Fill,BackColor=Dark,Margin=new Padding(0,0,4,0)};
  state=TextLabel("Stopped",12,Ui.Muted);state.TextAlign=ContentAlignment.TopLeft;state.AutoEllipsis=false;state.Padding=new Padding(10,0,0,0);
  nowTitle=TextLabel("Now",12,PageRail.GroupInk);nowTitle.Dock=DockStyle.Top;nowTitle.Padding=new Padding(7,0,0,0);nowTitle.TextAlign=ContentAlignment.BottomLeft;
  nav.Controls.Add(state);nav.Controls.Add(nowTitle);nav.Controls.Add(rail);   /* (docked last to first: the rail at the top, Now under it, the status filling the rest) */
  body.Controls.Add(nav,0,0);body.Controls.Add(tabs,1,0);
  BuildParts(instrument);BuildConductor(composer);BuildScene(controls);
  var pads=Table(2);pads.Padding=new Padding(0);pads.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,30));pads.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,70));PercentRows(pads,1);pads.Controls.Add(PadGroup("Play the Lead · hold",false),0,0);pads.Controls.Add(PadGroup("Creature calls · click",true),1,0);root.Controls.Add(pads,0,2);
  scene.SelectedIndexChanged+=(o,e)=>{if(!refreshing&&scene.SelectedIndex>=0){ResetMidiNotes();Engine.pc_scene(scene.SelectedIndex);RefreshAll();Changed();}};
  BuildTools();BuildMidi();BuildSaurus();FinishPlugins();StartSurge();BlendSurfaces(root);InstallHelp();SetupHelpTypography();timer=new Timer{Interval=100};timer.Tick+=(o,e)=>{DesignerTick();if(++uiTicks%5==0)UpdateStatus();if(uiTicks%3==0)FollowSurgePatch();if(expanded.Checked&&planView.Visible){int bar=Engine.pc_direction_stat(1);if(bar!=lastPaintedBar){lastPaintedBar=bar;planView.Invalidate();}}};timer.Start();Deactivate+=(o,e)=>{MidiDeactivate();ReleaseHeldTools();};FormClosing+=OnClosing;RefreshAll();
 }
 // The scale the window was laid out at (Windows' display scaling): rows that open and close keep it.
 float uiScale=1;
 protected override void ScaleControl(SizeF factor,BoundsSpecified specified){uiScale*=factor.Height;base.ScaleControl(factor,specified);}
 int Px(int designed){return (int)Math.Round(designed*uiScale);}
 static Label CardTitle(string text){var l=TextLabel(text,16,Bone);l.Margin=new Padding(3,0,3,0);return l;}
 static Label Hint(string text){var l=TextLabel(text,12,Ui.Muted);l.AutoEllipsis=false;return l;}
 static TableLayoutPanel Columns(params float[] widths){var t=Table(widths.Length);t.Padding=new Padding(0);foreach(float w in widths)t.ColumnStyles.Add(w>0?new ColumnStyle(SizeType.Absolute,w):new ColumnStyle(SizeType.Percent,-w));PercentRows(t,1);return t;}   // (a width above 0 is pixels, below 0 a share)
 static void Rows(TableLayoutPanel t,params float[] heights){t.RowStyles.Clear();t.RowCount=heights.Length;foreach(float h in heights)t.RowStyles.Add(h>0?new RowStyle(SizeType.Absolute,h):new RowStyle(SizeType.Percent,-h));}
 // ---- Parts: the mixer (every part's level and what it plays), then the chosen part's sound, tone and envelope
 void BuildParts(TabPage page){
  var layout=Table(1);layout.Padding=new Padding(0);Rows(layout,226,34,-100);page.Controls.Add(layout);
  mixer=Card(1);mixer.Padding=new Padding(8);Rows(mixer,30,-100);var head=Columns(110,-100);head.Controls.Add(CardTitle("Mixer"),0,0);var mixHint=Hint("Click a part to edit it. Drag a fader to set its level.");mixHint.TextAlign=ContentAlignment.MiddleRight;head.Controls.Add(mixHint,1,0);mixer.Controls.Add(head,0,0);
  var strips=Columns(-13.5f,-14.5f,-12.5f,-14.5f,-16,-14,-15);   /* (Atmosphere and Creature calls a little wider: their names are the longest) */mixer.Controls.Add(strips,0,1);
  for(int i=0;i<7;i++){int tr=i;var strip=new StripCard{ColumnCount=1,Dock=DockStyle.Fill,Margin=new Padding(3),Padding=new Padding(4)};strip.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,100));Rows(strip,42,22,-100,22);
   var button=(SoftButton)Btn(tracks[i]);button.Dock=DockStyle.Fill;button.Margin=new Padding(0);button.PartColor=PartColor(i);button.Click+=(o,e)=>{selected=tr;RefreshEditor();};trackButtons.Add(button);strip.Controls.Add(button,0,0);Tip(button,"Choose "+tracks[i]+" to edit its sound and envelope.");
   var patch=new Caption{Dock=DockStyle.Fill,Margin=new Padding(0),Cursor=Cursors.Hand};stripPatch[i]=patch;strip.Controls.Add(patch,0,1);
   var level=new Fader{Vertical=true,Minimum=0,Maximum=100,Value=Engine.pc_get(Engine.pc_track_param(i,0)),Dock=DockStyle.Fill,Accent=PartColor(i),Margin=new Padding(0,2,0,2),AccessibleName=tracks[i]+" level"};
   var value=TextLabel(level.Value.ToString(),12,Ui.Muted);value.TextAlign=ContentAlignment.MiddleCenter;value.Margin=new Padding(0);
   level.ValueChanged+=(o,e)=>{value.Text=level.Value.ToString();if(!refreshing){Engine.pc_set(Engine.pc_track_param(tr,0),level.Value);Changed();}};levels.Add(level);strip.Controls.Add(level,0,2);strip.Controls.Add(value,0,3);Tip(level,"How loud "+tracks[i]+" is. 0 silences it.");
   levelRows[i]=new SliderRow{Bar=level,Value=value,Name=null,Format=v=>v.ToString()};
   EventHandler pick=(o,e)=>{selected=tr;RefreshEditor();};strip.Click+=pick;patch.Click+=pick;value.Click+=pick;strips.Controls.Add(strip,i,0);stripCards[i]=strip;}
  layout.Controls.Add(mixer,0,0);
  var heading=Columns(-100,250);trackName=new PartLabel{Text="Lead",Font=Ui.Font(16,true),ForeColor=Bone,Dock=DockStyle.Fill,TextAlign=ContentAlignment.MiddleLeft,Margin=new Padding(8,3,3,3)};heading.Controls.Add(trackName,0,0);
  plugLevels=new SoftToggle{Text="Even out patch levels",ForeColor=Bone,Font=Ui.Font(10),AutoSize=false,Dock=DockStyle.Fill,Checked=true,AccessibleName="Even out patch levels"};heading.Controls.Add(plugLevels,1,0);layout.Controls.Add(heading,0,1);
  var lower=Columns(-55,-45);layout.Controls.Add(lower,0,2);
  right=Card(1);right.Padding=new Padding(10);Rows(right,26,40,40,40,40,40,34,40,46,-100);lower.Controls.Add(right,0,0);
  right.Controls.Add(TextLabel("Sound",12,Ui.Muted),0,0);
  voiceRow=Columns(114,-100,140,-100);voiceLabel=TextLabel("Instrument",12,Bone);voiceRow.Controls.Add(voiceLabel,0,0);voice=Combo();voiceRow.Controls.Add(voice,1,0);right.Controls.Add(voiceRow,0,2);soundRowControls[2]=voiceRow;
  Tip(voice,"Choose this part's sound. Near the end are acoustic instruments modelled from recordings; the Drone and Lead end with a dinosaur voice, shaped on the Creatures page. Skin drums choose a beat instead.");
  BuildCast();BuildSurgeRow();BuildPluginRows();
  instrumentHint=Hint("");instrumentHint.TextAlign=ContentAlignment.BottomLeft;right.Controls.Add(instrumentHint,0,9);
  var side=Table(1);side.Padding=new Padding(0);Rows(side,146,-100);lower.Controls.Add(side,1,0);
  var tone=Card(1);tone.Padding=new Padding(10,6,10,6);Rows(tone,26,-100);tone.Controls.Add(TextLabel("Tone",12,Ui.Muted),0,0);var toneRows=Sliders();toneRows.Padding=new Padding(0);tone.Controls.Add(toneRows,0,1);side.Controls.Add(tone,0,0);
  var env=Card(1);env.Padding=new Padding(10,6,10,6);Rows(env,36,-100);var envHead=Columns(-100,170);envHead.Controls.Add(TextLabel("Envelope",12,Ui.Muted),0,0);envelopeView=new EnvelopeView{Dock=DockStyle.Fill,Margin=new Padding(3,4,3,4)};envHead.Controls.Add(envelopeView,1,0);env.Controls.Add(envHead,0,0);var envRows=Sliders();envRows.Padding=new Padding(0);env.Controls.Add(envRows,0,1);side.Controls.Add(env,0,1);
  envelopeView.Values=()=>new[]{EnvelopeShown(4),EnvelopeShown(5),EnvelopeShown(6),EnvelopeShown(7)};
  string[] soundNames={"Level","Filter","Movement","Reverb","Attack","Decay","Sustain","Release"};soundRows.Add(null);   /* (Level: the chosen part's mixer fader, put here by RefreshEditor) */
  for(int i=1;i<8;i++){int c=i;soundRows.Add(AddSlider(i<4?toneRows:envRows,i<4?i-1:i-4,soundNames[i],0,127,0,Bone,v=>SetSound(c,v),v=>SoundText(c,v)));}PercentRows(toneRows,3);PercentRows(envRows,4);
  voice.SelectedIndexChanged+=(o,e)=>{if(!refreshing&&voice.SelectedIndex>=0&&selected==6){ChooseCreature(voice,0);return;}if(!refreshing&&voice.SelectedIndex>=0){if(selected==5)Engine.pc_beat_set(voice.SelectedIndex);else Engine.pc_set(Engine.pc_voice_param(selected),voice.SelectedIndex);Changed();RefreshSaurus();RefreshStrips();}};
 }
 int EnvelopeShown(int row){var r=soundRows[row];return r.Bar.Enabled?r.Bar.Value:0;}
 // ---- Conductor: on or off with its form and seed, the plan of the form playing, then its shape and the phrase banks
 void BuildConductor(TabPage page){
  var compRoot=Table(1);compRoot.Padding=new Padding(0);Rows(compRoot,66,PlanHeight(1)+60,-100);page.Controls.Add(compRoot);planRoot=compRoot;
  var head=Card(7);head.Padding=new Padding(10,8,10,8);foreach(float w in new float[]{150,-100,56,44,118,44,204})head.ColumnStyles.Add(w>0?new ColumnStyle(SizeType.Absolute,w):new ColumnStyle(SizeType.Percent,-w));PercentRows(head,1);compRoot.Controls.Add(head,0,0);
  expanded=new SoftToggle{Text="Conductor",Dock=DockStyle.Fill,Checked=false};expanded.CheckedChanged+=(o,e)=>{if(!refreshing){Engine.pc_planner_set(0,0);Engine.pc_direction_set(0,expanded.Checked?1:0);Changed();planView.Invalidate();UpdateStatus();}};head.Controls.Add(expanded,0,0);Tip(expanded,"Build the piece up, give parts the spotlight, then bring it back down, in one of seven forms of 16 to 64 bars; the seed chooses the order. Off, the original parts play freely.");
  formLabel=TextLabel("",12,Ui.Muted);formLabel.Margin=new Padding(12,3,3,3);head.Controls.Add(formLabel,1,0);
  head.Controls.Add(TextLabel("Seed",12,Ui.Muted),2,0);
  seed=new NumericUpDown{Minimum=1,Maximum=int.MaxValue,Value=7391,Font=Ui.Font(12),BackColor=Ui.Card,ForeColor=Bone,BorderStyle=BorderStyle.None,Dock=DockStyle.Fill,Margin=new Padding(0),AccessibleName="Seed",TextAlign=HorizontalAlignment.Center};seed.Controls[0].Visible=false;   /* (the native spinner is light-themed: the buttons beside it step instead; arrow keys still step) */seed.ValueChanged+=(o,e)=>{if(!refreshing){Engine.pc_direction_set(3,(int)seed.Value);planView.Invalidate();Changed();}};var seedField=new SoftField{Dock=DockStyle.Fill,Margin=new Padding(3,4,3,4)};seedField.Controls.Add(seed);
  var seedDown=Btn("-");seedDown.Dock=DockStyle.Fill;seedDown.AccessibleName="Seed down";seedDown.Click+=(o,e)=>seed.DownButton();var seedUp=Btn("+");seedUp.Dock=DockStyle.Fill;seedUp.AccessibleName="Seed up";seedUp.Click+=(o,e)=>seed.UpButton();head.Controls.Add(seedDown,3,0);head.Controls.Add(seedField,4,0);head.Controls.Add(seedUp,5,0);Tip(seedDown,"One seed lower: another journey.");Tip(seedUp,"One seed higher: another journey.");Tip(seed,"A number guiding the Conductor's choices. Change it for another journey. It does not fix every detail of the performance.");
  var fresh=Btn("Return to classic…");fresh.Dock=DockStyle.Fill;fresh.Click+=(o,e)=>{Engine.pc_planner_set(0,0);Engine.pc_direction_set(0,0);for(int i=0;i<4;i++)Engine.pc_bank_set(i,0);Engine.pc_prog_set(0);Engine.pc_cast_clear();bool was=refreshing;refreshing=true;foreach(var r in bankRows)r.Set(0,100,0);chordRow.Set(0,100,0);refreshing=was;RefreshCast();expanded.Checked=false;planView.Invalidate();Changed();};head.Controls.Add(fresh,6,0);Tip(fresh,"Switch off the Conductor, every phrase bank, the Chord bank and every scene's creature cast (Creature calls' Creature 2 and 3, and Creature answers), returning to the classic NightClaw generator.");
  var plan=Card(1);plan.Padding=new Padding(8,6,8,8);Rows(plan,30,-100);var planHead=Columns(130,-100);planHead.Controls.Add(CardTitle("The plan"),0,0);planHint=Hint("");planHint.TextAlign=ContentAlignment.MiddleRight;planHead.Controls.Add(planHint,1,0);plan.Controls.Add(planHead,0,0);
  planView=new BufferedPanel{Dock=DockStyle.Fill,BackColor=PanelColor,Margin=new Padding(0)};planView.Paint+=PaintPlan;page.Resize+=(o,e)=>FitPlan();planView.Resize+=(o,e)=>FitPlan();plan.Controls.Add(planView,0,1);Tip(planView,"The form playing, four bars a stage, eight stages at a time (a longer form turns the page). The highlighted stage and the red line show where the music is now.");compRoot.Controls.Add(plan,0,1);
  compose=Columns(-50,-50);compRoot.Controls.Add(compose,0,2);
  var shape=Card(1);shape.Padding=new Padding(10);Rows(shape,32,-100,52);shape.Controls.Add(CardTitle("Shape"),0,0);var direct=Sliders();direct.Padding=new Padding(0);direct.ColumnStyles[0].Width=176;direct.ColumnStyles[2].Width=70;shape.Controls.Add(direct,0,1);shape.Controls.Add(Hint("Your mix and held-note lengths stay yours."),0,2);compose.Controls.Add(shape,0,0);
  var bankCard=Card(1);bankCard.Padding=new Padding(10);Rows(bankCard,32,-100,52);bankCard.Controls.Add(CardTitle("Phrase banks"),0,0);var banks=Sliders();banks.Padding=new Padding(0);banks.ColumnStyles[0].Width=176;banks.ColumnStyles[2].Width=70;bankCard.Controls.Add(banks,0,1);bankCard.Controls.Add(Hint("How often a part plays a written phrase."),0,2);compose.Controls.Add(bankCard,1,0);
  string[] names={"Focus","Closing space","Development"};for(int i=0;i<3;i++){int c=i==2?4:i+1;composerRows.Add(AddSlider(direct,i,names[i],0,100,Engine.pc_direction_get(c),Bone,v=>Engine.pc_direction_set(c,v),v=>v+"%"));}answersRow=AddSlider(direct,3,"Creature answers",0,100,Engine.pc_answers_get(),Bone,v=>Engine.pc_answers_set(v),v=>v==0?"Off":v+"%");PercentRows(direct,4);
  for(int i=0;i<4;i++){int part=BankPart[i];bankRows[i]=AddSlider(banks,i,BankName[i],0,100,Engine.pc_bank_get(part),Bone,v=>Engine.pc_bank_set(part,v),v=>v==0?"Off":v+"%");}chordRow=AddSlider(banks,4,"Chord bank",0,100,Engine.pc_prog_get(),Bone,v=>Engine.pc_prog_set(v),v=>v==0?"Off":v+"%");PercentRows(banks,5);
 }
 // ---- Scene: its key and tempo, its space, and how the piece moves (all saved with the scene)
 void BuildScene(TabPage page){
  var settings=Columns(-50,-50);page.Controls.Add(settings);var leftCol=Table(1);leftCol.Padding=new Padding(0);Rows(leftCol,232,-100);settings.Controls.Add(leftCol,0,0);
  var key=Card(1);key.Padding=new Padding(10);Rows(key,32,38,80,40);key.Controls.Add(CardTitle("Key & tempo"),0,0);leftCol.Controls.Add(key,0,0);
  var tempo=Sliders();tempo.Padding=new Padding(0);tempo.ColumnStyles[0].Width=90;tempo.ColumnStyles[2].Width=80;key.Controls.Add(tempo,0,1);
  var space=Card(1);space.Padding=new Padding(10);Rows(space,32,-100,52);space.Controls.Add(CardTitle("Space"),0,0);var spaceRows=Sliders();spaceRows.Padding=new Padding(0);spaceRows.ColumnStyles[0].Width=90;spaceRows.ColumnStyles[2].Width=80;space.Controls.Add(spaceRows,0,1);space.Controls.Add(Hint("The room around the whole scene. Each part's own Reverb is on Parts."),0,2);leftCol.Controls.Add(space,0,1);
  var moves=Card(1);moves.Padding=new Padding(10);Rows(moves,32,-100,52);moves.Controls.Add(CardTitle("How the piece moves"),0,0);var moveRows=Sliders();moveRows.Padding=new Padding(0);moveRows.ColumnStyles[0].Width=120;moveRows.ColumnStyles[2].Width=90;moves.Controls.Add(moveRows,0,1);moves.Controls.Add(Hint("Saved with the scene. Reset scene on Perform restores it."),0,2);settings.Controls.Add(moves,1,0);
  for(int i=0;i<11;i++){int id=Engine.pc_global_id(i);
   if(i==1){var row=Columns(90,-100);row.Controls.Add(TextLabel(Engine.ParamName(id),12,Bone),0,0);int lo=Engine.pc_min(id),hi=Engine.pc_max(id),n=hi-lo+1,cols=(n+1)/2;var notes=ButtonGrid(cols,2);var keys=new List<SoftButton>();
     for(int v=lo;v<=hi;v++){int value=v;var b=(SoftButton)Btn(Engine.ValueText(id,v));b.Dock=DockStyle.Fill;b.Margin=new Padding(2);b.AccessibleName=Engine.ParamName(id)+" "+b.Text;b.Click+=(o,e)=>{if(refreshing)return;Engine.pc_set(id,value);foreach(var k in keys){k.Selected=k==b;k.Invalidate();}Changed();};Tip(b,HelpText("Root"));keys.Add(b);notes.Controls.Add(b,(v-lo)%cols,(v-lo)/cols);}
     row.Controls.Add(notes,1,0);key.Controls.Add(row,0,2);
     globalRows.Add(new SliderRow{Format=v=>Engine.ValueText(id,v),Show=v=>{for(int k=0;k<keys.Count;k++){keys[k].Selected=k==v-lo;keys[k].Invalidate();}}});continue;}
   if(i==2){var row=Columns(90,-100);row.Controls.Add(TextLabel(Engine.ParamName(id),12,Bone),0,0);var mode=Combo();int lo=Engine.pc_min(id);for(int v=lo;v<=Engine.pc_max(id);v++)mode.Items.Add(Engine.ValueText(id,v));mode.AccessibleName=Engine.ParamName(id);mode.SelectedIndexChanged+=(o,e)=>{if(!refreshing&&mode.SelectedIndex>=0){Engine.pc_set(id,lo+mode.SelectedIndex);Changed();}};Tip(mode,HelpText("Mode"));row.Controls.Add(mode,1,0);key.Controls.Add(row,0,3);
     globalRows.Add(new SliderRow{Format=v=>Engine.ValueText(id,v),Show=v=>{bool was=refreshing;refreshing=true;mode.SelectedIndex=Math.Max(0,Math.Min(mode.Items.Count-1,v-lo));refreshing=was;}});continue;}
   bool fx=i>=4&&i<=6;var host=i==0?tempo:fx?spaceRows:moveRows;int at=i==0?0:fx?i-4:i==3?0:i-6;
   globalRows.Add(AddSlider(host,at,Engine.ParamName(id),Engine.pc_min(id),Engine.pc_max(id),Engine.pc_get(id),Bone,v=>Engine.pc_set(id,v),v=>Engine.ValueText(id,v)));}
  PercentRows(tempo,1);PercentRows(spaceRows,3);PercentRows(moveRows,5);
 }
 TableLayoutPanel PadGroup(string title,bool creatures){var card=Card(1);card.Padding=new Padding(8,2,8,6);card.Margin=new Padding(3,4,3,0);Rows(card,24,-100);var caption=TextLabel(title,12,Ui.Muted);caption.Margin=new Padding(3,0,3,0);card.Controls.Add(caption,0,0);var row=ButtonGrid(8,1);string[] calls={"Herd","Raptor","Hoot","Moan","Nest","Croak","Hadro","Snort"};
  for(int i=0;i<8;i++){int k=i;var pad=(SoftButton)Btn(creatures?calls[i]:(i+1).ToString());pad.Pad=true;pad.Font=Ui.Font(12);pad.Dock=DockStyle.Fill;pad.Margin=new Padding(2);pad.AccessibleName=creatures?calls[i]+" call":"Lead pad "+(i+1);
   if(creatures){pad.Edge=Ui.SulfurDark;pad.Click+=(o,e)=>{if(StartAudio())Engine.pc_call(k);};Tip(pad,"Click for a "+calls[i]+" creature call.");}
   else{int pressed=-1;Action release=()=>{if(pressed>=0&&!midiOwnsLead)Engine.pc_note(pressed,0);pressed=-1;pad.Selected=false;pad.Invalidate();};pad.MouseDown+=(o,e)=>{if(e.Button!=MouseButtons.Left||!StartAudio())return;ResetMidiNotes();pressed=Engine.pc_pad_note(k);Engine.pc_note(pressed,1);pad.Capture=true;pad.Selected=true;pad.Invalidate();};pad.MouseUp+=(o,e)=>{release();pad.Capture=false;};pad.MouseCaptureChanged+=(o,e)=>{if(!pad.Capture)release();};pad.Leave+=(o,e)=>release();heldToolReleases.Add(release);pad.KeyDown+=(o,e)=>{if((e.KeyCode==Keys.Space||e.KeyCode==Keys.Enter)&&pressed<0&&StartAudio()){ResetMidiNotes();pressed=Engine.pc_pad_note(k);Engine.pc_note(pressed,1);pad.Selected=true;pad.Invalidate();e.Handled=true;e.SuppressKeyPress=true;}};pad.KeyUp+=(o,e)=>release();Tip(pad,"Hold to play the Lead in the scene's scale. Let go to stop. The Lead remembers what you play.");}
   row.Controls.Add(pad,i,0);}card.Controls.Add(row,0,1);return card;}
 void BlendSurfaces(Control parent){var layout=parent as TableLayoutPanel;if(layout!=null&&layout.RowStyles.Count==0)PercentRows(layout,Math.Max(1,layout.RowCount));foreach(Control c in parent.Controls){if(c is TableLayoutPanel&&!(c is StripCard)&&parent.BackColor==PanelColor)c.BackColor=PanelColor;BlendSurfaces(c);}}
 void ReloadDevices(){device.Items.Clear();device.Items.Add("Windows default output");for(int i=0;i<Engine.pc_audio_devices();i++){var n=new StringBuilder(512);Engine.pc_audio_name(i,n,512);device.Items.Add(n.ToString());}device.SelectedIndex=0;if(midiCatalog!=null)midiCatalog.Get(4405).High=device.Items.Count-1;device.SelectedIndexChanged+=(s,e)=>{if(audio)StopAudio();};}
 bool StartAudio(){if(audio)return true;int hr=Engine.pc_audio_start(device.SelectedIndex-1);if(hr!=0){Engine.pc_audio_stop();MessageBox.Show(this,"Could not open this audio output (0x"+hr.ToString("X8")+"). Choose another output and try again.","Audio output");return false;}audio=true;return true;}
 void StopAudio(){ResetMidiNotes();Engine.pc_play(0);Engine.pc_panic();Engine.pc_audio_stop();audio=false;RefreshTools();UpdateStatus();}
 void TogglePlay(){if(Engine.pc_playing()!=0){ResetMidiNotes();Engine.pc_play(0);}else if(StartAudio())Engine.pc_play(1);UpdateStatus();}
 // The Now block under the rail: playing or not, the scene, the Conductor's form, stage, focus and bar (or the
 // generator playing), and how hard the audio is working. Also the Conductor page's form and bar.
 void UpdateStatus(){UpdateToolReadings();string playText=Engine.pc_playing()!=0?"Rest":"Play";if(play.Text!=playText){play.Text=playText;var b=play as SoftButton;if(b!=null){b.Selected=Engine.pc_playing()!=0;b.Invalidate();}}
  string[] roles={"Lead","Sequence","Sequence 2","Ensemble","Space"};int bar=Engine.pc_direction_stat(1),actual=Engine.pc_direction_stat(0),planned=Engine.pc_direction_stat(8),length=Engine.pc_direction_stat(21)*4,at=bar-Engine.pc_direction_stat(22)+1;string focus=roles[actual];if(actual==3&&planned<3)focus=roles[planned]+" resting / Ensemble";else if(actual==0&&planned!=0)focus="Lead (manual)";
  string form=Engine.FormName(Engine.pc_direction_stat(19));
  string text=(Engine.pc_playing()!=0?"Playing":"Stopped")+"\n"+Engine.SceneName(Engine.pc_scene_current())+"\n"+(expanded.Checked?form+": "+PlanStages[Engine.pc_direction_stat(13)]+"\n"+focus+"\nBar "+at+" of "+length:Engine.pc_planner_get(0)!=0?"Saved legacy Lead planner":"Classic generator")+"\nAudio "+Engine.pc_audio_load().ToString("0.0")+"%";
  if(audio&&Engine.pc_audio_error()!=0){StopAudio();text="Audio output disconnected. Select an output and press Play.";}
  if(state.Text!=text)state.Text=text;
  string formText=expanded.Checked?form+" · "+length+" bars":"Classic generator";if(formLabel.Text!=formText)formLabel.Text=formText;
  string planText=expanded.Checked?"Bar "+at+" of "+length+" · the red line is where the music is now":"Switch the Conductor on to follow a form.";if(planHint.Text!=planText)planHint.Text=planText;}
 void SetSound(int c,int v){if(c<4){Engine.pc_set(Engine.pc_track_param(selected,c),v);if(c==0){refreshing=true;levels[selected].Value=v;refreshing=false;}}else if(selected==5&&c==5)Engine.pc_set(Engine.pc_percussion_decay_id(),v);else Engine.pc_envelope_set(selected,c-4,v);if(c>=4)envelopeView.Invalidate();}
 string SoundText(int c,int v){if(c<4)return Engine.ValueText(Engine.pc_track_param(selected,c),v);if(selected==5)return c==5?Engine.ValueText(Engine.pc_percussion_decay_id(),v):"—";if(v<0)return "Voice";if(c==6)return (v*100/127)+"%";return EnvelopeTime(v)+" ms";}
 static int EnvelopeTime(int v){return (int)(Engine.pc_envelope_ms10(v)/10);}
 // The Creature calls' cast (shown with that part only, under its own creature on the Sound card): the scene's
 // Creature 2, in the middle distance, and Creature 3, far off. How often one answers another, or the Lead, is the
 // project's Creature answers, on the Conductor page.
 void BuildCast(){
  for(int s=0;s<2;s++){int slot=s+1;var row=Columns(114,-100);row.Controls.Add(TextLabel(slot==1?"Creature 2":"Creature 3",12,Bone),0,0);var c=Combo();c.AccessibleName=slot==1?"Creature 2, middle distance":"Creature 3, far off";c.SelectedIndexChanged+=(o,e)=>ChooseCreature(c,slot);   /* (its entries: FillCreatures, by RefreshCast) */castCombos[s]=c;row.Controls.Add(c,1,0);right.Controls.Add(row,0,3+s);soundRowControls[3+s]=row;Tip(c,(slot==1?"Creature 2: a second creature, in the middle distance, quieter and darker than the scene's own. None leaves it out.":"Creature 3: a third creature, far off, quieter, darker and wetter still. None leaves it out.")+" Designed: your creatures from the Creatures page. Legacy: the synthesized ones (shown with the switch on the Creatures page).");}
 }
 void RefreshCast(){bool was=refreshing;refreshing=true;for(int s=0;s<2;s++)FillCreatures(castCombos[s],s+1);if(selected==6)FillCreatures(voice,0);answersRow.Set(0,100,Engine.pc_answers_get());bool calls=selected==6;
  LayoutVoiceRow();
  if(calls)voiceLabel.Text="Creatures";refreshing=was;RefreshSaurus();}   // (the Creatures page's)
 void RefreshEditor(){Ui.Hold(tabs.TabPages[0],RefreshEditorNow);}   // (the Parts page drawn once, when all of it is set)
 void RefreshEditorNow(){
  refreshing=true;trackName.Text=tracks[selected];trackName.Dot=PartColor(selected);trackName.Invalidate();for(int i=0;i<7;i++){var b=(SoftButton)trackButtons[i];b.Selected=i==selected;b.Invalidate();stripCards[i].Selected=i==selected;}
  soundRows[0]=levelRows[selected];   /* (the chosen part's Level: its mixer fader) */
  voice.Items.Clear();voiceLabel.Text=selected==5?"Beat":"Instrument";
  if(selected==5){for(int i=0;i<Engine.pc_beat_count();i++)voice.Items.Add(Engine.BeatName(i));voice.SelectedIndex=Engine.pc_beat();}
  else if(selected==6)FillCreatures(voice,0);   /* (the scene's creature: designed and legacy, as the cast's lists) */
  else{int p=Engine.pc_voice_param(selected);for(int i=0;i<=Engine.pc_max(p);i++)voice.Items.Add(Engine.ValueText(p,i));voice.SelectedIndex=Engine.pc_get(p);}
  for(int i=0;i<8;i++){if(i<4){int p=Engine.pc_track_param(selected,i);soundRows[i].Set(Engine.pc_min(p),Engine.pc_max(p),Engine.pc_get(p));if(i==0)continue;}else if(selected==5&&i==5){int id=Engine.pc_percussion_decay_id();soundRows[i].Set(Engine.pc_min(id),Engine.pc_max(id),Engine.pc_get(id));}else{bool own=selected<4&&Engine.pc_plug_mapped(selected)!=0;soundRows[i].Set(own?0:-1,127,Engine.pc_envelope_get(selected,i-4));}   /* (Surge's Amp EG: always its own time, never "Voice") */soundRows[i].Bar.Enabled=selected!=5||i<4||i==5;soundRows[i].Name.Enabled=soundRows[i].Value.Enabled=soundRows[i].Bar.Enabled;Tip(soundRows[i].Bar,HelpText(i==2?(selected==5?"Ghosts":selected==6?"Auto chance":"Movement"):soundRows[i].Name.Text));}
  soundRows[2].Name.Text=selected==5?"Ghosts":selected==6?"Auto chance":"Movement";envelopeView.Enabled=selected!=5;envelopeView.Invalidate();
  refreshing=false;RefreshCast();RefreshPlugins();RefreshStrips();
 }
 // What each mixer strip plays, under its name: a melodic part's plugin patch (Surge's, or another plugin's name), else
 // its own voice; the Skin drums' beat; the Creature calls' creature. The whole name is in its tooltip.
 void RefreshStrips(){for(int i=0;i<7;i++){string t;
   if(i<4&&Engine.pc_plug_status(i)==1&&(SurgeOn||Engine.pc_get(Engine.pc_voice_param(i))==Engine.pc_plug_voice(i))){t=Engine.PlugPatch(i);if(t=="")t=Engine.PlugName(i);}
   else if(i<5)t=Engine.ValueText(Engine.pc_voice_param(i),Engine.pc_get(Engine.pc_voice_param(i)));
   else if(i==5)t=Engine.BeatName(Engine.pc_beat());
   else{int des=Engine.pc_des_slot_get(0);var d=des>=0?Designs.ById(des):null;t=d!=null?d.Name:Engine.CreatureName(Engine.pc_get(Engine.pc_voice_param(6)));}
   if(stripPatch[i].Text!=t){stripPatch[i].Text=t;help.SetToolTip(stripPatch[i],tracks[i]+": "+t);}}}
 void RefreshAll(){seenCycle=Engine.pc_cycle();refreshing=true;masterSlider.Set(0,4096,Engine.pc_master_get());scene.SelectedIndex=Engine.pc_scene_current();for(int i=0;i<7;i++)levelRows[i].Set(0,100,Engine.pc_get(Engine.pc_track_param(i,0)));for(int i=0;i<11;i++){int p=Engine.pc_global_id(i);globalRows[i].Set(Engine.pc_min(p),Engine.pc_max(p),Engine.pc_get(p));}for(int i=0;i<4;i++)bankRows[i].Set(0,100,Engine.pc_bank_get(BankPart[i]));chordRow.Set(0,100,Engine.pc_prog_get());expanded.Checked=Engine.pc_direction_get(0)!=0;seed.Value=Math.Max(1,Engine.pc_direction_get(3));for(int i=0;i<3;i++)composerRows[i].Set(0,100,Engine.pc_direction_get(i==2?4:i+1));refreshing=false;RefreshEditor();RefreshTools();RefreshSaurus();planView.Invalidate();UpdateStatus();}
 // The plan: the form's stages (eight at a time: a longer form's second page while it plays there), in one row when
 // the window is wide enough for their captions, else two rows of four; each with the part in front, in its colour, and
 // its bars, a ruler of the bars under each row, and a red line where the music is.
 void PaintPlan(object sender,PaintEventArgs e){var g=e.Graphics;g.SmoothingMode=System.Drawing.Drawing2D.SmoothingMode.AntiAlias;g.Clear(PanelColor);int bar=Engine.pc_direction_stat(1),start=Engine.pc_direction_where(bar,4),count=Engine.pc_direction_where(bar,3),now=Engine.pc_direction_where(bar,2),page=now/8,n=Math.Min(8,count-page*8);
  using(var font=(Font)Ui.Font(12).Clone()){int th=TextHeight(font);
   for(int i=0;i<n;i++){int stage=page*8+i,at=start+stage*4,kind=Engine.pc_direction_where(at,0),role=Engine.pc_direction_preview(at);var r=PlanCard(i);bool active=expanded.Checked&&stage==now;
    Ui.Fill(g,r,active?Color.FromArgb(42,26,36):Color.FromArgb(20,14,19),10);Ui.Outline(g,r,active?Red:Color.FromArgb(46,35,48),10);
    int x=r.X+PlanInset,w=r.Width-2*PlanInset,y=r.Y+PlanPad;
    Ui.Text(g,PlanStages[kind],font,expanded.Checked?Bone:Ui.Muted,new Rectangle(x,y,w,th),TextFormatFlags.VerticalCenter);
    Ui.Text(g,PlanLine(role,stage),font,expanded.Checked?PlanRoleColor(role):Ui.Muted,new Rectangle(x,y+th+PlanLineGap,w,th),TextFormatFlags.VerticalCenter);
    Ui.Text(g,PlanBars(stage),font,Ui.Muted,new Rectangle(x,y+2*(th+PlanLineGap),w,th),TextFormatFlags.VerticalCenter);
    int rulerY=r.Bottom+PlanRulerGap;for(int k=0;k<4;k++){float tx=r.X+r.Width*(k+0.5f)/4;using(var pen=new Pen(k==0?Ui.Muted:Ui.Line))g.DrawLine(pen,tx,rulerY+(k==0?0:5),tx,rulerY+PlanRulerHeight);}}
   if(expanded.Checked&&now>=page*8&&now<page*8+n){var r=PlanCard(now-page*8);float x=r.X+r.Width*(Math.Max(0,bar-start-now*4)%4+0.5f)/4;using(var b=new SolidBrush(Red))g.FillRectangle(b,x-1,r.Y,2,r.Height+PlanRulerGap+PlanRulerHeight);}}}
 const int PlanPad=8,PlanLineGap=3,PlanGap=6,PlanInset=6,PlanRulerGap=5,PlanRulerHeight=12;
 static readonly string[] PlanStages={"Statement","Build","Lead","Drive","Contrast","Return","Climax","Release"};
 static readonly string[] PlanRoles={"Lead","Sequence","Sequence 2","Ensemble","Space"};
 static string PlanLine(int role,int stage){return PlanRoles[role];}
 static string PlanBars(int stage){return "Bars "+(stage*4+1)+"–"+(stage*4+4);}
 static Color PlanRoleColor(int role){return role==0?Bone:role<3?Purple:Ui.Muted;}
 static int TextHeight(Font f){return TextRenderer.MeasureText("Ag",f,Size.Empty,TextFormatFlags.NoPadding).Height;}
 static int PlanCardHeight(){int th=TextHeight(Ui.Font(12));return PlanPad+3*th+2*PlanLineGap+PlanPad;}
 static int PlanRowHeight(){return PlanCardHeight()+PlanRulerGap+PlanRulerHeight+PlanGap;}
 static int PlanHeight(int rows){return rows*PlanRowHeight();}
 // the widest caption a card holds (its stage, part and bars), and so how many cards fit in a row
 static int planWidest;
 static int PlanWidest(){if(planWidest==0)using(var f=(Font)Ui.Font(12).Clone()){foreach(var t in PlanStages)planWidest=Math.Max(planWidest,TextRenderer.MeasureText(t,f,Size.Empty,TextFormatFlags.NoPadding).Width);foreach(var t in PlanRoles)planWidest=Math.Max(planWidest,TextRenderer.MeasureText(t,f,Size.Empty,TextFormatFlags.NoPadding).Width);for(int s=0;s<16;s++)planWidest=Math.Max(planWidest,TextRenderer.MeasureText(PlanBars(s),f,Size.Empty,TextFormatFlags.NoPadding).Width);}return planWidest;}
 int PlanColumns{get{return (planView.Width-7*PlanGap)/8-2*PlanInset>=PlanWidest()?8:4;}}
 Rectangle PlanCard(int i){int cols=PlanColumns,w=(planView.Width-(cols-1)*PlanGap)/cols;return new Rectangle((i%cols)*(w+PlanGap),(i/cols)*PlanRowHeight(),w,PlanCardHeight());}
 // the plan's row in the page: as tall as its rows of cards
 void FitPlan(){if(planRoot==null||planView.Width<=0)return;float want=PlanHeight(PlanColumns==8?1:2)+Px(60);var o=planRoot.RowStyles[1];if(Math.Abs(o.Height-want)>0.5f)planRoot.RowStyles[1]=new RowStyle(SizeType.Absolute,want);}
 bool ConfirmDiscard(){return !dirty||MessageBox.Show(this,"Discard unsaved changes?","NightClaw",MessageBoxButtons.YesNo)==DialogResult.Yes;}
 void SaveProject(bool choose){if(choose||path==""){using(var d=new SaveFileDialog{Filter="NightClaw project|*.nightclaw",DefaultExt="nightclaw",FileName="NightClaw"}){if(d.ShowDialog(this)!=DialogResult.OK)return;path=d.FileName;}}try{var data=new byte[Engine.pc_save_size()];if(Engine.pc_save(data,data.Length)!=data.Length)throw new IOException("Could not capture project.");string tmp=path+".tmp";File.WriteAllBytes(tmp,data);if(File.Exists(path))File.Replace(tmp,path,null);else File.Move(tmp,path);dirty=false;Text="NightClaw PC 0.5.0 — "+Path.GetFileName(path);}catch(Exception ex){MessageBox.Show(this,ex.Message,"Could not save");}}
 void OpenProject(){if(!ConfirmDiscard())return;using(var d=new OpenFileDialog{Filter="NightClaw project|*.nightclaw"}){if(d.ShowDialog(this)!=DialogResult.OK)return;try{byte[] data=File.ReadAllBytes(d.FileName);ResetMidiNotes();ClosePlugEditors();Cursor=Cursors.WaitCursor;int loaded;try{loaded=Engine.pc_load(data,data.Length);}finally{Cursor=Cursors.Default;}if(loaded!=0)throw new IOException("This file is damaged or is not a compatible NightClaw PC project.");Designs.Scan();RefreshDesignList();   /* (the designed creatures it names: known, or Missing) */path=d.FileName;dirty=false;RefreshAll();Text="NightClaw PC 0.5.0 — "+Path.GetFileName(path);}catch(Exception ex){MessageBox.Show(this,ex.Message,"Could not open");}}}
 void OnClosing(object sender,FormClosingEventArgs e){if(!ConfirmDiscard()){e.Cancel=true;return;}if(recording)StopRecording();SaveDesignNow();Engine.pc_mic_close();timer.Stop();CloseMidi();Engine.pc_audio_stop();ClosePlugEditors();for(int i=0;i<Engine.pc_plug_slots();i++)Engine.pc_plug_clear(i);}   // (the plugins shut down before the app)
 public void Smoke(string file){Directory.CreateDirectory(Path.GetDirectoryName(Path.GetFullPath(file)));ShowInTaskbar=false;Opacity=0;Show();Application.DoEvents();using(var bmp=new Bitmap(Width,Height)){CreateControl();PerformLayout();DrawToBitmap(bmp,new Rectangle(Point.Empty,bmp.Size));bmp.Save(file);}Console.WriteLine("UI rendered "+ClientSize);tabs.SelectedIndex=1;Application.DoEvents();using(var b=new Bitmap(Width,Height)){DrawToBitmap(b,new Rectangle(Point.Empty,b.Size));b.Save(Path.Combine(Path.GetDirectoryName(file),"composer.png"));}for(int tab=2;tab<tabs.TabPages.Count;tab++){tabs.SelectedIndex=tab;Application.DoEvents();using(var shot=new Bitmap(Width,Height)){DrawToBitmap(shot,new Rectangle(Point.Empty,shot.Size));shot.Save(Path.Combine(Path.GetDirectoryName(file),"tools-"+tab+".png"));}}tabs.SelectedIndex=5;midiViews.SelectedIndex=1;Application.DoEvents();using(var shot=new Bitmap(Width,Height)){DrawToBitmap(shot,new Rectangle(Point.Empty,shot.Size));shot.Save(Path.Combine(Path.GetDirectoryName(file),"midimix.png"));}WithExpandedSurface(window=>{window.Show(this);Application.DoEvents();using(var shot=new Bitmap(window.Width,window.Height)){window.DrawToBitmap(shot,new Rectangle(Point.Empty,shot.Size));shot.Save(Path.Combine(Path.GetDirectoryName(file),"midimix-expanded.png"));}window.Close();});using(var picker=new MidiDestinationPicker(midiCatalog,midimixSurface.Selected,SurfaceBinding(midimixSurface.Selected))){picker.Show(this);Application.DoEvents();using(var shot=new Bitmap(picker.Width,picker.Height)){picker.DrawToBitmap(shot,new Rectangle(Point.Empty,shot.Size));shot.Save(Path.Combine(Path.GetDirectoryName(file),"mapping-picker.png"));}}timer.Stop();CloseMidi();Dispose();}
 [STAThread] static int Main(string[] args){try{Application.EnableVisualStyles();Application.SetCompatibleTextRenderingDefault(false);if(args.Length>0&&(args[0]=="--self-test"||args[0]=="--soak"||args[0]=="--ui-test"||args[0]=="--smoke")){string d=Path.GetFullPath(args.Length>1?args[1]:".");if(args[0]=="--smoke")d=Path.GetDirectoryName(d);Designs.RootOverride=Path.Combine(d,"SAURUS");AppSettings.PathOverride=Path.Combine(d,"settings.txt");}   /* (the tests keep to their own folder: not Documents, not the saved settings) */
  if(args.Length>0&&args[0]=="--midi-test")return MidiTests.Run(args.Length>1?args[1]:".");if(args.Length>0&&args[0]=="--self-test")return Tests.Run(args.Length>1?args[1]:".");if(args.Length>0&&args[0]=="--soak")return Tests.Soak(args.Length>1?args[1]:".",args.Length>2?int.Parse(args[2]):60);using(var f=new NightClaw()){if(args.Length>0&&args[0]=="--ui-test"){f.UiChecks(args[1]);return 0;}if(args.Length>0&&args[0]=="--smoke"){if(args.Length>3)f.ClientSize=new Size(int.Parse(args[2]),int.Parse(args[3]));f.Smoke(args[1]);return 0;}Application.Run(f);}return 0;}catch(Exception ex){File.WriteAllText(Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"nightclaw-error.txt"),ex.ToString());if(args.Length==0)MessageBox.Show(ex.Message,"NightClaw could not start");return 1;}}
}


