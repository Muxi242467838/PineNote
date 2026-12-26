using System;
using System.Diagnostics;
using System.IO;
using System.Drawing;
using System.Text;
using System.Net.Http;
using System.Web.Script.Serialization;
using System.Threading.Tasks;
using System.Windows.Forms;

partial class Pine {
    // 登录凭证只存于进程内，不随笔记保存。
    public class Person {
        public int level {get;set;}
        public int id {get;set;}
        public string login {get;set;}
        public string nick {get;set;}
        public string bio {get;set;}
        public int unread {get;set;} public int online {get;set;} public string state {get;set;}
    }
    public class Result {
        public int? awards {get;set;}
        public int level {get;set;}
        public long? xp {get;set;}
        public string token {get;set;}
        public Person me {get;set;}
        public ChatLine[] messages {get;set;} public Person[] people {get;set;}
        public string error {get;set;}
        public bool expired {get;set;}
    }
    Process worker;
    string token,endpoint=Environment.GetEnvironmentVariable("PINE_SERVER");
    Person self;
    HttpClient http=new HttpClient(new HttpClientHandler{AllowAutoRedirect=false}){Timeout=TimeSpan.FromSeconds(15)};
    System.Windows.Forms.Button account=new System.Windows.Forms.Button();
    void InitAccount(){
        account.Dock=DockStyle.Left;
        account.Width=Px(185);
        account.FlatStyle=FlatStyle.Flat;
        account.FlatAppearance.BorderSize=0;
        account.Font=navBold;
        account.Text="登录 / 注册";
        account.Cursor=Paper.SystemHand;
        account.Click+=delegate{Manage(0);};
        statusBar.Controls.Add(account);
        FormClosed+=delegate{StopWorker();http.Dispose();};
    }
    void StopWorker(){
        if(worker==null)return;
        try{worker.StandardInput.Close();}catch(IOException){}
        worker.Dispose();worker=null;
    }
    System.Threading.SemaphoreSlim gate=new System.Threading.SemaphoreSlim(1,1);
    async Task<Result> Request(string op,object values=null){
        await gate.WaitAsync();
        try{
            if(op=="logout"&&!await SaveTyping())return new Result{error="经验尚未同步，请重试"};
            return await Exchange(op,values);
        }finally{gate.Release();}
    }
    async Task<Result> Exchange(string op,object values){
        var json=new JavaScriptSerializer();
        var data=json.Deserialize<System.Collections.Generic.Dictionary<string,object>>(json.Serialize(values??new object()));
        data["visible"]=opt.presence;data["op"]=op;data["token"]=token;
        string body=json.Serialize(data),raw;
        if(!String.IsNullOrEmpty(endpoint)){
            var uri=new Uri(endpoint);
            if(uri.Scheme!="https"&&!(uri.IsLoopback&&uri.Scheme=="http"))throw new InvalidOperationException();
            if(!String.IsNullOrEmpty(opt.pin)&&uri.Scheme=="https")raw=await SecurePost(uri,body);else using(var content=new StringContent(body,Encoding.UTF8,"application/json"))
            using(var response=await http.PostAsync(uri,content)){
                response.EnsureSuccessStatusCode();
                raw=await response.Content.ReadAsStringAsync();
            }
        }else{
            if(worker==null||worker.HasExited){
                StopWorker();
                string exe=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ProgramFiles),"nodejs","node.exe");
                var info=new ProcessStartInfo(exe,"\""+Path.Combine(Application.StartupPath,"Accounts.cjs")+"\""){
                    UseShellExecute=false,CreateNoWindow=true,RedirectStandardInput=true,RedirectStandardOutput=true,
                    StandardOutputEncoding=new UTF8Encoding(false)
                };
                worker=Process.Start(info);
            }
            byte[] bytes=Encoding.UTF8.GetBytes(body+"\n");
            await worker.StandardInput.BaseStream.WriteAsync(bytes,0,bytes.Length);
            await worker.StandardInput.BaseStream.FlushAsync();
            raw=await worker.StandardOutput.ReadLineAsync();
            if(raw==null)throw new IOException();
        }
        var result=json.Deserialize<Result>(raw);
        if(result.expired||op=="logout"){self=null;token=null;}
        if(result.token!=null)token=result.token;
        if(result.me!=null)self=result.me;
        if(self==null||result.token!=null||op=="profile")LoadGrowth(result.xp);
        if(self==null||result.token!=null||op=="profile")socialAwards=result.awards??0;
        else if(result.awards.HasValue)UpdateAwards(result.awards.Value);
        if(result.expired||op=="logout"||result.token!=null)SaveLogin();
        if(result.me!=null||result.expired||op=="logout")Badge();
        return result;
    }
    Form dialog;
    Panel area;
    Label notice;
    bool sending;
    string query="";
    System.Windows.Forms.Button ActionButton(Control owner,string text,int x,int y,int w,Action action,bool primary=false){
        var b=new System.Windows.Forms.Button{Text=text,FlatStyle=FlatStyle.Flat,Cursor=Paper.SystemHand,
            BackColor=primary?accent:tint,ForeColor=primary?paper:ink};
        b.FlatAppearance.BorderSize=0;
        b.SetBounds(Px(x),Px(y),Px(w),Px(32));
        SoftCorners(b,8);
        b.Click+=delegate{if(!sending)action();};owner.Controls.Add(b);return b;
    }
    void LabelAt(Control owner,string text,int x,int y,int w,bool bold=false){
        var label=new Label{Text=text,Font=bold?navBold:nav,ForeColor=bold?accent:ink,TextAlign=ContentAlignment.MiddleLeft,AutoEllipsis=true,UseMnemonic=false};
        label.SetBounds(Px(x),Px(y),Px(w),Px(26));owner.Controls.Add(label);
    }
    // 外框负责主题描边，原生文本框继续处理输入法、选择和密码遮挡。
    void InputFrame(Control owner,TextBox t,int x,int y,int width,int height){
        var frame=new Panel();
        frame.SetBounds(Px(x),Px(y),Px(width),Px(height));
        owner.Controls.Add(frame);
        t.BorderStyle=BorderStyle.None;
        t.BackColor=tint;
        t.ForeColor=ink;
        frame.Controls.Add(t);
        int pad=Px(10);
        t.SetBounds(pad,t.Multiline?Px(6):(frame.Height-t.PreferredHeight)/2,frame.Width-2*pad,frame.Height-Px(12));
        frame.Paint+=(s,e)=>{
            var r=frame.ClientRectangle;
            Round(e.Graphics,r,Px(8),t.Focused?accent:Wash(32));
            r.Inflate(-Px(1),-Px(1));
            Round(e.Graphics,r,Px(7),tint);
        };
        frame.Click+=delegate{t.Focus();};
        t.GotFocus+=delegate{frame.Invalidate();};
        t.LostFocus+=delegate{frame.Invalidate();};
    }
    TextBox Field(string title,int y,string value,int max,bool secret=false){
        LabelAt(area,title,48,y,435);
        var t=new TextBox{Text=value,MaxLength=max,UseSystemPasswordChar=secret,AccessibleName=title};
        InputFrame(area,t,48,y+30,435,34);
        return t;
    }
    void OpenAccount(int tab){
        using(dialog=new Form{Text="PineNote  ·  "+(String.IsNullOrEmpty(endpoint)?"本机账号":"共享账号"),Icon=Icon,BackColor=paper,ForeColor=ink,
            Font=nav,AutoScaleMode=AutoScaleMode.None,StartPosition=FormStartPosition.CenterParent,FormBorderStyle=FormBorderStyle.FixedDialog,
            MaximizeBox=false,MinimizeBox=false,ClientSize=new Size(Px(540),Px(450))}){
            var body=ThemeFrame(dialog);
            accountTabs=null;
            area=new Panel{Dock=DockStyle.Fill};
            notice=new Label{Dock=DockStyle.Bottom,Height=Px(38),ForeColor=accent,BackColor=tint,TextAlign=ContentAlignment.MiddleCenter,UseMnemonic=false};
            body.Controls.Add(area);body.Controls.Add(notice);
            dialog.FormClosing+=(s,e)=>e.Cancel=sending;
            if(tab!=3)query="";
            if(self==null)Auth(false);else Go(tab);
            dialog.ShowDialog(this);
        }
    }
    System.Windows.Forms.Button[] accountTabs;
    void ResetArea(bool keepTabs=false){
        dialog.AcceptButton=null;
        if(!keepTabs)accountTabs=null;
        area.SuspendLayout();
        try{
            for(int i=area.Controls.Count-1;i>=0;i--){
                var button=area.Controls[i] as System.Windows.Forms.Button;
                if(button!=null&&accountTabs!=null&&Array.IndexOf(accountTabs,button)>=0)continue;
                area.Controls[i].Dispose();
            }
            notice.Text="";
        }finally{area.ResumeLayout();}
    }
    async void Submit(string op,object data,Action<Result> next){
        if(sending)return;
        // 读取列表时保留当前画面，按钮已有 sending 防重入。
        bool loading=op=="list";
        sending=true;
        if(!loading)area.Enabled=false;
        notice.Text="正在处理…";
        Result result=null;
        try{result=await Request(op,data);}
        catch(Exception){notice.Text=String.IsNullOrEmpty(endpoint)?"本机服务不可用，请检查 Node.js 26 和 Accounts.cjs":"无法连接共享服务，请检查地址、网络和证书";}
        finally{sending=false;if(!loading)area.Enabled=true;}
        if(result==null)return;
        if(result.expired)Auth(false);
        notice.Text=result.error??"";
        if(result.error==null)next(result);
    }
    void Auth(bool signup){
        ResetArea();
        dialog.Height+=Px(signup?412:338)-area.Parent.Height;
        ActionButton(area,"登录",48,24,104,()=>Auth(false),!signup);
        ActionButton(area,"注册",158,24,104,()=>Auth(true),signup);
        var login=Field("账号    3–32 位，字母开头，可含数字和下划线",74,"",32);
        var password=Field("密码    8–128 位",148,"",128,true);
        var nick=signup?Field("公开昵称    最多 20 字",222,"",20):null;
        dialog.AcceptButton=ActionButton(area,signup?"注册并登录":"登录 PineNote",48,signup?312:238,435,()=>{
            Submit(signup?"register":"login",new{login=login.Text,password=password.Text,nick=signup?nick.Text:""},r=>Profile());
        },true);
        notice.Text=String.IsNullOrEmpty(endpoint)?"本机模式 · 仅同一 Windows 用户下的PineNote账号可互相添加":"共享服务 · "+endpoint;
    }
    void Tabs(int selected){
        ResetArea(true);
        if(area.Parent.Height!=Px(450))dialog.Height+=Px(450)-area.Parent.Height;
        string[] titles={"个人中心","我的好友","好友申请","搜索好友","成就"};
        if(accountTabs==null)accountTabs=new System.Windows.Forms.Button[titles.Length];
        for(int j=0;j<titles.Length;j++){
            int i=j;
            if(accountTabs[i]==null)accountTabs[i]=ActionButton(area,titles[i],13+i*104,16,98,()=>Go(i),i==selected);
            accountTabs[i].BackColor=i==selected?accent:tint;
            accountTabs[i].ForeColor=i==selected?paper:ink;
        }
    }
    void Profile(){
        Tabs(0);
        LabelAt(area,"PineNote ID "+self.id+"     账号 "+self.login,48,72,435,true);
        var nick=Field("昵称",114,self.nick,20);
        var bio=Field("个人签名    对搜索用户可见",196,self.bio,100);
        ActionButton(area,"退出登录",48,310,130,()=>Submit("logout",null,r=>Auth(false)));
        dialog.AcceptButton=ActionButton(area,"保存资料",338,310,145,()=>Submit("update",new{nick=nick.Text,bio=bio.Text},r=>{Profile();notice.Text="资料已保存";}),true);
        notice.Text="将PineNote ID告诉朋友，或用昵称搜索好友";
    }
    void Go(int tab){
        if(tab==4){ShowGrowth();return;}
        if(tab==0){Profile();return;}
        if(tab==3){Search(null);return;}
        Submit("list",null,r=>{Tabs(tab);LabelAt(area,tab==1?"双向好友":"收到和发出的申请",20,60,340,true);
            ActionButton(area,"刷新",427,58,90,()=>Go(tab));People(r.people,tab);});
    }
    void Search(Person[] people){
        Tabs(3);
        var t=new TextBox{Text=query,MaxLength=32,BackColor=tint,ForeColor=ink};
        InputFrame(area,t,20,60,385,32);
        dialog.AcceptButton=ActionButton(area,"搜索",418,60,100,()=>{
            query=t.Text.Trim();Submit("search",new{term=query},r=>Search(r.people));
        },true);
        t.Focus();
        if(people!=null)People(people,3);else notice.Text="输入PineNote ID或昵称，按回车搜索";
    }
    void People(Person[] people,int tab){
        var list=new Panel{AutoScroll=true};
        list.SetBounds(Px(15),Px(103),Px(510),Px(300));area.Controls.Add(list);
        int n=0;
        foreach(var person in people){
            Person u=person;
            if(tab!=3 && (tab==1)!=(u.state=="friend"))continue;
            var row=new Panel{BackColor=n%2==0?tint:paper};
            row.SetBounds(0,Px(n++*72),Px(480),Px(68));list.Controls.Add(row);
            int offset=0;
            if(HasLevel(u)){
                offset=BadgeWidth(u.level)+Px(7);
                row.Paint+=(s,e)=>DrawFriendLevel(e.Graphics,u.level,new Rectangle(Px(10),Px(9),BadgeWidth(u.level),Px(18)));
            }
            int inset=(int)Math.Ceiling(offset/scale);
            LabelAt(row,u.nick+"  ·  "+u.id,10+inset,5,293-inset,true);
            LabelAt(row,u.bio==""?"暂无签名":u.bio,10,34,293);
            Action<string> change=op=>Submit(op,new{id=u.id},r=>{
                if(tab==3)Submit("search",new{term=query},v=>Search(v.people));else Go(tab);
            });
            if(u.state=="in"){
                ActionButton(row,"同意",308,17,78,()=>change("accept"),true);
                ActionButton(row,"拒绝",390,17,78,()=>change("decline"));
            }else if(u.state=="out")ActionButton(row,"已发出 · 撤回",338,17,130,()=>change("cancel"));
            else if(u.state=="friend"){
                if(tab==3)LabelAt(row,"已是好友",375,17,100,true);
                else ActionButton(row,"删除好友",354,17,114,()=>{
                    if(MessageBox.Show(dialog,"解除与 "+u.nick+" 的好友关系？","删除好友",MessageBoxButtons.YesNo)==DialogResult.Yes)change("remove");
                });
            }else ActionButton(row,"添加好友",354,17,114,()=>change("invite"),true);
        }
        notice.Text=n==0?(tab==3?"未找到其他用户":tab==1?"还没有好友，试试搜索好友":"暂无好友申请"):n+" 条记录";
    }
#if TEST
    Result Call(string op,object args=null,bool fail=false){
        var task=Request(op,args);
        var until=DateTime.UtcNow.AddSeconds(15);
        while(!task.IsCompleted&&DateTime.UtcNow<until){Application.DoEvents();System.Threading.Thread.Sleep(10);}
        if(!task.IsCompleted)throw new Exception("timeout "+op+" gate="+gate.CurrentCount+" state="+socialAwards+" rain="+(celebration!=null));
        var r=task.GetAwaiter().GetResult();
        if((r.error!=null)!=fail)throw new Exception(op+" "+r.error);
        return r;
    }
    void SocialTest(){
        var a=new{login="alpha",password="testing_123",nick="小松"};
        var b=new{login="bravo",password="testing_234",nick="小林"};
        Call("list",null,true);
        Call("register",a);int first=self.id;
        Show();Application.DoEvents();
        SetDoc("","");box.Focus();
        if(levelEntry.Parent==status||levelEntry.Bounds.IntersectsWith(status.Bounds)&&levelEntry.Visible)
            throw new Exception("status overlap");
        int invalidations=0;
        InvalidateEventHandler countPaint=(sender,args)=>invalidations++;
        levelEntry.Invalidated+=countPaint;
        status.Text="测试字数刷新";
        status.Refresh();
        levelEntry.Invalidated-=countPaint;
        if(invalidations!=0)throw new Exception("status repainted level");
        Console.WriteLine("LEVEL PAINT ISOLATION PASS");
        box.SelectedText="批量插入不计分";
        CaptionMessage(box.Handle,0x102,(IntPtr)32,IntPtr.Zero);
        if(xp!=0)throw new Exception("non-typing input");
        for(int n=0;n<138;n++)CaptionMessage(box.Handle,0x102,(IntPtr)(n%2==0?'松':'a'),IntPtr.Zero);
        if(xp!=138||Level!=1)throw new Exception("typing XP "+xp);
        if(celebration==null||String.Join(",",celebration.PendingTitles())!="落笔,百字成篇")
            throw new Exception("achievement milestones");
        celebration.Close();
        long original=xp;
        int last=goals.Length-1;
        xp=999;
        if(Level!=1||LevelProgress!=999)throw new Exception("before level");
        int beforeTyping=typedTotal;
        box.typed(1);
        typedTotal=beforeTyping;
        if(Level!=2||LevelProgress!=0||celebration==null)throw new Exception("level up");
        var rain=celebration;
        if(String.Join(",",rain.PendingTitles())!="LV2,千字初成")throw new Exception("achievement order");
        var wait=System.Diagnostics.Stopwatch.StartNew();
        while(celebration!=null&&wait.ElapsedMilliseconds<5500){
            Application.DoEvents();
            if(Form.ActiveForm==rain)throw new Exception("level animation focus");
            System.Threading.Thread.Sleep(10);
        }
        if(celebration!=null||!rain.IsDisposed)throw new Exception("level animation cleanup");
        Console.WriteLine("LEVEL RAIN + ACHIEVEMENTS PASS");
        xp=9997999;
        if(Level!=9998||LevelProgress!=999||MedalDetail(last)!="未知")throw new Exception("hidden summit");
        foreach(long total in new long[]{9998000,9999001,10000000000L}){
            xp=total;
            if(Level!=9999||LevelProgress!=1000||!MedalDetail(last).StartsWith("已解锁"))throw new Exception("summit cap");
        }
        xp=original;
        Console.WriteLine("LEVEL CAP PASS");
        BeginInvoke(new Action(delegate{
            using(var bmp=new Bitmap(dialog.Width,dialog.Height)){
                dialog.DrawToBitmap(bmp,new Rectangle(Point.Empty,dialog.Size));
                bmp.Save("work/growth.png",System.Drawing.Imaging.ImageFormat.Png);
                var anchor=accountTabs[0];
                for(int pass=0;pass<3;pass++){
                    Profile();
                    Tabs(1);
                    Tabs(2);
                    Search(null);
                    ShowGrowth(0);
                }
                if(anchor.IsDisposed||anchor!=accountTabs[0])throw new Exception("account tab recreated");
                using(var strip=new Bitmap(levelEntry.Width,levelEntry.Height)){
                    levelEntry.DrawToBitmap(strip,levelEntry.ClientRectangle);
                    strip.Save("work/level.png",System.Drawing.Imaging.ImageFormat.Png);
                    // 验证四位等级、同步标记和满级点阵，再恢复测试账号的真实进度。
                    try{
                        foreach(long sample in new long[]{9997999,9998000}){
                            xp=sample;
                            failedGrowth=sample<Summit;
                            levelEntry.DrawToBitmap(strip,levelEntry.ClientRectangle);
                        }
                    }finally{xp=original;failedGrowth=false;RefreshLevel();}
                }
                Console.WriteLine("ACCOUNT TABS PASS");
                ShowGrowth(1);
                dialog.DrawToBitmap(bmp,new Rectangle(Point.Empty,dialog.Size));
                bmp.Save("work/advanced.png",System.Drawing.Imaging.ImageFormat.Png);
                ShowGrowth(2);
                dialog.DrawToBitmap(bmp,new Rectangle(Point.Empty,dialog.Size));
                bmp.Save("work/social-awards.png",System.Drawing.Imaging.ImageFormat.Png);
            }
            dialog.Close();
        }));
        OpenAccount(4);
        var syncGrowth=FlushGrowth();
        while(!syncGrowth.IsCompleted){Application.DoEvents();System.Threading.Thread.Sleep(10);}
        if(!syncGrowth.Result)throw new Exception("growth sync");
        SetDoc("",demo);
        Call("update",new{nick="松叶",bio="中文签名"});
        var oldToken=token;
        StopWorker();token=null;self=null;
        var restore=Restore();
        while(!restore.IsCompleted){Application.DoEvents();System.Threading.Thread.Sleep(10);}
        if(self==null||self.id!=first||oldToken!=token)throw new Exception("restore");
        if(xp!=138||celebration!=null)throw new Exception("restore XP");
        Call("logout");
        if(File.Exists(Config("session.dat")))throw new Exception("credential");
        Call("register",a,true);
        Call("login",new{login="alpha",password="wrong123"},true);
        Call("register",b);int second=self.id;
        if(xp!=0)throw new Exception("account XP isolation");
        var from=new{id=first};var to=new{id=second};
        if(Call("search",new{term="松叶"}).people[0].bio!="中文签名")throw new Exception("search");
        Call("send",new{id=first,body="forbidden"},true);Call("invite",to,true);Call("invite",from);Call("invite",from,true);
        Call("accept",from,true);Call("cancel",from);Call("invite",from);
        Call("logout");Call("login",a);
        if(xp!=138)throw new Exception("login XP");
        Console.WriteLine("GROWTH PASS");
        if(Call("list").people[0].state!="in")throw new Exception("incoming");
        Call("decline",to);Call("invite",to);
        Call("logout");Call("login",b);Call("accept",from);
        if(socialAwards!=1)throw new Exception("first friend");
        if(Call("list").people[0].state!="friend")throw new Exception("friend");
        Call("logout");StopWorker();Call("login",a);
        if(Call("list").people[0].state!="friend")throw new Exception("persist");
        using(var peer=new Pine()){
            peer.Call("login",b);
            var friendRun=new{runId=Guid.NewGuid().ToString("N"),typed=9998000};
            peer.Call("typing",friendRun);
            if(peer.Call("list").people.Length!=1)throw new Exception("peer");
            Call("send",new{id=second,body="中文测试"});
            if(socialAwards!=3)throw new Exception("first chat");
            if(peer.Call("list").people[0].unread!=1)throw new Exception("unread");
            if(peer.Call("chat",new{id=first}).messages[0].body!="中文测试")throw new Exception("chat");
            peer.Call("send",new{id=first,body="收到"});
            if(Call("chat",new{id=second,after=1}).messages.Length!=1)throw new Exception("reply");
            var both=Call("list").people;
            if(!HasLevel(both[0])||both[0].level!=MaxLevel)throw new Exception("friend level");
            if(both[0].online!=1)throw new Exception("presence");
            Show();Application.DoEvents();
            contactsData=both;Navigate(2);Application.DoEvents();
            if(cards.Items.Count!=1||!side.Visible)throw new Exception("dock");
            using(var bmp=new Bitmap(Width,Height)){
                DrawToBitmap(bmp,new Rectangle(0,0,Width,Height));
                bmp.Save("work/dock.png",System.Drawing.Imaging.ImageFormat.Png);
            }
            Navigate(0);
            int left=editorPage.Left;
            foreach(int tab in new[]{1,2,3,0}){
                Navigate(tab);
                if(!side.Visible||side.Width!=Px(221)||editorPage.Left!=left)throw new Exception("sidebar "+tab);
            }
            Console.WriteLine("FIXED SIDEBARS PASS");
            Settings();
            both[0].level=1;
            Conversation(both[0]);
            if(both[0].level!=MaxLevel)throw new Exception("chat level refresh");
            Console.WriteLine("FRIEND LEVEL PASS");
            Call("remove",to);
            if(socialAwards!=3)throw new Exception("keep achievements");
            if(peer.Call("list").people.Length!=0)throw new Exception("sync");
            peer.StopWorker();peer.http.Dispose();
        }
        Call("logout");Call("login",b);
        if(Call("list").people.Length!=0)throw new Exception("remove");
        Show();Application.DoEvents();
        if(!account.Visible||account.Width<100)throw new Exception("entry");
        BeginInvoke(new Action(delegate{
            using(var bmp=new Bitmap(dialog.Width,dialog.Height)){
                dialog.DrawToBitmap(bmp,new Rectangle(Point.Empty,dialog.Size));
                bmp.Save("work/profile.png",System.Drawing.Imaging.ImageFormat.Png);
            }
            dialog.Close();
        }));
        account.PerformClick();
        Call("logout");StopWorker();Console.WriteLine("SOCIAL PASS");
    }
#endif
}
