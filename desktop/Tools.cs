// SPDX-License-Identifier: GPL-3.0-only
using System;using System.Collections.Generic;using System.Drawing;using System.Runtime.InteropServices;using System.Windows.Forms;
partial class NightClaw {
 TreeView toolTree;TableLayoutPanel toolEditor,toolLaneBits;int toolLaneParam=-1;Label toolTitle;TabPage performTab,toolsTab;
 readonly List<Action> heldToolReleases=new List<Action>();
 readonly List<CheckBox> transientChecks=new List<CheckBox>();
 readonly List<SliderRow> macroRows=new List<SliderRow>();
 bool toolsRefreshing;
 sealed class ToolGroup {public string Name;public List<int> Params=new List<int>();}
 string PtrName(IntPtr p){return Marshal.PtrToStringAnsi(p);}
 void BuildTools(){EnsureMidiCatalog();
  toolsTab=new TabPage("NightClaw tools"){BackColor=Dark};performTab=new TabPage("Perform"){BackColor=Dark};tabs.TabPages.Add(toolsTab);tabs.TabPages.Add(performTab);
  var split=Table(2);split.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,29));split.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,71));toolsTab.Controls.Add(split);
  toolTree=new TreeView{Dock=DockStyle.Fill,BackColor=PanelColor,ForeColor=Bone,Font=Ui.Font(10),ItemHeight=33,HideSelection=false,BorderStyle=BorderStyle.None};split.Controls.Add(toolTree,0,0);
  var right=Card(1);right.RowStyles.Add(new RowStyle(SizeType.Absolute,45));right.RowStyles.Add(new RowStyle(SizeType.Percent,100));right.RowStyles.Add(new RowStyle(SizeType.Absolute,45));split.Controls.Add(right,1,0);
  toolTitle=TextLabel("NightClaw tools",18,Bone);right.Controls.Add(toolTitle,0,0);toolEditor=Sliders();toolEditor.ColumnStyles[0].Width=136;toolEditor.AutoScroll=false;right.Controls.Add(toolEditor,0,1);
  right.Controls.Add(TextLabel("Explore every engine control. These edits save with your project.",11,Purple),0,2);
  var covered=new HashSet<int>();
  for(int i=0;i<Engine.pc_tool_group_count();i++){
   var group=new ToolGroup{Name=PtrName(Engine.pc_tool_group_name(i))};
   for(int j=0;j<12;j++){int p=Engine.pc_tool_group_param(i,j);if(p>=0){group.Params.Add(p);covered.Add(p);}}
   AddToolGroup(group);
  }
  var other=new ToolGroup{Name="Other engine controls"};for(int p=0;p<Engine.pc_param_count();p++)if(!covered.Contains(p))other.Params.Add(p);AddToolGroup(other);
  toolTree.Nodes.Add(new TreeNode("Custom scale"){Tag=-2});
  toolTree.DrawMode=TreeViewDrawMode.OwnerDrawText;toolTree.DrawNode+=(o,e)=>{var r=e.Bounds;r.Width=Math.Max(1,toolTree.ClientSize.Width-r.X-4);Ui.Fill(e.Graphics,r,e.Node==toolTree.SelectedNode?Color.FromArgb(65,25,40):PanelColor,6);Ui.Text(e.Graphics,e.Node.Text,toolTree.Font,Bone,r,TextFormatFlags.VerticalCenter|TextFormatFlags.EndEllipsis);};toolTree.ShowLines=false;toolTree.LineColor=Ui.Line;toolTree.HandleCreated+=(o,e)=>Ui.DarkScroll(toolTree);toolTree.ShowNodeToolTips=true;toolTree.AfterSelect+=(s,e)=>ShowToolNode(e.Node);toolTree.SelectedNode=toolTree.Nodes[0];
  BuildPerform();tabs.SelectedIndexChanged+=(s,e)=>{if(tabs.SelectedTab==performTab)RefreshTools();if(tabs.SelectedTab==toolsTab)ShowToolNode(toolTree.SelectedNode);if(tabs.SelectedIndex==0||tabs.SelectedIndex==2)RefreshAll();};
 }
 void AddToolGroup(ToolGroup group){if(group.Params.Count==0)return;var rootNode=new TreeNode(group.Name){Tag=group};foreach(int p in group.Params)rootNode.Nodes.Add(new TreeNode(Engine.ParamName(p)){Tag=p});rootNode.ToolTipText=HelpText(group.Name);foreach(TreeNode n in rootNode.Nodes)n.ToolTipText=HelpText(n.Text);toolTree.Nodes.Add(rootNode);}
 void DrawLane(TableLayoutPanel bits,int p){toolLaneBits=bits;toolLaneParam=p;bits.SuspendLayout();while(bits.Controls.Count>0)bits.Controls[0].Dispose();int value=Engine.pc_get(p);for(int bit=0;bit<16;bit++){int flag=1<<bit;var check=new StepToggle{Text=(bit+1).ToString(),Checked=(value&flag)!=0,Dock=DockStyle.Fill,Margin=new Padding(2),AccessibleName=Engine.ParamName(p)+" step "+(bit+1)};check.CheckedChanged+=(o,e)=>{int current=Engine.pc_get(p);Engine.pc_set(p,unchecked((short)(check.Checked?current|flag:current&~flag)));Changed();};Tip(check,"Switch step "+(bit+1)+" of "+Engine.ParamName(p)+" on or off.");bits.Controls.Add(check);}bits.ResumeLayout();}
 void ShowToolNode(TreeNode node){
  if(node==null||toolEditor==null)return;toolLaneBits=null;toolLaneParam=-1;toolEditor.SuspendLayout();while(toolEditor.Controls.Count>0)toolEditor.Controls[0].Dispose();toolEditor.RowStyles.Clear();toolEditor.RowCount=0;
  if(node.Tag is int&&(int)node.Tag==-2){toolTitle.Text="Custom scale";var notes=ButtonGrid(4,3);toolEditor.RowStyles.Add(new RowStyle(SizeType.Absolute,144));toolEditor.Controls.Add(notes,0,0);toolEditor.SetColumnSpan(notes,3);for(int step=0;step<12;step++){int bit=1<<step;var c=new StepToggle{Text=PtrName(Engine.pc_pool_note_name(step)),Checked=(Engine.pc_pool_get()&bit)!=0,Enabled=step!=0,Dock=DockStyle.Fill,Margin=new Padding(4)};bool changing=false;c.CheckedChanged+=(o,e)=>{if(changing)return;int mask=Engine.pc_pool_get(),next=c.Checked?mask|bit:mask&~bit;if(Engine.pc_pool_set(next)!=0){changing=true;c.Checked=!c.Checked;changing=false;}else Changed();};Tip(c,"Allow this note in the custom scale. Keep the root and at least two other notes.");notes.Controls.Add(c);}var hint=TextLabel("Keep the root and at least two other notes.",10,Ui.Muted);toolEditor.RowStyles.Add(new RowStyle(SizeType.Absolute,36));toolEditor.Controls.Add(hint,0,1);toolEditor.SetColumnSpan(hint,3);toolEditor.ResumeLayout();return;}
  var group=node.Tag as ToolGroup;var ids=group!=null?group.Params:new List<int>{(int)node.Tag};toolTitle.Text=node.Text;int row=0;var masks=new List<int>();foreach(int p in ids)if(Engine.pc_param_is_mask(p)!=0)masks.Add(p);
  if(masks.Count>0){int lane=masks[0];var label=TextLabel(Engine.ParamName(lane),10,Bone);toolEditor.Controls.Add(label,0,row);var bits=ButtonGrid(16,1);DrawLane(bits,lane);toolEditor.RowStyles.Add(new RowStyle(SizeType.Absolute,46));toolEditor.Controls.Add(bits,1,row);toolEditor.SetColumnSpan(bits,2);row++;
   if(masks.Count>1){var pick=Combo();foreach(int p in masks)pick.Items.Add(Engine.ParamName(p));pick.SelectedIndex=0;pick.SelectedIndexChanged+=(o,e)=>{int p=masks[pick.SelectedIndex];label.Text=Engine.ParamName(p);DrawLane(bits,p);};Tip(pick,"Choose the pattern lane to write. All sixteen steps are above; each lane keeps its own pattern.");toolEditor.RowStyles.Add(new RowStyle(SizeType.Absolute,42));toolEditor.Controls.Add(TextLabel("Edit lane",10,Bone),0,row);toolEditor.Controls.Add(pick,1,row);toolEditor.SetColumnSpan(pick,2);row++;}
  }
  foreach(int id in ids){int p=id;if(Engine.pc_param_is_mask(p)!=0)continue;var slider=AddSlider(toolEditor,row++,Engine.ParamName(p),Engine.pc_min(p),Engine.pc_max(p),Engine.pc_get(p),Bone,v=>Engine.pc_set(p,v),v=>Engine.ValueText(p,v));slider.Bar.Tag=p;slider.Name.Tag=slider;Tip(slider.Bar,ParamHelp(p));Tip(slider.Name,ParamHelp(p));Tip(slider.Value,ParamHelp(p));if(Engine.pc_param_is_midi(p)!=0){slider.Bar.Enabled=false;slider.Value.Text="Pending";Tip(slider.Bar,"External MIDI output routing is not available yet.");}}
  toolEditor.RowCount=row+1;toolEditor.RowStyles.Add(new RowStyle(SizeType.Percent,Math.Max(0,8-row)));BlendSurfaces(toolEditor);toolEditor.ResumeLayout();
 }
 CheckBox ToolToggle(string text,int kind,int flag){
  var c=new SoftToggle{Text=text,ForeColor=Bone,Font=Ui.Font(10),AutoSize=false,Width=180,Height=30,Tag=new[]{kind,flag}};
  c.CheckedChanged+=(s,e)=>{if(toolsRefreshing)return;int current=gestures.Base(kind);gestures.SetBase(kind,c.Checked?current|flag:current&~flag);};transientChecks.Add(c);Tip(c,HelpText(text));return c;
 }
 void ToolHold(Control panel,string text,int kind,int flag){
  var b=Btn(text);bool held=false;string source="mouse:"+(++gestureSerial);
  b.MouseDown+=(s,e)=>{if(e.Button==MouseButtons.Left){held=true;b.Capture=true;gestures.Acquire(source,kind,flag,flag);b.BackColor=Red;}};
  Action release=()=>{if(!held)return;held=false;gestures.Release(source);b.BackColor=PanelColor;};
  heldToolReleases.Add(release);
  b.MouseUp+=(s,e)=>{release();b.Capture=false;};b.MouseCaptureChanged+=(s,e)=>{if(!b.Capture)release();};b.KeyDown+=(s,e)=>{if((e.KeyCode==Keys.Space||e.KeyCode==Keys.Enter)&&!held){held=true;gestures.Acquire(source,kind,flag,flag);b.BackColor=Red;e.Handled=true;}};b.KeyUp+=(s,e)=>release();b.Leave+=(s,e)=>release();b.Dock=DockStyle.Fill;Tip(b,HelpText(text));panel.Controls.Add(b);
 }
 void ToolSolo(Control panel,string text,int audibleMask){
  var b=Btn(text);bool held=false;string source="mouse:"+(++gestureSerial);int prior=0;
  Action release=()=>{if(held){held=false;gestures.Release(source);b.BackColor=PanelColor;}};
  heldToolReleases.Add(release);
  b.MouseDown+=(s,e)=>{if(e.Button==MouseButtons.Left){prior=Engine.pc_tool_state(2);held=true;b.Capture=true;gestures.Acquire(source,2,127,127&~audibleMask);b.BackColor=Red;}};
  b.MouseUp+=(s,e)=>{release();b.Capture=false;};b.MouseCaptureChanged+=(s,e)=>{if(!b.Capture)release();};b.Leave+=(s,e)=>release();b.KeyDown+=(s,e)=>{if((e.KeyCode==Keys.Space||e.KeyCode==Keys.Enter)&&!held){prior=Engine.pc_tool_state(2);held=true;gestures.Acquire(source,2,127,127&~audibleMask);b.BackColor=Red;e.Handled=true;e.SuppressKeyPress=true;}};b.KeyUp+=(s,e)=>release();b.Dock=DockStyle.Fill;Tip(b,HelpText(text));panel.Controls.Add(b);
 }
 TableLayoutPanel ButtonGrid(int columns,int rows){var t=Table(columns);t.Padding=new Padding(0);for(int i=0;i<columns;i++)t.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,100f/columns));PercentRows(t,rows);return t;}
 void BuildPerform(){
  var root=Table(3);root.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,32));root.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,28));root.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,40));performTab.Controls.Add(root);
  var left=Card(1);left.RowCount=5;left.RowStyles.Add(new RowStyle(SizeType.Absolute,32));left.RowStyles.Add(new RowStyle(SizeType.Percent,45));left.RowStyles.Add(new RowStyle(SizeType.Absolute,28));left.RowStyles.Add(new RowStyle(SizeType.Percent,55));left.RowStyles.Add(new RowStyle(SizeType.Absolute,36));root.Controls.Add(left,0,0);
  left.Controls.Add(TextLabel("SHAPE THE MOMENT",16,Bone),0,0);var macros=Sliders();macros.ColumnStyles[0].Width=85;macros.ColumnStyles[2].Width=48;string[] labels={"Filter","Dub","Energy","Space"};for(int i=0;i<4;i++){int id=i;macroRows.Add(AddSlider(macros,i,labels[i],-50,50,0,Bone,v=>Engine.pc_macro_set(id,v),v=>v.ToString("+0;-0;0"),false));Tip(macroRows[i].Bar,HelpText(labels[i]+" macro"));}PercentRows(macros,4);left.Controls.Add(macros,0,1);left.Controls.Add(TextLabel("ACTIONS / click once",9,Ui.Muted),0,2);
  var actions=ButtonGrid(2,3);left.Controls.Add(actions,0,3);string[] names={"Next chord","New patterns","Forget theme","Rewalk chords","Reset scene","Stop call"};string[] full={"Next chord","Grow new patterns","Forget Lead theme","Rewalk chords","Reset scene to factory","Stop creature call"};
  for(int i=0;i<6;i++){int action=i;var b=Btn(names[i]);b.Font=Ui.Font(9);b.Dock=DockStyle.Fill;b.AccessibleName=full[i];Tip(b,HelpText(full[i]));b.Click+=(o,e)=>{if(action==4&&MessageBox.Show(this,"Reset the current scene to its factory settings?","Reset scene",MessageBoxButtons.YesNo)!=DialogResult.Yes)return;if(action==1||action==2||action==4)ResetMidiNotes();Engine.pc_tool_action(action);RefreshAll();if(action!=0&&action!=5)Changed();};actions.Controls.Add(b,i%2,i/2);}
  var reset=Btn("Release all performance");reset.Dock=DockStyle.Fill;Tip(reset,HelpText("Release all performance"));reset.Click+=(o,e)=>{ReleaseMidiGestures();ReleaseHeldTools();for(int k=0;k<6;k++)Engine.pc_tool_set(k,0);for(int k=0;k<4;k++)Engine.pc_macro_set(k,0);RefreshTools();};left.Controls.Add(reset,0,4);
  var middle=Card(1);middle.RowCount=4;middle.RowStyles.Add(new RowStyle(SizeType.Absolute,32));middle.RowStyles.Add(new RowStyle(SizeType.Absolute,98));middle.RowStyles.Add(new RowStyle(SizeType.Absolute,28));middle.RowStyles.Add(new RowStyle(SizeType.Percent,100));root.Controls.Add(middle,1,0);middle.Controls.Add(TextLabel("HOLD THE SCENE",16,Bone),0,0);
  var toggles=ButtonGrid(1,3);foreach(var c in new[]{ToolToggle("Hold / Freeze",0,1),ToolToggle("Lock patterns",1,1),ToolToggle("Automatic calls",6,1)}){c.Dock=DockStyle.Fill;toggles.Controls.Add(c);}middle.Controls.Add(toggles,0,1);middle.Controls.Add(TextLabel("Mute / Solo",9,Ui.Muted),0,2);
  var mix=ButtonGrid(2,6);mix.ColumnStyles[0].Width=76;mix.ColumnStyles[1].Width=24;string[] partNames={"Drone","Sequence","Lead","Sequence 2","Atmosphere","Drums/calls"};int[] masks={1,2,4,24,32,64};for(int i=0;i<6;i++){var c=ToolToggle(partNames[i],2,masks[i]);c.AccessibleName="Mute "+partNames[i];c.Dock=DockStyle.Fill;Tip(c,"Silence "+partNames[i]+" until switched back on.");mix.Controls.Add(c);ToolSolo(mix,"Solo",masks[i]);var solo=mix.Controls[mix.Controls.Count-1];solo.AccessibleName="Solo "+partNames[i];Tip(solo,"Hold to hear only "+partNames[i]+". Let go to bring the rest back.");}middle.Controls.Add(mix,0,3);
  var right=Card(1);right.RowCount=3;right.RowStyles.Add(new RowStyle(SizeType.Absolute,32));right.RowStyles.Add(new RowStyle(SizeType.Percent,100));right.RowStyles.Add(new RowStyle(SizeType.Absolute,26));root.Controls.Add(right,2,0);right.Controls.Add(TextLabel("EFFECTS & MOVES / hold",16,Bone),0,0);
  var banks=new SoftTabs{Dock=DockStyle.Fill,ItemSize=new Size(88,36),AccessibleName="Performance effect banks"};var fx1=new TabPage("FX 1"){BackColor=PanelColor};var fx2=new TabPage("FX 2"){BackColor=PanelColor};var mv=new TabPage("Moves"){BackColor=PanelColor};banks.TabPages.AddRange(new[]{fx1,fx2,mv});right.Controls.Add(banks,0,1);var effects1=ButtonGrid(2,4);var effects2=ButtonGrid(2,4);fx1.Controls.Add(effects1);fx2.Controls.Add(effects2);for(int i=0;i<16;i++)ToolHold(i<8?effects1:effects2,PtrName(Engine.pc_fx_name(i)),3,1<<i);
  var moves=ButtonGrid(2,4);mv.Controls.Add(moves);ToolHold(moves,"Rise",4,1);ToolHold(moves,"Close",4,2);ToolHold(moves,"Transpose",4,4);ToolHold(moves,"Drop sequences",5,8);ToolHold(moves,"Echo move",5,16);ToolHold(moves,"Sweep move",5,1);ToolHold(moves,"Open move",5,2);ToolHold(moves,"Close move",5,4);banks.SelectedIndexChanged+=(o,e)=>ReleaseHeldTools();Tip(banks,"Choose the first or second bank of held effects, or the eight performance moves. Let go to return.");right.Controls.Add(TextLabel("Hold. Let go to return.",12,Ui.Muted),0,2);

 }
 void ReleaseHeldTools(){foreach(var release in heldToolReleases)release();}
 void UpdateToolReadings(){if(tabs.SelectedTab==performTab)for(int i=0;i<macroRows.Count;i++)macroRows[i].Value.Text=Engine.pc_macro_get(i).ToString("+0;-0;0");}
 void RefreshTools(){if(toolTree==null)return;toolsRefreshing=true;bool prior=refreshing;refreshing=true;for(int i=0;i<macroRows.Count;i++)macroRows[i].Set(-50,50,Engine.pc_macro_get(i));foreach(var c in transientChecks){var tag=(int[])c.Tag;c.Checked=(Engine.pc_tool_state(tag[0])&tag[1])!=0;}refreshing=prior;toolsRefreshing=false;if(tabs.SelectedTab==toolsTab)ShowToolNode(toolTree.SelectedNode);}
}


