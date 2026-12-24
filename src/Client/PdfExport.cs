using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Imaging;
using System.IO;
using System.Text;
using System.Globalization;

partial class Pine {
    // 每次只绘制当前页，沿用编辑器的换行、主题、表格和代码标签。
    void WritePdf(string file,string text){
        int width=Math.Min(1600,Px(880)),pad=Px(40);
        int pageHeight=(int)Math.Round(width*842.0/595);
        int usable=pageHeight-2*pad;
        int height=LayoutNote(text,width-2*pad);
        box.Height=pageHeight*2;
        box.Select(0,0);
        box.ScrollToCaret();
        int origin=PositionOf(0).Y;
        using(var stream=File.Create(file)){
            var offsets=new List<long>{0,0,0};
            var pages=new StringBuilder();
            Action<string> write=s=>{
                byte[] bytes=Encoding.ASCII.GetBytes(s);
                stream.Write(bytes,0,bytes.Length);
            };
            write("%PDF-1.4\n");
            int count=0;
            for(int start=0;start<height;){
                var scroll=new Point(0,start);
                SendMessage(box.Handle,0x4de,IntPtr.Zero,ref scroll);
                int offset=origin-PositionOf(0).Y;
                int local=start-offset;
                if(local<0||local+Math.Min(usable,height-start)>box.Height)
                    throw new InvalidOperationException("无法定位第 "+(count+1)+" 页，请检查文档排版。");
                int end=Math.Min(start+usable,height);
                if(end<height){
                    int limit=end-offset;
                    int at=box.GetCharIndexFromPosition(new Point(0,limit-1));
                    int line=PositionOf(at).Y;
                    if(line>local&&line<limit)end=line+offset;
                    for(int j=FirstRowAt(local);j<rows.Count;j++){
                        var row=BoundsOf(rows[j],0);
                        if(row.Top+offset>=end)break;
                        if(row.Bottom+offset>end&&row.Top>local){end=row.Top+offset;break;}
                    }
                }
                int pixels=end-start;
                int id=offsets.Count;
                pages.Append(id+" 0 R ");
                offsets.Add(stream.Position);
                write(id+" 0 obj\n<< /Type /Page /Parent 2 0 R /MediaBox [0 0 595 842] /Resources << /XObject << /Im "+(id+1)+" 0 R >> >> /Contents "+(id+2)+" 0 R >>\nendobj\n");
                offsets.Add(stream.Position);
                using(var image=PaintNote(width,pageHeight,pad,pad-local))
                using(var g=Graphics.FromImage(image))
                using(var brush=new SolidBrush(paper))
                using(var data=new MemoryStream()){
                    g.FillRectangle(brush,0,0,width,pad);
                    g.FillRectangle(brush,0,pad+pixels,width,pageHeight-pad-pixels);
                    g.Flush();
                    image.Save(data,ImageFormat.Jpeg);
                    write((id+1)+" 0 obj\n<< /Type /XObject /Subtype /Image /Width "+width+" /Height "+pageHeight+" /ColorSpace /DeviceRGB /BitsPerComponent 8 /Filter /DCTDecode /Length "+data.Length+" >>\nstream\n");
                    data.WriteTo(stream);
                    write("\nendstream\nendobj\n");
                }
                offsets.Add(stream.Position);
                const string draw="q 595 0 0 842 0 0 cm /Im Do Q\n";
                write((id+2)+" 0 obj\n<< /Length "+draw.Length+" >>\nstream\n"+draw+"endstream\nendobj\n");
                start=end;
                count++;
            }
            offsets[1]=stream.Position;
            write("1 0 obj\n<< /Type /Catalog /Pages 2 0 R >>\nendobj\n");
            offsets[2]=stream.Position;
            write("2 0 obj\n<< /Type /Pages /Kids ["+pages+"] /Count "+count+" >>\nendobj\n");
            long xref=stream.Position;
            write("xref\n0 "+offsets.Count+"\n0000000000 65535 f \n");
            for(int i=1;i<offsets.Count;i++)write(offsets[i].ToString("D10",CultureInfo.InvariantCulture)+" 00000 n \n");
            write("trailer\n<< /Size "+offsets.Count+" /Root 1 0 R >>\nstartxref\n"+xref+"\n%%EOF\n");
        }
    }
}
