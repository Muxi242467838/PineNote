using System;
using System.Drawing;
using System.Windows.Forms;
using System.Threading.Tasks;
partial class Pine{
    public class ChatLine{
        public long seq {get;set;}
        public int sender {get;set;}
        public string body {get;set;}
        public long stamp {get;set;}
    }
    void Conversation(Person peer){
        int owner=self.id;
        using(var view=new Form{Text="PineNote消息 · "+peer.nick+"  "+peer.id,Icon=Icon,StartPosition=FormStartPosition.CenterParent,Size=new Size(Px(530),Px(530)),MinimumSize=new Size(Px(340),Px(320)),Font=nav,BackColor=paper,Padding=new Padding(Px(14))})
        using(var poll=new Timer{Interval=1500}){
            var log=new RichTextBox{ReadOnly=true,BackColor=paper,ForeColor=ink,Dock=DockStyle.Fill,BorderStyle=BorderStyle.None,DetectUrls=false};
            var footer=new Panel{Dock=DockStyle.Bottom,Height=Px(68)};
            var input=new TextBox{MaxLength=1000,BackColor=tint,ForeColor=ink};
            var info=new Label{Dock=DockStyle.Top,Height=Px(27),ForeColor=accent,Text="正在读取消息…"};
            var send=new System.Windows.Forms.Button{Text="发送",BackColor=accent,ForeColor=paper,FlatStyle=FlatStyle.Flat};
            send.FlatAppearance.BorderSize=0;
            SoftCorners(send,8);
            footer.Controls.AddRange(new Control[]{info,input,send});
            footer.Resize+=delegate{input.SetBounds(0,Px(32),footer.Width-Px(90),Px(32));send.SetBounds(footer.Width-Px(80),Px(29),Px(80),Px(32));};
            var badge=new Panel();
            badge.SetBounds(Px(40),Px(7),HasLevel(peer)?BadgeWidth(peer.level):0,Px(18));
            badge.Paint+=(s,e)=>{if(HasLevel(peer))DrawFriendLevel(e.Graphics,peer.level,badge.ClientRectangle);};
            var body=ThemeFrame(view,true,badge);
            body.Controls.Add(log);body.Controls.Add(footer);view.AcceptButton=send;
            bool loading=false,closed=false;
            long last=0;
            Func<bool,Task> sync=async write=>{
                if(closed||self==null||self.id!=owner)return;
                string text=write?input.Text.Trim():"";
                if(write&&text=="")return;
                if(loading&&!write)return;
                if(write){send.Enabled=false;input.ReadOnly=true;}
                loading=true;
                try{
                    var r=await Request(write?"send":"chat",new{id=peer.id,body=text,after=last});
                    if(closed)return;
                    if(r.error!=null){info.Text=r.error;poll.Stop();return;}
                    if(r.level!=peer.level){
                        peer.level=r.level;
                        badge.Width=HasLevel(peer)?BadgeWidth(peer.level):0;
                        badge.Invalidate();
                    }
                    if(write)input.Clear();
                    foreach(var m in r.messages){
                        if(m.seq<=last)continue;
                        last=m.seq;
                        log.SelectionStart=log.TextLength;
                        log.SelectionColor=accent;log.SelectionFont=navBold;
                        log.AppendText((m.sender==owner?"我":peer.nick)+"   "+DateTimeOffset.FromUnixTimeMilliseconds(m.stamp).LocalDateTime.ToString("MM-dd HH:mm")+"\n");
                        log.SelectionColor=ink;log.SelectionFont=nav;log.AppendText(m.body+"\n\n");log.ScrollToCaret();
                    }
                    info.Text="最近 100 条及新消息   ·   回车发送";
                }catch(Exception){if(!closed)info.Text=write?"发送状态未知，请核对记录":"连接中断，正在重试";}
                finally{loading=false;if(!closed&&write){send.Enabled=true;input.ReadOnly=false;input.Focus();}}
            };
            send.Click+=async delegate{await sync(true);};
            poll.Tick+=async delegate{await sync(false);};
            view.Shown+=async delegate{input.Focus();poll.Start();await sync(false);};
            view.FormClosed+=delegate{closed=true;poll.Stop();};
#if TEST
            var done=false;
            using(var check=new Timer{Interval=1000}){
                check.Tick+=delegate{done=log.Text.Contains("中文测试")&&log.Text.Contains("收到");view.Close();};
                check.Start();view.ShowDialog(this);
            }
            if(!done)throw new Exception("chat UI");
#else
            view.ShowDialog(this);
#endif
        }
    }
}
