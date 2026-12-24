// PineNote · 批量写入普通 Markdown 的字符样式
using System;
using System.Collections.Generic;
using System.Drawing;
using System.Text;

partial class Pine {
    RichBatch batch;
    sealed class RichBatch {
        readonly Pine owner;
        readonly string text;
        readonly string[] styles;
        public void Indent(int start,int end,int left,int right){
            // 段落缩进在 RTF 中以 1/20 磅计。
            int l=(int)Math.Round(owner.Px(left)*15/owner.scale);
            int r=(int)Math.Round(owner.Px(right)*15/owner.scale);
            paragraphs[start]=@"\li"+l+@"\ri"+r+" ";
            if(end+1<text.Length)paragraphs[end+1]=@"\li0\ri0 ";
        }
        readonly Dictionary<int,string> paragraphs=new Dictionary<int,string>();
        readonly List<Color> colors=new List<Color>();
        readonly List<string> fonts=new List<string>();
        readonly Dictionary<string,string> cache=new Dictionary<string,string>();

        public RichBatch(Pine host,string value){
            owner=host;
            text=value;
            styles=new string[text.Length];
        }
        int ColorId(Color color){
            int index=colors.IndexOf(color);
            if(index>=0)return index+1;
            colors.Add(color);
            return colors.Count;
        }
        public void Paint(int start,int length,Color color,Font font,bool shade){
            int face=fonts.IndexOf(font.Name);
            if(face<0){face=fonts.Count;fonts.Add(font.Name);}
            string key=@"\f"+face+@"\fs"+(int)Math.Round(font.SizeInPoints*2)+
                (font.Bold?@"\b":@"\b0")+(font.Italic?@"\i":@"\i0")+
                @"\cf"+ColorId(color)+@"\highlight"+ColorId(shade?owner.shadeColor:owner.paper);
            string style;
            if(!cache.TryGetValue(key,out style))cache[key]=style=key;
            for(int i=start;i<start+length;i++)styles[i]=style;
        }
        // 转义所有控制符，按 UTF-16 码元输出，保持 RichEdit 字符索引。
        static void AppendChar(StringBuilder result,char c){
            if(c=='\n')result.Append(@"\par ");
            else if(c=='\t')result.Append(@"\tab ");
            else if(c=='{'||c=='}'||c=='\\')result.Append('\\').Append(c);
            else if(c<32||c>126)result.Append(@"\u").Append(unchecked((short)c)).Append('?');
            else result.Append(c);
        }
        public string Encode(List<Point> hidden){
            var result=new StringBuilder(@"{\rtf1\ansi\uc1\deff0{\fonttbl");
            for(int i=0;i<fonts.Count;i++){
                result.Append(@"{\f").Append(i).Append(' ');
                foreach(char c in fonts[i])AppendChar(result,c);
                result.Append(";}");
            }
            result.Append(@"}{\colortbl;");
            foreach(Color c in colors)
                result.Append(@"\red").Append(c.R).Append(@"\green").Append(c.G).Append(@"\blue").Append(c.B).Append(';');
            result.Append(@"}\pard\sa0\sb0 ");
            var mask=new bool[text.Length];
            foreach(var p in hidden)for(int j=p.X;j<p.X+p.Y;j++)mask[j]=true;
            for(int i=0;i<text.Length;i++){
                string paragraph;
                if(paragraphs.Count>0&&paragraphs.TryGetValue(i,out paragraph))result.Append(paragraph);
                if(i==0||styles[i]!=styles[i-1]||mask[i]!=mask[i-1])
                    result.Append(styles[i]).Append(mask[i]?@"\v ":@"\v0 ");
                AppendChar(result,text[i]);
            }
            return result.Append(@"\par }").ToString();
        }
    }
}
