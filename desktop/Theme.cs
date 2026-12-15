// SPDX-License-Identifier: GPL-3.0-only
using System;using System.Drawing;using System.Drawing.Drawing2D;using System.Drawing.Text;using System.IO;using System.Reflection;using System.Runtime.InteropServices;using System.Windows.Forms;

// Presentation only. No engine calls or sound state live in these controls.
static class Ui {
 public static readonly Color Bg=Color.FromArgb(5,5,8),Card=Color.FromArgb(27,18,24),Line=Color.FromArgb(83,69,86),Muted=Color.FromArgb(166,160,166),Ink=Color.FromArgb(230,220,194),Active=Color.FromArgb(255,40,78),Violet=Color.FromArgb(166,58,255),Sulfur=Color.FromArgb(234,255,0);
 static readonly System.Collections.Generic.Dictionary<string,Font> fontCache=new System.Collections.Generic.Dictionary<string,Font>();
 static readonly PrivateFontCollection fonts=new PrivateFontCollection();static FontFamily face;static bool loaded;static IntPtr fontMemory;
 // NightClaw's icon (desktop/icon/NightClaw.ico, built in as a resource): every window's title bar and taskbar button.
 // One Icon holding every size, so Windows picks its hand-drawn 16 px for the title bar and 32 px for Alt+Tab. Null if missing.
 static Icon appIcon;static bool appIconLoaded;
 public static Icon AppIcon{get{if(!appIconLoaded){appIconLoaded=true;try{using(var s=Assembly.GetExecutingAssembly().GetManifestResourceStream("NightClaw.NightClaw.ico")){if(s!=null)appIcon=new Icon(s);}}catch{appIcon=null;}}return appIcon;}}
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
 // where the caption is drawn, and how (the layout test measures the caption the same way)
 public Rectangle TextBox{get{return new Rectangle(Width<145?3:12,3,Width-(Width<145?6:24),Height-6);}}
 public TextFormatFlags TextFlags{get{return TextFormatFlags.HorizontalCenter|TextFormatFlags.VerticalCenter|TextFormatFlags.EndEllipsis|(Text.IndexOf(' ')>=0&&Width<145?TextFormatFlags.WordBreak:0);}}
 public SoftButton(){SetStyle(ControlStyles.UserPaint|ControlStyles.AllPaintingInWmPaint|ControlStyles.OptimizedDoubleBuffer|ControlStyles.ResizeRedraw,true);FlatStyle=FlatStyle.Flat;FlatAppearance.BorderSize=0;BackColor=Ui.Card;ForeColor=Ui.Ink;Font=Ui.Font(10);AutoSize=false;Cursor=Cursors.Hand;Margin=new Padding(3);MinimumSize=new Size(0,28);Height=36;UseVisualStyleBackColor=false;}
 protected override void OnMouseEnter(EventArgs e){hover=true;Invalidate();base.OnMouseEnter(e);}protected override void OnMouseLeave(EventArgs e){hover=false;Invalidate();base.OnMouseLeave(e);}protected override void OnGotFocus(EventArgs e){Invalidate();base.OnGotFocus(e);}protected override void OnLostFocus(EventArgs e){Invalidate();base.OnLostFocus(e);}
 protected override void OnPaint(PaintEventArgs e){var g=e.Graphics;g.SmoothingMode=SmoothingMode.AntiAlias;g.Clear(Parent==null?Ui.Bg:Parent.BackColor);bool active=Selected||BackColor==Ui.Active;var r=new RectangleF(1,1,Width-3,Height-3);Ui.Fill(g,r,!Enabled?Ui.Bg:active?Color.FromArgb(92,8,25):hover?Color.FromArgb(47,33,43):Ui.Card,10);Ui.Outline(g,r,Focused||active?Ui.Active:hover?Ui.Muted:Ui.Line,10);if(Selected)Ui.Fill(g,new RectangleF(7,Height/2f-8,3,16),Ui.Active,2);Ui.Text(g,Text,Font,!Enabled?Ui.Line:active?Ui.Ink:ForeColor,TextBox,TextFlags);}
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
 public int Minimum{get{return lo;}set{lo=value;if(hi<lo)hi=lo;Value=Math.Max(lo,this.value);Invalidate();}}
 public int Maximum{get{return hi;}set{hi=value;if(lo>hi)lo=hi;Value=Math.Min(hi,this.value);Invalidate();}}
 public int Value{get{return value;}set{int v=Math.Max(lo,Math.Min(hi,value));if(this.value==v)return;this.value=v;Invalidate();if(ValueChanged!=null)ValueChanged(this,EventArgs.Empty);}}
 public Fader(){SetStyle(ControlStyles.UserPaint|ControlStyles.AllPaintingInWmPaint|ControlStyles.OptimizedDoubleBuffer|ControlStyles.ResizeRedraw|ControlStyles.Selectable,true);TabStop=true;Height=32;SmallChange=LargeChange=1;BackColor=Ui.Bg;Cursor=Cursors.Hand;AccessibleRole=AccessibleRole.Slider;}
 protected override AccessibleObject CreateAccessibilityInstance(){return new FaderAccessible(this);}
 sealed class FaderAccessible:ControlAccessibleObject {readonly Fader f;public FaderAccessible(Fader o):base(o){f=o;}public override string Value{get{return f.Value.ToString();}set{int v;if(int.TryParse(value,out v))f.Value=v;}}}
 protected override void OnPaint(PaintEventArgs e){var g=e.Graphics;g.SmoothingMode=SmoothingMode.AntiAlias;g.Clear(Parent==null?Ui.Bg:Parent.BackColor);float x=12+(Width-24)*(hi==lo?0:(value-lo)/(float)(hi-lo)),mid=12+(Width-24)*(hi==lo?0:(0-lo)/(float)(hi-lo));Ui.Fill(g,new RectangleF(12,Height/2f-3,Math.Max(1,Width-24),6),Ui.Line,3);if(lo<0&&hi>0){Ui.Fill(g,new RectangleF(Math.Min(x,mid),Height/2f-3,Math.Max(1,Math.Abs(x-mid)),6),Enabled?Accent:Ui.Line,3);using(var p=new Pen(Ui.Muted))g.DrawLine(p,mid,Height/2f-6,mid,Height/2f+6);}else Ui.Fill(g,new RectangleF(12,Height/2f-3,Math.Max(1,x-12),6),Enabled?Accent:Ui.Line,3);using(var b=new SolidBrush(Enabled?Ui.Ink:Ui.Line))g.FillEllipse(b,x-7,Height/2f-7,14,14);if(Focused)Ui.Outline(g,new RectangleF(x-10,Height/2f-10,20,20),Ui.Active,10);}
 void MoveTo(int x){Value=lo+(int)Math.Round(Math.Max(0,Math.Min(1,(x-12)/(double)Math.Max(1,Width-24)))*(hi-lo));}
 protected override void OnMouseDown(MouseEventArgs e){base.OnMouseDown(e);if(e.Button==MouseButtons.Left){Focus();drag=true;Capture=true;MoveTo(e.X);}}
 protected override void OnMouseMove(MouseEventArgs e){base.OnMouseMove(e);if(drag)MoveTo(e.X);}protected override void OnMouseUp(MouseEventArgs e){base.OnMouseUp(e);drag=false;Capture=false;}protected override void OnMouseCaptureChanged(EventArgs e){if(!Capture)drag=false;base.OnMouseCaptureChanged(e);}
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
// The main page tabs: each as wide as its Clayborn caption, drawn like the performance banks' tabs.
sealed class PageStrip:Control {
 readonly TabControl pages;const int Gap=4,MaxSide=18,MinSide=6;
 public PageStrip(TabControl target){pages=target;SetStyle(ControlStyles.UserPaint|ControlStyles.AllPaintingInWmPaint|ControlStyles.OptimizedDoubleBuffer|ControlStyles.ResizeRedraw|ControlStyles.Selectable,true);TabStop=true;Font=Ui.Font(11);BackColor=Ui.Bg;Cursor=Cursors.Hand;AccessibleRole=AccessibleRole.PageTabList;AccessibleName="Pages";pages.SelectedIndexChanged+=(o,e)=>Invalidate();pages.ControlAdded+=(o,e)=>Invalidate();}
 public int TabCount{get{return pages.TabCount;}}
 public string Caption(int i){return pages.TabPages[i].Text;}
 // where tab i is drawn; its caption is centred inside, Side pixels clear of each edge
 int TextW(int k){return TextRenderer.MeasureText(pages.TabPages[k].Text,Font,Size.Empty,TextFormatFlags.NoPrefix|TextFormatFlags.NoPadding).Width;}
 int Side(){int n=pages.TabCount;if(n==0)return MaxSide;int text=0;for(int k=0;k<n;k++)text+=TextW(k);   /* (the padding each side of a caption: narrower when the pages wouldn't fit, as eight do not at the smallest window) */
  return Math.Max(MinSide,Math.Min(MaxSide,(ClientSize.Width-text-Gap*(n-1))/(2*n)));}
 public Rectangle TabRect(int i){int x=0,side=Side();for(int k=0;k<pages.TabCount;k++){int w=TextW(k)+2*side;if(k==i)return new Rectangle(x,2,w,Height-4);x+=w+Gap;}return Rectangle.Empty;}
 protected override void OnPaint(PaintEventArgs e){var g=e.Graphics;g.Clear(Ui.Bg);g.SmoothingMode=SmoothingMode.AntiAlias;for(int i=0;i<pages.TabCount;i++){Rectangle r=TabRect(i);bool sel=i==pages.SelectedIndex;Ui.Fill(g,r,sel?Ui.Card:Ui.Bg,12);if(sel)Ui.Outline(g,r,Focused?Ui.Active:Ui.Line,12);Ui.Text(g,Caption(i),Font,sel?Ui.Ink:Ui.Muted,r,TextFormatFlags.HorizontalCenter|TextFormatFlags.VerticalCenter);if(sel)Ui.Fill(g,new RectangleF(r.X+r.Width/2-12,r.Bottom-6,24,2),Ui.Active,1);}}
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
sealed class DesertMark:Control {
 public DesertMark(){DoubleBuffered=true;BackColor=Ui.Bg;}
 protected override void OnPaint(PaintEventArgs e){var g=e.Graphics;g.SmoothingMode=SmoothingMode.AntiAlias;g.Clear(Ui.Bg);using(var b=new SolidBrush(Color.FromArgb(75,61,67)))g.FillEllipse(b,Width-45,5,24,24);PointF[] p={new PointF(0,Height),new PointF(Width*.2f,Height*.65f),new PointF(Width*.32f,Height*.72f),new PointF(Width*.49f,Height*.32f),new PointF(Width*.64f,Height*.55f),new PointF(Width*.79f,Height*.45f),new PointF(Width,Height*.8f),new PointF(Width,Height)};using(var b=new SolidBrush(Ui.Card))g.FillPolygon(b,p);using(var pen=new Pen(Ui.Line,1))g.DrawLines(pen,new[]{new PointF(Width*.26f,Height*.94f),new PointF(Width*.45f,Height*.7f),new PointF(Width*.67f,Height*.83f),new PointF(Width*.89f,Height*.6f)});}
}
