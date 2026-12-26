// PineNote · 合成笔记的排版基准，仅由测试程序编译。
#if TEST
using System;
using System.Diagnostics;
using System.Drawing;
using System.Text;
using System.Windows.Forms;

partial class Pine {
    bool benchmarking;
    protected override bool ShowWithoutActivation{get{return benchmarking;}}

    static string SyntheticText(string sample,int repeat){
        var text=new StringBuilder(sample.Length*repeat);
        for(int i=0;i<repeat;i++)text.Append(sample);
        return text.ToString();
    }

    // 在与日常编辑相同的 RichEdit 上测量，关闭轻量模式以覆盖混合排版。
    void BenchmarkEditor(){
        benchmarking=true;
        ShowInTaskbar=false;
        StartPosition=FormStartPosition.Manual;
        Location=new Point(-20000,-20000);
        ClientSize=new Size(Px(1080),Px(760));
        Show();
        Application.DoEvents();
        opt.literal=false;
        opt.fast=false;
        plain=false;
        const string paragraph="## 标题\n普通正文需要编辑的段落\n下面还有 **强调** 和 `code`。\n";
        const string codeSample=paragraph+"- [ ] 预备\n- [x] 完成\n```cpp\nint len = size + 1;\n```\n";
        const string table="| 名称 | 数量 |\n| :--- | ---: |\n| 例子 | 100 |\n";
        Console.WriteLine("Editor {0}x{1} dpi {2}",box.Width,box.Height,Math.Round(scale*96));
        BenchmarkSample("warmup",SyntheticText(codeSample+table,2),3);
        BenchmarkSample("prose",SyntheticText(paragraph,180),15);
        BenchmarkSample("code",SyntheticText(codeSample,64),15);
        BenchmarkSample("tables",SyntheticText(codeSample+table,24),15);
        BenchmarkSample("operators",SyntheticText(codeSample.Replace("+ 1","| 1"),32),9);
        opt.fast=true;
        BenchmarkSample("source",SyntheticText(paragraph,4000),9);
        BenchmarkSample("source-lines",SyntheticText(paragraph,4000),9,"\n");
        var unique=new StringBuilder();
        for(int j=0;j<4000;j++)unique.Append("## 章节 ").Append(j).Append("\n普通正文\n");
        BenchmarkSample("unique-headings",unique.ToString(),5,"\n");
        BenchmarkHistory();
        TestMixedEdits();
        Console.WriteLine("BENCHMARK PASS");
    }

    void BenchmarkHistory(){
        // 同一份长文按下 100 次单字输入后，统计撤销所持有的 UTF-16 字符数。
        string text=SyntheticText("abcdefghijklmnopqrstuvwxyz0123456789XYZ\n",10000);
        SetDoc("",text);
        int mid=text.Length/2;
        var sw=Stopwatch.StartNew();
        for(int j=0;j<100;j++){
            text=text.Insert(mid+j,"字");
            history.Remember(text,mid+j+1);
        }
        sw.Stop();
        if(history.UndoCount!=99||history.RetainedChars!=text.Length+99)
            throw new Exception("long document history size");
        Console.WriteLine("history current={0} undo={1} retained_chars={2} record100={3:F1}ms",
            text.Length,history.UndoCount,history.RetainedChars,sw.Elapsed.TotalMilliseconds);
    }

    void BenchmarkSample(string name,string text,int samples,string insert="字"){
        double[] open=new double[3],edit=new double[samples];
        var sw=new Stopwatch();
        for(int i=0;i<open.Length;i++){
            sw.Restart();
            SetDoc("",text);
            sw.Stop();
            open[i]=sw.Elapsed.TotalMilliseconds;
            if(box.Text!=text)throw new Exception(name+" open text mismatch");
            Application.DoEvents();
        }
        int hits=0;
        string expected=text;
        for(int i=0;i<samples;i++){
            // 在开头和中段轮流插入，避免仅测最后一段的特殊情况。
            int at=expected.IndexOf("正文",i%2==0?0:expected.Length/2,StringComparison.Ordinal);
            if(at<0)throw new Exception(name+" missing paragraph");
            box.Select(at,0);
            active=true;
            sw.Restart();
            box.SelectedText=insert;
            timer.Stop();
            string value=box.Text;
            Record(value);
            if(TryBodyEdit(value))hits++;
            else FormatDoc(value);
            sw.Stop();
            edit[i]=sw.Elapsed.TotalMilliseconds;
            expected=expected.Insert(at,insert);
            if(box.Text!=expected||renderedText!=expected||box.SelectionStart!=at+insert.Length)
                throw new Exception(name+" edit text or selection mismatch");
            Application.DoEvents();
        }
        Array.Sort(open);
        Array.Sort(edit);
        Console.WriteLine("{0} chars={1} open_p50={2:F1}ms edit_p50={3:F1}ms edit_max={4:F1}ms incremental={5}/{6}",
            name,text.Length,open[1],edit[samples/2],edit[samples-1],hits,samples);
    }
}
#endif
