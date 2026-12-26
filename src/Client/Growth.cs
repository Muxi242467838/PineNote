using System;
using System.Drawing;
using System.Windows.Forms;
using System.Threading.Tasks;

partial class Pine {
    // 经验只来自编辑器输入。每次登录使用独立编号，服务端按累计值去重。
    const int LevelSize=1000,MaxLevel=9999;
    const int Summit=(MaxLevel-1)*LevelSize;
    readonly int[] goals={1,100,1000,5000,10000,50000,100000,500000,1000000,3000000,6000000,Summit};
    readonly string[] medals={"落笔","百字成篇","千字初成","渐入佳境","万字长卷","笔耕不辍",
        "十万字书","洋洋洒洒","百万雄文","著作等身","笔下山河","到达顶峰","首位好友","首次聊天"};
    readonly string[] medalMarks={
        "......##/.....###/....###./...###../..###.../.###..../.##...../########",
        "...##.../...##.../..####../########/.######./..####../.##..##./##....##",
        "########/#..##..#/#..##..#/#..##..#/#..##..#/#..##..#/########/...##...",
        ".##..##./.##..##./########/#.####.#/..####../...##.../...##.../.######.",
        "########/#.####.#/########/..####../...##.../...##.../..####../.######.",
        "..####../.######./##.##.##/##.##.##/.######./..####../..#..#../.##..##.",
        ".######./.#....#./.#.##.#./.#....#./.#.##.#./.#....#./########/.######.",
        "....##../...####./..##..##/.##..##./##..##../#####.../###...../#.......",
        "#..##..#/#.####.#/########/.######./.######./......../.######./.######.",
        ".##..##./.##.###./.##.###./.##.###./.##.###./.##.###./......../########",
        ".....#../....###./.#..#.#./#####.##/###...##/..##..../...###../.....###",
        "...####./...###../...#..../..###.../.##.##../##...##./#.....##/########",
        "......../.##..##./########/########/.######./..####../...##.../........",
        ".######./#......#/#......#/#.#.#..#/#......#/.######./..##..../..#....."};
    int socialAwards;
    void UpdateAwards(int flags){
        int added=flags&~socialAwards;
        socialAwards|=flags;
        if(added==0||!Visible||!IsHandleCreated)return;
        // 等账号请求释放锁、弹窗切页完成后再播放，切换用户时丢弃旧通知。
        string session=token;
        BeginInvoke(new Action(delegate{
            if(IsDisposed||self==null||token!=session)return;
            if((added&1)!=0)Celebrate(Level,goals.Length);
            if((added&2)!=0)Celebrate(Level,goals.Length+1);
        }));
    }
    long xp;
    int typedTotal,acknowledged;
    string writingRun;
    bool syncing,closingGrowth,failedGrowth;
    readonly Timer growthClock=new Timer{Interval=2000};
    // 保留标准按钮的键盘和无障碍行为，避免系统灰色按钮底图覆盖状态栏。
    sealed class LevelButton:System.Windows.Forms.Button{
        public Action<Graphics> draw;
        public LevelButton(){DoubleBuffered=true;SetStyle(ControlStyles.Opaque,true);TabStop=true;}
        protected override void OnPaint(PaintEventArgs e){
            if(draw!=null)draw(e.Graphics);
            if(Focused&&ShowFocusCues)ControlPaint.DrawFocusRectangle(e.Graphics,ClientRectangle);
        }
    }
    readonly LevelButton levelEntry=new LevelButton();
    readonly string[] spark={"....###","...###.","..###..",".###...","#######","...###.","..###..",".###...","##....."};
    long Level{get{return Math.Min(MaxLevel,1+xp/LevelSize);}}
    long LevelProgress{get{return Level==MaxLevel?LevelSize:xp%LevelSize;}}
    // 和工具栏共用点阵绘制，标点使用窄字宽，避免挤占四位等级的空间。
    static readonly System.Collections.Generic.Dictionary<char,string[]> levelGlyphs=
        new System.Collections.Generic.Dictionary<char,string[]>{
            {'0',"###/#.#/#.#/#.#/###".Split('/')},
            {'1',".#./##./.#./.#./###".Split('/')},
            {'2',"###/..#/###/#../###".Split('/')},
            {'3',"###/..#/.##/..#/###".Split('/')},
            {'4',"#.#/#.#/###/..#/..#".Split('/')},
            {'5',"###/#../###/..#/###".Split('/')},
            {'6',"###/#../###/#.#/###".Split('/')},
            {'7',"###/..#/.#./.#./.#.".Split('/')},
            {'8',"###/#.#/###/#.#/###".Split('/')},
            {'9',"###/#.#/###/..#/###".Split('/')},
            {'L',"#../#../#../#../###".Split('/')},
            {'V',"#.#/#.#/#.#/#.#/.#.".Split('/')},
            {'v',".../#.#/#.#/#.#/.#.".Split('/')},
            {'.',"././././#".Split('/')},
            {'/',"..#/..#/.#./#../#..".Split('/')},
            {'!',"#/#/#/./#".Split('/')},
            {'M',"#...#/##.##/#.#.#/#...#/#...#".Split('/')},
            {'A',".#./#.#/###/#.#/#.#".Split('/')},
            {'X',"#.#/#.#/.#./#.#/#.#".Split('/')}
        };
    static int GlyphWidth(string value){
        int width=0;
        foreach(char ch in value)width+=levelGlyphs[ch][0].Length+1;
        return width-1;
    }
    static void DrawGlyphs(Graphics g,string value,int x,Rectangle bounds,int unit,Color color){
        foreach(char ch in value){
            var rows=levelGlyphs[ch];
            int width=rows[0].Length*unit;
            DrawSprite(g,rows,new Rectangle(x,bounds.Y,width,bounds.Height),unit,color,color);
            x+=width+unit;
        }
    }
    // 旧服务不返回等级，未确认的好友关系也不显示徽章。
    static bool HasLevel(Person peer){
        return peer!=null&&peer.state=="friend"&&peer.level>0&&peer.level<=MaxLevel;
    }
    int BadgeWidth(int level){
        return GlyphWidth("Lv."+level)*Px(2)+Px(12);
    }
    void DrawFriendLevel(Graphics g,int level,Rectangle bounds){
        int unit=Px(2);
        PixelFace(g,bounds,unit,accent);
        DrawGlyphs(g,"Lv."+level,bounds.X+Px(6),bounds,unit,paper);
    }
    void LoadGrowth(long? value){
        if(celebration!=null)celebration.Close();
        writingRun=self!=null&&value.HasValue?Guid.NewGuid().ToString("N"):null;
        typedTotal=acknowledged=0;
        xp=value??0;
        failedGrowth=false;
        RefreshLevel();
    }
    void RefreshLevel(){
        levelEntry.Visible=writingRun!=null&&statusBar.Width>=Px(760);
        LayoutStatus();
        levelEntry.AccessibleDescription="Lv."+Level+"  "+(Level==MaxLevel?"满级":LevelProgress+"/"+LevelSize)+(failedGrowth?" !":"");
        levelEntry.Invalidate();
    }
    void ShowTypingAwards(long before){
        if(Level>Math.Min(MaxLevel,1+before/LevelSize))Celebrate(Level);
        for(int i=0;i<goals.Length;i++){
            if(before<goals[i]&&xp>=goals[i])Celebrate(Level,i);
        }
    }
    void InitGrowth(){
        levelEntry.FlatStyle=FlatStyle.Flat;
        levelEntry.FlatAppearance.BorderSize=0;
        levelEntry.Cursor=Paper.SystemHand;
        levelEntry.Font=nav;
        levelEntry.AccessibleName="查看成就和打字经验";
        levelEntry.SetBounds(account.Width,Px(1),Px(164),Px(32));
        levelEntry.Click+=delegate{Manage(4);};
        tips.SetToolTip(levelEntry,"点击查看成就");
        // 仅在本地调试升级动画时临时启用右键预览。
        // levelEntry.MouseUp+=(s,e)=>{
        //     if(e.Button==MouseButtons.Right&&levelEntry.ClientRectangle.Contains(e.Location))
        //         Celebrate(Math.Min(MaxLevel,Level+1));
        // };
        levelEntry.MouseEnter+=delegate{levelEntry.Invalidate();};
        levelEntry.MouseLeave+=delegate{levelEntry.Invalidate();};
        levelEntry.draw=g=>{
            g.Clear(tint);
            if(levelEntry.ClientRectangle.Contains(levelEntry.PointToClient(Cursor.Position)))
                PixelFace(g,levelEntry.ClientRectangle,Px(2),Wash(10));
            DrawSprite(g,spark,new Rectangle(0,0,Px(26),levelEntry.Height),Px(2),accent,ink);
            var bounds=new Rectangle(Px(26),0,levelEntry.Width-Px(30),Px(21));
            // 每格 50 XP，最后一格按实际比例填充。
            int gap=Px(1);
            // 两端对齐实际进度条，预留同步失败标记，经验进位时字号保持不变。
            int span=bounds.Width-gap;
            int unit=Math.Max(1,Math.Min(Px(2),span/(GlyphWidth("Lv.9999")+GlyphWidth("999/1000!")+3)));
            string progress=(Level==MaxLevel?"MAX":LevelProgress+"/"+LevelSize)+(failedGrowth?"!":"");
            DrawGlyphs(g,"Lv."+Level,bounds.Left,bounds,unit,accent);
            DrawGlyphs(g,progress,bounds.Left+span-GlyphWidth(progress)*unit,bounds,unit,ink);
            using(var empty=new SolidBrush(Wash(22)))
            using(var filled=new SolidBrush(accent)){
                for(int i=0;i<20;i++){
                    int left=i*bounds.Width/20;
                    var cell=new Rectangle(bounds.X+left,Px(22),(i+1)*bounds.Width/20-left-gap,Px(6));
                    g.FillRectangle(empty,cell);
                    long portion=Math.Min(LevelSize,LevelProgress*20-i*LevelSize);
                    if(portion<=0)continue;
                    cell.Width=(int)((cell.Width*portion+LevelSize-1)/LevelSize);
                    g.FillRectangle(filled,cell);
                }
            }
        };
        statusBar.Controls.Add(levelEntry);
        statusBar.Resize+=delegate{RefreshLevel();};
        RefreshLevel();
        // 经验立即累计，绘制合并到输入消息之外，候选词未提交时保持焦点。
        long pendingStart=-1;
        string pendingRun=null;
        var levelPaint=new Timer{Interval=100};
        levelPaint.Tick+=delegate{
            if(box.composing)return;
            levelPaint.Stop();
            RefreshLevel();
            if(pendingStart>=0&&pendingRun==writingRun){
                long before=pendingStart;
                pendingStart=-1;
                ShowTypingAwards(before);
            }else pendingStart=-1;
        };
        Disposed+=delegate{levelPaint.Dispose();};
        box.typed=count=>{
            if(writingRun==null||painting||closingGrowth)return;
            long before=xp;
            typedTotal+=count;
            xp+=count;
            levelPaint.Start();
            growthClock.Start();
            if(box.composing||pendingStart>=0){
                if(pendingStart<0||pendingRun!=writingRun)pendingStart=before;
                pendingRun=writingRun;
            }else ShowTypingAwards(before);
        };
        growthClock.Tick+=async delegate{
            if(syncing||closingGrowth)return;
            syncing=true;
            try{await FlushGrowth();}finally{syncing=false;}
        };
        FormClosed+=delegate{growthClock.Dispose();};
    }
    // 与账号切换共用请求锁，避免将旧会话中的输入归入下一位用户。
    async Task<bool> SaveTyping(){
        if(writingRun==null||typedTotal==acknowledged)return true;
        int sent=typedTotal;
        try{
            var result=await Exchange("typing",new{runId=writingRun,typed=sent});
            if(result.error!=null||!result.xp.HasValue)return false;
            acknowledged=sent;
            xp=result.xp.Value+(typedTotal-sent);
            return true;
        }catch(Exception){return false;}
    }
    async Task<bool> FlushGrowth(){
        await gate.WaitAsync();
        try{
            failedGrowth=!await SaveTyping();
            if(acknowledged==typedTotal)growthClock.Stop();
            RefreshLevel();
            return !failedGrowth;
        }finally{gate.Release();}
    }
    async void CloseWithGrowth(object sender,FormClosingEventArgs e){
        if(closingGrowth){e.Cancel=true;return;}
        if(typedTotal==acknowledged){e.Cancel=!LeaveDoc();return;}
        e.Cancel=true;
        closingGrowth=true;
        Enabled=false;
        await Task.Yield();
        bool saved=await FlushGrowth();
        Enabled=true;
        closingGrowth=false;
        if(!saved){
            if(MessageBox.Show(this,"经验同步失败，仍要关闭并放弃未同步的经验吗？","PineNote",MessageBoxButtons.YesNo)!=DialogResult.Yes)return;
            if(!LeaveDoc())return;
            FormClosing-=CloseWithGrowth;
        }
        Close();
    }
    string MedalDetail(int i){
        if(i>=goals.Length)return i==goals.Length?"成功添加一位好友":"发出第一条消息";
        if(i==goals.Length-1)return Level==MaxLevel?"已解锁 · Lv.9999":"未知";
        string target=goals[i]>=10000?(goals[i]/10000)+" 万":goals[i].ToString("N0");
        return (xp>=goals[i]?"已解锁 · ":"累计输入 ")+target+" 字";
    }
    void ShowGrowth(int pageIndex=-1){
        Tabs(4);
        if(writingRun==null){notice.Text="请更新账号服务后重新登录以启用成就";return;}
        int unlocked=Array.FindAll(goals,g=>xp>=g).Length;
        if(pageIndex<0)pageIndex=unlocked>=6?1:0;
        unlocked+=(socialAwards&1)+((socialAwards>>1)&1);
        LabelAt(area,"Lv."+Level+"   ·   "+self.nick,22,60,298,true);
        LabelAt(area,"累计  "+xp.ToString("N0")+" XP",337,60,185,true);
        var progress=new Panel();
        progress.SetBounds(Px(22),Px(92),Px(496),Px(12));
        progress.Paint+=(s,e)=>{
            for(int i=0;i<25;i++){
                var r=new Rectangle(i*progress.Width/25,0,progress.Width/25-Px(2),progress.Height);
                Round(e.Graphics,r,Px(2),Wash(19));
                r.Width=(int)(r.Width*Math.Max(0,Math.Min(LevelSize,LevelProgress*25-i*LevelSize))/LevelSize);
                Round(e.Graphics,r,Px(2),accent);
            }
        };
        area.Controls.Add(progress);
        LabelAt(area,Level==MaxLevel?"已满级 · 继续累计字数":"再输入 "+(LevelSize-LevelProgress)+" 字升到 Lv."+(Level+1),22,111,243);
        LabelAt(area,"成就 "+unlocked+"/"+medals.Length,242,111,98,true);
        string[] categories={"基础","进阶","社交"};
        for(int k=0;k<categories.Length;k++){
            int category=k;
            ActionButton(area,categories[k],340+k*61,109,56,()=>ShowGrowth(category),pageIndex==category);
        }
        for(int j=0;j<6&&pageIndex*6+j<medals.Length;j++){
            int i=pageIndex*6+j;
            bool earned=i<goals.Length?xp>=goals[i]:(socialAwards&(1<<(i-goals.Length)))!=0;
            var tile=new Panel{AccessibleName=medals[i]+(earned?" 已解锁":" 未解锁")};
            tile.SetBounds(Px(22+j%2*253),Px(149+j/2*84),Px(243),Px(74));
            var sprite=medalMarks[i].Split('/');
            tile.Paint+=(s,e)=>{
                var g=e.Graphics;
                Round(g,tile.ClientRectangle,Px(10),earned?Wash(12):tint);
                Round(g,new Rectangle(Px(12),Px(15),Px(44),Px(44)),Px(9),earned?accent:Wash(16));
                DrawSprite(g,sprite,new Rectangle(Px(12),Px(15),Px(44),Px(44)),Px(3),earned?paper:muted,ink);
                TextRenderer.DrawText(g,medals[i],navBold,new Point(Px(65),Px(12)),earned?accent:ink);
                string detail=MedalDetail(i);
                TextRenderer.DrawText(g,detail,nav,new Point(Px(65),Px(38)),muted);
            };
            area.Controls.Add(tile);
        }
        notice.Text=pageIndex==2?"社交成就随账号保存，解除好友关系后仍然保留":failedGrowth?"经验待同步，正在重试":"正文每输入 1 个非空白字符获得 1 XP，粘贴不计入";
    }
}
