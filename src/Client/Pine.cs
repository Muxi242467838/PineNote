// PineNote桌面版 · zaxen
using System;
using System.IO;
using System.Text;
using System.Text.RegularExpressions;
using System.Drawing;
using System.Windows.Forms;
using System.Runtime.InteropServices;
using System.Collections.Generic;

class EditorSurface : Panel {
    protected override CreateParams CreateParams{
        get{var cp=base.CreateParams;cp.ExStyle|=0x02000000;return cp;}
    }
}
class Paper : RichTextBox {
    // 由 Windows 加载当前方案的共享手形指针，使用系统尺寸。
    [DllImport("user32.dll",EntryPoint="LoadCursorW")]
    static extern IntPtr LoadCursor(IntPtr instance,IntPtr name);
    const int IDC_HAND=32649;
    public static Cursor SystemHand {
        get{
            IntPtr handle=LoadCursor(IntPtr.Zero,(IntPtr)IDC_HAND);
            if(handle==IntPtr.Zero)return Cursors.Default;
            if(hand==null||hand.Handle!=handle)hand=new Cursor(handle);
            return hand;
        }
    }
    static Cursor hand;
    public bool composing;
    bool taskDown;
    public Action<Graphics> overlay;
    public Func<Point,bool> toggle;
    public Func<Point,bool> overTask;
    // 父窗口合成原生文字和图像，绘制完成后再释放设备上下文。
    public Func<bool> hasMedia;

    protected override void WndProc(ref Message m) {
        if(m.Msg==15&&m.WParam==IntPtr.Zero&&hasMedia!=null&&hasMedia()&&IsHandleCreated){
            using(var g=Graphics.FromHwnd(Handle)){
                base.WndProc(ref m);
                overlay(g);

            }
            return;
        }
        if((m.Msg==0x20||m.Msg==0x200)&&overTask!=null&&overTask(PointToClient(Cursor.Position))){
            Cursor.Current=SystemHand;
            if(m.Msg==0x20){m.Result=(IntPtr)1;return;}
        }
        if(m.Msg==0x10D) composing=true;
        if(m.Msg==0x10E) composing=false;
        if(m.Msg==0x201){
            taskDown=toggle!=null && toggle(new Point(m.LParam.ToInt32()));
            if(taskDown)return;
        }
        if(m.Msg==0x202 && taskDown){taskDown=false;return;}
        base.WndProc(ref m);
        if(m.Msg==15 && overlay!=null && IsHandleCreated){
            using(var g=Graphics.FromHwnd(Handle))overlay(g);
        }
    }
}
partial class Pine : Form {
    [DllImport("user32.dll")] static extern IntPtr SendMessage(IntPtr h,int msg,IntPtr w,ref Point p);
    // 使用 RichEdit 的隐藏字符属性，保留 Markdown 原文及全部索引。
    [StructLayout(LayoutKind.Sequential,Size=116)]
    struct CharFormat { public int size,mask,effects; }
    [DllImport("user32.dll",EntryPoint="SendMessageW")]
    static extern IntPtr FormatMessage(IntPtr handle,int msg,IntPtr flags,ref CharFormat format);
    void Hidden(bool value,int flag=1){
        var fmt=new CharFormat{size=116,mask=256,effects=value?256:0};
        FormatMessage(box.Handle,0x444,(IntPtr)flag,ref fmt);
    }
    bool active;
    int caret;
    Timer reveal=new Timer{Interval=45};
    // 只在光标进入或离开标记范围时重绘，普通移动不重复排版。
    List<Point> ranges=new List<Point>();
    int group=-1;
    bool Inside(int start,int end){
        if(opt.literal)return true;
        ranges.Add(new Point(start,end));
        if(!active||caret<start||caret>end)return false;
        group=ranges.Count-1;
        return true;
    }
    int CurrentGroup(){
        if(!active)return -1;
        int pos=box.SelectionStart;
        for(int j=ranges.Count-1;j>=0;j--){
            if(pos>=ranges[j].X&&pos<=ranges[j].Y)return j;
        }
        return -1;
    }
    List<Point> hiddenRuns=new List<Point>();
    void HideRange(int start,int length){
        hiddenRuns.Add(new Point(start,length));
        if(length<=0)return;
        box.Select(start,length);
        Hidden(true);
    }
    Paper box=new Paper();
    ToolStrip bar=new ToolStrip();
    Label status=new Label();
    Timer timer=new Timer{Interval=160};
    ListBox outline=new ListBox();
    List<int> places=new List<int>();
    Font normal=new Font("Microsoft YaHei UI",13.5f), strong=new Font("Microsoft YaHei UI",13.5f,FontStyle.Bold),
        title=new Font("Microsoft YaHei UI",19,FontStyle.Bold), sub=new Font("Microsoft YaHei UI",15,FontStyle.Bold),
        mono=new Font("Consolas",13.5f), italic=new Font("Microsoft YaHei UI",13.5f,FontStyle.Italic);
    string path="",baseline="",disk="",eol="\r\n";
    bool painting,plain,bom;
    // 每组依次定义纸张、侧栏、正文、标记、标题、代码和代码底色。
    string[] names={"青瓷","暖砂","雾蓝","丁香","暮色","纯白","纯黑"};
    string[] palettes={
        "F9FBF9 ECF2EF 414F4B 94A69F 407B69 3D6962 E3EFEB",
        "FCF8F0 F3EBDE 595047 AA9C89 92673F 805C40 F2E7D6",
        "F6F9FC EAF0F6 414F61 97A6B8 496E93 455F82 E3ECF6",
        "FAF8FC F1EDF5 534D60 A69DB4 79628F 705982 EDE6F3",
        "292F39 323A46 D1D7DE 8996A8 A1C7C3 B2D1D9 384451",
        "FFFFFF F4F4F5 303033 919196 414147 48484F EDEDEF",
        "000000 151516 E1E1E3 86868B D0D0D4 CACACF 212123"
    };
    int palette;
    Color shadeColor;
    ToolStripDropDownButton themes=new ToolStripDropDownButton("主题");
    string pref=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"PineNote","theme.txt");
    void InitThemes(){
        try{palette=Array.IndexOf(names,File.ReadAllText(pref));}catch(IOException){}catch(UnauthorizedAccessException){}
        if(palette<0)palette=0;
        for(int i=0;i<names.Length;i++){
            int index=i;
            var item=new ToolStripMenuItem(names[i]);
            string[] colors=palettes[i].Split(' ');
            var swatch=new Bitmap(16,16);
            using(var g=Graphics.FromImage(swatch))g.Clear(ColorTranslator.FromHtml("#"+colors[4]));
            item.Image=swatch;
            item.Click+=delegate{
                palette=index;
                Theme();
                try{Directory.CreateDirectory(Path.GetDirectoryName(pref));File.WriteAllText(pref,names[index]);}
                catch(IOException){status.Text="无法记住主题";}catch(UnauthorizedAccessException){status.Text="无法记住主题";}
                box.Focus();
            };
            themes.DropDownItems.Add(item);
        }

    }
    static readonly Regex taskPattern=new Regex(@"^([ \t]*)([-+*][ \t]+\[([ xX])\])(?=\s|$)");
    List<Point> tasks=new List<Point>();
    Font done=new Font("Microsoft YaHei UI",13.5f,FontStyle.Strikeout);
    Dictionary<int,string> taskLabels=new Dictionary<int,string>();
    Font taskFont=new Font("Consolas",10);
    bool OverTask(Point mouse){
        if(plain||painting||box.composing||tasks.Count==0)return false;
        foreach(var t in tasks){
            var hit=TaskRect(t.X);hit.Inflate(2,2);
            if(hit.Top>mouse.Y)break;
            if(hit.Contains(mouse))return true;
        }
        return false;
    }
    Rectangle TaskRect(int pos){
        Point p=box.GetPositionFromCharIndex(pos);
        return new Rectangle(p.X+1,p.Y+Math.Max(1,(normal.Height-Px(15))/2),Px(15),Px(15));
    }
    // 用三个整数矩形拼出阶梯角，保留主题配色和原有点击区域。
    static void PixelFace(Graphics g,Rectangle r,int step,Color color){
        using(var brush=new SolidBrush(color)){
            g.FillRectangle(brush,r.X+2*step,r.Y,r.Width-4*step,r.Height);
            g.FillRectangle(brush,r.X+step,r.Y+step,r.Width-2*step,r.Height-2*step);
            g.FillRectangle(brush,r.X,r.Y+2*step,r.Width,r.Height-4*step);
        }
    }
    static readonly string[] taskTick={".....#","....#.","#..#..",".##..."};
    // 工具栏和任务勾共用同一套点阵语法，按整数像素居中。
    static void DrawSprite(Graphics g,string[] rows,Rectangle area,int unit,Color inkColor,Color detail){
        int x=area.X+(area.Width-rows[0].Length*unit)/2;
        int y=area.Y+(area.Height-rows.Length*unit)/2;
        using(var dark=new SolidBrush(inkColor))
        using(var light=new SolidBrush(detail)){
            for(int j=0;j<rows.Length;j++)
                for(int i=0;i<rows[j].Length;i++)
                    if(rows[j][i]!='.')g.FillRectangle(rows[j][i]=='#'?dark:light,x+i*unit,y+j*unit,unit,unit);
        }
    }
    void DrawTasks(Graphics g){
        if(plain||painting||tasks.Count==0)return;
        int edge=Px(1);
        int top=box.GetCharIndexFromPosition(Point.Empty);
        foreach(Point t in tasks){if(t.X+32<top)continue;
            var r=TaskRect(t.X);if(r.Top>box.Height)break;
            if(!r.IntersectsWith(box.ClientRectangle))continue;
            string label;
            if(taskLabels.TryGetValue(t.X,out label)){
                Rectangle area=new Rectangle(0,r.Y-Px(3),r.X-Px(4),r.Height+Px(6));
                TextRenderer.DrawText(g,label,taskFont,area,muted,TextFormatFlags.NoPadding|TextFormatFlags.Right|TextFormatFlags.VerticalCenter|TextFormatFlags.SingleLine);
            }
            PixelFace(g,r,edge,accent);
            if(t.Y<0){
                r.Inflate(-edge,-edge);
                PixelFace(g,r,edge,paper);
                continue;
            }
            DrawSprite(g,taskTick,r,Math.Max(1,(r.Width-2*edge)/6),paper,paper);
        }
    }

    bool ToggleTask(Point mouse){
        if(plain||painting||box.composing||timer.Enabled)return false;
        foreach(Point t in tasks){
            var r=TaskRect(t.X);r.Inflate(2,2);
            if(!r.Contains(mouse))continue;
            int index=Math.Abs(t.Y);
            Record();
            box.Focus();
            box.Select(t.X,index+2-t.X);Hidden(false);box.Select(index,1);
            box.SelectedText=t.Y<0?"x":" ";
            box.Select(index+Math.Min(3,box.TextLength-index),0);
            active=true;
            timer.Stop();Record();FormatDoc();
            return true;
        }
        return false;
    }
    Color ink,muted,accent,code,paper,tint;
    const string demo="# PineNote\n\n点击下面的行内代码，试着修改函数名。\n\n调用 `LoadFile()` 读取文件，按 **Ctrl + S** 保存。\n\n## 代码示例\n\n```cpp\nint main() {\n    return 0;\n}\n```\n\n## 写作清单\n\n- [x] 查看代码和格式符的颜色\n- [ ] 新建一篇本地笔记\n\n> Ctrl + O 打开文件，Ctrl + Shift + S 另存为。";
    class Snapshot { public string text; public int pos; }
    List<Snapshot> history=new List<Snapshot>();
    int current=-1;
    void Record(){
        string value=box.Text;if(current>=0 && history[current].text==value)return;
        history.RemoveRange(current+1,history.Count-current-1);
        history.Add(new Snapshot{text=value,pos=box.SelectionStart});
        if(history.Count>Math.Min(100,Math.Max(3,8000000/Math.Max(1,box.TextLength))))history.RemoveAt(0);
        current=history.Count-1;
    }
    void Step(int dir){
        Record();
        int i=current+dir;
        if(i<0||i>=history.Count)return;
        current=i;
        box.Text=history[i].text;
        box.Select(history[i].pos,0);
        box.ScrollToCaret();
        FormatDoc();
    }
    Panel side=new Panel();
    Label caption=new Label();
    int section=-1,hover=-1;
    Font nav=new Font("Microsoft YaHei UI",10),navBold=new Font("Microsoft YaHei UI",10,FontStyle.Bold);
    ToolStripButton toggleSide,source;
    // 工具栏和大纲使用主题派生色，避免系统默认高亮覆盖夜间配色。
    Color Wash(int opacity){
        return Color.FromArgb((accent.R*opacity+tint.R*(100-opacity))/100,(accent.G*opacity+tint.G*(100-opacity))/100,(accent.B*opacity+tint.B*(100-opacity))/100);
    }
    // 整数网格绘制，避免系统字体回退或缩放插值模糊图标。
    static readonly Dictionary<string,string> sprites=new Dictionary<string,string>{
        {"新建",".#######../.#....##./.#....###/.#......#/.#..++..#/.#.++++.#/.#..++..#/.#......#/.########"},
        {"打开",".####....../#++++#...../#++++#####./#........#./#..########/#.#+++++++#/#.#++++++#./##+++++++#./#########.."},
        {"保存","#########./#+#...#.##/#+#...#..#/#+#####++#/#++++++++#/#.######.#/#.#....#.#/#.#.##.#.#/#.#....#.#/##########"},
        {"另存为","#########../#+#..#++#../#+####++#../#+++++++..#/#.#####..+#/#.#.....+#./#.#....+#../#.#...+#.../#####.#..../......####."},
        {"大纲","###########/#++#......#/#++#.####.#/#++#......#/#++#.###..#/#++#......#/#++#.####.#/#++#......#/###########"},
        {"标题","##...##..../##...##..../##...##..../#######..+./##...##.++./##...##..+./##...##..+./##...##..+./........+++"},
        {"加粗","#######../.##...##./.##...##./.##...##./.######../.##...##./.##...##./.##...##./#######.."},
        {"斜体","...######/.....##../....##.../....##.../...##..../...##..../..##...../..##...../######..."},
        {"行内代码","......+..../...#..+#.../..#...+.#../.#...+...#./#....+....#/.#...+...#./..#.+...#../...#+..#.../....+......"},
        {"代码块","###########/#++.......#/###########/#.........#/#..#...#..#/#.#.....#.#/##...+...##/#.#.....#.#/#..#...#..#/###########"},
        {"引用","..##...##./.##...##../##...##.../####.####./####.####./####.####./........../..++++++++"},
        {"源码 / 高亮","###########/#.........#/#.#.......#/#..#......#/#...#.....#/#..#......#/#.#..++++.#/#.........#/###########"}
    };
    static void RoundedPath(System.Drawing.Drawing2D.GraphicsPath path,Rectangle r,int radius){
        int d=Math.Min(radius*2,Math.Min(r.Width,r.Height));
        if(d<1)return;
        path.AddArc(r.Left,r.Top,d,d,180,90);path.AddArc(r.Right-d,r.Top,d,d,270,90);
        path.AddArc(r.Right-d,r.Bottom-d,d,d,0,90);path.AddArc(r.Left,r.Bottom-d,d,d,90,90);
        path.CloseFigure();
    }
    // 保留系统按钮的键盘、焦点及按压行为，只调整外轮廓。
    void SoftCorners(Control control,int radius){
        EventHandler update=delegate{
            if(control.Width<2||control.Height<2)return;
            using(var path=new System.Drawing.Drawing2D.GraphicsPath()){
                RoundedPath(path,new Rectangle(Point.Empty,control.Size),Px(radius));
                control.Region=new Region(path);
            }
        };
        control.SizeChanged+=update;
        update(control,EventArgs.Empty);
    }
    void Round(Graphics g,Rectangle r,int radius,Color color){
        if(r.Width<1||r.Height<1||radius<1)return;
        var state=g.Save();
        using(var path=new System.Drawing.Drawing2D.GraphicsPath())
        using(var fill=new SolidBrush(color)){
            RoundedPath(path,r,radius);
            g.SmoothingMode=System.Drawing.Drawing2D.SmoothingMode.AntiAlias;
            g.FillPath(fill,path);
        }
        g.Restore(state);
    }
    class StripStyle:ToolStripProfessionalRenderer{
        Pine p;
        public StripStyle(Pine owner){p=owner;RoundedEdges=false;}
        protected override void OnRenderToolStripBackground(ToolStripRenderEventArgs e){
            if(e.ToolStrip!=p.bar){base.OnRenderToolStripBackground(e);return;}
            e.Graphics.Clear(p.paper);
            Rectangle group=Rectangle.Empty;
            foreach(ToolStripItem item in p.bar.Items){
                if(item is ToolStripButton && item.Placement==ToolStripItemPlacement.Main){
                    group=group.IsEmpty?item.Bounds:Rectangle.Union(group,item.Bounds);
                }else if(!group.IsEmpty){
                    group.Inflate(p.Px(3),p.Px(3));
                    p.Round(e.Graphics,group,p.Px(11),p.tint);
                    group=Rectangle.Empty;
                }
            }
        }
        protected override void OnRenderToolStripBorder(ToolStripRenderEventArgs e){
            if(e.ToolStrip!=p.bar){base.OnRenderToolStripBorder(e);return;}
            using(var pen=new Pen(p.Wash(10)))e.Graphics.DrawLine(pen,0,p.bar.Height-1,p.bar.Width,p.bar.Height-1);
        }
        protected override void OnRenderSeparator(ToolStripSeparatorRenderEventArgs e){}
        protected override void OnRenderItemText(ToolStripItemTextRenderEventArgs e){
            if(!(e.Item is ToolStripButton)||e.Item.Placement!=ToolStripItemPlacement.Main)base.OnRenderItemText(e);
        }
        protected override void OnRenderButtonBackground(ToolStripItemRenderEventArgs e){
            var b=(ToolStripButton)e.Item;
            if(b.Placement!=ToolStripItemPlacement.Main){base.OnRenderButtonBackground(e);return;}
            var g=e.Graphics;
            int step=p.Px(2);
            var area=new Rectangle(Point.Empty,b.Size);
            if(b.Checked||b.Selected||b.Pressed){
                var face=new Rectangle(step,step,b.Width-2*step,b.Height-3*step);
                // 按下时面板和图标一起下移，静止时仍保留圆角分组。
                if(b.Pressed){
                    area.Offset(0,step);
                    face.Offset(0,step);
                }else{
                    PixelFace(g,new Rectangle(face.X,face.Y+step,face.Width,face.Height),step,p.Wash(b.Checked?48:29));
                }
                PixelFace(g,face,step,p.Wash(b.Pressed?35:b.Checked?24:13));
            }
            int unit=Math.Max(1,(int)Math.Round(1.65*p.scale));
            DrawSprite(g,(string[])b.Tag,area,unit,b.Checked?p.accent:p.ink,p.Wash(68));
        }
        protected override void OnRenderDropDownButtonBackground(ToolStripItemRenderEventArgs e){
            p.Round(e.Graphics,new Rectangle(0,0,e.Item.Width-1,e.Item.Height-1),p.Px(12),e.Item.Selected?p.Wash(15):p.tint);
        }
        protected override void OnRenderArrow(ToolStripArrowRenderEventArgs e){e.ArrowColor=p.accent;base.OnRenderArrow(e);}
    }
    void Button(string name,Action fn){
        var b=new ToolStripButton(name){Tag=sprites[name].Split('/'),AutoSize=false,Size=new Size(Px(34),Px(31)),Margin=new Padding(Px(1),0,Px(1),0),AutoToolTip=false,AccessibleName=name};
        b.ToolTipText=(name=="源码 / 高亮"?"切换源码和高亮":name=="大纲"?"显示或隐藏大纲":name)+(name=="保存"?"  Ctrl+S":name=="打开"?"  Ctrl+O":name=="新建"?"  Ctrl+N":name=="另存为"?"  Ctrl+Shift+S":name=="加粗"?"  Ctrl+B":name=="斜体"?"  Ctrl+I":"");
        if(name=="大纲"){toggleSide=b;b.Checked=true;}
        if(name=="源码 / 高亮")source=b;
        b.Click+=delegate{fn();box.Focus();};
        bar.Items.Add(b);
    }
    void Follow(){
        int index=places.BinarySearch(box.SelectionStart);
        if(index<0)index=~index-1;
        if(index!=section){section=index;outline.Invalidate();}
    }
    void DrawHeading(object sender,DrawItemEventArgs e){
        if(e.Index<0||e.Index>=outline.Items.Count)return;
        var r=e.Bounds;
        string raw=outline.Items[e.Index].ToString(),name=raw.TrimStart();
        int level=(raw.Length-name.Length)/3;
        bool selected=e.Index==section;
        using(var bg=new SolidBrush(tint))e.Graphics.FillRectangle(bg,r);
        r.Inflate(-Px(9),-Px(2));
        if(selected||hover==e.Index){
            Round(e.Graphics,r,Px(9),Wash(selected?14:7));
        }
        if(selected)Round(e.Graphics,new Rectangle(r.Left+Px(5),r.Top+Px(8),Px(3),r.Height-Px(16)),Px(2),accent);
        int inset=Px(12+level*12);
        r.X+=inset;r.Width-=inset+Px(6);
        if(level>0)using(var dot=new SolidBrush(selected?accent:muted))e.Graphics.FillEllipse(dot,r.X-Px(7),r.Top+r.Height/2-Px(2),Px(4),Px(4));
        TextRenderer.DrawText(e.Graphics,name,level==0||selected?navBold:nav,r,selected?accent:ink,TextFormatFlags.SingleLine|TextFormatFlags.VerticalCenter|TextFormatFlags.EndEllipsis|TextFormatFlags.NoPrefix);
    }
    // 使用系统缩放比例计算布局，字体仍按磅值绘制。
    float scale;
    int Px(int value){return (int)Math.Round(value*scale);}
    Pine(){
        AutoScaleMode=AutoScaleMode.None;
        using(var screen=Graphics.FromHwnd(IntPtr.Zero)){scale=screen.DpiX/96f;}
        Font=new Font("Microsoft YaHei UI",10.5f);
        Size=new Size(Math.Min(Px(1080),Screen.PrimaryScreen.WorkingArea.Width),Math.Min(Px(780),Screen.PrimaryScreen.WorkingArea.Height));
        MinimumSize=new Size(Px(600),Px(400));
        StartPosition=FormStartPosition.CenterScreen;
        Icon=Icon.ExtractAssociatedIcon(Application.ExecutablePath);
        bar.Font=nav;
        bar.GripStyle=ToolStripGripStyle.Hidden;
        bar.Renderer=new StripStyle(this);
        bar.ShowItemToolTips=true;bar.Padding=new Padding(Px(15),Px(10),Px(15),Px(10));
        Button("新建",()=>{if(LeaveDoc())SetDoc("","");});
        Button("打开",OpenDoc);
        Button("保存",()=>SaveDoc(false));
        Button("另存为",()=>SaveDoc(true));
        bar.Items.Add(new ToolStripSeparator{AutoSize=false,Width=Px(14)});
        Button("大纲",()=>{Navigate(0);});bar.Items.Add(new ToolStripSeparator{AutoSize=false,Width=Px(14)});
        Button("标题",()=>Wrap("## ",""));
        Button("加粗",()=>Wrap("**","**"));
        Button("斜体",()=>Wrap("*","*"));
        Button("行内代码",()=>Wrap("`","`"));
        Button("代码块",()=>Wrap("\n```\n","\n```\n"));
        Button("引用",()=>Wrap("> ",""));
        bar.Items.Add(new ToolStripSeparator{AutoSize=false,Width=Px(14)});Button("源码 / 高亮",()=>{quick=false;plain=!plain;source.Checked=plain;FormatDoc();});
        InitDock();InitThemes();themes.AutoToolTip=false;themes.ToolTipText="切换主题";themes.Alignment=ToolStripItemAlignment.Right;themes.Padding=new Padding(Px(8),0,Px(8),0);
        ReadOptions();InitAccount();status.Dock=DockStyle.Bottom;
        status.Height=Px(35);
        status.TextAlign=ContentAlignment.MiddleRight;
        status.Padding=new Padding(0,0,24,0);
        side.Dock=DockStyle.Left;side.Width=Px(205);
        caption.Dock=DockStyle.Top;caption.Height=Px(50);caption.Padding=new Padding(Px(21),0,0,0);
        caption.TextAlign=ContentAlignment.MiddleLeft;caption.Font=navBold;
        outline.Dock=DockStyle.Fill;
        outline.BorderStyle=BorderStyle.None;
        outline.IntegralHeight=false;
        outline.ItemHeight=Px(36);
        outline.DrawMode=DrawMode.OwnerDrawFixed;
        outline.DrawItem+=DrawHeading;
        outline.MouseMove+=(s,e)=>{
            int i=outline.IndexFromPoint(e.Location);
            if(i!=hover){hover=i;outline.Cursor=i<0?Cursors.Default:Paper.SystemHand;outline.Invalidate();}
        };
        outline.MouseLeave+=delegate{hover=-1;outline.Invalidate();};
        side.Controls.Add(outline);side.Controls.Add(caption);
        outline.SelectedIndexChanged+=delegate{
            int i=outline.SelectedIndex;
            if(i<0||i>=places.Count)return;
            box.Select(places[i],0);box.Focus();box.ScrollToCaret();
        };
        var page=new EditorSurface{Dock=DockStyle.Fill};
        editorPage=page;page.Resize+=delegate{LayoutEditor();};


        box.Dock=DockStyle.Fill;
        box.Font=normal;
        box.BorderStyle=BorderStyle.None;
        box.DetectUrls=false;
        box.AcceptsTab=true;
        box.HideSelection=false;
        box.MaxLength=int.MaxValue;
        page.Controls.Add(box);SetupMedia(page);
        Controls.Add(page);Controls.Add(side);Controls.Add(dock);Controls.Add(status);Controls.Add(bar);
        box.TextChanged+=delegate{if(!painting){if(!quick)UpdateState();timer.Stop();timer.Start();}};
        timer.Tick+=delegate{if(!box.composing){timer.Stop();Record();FormatDoc();}};
        FormClosing+=(s,e)=>e.Cancel=!LeaveDoc();
        box.SelectionChanged+=delegate{if(!painting){if(box.Focused)active=true;reveal.Start();}};
        box.MouseUp+=delegate{active=true;reveal.Start();};
        box.Leave+=delegate{active=false;reveal.Start();};
        reveal.Tick+=delegate{
            if(box.composing||timer.Enabled||Control.MouseButtons!=MouseButtons.None)return;
            reveal.Stop();
            if(!plain)RevealNearCaret();Follow();
        };
        Shown+=async delegate{box.Focus();
#if !TEST
            await Restore();
#else
            await System.Threading.Tasks.Task.Yield();
#endif
        };
        Theme();
        SetDoc("",demo);
    }
    void Theme(){
        Color[] colors=Array.ConvertAll(palettes[palette].Split(' '),x=>ColorTranslator.FromHtml("#"+x));
        paper=colors[0];tint=colors[1];ink=colors[2];muted=colors[3];
        accent=colors[4];code=colors[5];shadeColor=colors[6];
        themes.Text="主题 · "+names[palette];
        for(int j=0;j<names.Length;j++)((ToolStripMenuItem)themes.DropDownItems[j]).Checked=j==palette;
        box.BackColor=box.Parent.BackColor=scrollMask.BackColor=paper;
        bar.BackColor=paper;caption.ForeColor=accent;side.BackColor=status.BackColor=outline.BackColor=tint;
        account.ForeColor=accent;account.BackColor=tint;account.FlatAppearance.MouseOverBackColor=Wash(16);bar.ForeColor=status.ForeColor=outline.ForeColor=ink;
        foreach(ToolStripItem item in bar.Items)item.ForeColor=ink;themes.ForeColor=toggleSide.ForeColor=accent;DockColors();bar.Invalidate();
        FormatDoc();
    }
    void Style(int start,int length,Color color,Font f, bool shade=false){
        if(length<=0)return;
        box.Select(start,length);
        Hidden(false);box.SelectionFont=f;
        box.SelectionColor=color;
        box.SelectionBackColor=shade?shadeColor:paper;
    }
    static readonly Regex prefix=new Regex(@"^( {0,3})(#{1,6}|>|[-+*]|\d+[.)])(?=\s|$)");
    // 标识符、转义字符、运算符与路径中的符号不按强调标记处理。
    static readonly Regex spans=new Regex(@"(?<!\\)(`+|(?<![\w/\\.])__(?!_)|(?<![\w/\\.])_(?!_)|(?<!\*)\*\*(?!\*)|(?<![\w*])\*(?!\*)|~~)(?!\s)(.+?)(?<![\s\\])\1(?![_*])|(?<![!\\])\[([^\[\]]+)\]\(([^()\r\n]+)\)",RegexOptions.None,TimeSpan.FromMilliseconds(40));
    // 只切换前后两处行内标记，表格、任务等结构变化才重新排版。
    Dictionary<int,Point[]> marks=new Dictionary<int,Point[]>();
    void Track(int first,int last,params Point[] pieces){
        if(opt.literal)return;
        int id=ranges.Count;
        bool visible=Inside(first,last);
        marks[id]=pieces;
        if(!visible)foreach(Point part in pieces)HideRange(part.X,part.Y);
    }
    void RevealNearCaret(){
        int next=CurrentGroup();
        if(next==group)return;
        if((next>=0&&!marks.ContainsKey(next))||(group>=0&&!marks.ContainsKey(group))){FormatDoc();return;}
        int at=box.SelectionStart,len=box.SelectionLength;
        Point pos=new Point();
        painting=true;
        SendMessage(box.Handle,0x4dd,IntPtr.Zero,ref pos);
        SendMessage(box.Handle,11,IntPtr.Zero,ref pos);
        try{
            if(group>=0)foreach(var p in marks[group])HideRange(p.X,p.Y);
            if(next>=0)foreach(var p in marks[next]){
                box.Select(p.X,p.Y);Hidden(false);hiddenRuns.Remove(p);
            }
            group=next;
        }finally{
            box.Select(at,len);
            if(len==0)Hidden(false);
            SendMessage(box.Handle,0x4de,IntPtr.Zero,ref pos);
            SendMessage(box.Handle,11,(IntPtr)1,ref pos);
            painting=false;box.Invalidate();
        }
    }

    void FormatDoc(){
        if(painting)return;
        painting=true;
        int a=box.SelectionStart,n=box.SelectionLength;
        Point scroll=new Point();
        SendMessage(box.Handle,0x4dd,IntPtr.Zero,ref scroll);
        SendMessage(box.Handle,11,IntPtr.Zero,ref scroll);
        outline.BeginUpdate();
        try{
            outline.Items.Clear();places.Clear();tasks.Clear();taskLabels.Clear();
            string text=box.Text;
            foreach(var run in hiddenRuns){
                if(run.X+run.Y>text.Length)continue;
                box.Select(run.X,run.Y);
                Hidden(false);
            }
            hiddenRuns.Clear();
            marks.Clear();ranges.Clear();group=-1;caret=a;Hidden(false,4);
            int fenceStart=0,fenceLength=0;
            Style(0,text.Length,ink,plain?mono:normal);
            rows.Clear();box.SelectAll();box.SelectionIndent=0;Space(0);
            string[] lines=text.Split('\n');
            int indexLine=-1,tableEnd=-1;
            int offset=0;
            string fence=null;
            foreach(string line in lines){indexLine++;
                int i=offset;offset+=line.Length+1;
                string trim=line.TrimStart();
                if(fence!=null){
                    bool end=trim.StartsWith(fence)&&trim.TrimEnd().Trim(fence[0]).Length==0;
                    if(!plain)Style(i,line.Length,end?muted:code,mono,true);
                    if(end){
                        if(!plain&&!Inside(fenceStart,i+line.Length)){
                            HideRange(fenceStart,fenceLength);
                            HideRange(i,line.Length);
                        }
                        fence=null;
                    }
                    continue;
                }
                if(trim.StartsWith("```")||trim.StartsWith("~~~")){
                    fenceStart=i;fenceLength=line.Length;fence=Regex.Match(trim,@"^(`{3,}|~{3,})").Value;
                    if(!plain)Style(i,line.Length,muted,mono,true);
                    continue;
                }
                if(plain&&!trim.StartsWith("#"))continue;
                if(!opt.literal&&!plain && indexLine>tableEnd){
                    string[] align=indexLine+1<lines.Length && line.Contains("|")?Alignment(lines[indexLine+1]):null;
                    if(align!=null && Cells(line).Length==align.Length){
                        tableEnd=indexLine+1;
                        int end=i+line.Length+1+lines[tableEnd].Length;
                        while(tableEnd+1<lines.Length && lines[tableEnd+1].Contains("|") && Cells(lines[tableEnd+1]).Length==align.Length){
                            end+=1+lines[++tableEnd].Length;
                        }
                        if(!Inside(i,end)){
                            for(int j=indexLine;j<=tableEnd;j++){
                                AddRow(i,lines[j],align,j==indexLine,j==indexLine+1);
                                i+=lines[j].Length+1;
                            }
                            indexLine=tableEnd;offset=i;continue;
                        }
                    }else if(pic.IsMatch(trim.TrimEnd())&&!Inside(i,i+line.Length)){
                        AddRow(i,line,null,false,false);continue;
                    }
                }
                Match m=prefix.Match(line);
                string mark=m.Groups[2].Value;
                Font body=normal;
                if(mark.StartsWith("#")){
                    outline.Items.Add(new string(' ',(mark.Length-1)*3)+line.Substring(m.Length).Trim());
                    places.Add(i);
                    body=mark.Length==1?title:sub;
                    if(!plain)Style(i,line.Length,accent,body);
                }
                if(plain)continue;
                Match task=taskPattern.Match(line);
                int scan=m.Length;
                if(task.Success){
                    int start=i+task.Groups[2].Index;
                    int index=i+task.Groups[3].Index;
                    bool complete=task.Groups[3].Value!=" ";
                    scan=task.Length;
                    if(complete)Style(i+scan,line.Length-scan,muted,done);
                    // 复选框始终使用同一个位置，左侧单独绘制当前行的原始标记。
                    box.Select(start,1);box.SelectionIndent=Px(48);
                    if(Inside(start,i+line.Length))taskLabels[start]=task.Groups[2].Value;
                    Style(start,2,paper,mono);
                    HideRange(start+2,task.Groups[2].Length-2);
                    tasks.Add(new Point(start,complete?index:-index));
                }else if(m.Success){
                    Style(i,m.Length,muted,body);
                    if((mark.StartsWith("#")||mark==">") && line.Length>m.Length+1)
                        Track(i,i+line.Length,new Point(i,m.Length+1));
                }
                if(line.Length>4096||line.StartsWith("    ")||line.StartsWith("\t"))continue;
                MatchCollection tokens;
                try{tokens=spans.Matches(line,scan);if(tokens.Count==0)continue;}
                catch(RegexMatchTimeoutException){continue;}
                foreach(Match v in tokens){
                    int endPos=v.Index+v.Length;
                    if((v.Value[0]=='_'||v.Value[0]=='*')&&endPos<line.Length&&
                       (Char.IsLetterOrDigit(line[endPos])||line[endPos]=='_'||line[endPos]=='\\'))continue;
                    int k=i+v.Index,d=v.Groups[1].Length;
                    if(d==0){
                        Style(k,v.Length,muted,body);
                        if(v.Groups[3].Success){
                            Style(k+1,v.Groups[3].Length,accent,body);
                            if(!Inside(k,k+v.Length)){
                                HideRange(k,1);
                                HideRange(k+1+v.Groups[3].Length,v.Length-1-v.Groups[3].Length);
                            }
                        }
                        continue;
                    }
                    bool tick=v.Value[0]=='`';
                    Font f=tick?mono:d==2?strong:italic;
                    Style(k,d,muted,tick?mono:body);
                    Style(k+d,v.Length-2*d,tick?code:ink,f,tick);
                    Style(k+v.Length-d,d,muted,tick?mono:body);
                    Track(k,k+v.Length,new Point(k,d),new Point(k+v.Length-d,d));
                }
            }
        }finally{
            box.Select(a,n);
            if(n==0){Hidden(false);box.SelectionFont=plain?mono:normal;box.SelectionColor=ink;box.SelectionBackColor=paper;}
            box.ClearUndo();
            SendMessage(box.Handle,0x4de,IntPtr.Zero,ref scroll);
            SendMessage(box.Handle,11,(IntPtr)1,ref scroll);
            rail.Invalidate();caption.Text="文档大纲    "+places.Count;Follow();box.Invalidate();outline.EndUpdate();painting=false;
            UpdateState();
        }
    }
    void Wrap(string left,string right){
        Record();
        int a=box.SelectionStart,n=box.SelectionLength;
        box.SelectedText=left+box.SelectedText+right;
        box.Select(a+left.Length,n);
        box.Focus();
    }
    void UpdateState(){
        bool dirty=box.Text!=baseline;
        Text=(dirty?"● ":"")+(path==""?"未命名.md":Path.GetFileName(path))+"  —  PineNote";
        status.Text=(dirty?"未保存":path==""?"本地编辑":"已保存") +"      "+(quick?"轻量源码":plain?"源码":"Markdown")+"      "+box.TextLength+" 字符      UTF-8";
    }
    bool quick;
    void SetDoc(string file,string text){
        if(quick)plain=false;
        quick=opt.fast&&!plain&&(text.Length>60000||text.Split(new[]{'\n'},1202).Length>1200);
        if(quick)plain=true;
        source.Checked=plain;
        disk=text;
        ClearImages();path=file;
        bom=text.StartsWith("\uFEFF",StringComparison.Ordinal);
        eol=text.Contains("\r\n")||file==""?"\r\n":"\n";
        box.Text=(bom?text.Substring(1):text).Replace("\r\n","\n").Replace('\r','\n');
        baseline=box.Text;
        history.Clear();current=-1;
        box.Select(0,0);active=false;Record();timer.Stop();FormatDoc();
    }
    bool LeaveDoc(){
        if(box.Text==baseline)return true;
        var answer=MessageBox.Show(this,"保存当前文档的修改吗？","PineNote",MessageBoxButtons.YesNoCancel);
        return answer==DialogResult.No || (answer==DialogResult.Yes && SaveDoc(false));
    }
    const string filter="Markdown|*.md;*.markdown|文本文件|*.txt|所有文件|*.*";
    static string Read(string file){
        string value=new UTF8Encoding(false,true).GetString(File.ReadAllBytes(file));
        if(value.Contains("\0"))throw new IOException("仅支持 UTF-8 文本文件。");
        return value;
    }
    void LoadDoc(string file){
        try{SetDoc(Path.GetFullPath(file),Read(file));}
        catch(Exception e){MessageBox.Show("无法打开 UTF-8 文档。\n"+e.Message);}
    }
    void OpenDoc(){
        if(!LeaveDoc())return;
        using(var dlg=new OpenFileDialog{Filter=filter}){
            if(dlg.ShowDialog(this)==DialogResult.OK)LoadDoc(dlg.FileName);
        }
    }
    void WriteDoc(string file){
        bool same=String.Equals(file,path,StringComparison.OrdinalIgnoreCase);
        if(same&&(!File.Exists(file)||Read(file)!=disk))throw new IOException("原文件已被外部修改或移动，请另存为其他文件。");
        string data=box.Text==baseline?disk:(bom?"\uFEFF":"")+box.Text.Replace("\n",eol);
        string temp=file+"."+Guid.NewGuid().ToString("N")+".tmp";
        try{
            File.WriteAllText(temp,data,new UTF8Encoding(false,true));
            if(File.Exists(file))File.Replace(temp,file,null);
            else File.Move(temp,file);
        }finally{if(File.Exists(temp))File.Delete(temp);}
        bool moved=path!=file;path=file;baseline=box.Text;disk=data;UpdateState();if(moved){ClearImages();FormatDoc();}
    }
    bool SaveDoc(bool copy){
        string file=path;
        if(copy||file==""){
            using(var dlg=new SaveFileDialog{Filter=filter,DefaultExt="md",FileName=file==""?"未命名.md":Path.GetFileName(file)}){
                if(dlg.ShowDialog(this)!=DialogResult.OK)return false;
                file=dlg.FileName;
            }
        }
        try{WriteDoc(file);return true;}
        catch(Exception e){MessageBox.Show("保存失败。\n"+e.Message);return false;}
    }
    protected override bool ProcessCmdKey(ref Message msg,Keys key){
        const Keys C=Keys.Control;
        if(filterBox.Focused||(!box.Focused && ActiveControl is TextBoxBase))return base.ProcessCmdKey(ref msg,key);
        int chosen=Array.IndexOf(assigned,key);
        if(chosen>=0)key=Keys.Control|defaults[chosen];
        else if(Array.IndexOf(defaults,key&~Keys.Control)>=0&&(key&Keys.Control)!=0)return true;
        switch(key){
            case C|Keys.S:return SaveKey(false);
            case C|Keys.Shift|Keys.S:return SaveKey(true);
            case C|Keys.O:OpenDoc();return true;
            case C|Keys.N:if(LeaveDoc())SetDoc("","");return true;
            case C|Keys.B:Wrap("**","**");return true;
            case C|Keys.I:Wrap("*","*");return true;
            case C|Keys.Z:Step(-1);return true;
            case C|Keys.Y:Step(1);return true;
            case C|Keys.V:if(Clipboard.ContainsText())box.SelectedText=Clipboard.GetText();return true;
            default:return base.ProcessCmdKey(ref msg,key);
        }
    }
    bool SaveKey(bool copy){SaveDoc(copy);return true;}
#if TEST
    void Check(int i,Color expected){
        box.Select(i,1);
        if(box.SelectionColor.ToArgb()!=expected.ToArgb())throw new Exception("color "+i+" "+box.SelectionColor+" vs "+expected);
    }
    void PointerTest(){
        Show();Activate();box.Focus();Application.DoEvents();
        SetDoc("","- [ ] 测试");
        var hit=TaskRect(0).Location;
        if(Paper.SystemHand==Cursors.Default||!OverTask(hit)||!ToggleTask(hit)||!ToggleTask(hit)||box.Text!=baseline)throw new Exception("pointer");
        Console.WriteLine("SYSTEM HAND PASS");
        SetDoc("",demo);
    }
    void Test(){
        Show();Application.DoEvents();Console.WriteLine("DPI "+scale*96+" font "+box.Font.Size+" area "+box.ClientSize);
        using(var bmp=new Bitmap(1350,300)){DrawToBitmap(bmp,new Rectangle(0,0,Width,Height));bmp.Save("work/ui.png",System.Drawing.Imaging.ImageFormat.Png);}
        foreach(ToolStripItem item in bar.Items){
            if(item is ToolStripButton && (item.AutoToolTip||String.IsNullOrEmpty(item.ToolTipText)))throw new Exception("tooltip");
        }
        int oldWidth=Width;Width=MinimumSize.Width;Application.DoEvents();
        Console.WriteLine("tips "+bar.ShowItemToolTips+" overflow "+bar.OverflowButton.Visible);
        Width=oldWidth;Application.DoEvents();
        toggleSide.PerformClick();
        if(side.Visible)throw new Exception("collapse");
        toggleSide.PerformClick();
        outline.SelectedIndex=1;Follow();
        if(!side.Visible||section!=1||themes.DropDownItems.Count!=names.Length)throw new Exception("navigation");
        SetDoc("",demo);
        int k=demo.IndexOf("`");
        Console.WriteLine("text "+(box.Text==demo)+" positions "+box.GetPositionFromCharIndex(k)+" "+box.GetPositionFromCharIndex(k+1));
        if(box.Text!=demo||box.GetPositionFromCharIndex(k)!=box.GetPositionFromCharIndex(k+1))throw new Exception("hide");
        box.Select(k+2,0);active=true;FormatDoc();
        if(box.GetPositionFromCharIndex(k)==box.GetPositionFromCharIndex(k+1))throw new Exception("reveal "+caret+" k "+k+" "+active+" "+box.Rtf.Substring(0,Math.Min(850,box.Rtf.Length)));
        for(int j=0;j<2;j++){
            box.Select(k+2,0);palette=j==1?4:0;Theme();
            Check(k,muted);Check(k+1,code);Check(k+11,muted);
            int bold=demo.IndexOf("**");
            box.Select(bold+3,0);FormatDoc();Check(bold,muted);
            if(box.GetPositionFromCharIndex(k)!=box.GetPositionFromCharIndex(k+1))throw new Exception("leave");
            box.Select(demo.IndexOf("int main"),0);FormatDoc();Check(demo.IndexOf("```"),muted);
            Check(demo.IndexOf("int main"),code);
        }
        box.Select(k+2,0);
        for(int j=0;j<70;j++){Application.DoEvents();System.Threading.Thread.Sleep(10);}
        if(box.GetPositionFromCharIndex(k)==box.GetPositionFromCharIndex(k+1))throw new Exception("selection");
        box.Select(demo.IndexOf("读取"),0);
        for(int j=0;j<70;j++){Application.DoEvents();System.Threading.Thread.Sleep(10);}
        if(box.GetPositionFromCharIndex(k)!=box.GetPositionFromCharIndex(k+1))throw new Exception("leave selection "+box.Focused+" "+active+" "+box.SelectionStart+" "+caret+" "+group+" "+CurrentGroup());
        plain=true;FormatDoc();
        if(box.GetPositionFromCharIndex(k)==box.GetPositionFromCharIndex(k+1)||box.GetPositionFromCharIndex(0)==box.GetPositionFromCharIndex(1))throw new Exception("source hidden");
        plain=false;
        SetDoc("","abc **bold** def");
        box.Select(1,0);box.SelectedText="456";FormatDoc();
        if(box.Text!="a456bc **bold** def")throw new Exception("edit");
        plain=true;FormatDoc();
        for(int i=0;i<box.TextLength-1;i++){
            if(box.GetPositionFromCharIndex(i)==box.GetPositionFromCharIndex(i+1))throw new Exception("shift "+i);
        }
        plain=false;
        string f=Path.GetTempFileName();
        try{
            SetDoc("","\uFEFF# 测试\r\n`a`");
            box.Select(box.TextLength,0);box.SelectedText="中文";
            Record();FormatDoc();Step(-1);Step(1);
            WriteDoc(f);
            if(Read(f)!="\uFEFF# 测试\r\n`a`中文")throw new Exception("roundtrip");
            File.AppendAllText(f,"!");
            try{WriteDoc(f);throw new Exception("conflict");}catch(IOException){}
            string list="- [ ] 任务\n- [x] 完成\n```\n- [ ] 示例\n```";
            SetDoc("",list);timer.Stop();
            if(tasks.Count!=2)throw new Exception("task count");
            active=true;box.Select(7,0);FormatDoc();
            if(tasks.Count!=2||taskLabels[0]!="- [ ]"||TaskRect(0).Left<Px(44))throw new Exception("show syntax");
            box.Select(list.IndexOf("示例"),0);FormatDoc();
            if(tasks.Count!=2||taskLabels.Count!=0)throw new Exception("hide syntax");
            for(int j=0;j<names.Length;j++){
                palette=j;Theme();box.Refresh();if(j>=5)Console.WriteLine(names[j]+" "+box.BackColor+" "+ink);
                Check(list.IndexOf("示例"),code);
                if(box.SelectionBackColor.ToArgb()!=shadeColor.ToArgb())throw new Exception("shade");
            }
            var pos=TaskRect(0).Location;
            if(!ToggleTask(pos)||box.Text!=list.Replace("- [ ] 任务","- [x] 任务"))throw new Exception("toggle "+box.Text+" "+timer.Enabled+" "+TaskRect(0)+" "+pos);
            if(!OverTask(pos)||OverTask(new Point(pos.X+Px(40),pos.Y))||taskLabels[0]!="- [x]"||TaskRect(0).Location!=pos)throw new Exception("task hover");
            if(!ToggleTask(pos)||box.Text!=list)throw new Exception("untoggle");
            plain=true;FormatDoc();
            if(tasks.Count!=0||box.Text!=list)throw new Exception("source");
            plain=false;
            SetDoc("","# Preview\n\n![sample](missing.png)\n");
            if(rows.Count!=1 || rows[0].images[0]!=null)throw new Exception("missing image");
            plain=false;
            SetDoc("","| 名称 | 值 |\n| :--- | ---: |\n| 测试 | 123 |\n| 测试二 | 456 |\n\n结束");
            if(rows.Count!=3||BoundsOf(rows[1],0).Height<30)throw new Exception("text table");
            timer.Stop();OpenCell(BoundsOf(rows[1],0).Location);
            if(rows.Count!=0||box.Text!=baseline)throw new Exception("edit table");
            opt.literal=true;SetDoc("","# test\n**bold** _test_");if(hiddenRuns.Count!=0)throw new Exception("literal option");opt.literal=false;
            SetDoc("","FOO_BAR_BAZ a * b * c C:\\temp\\_notes_one.md");
            if(hiddenRuns.Count!=0)throw new Exception("literal");
            var watch=System.Diagnostics.Stopwatch.StartNew();
            SetDoc("",new string('a',80)+"\n"+String.Concat(System.Linq.Enumerable.Repeat("### 标题\nhello_world_test **text**\n",4000)));
            Console.WriteLine("large "+watch.ElapsedMilliseconds+"ms "+places.Count);
            if(!quick||places.Count!=4000)throw new Exception("large");
            foreach(int m in new[]{0,16,64,500}){
                opt.margin=m;LayoutEditor();
                if(rail.Right!=editorPage.ClientSize.Width||Thumb().Width<Px(11))throw new Exception("rail");
                if(editorPage.Padding.Left!=editorPage.Padding.Right||box.ClientSize.Width<Px(215))throw new Exception("margin");
            }
            Console.WriteLine("PASS");
        }finally{File.Delete(f);}
    }
#endif
    [STAThread] static void Main(string[] args){
        System.Net.ServicePointManager.SecurityProtocol=System.Net.SecurityProtocolType.Tls12;
#if TEST
        if(String.IsNullOrEmpty(Environment.GetEnvironmentVariable("PINE_DATA")))throw new Exception("Use scripts/test.ps1");
#endif
        Application.EnableVisualStyles();
        Application.SetCompatibleTextRenderingDefault(false);
        var app=new Pine();
#if TEST
        try{app.SocialTest();app.PointerTest();app.Test();app.Close();}catch(Exception e){Console.WriteLine(e.Message);Environment.ExitCode=1;}
#else
        if(args.Length>0)app.LoadDoc(args[0]);
        Application.Run(app);
#endif
    }
}
