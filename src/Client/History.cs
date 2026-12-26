// PineNote · 当前正文只保留一份，撤销和重做记录每次替换的片段。
using System;
using System.Collections.Generic;

partial class Pine {
    // 撤销记录和局部排版共用 UTF-16 范围，末尾下标不包含在替换片段内。
    struct EditSpan {
        public int start,oldEnd,newEnd;
        public static EditSpan Locate(string old,string value,int pos){
            // 单次插入、删除通常结束于光标处。先验证两端，替换或移动过光标时再逐字定位。
            int end=pos;
            int previous=old.Length-(value.Length-end);
            int at=Math.Min(previous,end);
            if(at<0||end>value.Length||old.Length==value.Length||
                String.CompareOrdinal(old,0,value,0,at)!=0||
                String.CompareOrdinal(old,previous,value,end,value.Length-end)!=0){
                at=0;
                previous=old.Length;
                end=value.Length;
                int limit=Math.Min(previous,end);
                while(at<limit&&old[at]==value[at])at++;
                while(previous>at&&end>at&&old[previous-1]==value[end-1]){previous--;end--;}
            }
            return new EditSpan{start=at,oldEnd=previous,newEnd=end};
        }
    }

    sealed class EditHistory {
        // 延续原先最多 100 个状态和 800 万字符的上限，超大修改仍可撤回最近两步。
        const int MaxChanges=99;
        const int MaxChars=8000000;
        sealed class Change {
            public int start,previousPos,nextPos;
            public string removed,inserted;
            public long Weight{get{return (long)removed.Length+inserted.Length;}}
        }
        readonly List<Change> changes=new List<Change>();
        long chars;
        int cursor;
        public string Text{get;private set;}
        public int Position{get;private set;}

        public void Reset(string value,int pos){
            changes.Clear();
            chars=cursor=0;
            Text=value;
            Position=pos;
        }

        public void Remember(string value,int pos){
            if(Text==null){Reset(value,pos);return;}
            if(Text==value)return;
            EditSpan span=EditSpan.Locate(Text,value,pos);
            var edit=new Change{
                start=span.start,previousPos=Position,nextPos=pos,
                removed=Text.Substring(span.start,span.oldEnd-span.start),
                inserted=value.Substring(span.start,span.newEnd-span.start)
            };
            // 撤销后输入新内容，清除旧分支并同步扣除其实际占用。
            for(int j=cursor;j<changes.Count;j++)chars-=changes[j].Weight;
            changes.RemoveRange(cursor,changes.Count-cursor);
            changes.Add(edit);
            chars+=edit.Weight;
            while(changes.Count>MaxChanges||(changes.Count>2&&chars+value.Length>MaxChars)){
                chars-=changes[0].Weight;
                changes.RemoveAt(0);
            }
            cursor=changes.Count;
            Text=value;
            Position=pos;
        }

        public bool Move(int direction){
            bool undo=direction<0;
            int index=undo?cursor-1:cursor;
            if(index<0||index>=changes.Count)return false;
            var edit=changes[index];
            string remove=undo?edit.inserted:edit.removed;
            string insert=undo?edit.removed:edit.inserted;
            string value=Text;
            if(remove.Length!=0)value=value.Remove(edit.start,remove.Length);
            if(insert.Length!=0)value=value.Insert(edit.start,insert);
            Text=value;
            Position=undo?edit.previousPos:edit.nextPos;
            cursor+=undo?-1:1;
            return true;
        }
#if TEST
        public int UndoCount{get{return cursor;}}
        public long RetainedChars{get{return chars+Text.Length;}}
#endif
    }

    readonly EditHistory history=new EditHistory();
    void Record(string snapshot=null){
        history.Remember(snapshot??box.Text,box.SelectionStart);
    }
    void Step(int dir){
        Record();
        if(!history.Move(dir))return;
        // 恢复操作本身不算一次新输入，也不应在定时器里再次全文排版。
        timer.Stop();
        painting=true;
        try{
            box.Text=history.Text;
            box.Select(history.Position,0);
            box.ScrollToCaret();
        }finally{painting=false;}
        FormatDoc(history.Text);
    }
}
