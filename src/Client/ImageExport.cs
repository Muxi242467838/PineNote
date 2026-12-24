using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.IO;
using System.Windows.Forms;

partial class Pine {
    const int MaxImageHeight=16000;
    // Framework 默认的旧版 RichEdit 不绘制 WM_PRINTCLIENT，仅导出使用系统新版控件。
    sealed class ImagePaper:Paper{
        [System.Runtime.InteropServices.DllImport("kernel32.dll",CharSet=System.Runtime.InteropServices.CharSet.Unicode)]
        static extern IntPtr LoadLibrary(string file);
        static readonly IntPtr module=LoadLibrary(Path.Combine(Environment.SystemDirectory,"msftedit.dll"));
        protected override CreateParams CreateParams{
            get{
                if(module==IntPtr.Zero)throw new InvalidOperationException("无法加载系统图文排版控件。");
                var cp=base.CreateParams;
                cp.ClassName="RICHEDIT50W";
                return cp;
            }
        }
    }

    // 独立的离屏编辑区只初始化排版所需的控件，不启动账号服务和编辑事件。
    Pine(Pine sourceEditor){
        scale=sourceEditor.scale;
        paper=sourceEditor.paper;tint=sourceEditor.tint;ink=sourceEditor.ink;
        accent=sourceEditor.accent;muted=sourceEditor.muted;
        code=sourceEditor.code;shadeColor=sourceEditor.shadeColor;
        path=sourceEditor.path;
        outline.host=this;
        box.Dispose();
        box=new ImagePaper();
        box.BorderStyle=BorderStyle.None;
        box.ScrollBars=RichTextBoxScrollBars.None;
        box.WordWrap=true;
        box.DetectUrls=false;
        box.Font=normal;
        box.BackColor=paper;
        box.ForeColor=ink;
        box.MaxLength=int.MaxValue;
        Controls.Add(box);
        Disposed+=delegate{
            ClearImages();
            foreach(var f in headingFonts)f.Dispose();
            foreach(var f in new[]{normal,strong,italic,mono,nav,navBold,done,taskFont,spacer})f.Dispose();
            headingLayout.Dispose();
            outline.Dispose();rail.Dispose();tips.Dispose();http.Dispose();
        };
    }
    int LayoutNote(string text,int width){
        if(String.IsNullOrWhiteSpace(text))throw new InvalidOperationException("没有可导出的正文。");
        int measured=0;
        box.Size=new Size(width,600);
        box.ContentsResized+=(s,e)=>measured=e.NewRectangle.Height;
        box.Text=text;
        box.Select(0,0);
        active=false;
        FormatDoc(box.Text);
        // 使用 RichEdit 最终换行和段落间距，并补齐末尾独立图片的实际高度。
        CaptionMessage(box.Handle,0x441,IntPtr.Zero,IntPtr.Zero);
        Point origin=PositionOf(0);
        int height=Math.Max(measured,PositionOf(box.TextLength).Y-origin.Y+normal.Height);
        if(rows.Count>0)height=Math.Max(height,BoundsOf(rows[rows.Count-1],0).Bottom-origin.Y);
        return height;
    }
    Bitmap RenderNote(string text){
        int padding=Px(32);
        int width=Math.Min(1600,Px(880));
        int height=LayoutNote(text,width-2*padding);
        long total=(long)height+2*padding;
        if(total>MaxImageHeight)throw new InvalidOperationException("排版后高度为 "+total.ToString("N0")+" 像素，超过单张长图的 16,000 像素上限。请分段导出。");
        box.Height=height;
        box.Select(0,0);
        box.ScrollToCaret();
        return PaintNote(width,(int)total,padding,padding);
    }
    Bitmap PaintNote(int width,int total,int padding,int top){
        var result=new Bitmap(width,(int)total,PixelFormat.Format24bppRgb);
        try{
            using(var g=Graphics.FromImage(result)){
                g.Clear(paper);
                IntPtr dc=g.GetHdc();
                try{
                    SetViewportOrgEx(dc,padding,top,IntPtr.Zero);
                    CaptionMessage(box.Handle,0x318,dc,(IntPtr)4);
                }finally{
                    // 归还设备上下文前清除原生页边距，避免标签文字重复叠加平移。
                    SetViewportOrgEx(dc,0,0,IntPtr.Zero);
                    g.ReleaseHdc(dc);
                }
                g.TranslateTransform(padding,top);
                g.SetClip(box.ClientRectangle);
                DrawBlocks(g);DrawTasks(g);DrawMedia(g);
            }
            return result;
        }catch{result.Dispose();throw;}
    }
    [System.Runtime.InteropServices.DllImport("gdi32.dll")]
    static extern bool SetViewportOrgEx(IntPtr dc,int x,int y,IntPtr previous);

    // 测试时可将图像写入内存数据对象，避免覆盖用户剪贴板。
    void CopyLongImage(Action<Image> copy){
        using(var renderer=new Pine(this))
        using(var image=renderer.RenderNote(box.Text)){
            copy(image);
            status.Text="长图已复制到剪贴板   "+image.Width+" × "+image.Height;
        }
    }
    void ExportNote(bool picture){
        if(loading!=null||box.composing){status.Text="请等文件加载或输入完成后再导出";return;}
        FinishLanguage(true);
        if(picture&&opt.clipboardImage){
            try{
                UseWaitCursor=true;
                CopyLongImage(Clipboard.SetImage);
            }catch(Exception ex){MessageBox.Show(this,ex.Message,"复制长图失败");}
            finally{UseWaitCursor=false;}
            return;
        }
        using(var chooser=new SaveFileDialog{Title=picture?"导出长图 · 高度上限 16,000 像素":"导出文档",
            Filter=picture?"PNG 图片|*.png|JPEG 图片|*.jpg;*.jpeg":"PDF 文档|*.pdf|Word 文档|*.docx",FileName=path==""?"未命名":Path.GetFileNameWithoutExtension(path)}){
            if(chooser.ShowDialog(this)!=DialogResult.OK)return;
            string target=chooser.FileName;
            string ext=Path.GetExtension(target).ToLowerInvariant();
            if((picture?ext!=".png"&&ext!=".jpg"&&ext!=".jpeg":ext!=".pdf"&&ext!=".docx")||String.Equals(target,path,StringComparison.OrdinalIgnoreCase)){
                MessageBox.Show(this,picture?"请另选 PNG 或 JPG 图片文件。":"请另选 PDF 或 DOCX 文件。","导出");return;
            }
            string temp=Path.Combine(Path.GetDirectoryName(target),Guid.NewGuid().ToString("N")+".tmp");
            try{
                UseWaitCursor=true;
                using(var renderer=new Pine(this)){
                    if(ext==".pdf")renderer.WritePdf(temp,box.Text);
                    else if(ext==".docx")renderer.WriteWord(temp,box.Text);
                    else using(var image=renderer.RenderNote(box.Text))
                        image.Save(temp,ext==".png"?ImageFormat.Png:ImageFormat.Jpeg);
                }
                if(File.Exists(target))File.Replace(temp,target,null);
                else File.Move(temp,target);
                status.Text="已导出   "+Path.GetFileName(target);
            }catch(Exception ex){MessageBox.Show(this,ex.Message,"导出失败");}
            finally{
                UseWaitCursor=false;
                try{if(File.Exists(temp))File.Delete(temp);}catch(IOException){}catch(UnauthorizedAccessException){}
            }
        }
    }
#if TEST
    void CheckExportLabels(Bitmap image){
        if(blocks.Count!=2)throw new Exception("export block count");
        foreach(var block in blocks){
            int top=PositionOf(block.start).Y;
            int bottom=PositionOf(block.headerEnd+1).Y;
            var tab=TabBounds(block.label,top,box.ClientSize.Width,bottom-top);
            tab.Inflate(-Px(6),-Px(3));
            tab.Offset(Px(32),Px(32));
            int pixels=0;
            for(int y=tab.Top;y<tab.Bottom;y++)
                for(int x=tab.Left;x<tab.Right;x++){
                    var c=image.GetPixel(x,y);
                    if(Math.Abs(c.R-accent.R)+Math.Abs(c.G-accent.G)+Math.Abs(c.B-accent.B)<60)pixels++;
                }
            if(pixels<8)throw new Exception("missing label "+block.label);
        }
    }
    void TestImageExport(){
        string originalStatus=status.Text;
        CopyLongImage(image=>{
            var data=new DataObject();
            data.SetImage(image);
            if(!data.ContainsImage()||data.GetImage().Width!=image.Width)throw new Exception("clipboard image");
        });
        status.Text=originalStatus;
        var json=new System.Web.Script.Serialization.JavaScriptSerializer();
        if(json.Deserialize<Options>("{}").clipboardImage||
            !json.Deserialize<Options>(json.Serialize(new Options{clipboardImage=true})).clipboardImage)
            throw new Exception("clipboard preference");
        Console.WriteLine("CLIPBOARD DATA PASS");
        const string sampleCode="# PineNote\n\n示例代码\n\n~~~cpp\n#include <iostream>\n// 读取数量\nint main() {\n    const int count = 42;\n    std::cout << \"Hello\" << count;\n    return 0;\n}\n~~~\n\n正文继续。\n\n~~~python\ndef greet(name):\n    print(\"你好\", name) # 注释\n~~~";
        using(var renderer=new Pine(this))
        using(var bmp=renderer.RenderNote(sampleCode)){
            renderer.CheckExportLabels(bmp);
            bmp.Save("work/code-export.png",ImageFormat.Png);
        }
        int previousPalette=palette;
        try{
            palette=4;Theme();
            using(var renderer=new Pine(this))
            using(var bmp=renderer.RenderNote(sampleCode)){
                renderer.CheckExportLabels(bmp);
                bmp.Save("work/code-dark.jpg",ImageFormat.Jpeg);
            }
            using(var renderer=new Pine(this))
            using(var bmp=renderer.RenderNote(new string('\n',90)+sampleCode)){
                renderer.CheckExportLabels(bmp);
            }
        }finally{palette=previousPalette;Theme();}
        using(var renderer=new Pine(this))
        using(var bmp=renderer.RenderNote("首行文字\n"+new string('\n',180)+"末行文字")){
            int first=0,last=0;
            for(int y=0;y<bmp.Height;y++)
                for(int x=0;x<Math.Min(320,bmp.Width);x+=2)
                    if(bmp.GetPixel(x,y).ToArgb()!=paper.ToArgb()){
                        if(y<bmp.Height/4)first++;
                        if(y>bmp.Height*3/4)last++;
                    }
            if(first<20||last<20)throw new Exception("image text "+first+" / "+last+" height "+bmp.Height);
        }
        using(var renderer=new Pine(this))
        using(var bmp=renderer.RenderNote(demo)){
            bmp.Save("work/export.png",ImageFormat.Png);
            bmp.Save("work/export.jpg",ImageFormat.Jpeg);
        }
        string sample=Path.Combine(Environment.GetEnvironmentVariable("PINE_DATA"),"sample.png");
        using(var sourceImage=new Bitmap(80,64))
        using(var surface=Graphics.FromImage(sourceImage)){
            surface.Clear(Color.OrangeRed);
            sourceImage.Save(sample,ImageFormat.Png);
        }
        using(var renderer=new Pine(this))
        using(var bmp=renderer.RenderNote("# 导出样例\n\n|名称|状态|\n|---|---|\n|图片|已嵌入|\n\n![样例]("+sample+")")){
            if(renderer.rows.Count<3)throw new Exception("table layout");
            var bounds=renderer.BoundsOf(renderer.rows[renderer.rows.Count-1],0);
            if(bmp.GetPixel(Px(32)+bounds.Left+bounds.Width/2,Px(32)+bounds.Top+bounds.Height/2).ToArgb()!=Color.OrangeRed.ToArgb())
                throw new Exception("export media");
        }
        using(var renderer=new Pine(this)){
            try{using(var bmp=renderer.RenderNote("起"+new string('\n',1300)+"止"))throw new Exception("height limit");}
            catch(InvalidOperationException ex){if(!ex.Message.Contains("16,000"))throw;}
        }
        string report=sampleCode+"\n\n**测试** & <内容>\n- [x] 完成\n\n|名称|状态|\n|---|---|\n|图片|已嵌入|\n\n![样例]("+sample+")\n";
        using(var renderer=new Pine(this))renderer.WriteWord("work/note.docx",report);
        using(var renderer=new Pine(this))renderer.WritePdf("work/note.pdf",report);
        var longText=new System.Text.StringBuilder();
        for(int i=1;i<=650;i++)longText.AppendLine("行号 "+i+"  PineNote 长文测试");
        using(var renderer=new Pine(this))renderer.WritePdf("work/long.pdf",longText.ToString().Replace("\r",""));
        Console.WriteLine("PDF DOCX PASS");
        Console.WriteLine("IMAGE EXPORT PASS");
    }
#endif
}
