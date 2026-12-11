// SPDX-License-Identifier: GPL-3.0-only
using System;using System.Drawing;using System.Drawing.Drawing2D;using System.Drawing.Text;using System.IO;using System.Reflection;using System.Runtime.InteropServices;using System.Windows.Forms;

// Presentation only. No engine calls or sound state live in these controls.
static class Ui {
 public static readonly Color Bg=Color.FromArgb(5,5,8),Card=Color.FromArgb(27,18,24),Line=Color.FromArgb(83,69,86),Muted=Color.FromArgb(166,160,166),Ink=Color.FromArgb(230,220,194),Active=Color.FromArgb(255,40,78),ActiveDark=Color.FromArgb(92,8,25),PadFill=Color.FromArgb(43,30,40),PadLip=Color.FromArgb(14,9,13),Well=Color.FromArgb(14,9,13),SulfurDark=Color.FromArgb(72,78,0),Violet=Color.FromArgb(166,58,255),Sulfur=Color.FromArgb(234,255,0);
 static readonly System.Collections.Generic.Dictionary<string,Font> fontCache=new System.Collections.Generic.Dictionary<string,Font>();
 static readonly PrivateFontCollection fonts=new PrivateFontCollection();static FontFamily face;static bool loaded;static IntPtr fontMemory;
 public static Font Font(float size,bool heading=false){size=Math.Max(12f,size);if(!loaded){loaded=true;try{using(var s=Assembly.GetExecutingAssembly().GetManifestResourceStream("NightClaw.Clayborn.ttf")){if(s!=null){byte[] b=new byte[s.Length];s.Read(b,0,b.Length);fontMemory=Marshal.AllocCoTaskMem(b.Length);Marshal.Copy(b,0,fontMemory,b.Length);uint count=0;AddFontMemResourceEx(fontMemory,(uint)b.Length,IntPtr.Zero,ref count);fonts.AddMemoryFont(fontMemory,b.Length);face=fonts.Families[0];}else{string f=Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"Clayborn.ttf");if(File.Exists(f)){fonts.AddFontFile(f);face=fonts.Families[0];}}}}catch{face=null;}}
  string key=size.ToString(System.Globalization.CultureInfo.InvariantCulture)+(heading?"h":"b");Font found;if(fontCache.TryGetValue(key,out found))return found;found=face!=null?new Font(face,size,FontStyle.Regular):new Font("Segoe UI",size,heading?FontStyle.Bold:FontStyle.Regular);fontCache.Add(key,found);return found;}
 public static GraphicsPath Round(RectangleF r,float radius){float d=Math.Min(radius*2,Math.Min(r.Width,r.Height));var p=new GraphicsPath();if(d<=0){p.AddRectangle(r);return p;}p.AddArc(r.X,r.Y,d,d,180,90);p.AddArc(r.Right-d,r.Y,d,d,270,90);p.AddArc(r.Right-d,r.Bottom-d,d,d,0,90);p.AddArc(r.X,r.Bottom-d,d,d,90,90);p.CloseFigure();return p;}
 public static void Fill(Graphics g,RectangleF r,Color c,float radius){using(var p=Round(r,radius))using(var b=new SolidBrush(c))g.FillPath(b,p);}
 public static void Outline(Graphics g,RectangleF r,Color c,float radius){using(var p=Round(r,radius))using(var pen=new Pen(c))g.DrawPath(pen,p);}
 public static void Text(Graphics g,string s,Font f,Color c,Rectangle r,TextFormatFlags flags){TextRenderer.DrawText(g,s,f,r,c,flags|TextFormatFlags.NoPrefix|TextFormatFlags.NoPadding);}
 // Changes to c and everything in it drawn once, when all are made (Dylan, 21 November 2026: the pages and the
 // Instrument row flickered, drawn a piece at a time over what was there): Windows holds its picture meanwhile.
 [DllImport("user32.dll")] static extern IntPtr SendMessage(IntPtr h,int msg,IntPtr w,IntPtr l);
 [DllImport("user32.dll")] static extern bool RedrawWindow(IntPtr h,IntPtr rect,IntPtr rgn,uint flags);
 static readonly System.Collections.Generic.HashSet<Control> held=new System.Collections.Generic.HashSet<Control>();
 // (only a control on screen: Windows' redraw switch, turned back on, would show a hidden one)
 public static bool Freeze(Control c){if(c==null||!c.IsHandleCreated||!c.Visible||held.Contains(c)||Environment.OSVersion.Platform!=PlatformID.Win32NT)return false;held.Add(c);SendMessage(c.Handle,0xB,IntPtr.Zero,IntPtr.Zero);return true;}
 public static void Thaw(Control c){if(c==null||!held.Remove(c)||!c.IsHandleCreated)return;SendMessage(c.Handle,0xB,(IntPtr)1,IntPtr.Zero);RedrawWindow(c.Handle,IntPtr.Zero,IntPtr.Zero,0x0001|0x0004|0x0080|0x0100|0x0400);}   /* (invalidate, erase, its children, now, its frame) */
 public static void Hold(Control c,Action change){bool f=Freeze(c);try{change();}finally{if(f)Thaw(c);}}
 public static void DarkScroll(Control c){if(Environment.OSVersion.Platform!=PlatformID.Win32NT)return;try{SetWindowTheme(c.Handle,"DarkMode_Explorer",null);}catch{}}
 [DllImport("gdi32.dll")]static extern IntPtr AddFontMemResourceEx(IntPtr p,uint size,IntPtr reserved,ref uint count);
 [DllImport("uxtheme.dll",CharSet=CharSet.Unicode)]static extern int SetWindowTheme(IntPtr h,string app,string id);
 [DllImport("dwmapi.dll")]static extern int DwmSetWindowAttribute(IntPtr h,int attribute,ref int value,int size);
 public static void DarkChrome(Form window){try{int dark=1;DwmSetWindowAttribute(window.Handle,20,ref dark,4);}catch{}}
}
partial class NightClaw {
 protected override void OnHandleCreated(EventArgs e){base.OnHandleCreated(e);Ui.DarkChrome(this);}
}
sealed class SoftButton:Button {
 public bool Selected;public Color PartColor=Ui.Ink;bool hover;
 // Pad: a hold pad (Lead pads, solos, held effects and moves): filled, no outline, a soft lower lip, so held controls
 // look unlike the one-click buttons. Edge: the outline at rest (the creature pads' sulfur), else the line colour.
 public bool Pad;public Color Edge=Color.Empty;
 // where the caption is drawn, and how (the layout test measures the caption the same way)
 public Rectangle TextBox{get{int side=Pad?2:Width<145?3:12;return new Rectangle(side,3,Width-2*side,Height-6);}}
 public TextFormatFlags TextFlags{get{return TextFormatFlags.HorizontalCenter|TextFormatFlags.VerticalCenter|TextFormatFlags.EndEllipsis|(Text.IndexOf(' ')>=0&&Width<145?TextFormatFlags.WordBreak:0);}}
 public SoftButton(){SetStyle(ControlStyles.UserPaint|ControlStyles.AllPaintingInWmPaint|ControlStyles.OptimizedDoubleBuffer|ControlStyles.ResizeRedraw,true);FlatStyle=FlatStyle.Flat;FlatAppearance.BorderSize=0;BackColor=Ui.Card;ForeColor=Ui.Ink;Font=Ui.Font(10);AutoSize=false;Cursor=Cursors.Hand;Margin=new Padding(3);MinimumSize=new Size(0,28);Height=36;UseVisualStyleBackColor=false;}
 protected override void OnMouseEnter(EventArgs e){hover=true;Invalidate();base.OnMouseEnter(e);}protected override void OnMouseLeave(EventArgs e){hover=false;Invalidate();base.OnMouseLeave(e);}protected override void OnGotFocus(EventArgs e){Invalidate();base.OnGotFocus(e);}protected override void OnLostFocus(EventArgs e){Invalidate();base.OnLostFocus(e);}
 protected override void OnPaint(PaintEventArgs e){var g=e.Graphics;g.SmoothingMode=SmoothingMode.AntiAlias;g.Clear(Parent==null?Ui.Bg:Parent.BackColor);bool active=Selected||BackColor==Ui.Active;var r=new RectangleF(1,1,Width-3,Height-3);
  if(Pad){Ui.Fill(g,r,!Enabled?Ui.Bg:active?Ui.ActiveDark:hover?Color.FromArgb(56,40,52):Ui.PadFill,10);if(!active&&Enabled)Ui.Fill(g,new RectangleF(r.X+4,r.Bottom-3,r.Width-8,2),Ui.PadLip,1);if(Focused||active)Ui.Outline(g,r,Ui.Active,10);}
  else{Ui.Fill(g,r,!Enabled?Ui.Bg:active?Ui.ActiveDark:hover?Color.FromArgb(47,33,43):Ui.Card,10);Ui.Outline(g,r,Focused||active?Ui.Active:hover?Ui.Muted:Edge.IsEmpty?Ui.Line:Edge,10);}
  Ui.Text(g,Text,Font,!Enabled?Ui.Line:active?Ui.Ink:ForeColor,TextBox,TextFlags);}
}
sealed class StepToggle:CheckBox {
 public StepToggle(){SetStyle(ControlStyles.UserPaint|ControlStyles.AllPaintingInWmPaint|ControlStyles.OptimizedDoubleBuffer|ControlStyles.ResizeRedraw,true);AutoSize=false;Font=Ui.Font(9);Cursor=Cursors.Hand;AccessibleRole=AccessibleRole.CheckButton;}
 protected override void OnPaint(PaintEventArgs e){var g=e.Graphics;g.SmoothingMode=SmoothingMode.AntiAlias;g.Clear(Parent==null?Ui.Card:Parent.BackColor);var r=new RectangleF(1,1,Width-3,Height-3);Ui.Fill(g,r,Checked?Color.FromArgb(92,8,25):Ui.Card,7);Ui.Outline(g,r,Checked||Focused?Ui.Active:Ui.Line,7);Ui.Text(g,Text,Font,Enabled?Ui.Ink:Ui.Line,ClientRectangle,TextFormatFlags.HorizontalCenter|TextFormatFlags.VerticalCenter);}
 protected override void OnCheckedChanged(EventArgs e){Invalidate();base.OnCheckedChanged(e);}
}
sealed class SoftToggle:CheckBox {
 public SoftToggle(){SetStyle(ControlStyles.UserPaint|ControlStyles.AllPaintingInWmPaint|ControlStyles.OptimizedDoubleBuffer|ControlStyles.ResizeRedraw,true);ForeColor=Ui.Ink;Font=Ui.Font(10);AutoSize=false;Height=32;Cursor=Cursors.Hand;Margin=new Padding(3);}
 protected override void OnPaint(PaintEventArgs e){var g=e.Graphics;g.SmoothingMode=SmoothingMode.AntiAlias;g.Clear(Parent==null?Ui.Bg:Parent.BackColor);Ui.Fill(g,new RectangleF(1,Height/2f-9,30,18),Checked?Color.FromArgb(92,8,25):Ui.Card,9);Ui.Outline(g,new RectangleF(1,Height/2f-9,30,18),Checked?Ui.Active:Ui.Line,9);using(var b=new SolidBrush(!Enabled?Ui.Line:Checked?Ui.Active:Ui.Muted))g.FillEllipse(b,Checked?17:5,Height/2f-5,10,10);Ui.Text(g,Text,Font,Enabled?Ui.Ink:Ui.Line,new Rectangle(40,0,Math.Max(0,Width-42),Height),TextFormatFlags.VerticalCenter|TextFormatFlags.EndEllipsis);if(Focused){float w=Math.Min(Width-1,40+TextRenderer.MeasureText(Text,Font,Size.Empty,TextFormatFlags.NoPrefix).Width+12);float h=Height-3;Ui.Outline(g,new RectangleF(0,1,w,h),Ui.Active,h/2);}}   /* the focus ring hugs the switch and its caption */
 protected override void OnCheckedChanged(EventArgs e){Invalidate();base.OnCheckedChanged(e);}
}
sealed class Fader:Control {
 int lo,hi=100,value;bool drag;public event EventHandler ValueChanged;public Color Accent=Ui.Ink;public int SmallChange{get;set;}public int LargeChange{get;set;}
 // Vertical: a mixer fader (low at the bottom); the thumb is a rounded cap. Otherwise the usual horizontal slider.
 public bool Vertical;
 public int Minimum{get{return lo;}set{lo=value;if(hi<lo)hi=lo;Value=Math.Max(lo,this.value);Invalidate();}}
 public int Maximum{get{return hi;}set{hi=value;if(lo>hi)lo=hi;Value=Math.Min(hi,this.value);Invalidate();}}
 public int Value{get{return value;}set{int v=Math.Max(lo,Math.Min(hi,value));if(this.value==v)return;this.value=v;Invalidate();if(ValueChanged!=null)ValueChanged(this,EventArgs.Empty);}}
 public Fader(){SetStyle(ControlStyles.UserPaint|ControlStyles.AllPaintingInWmPaint|ControlStyles.OptimizedDoubleBuffer|ControlStyles.ResizeRedraw|ControlStyles.Selectable,true);TabStop=true;Height=32;SmallChange=LargeChange=1;BackColor=Ui.Bg;Cursor=Cursors.Hand;AccessibleRole=AccessibleRole.Slider;}
 protected override AccessibleObject CreateAccessibilityInstance(){return new FaderAccessible(this);}
 sealed class FaderAccessible:ControlAccessibleObject {readonly Fader f;public FaderAccessible(Fader o):base(o){f=o;}public override string Value{get{return f.Value.ToString();}set{int v;if(int.TryParse(value,out v))f.Value=v;}}}
 float Fraction(int v){return hi==lo?0:(v-lo)/(float)(hi-lo);}
 protected override void OnPaint(PaintEventArgs e){var g=e.Graphics;g.SmoothingMode=SmoothingMode.AntiAlias;g.Clear(Parent==null?Ui.Bg:Parent.BackColor);Color fill=Enabled?Accent:Ui.Line;bool bipolar=lo<0&&hi>0;
  if(Vertical){float cx=Width/2f,top=10,len=Math.Max(1,Height-20),y=top+len*(1-Fraction(value)),mid=top+len*(1-Fraction(0));Ui.Fill(g,new RectangleF(cx-2,top,4,len),Ui.Line,2);
   if(bipolar){Ui.Fill(g,new RectangleF(cx-2,Math.Min(y,mid),4,Math.Max(1,Math.Abs(y-mid))),fill,2);using(var p=new Pen(Ui.Muted))g.DrawLine(p,cx-9,mid,cx+9,mid);}else Ui.Fill(g,new RectangleF(cx-2,y,4,Math.Max(1,top+len-y)),fill,2);
   var cap=new RectangleF(cx-13,y-7,26,14);Ui.Fill(g,cap,Enabled?Ui.Ink:Ui.Line,7);if(Focused)Ui.Outline(g,RectangleF.Inflate(cap,3,3),Ui.Active,9);return;}
  float x=12+(Width-24)*Fraction(value),m=12+(Width-24)*Fraction(0);Ui.Fill(g,new RectangleF(12,Height/2f-3,Math.Max(1,Width-24),6),Ui.Line,3);if(bipolar){Ui.Fill(g,new RectangleF(Math.Min(x,m),Height/2f-3,Math.Max(1,Math.Abs(x-m)),6),fill,3);using(var p=new Pen(Ui.Muted))g.DrawLine(p,m,Height/2f-6,m,Height/2f+6);}else Ui.Fill(g,new RectangleF(12,Height/2f-3,Math.Max(1,x-12),6),fill,3);using(var b=new SolidBrush(Enabled?Ui.Ink:Ui.Line))g.FillEllipse(b,x-7,Height/2f-7,14,14);if(Focused)Ui.Outline(g,new RectangleF(x-10,Height/2f-10,20,20),Ui.Active,10);}
 void MoveTo(Point p){double f=Vertical?1-(p.Y-10)/(double)Math.Max(1,Height-20):(p.X-12)/(double)Math.Max(1,Width-24);Value=lo+(int)Math.Round(Math.Max(0,Math.Min(1,f))*(hi-lo));}
 protected override void OnMouseDown(MouseEventArgs e){base.OnMouseDown(e);if(e.Button==MouseButtons.Left){Focus();drag=true;Capture=true;MoveTo(e.Location);}}
 protected override void OnMouseMove(MouseEventArgs e){base.OnMouseMove(e);if(drag)MoveTo(e.Location);}protected override void OnMouseUp(MouseEventArgs e){base.OnMouseUp(e);drag=false;Capture=false;}protected override void OnMouseCaptureChanged(EventArgs e){if(!Capture)drag=false;base.OnMouseCaptureChanged(e);}
 protected override void OnMouseWheel(MouseEventArgs e){base.OnMouseWheel(e);if(Focused)Value+=Math.Sign(e.Delta)*SmallChange;}
 protected override bool IsInputKey(Keys k){return k==Keys.Left||k==Keys.Right||k==Keys.Up||k==Keys.Down||k==Keys.Home||k==Keys.End||base.IsInputKey(k);}
 protected override void OnKeyDown(KeyEventArgs e){if(e.KeyCode==Keys.Left||e.KeyCode==Keys.Down)Value-=SmallChange;else if(e.KeyCode==Keys.Right||e.KeyCode==Keys.Up)Value+=SmallChange;else if(e.KeyCode==Keys.Home)Value=Minimum;else if(e.KeyCode==Keys.End)Value=Maximum;else{base.OnKeyDown(e);return;}e.Handled=true;}
}
sealed class SoftCombo:ComboBox {
 public string Placeholder="";   // shown, dimmed, while the list is empty
 public SoftCombo(){DropDownStyle=ComboBoxStyle.DropDownList;DrawMode=DrawMode.OwnerDrawFixed;FlatStyle=FlatStyle.Flat;ItemHeight=28;BackColor=Ui.Card;ForeColor=Ui.Ink;Font=Ui.Font(10);Margin=new Padding(3);DropDownHeight=320;}
 protected override void OnDrawItem(DrawItemEventArgs e){if((e.State&DrawItemState.ComboBoxEdit)!=0){PaintNow();return;}if(e.Index<0)return;bool active=(e.State&DrawItemState.Selected)!=0;using(var b=new SolidBrush(active?Color.FromArgb(65,25,40):Ui.Card))e.Graphics.FillRectangle(b,e.Bounds);Ui.Text(e.Graphics,GetItemText(Items[e.Index]),Font,Enabled?Ui.Ink:Ui.Muted,e.Bounds,TextFormatFlags.VerticalCenter|TextFormatFlags.EndEllipsis);}
 protected override void OnHandleCreated(EventArgs e){base.OnHandleCreated(e);Ui.DarkScroll(this);}
 void PaintClosed(Graphics g){g.SmoothingMode=SmoothingMode.AntiAlias;g.SetClip(ClientRectangle);using(var back=new SolidBrush(Parent==null?Ui.Bg:Parent.BackColor))g.FillRectangle(back,ClientRectangle);var r=new RectangleF(1,1,Width-3,Height-3);Ui.Fill(g,r,Ui.Card,9);Ui.Outline(g,r,Focused?Ui.Active:Ui.Line,9);bool empty=SelectedIndex<0&&Items.Count==0&&Placeholder!="";Ui.Text(g,SelectedIndex>=0?GetItemText(SelectedItem):empty?Placeholder:Text,Font,Enabled&&!empty?Ui.Ink:Ui.Muted,new Rectangle(9,1,Math.Max(1,Width-36),Height-2),TextFormatFlags.VerticalCenter|TextFormatFlags.EndEllipsis);using(var p=new Pen(Ui.Muted,1.5f))g.DrawLines(p,new[]{new Point(Width-23,Height/2-2),new Point(Width-18,Height/2+3),new Point(Width-13,Height/2-2)});}
 // Drawn once, NightClaw's way only, through a buffer (Windows' own box, drawn first and then covered, flickered):
 // a paint, a print, and the box's text Windows draws itself when the choice changes.
 [DllImport("user32.dll")] static extern bool ValidateRect(IntPtr h,IntPtr rect);
 void PaintBuffered(Graphics target){if(Width<=0||Height<=0)return;using(var buf=BufferedGraphicsManager.Current.Allocate(target,ClientRectangle)){PaintClosed(buf.Graphics);buf.Render(target);}}
 void PaintNow(){if(!IsHandleCreated)return;using(var g=Graphics.FromHwnd(Handle))PaintBuffered(g);}
 protected override void WndProc(ref Message m){
  if((m.Msg==0x317||m.Msg==0x318)&&IsHandleCreated){using(var g=Graphics.FromHdc(m.WParam))PaintClosed(g);m.Result=IntPtr.Zero;return;}
  if(m.Msg==0x14&&IsHandleCreated){m.Result=(IntPtr)1;return;}   /* (no background of Windows' first) */
  if(m.Msg==0xF&&IsHandleCreated){if(m.WParam!=IntPtr.Zero)using(var g=Graphics.FromHdc(m.WParam))PaintBuffered(g);else{PaintNow();ValidateRect(Handle,IntPtr.Zero);}m.Result=IntPtr.Zero;return;}
  base.WndProc(ref m);}
 protected override void OnGotFocus(EventArgs e){base.OnGotFocus(e);Invalidate();}
 protected override void OnLostFocus(EventArgs e){base.OnLostFocus(e);Invalidate();}
 protected override void OnEnabledChanged(EventArgs e){base.OnEnabledChanged(e);Invalidate();}
 protected override void OnSelectedIndexChanged(EventArgs e){base.OnSelectedIndexChanged(e);Invalidate();}

}
sealed class SoftField:Panel {   // a rounded frame around a text field (the seed)
 public SoftField(){SetStyle(ControlStyles.UserPaint|ControlStyles.AllPaintingInWmPaint|ControlStyles.OptimizedDoubleBuffer|ControlStyles.ResizeRedraw,true);BackColor=Ui.Card;Padding=new Padding(10,6,6,4);}
 protected override void OnPaint(PaintEventArgs e){var g=e.Graphics;g.SmoothingMode=SmoothingMode.AntiAlias;g.Clear(Parent==null?Ui.Bg:Parent.BackColor);var r=new RectangleF(1,1,Width-3,Height-3);bool focus=ContainsFocus;Ui.Fill(g,r,Ui.Card,9);Ui.Outline(g,r,focus?Ui.Active:Ui.Line,9);}
 protected override void OnControlAdded(ControlEventArgs e){base.OnControlAdded(e);e.Control.GotFocus+=(o,a)=>Invalidate();e.Control.LostFocus+=(o,a)=>Invalidate();}
}
sealed class ScrollRail:Control {
 int max=1,value;bool dragging;public event EventHandler ValueChanged;
 public int Maximum{get{return max;}set{max=Math.Max(0,value);Value=this.value;Invalidate();}}
 public int Value{get{return value;}set{int v=Math.Max(0,Math.Min(max,value));if(v==this.value)return;this.value=v;Invalidate();if(ValueChanged!=null)ValueChanged(this,EventArgs.Empty);}}
 public ScrollRail(){SetStyle(ControlStyles.UserPaint|ControlStyles.AllPaintingInWmPaint|ControlStyles.OptimizedDoubleBuffer|ControlStyles.ResizeRedraw|ControlStyles.Selectable,true);Width=14;AccessibleRole=AccessibleRole.ScrollBar;TabStop=false;Cursor=Cursors.Hand;}
 protected override void OnPaint(PaintEventArgs e){e.Graphics.Clear(Parent==null?Ui.Card:Parent.BackColor);e.Graphics.SmoothingMode=SmoothingMode.AntiAlias;Ui.Fill(e.Graphics,new RectangleF(5,6,4,Math.Max(1,Height-12)),Ui.Line,2);float y=6+(Height-44)*(max==0?0:value/(float)max);Ui.Fill(e.Graphics,new RectangleF(3,y,8,32),Ui.Muted,4);}
 void MoveTo(int y){Value=(int)Math.Round(Math.Max(0,Math.Min(1,(y-22)/(double)Math.Max(1,Height-44)))*max);}
 protected override void OnMouseDown(MouseEventArgs e){base.OnMouseDown(e);if(e.Button==MouseButtons.Left){dragging=true;Capture=true;MoveTo(e.Y);}}protected override void OnMouseMove(MouseEventArgs e){base.OnMouseMove(e);if(dragging)MoveTo(e.Y);}protected override void OnMouseUp(MouseEventArgs e){base.OnMouseUp(e);dragging=false;Capture=false;}protected override void OnMouseCaptureChanged(EventArgs e){if(!Capture)dragging=false;base.OnMouseCaptureChanged(e);}
}
// A page's sub-views (MIDI's Assignments and MIDImix, the Creatures page's Designer and Classic, a layer's Source, Level,
// Pitch and Call shape): each choice as wide as its Clayborn caption, drawn as one segmented switch.
sealed class PageStrip:Control {
 readonly TabControl pages;const int Gap=4,MaxSide=18,MinSide=6;
 public PageStrip(TabControl target){pages=target;SetStyle(ControlStyles.UserPaint|ControlStyles.AllPaintingInWmPaint|ControlStyles.OptimizedDoubleBuffer|ControlStyles.ResizeRedraw|ControlStyles.Selectable,true);TabStop=true;Font=Ui.Font(11);BackColor=Ui.Bg;Cursor=Cursors.Hand;AccessibleRole=AccessibleRole.PageTabList;AccessibleName="Pages";pages.SelectedIndexChanged+=(o,e)=>Invalidate();pages.ControlAdded+=(o,e)=>Invalidate();}
 public int TabCount{get{return pages.TabCount;}}
 public string Caption(int i){return pages.TabPages[i].Text;}
 // where tab i is drawn; its caption is centred inside, Side pixels clear of each edge
 int TextW(int k){return TextRenderer.MeasureText(pages.TabPages[k].Text,Font,Size.Empty,TextFormatFlags.NoPrefix|TextFormatFlags.NoPadding).Width;}
 int Side(){int n=pages.TabCount;if(n==0)return MaxSide;int text=0;for(int k=0;k<n;k++)text+=TextW(k);   /* (the padding each side of a caption: narrower when the pages wouldn't fit, as eight do not at the smallest window) */
  return Math.Max(MinSide,Math.Min(MaxSide,(ClientSize.Width-6-text-Gap*(n-1))/(2*n)));}
 public Rectangle TabRect(int i){int x=3,side=Side();for(int k=0;k<pages.TabCount;k++){int w=TextW(k)+2*side;if(k==i)return new Rectangle(x,2,w,Height-4);x+=w+Gap;}return Rectangle.Empty;}
 // (a segmented switch: the choices sit in one dark well; the chosen one is a raised card with a crimson edge)
 protected override void OnPaint(PaintEventArgs e){var g=e.Graphics;g.Clear(Parent==null?Ui.Bg:Parent.BackColor);g.SmoothingMode=SmoothingMode.AntiAlias;int n=pages.TabCount;if(n==0)return;Rectangle last=TabRect(n-1);Ui.Fill(g,new RectangleF(0,1,Math.Min(Width-1,last.Right+3),Height-3),Ui.Well,11);for(int i=0;i<n;i++){Rectangle r=TabRect(i);r.Inflate(0,-2);bool sel=i==pages.SelectedIndex;if(sel){Ui.Fill(g,r,Ui.Card,9);Ui.Outline(g,r,Ui.Active,9);}if(Focused&&sel)Ui.Outline(g,RectangleF.Inflate(r,-2,-2),Ui.Muted,8);Ui.Text(g,Caption(i),Font,sel?Ui.Ink:Ui.Muted,r,TextFormatFlags.HorizontalCenter|TextFormatFlags.VerticalCenter);}}
 protected override void OnMouseDown(MouseEventArgs e){base.OnMouseDown(e);if(e.Button!=MouseButtons.Left)return;for(int i=0;i<pages.TabCount;i++)if(TabRect(i).Contains(e.Location)){pages.SelectedIndex=i;break;}}
 protected override bool IsInputKey(Keys k){return k==Keys.Left||k==Keys.Right||base.IsInputKey(k);}
 protected override void OnKeyDown(KeyEventArgs e){int n=pages.TabCount;if(n>0&&(e.KeyCode==Keys.Left||e.KeyCode==Keys.Right)){pages.SelectedIndex=(pages.SelectedIndex+(e.KeyCode==Keys.Right?1:n-1))%n;e.Handled=true;return;}base.OnKeyDown(e);}
 protected override void OnGotFocus(EventArgs e){Invalidate();base.OnGotFocus(e);}protected override void OnLostFocus(EventArgs e){Invalidate();base.OnLostFocus(e);}
}
sealed class SoftTabs:TabControl {
 public SoftTabs(){SetStyle(ControlStyles.UserPaint|ControlStyles.AllPaintingInWmPaint|ControlStyles.OptimizedDoubleBuffer|ControlStyles.ResizeRedraw,true);SizeMode=TabSizeMode.Fixed;ItemSize=new Size(145,40);Padding=new Point(12,8);Font=Ui.Font(11);}
 // The main pages' headers are drawn by a PageStrip instead (Windows measures tab captions without Clayborn,
 // so its own tabs cannot be sized to them): the control keeps a one-pixel header and only holds the pages.
 public void HideHeaders(){ItemSize=new Size(1,1);headersHidden=true;}
 bool headersHidden;public bool HeadersHidden{get{return headersHidden;}}
 protected override void OnPaint(PaintEventArgs e){e.Graphics.Clear(Ui.Bg);e.Graphics.SmoothingMode=SmoothingMode.AntiAlias;for(int i=0;i<TabCount&&!headersHidden;i++){Rectangle r=GetTabRect(i);r.Inflate(-3,-4);bool sel=i==SelectedIndex;Ui.Fill(e.Graphics,r,sel?Ui.Card:Ui.Bg,12);if(sel)Ui.Outline(e.Graphics,r,Ui.Line,12);Ui.Text(e.Graphics,TabPages[i].Text,Font,sel?Ui.Ink:Ui.Muted,r,TextFormatFlags.HorizontalCenter|TextFormatFlags.VerticalCenter);if(sel)Ui.Fill(e.Graphics,new RectangleF(r.X+r.Width/2-12,r.Bottom-4,24,2),Ui.Active,1);}}
 // A page changed: the old one stays on screen until the new one is laid out and refreshed, then shows whole.
 bool holding;
 protected override void OnSelecting(TabControlCancelEventArgs e){base.OnSelecting(e);if(e.Cancel||holding||!Ui.Freeze(this))return;holding=true;
  BeginInvoke((Action)(()=>{if(holding){holding=false;Ui.Thaw(this);}}));}   /* (never left held, whatever happens after) */
 protected override void OnSelectedIndexChanged(EventArgs e){Invalidate();try{base.OnSelectedIndexChanged(e);}finally{if(holding){holding=false;Ui.Thaw(this);}}}
}
// The page rail (the redesign of 11 December 2026): the pages listed down the left in groups (Sound, Music, Play,
// Setup), in that order whatever their index in the page control (MIDI's page actions and the tests use the index).
sealed class PageRail:Control {
 readonly TabControl pages;readonly string[] groupNames;readonly int[][] groupPages;int hover=-1;
 public const int Top=4;
 // (from the type's height: at a larger display scale the items grow with their captions)
 public int ItemHeight{get{return Math.Max(34,Font.Height+14);}}public int GroupHeight{get{return Math.Max(24,Font.Height+6);}}
 public PageRail(TabControl target,string[] names,int[][] members){pages=target;groupNames=names;groupPages=members;SetStyle(ControlStyles.UserPaint|ControlStyles.AllPaintingInWmPaint|ControlStyles.OptimizedDoubleBuffer|ControlStyles.ResizeRedraw|ControlStyles.Selectable,true);TabStop=true;Font=Ui.Font(12);BackColor=Ui.Bg;Cursor=Cursors.Hand;AccessibleRole=AccessibleRole.PageTabList;AccessibleName="Pages";pages.SelectedIndexChanged+=(o,e)=>Invalidate();Height=Needed;}
 protected override void OnFontChanged(EventArgs e){base.OnFontChanged(e);Height=Math.Max(Height,Needed);Invalidate();}
 public static readonly Color GroupInk=Color.FromArgb(127,116,128);
 // the pages in the rail's order, and where each is drawn
 public int[] Order{get{var o=new System.Collections.Generic.List<int>();foreach(var g in groupPages)o.AddRange(g);return o.ToArray();}}
 public int GroupCount{get{return groupNames.Length;}}
 public string GroupName(int g){return groupNames[g];}
 public Rectangle GroupRect(int g){int y=Top;for(int k=0;k<groupNames.Length;k++){if(k==g)return new Rectangle(10,y,Width-12,GroupHeight);y+=GroupHeight+groupPages[k].Length*(ItemHeight+2);}return Rectangle.Empty;}
 public Rectangle ItemRect(int page){int y=Top;foreach(var g in groupPages){y+=GroupHeight;foreach(int p in g){if(p==page)return new Rectangle(0,y,Width-2,ItemHeight);y+=ItemHeight+2;}}return Rectangle.Empty;}
 public int Needed{get{int h=Top;foreach(var g in groupPages)h+=GroupHeight+g.Length*(ItemHeight+2);return h+4;}}
 public string Caption(int page){return pages.TabPages[page].Text;}
 public const int TextSide=12;
 protected override void OnPaint(PaintEventArgs e){var g=e.Graphics;g.Clear(Ui.Bg);g.SmoothingMode=SmoothingMode.AntiAlias;
  for(int k=0;k<groupNames.Length;k++)Ui.Text(g,groupNames[k],Font,GroupInk,GroupRect(k),TextFormatFlags.Bottom|TextFormatFlags.Left);
  foreach(int p in Order){if(p>=pages.TabCount)continue;Rectangle r=ItemRect(p);bool sel=p==pages.SelectedIndex;var rf=new RectangleF(r.X+1,r.Y+1,r.Width-2,r.Height-2);
   if(sel){Ui.Fill(g,rf,Ui.Card,10);Ui.Outline(g,rf,Ui.Active,10);}else if(p==hover)Ui.Fill(g,rf,Color.FromArgb(24,17,22),10);
   if(sel&&Focused)Ui.Outline(g,RectangleF.Inflate(rf,-3,-3),Ui.Muted,8);
   Ui.Text(g,Caption(p),Font,sel?Ui.Ink:Ui.Muted,new Rectangle(r.X+TextSide,r.Y,r.Width-2*TextSide,r.Height),TextFormatFlags.VerticalCenter|TextFormatFlags.Left);}}
 int At(Point pt){foreach(int p in Order)if(p<pages.TabCount&&ItemRect(p).Contains(pt))return p;return -1;}
 protected override void OnMouseDown(MouseEventArgs e){base.OnMouseDown(e);if(e.Button!=MouseButtons.Left)return;int p=At(e.Location);if(p>=0)pages.SelectedIndex=p;}
 protected override void OnMouseMove(MouseEventArgs e){base.OnMouseMove(e);int p=At(e.Location);if(p!=hover){hover=p;Invalidate();}}
 protected override void OnMouseLeave(EventArgs e){base.OnMouseLeave(e);if(hover>=0){hover=-1;Invalidate();}}
 protected override bool IsInputKey(Keys k){return k==Keys.Up||k==Keys.Down||base.IsInputKey(k);}
 protected override void OnKeyDown(KeyEventArgs e){var o=Order;int n=o.Length,at=Array.IndexOf(o,pages.SelectedIndex);if(n>0&&(e.KeyCode==Keys.Up||e.KeyCode==Keys.Down)){pages.SelectedIndex=o[((at<0?0:at)+(e.KeyCode==Keys.Down?1:n-1))%n];e.Handled=true;return;}base.OnKeyDown(e);}
 protected override void OnGotFocus(EventArgs e){Invalidate();base.OnGotFocus(e);}protected override void OnLostFocus(EventArgs e){Invalidate();base.OnLostFocus(e);}
}
// A part's name with its colour as a dot before it (bone: Drone, Lead, Atmosphere; violet: the Sequences; sulfur: the
// Skin drums and Creature calls). The caption keeps clear of the dot (its Padding), so it is measured as drawn.
sealed class PartLabel:Label {
 public Color Dot=Ui.Ink;
 public PartLabel(){SetStyle(ControlStyles.OptimizedDoubleBuffer|ControlStyles.AllPaintingInWmPaint,true);Padding=new Padding(18,0,0,0);UseMnemonic=false;AutoSize=false;}
 protected override void OnPaint(PaintEventArgs e){base.OnPaint(e);e.Graphics.SmoothingMode=SmoothingMode.AntiAlias;using(var b=new SolidBrush(Enabled?Dot:Ui.Line))e.Graphics.FillEllipse(b,4,Height/2f-4,8,8);}
}
// One line of small text cut with an ellipsis when it doesn't fit (the mixer strips' patch names: the whole name is on
// the part's Patch list below). Not a Label: the layout test's no-ellipsis rule is for captions, which this is not.
sealed class Caption:Control {
 public Caption(){SetStyle(ControlStyles.UserPaint|ControlStyles.AllPaintingInWmPaint|ControlStyles.OptimizedDoubleBuffer|ControlStyles.ResizeRedraw,true);ForeColor=Ui.Muted;Font=Ui.Font(12);TabStop=false;}
 protected override void OnTextChanged(EventArgs e){base.OnTextChanged(e);Invalidate();}
 protected override void OnPaint(PaintEventArgs e){e.Graphics.Clear(Parent==null?Ui.Bg:Parent.BackColor);Ui.Text(e.Graphics,Text,Font,ForeColor,ClientRectangle,TextFormatFlags.HorizontalCenter|TextFormatFlags.VerticalCenter|TextFormatFlags.EndEllipsis|TextFormatFlags.SingleLine);}
}
// A mixer strip's card: a raised card, crimson-edged while its part is the one being edited.
sealed class StripCard:TableLayoutPanel {
 bool selected;public bool Selected{get{return selected;}set{if(selected==value)return;selected=value;Invalidate();}}
 public StripCard(){DoubleBuffered=true;BackColor=Color.FromArgb(20,14,19);}
 protected override void OnPaintBackground(PaintEventArgs e){var g=e.Graphics;g.SmoothingMode=SmoothingMode.AntiAlias;g.Clear(Parent==null?Ui.Bg:Parent.BackColor);var r=new RectangleF(0.5f,0.5f,Width-2,Height-2);Ui.Fill(g,r,BackColor,11);Ui.Outline(g,r,selected?Ui.Active:Color.FromArgb(46,35,48),11);}
}
// The chosen part's envelope drawn as its shape: the rise (Attack), the fall (Decay) to the held level (Sustain), the
// fade (Release). A time set to the instrument's own ("Voice") is drawn at a middle length; a part without one is dim.
sealed class EnvelopeView:Control {
 public Func<int[]> Values;   // Attack, Decay, Sustain, Release: 0-127, or -1 for the instrument's own
 public EnvelopeView(){SetStyle(ControlStyles.UserPaint|ControlStyles.AllPaintingInWmPaint|ControlStyles.OptimizedDoubleBuffer|ControlStyles.ResizeRedraw,true);TabStop=false;}
 protected override void OnPaint(PaintEventArgs e){var g=e.Graphics;g.Clear(Parent==null?Ui.Bg:Parent.BackColor);g.SmoothingMode=SmoothingMode.AntiAlias;if(Values==null||Width<20||Height<10)return;int[] v=Values();
  Func<int,float> t=x=>x<0?0.35f:0.04f+0.96f*x/127f;float w=Width-4,h=Height-4,a=t(v[0]),d=t(v[1]),r=t(v[3]),hold=0.8f,sum=a+d+hold+r,s=v[2]<0?0.75f:v[2]/127f;
  float x0=2,y0=2+h,xa=x0+w*a/sum,xd=xa+w*d/sum,xs=xd+w*hold/sum,xr=x0+w,ys=2+h*(1-s);
  using(var p=new Pen(Ui.Line))g.DrawLine(p,x0,y0,xr,y0);
  using(var p=new Pen(Enabled?Ui.Ink:Ui.Line,1.6f))g.DrawLines(p,new[]{new PointF(x0,y0),new PointF(xa,2),new PointF(xd,ys),new PointF(xs,ys),new PointF(xr,y0)});}
}
