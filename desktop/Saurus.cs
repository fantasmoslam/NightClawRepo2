// SPDX-License-Identifier: GPL-3.0-only
using System;using System.Drawing;using System.Windows.Forms;
// The SAURUS page (19 November 2026): SAURUS's own controls on a dinosaur voice, the Drone's Sauropod, the Lead's Rex Roar
// and the Creature calls' creatures (each slot of the scene's cast its own: the scene's creature, Creature 2, Creature 3).
// The throat on the left (its call shape, size, swoop, length, growl, breath, mouth, wildness), its motion on the right (an
// LFO to the pitch, the mouth and the level, its rate, wave, tempo sync and fade-in; the envelope to the mouth). Each starts
// at the voice's own; a change reaches the notes as they play (a creature's, its next call) and is kept with the scene.
// The page works by the engine's set: 0 the Drone, 2 the Lead, 4-6 the cast's slots (pc_saurus_*).
partial class NightClaw {
 public static readonly string[] SaurusNames={"Call","Body size","Swoop","Call length","Growl","Breath","Mouth","Wild","LFO rate","LFO wave","LFO sync","LFO fade in","LFO to pitch","LFO to mouth","LFO to level","Env to mouth"};
 public static readonly string[] SaurusSlots={"Scene's creature","Creature 2","Creature 3"};
 static readonly int[] SaurusParts={0,2,4};   // (the Drone, the Lead, the Creature calls: its slots are sets 4-6)
 TabPage saurusTab;readonly SliderRow[] saurusRows=new SliderRow[16];readonly SoftButton[] saurusPartButtons=new SoftButton[3];ComboBox saurusSlot;TableLayoutPanel saurusPick;Label saurusVoice,saurusHint;Button saurusReset;int saurusPart;
 void BuildSaurus(){
  var classicHost=BuildSaurusShell();   // (the tab's Creatures and Classic; this page is Classic, as it was)
  var root=Table(1);root.Padding=new Padding(0);root.RowCount=3;root.RowStyles.Add(new RowStyle(SizeType.Absolute,48));root.RowStyles.Add(new RowStyle(SizeType.Percent,100));root.RowStyles.Add(new RowStyle(SizeType.Absolute,44));classicHost.Controls.Add(root);
  var head=Table(5);head.Padding=new Padding(0);head.ColumnStyles.Add(new ColumnStyle(SizeType.Absolute,130));head.ColumnStyles.Add(new ColumnStyle(SizeType.Absolute,100));head.ColumnStyles.Add(new ColumnStyle(SizeType.Absolute,100));head.ColumnStyles.Add(new ColumnStyle(SizeType.Absolute,150));head.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,100));PercentRows(head,1);
  saurusPick=Table(2);saurusPick.Padding=new Padding(0);saurusPick.ColumnStyles.Add(new ColumnStyle(SizeType.Absolute,0));saurusPick.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,100));PercentRows(saurusPick,1);head.Controls.Add(saurusPick,4,0);   // (the creature list for the calls, else the voice's name)
  head.Controls.Add(TextLabel("SAURUS",18,Bone),0,0);
  for(int i=0;i<3;i++){int track=i==2?6:SaurusParts[i],first=SaurusParts[i];var b=(SoftButton)Btn(tracks[track]);b.Dock=DockStyle.Fill;b.PartColor=PartColor(track);b.AccessibleName="SAURUS: "+tracks[track];b.Click+=(o,e)=>{saurusPart=first==4?4+Math.Max(0,saurusSlot.SelectedIndex):first;RefreshSaurus();};saurusPartButtons[i]=b;head.Controls.Add(b,1+i,0);Tip(b,i==2?"Shape the Creature calls' creatures, each slot of the scene's cast on its own.":"Shape the "+tracks[track]+"'s dinosaur voice ("+(track==0?"Sauropod":"Rex Roar")+").");}
  saurusSlot=Combo();saurusSlot.AccessibleName="SAURUS: creature";for(int s=0;s<3;s++)saurusSlot.Items.Add(SaurusSlots[s]);saurusSlot.SelectedIndex=0;saurusSlot.SelectedIndexChanged+=(o,e)=>{if(!refreshing&&saurusSlot.SelectedIndex>=0){saurusPart=4+saurusSlot.SelectedIndex;RefreshSaurus();}};saurusPick.Controls.Add(saurusSlot,0,0);Tip(saurusSlot,"Which of the scene's creatures to shape: the scene's own, Creature 2 or Creature 3. Each keeps its own settings.");
  saurusVoice=TextLabel("",10,Ui.Muted);saurusPick.Controls.Add(saurusVoice,1,0);root.Controls.Add(head,0,0);
  var cols=Table(2);cols.Padding=new Padding(0);cols.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,50));cols.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,50));PercentRows(cols,1);
  var throat=Sliders();var motion=Sliders();throat.Padding=motion.Padding=new Padding(0);cols.Controls.Add(throat,0,0);cols.Controls.Add(motion,1,0);
  for(int k=0;k<16;k++){int c=k;saurusRows[k]=AddSlider(k<8?throat:motion,k%8,SaurusNames[k],Engine.pc_saurus_min(-1,k),Engine.pc_saurus_max(-1,k),0,Bone,v=>Engine.pc_saurus_set(saurusPart,c,v),v=>Engine.SaurusText(saurusPart,c,v));}
  PercentRows(throat,8);PercentRows(motion,8);root.Controls.Add(cols,0,1);
  var foot=Table(2);foot.Padding=new Padding(0);foot.ColumnStyles.Add(new ColumnStyle(SizeType.Absolute,190));foot.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,100));PercentRows(foot,1);
  saurusReset=Btn("Voice's own");saurusReset.Dock=DockStyle.Fill;saurusReset.Click+=(o,e)=>{Engine.pc_saurus_reset(saurusPart);RefreshSaurus();Changed();};foot.Controls.Add(saurusReset,0,0);Tip(saurusReset,"Bring every SAURUS control on this voice or creature back to its own settings.");
  saurusHint=TextLabel("",9,Ui.Muted);foot.Controls.Add(saurusHint,1,0);root.Controls.Add(foot,0,2);
  saurusPart=0;foreach(int s in new[]{0,2,4})if(Engine.pc_saurus_active(s)!=0){saurusPart=s;break;}
  tabs.SelectedIndexChanged+=(o,e)=>{if(tabs.SelectedTab==saurusTab){if(saurusViews.SelectedTab==classicPage)RefreshSaurus();else{Designs.Scan();RefreshDesignList();RefreshDesigner();}}MicFollowPage();};
 }
 // The chosen voice's or creature's controls as it plays them: its own, or what was set. Off when the track isn't on a
 // dinosaur voice or the slot has no creature. The slot list names each slot's creature.
 void RefreshSaurus(){if(saurusTab==null||saurusSlot==null)return;bool was=refreshing;refreshing=true;bool on=Engine.pc_saurus_active(saurusPart)!=0,calls=saurusPart>=4;
  for(int i=0;i<3;i++){saurusPartButtons[i].Selected=calls?i==2:SaurusParts[i]==saurusPart;saurusPartButtons[i].Invalidate();}
  for(int s=0;s<3;s++){string t=SaurusSlots[s]+": "+SlotCreatureName(s);if((string)saurusSlot.Items[s]!=t)saurusSlot.Items[s]=t;}
  bool designed=calls&&Engine.pc_des_slot_get(saurusPart-4)>=0;if(designed)on=false;   // (a designed creature: its sound is its design, not these controls)
  saurusSlot.Visible=calls;saurusPick.ColumnStyles[0]=new ColumnStyle(SizeType.Absolute,calls?340:0);if(calls)saurusSlot.SelectedIndex=saurusPart-4;
  saurusHint.Text=designed?SaurusSlots[saurusPart-4]+" is a designed creature: change it on the Creatures page.":calls&&!on?"This scene has no "+SaurusSlots[saurusPart-4]+". Choose one on the Creature calls part.":calls?"Changes reach its next call. Kept with the scene.":"Changes reach the notes as they play. Kept with the scene.";
  saurusVoice.Text=calls?"":on?Engine.ValueText(Engine.pc_voice_param(saurusPart),Engine.pc_get(Engine.pc_voice_param(saurusPart))):"Choose "+(saurusPart==0?"Sauropod":"Rex Roar")+" for the "+tracks[saurusPart]+" to shape it here.";
  for(int k=0;k<16;k++){var r=saurusRows[k];r.Set(Engine.pc_saurus_min(saurusPart,k),Engine.pc_saurus_max(saurusPart,k),Engine.pc_saurus_get(saurusPart,k));r.Bar.Enabled=r.Name.Enabled=r.Value.Enabled=on;if(!on)r.Value.Text="—";}
  saurusReset.Enabled=on;refreshing=was;}
}
