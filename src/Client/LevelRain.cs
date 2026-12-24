using System;
using System.Diagnostics;
using System.Drawing;
using System.Windows.Forms;

partial class Pine {
    LevelRain celebration;
    void Celebrate(long level,int medal=-1){
        if(!Visible||WindowState==FormWindowState.Minimized||IsDisposed)return;
        if(celebration==null){
            celebration=new LevelRain(Screen.FromControl(this).Bounds,Px(2),level);
            celebration.FormClosed+=delegate{celebration=null;};
        }
        celebration.Enqueue(level,medal<0?null:medals[medal],medal<0?null:medalMarks[medal].Split('/'));
        if(!celebration.Visible)celebration.Show(this);
    }

    // 窗口归编辑器所有，透明处和星星本身均允许点击穿透。
    sealed class LevelRain:Form {
        struct Star {
            public double x,delay,duration,drift,phase;
            public int pixel;
            public Color color;
        }
        static readonly string[] star={
            ".....#.....","....#+#....","....#+#....","####+++####",
            "#+++++++++#",".#+++++++#.","..#+++++#..","..#+++++#..",
            ".#+++#+++#.",".#+##.##+#.",".##.....##."};
        static readonly Color gold=Color.FromArgb(255,201,60);
        static readonly Color outline=Color.FromArgb(129,79,30);
        static readonly Color shadow=Color.FromArgb(42,52,78);
        static readonly Color shine=Color.FromArgb(255,250,192);
        readonly Star[] stars;
        readonly int unit;
        sealed class Banner {
            public string text;
            public string[] badge;
            public double start,end;
        }
        readonly System.Collections.Generic.Queue<Banner> banners=new System.Collections.Generic.Queue<Banner>();
        readonly Font titleFont;
        readonly Font captionFont;
        double nextStart,finish=2.85;
        // 同一次输入只下一场星雨，等级与成就依次出现。
        public void Enqueue(long level,string name,string[] badge){
            double start=Math.Max(nextStart,elapsed.Elapsed.TotalSeconds);
            double end=start+(badge==null?1.65:2.1);
            banners.Enqueue(new Banner{text=name??"LV"+level,badge=badge,start=start,end=end});
            nextStart=end;
            finish=Math.Max(finish,end);
        }
#if TEST
        public string[] PendingTitles(){
            return Array.ConvertAll(banners.ToArray(),item=>item.text);
        }
#endif
        readonly Timer clock=new Timer{Interval=16};
        readonly Stopwatch elapsed=new Stopwatch();
        protected override bool ShowWithoutActivation{get{return true;}}
        protected override CreateParams CreateParams{
            get{
                var cp=base.CreateParams;
                // WS_EX_LAYERED、WS_EX_TRANSPARENT、WS_EX_NOACTIVATE。
                cp.ExStyle|=0x80000|0x20|0x08000000;
                return cp;
            }
        }
        public LevelRain(Rectangle screen,int pixel,long level){
            unit=Math.Max(1,pixel);
            titleFont=new Font("Microsoft YaHei UI",unit*9,FontStyle.Bold,GraphicsUnit.Pixel);
            captionFont=new Font("Microsoft YaHei UI",unit*6,FontStyle.Bold,GraphicsUnit.Pixel);
            FormBorderStyle=FormBorderStyle.None;
            ShowInTaskbar=false;
            StartPosition=FormStartPosition.Manual;
            AutoScaleMode=AutoScaleMode.None;
            Bounds=screen;
            BackColor=TransparencyKey=Color.Magenta;
            DoubleBuffered=true;
            var random=new Random();
            stars=new Star[Math.Min(38,10+(int)(4*Math.Log(level,2)))];
            // 分列随机取点，同时错开落下的时间，避免低等级时星星挤在一起。
            for(int i=0;i<stars.Length;i++){
                stars[i]=new Star{
                    x=(i+0.14+random.NextDouble()*0.72)/stars.Length,
                    delay=random.NextDouble()*0.68,duration=1.42+random.NextDouble()*0.72,
                    drift=(3+random.NextDouble()*7)*unit,phase=random.NextDouble()*Math.PI*2,
                    pixel=Math.Max(1,unit+random.Next(-1,2)),
                    color=i%3==0?Color.FromArgb(255,225,107):gold
                };
            }
            clock.Tick+=delegate{
                if(elapsed.Elapsed.TotalSeconds>=finish){Close();return;}
                Invalidate();
            };
        }
        protected override void OnShown(EventArgs e){
            base.OnShown(e);
            elapsed.Start();
            clock.Start();
        }
        protected override void Dispose(bool disposing){
            if(disposing){
                clock.Dispose();
                if(titleFont!=null)titleFont.Dispose();
                if(captionFont!=null)captionFont.Dispose();
            }
            base.Dispose(disposing);
        }
        protected override void OnPaint(PaintEventArgs e){
            Render(e.Graphics,elapsed.Elapsed.TotalSeconds);
        }
        // 以真实时间计算轨迹，编辑器忙时也不会延长动画。
        public void Render(Graphics g,double seconds){
            foreach(var item in stars){
                double t=(seconds-item.delay)/item.duration;
                if(t<0||t>=1)continue;
                int size=11*item.pixel;
                int x=(int)(item.x*ClientSize.Width+item.drift*Math.Sin(t*5+item.phase))-size/2;
                int y=(int)((ClientSize.Height+size)*(.58*t+.42*t*t))-size;
                var rect=new Rectangle(Math.Max(0,Math.Min(ClientSize.Width-size,x)),y,size,size);
                DrawSprite(g,star,rect,item.pixel,outline,item.color);
                if(Math.Sin(seconds*9+item.phase)>.36){
                    using(var brush=new SolidBrush(shine))
                        g.FillRectangle(brush,rect.X+4*item.pixel,y+3*item.pixel,item.pixel,item.pixel*2);
                }
            }
            while(banners.Count>0&&seconds>=banners.Peek().end)banners.Dequeue();
            if(banners.Count==0)return;
            var banner=banners.Peek();
            double age=seconds-banner.start;
            if(age<.08)return;
            double inTime=Math.Min(1,(age-.08)/.24);
            double outTime=Math.Max(0,1-(banner.end-seconds)/.29);
            int u=unit*2;
            bool medal=banner.badge!=null;
            int w=medal?unit*76:GlyphWidth(banner.text)*u;
            int cx=ClientSize.Width/2;
            int cy=ClientSize.Height/6+(int)(unit*(10*Math.Pow(1-inTime,2)-9*outTime*outTime));
            int halfHeight=medal?unit*16:5*u;
            var box=new Rectangle(cx-w/2-4*u,cy-halfHeight,w+8*u,halfHeight*2);
            PixelFace(g,box,u,shadow);
            box.Inflate(-unit,-unit);
            PixelFace(g,box,u,gold);
            box.Inflate(-unit,-unit);
            PixelFace(g,box,u,shadow);
            if(medal){
                int left=cx-w/2;
                var icon=new Rectangle(left,cy-11*unit,22*unit,22*unit);
                PixelFace(g,icon,unit*2,gold);
                DrawSprite(g,banner.badge,icon,unit*2,shadow,shadow);
                var flags=TextFormatFlags.NoPadding|TextFormatFlags.SingleLine|TextFormatFlags.VerticalCenter;
                var line=new Rectangle(left+27*unit,cy-11*unit,50*unit,9*unit);
                TextRenderer.DrawText(g,"成就解锁",captionFont,line,gold,shadow,flags);
                line.Y+=9*unit;
                line.Height=14*unit;
                TextRenderer.DrawText(g,banner.text,titleFont,line,shine,shadow,flags);
            }else{
                DrawGlyphs(g,banner.text,cx-w/2,box,u,shine);
            }
            for(int side=-1;side<=1;side+=2){
                int x=cx+side*(w/2+8*u);
                DrawSprite(g,star,new Rectangle(x-5*unit,cy-5*unit,11*unit,11*unit),unit,outline,gold);
            }
        }
    }
}
