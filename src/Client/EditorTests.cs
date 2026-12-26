// PineNote · 编辑器增量排版与完整排版的对照测试。
#if TEST
using System;
using System.Drawing;
using System.IO;
using System.Text;

partial class Pine {
    string LayoutIndex(){
        var s=new StringBuilder();
        foreach(int place in places)s.Append('H').Append(place);
        foreach(var h in headings)s.Append('C').Append(h.content).Append('/').Append(h.name);
        foreach(var p in ranges)s.Append('R').Append(p);
        foreach(var p in hiddenRuns)s.Append('V').Append(p);
        foreach(var p in marks){
            s.Append('M').Append(p.Key);
            foreach(var part in p.Value)s.Append(part);
        }
        foreach(var b in blocks)s.AppendFormat("B{0},{1},{2},{3},{4},{5},{6}",
            b.start,b.close,b.end,b.id,b.headerEnd,b.labelStart,b.label);
        foreach(var row in rows)s.AppendFormat("T{0},{1},{2}",row.start,row.next,row.height);
        foreach(var t in tasks){
            s.Append('X').Append(t);
            if(taskLabels.ContainsKey(t.X))s.Append(taskLabels[t.X]);
        }
        return s.Append('L').Append(taskLabels.Count).ToString();
    }

    void CompareBodyEdit(int at,int length,string insert){
        string expected=box.Text.Remove(at,length).Insert(at,insert);
        box.Select(at,length);
        box.SelectedText=insert;
        timer.Stop();
        reveal.Stop();
        active=false;
        if(!TryBodyEdit(box.Text)||renderedText!=expected||box.SelectionStart!=at+insert.Length)
            throw new Exception("incremental edit "+at);
        string index=LayoutIndex();
        FormatDoc();
        if(LayoutIndex()!=index||box.Text!=expected)throw new Exception("layout index mismatch "+at);
    }

    void TestBatchMedia(){
        string dir=Environment.GetEnvironmentVariable("PINE_DATA");
        Directory.CreateDirectory(dir);
        string png=Path.Combine(dir,"sample-media.png");
        using(var tile=new Bitmap(134,105))tile.Save(png,System.Drawing.Imaging.ImageFormat.Png);
        string sample="## 标题\n- [x] 已完成\n```cs\nint flags = a | b;\n```\n"+
            "| 名称 | 图片 |\n| --- | --- |\n| 正文 | ![单元格](sample-media.png) |\n"+
            "![独立](sample-media.png)\n- [ ] 待办\n普通正文 **强调**\n";
        string text=SyntheticText(sample,9);
        if(text.Length<1000)throw new Exception("batch fixture too short");
        SetDoc(Path.Combine(dir,"test.md"),text);
        if(rows.Count!=27||rows[1].images[1]!=png||rows[2].images[0]!=png||blocks.Count!=9)
            throw new Exception("batch media parse");
        var index=LayoutIndex();
        int[] heights=new int[rows.Count];
        for(int j=0;j<rows.Count;j++){
            int pos=rows[j].start;
            int next=text.IndexOf('\n',pos)+1;
            heights[j]=PositionOf(next).Y-PositionOf(pos).Y;
        }
        box.Select(text.IndexOf("已完成",StringComparison.Ordinal),1);
        if(!box.SelectionFont.Strikeout)throw new Exception("completed task strikeout");
        box.Select(text.IndexOf("待办",StringComparison.Ordinal),1);
        if(box.SelectionFont.Strikeout||Math.Abs(box.SelectionIndent-Px(48))>1)
            throw new Exception("task after image");
        box.Select(text.IndexOf("int flags",StringComparison.Ordinal),1);
        if(Math.Abs(box.SelectionIndent-Px(15))>1||Math.Abs(box.SelectionRightIndent-Px(15))>1)
            throw new Exception("code indent");
        box.Select(0,0);
        active=false;
        FormatDoc(text,true);
        if(box.Text!=text||LayoutIndex()!=index)throw new Exception("native batch mismatch");
        for(int j=0;j<rows.Count;j++){
            int pos=rows[j].start;
            int next=text.IndexOf('\n',pos)+1;
            int native=PositionOf(next).Y-PositionOf(pos).Y;
            if(Math.Abs(heights[j]-native)>1||heights[j]<rows[j].height-Px(8))
                throw new Exception("row "+j+" height "+heights[j]+" native "+native+" target "+rows[j].height);
        }
        SetDoc("","");
        File.Delete(png);
        Console.WriteLine("BATCH MEDIA PASS");
    }

    void TestHistory(){
        var journal=new EditHistory();
        var random=new Random(1659);
        var states=new string[80];
        var positions=new int[80];
        states[0]="重复重复\n# 标题\n\t正文";
        journal.Reset(states[0],0);
        string[] insertions={"甲","\n新段落\n","替换","重复","**加粗**","🙂",""};
        for(int j=1;j<states.Length;j++){
            string old=states[j-1];
            int at=random.Next(old.Length+1);
            int count=random.Next(Math.Min(6,old.Length-at)+1);
            string insert=insertions[random.Next(insertions.Length)];
            if(old.Substring(at,count)==insert)insert+="乙";
            states[j]=old.Remove(at,count).Insert(at,insert);
            positions[j]=j%3==0?random.Next(states[j].Length+1):at+insert.Length;
            journal.Remember(states[j],positions[j]);
        }
        for(int j=states.Length-2;j>=0;j--){
            if(!journal.Move(-1)||journal.Text!=states[j]||journal.Position!=positions[j])
                throw new Exception("undo "+j);
        }
        if(journal.Move(-1))throw new Exception("undo lower bound");
        for(int j=1;j<states.Length;j++){
            if(!journal.Move(1)||journal.Text!=states[j]||journal.Position!=positions[j])
                throw new Exception("redo "+j);
        }
        if(journal.Move(1))throw new Exception("redo upper bound");
        journal.Move(-1);
        string branch=journal.Text+"新";
        journal.Remember(branch,branch.Length);
        if(journal.Move(1)||!journal.Move(-1)||journal.Text!=states[states.Length-2])
            throw new Exception("redo branch");
        journal.Reset("",0);
        if(journal.Move(-1)||journal.Move(1)||journal.RetainedChars!=0)throw new Exception("reset");
        for(int n=0;n<6;n++)journal.Remember(new string((char)('a'+n),1000000),n);
        if(journal.RetainedChars>8000000||journal.UndoCount!=3)throw new Exception("history budget");

        SetDoc("","正文\n- [x] 任务\n```cs\n正文\n```");
        box.Select(1,0);
        box.SelectedText="输入";
        string inserted=box.Text;
        Step(-1);
        if(box.Text!=baseline||timer.Enabled||blocks.Count!=1||tasks.Count!=1)throw new Exception("editor undo");
        Step(1);
        if(box.Text!=inserted||box.SelectionStart!=3||timer.Enabled)throw new Exception("editor redo");
        Step(-1);
        box.Select(0,2);
        box.SelectedText="替换\n换行";
        string replaced=box.Text;
        Step(1);
        if(box.Text!=replaced)throw new Exception("editor branch");
        Step(-1);
        if(box.Text!=baseline||blocks[0].start!=baseline.IndexOf("```",StringComparison.Ordinal))
            throw new Exception("editor multiline undo");
        Console.WriteLine("DELTA HISTORY PASS");
    }

    void TestSourceEdits(){
        plain=true;
        SetDoc("","上段\n普通正文\n## 标题\n```md\n# 忽略\n代码体\n```\n### 下一节\n");
        CompareBodyEdit(1,0,"\n");
        CompareBodyEdit(1,1,"");
        CompareBodyEdit(0,2,"粘贴\n第二行\n- [ ] 任务 | 值");
        CompareBodyEdit(box.Text.IndexOf("代码体",StringComparison.Ordinal),0,"代码\n");
        CompareBodyEdit(box.Text.Length,0,"末段\n");
        if(places.Count!=2||places[1]!=box.Text.IndexOf("### 下一节",StringComparison.Ordinal))
            throw new Exception("multiline source outline");
        int title=places[0],fence=box.Text.IndexOf("```",StringComparison.Ordinal);
        foreach(string value in new[]{box.Text.Insert(title+3,"改"),box.Text.Remove(title-1,1),
                box.Text.Remove(fence,1),box.Text.Insert(0,"~~~\n"),box.Text.Insert(1,"\n# 标题")}){
            if(TryBodyEdit(value))throw new Exception("source structural fallback");
        }
        plain=false;
        SetDoc("","");
        Console.WriteLine("SOURCE EDIT PASS");
    }

    // 比较同一视口在正常、组字、等待排版三种状态下的附加绘制。
    void TestOverlayStability(){
        SetDoc("","普通正文\n~~~cs\nint value;\n~~~\n- [ ] 任务\n| A | B |\n|---|---|\n| 1 | 2 |\n表后正文");
        box.Select(0,0);
        timer.Stop();
        using(var expected=new Bitmap(box.Width,box.Height))
        using(var current=new Bitmap(box.Width,box.Height))
        using(var before=Graphics.FromImage(expected))
        using(var after=Graphics.FromImage(current)){
            before.Clear(paper);
            box.overlay(before);
            if(visibleCode.Count<3||visibleTasks.Count!=1||visibleCells.Count!=4)
                throw new Exception("mixed overlay missing");
            try{
                for(int mode=0;mode<2;mode++){
                    box.composing=mode==0;
                    if(mode==1)timer.Start();
                    after.Clear(paper);
                    box.overlay(after);
                    for(int y=0;y<box.Height;y+=4)
                        for(int x=0;x<box.Width;x+=5)
                            if(expected.GetPixel(x,y)!=current.GetPixel(x,y))
                                throw new Exception("input overlay changed "+mode);
                }
            }finally{box.composing=false;timer.Stop();}
        }
        Console.WriteLine("MIXED IME OVERLAY PASS");
    }
    void TestInputStability(){
        TestOverlayStability();
        SetDoc("","连续输入");
        box.Focus();
        box.Select(box.TextLength,0);
        var context=box.HasInputContext();
        if(!context)throw new Exception("missing input context");
        CaptionMessage(box.Handle,0x10D,IntPtr.Zero,IntPtr.Zero);
        if(!box.composing)throw new Exception("IME start");
        box.SelectedText="中文";
        var watch=System.Diagnostics.Stopwatch.StartNew();
        while(watch.ElapsedMilliseconds<250){System.Windows.Forms.Application.DoEvents();System.Threading.Thread.Sleep(5);}
        if(!box.composing||renderedText!="连续输入")throw new Exception("IME interrupted");
        CaptionMessage(box.Handle,0x10E,IntPtr.Zero,IntPtr.Zero);
        if(box.composing)throw new Exception("IME end");
        CaptionMessage(box.Handle,0x102,(IntPtr)'a',IntPtr.Zero);
        int changes=0;
        EventHandler changed=delegate{changes++;};
        box.SelectionChanged+=changed;
        watch.Restart();
        while(watch.ElapsedMilliseconds<350){System.Windows.Forms.Application.DoEvents();System.Threading.Thread.Sleep(5);}
        box.SelectionChanged-=changed;
        if(changes!=0||box.Text!="连续输入中文a"||renderedText!=box.Text||box.SelectionStart!=box.Text.Length)
            throw new Exception("input stability "+changes+" "+box.Text);
        Console.WriteLine("IME CONTEXT + INPUT STABILITY PASS");
    }
    void TestMixedEdits(){
        string note="开始正文\n## 章节 **一**\n- [x] 已完成\n- [ ] 未完成\n```cs\n简单内容\n```\n"+
            "中间正文\n| 标题 | 列 |\n| --- | --- |\n| 值 | 值 |\n![说明](missing.png)\n"+
            "### 二\n下一段 `inline` 和 [文档](local.md)\n~~~cpp\n未结束";
        foreach(bool literal in new[]{false,true}){
            opt.literal=literal;
            SetDoc("",note);
            CompareBodyEdit(0,0,"中英文 Foo. 12:30! ");
            CompareBodyEdit(0,box.Text.IndexOf("开始",StringComparison.Ordinal),"");
            CompareBodyEdit(box.Text.IndexOf("中间",StringComparison.Ordinal)+1,1,"段");
            CompareBodyEdit(0,4,"");
            CompareBodyEdit(0,0,"继续");
            foreach(string before in new[]{"简单内容","未结束","已完成","章节","标题","说明","inline"}){
                int pos=box.Text.IndexOf(before,StringComparison.Ordinal);
                if(TryBodyEdit(box.Text.Insert(pos,"字")))throw new Exception("special line "+before);
            }
            foreach(string prefixText in new[]{"# ","- ","1. ","> ","***","\n","- [ ] ","~~~","| "}){
                if(TryBodyEdit(prefixText+box.Text))throw new Exception("structure "+prefixText);
            }
        }
        opt.literal=false;
        SetDoc("","");
        CompareBodyEdit(0,0,"Test");
        CompareBodyEdit(0,4,"");
        Console.WriteLine("MIXED EDIT INDEX PASS");
        TestBatchMedia();
        TestHistory();
        TestSourceEdits();
        TestInputStability();
    }
}
#endif
