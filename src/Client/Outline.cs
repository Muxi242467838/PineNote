using System;
using System.Drawing;
using System.Collections.Generic;
using System.Windows.Forms;

partial class Pine {
    // 标题与滑轨在同一个缓冲区绘制，滚动时只遍历可见行。
    sealed class OutlineView:Control {
        public Pine host;
        public readonly List<object> Items=new List<object>();
        public object SelectedItem{get{return selected>=0&&selected<Items.Count?Items[selected]:null;}}
        public void ResetList(){selected=-1;tops=null;Items.Clear();}
        public int ItemHeight=36,offset;
        int drag=-1,selected=-1;
        public event EventHandler SelectedIndexChanged;
        public int SelectedIndex {
            get{return selected;}
            set{
                if(value<0||value>=Items.Count)return;
                selected=value;Invalidate();
                if(SelectedIndexChanged!=null)SelectedIndexChanged(this,EventArgs.Empty);
            }
        }
        public OutlineView(){
            DoubleBuffered=true;
            ResizeRedraw=true;
            AccessibleRole=AccessibleRole.List;
        }
        // 大纲使用累计行高，文件列表继续使用等高行。
        int[] tops;
        public void MeasureRows(){
            tops=new int[Items.Count+1];
            using(var g=CreateGraphics()){
                Heading last=null;
                for(int i=0;i<Items.Count;i++){
                    var item=(Heading)Items[i];
                    if(last!=null&&item.level==last.level&&item.name==last.name)item.height=last.height;
                    tops[i+1]=tops[i]+host.HeadingHeight(item,g);
                    last=item;
                }
            }
        }
        int TopOf(int i){return tops==null?i*ItemHeight:tops[i];}
        int Total{get{return TopOf(Items.Count);}}
        int RowAt(int y){
            if(y<0||y>=Total)return -1;
            if(tops==null)return y/ItemHeight;
            int i=Array.BinarySearch(tops,y);
            return i>=0?i:~i-1;
        }
        int Edge{get{return Width-(Total>Height?SystemInformation.VerticalScrollBarWidth:0);}}
        Rectangle Thumb(){
            return host.PixelThumb(new Rectangle(Edge,0,Width-Edge,Height),Height,Total,offset);
        }
        public int IndexFromPoint(Point pt){
            if(!ClientRectangle.Contains(pt)||pt.X>=Edge)return -1;
            int index=RowAt(offset+pt.Y);
            return index<Items.Count?index:-1;
        }
        public void ScrollTo(int y){
            offset=Math.Max(0,Math.Min(Total-Height,y));
            if(host!=null&&this==host.outline)host.hover=IndexFromPoint(PointToClient(MousePosition));
            Invalidate();
        }
        protected override void OnResize(EventArgs e){
            base.OnResize(e);
            if(host!=null)ScrollTo(offset);
        }
        protected override void OnPaint(PaintEventArgs e){
            if(host==null)return;
            for(int i=RowAt(offset);i>=0&&i<Items.Count;i++){
                int y=TopOf(i)-offset;
                if(y>=Height)break;
                var bounds=new Rectangle(0,y,Edge,TopOf(i+1)-TopOf(i));
                var args=new DrawItemEventArgs(e.Graphics,Font,bounds,i,DrawItemState.None);
                if(this==host.outline)host.DrawHeading(this,args);else host.PaintCard(this,args);
            }
            if(Total>Height)host.DrawRail(e.Graphics,Thumb(),Height,drag>=0,host.paper);
        }
        protected override void OnMouseWheel(MouseEventArgs e){
            int lines=SystemInformation.MouseWheelScrollLines;
            int step=lines<0?Height:lines*ItemHeight;
            ScrollTo(offset-(int)Math.Round(step*(double)e.Delta/120));
            base.OnMouseWheel(e);
        }
        void DragTo(int y){
            int span=Math.Max(1,Height-Thumb().Height);
            ScrollTo((int)Math.Round(Math.Max(0,Math.Min(span,y-drag))*(double)(Total-Height)/span));
        }
        protected override void OnMouseDown(MouseEventArgs e){
            base.OnMouseDown(e);
            if(e.Button!=MouseButtons.Left)return;
            if(e.X<Edge){
                int row=IndexFromPoint(e.Location);
                if(this==host.outline&&host.ToggleHeading(row,e.X))return;
                SelectedIndex=row;
                return;
            }
            var r=Thumb();
            drag=e.Y>=r.Y&&e.Y<r.Bottom?e.Y-r.Y:r.Height/2;
            Capture=true;
            DragTo(e.Y);
        }
        protected override void OnMouseMove(MouseEventArgs e){
            if(drag>=0)DragTo(e.Y);
            else base.OnMouseMove(e);
            Cursor=e.X>=Edge||IndexFromPoint(e.Location)>=0?Paper.SystemHand:Cursors.Default;
        }
        protected override void OnMouseCaptureChanged(EventArgs e){
            if(!Capture){drag=-1;Invalidate();}
            base.OnMouseCaptureChanged(e);
        }
        protected override bool IsInputKey(Keys key){
            return (key>=Keys.PageUp&&key<=Keys.Down)||base.IsInputKey(key);
        }
        protected override void OnKeyDown(KeyEventArgs e){
            if(Items.Count==0)return;
            int i=this==host.outline?host.section:selected;
            switch(e.KeyCode){
                case Keys.Up:i--;break;
                case Keys.Down:i++;break;
                case Keys.Home:i=0;break;
                case Keys.End:i=Items.Count-1;break;
                case Keys.PageUp:i=RowAt(Math.Max(0,TopOf(Math.Max(0,i))-Height));break;
                case Keys.PageDown:i=RowAt(Math.Min(Total-1,TopOf(Math.Max(0,i))+Height));break;
                default:base.OnKeyDown(e);return;
            }
            i=Math.Max(0,Math.Min(i,Items.Count-1));
            if(TopOf(i)<offset||TopOf(i+1)-TopOf(i)>Height)ScrollTo(TopOf(i));
            else if(TopOf(i+1)>offset+Height)ScrollTo(TopOf(i+1)-Height);
            SelectedIndex=i;
            e.Handled=true;
        }
    }
}
