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
        public int id {get;set;}
        public string login {get;set;}
        public string nick {get;set;}
        public string bio {get;set;}
        public int unread {get;set;} public int online {get;set;} public string state {get;set;}
    }
    public class Result {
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
        status.Controls.Add(account);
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
        try{return await Exchange(op,values);}finally{gate.Release();}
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
        if(result.expired||op=="logout"||result.token!=null)SaveLogin();
        account.Text=self==null?"登录 / 注册":"好友  ·  "+self.nick;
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
            SoftCorners(dialog,10);
            area=new Panel{Dock=DockStyle.Fill};
            notice=new Label{Dock=DockStyle.Bottom,Height=Px(38),ForeColor=accent,BackColor=tint,TextAlign=ContentAlignment.MiddleCenter,UseMnemonic=false};
            dialog.Controls.Add(area);dialog.Controls.Add(notice);
            dialog.FormClosing+=(s,e)=>e.Cancel=sending;
            if(tab!=3)query="";
            if(self==null)Auth(false);else Go(tab);
            dialog.ShowDialog(this);
        }
    }
    void ResetArea(){
        dialog.AcceptButton=null;
        while(area.Controls.Count>0)area.Controls[0].Dispose();
        notice.Text="";
    }
    async void Submit(string op,object data,Action<Result> next){
        if(sending)return;
        sending=true;area.Enabled=false;notice.Text="正在处理…";
        Result result=null;
        try{result=await Request(op,data);}
        catch(Exception){notice.Text=String.IsNullOrEmpty(endpoint)?"本机服务不可用，请检查 Node.js 26 和 Accounts.cjs":"无法连接共享服务，请检查地址、网络和证书";}
        finally{sending=false;area.Enabled=true;}
        if(result==null)return;
        if(result.expired)Auth(false);
        notice.Text=result.error??"";
        if(result.error==null)next(result);
    }
    void Auth(bool signup){
        ResetArea();
        dialog.ClientSize=new Size(Px(540),Px(signup?412:338));
        // 使用工具栏的点阵格式绘制小松树，随主题着色。
        var pine=new Panel();
        pine.SetBounds(Px(448),Px(22),Px(35),Px(35));
        var tree="....#..../...###.../..#####../...###.../..#####../.#######./..#####../.#######./#########/....+..../....+....".Split('/');
        pine.Paint+=(s,e)=>DrawSprite(e.Graphics,tree,pine.ClientRectangle,Px(2),accent,ink);
        area.Controls.Add(pine);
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
        ResetArea();
        dialog.ClientSize=new Size(Px(540),Px(450));
        string[] titles={"个人中心","我的好友","好友申请","搜索好友"};
        for(int j=0;j<4;j++){
            int i=j;
            ActionButton(area,titles[i],16+i*128,16,122,()=>Go(i),i==selected);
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
            LabelAt(row,u.nick+"  ·  "+u.id,10,5,293,true);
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
        if(!task.IsCompleted)throw new Exception("timeout");
        var r=task.GetAwaiter().GetResult();
        if((r.error!=null)!=fail)throw new Exception(op+" "+r.error);
        return r;
    }
    void SocialTest(){
        var a=new{login="alpha",password="testing_123",nick="小松"};
        var b=new{login="bravo",password="testing_234",nick="小林"};
        Call("list",null,true);
        Call("register",a);int first=self.id;
        Call("update",new{nick="松叶",bio="中文签名"});
        var oldToken=token;
        StopWorker();token=null;self=null;
        var restore=Restore();
        while(!restore.IsCompleted){Application.DoEvents();System.Threading.Thread.Sleep(10);}
        if(self==null||self.id!=first||oldToken!=token)throw new Exception("restore");
        Call("logout");
        if(File.Exists(Config("session.dat")))throw new Exception("credential");
        Call("register",a,true);
        Call("login",new{login="alpha",password="wrong123"},true);
        Call("register",b);int second=self.id;
        var from=new{id=first};var to=new{id=second};
        if(Call("search",new{term="松叶"}).people[0].bio!="中文签名")throw new Exception("search");
        Call("send",new{id=first,body="forbidden"},true);Call("invite",to,true);Call("invite",from);Call("invite",from,true);
        Call("accept",from,true);Call("cancel",from);Call("invite",from);
        Call("logout");Call("login",a);
        if(Call("list").people[0].state!="in")throw new Exception("incoming");
        Call("decline",to);Call("invite",to);
        Call("logout");Call("login",b);Call("accept",from);
        if(Call("list").people[0].state!="friend")throw new Exception("friend");
        Call("logout");StopWorker();Call("login",a);
        if(Call("list").people[0].state!="friend")throw new Exception("persist");
        using(var peer=new Pine()){
            peer.Call("login",b);
            if(peer.Call("list").people.Length!=1)throw new Exception("peer");
            Call("send",new{id=second,body="中文测试"});
            if(peer.Call("list").people[0].unread!=1)throw new Exception("unread");
            if(peer.Call("chat",new{id=first}).messages[0].body!="中文测试")throw new Exception("chat");
            peer.Call("send",new{id=first,body="收到"});
            if(Call("chat",new{id=second,after=1}).messages.Length!=1)throw new Exception("reply");
            var both=Call("list").people;
            if(both[0].online!=1)throw new Exception("presence");
            Show();Application.DoEvents();
            contactsData=both;Navigate(2);Application.DoEvents();
            if(cards.Items.Count!=1||!side.Visible)throw new Exception("dock");
            using(var bmp=new Bitmap(Width,Height)){
                DrawToBitmap(bmp,new Rectangle(0,0,Width,Height));
                bmp.Save("work/dock.png",System.Drawing.Imaging.ImageFormat.Png);
            }
            Navigate(0);Settings();Conversation(both[0]);
            Call("remove",to);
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
