using System;
using System.Windows.Forms;
using System.Drawing;
using System.IO;
using System.Threading.Tasks;
using System.Collections.Generic;

partial class Pine {
    Panel dock=new Panel(), contacts=new Panel();
    OutlineView cards=new OutlineView();
    TextBox filterBox=new TextBox();
    Label headline=new Label(),hint=new Label();
    ToolStripLabel avatar=new ToolStripLabel();
    ToolTip tips=new ToolTip();
    Timer heartbeat=new Timer{Interval=8000};
    Person[] contactsData=new Person[0];
    string folder="";
    int sectionMode,revision;
    bool fetching;
    string[] menuNames={"笔记大纲","本地文件","好友列表","好友消息","收到的申请","设置"};
    string[] glyphs={
        ".#######./.#.....#./.#.###.#./.#.....#./.#.###.#./.#.....#./.#.##..#./.#.....#./.#######.",
        ".###...../#...#####/#########/#.......#/#.......#/#.......#/#.......#/#########",
        "..##..##./.#..##..#/.#..##..#/..##..##./........./.####.##./#....#..#/#....#..#",
        ".#######./#.......#/#.......#/#.#.#.#.#/#.......#/.#######./..#.#..../..##.....",
        "....#..../..#####../.#.....#./.#.....#./.#.....#./.#.....#./#########/........./...###...",
        "...###.../.#..#..#./.#######./#.#...#.#/###...###/#.#...#.#/.#######./.#..#..#./...###..."
    };
    void DrawNav(Graphics g,int i,Control b){
        bool on=side.Visible&&i==sectionMode;
        if(on||b.ClientRectangle.Contains(b.PointToClient(Cursor.Position)))
            Round(g,new Rectangle(Px(7),Px(4),b.Width-Px(14),b.Height-Px(8)),Px(10),Wash(on?21:10));
        var grid=glyphs[i].Split('/');
        int u=Math.Max(1,(int)Math.Round(1.8*scale));
        using(var brush=new SolidBrush(on?accent:ink)){
            for(int y=0;y<grid.Length;y++)for(int x=0;x<grid[y].Length;x++)
                if(grid[y][x]=='#')g.FillRectangle(brush,(b.Width-u*9)/2+x*u,(b.Height-u*grid.Length)/2+y*u,u,u);
        }
        if(opt.alerts&&((i==2&&Array.Exists(contactsData,x=>x.state=="in"))||(i==3&&Array.Exists(contactsData,x=>x.unread>0))))
            using(var dot=new SolidBrush(Color.Coral))g.FillEllipse(dot,b.Width-Px(15),Px(6),Px(7),Px(7));
    }
    void InitDock(){
        dock.Dock=DockStyle.Left;dock.Width=Px(52);
        for(int j=5;j>=0;j--){
            if(j==4)continue;int i=j;
            var b=new Panel{Dock=i==5?DockStyle.Bottom:DockStyle.Top,Height=Px(46),Cursor=Paper.SystemHand,AccessibleName=menuNames[i]};
            b.Paint+=(s,e)=>DrawNav(e.Graphics,i,b);
            b.MouseEnter+=delegate{b.Invalidate();};b.MouseLeave+=delegate{b.Invalidate();};
            tips.SetToolTip(b,menuNames[i]);b.Click+=delegate{Navigate(i);};dock.Controls.Add(b);
        }
        contacts.Dock=DockStyle.Fill;
        side.Controls.Add(contacts);contacts.BringToFront();contacts.Hide();
        headline.Font=navBold;headline.SetBounds(Px(15),Px(10),Px(155),Px(27));
        contacts.Controls.Add(headline);
        filterBox.SetBounds(Px(39),Px(54),Px(156),Px(26));
        filterBox.Font=nav;filterBox.BorderStyle=BorderStyle.None;
        contacts.Paint+=(s,e)=>{
            Round(e.Graphics,new Rectangle(Px(13),Px(47),contacts.Width-Px(27),Px(33)),Px(10),paper);
            using(var pen=new Pen(accent,Px(2))){
                e.Graphics.SmoothingMode=System.Drawing.Drawing2D.SmoothingMode.AntiAlias;
                e.Graphics.DrawEllipse(pen,Px(22),Px(57),Px(9),Px(9));
                e.Graphics.DrawLine(pen,Px(30),Px(65),Px(34),Px(69));
            }
        };
        filterBox.TextChanged+=delegate{RenderCards();};
        filterBox.KeyDown+=(s,e)=>{if(e.KeyCode==Keys.Enter&&sectionMode>=2){e.SuppressKeyPress=true;Manage(3);}};
        contacts.Controls.Add(filterBox);
        hint.SetBounds(Px(14),Px(79),Px(195),Px(28));hint.Font=new Font("Microsoft YaHei UI",9);contacts.Controls.Add(hint);
        cards.host=this;
        cards.ItemHeight=Px(54);cards.Cursor=Paper.SystemHand;
        cards.MouseClick+=(s,e)=>{if(cards.IndexFromPoint(e.Location)>=0)OpenCard();};
        cards.KeyDown+=(s,e)=>{if(e.KeyCode==Keys.Enter)OpenCard();};
        contacts.Controls.Add(cards);
        var refresh=ActionButton(contacts,"刷新",164,5,51,RefreshContacts);
        refresh.Font=new Font("Microsoft YaHei UI",9);
        var add=ActionButton(contacts,"＋ 添加好友",14,0,193,()=>{
            if(sectionMode==1){
                using(var f=new FolderBrowserDialog()){if(f.ShowDialog(this)==DialogResult.OK){folder=f.SelectedPath;RenderCards();}}
            }else Manage(sectionMode==2?3:2);
        },true);
        var requests=ActionButton(contacts,"好友申请",14,0,193,()=>Manage(2));
        Action resizeCards=()=>{
            refresh.Left=contacts.Width-Px(57);
            headline.Width=Math.Max(1,refresh.Left-headline.Left);
            filterBox.Width=Math.Max(1,contacts.Width-Px(65));
            hint.Width=add.Width=requests.Width=Math.Max(1,contacts.Width-Px(28));
            contacts.Invalidate();
            requests.Top=contacts.Height-Px(84);
            cards.SetBounds(Px(7),Px(106),Math.Max(1,contacts.Width-Px(7)),Math.Max(1,contacts.Height-Px(sectionMode==1?162:198)));
            add.Top=contacts.Height-Px(46);
        };
        contacts.Resize+=delegate{resizeCards();};
        contacts.VisibleChanged+=delegate{resizeCards();requests.Visible=sectionMode==2;add.Visible=sectionMode!=3;add.Text=sectionMode==1?"选择文件夹":"＋ 添加好友";};
        avatar.Overflow=ToolStripItemOverflow.Never;avatar.Alignment=ToolStripItemAlignment.Right;avatar.IsLink=false;avatar.AutoToolTip=false;
        avatar.ToolTipText="个人中心";avatar.Padding=new Padding(Px(9),0,Px(9),0);
        avatar.Click+=delegate{Manage(0);};bar.Items.Add(avatar);
        heartbeat.Tick+=delegate{if(self!=null&&!sending)RefreshContacts();};
        heartbeat.Start();FormClosed+=delegate{heartbeat.Dispose();tips.Dispose();};
    }
    void DockColors(){
        dock.BackColor=paper;
        contacts.BackColor=cards.BackColor=tint;
        filterBox.BackColor=paper;filterBox.ForeColor=ink;
        headline.ForeColor=avatar.ForeColor=accent;hint.ForeColor=ink;
        foreach(Control c in contacts.Controls)if(c is System.Windows.Forms.Button){
            bool primary=c.Width>Px(100);c.BackColor=primary?accent:tint;c.ForeColor=primary?paper:ink;
        }
        dock.Invalidate(true);cards.Invalidate();Badge();
    }
    void Badge(){
        avatar.Text=self==null?"◉  登录":"◉  "+self.nick.Replace("&","&&");
        account.Text=self==null?"登录 / 注册":"●  "+self.nick;
    }
    void Navigate(int i){
        if(i==5){Settings();return;}
        if(i>=2&&self==null){Manage(0);if(self==null)return;}
        bool show=!side.Visible||sectionMode!=i;
        sectionMode=i;contacts.Visible=false;
        side.Visible=show;
        outline.Visible=caption.Visible=i==0;
        contacts.Visible=i!=0;toggleSide.Checked=show&&i==0;
        filterBox.Clear();dock.Invalidate(true);
        if(!show||i==0){box.Focus();return;}
        headline.Text=menuNames[i];
        if(i==1&&folder==""&&path!="")folder=Path.GetDirectoryName(path);
        RenderCards();
        if(i>=2)RefreshContacts();
    }
    void Manage(int tab){
        query=filterBox.Text.Trim();
        OpenAccount(tab);
        revision++;contactsData=new Person[0];Badge();
        if(self==null&&sectionMode>=2)Navigate(0);

        if(self!=null)RefreshContacts();
        RenderCards();dock.Invalidate(true);
    }
    async void RefreshContacts(){
        if(sectionMode==1)RenderCards();
        if(fetching||self==null||sending)return;
        int version=revision;fetching=true;
        try{
            var r=await Request("list");
            if(IsDisposed||version!=revision)return;
            contactsData=r.people??new Person[0];Badge();
            if(self==null&&sectionMode>=2)Navigate(0);
            RenderCards();dock.Invalidate(true);
        }catch(Exception){if(!IsDisposed)hint.Text="连接失败，请刷新";}
        finally{fetching=false;}
    }
    void RenderCards(){
        if(sectionMode==0||!contacts.Visible)return;
        string key=filterBox.Text.Trim();
        cards.ResetList();
        try{
            if(sectionMode==1){
                hint.Text=folder==""?"请先选择笔记目录":"筛选当前目录中的笔记";
                if(folder!="")foreach(string f in Directory.EnumerateFiles(folder)){
                    string ext=Path.GetExtension(f).ToLowerInvariant();
                    if((ext==".md"||ext==".markdown"||ext==".txt")&&Path.GetFileName(f).IndexOf(key,StringComparison.OrdinalIgnoreCase)>=0)cards.Items.Add(f);
                }
            }else{
                string state="friend";
                foreach(var u in contactsData)if(u.state==state&&(u.nick.IndexOf(key,StringComparison.OrdinalIgnoreCase)>=0||u.id.ToString().Contains(key)))cards.Items.Add(u);
                hint.Text=sectionMode==2?"筛选好友 · 回车搜索新朋友":cards.Items.Count==0?"暂无好友":"选择好友开始聊天";
            }
            headline.Text=menuNames[sectionMode]+"  "+cards.Items.Count;
        }catch(Exception){hint.Text="目录不可用，请重新选择";}
        finally{cards.ScrollTo(0);}
    }
    void PaintCard(object sender,DrawItemEventArgs e){
        if(e.Index<0||e.Index>=cards.Items.Count)return;
        object value=cards.Items[e.Index];var u=value as Person;var r=e.Bounds;
        using(var bg=new SolidBrush(tint))e.Graphics.FillRectangle(bg,r);
        if(e.Index==cards.SelectedIndex)Round(e.Graphics,r,Px(9),Wash(14));
        string name=u==null?Path.GetFileName((string)value):u.nick;
        string detail=u==null?"本地笔记":u.state=="friend"?(u.online==1?"在线":"离线")+" · "+u.id:u.id.ToString();
        if(u!=null&&u.unread>0)detail="未读 "+u.unread+"  ·  "+detail;
        using(var brush=new SolidBrush(u==null?accent:u.online==1?Color.FromArgb(68,176,128):muted))
            e.Graphics.FillEllipse(brush,Px(10),r.Top+Px(21),Px(10),Px(10));
        var rect=new Rectangle(Px(30),r.Top+Px(4),r.Width-Px(34),Px(24));
        var flags=TextFormatFlags.VerticalCenter|TextFormatFlags.EndEllipsis|TextFormatFlags.NoPrefix|TextFormatFlags.SingleLine;
        int fullWidth=rect.Width;
        if(HasLevel(u)){
            int width=BadgeWidth(u.level);
            DrawFriendLevel(e.Graphics,u.level,new Rectangle(rect.Right-width-Px(6),r.Top+Px(7),width,Px(18)));
            rect.Width=Math.Max(0,fullWidth-width-Px(12));
        }
        TextRenderer.DrawText(e.Graphics,name,navBold,rect,ink,flags);
        rect.Width=fullWidth;
        rect.Y+=Px(21);TextRenderer.DrawText(e.Graphics,detail,nav,rect,accent,flags);
    }
    void OpenCard(){
        var file=cards.SelectedItem as string;
        if(file!=null){if(LeaveDoc())LoadDoc(file);return;}
        var u=cards.SelectedItem as Person;
        if(u==null)return;
        if(sectionMode==3){Conversation(u);RefreshContacts();return;}
        if(u.state!="friend"){Manage(2);return;}
        MessageBox.Show(this,u.nick+(HasLevel(u)?"   Lv."+u.level:"")+"   ·   "+u.id+"\n\n"+(u.bio==""?"暂无签名":u.bio),"好友资料");
    }
}
