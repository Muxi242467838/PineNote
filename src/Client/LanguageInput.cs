// PineNote · 代码块语言标签原位编辑
using System;
using System.Drawing;
using System.Windows.Forms;

partial class Pine {
    readonly TextBox languageInput=new TextBox{BorderStyle=BorderStyle.None,
        TextAlign=HorizontalAlignment.Center,AccessibleName="代码块语言",TabStop=false};
    readonly Panel languageFrame=new Panel{Visible=false};
    CodeBlock editingBlock;
    bool editingLanguage;

    Rectangle TabBounds(string label,int y,int width,int height){
        int left=Px(15),available=width-2*left;
        if(available<=Px(18))return Rectangle.Empty;
        int measured=TextRenderer.MeasureText(label,navBold,Size.Empty,
            TextFormatFlags.NoPadding|TextFormatFlags.NoPrefix|TextFormatFlags.SingleLine).Width;
        return new Rectangle(left,y,Math.Min(available,Math.Max(Px(46),measured+Px(18))),height-1);
    }
    void SetupLanguageInput(){
        languageInput.Font=navBold;
        languageFrame.Controls.Add(languageInput);
        editorPage.Controls.Add(languageFrame);
        languageInput.Leave+=delegate{FinishLanguage(true);};
        languageInput.TextChanged+=delegate{PositionLanguageInput();};
        languageInput.KeyPress+=(s,e)=>{
            if(!char.IsControl(e.KeyChar)&&(char.IsWhiteSpace(e.KeyChar)||e.KeyChar=='\u0060'))e.Handled=true;
        };
        box.VScroll+=delegate{PositionLanguageInput();};
        box.Resize+=delegate{PositionLanguageInput();};
        box.LocationChanged+=delegate{PositionLanguageInput();};
    }
    void PositionLanguageInput(){
        if(!editingLanguage||painting)return;
        int y=PositionOf(editingBlock.start).Y;
        int height=editingBlock.headerEnd<renderedText.Length?
            PositionOf(editingBlock.headerEnd+1).Y-y:mono.Height;
        var r=TabBounds(languageInput.Text,y,box.ClientSize.Width,height);
        if(r.IsEmpty||y<0||y>=box.ClientSize.Height){
            FinishLanguage(true);
            return;
        }
        r.Height=Math.Max(r.Height,languageInput.PreferredHeight+4);
        r.Offset(box.Location);
        languageFrame.Bounds=r;
        languageInput.SetBounds(2,(r.Height-languageInput.PreferredHeight)/2,r.Width-4,languageInput.PreferredHeight);
    }
    bool LanguageHit(Point pt,bool open){
        if(plain||painting||timer.Enabled||box.composing||blocks.Count==0||
            pt.X<Px(15)||!box.ClientRectangle.Contains(pt))return false;
        // 鼠标移动时仅查询命中行所在的代码块。
        int index=box.GetCharIndexFromPosition(pt);
        int lo=0,hi=blocks.Count;
        while(lo<hi){
            int mid=(lo+hi)/2;
            if(blocks[mid].start<=index)lo=mid+1;else hi=mid;
        }
        if(lo==0)return false;
        var b=blocks[lo-1];
        if(b.id<0||b.label.Length==0||index>b.headerEnd)return false;
        int y=PositionOf(b.start).Y;
        int h=b.headerEnd<renderedText.Length?PositionOf(b.headerEnd+1).Y-y:mono.Height;
        if(y<0||h<=Px(10)||!TabBounds(b.label,y,box.ClientSize.Width,h).Contains(pt))return false;
        if(!open)return true;
        editingBlock=b;
        languageInput.BackColor=Tone(paper,accent,5);
        languageInput.ForeColor=accent;
        languageFrame.BackColor=accent;
        languageInput.Text=b.label;
        editingLanguage=true;
        PositionLanguageInput();
        languageFrame.Show();
        languageFrame.BringToFront();
        languageInput.Focus();
        languageInput.SelectAll();
        return true;
    }
    void FinishLanguage(bool accept){
        if(!editingLanguage)return;
        editingLanguage=false;
        languageFrame.Hide();
        var b=editingBlock;
        string value=languageInput.Text.Trim();
        if(!accept||value==b.label||value.Length==0||value[0]=='~'||
            System.Text.RegularExpressions.Regex.IsMatch(value,@"[\s\x60]")||
            box.Text!=renderedText)return;
        // 仅替换语言名，保留围栏类型、缩进、参数、代码和滚动位置。
        Point scroll=ScrollPosition();
        int pos=box.SelectionStart;
        Record(renderedText);
        box.Select(b.labelStart,b.label.Length);
        box.SelectedText=value;
        if(pos>=b.labelStart+b.label.Length)pos+=value.Length-b.label.Length;
        else if(pos>b.labelStart)pos=b.labelStart;
        box.Select(pos,0);
        timer.Stop();
        Record();
        FormatDoc();
        SendMessage(box.Handle,0x4de,IntPtr.Zero,ref scroll);
    }
}
