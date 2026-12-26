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
    public Action<int> typed;
    bool readingInput;
    public bool ProcessingInput{get{return composing||readingInput;}}
    [DllImport("imm32.dll")] static extern IntPtr ImmGetContext(IntPtr window);
    [DllImport("imm32.dll")] static extern bool ImmReleaseContext(IntPtr window,IntPtr context);
    [DllImport("imm32.dll")] static extern int ImmGetCompositionStringW(IntPtr context,int kind,byte[] data,int length);
    // 只读取输入法最终提交串，候选拼音不计入经验。
#if TEST
    public bool HasInputContext(){
        var context=ImmGetContext(Handle);
        if(context==IntPtr.Zero)return false;
        ImmReleaseContext(Handle,context);
        return true;
    }
#endif
    string CommittedText(){
        var context=ImmGetContext(Handle);
        if(context==IntPtr.Zero)return "";
        try{
            int size=ImmGetCompositionStringW(context,0x800,null,0);
            if(size<=0)return "";
            var data=new byte[size];
            int read=ImmGetCompositionStringW(context,0x800,data,size);
            return read>0?Encoding.Unicode.GetString(data,0,read):"";
        }finally{ImmReleaseContext(Handle,context);}
    }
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
        if(m.Msg==0x10E){
            // 先交给原生编辑器结束组字，再允许排版读写选区。
            try{base.WndProc(ref m);}finally{composing=false;}
            return;
        }
        if(m.Msg==0x10F&&(m.LParam.ToInt64()&8)!=0)composing=true;
        if(m.Msg==0x8)composing=false;
        if(m.Msg==0x201){
            taskDown=toggle!=null && toggle(new Point(m.LParam.ToInt32()));
            if(taskDown)return;
        }
        if(m.Msg==0x202 && taskDown){taskDown=false;return;}
        // 只统计直接字符消息及输入法提交，忽略粘贴、撤销和程序更新。
        bool result=m.Msg==0x10F&&(m.LParam.ToInt64()&0x800)!=0;
        if(!readingInput&&typed!=null&&!ReadOnly&&(result||m.Msg==0x286||(m.Msg==0x102&&!composing))){
            string value=result?CommittedText():((char)m.WParam.ToInt32()).ToString();
            int count=0;
            foreach(char ch in value)
                if(!char.IsControl(ch)&&!char.IsWhiteSpace(ch)&&!char.IsHighSurrogate(ch))count++;
            bool ime=result||m.Msg==0x286;
            int before=ime?0:SelectionStart;
            readingInput=true;
            try{base.WndProc(ref m);}finally{readingInput=false;}
            if(count>0&&(ime||SelectionStart>before))typed(count);
            return;
        }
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
        if(batch!=null)return;
        SelectRun(start,length);
        Hidden(true);
    }
    Paper box=new Paper();
    ToolStrip bar=new ToolStrip();
    // 字数仅在右侧标签重绘，左侧账号和经验条与标签互为兄弟控件。
    readonly Panel statusBar=new Panel();
    Label status=new Label();
    bool mediaResizePending;
    Timer timer=new Timer{Interval=160};
    OutlineView outline=new OutlineView();
    List<int> places=new List<int>();
    Font normal=new Font("Microsoft YaHei UI",13.5f), strong=new Font("Microsoft YaHei UI",13.5f,FontStyle.Bold),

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
    // 大量任务项时只检查鼠标所在行附近的方框。
    int FirstTaskAt(int y){
        int lo=0,hi=tasks.Count;
        while(lo<hi){
            int mid=(lo+hi)/2;
            if(TaskRect(tasks[mid].X).Bottom+2<=y)lo=mid+1;else hi=mid;
        }
        return lo;
    }
    bool OverTask(Point mouse){
        if(plain||painting||box.composing||tasks.Count==0)return false;
        for(int i=FirstTaskAt(mouse.Y);i<tasks.Count;i++){
            Point t=tasks[i];
            var hit=TaskRect(t.X);hit.Inflate(2,2);
            if(hit.Top>mouse.Y)break;
            if(hit.Contains(mouse))return true;
        }
        return false;
    }
    Rectangle TaskRect(int pos){
        Point p=PositionOf(pos);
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
    // 只缓存当前视口的绘制坐标。组字时查询 RichEdit 的选区和行号会导致输入法提前提交。
    bool ReuseLayout{get{return box.composing||timer.Enabled;}}
    struct TaskPaint {public Point task;public Rectangle bounds;}
    readonly List<TaskPaint> visibleTasks=new List<TaskPaint>();
    void MeasureTasks(){
        visibleTasks.Clear();
        int top=box.GetCharIndexFromPosition(Point.Empty)-32;
        int lo=0,hi=tasks.Count;
        while(lo<hi){
            int mid=lo+(hi-lo)/2;
            if(tasks[mid].X<top)lo=mid+1;else hi=mid;
        }
        for(int j=lo;j<tasks.Count;j++){
            Point t=tasks[j];
            var r=TaskRect(t.X);if(r.Top>box.Height)break;
            if(!r.IntersectsWith(box.ClientRectangle))continue;
            visibleTasks.Add(new TaskPaint{task=t,bounds=r});
        }
    }
    void DrawTasks(Graphics g){
        if(plain||painting||tasks.Count==0)return;
        if(!ReuseLayout)MeasureTasks();
        int edge=Px(1);
        foreach(var item in visibleTasks){
            Point t=item.task;
            var r=item.bounds;
            string label;
            if(taskLabels.TryGetValue(t.X,out label)){
                Rectangle area=new Rectangle(0,r.Y-Px(3),r.X-Px(4),r.Height+Px(6));
                TextRenderer.DrawText(g,label,taskFont,area,muted,TextFormatFlags.PreserveGraphicsTranslateTransform|TextFormatFlags.NoPadding|TextFormatFlags.Right|TextFormatFlags.VerticalCenter|TextFormatFlags.SingleLine);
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
        for(int i=FirstTaskAt(mouse.Y);i<tasks.Count;i++){
            Point t=tasks[i];
            var r=TaskRect(t.X);r.Inflate(2,2);
            if(r.Top>mouse.Y)break;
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
    Panel side=new EditorSurface();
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
        {"导出 PDF / DOCX",".#######.../.#....###../.#....####./.#....####./.#.......#./.#.#####.#./.#.......#./.#.#####.#./.#.......#./.#########."},
        {"导出长图","###########/#.........#/#..##..+++#/#..##..+++#/#.........#/#....#....#/#...###...#/#..#####..#/#.#######.#/###########"},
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
    // 标题字号使用磅值，由 RichEdit 根据屏幕缩放换算。
    readonly Font[] headingFonts=Array.ConvertAll(new float[]{25,21,18,16,15,14},
        size=>new Font("Microsoft YaHei UI",size,FontStyle.Bold));
    sealed class Heading {
        public int level,index,row,content,height;
        public string name;
        public bool folded,branch;
    }
    readonly List<Heading> headings=new List<Heading>();
    void AddHeading(int level,string name,int content){
        int index=places.Count;
        var h=new Heading{level=level,name=name,index=index,content=content};
        if(index<headings.Count){
            var old=headings[index];
            if(old.level==level&&old.name==name){h.folded=old.folded;h.height=old.height;}
            headings[index]=h;
        }else headings.Add(h);
    }
    // 全文索引始终保留，隐藏的子标题映射到可见的父行。
    void BuildOutline(){
        headings.RemoveRange(places.Count,headings.Count-places.Count);
        outline.ResetList();
        int hiddenBelow=0;
        foreach(var h in headings){
            h.branch=h.level<=4&&h.index+1<headings.Count&&headings[h.index+1].level>h.level;
            if(!h.branch)h.folded=false;
            if(hiddenBelow==0||h.level<=hiddenBelow){
                outline.Items.Add(h);
                hiddenBelow=h.folded?h.level:0;
            }
            h.row=outline.Items.Count-1;
        }
        outline.MeasureRows();
        section=-1;
        Follow();
        outline.ScrollTo(outline.offset);
    }
    readonly StringFormat headingLayout=new StringFormat{LineAlignment=StringAlignment.Center,Trimming=StringTrimming.None};
    int HeadingWidth(Heading h){
        // 始终预留滚动条宽度，避免滚动条出现时重新换行。
        return Math.Max(1,Px(221)-SystemInformation.VerticalScrollBarWidth-ArrowLeft(h)-Px(23)-Px(14));
    }
    int HeadingHeight(Heading h,Graphics g){
        if(h.height==0){
            int height=(int)Math.Ceiling(g.MeasureString(h.name,navBold,HeadingWidth(h),headingLayout).Height);
            h.height=Math.Max(outline.ItemHeight,height+Px(12));
        }
        return h.height;
    }
    int ArrowLeft(Heading h){return Px(18+(h.level-1)*12);}
    bool ToggleHeading(int row,int x){
        if(row<0||row>=outline.Items.Count)return false;
        var h=(Heading)outline.Items[row];
        if(h.level>4||x<ArrowLeft(h)||x>=ArrowLeft(h)+Px(22))return false;
        if(h.branch){
            h.folded=!h.folded;
            BuildOutline();
        }
        return true;
    }
    // 每次只对最后一次点击做排版后的复核。
    int jumpSerial;
    void AlignHeading(int at){
        int y=PositionOf(at).Y;
        int delta=y-Px(12);
        if(Math.Abs(delta)<=1)return;
        Point scroll=ScrollPosition();
        scroll.Y=Math.Max(0,scroll.Y+delta);
        SendMessage(box.Handle,0x4de,IntPtr.Zero,ref scroll);
        rail.Invalidate();
    }
    void JumpHeading(){
        var target=outline.SelectedItem as Heading;
        if(target==null||painting||box.composing)return;
        // 先提交尚未排版的输入，再解析目标位置。
        if(timer.Enabled){
            timer.Stop();
            string text=box.Text;
            Record(text);
            FormatDoc(text);
            if(target.index>=headings.Count||headings[target.index].name!=target.name||
                headings[target.index].level!=target.level){
                target=headings.Find(h=>h.name==target.name&&h.level==target.level);
                if(target==null)return;
            }else target=headings[target.index];
        }
        box.Focus();
        active=true;
        box.Select(target.content,0);
        if(!plain)RevealNearCaret();
        reveal.Stop();
        // 先让原生控件排版目标段落，再按实际坐标对齐。
        int serial=++jumpSerial;
        box.ScrollToCaret();
        AlignHeading(target.content);
        Follow();
        BeginInvoke((Action)delegate{
            if(serial!=jumpSerial||IsDisposed||box.IsDisposed||box.composing||timer.Enabled||
                target.index>=headings.Count||headings[target.index]!=target||
                box.SelectionLength!=0||box.SelectionStart!=target.content)return;
            AlignHeading(target.content);
        });
    }
    void Follow(){
        int index=places.BinarySearch(box.SelectionStart);
        if(index<0)index=~index-1;
        if(index>=0&&index<headings.Count)index=headings[index].row;
        if(index!=section){section=index;outline.Invalidate();}
    }
    void DrawHeading(object sender,DrawItemEventArgs e){
        if(e.Index<0||e.Index>=outline.Items.Count)return;
        var r=e.Bounds;
        var h=(Heading)outline.Items[e.Index];
        int level=h.level-1;
        string name=h.name;
        bool selected=e.Index==section;
        using(var bg=new SolidBrush(tint))e.Graphics.FillRectangle(bg,r);
        r.Inflate(-Px(9),-Px(2));
        if(selected||hover==e.Index){
            Round(e.Graphics,r,Px(9),Wash(selected?14:7));
        }
        if(selected)Round(e.Graphics,new Rectangle(r.Left+Px(5),r.Top+Px(8),Px(3),r.Height-Px(16)),Px(2),accent);
        int left=ArrowLeft(h);
        if(h.level<=4){
            // 四行整像素方块，展开朝下，收起朝右。叶子节点使用淡色。
            int unit=Math.Max(1,Px(2)),x=left+Px(11),y=r.Top+r.Height/2;
            using(var brush=new SolidBrush(!h.branch?Wash(20):selected?accent:muted)){
                for(int j=0;j<4;j++){
                    int span=(7-2*j)*unit;
                    if(h.folded)e.Graphics.FillRectangle(brush,x+(j-2)*unit,y-span/2,unit,span);
                    else e.Graphics.FillRectangle(brush,x-span/2,y+(j-2)*unit,span,unit);
                }
            }
        }
        r=new Rectangle(left+Px(23),r.Top,HeadingWidth(h),r.Height);
        if(r.Width<=0)return;
        using(var brush=new SolidBrush(selected?accent:ink))
            e.Graphics.DrawString(name,level==0||selected?navBold:nav,brush,r,headingLayout);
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
        Button("导出长图",()=>ExportNote(true));
        Button("导出 PDF / DOCX",()=>ExportNote(false));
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
        // 窄窗口只收紧按钮留白，保留图标大小和原有顺序。
        bool compactBar=false;
        bar.Resize+=delegate{
            bool narrow=bar.Width<Px(690);
            if(compactBar==narrow)return;
            compactBar=narrow;
            bar.SuspendLayout();
            try{
                int gap=Px(narrow?8:15);
                bar.Padding=new Padding(gap,Px(10),gap,Px(10));
                foreach(ToolStripItem item in bar.Items){
                    if(item is ToolStripButton)item.Width=Px(narrow?29:34);
                    if(item is ToolStripSeparator)item.Width=Px(narrow?10:14);
                }
            }finally{bar.ResumeLayout();}
        };
        ReadOptions();InitAccount();statusBar.Dock=DockStyle.Bottom;
        statusBar.Controls.Add(status);
        statusBar.Height=Px(35);
        LayoutStatus();
        status.TextAlign=ContentAlignment.MiddleRight;
        status.Padding=new Padding(0,0,24,0);
        side.Dock=DockStyle.Left;side.Width=Px(221); // 四个侧栏共用文档大纲的固定宽度。
        caption.Dock=DockStyle.Top;caption.Height=Px(50);caption.Padding=new Padding(Px(21),0,0,0);
        caption.TextAlign=ContentAlignment.MiddleLeft;caption.Font=navBold;
        outline.Dock=DockStyle.Fill;
        outline.host=this;
        outline.ItemHeight=Px(36);
        outline.MouseMove+=(s,e)=>{
            int i=outline.IndexFromPoint(e.Location);
            if(i!=hover){hover=i;outline.Cursor=i<0?Cursors.Default:Paper.SystemHand;outline.Invalidate();}
        };
        outline.MouseLeave+=delegate{hover=-1;outline.Invalidate();};
        side.Controls.Add(outline);side.Controls.Add(caption);
        outline.SelectedIndexChanged+=delegate{JumpHeading();};
        box.MouseWheel+=delegate{jumpSerial++;};
        box.MouseDown+=delegate{jumpSerial++;};
        box.KeyDown+=delegate{jumpSerial++;};
        FormClosed+=delegate{headingLayout.Dispose();foreach(var font in headingFonts)font.Dispose();};
        var page=new EditorSurface{Dock=DockStyle.Fill};
        editorPage=page;page.Resize+=delegate{LayoutEditor();};


        box.Dock=DockStyle.Fill;
        box.Font=normal;
        box.BorderStyle=BorderStyle.None;
        box.DetectUrls=false;
        // 中文键盘下启用原生半角拼音上下文，之后由用户自行切换中英文。
        if(InputLanguage.CurrentInputLanguage.Culture.TwoLetterISOLanguageName=="zh")
            box.ImeMode=ImeMode.OnHalf;
        box.AcceptsTab=true;
        box.HideSelection=false;
        box.MaxLength=int.MaxValue;
        page.Controls.Add(box);SetupMedia(page);
        SetupLanguageInput();
        Controls.Add(page);Controls.Add(side);Controls.Add(dock);Controls.Add(statusBar);Controls.Add(bar);
        box.TextChanged+=delegate{if(!painting){timer.Stop();timer.Start();}};
        timer.Tick+=delegate{
            if(box.composing)return;
            timer.Stop();
            string value=box.Text;
            Record(value);
            if(value==renderedText&&!mediaResizePending){box.Invalidate(false);return;}
            bool resize=mediaResizePending;mediaResizePending=false;
            if(resize||!TryBodyEdit(value))FormatDoc(value);
        };
        FormClosing+=CloseWithGrowth;
        InitGrowth();
        box.SelectionChanged+=delegate{if(!painting){if(box.Focused)active=true;reveal.Start();}};
        box.MouseUp+=delegate{active=true;reveal.Start();};
        box.Leave+=delegate{active=false;reveal.Start();};
        reveal.Tick+=delegate{
            if(box.composing||timer.Enabled||Control.MouseButtons!=MouseButtons.None)return;
            reveal.Stop();
            if(!plain)RevealNearCaret();Follow();
        };
        Shown+=async delegate{
#if TEST
            if(benchmarking)return;
#endif
            box.Focus();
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
        bar.BackColor=paper;caption.ForeColor=accent;side.BackColor=statusBar.BackColor=status.BackColor=outline.BackColor=tint;
        account.ForeColor=accent;account.BackColor=tint;account.FlatAppearance.MouseOverBackColor=Wash(16);bar.ForeColor=status.ForeColor=outline.ForeColor=ink;
        foreach(ToolStripItem item in bar.Items)item.ForeColor=ink;themes.ForeColor=toggleSide.ForeColor=accent;DockColors();bar.Invalidate();
        FormatDoc();
    }
    // 合并字体、前景色、背景色和隐藏属性，减少大文档的重复布局。
    [StructLayout(LayoutKind.Sequential,CharSet=CharSet.Unicode,Size=116)]
    struct RunFormat {
        public int size;
        public uint mask;
        public int effects,height,offset,color;
        public byte charset,pitch;
        [MarshalAs(UnmanagedType.ByValTStr,SizeConst=32)] public string face;
        public ushort weight;
        public short spacing;
        public int background;
    }
    [DllImport("user32.dll",EntryPoint="SendMessageW")]
    static extern IntPtr FormatMessage(IntPtr handle,int msg,IntPtr flags,ref RunFormat format);
    void SelectRun(int start,int length){
        // EM_EXSETSEL 接收起止位置，避免逐次查询全文长度。
        Point range=new Point(start,start+length);
        SendMessage(box.Handle,0x437,IntPtr.Zero,ref range);
    }
    void Style(int start,int length,Color color,Font f, bool shade=false){
        if(length<=0)return;
        if(batch!=null){batch.Paint(start,length,color,f,shade);return;}
        SelectRun(start,length);
        var fmt=new RunFormat{
            size=116,mask=0xE400010F,face=f.Name,
            effects=(f.Bold?1:0)|(f.Italic?2:0)|(f.Underline?4:0)|(f.Strikeout?8:0),
            height=(int)Math.Round(f.SizeInPoints*20),
            color=ColorTranslator.ToWin32(color),background=ColorTranslator.ToWin32(shade?shadeColor:paper)
        };
        FormatMessage(box.Handle,0x444,(IntPtr)1,ref fmt);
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
    // 代码围栏仍占用原生行高，只切换绘制，避免选区移动和自动滚动。
    struct CodeBlock {
        public int start,close,end,id,headerEnd,labelStart;
        public string label;
    }
    readonly List<CodeBlock> blocks=new List<CodeBlock>();
    string renderedText="";
    void RegisterBlock(int start,int close,int end){
        if(batch!=null)batch.Indent(start,end,15,15);
        else if(end>start){
            SelectRun(start,end-start);
            box.SelectionIndent=Px(15);
            box.SelectionRightIndent=Px(15);
        }
        int id=opt.literal?-1:ranges.Count;
        if(id>=0){
            Inside(start,end);
            marks[id]=new Point[0];
        }
        // 缓存围栏首行的语言名，保留原有大小写，忽略后续参数。
        int headerEnd=renderedText.IndexOf('\n',start);
        if(headerEnd<0)headerEnd=renderedText.Length;
        string header=renderedText.Substring(start,headerEnd-start).TrimStart();
        string label=header.TrimStart(header[0]).TrimStart();
        int labelStart=headerEnd-label.Length;
        int split=label.IndexOfAny(new[]{' ','\t'});
        if(split>=0)label=label.Substring(0,split);
        blocks.Add(new CodeBlock{start=start,close=close,end=end,id=id,headerEnd=headerEnd,labelStart=labelStart,label=label});
    }
    // RichEdit 直接返回客户区像素坐标，避免逐行读取全文长度。
    Point PositionOf(int index){
        Point point=new Point();
        SendMessage(box.Handle,0x426,ref point,(IntPtr)index);
        return point;
    }
    [DllImport("user32.dll",EntryPoint="SendMessageW")]
    static extern IntPtr SendMessage(IntPtr handle,int msg,ref Point point,IntPtr index);
    // 在当前主题的正文色与强调色之间取色，保留纯黑、纯白主题的明暗关系。
    Color Tone(Color a,Color b,int weight){
        int left=100-weight;
        return Color.FromArgb((a.R*left+b.R*weight)/100,(a.G*left+b.G*weight)/100,(a.B*left+b.B*weight)/100);
    }
    static readonly Regex codeTokens=new Regex(
        @"(?<comment>//[^\n]*|/\*[\s\S]*?(?:\*/|\z))|(?<hash>#[^\n]*)|(?<str>""(?:\\.|[^""\\\n])*""|'(?:\\.|[^'\\\n])*')|(?<num>\b(?:0x[\da-fA-F]+|\d+(?:\.\d+)?)\b)|(?<id>\b[a-zA-Z_$][\w$]*)",
        RegexOptions.None,TimeSpan.FromMilliseconds(50));
    static readonly HashSet<string> reserved=new HashSet<string>(("if else for foreach while switch case default break return continue throw try catch finally class enum struct namespace using import from export public private protected static void bool int char float double long string const let var auto new this null true false def self in is not and or as async await function fun fn yield pass None True False").Split(' '));
    static readonly HashSet<string> typeNames=new HashSet<string>(
        "void bool byte int char float double long short signed unsigned string decimal object uint ulong size_t str list dict tuple set String Boolean Integer".Split(' '));
    // 以代码区底色决定明暗，保留少量主题色，让不同语法在灰阶主题下也能辨认。
    Color SyntaxColor(int light,int dark){
        int rgb=shadeColor.GetBrightness()<0.5f?dark:light;
        return Tone(Color.FromArgb(255,(rgb>>16)&255,(rgb>>8)&255,rgb&255),accent,10);
    }
    void ShadeSyntax(string source,int begin,int end,string tag){
        if(end<=begin||end-begin>48000||tag=="text"||tag=="plain"||tag=="txt")return;
        string body=source.Substring(begin,end-begin);
        if(tag==""&&!Regex.IsMatch(body,@"[A-Za-z_]\w*[ \t]*\(|[;{}=]|\b(def|import|class|return|const|var|let)\s"))return;
        bool hash=tag=="py"||tag=="python"||tag=="sh"||tag=="bash"||tag=="powershell"||tag=="ps1";
        Color function=SyntaxColor(0x1957A5,0x8FC6FF);
        Color keyword=SyntaxColor(0x82419D,0xE4ABFF);
        Color type=SyntaxColor(0x006866,0x6DE1D3);
        Color number=SyntaxColor(0xA0490B,0xFFBE80);
        Color literal=SyntaxColor(0x267037,0xA9DE8D);
        Color directive=SyntaxColor(0xAB365C,0xFFA0B7);
        Color comment=Tone(muted,ink,53);
        try{
            foreach(Match m in codeTokens.Matches(body)){
                Color c;
                if(m.Groups["comment"].Success||hash&&m.Groups["hash"].Success)c=comment;
                else if(m.Groups["str"].Success)c=literal;
                else if(m.Groups["num"].Success)c=number;
                else if(m.Groups["hash"].Success)c=directive;
                else if(typeNames.Contains(m.Value))c=type;
                else if(reserved.Contains(m.Value))c=keyword;
                else{
                    int j=m.Index+m.Length;
                    while(j<body.Length&&(body[j]==' '||body[j]=='\t'))j++;
                    c=j<body.Length&&body[j]=='('?function:ink;
                }
                if(c!=code)Style(begin+m.Index,m.Length,c,mono,true);
            }
        }catch(RegexMatchTimeoutException){return;}
    }
    // 只重绘四角的小方块，避免遮盖可编辑的文字。
    void BlockCorners(Graphics g,int y,int width,int height,bool top){
        int r=Math.Min(Px(9),height/2);
        if(r<1)return;
        int edge=top?y:y+height-r;
        var state=g.Save();
        using(var clip=new Region(new Rectangle(0,edge,r,r)))
        using(var bg=new SolidBrush(paper)){
            clip.Union(new Rectangle(width-r,edge,r,r));
            g.Clip=clip;
            g.FillRectangle(bg,0,edge,width,r);
            Round(g,new Rectangle(0,y,width,height),r,shadeColor);
        }
        g.Restore(state);
    }
    // 利用围栏本身的行高，把标签跨在背景上沿，不移动正文或原生光标。
    void DrawLanguageTab(Graphics g,string label,int y,int width,int height){
        int rise=height/2;
        using(var bg=new SolidBrush(paper))g.FillRectangle(bg,0,y,width,rise);
        BlockCorners(g,y+rise,width,height,true);
        var tab=TabBounds(label,y,width,height);
        if(tab.IsEmpty)return;
        var flags=TextFormatFlags.NoPadding|TextFormatFlags.NoPrefix|TextFormatFlags.SingleLine|
            TextFormatFlags.VerticalCenter|TextFormatFlags.EndEllipsis;
        Round(g,tab,Px(6),Tone(paper,accent,65));
        tab.Inflate(-1,-1);
        Color tabColor=Tone(paper,accent,5);
        Round(g,tab,Px(5),tabColor);
        tab.Inflate(-Px(4),0);
        TextRenderer.DrawText(g,label,navBold,tab,accent,tabColor,flags|TextFormatFlags.HorizontalCenter|TextFormatFlags.PreserveGraphicsTranslateTransform);
    }
    // 代码块按文档位置排序，编辑和滚动共用同一个查找逻辑。
    int FirstBlockAt(int first){
        int lo=0,hi=blocks.Count;
        while(lo<hi){
            int mid=lo+(hi-lo)/2;
            if(blocks[mid].end<first)lo=mid+1;else hi=mid;
        }
        return lo;
    }
    struct CodePaint {
        public Point left;
        public int height,right;
        public bool full,first,last,editing;
        public string label;
    }
    readonly List<CodePaint> visibleCode=new List<CodePaint>();
    void MeasureCode(){
        visibleCode.Clear();
        int first=box.GetCharIndexFromPosition(Point.Empty);
        int lo=FirstBlockAt(first);
        int selection=box.SelectionStart,length=box.SelectionLength;
        for(int k=lo;k<blocks.Count;k++){
            var b=blocks[k];
            int start=Math.Max(first,b.start);
            int line=box.GetLineFromCharIndex(start);
            int at=box.GetFirstCharIndexFromLine(line);
            if(at<0)break;
            Point p=PositionOf(at);
            bool mask=b.id>=0&&group!=b.id&&(length==0||selection>b.end||selection+length<=b.start);
            while(at>=0&&at<=b.end){
                if(p.Y>=box.ClientSize.Height)return;
                int next=box.GetFirstCharIndexFromLine(++line);
                Point q=next<0?new Point(0,p.Y+mono.Height):PositionOf(next);
                int height=Math.Max(1,q.Y-p.Y);
                int last=next<0?renderedText.Length:next-1;
                bool marker=at==b.start||at==b.close;
                // 光标在代码正文时仍显示标签，编辑首行或选中围栏时显示原文。
                bool tab=at==b.start&&b.id>=0&&b.label.Length>0&&height>Px(10)&&
                    (next<0||next>b.headerEnd)&&
                    (length==0?(!active||selection<b.start||selection>b.headerEnd):
                        (selection>b.headerEnd||selection+length<=b.start));
                bool full=tab||(mask&&marker)||last==at&&last<renderedText.Length&&renderedText[last]=='\n';
                int x=full?0:PositionOf(last).X;
                if(!full&&next>=0&&last<renderedText.Length&&renderedText[last]!='\n'){
                    int advance=last>at?x-PositionOf(last-1).X:0;
                    x+=Math.Max(1,advance);
                }
                visibleCode.Add(new CodePaint{
                    left=p,height=height,right=x,full=full,first=at==b.start,last=next<0||next>b.end,
                    editing=active&&selection>=at&&selection<=last,label=tab?b.label:null
                });
                at=next;p=q;
            }
        }
    }
    void DrawBlocks(Graphics g){
        if(plain||painting||blocks.Count==0)return;
        bool reuse=ReuseLayout;
        if(!reuse)MeasureCode();
        int width=box.ClientSize.Width;
        using(var fill=new SolidBrush(shadeColor)){
            foreach(var row in visibleCode){
                Point p=row.left;
                int height=row.height,x=row.right;
                // 输入中的行尾交给原生控件，避免旧的行宽遮住新字符及候选串。
                if(row.full&&!(reuse&&row.editing))g.FillRectangle(fill,0,p.Y,width,height);
                else{
                    if(p.X>0)g.FillRectangle(fill,0,p.Y,p.X,height);
                    if(!(reuse&&row.editing)&&x>=0&&x<width)g.FillRectangle(fill,x,p.Y,width-x,height);
                }
                if(row.label!=null)DrawLanguageTab(g,row.label,p.Y,width,height);
                else if(row.first)BlockCorners(g,p.Y,width,height,true);
                if(row.last)BlockCorners(g,p.Y,width,height,false);
            }
        }
    }
    void RevealNearCaret(){
        int next=CurrentGroup();
        if(next==group){
            if(next>=0&&marks.ContainsKey(next)&&marks[next].Length==0)box.Invalidate();
            return;
        }
        if((next>=0&&!marks.ContainsKey(next))||(group>=0&&!marks.ContainsKey(group))){FormatDoc();return;}
        if((group<0||marks[group].Length==0)&&(next<0||marks[next].Length==0)){
            group=next;
            box.Invalidate();
            return;
        }
        int at=box.SelectionStart,len=box.SelectionLength;
        Point pos=ScrollPosition();
        painting=true;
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

    Point ScrollPosition(){
        Point pos=new Point();
        SendMessage(box.Handle,0x4dd,IntPtr.Zero,ref pos);
        // 长文档的像素偏移可能超过 16 位，从首字符的客户区坐标还原实际滚动距离。
        int top=PositionOf(0).Y;
        if(top < -32767)pos.Y=-top;
        return pos;
    }
    // 普通段落的增删不改变 Markdown 结构。所有依赖原文下标的缓存必须一起平移。
    void ShiftBodyOffsets(int end,int delta){
        if(delta==0)return;
        for(int j=places.Count-1;j>=0&&places[j]>=end;j--){
            places[j]+=delta;
            headings[j].content+=delta;
        }
        for(int j=0;j<ranges.Count;j++){
            Point p=ranges[j];
            if(p.X>=end)ranges[j]=new Point(p.X+delta,p.Y+delta);
        }
        foreach(var parts in marks.Values){
            for(int j=0;j<parts.Length;j++)if(parts[j].X>=end)parts[j].X+=delta;
        }
        for(int j=0;j<hiddenRuns.Count;j++){
            Point p=hiddenRuns[j];
            if(p.X>=end)hiddenRuns[j]=new Point(p.X+delta,p.Y);
        }
        for(int j=blocks.Count-1;j>=0&&blocks[j].start>=end;j--){
            var block=blocks[j];
            block.start+=delta;
            block.end+=delta;
            if(block.close>=0)block.close+=delta;
            block.headerEnd+=delta;
            block.labelStart+=delta;
            blocks[j]=block;
        }
        for(int j=rows.Count-1;j>=0&&rows[j].start>=end;j--){
            rows[j].start+=delta;
            if(rows[j].next>=0)rows[j].next+=delta;
        }
        for(int j=tasks.Count-1;j>=0&&tasks[j].X>=end;j--){
            var item=tasks[j];
            // 复选框用正负号记录是否完成，偏移量只作用于下标。
            tasks[j]=new Point(item.X+delta,item.Y>0?item.Y+delta:item.Y-delta);
        }
        if(taskLabels.Count!=0){
            var shifted=new Dictionary<int,string>(taskLabels.Count);
            foreach(var item in taskLabels)shifted.Add(item.Key>=end?item.Key+delta:item.Key,item.Value);
            taskLabels=shifted;
        }
    }
    // 即使代码内容只含汉字，也必须保留语法颜色和段落缩进。未闭合围栏一直覆盖到文末。
    bool InCodeBlock(int start){
        int lo=FirstBlockAt(start);
        return lo<blocks.Count&&blocks[lo].start<=start;
    }
    static readonly char[] bodyMarkers={'`','~','*','_','[','|'};
    static readonly char[] sourceMarkers={'#','`','~'};
    static bool SimpleBody(string line){
        return line.IndexOfAny(bodyMarkers)<0&&!prefix.IsMatch(line);
    }
    bool TryBodyEdit(string text){
        string old=renderedText;
        if(painting||box.composing||text==old)return false;
        int pos=box.SelectionStart;
        EditSpan edit=EditSpan.Locate(old,text,pos);
        int start=edit.start==0?0:text.LastIndexOf('\n',edit.start-1)+1;
        int end=text.IndexOf('\n',edit.newEnd);
        if(end<0)end=text.Length;
        int previous=edit.oldEnd+(end-edit.newEnd);
        if(plain){
            // 源码模式只维护标题索引。检查新旧完整行，避免换行拼接出标题或围栏。
            if(old.IndexOfAny(sourceMarkers,start,previous-start)>=0||
               text.IndexOfAny(sourceMarkers,start,end-start)>=0)return false;
        }else{
            if(InCodeBlock(start)||end-start>4096||previous-start>4096)return false;
            if(text.IndexOf('\n',edit.start,edit.newEnd-edit.start)>=0||
               old.IndexOf('\n',edit.start,edit.oldEnd-edit.start)>=0)return false;
            if(!SimpleBody(text.Substring(start,end-start))||
               !SimpleBody(old.Substring(start,previous-start)))return false;
        }
        // 正文沿用已有的插入样式，不能在每次输入后选中整段或关闭重绘。
        ShiftBodyOffsets(previous,text.Length-old.Length);
        renderedText=text;
        box.ClearUndo();
        if(rows.Count>0||tasks.Count>0||blocks.Count>0)box.Invalidate(false);
        rail.Invalidate();
        UpdateState(text);Follow();
        return true;
    }
    void FormatDoc(string snapshot=null,bool retryNative=false,bool sourceReady=false){
        if(painting)return;
        painting=true;
        bool retry=false;
        int a=box.SelectionStart,n=box.SelectionLength;
        Point scroll=ScrollPosition();
        SendMessage(box.Handle,11,IntPtr.Zero,ref scroll);
        try{
            outline.ResetList();places.Clear();tasks.Clear();taskLabels.Clear();
            string text=snapshot??box.Text;
            visibleCode.Clear();visibleTasks.Clear();visibleCells.Clear();
            blocks.Clear();renderedText=text;
            hiddenRuns.Clear();
            marks.Clear();ranges.Clear();group=-1;caret=a;
            int fenceStart=0,fenceLength=0;
            // 一次提交整份样式，导入失败或原文不一致时再回退到逐段设置。
            if(!plain&&!retryNative&&text.Length>=1000&&text.Length<=250000){
                batch=new RichBatch(this,text);
            }
            bool reset=!sourceReady&&batch==null;
            if(reset)Hidden(false,4);
            rows.Clear();
            Style(0,text.Length,ink,plain?mono:normal);
            if(reset){
                box.SelectAll();box.SelectionIndent=0;box.SelectionRightIndent=0;Space(0);
            }
            string[] lines=text.Split('\n');
            int tableEnd=-1;
            int offset=0;
            string fence=null,language="";
            for(int indexLine=0;indexLine<lines.Length;indexLine++){
                string line=lines[indexLine];
                int i=offset;offset+=line.Length+1;
                string trim=line.TrimStart();
                if(fence!=null){
                    bool end=trim.StartsWith(fence)&&trim.TrimEnd().Trim(fence[0]).Length==0;
                    // 同一代码块只设置一次正文样式，移动光标只切换围栏。
                    if(!plain&&(end||indexLine==lines.Length-1)){
                        int begin=fenceStart+fenceLength+1;
                        int stop=end?i-1:i+line.Length;
                        Style(begin,stop-begin,code,mono,true);
                        ShadeSyntax(text,begin,stop,language);
                    }
                    if(end){
                        if(!plain){
                            Style(i,line.Length,muted,mono,true);
                            RegisterBlock(fenceStart,i,i+line.Length);
                        }
                        fence=null;
                    }
                    continue;
                }
                if(trim.StartsWith("```")||trim.StartsWith("~~~")){
                    fenceStart=i;fenceLength=line.Length;fence=Regex.Match(trim,@"^(`{3,}|~{3,})").Value;
                    language=trim.Substring(fence.Length).Trim().ToLowerInvariant();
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
                    AddHeading(mark.Length,line.Substring(m.Length).Trim(),i+Math.Min(line.Length,m.Length+1));
                    places.Add(i);
                    body=headingFonts[mark.Length-1];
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
                    if(batch!=null)batch.Indent(i,i+line.Length,48,0);
                    else{box.Select(start,1);box.SelectionIndent=Px(48);}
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
                    Font f=body!=normal?body:tick?mono:d==2?strong:italic;
                    Style(k,d,muted,tick?mono:body);
                    Style(k+d,v.Length-2*d,tick?code:ink,f,tick);
                    Style(k+v.Length-d,d,muted,tick?mono:body);
                    Track(k,k+v.Length,new Point(k,d),new Point(k+v.Length-d,d));
                }
            }
            if(!plain&&fence!=null)RegisterBlock(fenceStart,-1,text.Length);
            if(batch!=null){
                try{box.Rtf=batch.Encode(hiddenRuns);retry=box.Text!=text;}
                catch(ArgumentException){retry=true;}
#if TEST
                if(retry)Console.WriteLine("rtf retry "+text.Length+" to "+box.Text.Length+" prefix "+text.StartsWith(box.Text,StringComparison.Ordinal));
#endif
                if(retry)box.Text=text;
            }
        }finally{
            batch=null;
            box.Select(a,n);
            if(n==0){Hidden(false);box.SelectionFont=plain?mono:normal;box.SelectionColor=ink;box.SelectionBackColor=paper;}
            box.ClearUndo();
            SendMessage(box.Handle,0x4de,IntPtr.Zero,ref scroll);
            SendMessage(box.Handle,11,(IntPtr)1,ref scroll);
            rail.Invalidate();caption.Text="文档大纲    "+places.Count;BuildOutline();box.Invalidate();painting=false;
            UpdateState(snapshot);
        }
        if(retry)FormatDoc(snapshot,true);
    }
    void Wrap(string left,string right){
        Record();
        int a=box.SelectionStart,n=box.SelectionLength;
        box.SelectedText=left+box.SelectedText+right;
        box.Select(a+left.Length,n);
        box.Focus();
    }
    void LayoutStatus(){
        int left=account.Width+(writingRun!=null&&statusBar.Width>=Px(760)?levelEntry.Width:0);
        status.SetBounds(left,0,Math.Max(0,statusBar.Width-left),statusBar.Height);
    }
    void UpdateState(string snapshot=null){
        bool dirty=(snapshot??box.Text)!=baseline;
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
        headings.Clear();
        outline.ScrollTo(0);
        ClearImages();path=file;
        bom=text.StartsWith("\uFEFF",StringComparison.Ordinal);
        eol=text.Contains("\r\n")||file==""?"\r\n":"\n";
        // 源码模式在空缓冲区设置默认段落样式，避开全文二次重排。
        if(plain){
            painting=true;
            try{
                box.Clear();
                Hidden(false);
                box.SelectionIndent=0;box.SelectionRightIndent=0;Space(0);
                box.SelectionFont=mono;
            }finally{painting=false;}
        }
        string normalized=(bom?text.Substring(1):text).Replace("\r\n","\n").Replace('\r','\n');
        box.Text=normalized;
        baseline=box.Text;
        history.Reset(baseline,0);
        box.Select(0,0);active=false;timer.Stop();FormatDoc(baseline,false,plain);
    }
    bool LeaveDoc(){
        FinishLanguage(true);
        StopLoading();
        if(box.Text==baseline)return true;
        var answer=MessageBox.Show(this,"保存当前文档的修改吗？","PineNote",MessageBoxButtons.YesNoCancel);
        return answer==DialogResult.No || (answer==DialogResult.Yes && SaveDoc(false));
    }
    const string filter="Markdown|*.md;*.markdown|文本文件|*.txt|所有文件|*.*";
    static string Read(string file){
        return ReadChunks(file,System.Threading.CancellationToken.None,null);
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
        FinishLanguage(true);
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
        if(box.Focused&&box.ProcessingInput)return base.ProcessCmdKey(ref msg,key);
        if(languageInput.Focused){
            if(key==Keys.Escape||key==Keys.Enter||key==(C|Keys.S)){
                FinishLanguage(key!=Keys.Escape);
                box.Focus();
                if(key==(C|Keys.S))SaveDoc(false);
                return true;
            }
            return base.ProcessCmdKey(ref msg,key);
        }
        if(loading!=null){
            if(key==Keys.Escape){StopLoading();box.Focus();return true;}
            if(key==(C|Keys.O)){StopLoading();OpenDoc();return true;}
            if(key!=(Keys.Alt|Keys.F4))return true;
        }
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
    void CheckCodeBlocks(){
        string original="  ~~~~  cpp extra\nint a;\n  ~~~~\n";
        SetDoc("",original);
        box.Focus();Application.DoEvents();
        var hitTab=new Point(Px(24),PositionOf(0).Y+Px(7));
        var mouse=(IntPtr)((hitTab.Y<<16)|hitTab.X);
        CaptionMessage(box.Handle,0x201,(IntPtr)1,mouse);
        CaptionMessage(box.Handle,0x202,IntPtr.Zero,mouse);
        Application.DoEvents();
        if(!languageInput.Focused||languageInput.SelectedText!="cpp")throw new Exception("language click");
        var msg=new Message();
        languageInput.Text="python";
        ProcessCmdKey(ref msg,Keys.Escape);
        if(box.Text!=original||editingLanguage)throw new Exception("language cancel");
        if(!box.toggle(hitTab))throw new Exception("language reopen");
        languageInput.Text="JavaScript";
        ProcessCmdKey(ref msg,Keys.Enter);
        if(box.Text!=original.Replace("cpp","JavaScript")||blocks[0].label!="JavaScript")throw new Exception("language edit");
        Step(-1);timer.Stop();
        if(box.Text!=original)throw new Exception("language undo");
        if(!box.toggle(hitTab))throw new Exception("language blur click");
        languageInput.Text="C#";box.Focus();
        if(box.Text!=original.Replace("cpp","C#"))throw new Exception("language blur");
        Console.WriteLine("LANGUAGE PASS");
        string sample="普通正文\n~~~cs\nshort\n\n"+new string('a',160)+"\n~~~\n";
        SetDoc("",String.Concat(System.Linq.Enumerable.Repeat(sample,80)));
        timer.Stop();
        if(blocks.Count!=80||blocks[0].label!="cs")throw new Exception("block count");
        int start=sample.Length*65;
        int at=start+sample.IndexOf("short",StringComparison.Ordinal);
        box.Select(at,0);box.ScrollToCaret();
        Point before=PositionOf(at);
        if(before!=box.GetPositionFromCharIndex(at)||before.Y<0||before.Y>=box.Height)throw new Exception("code position "+before);
        var clock=System.Diagnostics.Stopwatch.StartNew();
        for(int i=0;i<20;i++){
            active=i%2==0;
            RevealNearCaret();
            if(box.SelectionStart!=at||PositionOf(at)!=before)throw new Exception("code scroll");
            if(active!=(group==blocks[65].id))throw new Exception("code markers");
        }
        Console.WriteLine("20 code transitions "+clock.ElapsedMilliseconds+"ms");
        box.Select(start,0);box.ScrollToCaret();
        using(var bmp=new Bitmap(box.Width,box.Height))
        using(var g=Graphics.FromImage(bmp)){
            g.Clear(paper);
            DrawBlocks(g);
            int top=PositionOf(blocks[65].start).Y;
            if(top>=0&&top+Px(5)<bmp.Height){
                if(bmp.GetPixel(Px(21),top+Px(5)).ToArgb()==paper.ToArgb()||
                    bmp.GetPixel(Px(95),top+Px(5)).ToArgb()!=paper.ToArgb())throw new Exception("language tab");
            }
            int y=PositionOf(at).Y;
            if(y<0||y+2>=bmp.Height)throw new Exception("block viewport "+y);
            if(bmp.GetPixel(box.ClientSize.Width-4,y+2).ToArgb()!=shadeColor.ToArgb())throw new Exception("code fill");
            if(bmp.GetPixel(before.X+3,y+2).ToArgb()!=paper.ToArgb())throw new Exception("code text obscured");
            if(bmp.GetPixel(5,PositionOf(at+6).Y+1).ToArgb()!=shadeColor.ToArgb())throw new Exception("code blank");
        }
        // 在超过 65535 像素的文档深处，从正文进入代码块并返回。
        string prefixText=String.Concat(System.Linq.Enumerable.Repeat("普通行\n",3800));
        bool fast=opt.fast;
        opt.fast=false;
        SetDoc("",prefixText+sample+sample+sample);
        opt.fast=fast;
        start=prefixText.Length;
        at=start+sample.IndexOf("short",StringComparison.Ordinal);
        box.Select(at,0);box.ScrollToCaret();
        before=PositionOf(at);
        int scroll=ScrollPosition().Y;
        if(PositionOf(0).Y>=-65535||before.Y<0||before.Y>=box.Height)throw new Exception("deep viewport "+scroll+" "+before);
        for(int i=0;i<12;i++){
            int target=i%2==0?at:start;
            Point hit=PositionOf(target);
            if(box.toggle(hit))throw new Exception("code hit");
            box.Select(target,0);active=true;RevealNearCaret();box.Refresh();
            if(PositionOf(at)!=before||ScrollPosition().Y!=scroll||box.SelectionStart!=target)throw new Exception("deep code scroll");
        }
        FormatDoc();
        if(PositionOf(at)!=before)throw new Exception("deep format "+before+" to "+PositionOf(at)+" scroll "+ScrollPosition().Y);
        Console.WriteLine("deep scroll "+scroll+" first "+PositionOf(0));
        if(box.Text!=baseline)throw new Exception("code changed");
    }
    void PumpLoad(System.Threading.Tasks.Task first,System.Threading.Tasks.Task second){
        var elapsed=System.Diagnostics.Stopwatch.StartNew();
        while(!first.IsCompleted||!second.IsCompleted){
            if(elapsed.ElapsedMilliseconds>15000)throw new Exception("open timeout");
            Application.DoEvents();
            System.Threading.Thread.Sleep(1);
        }
    }
    void Test(){
        TestImageExport();
        Show();Application.DoEvents();Console.WriteLine("DPI "+scale*96+" font "+box.Font.Size+" area "+box.ClientSize);
        using(var bmp=new Bitmap(1350,300)){DrawToBitmap(bmp,new Rectangle(0,0,Width,Height));bmp.Save("work/ui.png",System.Drawing.Imaging.ImageFormat.Png);}
        foreach(ToolStripItem item in bar.Items){
            if(item is ToolStripButton && (item.AutoToolTip||String.IsNullOrEmpty(item.ToolTipText)))throw new Exception("tooltip");
        }
        string padding=String.Concat(System.Linq.Enumerable.Repeat("正文\n",60));
        SetDoc("","# 一\n"+padding+"## 二\n### 三\n#### 四\n##### 五\n## 六\n"+padding);
        for(int j=0;j<4;j++){
            box.Select(headings[j].content,1);
            if(Math.Abs(box.SelectionFont.Size-headingFonts[j].Size)>0.2f)throw new Exception("heading size "+j+" "+box.SelectionFont.Size);
        }
        ToggleHeading(3,ArrowLeft(headings[3]));
        ToggleHeading(1,ArrowLeft(headings[1]));
        if(outline.Items.Count!=3)throw new Exception("fold");
        outline.SelectedIndex=2;
        if(section!=2||box.SelectionStart!=headings[5].content)throw new Exception("fold jump");
        ToggleHeading(1,ArrowLeft(headings[1]));
        if(outline.Items.Count!=5)throw new Exception("nested fold");
        box.Select(0,0);box.SelectedText="新行\n";
        foreach(int row in new[]{1,0,3,1,1}){
            outline.SelectedIndex=row;
            Application.DoEvents();
            var h=(Heading)outline.Items[row];
            int y=PositionOf(h.content).Y;
            if(section!=row||box.SelectionStart!=h.content||y<0||y>Px(18)||box.Text[h.content]!=h.name[0])
                throw new Exception("jump "+row+" section "+section+" y "+y+" pos "+box.SelectionStart+" wanted "+h.content);
        }
        // 使用鼠标消息覆盖换行标题的下半行和跨屏定位。
        int savedWidth=Width;
        string longName="这是一行需要折行显示的标题，包含很长的英文单词"+new string('W',32);
        string wrapped=String.Concat(System.Linq.Enumerable.Repeat("窗口尺寸变化后正文会重新分行，因此需要检查实际跳转的位置。",20))+"\n";
        SetDoc("","# 首页\n"+wrapped+"## "+longName+"\n"+wrapped+"### 最后\n"+padding);
        foreach(int w in new[]{MinimumSize.Width,savedWidth,MinimumSize.Width}){
            Width=w;Application.DoEvents();
            if(side.Width!=Px(221)||headings[1].height<=outline.ItemHeight)throw new Exception("wrap width");
            foreach(int row in new[]{1,0,2,1}){
                int y=0;
                for(int i=0;i<=row;i++)y+=headings[i].height;
                outline.ScrollTo(Math.Max(0,y-outline.Height));
                y-=outline.offset+Px(6);
                IntPtr pt=(IntPtr)((y<<16)|Px(125));
                CaptionMessage(outline.Handle,0x201,(IntPtr)1,pt);
                CaptionMessage(outline.Handle,0x202,IntPtr.Zero,pt);
                Application.DoEvents();
                int py=PositionOf(headings[row].content).Y;
                if(section!=row||py<0||py>Px(18))throw new Exception("mouse width "+w+" row "+row+" section "+section+" y "+py);
            }
        }
        Width=savedWidth;
        Console.WriteLine("HEADING PASS");
        string asyncFile=Path.Combine(Environment.GetEnvironmentVariable("PINE_DATA"),"chunk.md");
        string payload="\uFEFF"+new string('中',4094)+"😀\r\n# 标题\r\n{\\rtf1}\t**粗体**";
        File.WriteAllText(asyncFile,payload,new UTF8Encoding(false));
        string first=null;
        if(ReadChunks(asyncFile,System.Threading.CancellationToken.None,s=>first=s)!=payload||first.Length!=4095)throw new Exception("chunk boundary");
        var canceled=OpenFileAsync(asyncFile);
        StopLoading();
        var opened=OpenFileAsync(asyncFile);
        PumpLoad(opened,canceled);
        opened.GetAwaiter().GetResult();canceled.GetAwaiter().GetResult();
        if(disk!=payload||box.Text!=payload.Substring(1).Replace("\r\n","\n")||!box.Enabled||preview!=null||!bom)throw new Exception("async open");
        File.WriteAllBytes(asyncFile,new byte[]{0xff});
        opened=OpenFileAsync(asyncFile);
        PumpLoad(opened,opened);
        if(!opened.IsFaulted||!(opened.Exception.InnerException is DecoderFallbackException)||disk!=payload||!box.Enabled)throw new Exception("bad utf8");
        Console.WriteLine("ASYNC PASS");
        var sampleText=String.Concat(System.Linq.Enumerable.Repeat("## 标题\n普通正文\n**加粗**\n",180));
        var perf=System.Diagnostics.Stopwatch.StartNew();
        SetDoc("",sampleText);
        Console.WriteLine("540 lines open ms "+perf.ElapsedMilliseconds);
        box.Select(7,0);box.SelectedText="追加";timer.Stop();
        perf.Restart();
        string edit=box.Text;
        Record(edit);
        if(!TryBodyEdit(edit))FormatDoc(edit);
        Console.WriteLine("540 lines edit ms "+perf.ElapsedMilliseconds);
        if(box.Text!=edit||hiddenRuns.Count==0)throw new Exception("batch text");
        box.Select(headings[1].content,1);
        if(!box.SelectionFont.Bold||Math.Abs(box.SelectionFont.Size-21)>0.2)throw new Exception("batch font");
        if(places[1]!=edit.IndexOf("##",3,StringComparison.Ordinal))throw new Exception("offset after body edit");
        SetDoc("","- [x] 已完成\n```cpp\nint k = 1;\n```\n"+sampleText);
        box.Select(0,1);
        if(tasks.Count!=1||blocks.Count!=1||Math.Abs(box.SelectionIndent-Px(48))>1||box.Text!=baseline)throw new Exception("batch paragraph");
        box.Select(places[0],1);
        if(box.SelectionIndent!=0)throw new Exception("batch indent reset");
        SetDoc("","# 标题\n普通正文\n下一段");
        box.Select(6,0);box.SelectedText="追加";timer.Stop();
        if(!TryBodyEdit(box.Text)||places.Count!=1||box.SelectionStart!=8)throw new Exception("body edit");
        if(TryBodyEdit(box.Text+"**bold**")||TryBodyEdit(box.Text+"\n换行"))throw new Exception("body fallback");
        TestMixedEdits();
        SetDoc("",demo);
        int oldWidth=Width;Width=MinimumSize.Width;Application.DoEvents();
        Console.WriteLine("tips "+bar.ShowItemToolTips+" overflow "+bar.OverflowButton.Visible);
        Width=oldWidth;Application.DoEvents();
        toggleSide.PerformClick();
        if(side.Visible)throw new Exception("collapse");
        toggleSide.PerformClick();
        outline.SelectedIndex=1;Follow();
        if(!side.Visible||section!=1||themes.DropDownItems.Count!=names.Length)throw new Exception("navigation");
        int editorLeft=editorPage.Left;
        int original=side.Width;
        Navigate(1);
        if(editorPage.Left!=editorLeft||side.Width!=original||cards.Width<side.Width-Px(12))throw new Exception("file sidebar");
        cards.ResetList();
        for(int n=0;n<100;n++)cards.Items.Add("note"+n+".md");
        cards.ScrollTo(Int32.MaxValue);
        if(cards.IndexFromPoint(new Point(1,cards.Height-1))!=99)throw new Exception("file rail");
        Navigate(0);
        if(editorPage.Left!=editorLeft||side.Width!=original||original!=Px(221))throw new Exception("fixed outline width");
        SetDoc("","~~~cpp\nint total = calculate(count);\n~~~\nnormal");
        int variableAt=box.Text.IndexOf("total");
        box.Select(variableAt,1);Color identifier=box.SelectionColor;
        box.Select(box.Text.IndexOf("calculate"),1);
        if(box.SelectionColor==identifier||box.SelectionIndent<Px(12)||box.SelectionRightIndent<Px(12))throw new Exception("code syntax padding");
        box.Select(box.Text.IndexOf("normal"),1);
        if(box.SelectionIndent!=0||box.SelectionRightIndent!=0)throw new Exception("code indent leaked");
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
            Check(demo.IndexOf("int main"),SyntaxColor(0x006866,0x6DE1D3));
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
            CheckCodeBlocks();
            SetDoc("","# Preview\n\n![sample](missing.png)\n");
            if(rows.Count!=1 || rows[0].images[0]!=null)throw new Exception("missing image");
            plain=false;
            SetDoc("","| 名称 | 值 |\n| :--- | ---: |\n| 测试 | 123 |\n| 测试二 | 456 |\n\n## 结束");
            if(places.Count!=1||places[0]!=baseline.IndexOf("## 结束",StringComparison.Ordinal))throw new Exception("table offset");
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
            foreach(int index in new[]{3200,640,2100,0}){
                outline.SelectedIndex=index;Application.DoEvents();
                int y=PositionOf(headings[index].content).Y;
                if(y<0||y>Px(18)||section!=index)throw new Exception("deep jump "+index+" y "+y);
            }
            box.Select(places[100]+8,1);
            if(box.Text!=disk)throw new Exception("large text mismatch");
            if(box.SelectionFont.Name!=mono.Name||box.SelectionIndent!=0)throw new Exception("source font "+box.SelectionFont.Name+" indent "+box.SelectionIndent);
            outline.ScrollTo(Int32.MaxValue);
            if(outline.IndexFromPoint(new Point(1,outline.Height-1))!=3999)throw new Exception("outline scroll");
            outline.ScrollTo(0);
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
        if(args.Length>0&&args[0]=="--benchmark"){
            try{app.BenchmarkEditor();}catch(Exception ex){Console.WriteLine(ex);Environment.ExitCode=1;}
            finally{app.Dispose();}
            return;
        }
        if(args.Length>0&&args[0]=="--export-test"){
            try{app.TestImageExport();}catch(Exception ex){Console.WriteLine(ex);Environment.ExitCode=1;}
            return;
        }
        try{app.SocialTest();app.PointerTest();app.Test();app.Close();}catch(Exception e){Console.WriteLine(e.GetType().Name+" "+e.StackTrace);Console.WriteLine(e.Message);Environment.ExitCode=1;}
#else
        if(args.Length>0)app.Shown+=delegate{app.LoadDoc(args[0]);};
        Application.Run(app);
#endif
    }
}
