using System;
using System.IO;
using System.Drawing;
using System.Windows.Forms;
using System.Collections.Generic;
using System.Text.RegularExpressions;
using System.Runtime.InteropServices;

partial class Pine {
    // 在原文所在段落预留空间，图片和网格不写入文件。
    [StructLayout(LayoutKind.Explicit,Size=188)]
    struct Paragraph {
        [FieldOffset(0)] public int size;
        [FieldOffset(4)] public int mask;
        [FieldOffset(160)] public int after;
    }
    [DllImport("user32.dll",EntryPoint="SendMessageW")]
    static extern IntPtr SetParagraph(IntPtr h,int msg,IntPtr flags,ref Paragraph format);
    void Space(int height){
        var fmt=new Paragraph{size=188,mask=128,after=(int)(height*15/scale)};
        SetParagraph(box.Handle,0x447,IntPtr.Zero,ref fmt);
    }
    class Row {
        public int start,height,next=-1;
        public string[] labels,align;
        public Image[] images;
        public bool header,standalone;
    }
    Font spacer=new Font("Consolas",1);
    List<Row> rows=new List<Row>();
    Dictionary<string,Image> cache=new Dictionary<string,Image>(StringComparer.OrdinalIgnoreCase);
    // 每张原图最多保留一个当前尺寸的缩略图。
    Dictionary<Image,Bitmap> thumbs=new Dictionary<Image,Bitmap>();
    Bitmap PreviewOf(Image original,int w,int h){
        Bitmap thumb;
        if(thumbs.TryGetValue(original,out thumb)){
            if(thumb.Width==w&&thumb.Height==h)return thumb;
            thumb.Dispose();thumbs.Remove(original);
        }
        thumb=new Bitmap(w,h);
        using(var g=Graphics.FromImage(thumb)){
            g.InterpolationMode=System.Drawing.Drawing2D.InterpolationMode.HighQualityBicubic;
            g.DrawImage(original,0,0,w,h);
        }
        thumbs.Add(original,thumb);return thumb;
    }
    void ClearImages(){
        foreach(var thumb in thumbs.Values)thumb.Dispose();
        thumbs.Clear();
        foreach(var image in cache.Values)image.Dispose();
        cache.Clear();
    }
    static Regex pic=new Regex(@"^!\[([^\]]*)\]\((.+)\)$");
    Image LocalImage(string link){
        try{
            string name=Uri.UnescapeDataString(link.Trim().Trim('<','>')).Replace('/','\\');
            if(name.StartsWith(@"\")||name.Contains("://")||!Regex.IsMatch(name,@"\.(png|jpe?g|gif|bmp)$",RegexOptions.IgnoreCase))return null;
            if(!Path.IsPathRooted(name)){
                if(path=="")return null;
                name=Path.Combine(Path.GetDirectoryName(path),name);
            }
            name=Path.GetFullPath(name);
            if(name.StartsWith(@"\\")||!File.Exists(name))return null;
            Image found;
            if(cache.TryGetValue(name,out found))return found;
            if(new FileInfo(name).Length>32000000)return null;
            using(var input=Image.FromFile(name)){
                if((long)input.Width*input.Height>40000000)return null;
                found=new Bitmap(input);
            }
            cache.Add(name,found);
            return found;
        }catch(Exception){return null;}
    }
    string[] Cells(string line){
        string[] cells=Regex.Split(line.Trim().Trim('|'),@"(?<!\\)\|");
        return Array.ConvertAll(cells,x=>x.Trim().Replace(@"\|","|"));
    }
    string[] Alignment(string line){
        if(!line.Contains("|"))return null;
        var cols=Cells(line);
        foreach(string col in cols)if(!Regex.IsMatch(col,@"^:?-+:?$"))return null;
        return cols;
    }
    int MediaWidth(){return Math.Max(32,box.ClientSize.Width-Px(8));}
    void AddRow(int start,string line,string[] align,bool header,bool separator){
        bool single=align==null;
        string[] cells=single?new[]{line.Trim()}:Cells(line);
        int height=Px(38),width=MediaWidth()/cells.Length;
        var row=new Row{start=start,labels=cells,images=new Image[cells.Length],align=align,header=header,standalone=single};
        if(!separator){
            for(int c=0;c<cells.Length;c++){
                Match m=pic.Match(cells[c]);
                if(m.Success){
                    var image=LocalImage(m.Groups[2].Value);
                    row.images[c]=image;
                    if(image!=null){
                        int h=(int)(image.Height*Math.Min(1.0,Math.Max(1,width-Px(16))/(double)image.Width));
                        height=Math.Max(height,Math.Min(Px(single?380:235),h)+Px(16));
                        continue;
                    }
                    cells[c]="图片不可用 · "+m.Groups[1].Value;
                }
                var size=TextRenderer.MeasureText(cells[c],header?navBold:nav,new Size(Math.Max(1,width-Px(20)),10000),TextFormatFlags.WordBreak|TextFormatFlags.NoPrefix);
                height=Math.Max(height,size.Height+Px(14));
            }
            if(!single&&!header&&rows.Count>0)rows[rows.Count-1].next=start;row.height=height;rows.Add(row);
        }
        Style(start,line.Length,paper,spacer);
        if(line.Length>1)HideRange(start+1,line.Length-1);
        box.Select(start,1);
        Space(separator?0:Math.Max(0,height-spacer.Height-(header?Px(4):0)));
    }
    Rectangle BoundsOf(Row row,int column){
        int w=MediaWidth(),n=row.labels.Length;
        int left=column*w/n;
        int y=box.GetPositionFromCharIndex(row.start).Y;
        int height=row.next<0?row.height:box.GetPositionFromCharIndex(row.next).Y-y;
        return new Rectangle(left+2,y,(column+1)*w/n-left,Math.Max(1,height));
    }
    void DrawMedia(Graphics g){
        if(plain||painting||timer.Enabled||rows.Count==0)return;
        using(var edge=new Pen(Wash(26)))
        using(var bg=new SolidBrush(paper))
        using(var head=new SolidBrush(shadeColor)){
            int lo=0,hi=rows.Count;
            while(lo<hi){
                int mid=(lo+hi)/2;
                if(BoundsOf(rows[mid],0).Bottom<0)lo=mid+1;else hi=mid;
            }
            for(int index=lo;index<rows.Count;index++){
                var row=rows[index];
                if(BoundsOf(row,0).Top>box.Height)break;
                for(int j=0;j<row.labels.Length;j++){
                    var r=BoundsOf(row,j);
                    g.FillRectangle(row.header?head:bg,r);
                    if(!row.standalone)g.DrawRectangle(edge,r.X,r.Y,r.Width-1,r.Height-1);
                    r.Inflate(-Px(8),-Px(6));
                    if(r.Width<1)continue;
                    Image im=row.images[j];
                    if(im!=null){
                        double zoom=Math.Min(1,Math.Min((double)r.Width/im.Width,(double)r.Height/im.Height));
                        int w=(int)(zoom*im.Width),h=(int)(zoom*im.Height);
                        if(w>0&&h>0)g.DrawImageUnscaled(PreviewOf(im,w,h),r.X+(r.Width-w)/2,r.Y+(r.Height-h)/2);
                    }else{
                        string a=row.standalone?"":row.align[j];
                        var flags=TextFormatFlags.NoPrefix|TextFormatFlags.WordBreak|TextFormatFlags.VerticalCenter;
                        if(a.EndsWith(":"))flags|=a.StartsWith(":")?TextFormatFlags.HorizontalCenter:TextFormatFlags.Right;
                        TextRenderer.DrawText(g,row.labels[j],row.header?navBold:nav,r,row.header?accent:ink,flags);
                    }
                }
            }
        }
    }
    bool OpenCell(Point pos){
        if(plain||painting||timer.Enabled)return false;
        foreach(var row in rows){
            for(int j=0;j<row.images.Length;j++){
                if(!BoundsOf(row,j).Contains(pos))continue;
                var image=row.images[j];
                if(image==null){
                    box.Focus();box.Select(row.start,0);active=true;FormatDoc();return true;
                }
                using(var view=new Form{Text="图片预览 · 点击查看原尺寸，Esc 关闭",StartPosition=FormStartPosition.CenterParent,Size=Size,BackColor=tint,KeyPreview=true,AutoScroll=true,Icon=Icon}){
                    var picture=new PictureBox{Dock=DockStyle.Fill,Image=image,SizeMode=PictureBoxSizeMode.Zoom,Cursor=Paper.SystemHand};
                    picture.Click+=delegate{
                        bool zoom=picture.Dock==DockStyle.Fill;
                        picture.Dock=zoom?DockStyle.None:DockStyle.Fill;
                        if(zoom){picture.Location=Point.Empty;picture.Size=image.Size;}
                    };
                    view.KeyDown+=(s,e)=>{if(e.KeyCode==Keys.Escape)view.Close();};
                    view.Controls.Add(picture);view.ShowDialog(this);
                }
                return true;
            }
        }
        return false;
    }
    // 将原生滚动范围映射到像素滑块，鼠标滚轮和键盘仍交给编辑器。
    [StructLayout(LayoutKind.Sequential)]
    struct ScrollInfo{public int size,mask,min,max,page,pos,track;}
    [DllImport("user32.dll")] static extern bool GetScrollInfo(IntPtr h,int bar,ref ScrollInfo data);
    class Rail:Panel{public Rail(){DoubleBuffered=true;}}
    Rail rail=new Rail();
    Panel scrollMask=new Panel();
    int drag=-1,limit;
    Rectangle Thumb(){
        ScrollInfo data=new ScrollInfo{size=28,mask=7};
        GetScrollInfo(box.Handle,1,ref data);
        int total=Math.Max(1,data.max+1);
        limit=Math.Max(0,total-data.page);
        int h=Math.Min(rail.Height,Math.Max(Px(36),(int)(rail.Height*(double)data.page/total)));
        int y=(int)((rail.Height-h)*(double)data.pos/Math.Max(1,limit));
        return new Rectangle((rail.Width-Px(12))/2,y,Px(12),h);
    }
    void ScrollAt(int y){
        var thumb=Thumb();
        Point p=new Point();
        SendMessage(box.Handle,0x4dd,IntPtr.Zero,ref p);
        p.Y=(int)(limit*Math.Max(0,Math.Min(1,(y-drag)/(double)Math.Max(1,rail.Height-thumb.Height))));
        SendMessage(box.Handle,0x4de,IntPtr.Zero,ref p);
        rail.Invalidate();
    }
    void SetupMedia(Panel page){
        box.ScrollBars=RichTextBoxScrollBars.ForcedVertical;
        box.hasMedia=()=>!plain&&!painting&&rows.Count>0;
        box.overlay=g=>{DrawTasks(g);DrawMedia(g);};
        box.toggle=pos=>ToggleTask(pos)||OpenCell(pos);
        box.overTask=OverTask;
        // 原生滚动区仍负责文本滚动，独立的像素滑轨固定在窗口右沿。
        page.Controls.Add(scrollMask);scrollMask.BringToFront();
        page.Controls.Add(rail);rail.BringToFront();
        Action position=()=>{
            scrollMask.Bounds=new Rectangle(box.Left+box.ClientSize.Width,box.Top,box.Width-box.ClientSize.Width,box.Height);
            int width=SystemInformation.VerticalScrollBarWidth;
            rail.Bounds=new Rectangle(page.ClientSize.Width-width,0,width,page.ClientSize.Height);
        };
        page.Layout+=delegate{position();};
        box.LocationChanged+=delegate{position();};
        position();
        rail.Cursor=Paper.SystemHand;
        box.Resize+=delegate{
            position();
            if(!painting&&rows.Count>0){timer.Stop();timer.Start();}
        };
        box.VScroll+=delegate{if(!painting){rail.Invalidate();if(rows.Count>0||tasks.Count>0)box.Invalidate(false);}};
        rail.Paint+=(s,e)=>{
            var g=e.Graphics;g.Clear(paper);
            var r=Thumb();if(limit==0)return;
            int u=Math.Max(1,Px(2));
            using(var track=new SolidBrush(tint))
            using(var fill=new SolidBrush(drag>=0?accent:Wash(53))){
                g.FillRectangle(track,r.X,0,r.Width,rail.Height);
                g.FillRectangle(fill,r.X+u,r.Y,r.Width-2*u,r.Height);
                g.FillRectangle(fill,r.X,r.Y+u,r.Width,r.Height-2*u);
                for(int i=-1;i<=1;i++)g.FillRectangle(track,r.X+u,r.Y+r.Height/2+i*2*u,r.Width-2*u,u);
            }
        };
        rail.MouseDown+=(s,e)=>{
            if(e.Button!=MouseButtons.Left)return;
            var r=Thumb();if(limit==0)return;
            drag=e.Y>=r.Top&&e.Y<r.Bottom?e.Y-r.Y:r.Height/2;
            rail.Capture=true;ScrollAt(e.Y);
        };
        rail.MouseMove+=(s,e)=>{if(drag>=0)ScrollAt(e.Y);};
        rail.MouseUp+=delegate{rail.Capture=false;drag=-1;rail.Invalidate();box.Focus();};
        rail.MouseCaptureChanged+=delegate{if(!rail.Capture){drag=-1;rail.Invalidate();}};
        FormClosed+=delegate{ClearImages();};
    }
}
