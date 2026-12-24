// PineNote · 后台读取与首屏预览
using System;
using System.IO;
using System.Text;
using System.Threading;
using System.Threading.Tasks;
using System.Windows.Forms;

partial class Pine {
    CancellationTokenSource loading;
    Label preview;

    // 按字符分块读取，保留 UTF-8 BOM，拒绝无效字节和二进制内容。
    static string ReadChunks(string file,CancellationToken token,Action<string> first){
        using(var reader=new StreamReader(file,new UTF8Encoding(false,true),false,16384)){
            var chars=new char[32768];
            var result=new StringBuilder();
            while(true){
                token.ThrowIfCancellationRequested();
                int n=reader.Read(chars,0,result.Length==0?4096:chars.Length);
                if(n==0)break;
                if(Array.IndexOf(chars,'\0',0,n)>=0)throw new IOException("仅支持 UTF-8 文本文件。");
                result.Append(chars,0,n);
                if(result.Length==4096&&first!=null){
                    first(result.ToString(0,char.IsHighSurrogate(chars[n-1])?n-1:n));
                    first=null;
                }
            }
            return result.ToString();
        }
    }
    void StopLoading(){
        if(loading==null)return;
        loading.Cancel();
        loading=null;
        if(preview!=null){preview.Dispose();preview=null;}
        bar.Enabled=box.Enabled=outline.Enabled=true;
        UpdateState();
    }
    async void LoadDoc(string file){
        try{await OpenFileAsync(file);}
        catch(Exception ex){if(!IsDisposed)MessageBox.Show(this,"无法打开 UTF-8 文档。\n"+ex.Message);}
    }
    Task OpenFileAsync(string file){
        StopLoading();
        string full=Path.GetFullPath(file);
        var done=new TaskCompletionSource<bool>();
        var request=new CancellationTokenSource();
        loading=request;
        bar.Enabled=box.Enabled=outline.Enabled=false;
        status.Text="正在读取 "+Path.GetFileName(full)+"    Esc 取消";
        var token=request.Token;
        // 显式投递到窗体线程，启动阶段也不依赖默认同步上下文。
        Task.Run(delegate{
            string value=null;
            Exception error=null;
            try{
                value=ReadChunks(full,token,head=>BeginInvoke((Action)delegate{
                    if(loading!=request||IsDisposed)return;
                    preview=new Label{AutoSize=false,UseMnemonic=false,Font=normal,
                        ForeColor=ink,BackColor=paper,Bounds=box.Bounds,
                        Anchor=AnchorStyles.Left|AnchorStyles.Right|AnchorStyles.Top|AnchorStyles.Bottom,
                        Text=head.TrimStart('\uFEFF')};
                    editorPage.Controls.Add(preview);
                    preview.BringToFront();
                    preview.Refresh();
                }));
            }catch(Exception ex){error=ex;}
            try{
                BeginInvoke((Action)delegate{
                    bool current=loading==request&&!IsDisposed;
                    try{
                        if(current&&error==null)SetDoc(full,value);
                    }catch(Exception ex){error=ex;}
                    finally{
                        if(current){StopLoading();box.Focus();}
                        request.Dispose();
                    }
                    if(current&&error!=null)done.TrySetException(error);
                    else done.TrySetResult(current);
                });
            }catch(InvalidOperationException){
                request.Dispose();
                done.TrySetResult(false);
            }
        });
        return done.Task;
    }
}