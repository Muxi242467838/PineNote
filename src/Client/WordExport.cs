using System;
using System.IO;
using System.IO.Compression;
using System.Text;
using System.Text.RegularExpressions;
using System.Drawing;
using System.Drawing.Imaging;

partial class Pine {
    // 构建原生 Word 段落，所有笔记内容只作为文本写入。
    sealed class WordNote {
        const string Office="http://schemas.openxmlformats.org/officeDocument/2006/relationships";
        const string Package="http://schemas.openxmlformats.org/package/2006/relationships";
        readonly Pine owner;
        readonly ZipArchive zip;
        readonly StringBuilder body=new StringBuilder();
        readonly StringBuilder links=new StringBuilder();
        int images;
        public WordNote(Pine editor,ZipArchive archive){owner=editor;zip=archive;}
        void Part(string name,string value){
            using(var writer=new StreamWriter(zip.CreateEntry(name).Open(),new UTF8Encoding(false)))writer.Write(value);
        }
        void Run(string value,string style="",bool mono=false){
            if(value.Length==0)return;
            string font=mono?"Consolas":"Calibri";
            body.Append("<w:r><w:rPr><w:rFonts w:ascii='"+font+"' w:hAnsi='"+font+"' w:eastAsia='Microsoft YaHei'/>"+style+"</w:rPr>");
            foreach(string part in Regex.Split(value,"(\\t)")){
                if(part=="\t")body.Append("<w:tab/>");
                else body.Append("<w:t xml:space='preserve'>").Append(System.Security.SecurityElement.Escape(part)).Append("</w:t>");
            }
            body.Append("</w:r>");
        }
        void Inline(string value,string style){
            int cursor=0;
            try{
                foreach(Match m in spans.Matches(value)){
                    Run(value.Substring(cursor,m.Index-cursor),style);
                    string tag=m.Groups[1].Value;
                    if(tag=="")Run(m.Groups[3].Value+" ("+m.Groups[4].Value+")",style);
                    else if(tag[0]=='`')Run(m.Groups[2].Value,"<w:shd w:fill='EDF2F6'/>",true);
                    else Run(m.Groups[2].Value,(tag=="~~"?"<w:strike/>":tag.Length==2?"<w:b/>":"<w:i/>")+style);
                    cursor=m.Index+m.Length;
                }
            }catch(RegexMatchTimeoutException){}
            Run(value.Substring(cursor),style);
        }
        bool Picture(string line,int width){
            var match=pic.Match(line.Trim());
            if(!match.Success)return false;
            var file=owner.LocalImage(match.Groups[2].Value);
            var image=file==null?null:owner.VisibleImage(file);
            if(image==null)return false;
            string id="rId"+(++images);
            string target="media/image"+images+".png";
            using(var data=new MemoryStream()){
                image.Save(data,ImageFormat.Png);
                using(var output=zip.CreateEntry("word/"+target).Open())data.WriteTo(output);
            }
            links.Append("<Relationship Id='"+id+"' Type='"+Office+"/image' Target='"+target+"'/>");
            double ratio=Math.Min(9525,Math.Min((double)width/image.Width,7850000.0/image.Height));
            int w=Math.Max(1,(int)(image.Width*ratio)),h=Math.Max(1,(int)(image.Height*ratio));
            body.Append("<w:r><w:drawing><wp:inline><wp:extent cx='"+w+"' cy='"+h+"'/><wp:docPr id='"+images+"' name='Image "+images+"'/>"+
                "<a:graphic><a:graphicData uri='http://schemas.openxmlformats.org/drawingml/2006/picture'><pic:pic><pic:nvPicPr><pic:cNvPr id='0' name='Image'/><pic:cNvPicPr/></pic:nvPicPr>"+
                "<pic:blipFill><a:blip r:embed='"+id+"'/><a:stretch><a:fillRect/></a:stretch></pic:blipFill><pic:spPr><a:xfrm><a:off x='0' y='0'/><a:ext cx='"+w+"' cy='"+h+"'/></a:xfrm>"+
                "<a:prstGeom prst='rect'><a:avLst/></a:prstGeom></pic:spPr></pic:pic></a:graphicData></a:graphic></wp:inline></w:drawing></w:r>");
            return true;
        }
        void TableRow(string[] cells,bool header){
            int width=9600/cells.Length;
            if(header){
                body.Append("<w:tbl><w:tblPr><w:tblW w:w='9600' w:type='dxa'/><w:tblBorders>");
                foreach(string edge in new[]{"top","left","bottom","right","insideH","insideV"})
                    body.Append("<w:"+edge+" w:val='single' w:sz='4' w:color='CBD5DF'/>");
                body.Append("</w:tblBorders></w:tblPr><w:tblGrid>");
                foreach(var cell in cells)body.Append("<w:gridCol w:w='"+width+"'/>");
                body.Append("</w:tblGrid>");
            }
            body.Append(header?"<w:tr><w:trPr><w:tblHeader/></w:trPr>":"<w:tr>");
            foreach(string cell in cells){
                body.Append("<w:tc><w:tcPr><w:tcW w:w='"+width+"' w:type='dxa'/>"+(header?"<w:shd w:fill='DFEAF4'/>":"")+"</w:tcPr><w:p><w:pPr><w:spacing w:before='80' w:after='80'/></w:pPr>");
                if(!Picture(cell,Math.Max(1,width-240)*635))Inline(cell,header?"<w:b/>":"");
                body.Append("</w:p></w:tc>");
            }
            body.Append("</w:tr>");
        }
        public void Build(string text){
            string[] lines=Regex.Replace(text,@"[\x00-\x08\x0B\x0C\x0E-\x1F\uFFFE\uFFFF]","").Replace("\r\n","\n").Replace('\r','\n').Split('\n');
            string fence=null;
            for(int i=0;i<lines.Length;i++){
                string line=lines[i],trim=line.TrimStart();
                if(fence!=null){
                    if(trim.StartsWith(fence)&&trim.TrimEnd().Trim(fence[0]).Length==0){fence=null;continue;}
                    body.Append("<w:p><w:pPr><w:shd w:fill='EDF2F6'/><w:spacing w:after='0'/><w:ind w:left='180'/></w:pPr>");
                    Run(line,"<w:color w:val='264667'/><w:sz w:val='20'/>",true);
                    body.Append("</w:p>");
                    continue;
                }
                var marker=Regex.Match(trim,@"^(`{3,}|~{3,})");
                if(marker.Success){fence=marker.Value;continue;}
                var align=i+1<lines.Length?owner.Alignment(lines[i+1]):null;
                if(align!=null&&align.Length<=63&&line.Contains("|")&&owner.Cells(line).Length==align.Length){
                    TableRow(owner.Cells(line),true);
                    i++;
                    while(i+1<lines.Length&&lines[i+1].Contains("|")&&owner.Cells(lines[i+1]).Length==align.Length)
                        TableRow(owner.Cells(lines[++i]),false);
                    body.Append("</w:tbl>");
                    continue;
                }
                var lead=prefix.Match(line);
                string tag=lead.Groups[2].Value;
                int heading=tag.StartsWith("#")?tag.Length:0;
                string style="";
                body.Append("<w:p><w:pPr>");
                if(heading>0){
                    body.Append("<w:keepNext/><w:spacing w:before='200' w:after='120'/><w:outlineLvl w:val='"+(heading-1)+"'/>");
                    style="<w:b/><w:color w:val='30577A'/><w:sz w:val='"+Math.Max(24,40-4*heading)+"'/>";
                    line=line.Substring(lead.Length).TrimStart();
                }else{
                    if(tag==">"){
                        body.Append("<w:ind w:left='360'/>");
                        style="<w:i/><w:color w:val='536475'/>";
                        line=line.Substring(lead.Length).TrimStart();
                    }
                    var task=taskPattern.Match(line);
                    if(task.Success)line=(task.Groups[3].Value==" "?"☐ ":"☑ ")+line.Substring(task.Length).TrimStart();
                    else if(tag=="-"||tag=="*"||tag=="+")line="• "+line.Substring(lead.Length).TrimStart();
                }
                body.Append("</w:pPr>");
                if(!Picture(line,5950000))Inline(line,style);
                body.Append("</w:p>");
            }
            Part("[Content_Types].xml","<Types xmlns='http://schemas.openxmlformats.org/package/2006/content-types'><Default Extension='rels' ContentType='application/vnd.openxmlformats-package.relationships+xml'/><Default Extension='png' ContentType='image/png'/><Override PartName='/word/document.xml' ContentType='application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml'/></Types>");
            Part("_rels/.rels","<Relationships xmlns='"+Package+"'><Relationship Id='rId1' Type='"+Office+"/officeDocument' Target='word/document.xml'/></Relationships>");
            Part("word/_rels/document.xml.rels","<Relationships xmlns='"+Package+"'>"+links+"</Relationships>");
            Part("word/document.xml","<w:document xmlns:w='http://schemas.openxmlformats.org/wordprocessingml/2006/main' xmlns:r='"+Office+"' xmlns:wp='http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing' xmlns:a='http://schemas.openxmlformats.org/drawingml/2006/main' xmlns:pic='http://schemas.openxmlformats.org/drawingml/2006/picture'><w:body>"+body+"<w:sectPr><w:pgSz w:w='11906' w:h='16838'/><w:pgMar w:top='1152' w:bottom='1152' w:left='1152' w:right='1152' w:header='480' w:footer='480' w:gutter='0'/></w:sectPr></w:body></w:document>");
        }
    }
    void WriteWord(string file,string text){
        if(String.IsNullOrWhiteSpace(text))throw new InvalidOperationException("没有可导出的正文。");
        using(var output=File.Create(file))
        using(var zip=new ZipArchive(output,ZipArchiveMode.Create))
            new WordNote(this,zip).Build(text);
    }
}
