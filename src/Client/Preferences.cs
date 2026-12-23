using System;
using System.Windows.Forms;
using System.Drawing;
using System.IO;
using System.Net;
using System.Security.Cryptography;
using System.Text;
using System.Threading.Tasks;
using System.Web.Script.Serialization;
partial class Pine {
    public class Options{
        public int margin=32;public bool remember=true,alerts=true,presence=true,literal=false,fast=true;
        public string address="",pin="";
        public string[] keys={"S","Shift+S","O","N","B","I"};
    }
    Options opt=new Options();
    string[] commands={"保存","另存为","打开","新建","加粗","斜体"};
    string Config(string name){
#if TEST
        return Path.Combine(Environment.GetEnvironmentVariable("PINE_DATA"),name);
#else
        return Path.Combine(Path.GetDirectoryName(pref),name);
#endif
    }
    void ReadOptions(){
        try{opt=new JavaScriptSerializer().Deserialize<Options>(File.ReadAllText(Config("preferences.json")))??new Options();}
        catch(Exception){opt=new Options();}
        if(String.IsNullOrEmpty(endpoint))endpoint=opt.address;
#if TEST
        opt.pin=Environment.GetEnvironmentVariable("PINE_PIN")??"";
#endif
        SetKeys();
    }
    Keys[] defaults={Keys.S,Keys.Shift|Keys.S,Keys.O,Keys.N,Keys.B,Keys.I};
    Keys[] assigned=new Keys[6];
    void SetKeys(){
        var convert=new KeysConverter();
        for(int i=0;i<6;i++){
            assigned[i]=Keys.Control|(Keys)convert.ConvertFromString(opt.keys[i]);
            foreach(ToolStripItem item in bar.Items)if(item.AccessibleName==commands[i])item.ToolTipText=commands[i]+"  Ctrl+"+opt.keys[i];
        }
    }
    void SaveLogin(){
        try{
            string f=Config("session.dat");
            if(!opt.remember||token==null){if(File.Exists(f))File.Delete(f);return;}
            Directory.CreateDirectory(Path.GetDirectoryName(f));
            File.WriteAllBytes(f,ProtectedData.Protect(Encoding.UTF8.GetBytes(token),Encoding.UTF8.GetBytes((endpoint??"")+"|"+opt.pin),DataProtectionScope.CurrentUser));
        }catch(Exception){status.Text="登录信息未能写入本机";}
    }
    async Task Restore(){
        if(!opt.remember||!File.Exists(Config("session.dat")))return;
        try{
            token=Encoding.UTF8.GetString(ProtectedData.Unprotect(File.ReadAllBytes(Config("session.dat")),Encoding.UTF8.GetBytes((endpoint??"")+"|"+opt.pin),DataProtectionScope.CurrentUser));
            await Request("profile");
            if(!IsDisposed){Badge();if(self!=null)RefreshContacts();}
        }catch(Exception){status.Text="自动登录失败，请检查服务地址";}
    }
    async Task<string> SecurePost(Uri uri,string body){
        var req=(HttpWebRequest)WebRequest.Create(uri);
        req.AllowAutoRedirect=false;req.Method="POST";req.ContentType="application/json";req.Proxy=null;
        req.KeepAlive=false;
        string expected=opt.pin;
        req.ServerCertificateValidationCallback=(sender,cert,chain,errors)=>{
            if(cert==null)return false;
            using(var sha=SHA256.Create())return BitConverter.ToString(sha.ComputeHash(cert.GetRawCertData())).Replace("-","")==expected;
        };
        using(var cancel=new System.Threading.CancellationTokenSource(15000))
        using(cancel.Token.Register(req.Abort)){
            var bytes=Encoding.UTF8.GetBytes(body);
            using(var stream=await req.GetRequestStreamAsync())await stream.WriteAsync(bytes,0,bytes.Length);
            using(var response=await req.GetResponseAsync())
            using(var reader=new StreamReader(response.GetResponseStream()))return await reader.ReadToEndAsync();
        }
    }
    Panel editorPage;
    void LayoutEditor(){
        // 左右以滚动条以外的可用区域为基准，窄窗保留最小正文宽度。
        int desired=Px(Math.Max(0,Math.Min(500,opt.margin)));
        int limit=Math.Max(0,(editorPage.ClientSize.Width-SystemInformation.VerticalScrollBarWidth-Px(220))/2);
        int inset=Math.Min(desired,limit);
        editorPage.Padding=new Padding(inset,Px(12),inset,Px(6));
    }
    void Settings(){
        using(var form=new Form{Text="PineNote设置",Icon=Icon,StartPosition=FormStartPosition.CenterParent,BackColor=paper,ForeColor=ink,Font=nav,AutoScaleMode=AutoScaleMode.None,ClientSize=new Size(Px(668),Px(410)),MaximizeBox=false,MinimizeBox=false,FormBorderStyle=FormBorderStyle.FixedDialog}){
            var menu=new Panel{Dock=DockStyle.Left,Width=Px(154),BackColor=tint};
            form.Controls.Add(menu);
            LabelAt(menu,"PineNote设置",20,18,112,true);
            string[] titles={"主题与编辑","好友与账号","快捷键","局域网"};
            string[] icons={"..#####../.#.....#./#..#.#..#/#.......#/#.#...##./#....#.../.#.#..#../..####...",glyphs[2],"#########/#.......#/#.#.#.#.#/#.......#/#.#.#.#.#/#.......#/#.#####.#/#########","..#####../..#...#../..#####../....#..../.#######./.#.....#./###...###/#.#...#.#/###...###"};
            Panel[] pages=new Panel[4];
            int selected=0;
            Action<int> select=n=>{
                selected=n;
                for(int i=0;i<4;i++)pages[i].Visible=n==i;
                menu.Invalidate(true);
            };
            for(int j=0;j<4;j++){
                int index=j;
                var page=new Panel{Visible=false};page.SetBounds(Px(164),Px(6),Px(500),Px(336));
                form.Controls.Add(page);pages[j]=page;
                LabelAt(page,titles[j],20,15,430,true);
                var entry=new System.Windows.Forms.Button{FlatStyle=FlatStyle.Flat,Cursor=Paper.SystemHand,AccessibleName=titles[j],TabStop=true};
                entry.FlatAppearance.BorderSize=0;
                entry.SetBounds(Px(9),Px(62+j*48),Px(136),Px(41));
                entry.Paint+=(s,e)=>{
                    bool on=index==selected;
                    e.Graphics.Clear(tint);
                    if(on||entry.ClientRectangle.Contains(entry.PointToClient(Cursor.Position)))
                        Round(e.Graphics,entry.ClientRectangle,Px(9),Wash(on?20:9));
                    var grid=icons[index].Split('/');
                    int unit=Math.Max(1,(int)Math.Round(scale*1.8));
                    using(var pen=new SolidBrush(on?accent:ink)){
                        for(int y=0;y<grid.Length;y++)for(int x=0;x<grid[y].Length;x++)
                            if(grid[y][x]=='#')e.Graphics.FillRectangle(pen,Px(12)+x*unit,(entry.Height-grid.Length*unit)/2+y*unit,unit,unit);
                    }
                    TextRenderer.DrawText(e.Graphics,titles[index],on?navBold:nav,new Rectangle(Px(40),0,Px(96),entry.Height),on?accent:ink,TextFormatFlags.VerticalCenter|TextFormatFlags.SingleLine);
                };
                entry.Click+=delegate{select(index);};menu.Controls.Add(entry);
            }
            var general=pages[0];var friends=pages[1];var shortcuts=pages[2];var network=pages[3];
            LabelAt(general,"界面主题",20,65,135);
            var colors=new ComboBox{DropDownStyle=ComboBoxStyle.DropDownList};
            colors.Items.AddRange(names);colors.SelectedIndex=palette;colors.SetBounds(Px(184),Px(65),Px(272),Px(30));general.Controls.Add(colors);
            LabelAt(general,"左右边距（每侧）",20,120,158);
            var margin=new NumericUpDown{Minimum=0,Maximum=500,Value=Math.Max(0,Math.Min(500,opt.margin)),Increment=4};
            margin.SetBounds(Px(184),Px(120),Px(120),Px(30));general.Controls.Add(margin);
            LabelAt(general,"px    0 – 500",316,120,148);
            LabelAt(general,"两侧使用同一数值，窗口过窄时自动缩小。",20,161,453);
            Func<Panel,string,int,bool,CheckBox> check=(page,text,y,value)=>{
                var c=new CheckBox{Text=text,Checked=value};c.SetBounds(Px(20),Px(y),Px(455),Px(31));page.Controls.Add(c);return c;
            };
            var fast=check(general,"大文件自动使用轻量源码模式",217,opt.fast);
            var literal=check(general,"保留格式符，不折叠图片和表格",260,opt.literal);
            LabelAt(friends,self==null?"尚未登录":self.nick+"   ·   PineNote ID "+self.id,20,62,450,true);
            var remember=check(friends,"在此设备自动登录",105,opt.remember);
            var alerts=check(friends,"在导航栏显示申请和消息红点",153,opt.alerts);
            var presence=check(friends,"向好友显示在线状态",201,opt.presence);
            LabelAt(friends,"关闭在线状态后，本设备不再更新在线时间。",20,254,455);
            LabelAt(friends,"自动登录仅保存加密令牌，退出账号后清除。",20,287,455);
            LabelAt(shortcuts,"以下快捷键均以 Ctrl 开头，请选择后续按键。",20,60,450);
            var combos=new ComboBox[6];
            for(int i=0;i<6;i++){
                int x=20+229*(i%2),y=115+(i/2)*50;
                LabelAt(shortcuts,commands[i],x,y,74);
                var c=new ComboBox{DropDownStyle=ComboBoxStyle.DropDownList};
                foreach(string prefix in new[]{"","Shift+"})foreach(char key in "BDEFGHIJKLMNOPQRSTUW")c.Items.Add(prefix+key);
                c.SelectedItem=opt.keys[i];c.SetBounds(Px(x+76),Px(y),Px(132),Px(29));shortcuts.Controls.Add(c);combos[i]=c;
            }
            ActionButton(shortcuts,"恢复默认快捷键",20,275,150,()=>{var d=new Options();for(int i=0;i<6;i++)combos[i].SelectedItem=d.keys[i];});
            LabelAt(network,"共享服务地址",20,60,440);
            var addr=new TextBox{Text=endpoint??"",ReadOnly=self!=null};
            addr.SetBounds(Px(20),Px(93),Px(448),Px(30));network.Controls.Add(addr);
            LabelAt(network,"服务器证书指纹（SHA-256）",20,145,449);
            var pin=new TextBox{Text=opt.pin,ReadOnly=self!=null,Multiline=true};
            pin.SetBounds(Px(20),Px(179),Px(448),Px(59));network.Controls.Add(pin);
            LabelAt(network,self==null?"地址留空使用本机，共享地址需以 /pine 结尾。":"请先退出账号，再切换服务器。",20,260,454);
            LabelAt(network,"使用可信公共 HTTPS 证书时，指纹可留空。",20,292,454);
            select(0);
            ActionButton(form,"取消",421,358,96,()=>form.Close());
            ActionButton(form,"保存设置",529,358,111,()=>{

                string[] keys=Array.ConvertAll(combos,c=>c.Text);
                if(new System.Collections.Generic.HashSet<string>(keys).Count!=6||Array.IndexOf(keys,"")>=0){MessageBox.Show("快捷键不能重复或为空");return;}
                Uri url;
                string address=addr.Text.Trim(),finger=pin.Text.Trim().Replace(":","").Replace(" ","").ToUpperInvariant();
                if(address!=""&&(!Uri.TryCreate(address,UriKind.Absolute,out url)||url.Scheme!="https"||url.UserInfo!=""||url.AbsolutePath!="/pine")){
                    MessageBox.Show("请填写 https://主机:18765/pine 或留空");return;}
                if(finger!=""&&!System.Text.RegularExpressions.Regex.IsMatch(finger,"^[A-F0-9]{64}$")){MessageBox.Show("指纹应为 64 位十六进制");return;}
                var next=new Options{literal=literal.Checked,remember=remember.Checked,margin=(int)margin.Value,fast=fast.Checked,alerts=alerts.Checked,presence=presence.Checked,address=address,pin=finger,keys=keys};
                try{
                    Directory.CreateDirectory(Path.GetDirectoryName(Config("preferences.json")));
                    File.WriteAllText(Config("preferences.json"),new JavaScriptSerializer().Serialize(next));
                    File.WriteAllText(pref,names[colors.SelectedIndex]);
                }catch(IOException){MessageBox.Show("无法保存设置");return;}
                if(endpoint!=address||opt.pin!=finger)token=null;
                opt=next;endpoint=address;palette=colors.SelectedIndex;SetKeys();SaveLogin();LayoutEditor();
                if(quick){plain=quick=opt.fast;source.Checked=plain;}
                Theme();if(self!=null)RefreshContacts();form.Close();
            },true);
#if TEST
            form.Shown+=delegate{
                using(var bmp=new Bitmap(form.Width,form.Height)){
                    form.DrawToBitmap(bmp,new Rectangle(Point.Empty,form.Size));
                    bmp.Save("work/settings.png",System.Drawing.Imaging.ImageFormat.Png);
                }
                for(int i=0;i<4;i++){
                    ((System.Windows.Forms.Button)menu.Controls[i+1]).PerformClick();
                    if(!pages[i].Visible)throw new Exception("settings page");
                }
                form.Close();
            };
#endif
            form.ShowDialog(this);
        }
    }
}
