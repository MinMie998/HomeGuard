using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.IO.Ports;
using System.Windows.Forms;
using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Globalization;

namespace HomeGuard {
    // PA9 文本流混有普通日志。只接受字段完整且范围正确的 HG1 快照。
    sealed class Reading {
        public int Mm, Imu, Angle, Door, Flags, Seconds, Muted;
        public static Reading Parse(string line) {
            string[] s = line.Trim().Split(',');
            int[] v = new int[7];
            if(s.Length != 8 || s[0] != "HG1") return null;
            for(int i=0;i<7;i++)
                if(!int.TryParse(s[i+1],NumberStyles.AllowLeadingSign,CultureInfo.InvariantCulture,out v[i])) return null;
            if(v[0]<-3 || v[0]>4000 || v[1]<0 || v[1]>3 || v[2]<-1800 || v[2]>1800 ||
               v[3]<0 || v[3]>3 || v[4]<0 || v[4]>31 || v[5]<0 || v[5]>4 || v[6]<0 || v[6]>1) return null;
            return new Reading { Mm=v[0], Imu=v[1], Angle=v[2], Door=v[3], Flags=v[4], Seconds=v[5], Muted=v[6] };
        }
    }

    sealed class Monitor : Form {
        readonly ComboBox ports = new ComboBox();
        readonly Button link = new Button(), refresh = new Button();
        readonly Timer timer = new Timer();
        readonly Stopwatch clock = Stopwatch.StartNew();
        readonly Color ink=Hex(0x17294A), dim=Hex(0x566980), blue=Hex(0x2254CC), red=Hex(0xB73335);
        SerialPort port;
        Reading data;
        long last;
        string partial="", message="";
        float scale;
        static Color Hex(int rgb) { return Color.FromArgb(255,Color.FromArgb(rgb)); }
        int S(int n){return (int)Math.Round(n*scale);}
        public Monitor(){
            Text="HomeGuard  ·  串口监视器"; StartPosition=FormStartPosition.CenterScreen;
            AutoScaleMode=AutoScaleMode.None; FormBorderStyle=FormBorderStyle.FixedSingle;
            MaximizeBox=false; DoubleBuffered=true; BackColor=Hex(0xF2F5FA);
            using(Graphics g=CreateGraphics()) scale=g.DpiX/96f;
            ClientSize=new Size(S(682),S(422));
            Font=new Font("Microsoft YaHei UI",10);
            ports.DropDownStyle=ComboBoxStyle.DropDownList;
            ports.SetBounds(S(342),S(27),S(108),S(32)); Controls.Add(ports);
            ButtonStyle(refresh,"刷新",460,74,Hex(0xE0E8F6),ink);
            ButtonStyle(link,"连接串口",544,114,blue,Color.White);
            refresh.Click+=delegate {LoadPorts();};
            link.Click+=delegate {
                if(port!=null) ClosePort("");
                else Connect();
                refresh.Enabled=port==null;
            };
            FormClosed+=delegate {timer.Stop();ClosePort("");};
            LoadPorts();
            timer.Interval=80;
            timer.Tick+=delegate {
                if(port==null)return;
                try{
                    if(!port.IsOpen) throw new InvalidOperationException();
                    string chunk=port.ReadExisting();
                    if(chunk.Length>0) Feed(chunk);
                    if(clock.ElapsedMilliseconds-last>1500 && (data!=null || message=="等待数据")){
                        data=null;partial="";message="未收到数据";Invalidate();
                    }
                }catch(Exception){ ClosePort("连接中断");refresh.Enabled=true; }
            };
            timer.Start();
        }
        void ButtonStyle(Button b,string text,int x,int w,Color bg,Color fg){
            b.SetBounds(S(x),S(22),S(w),S(36)); b.Text=text;b.FlatStyle=FlatStyle.Flat;
            b.FlatAppearance.BorderSize=0;b.BackColor=bg;b.ForeColor=fg;b.Cursor=Cursors.Hand;
            Controls.Add(b);
        }
        void LoadPorts(){
            string old=ports.Text;
            ports.Items.Clear();
            try {string[] names=SerialPort.GetPortNames(); Array.Sort(names); ports.Items.AddRange(names);}
            catch(Exception){message="串口枚举失败";Invalidate();return;}
            if(ports.Items.Count>0) ports.SelectedIndex=Math.Max(0,ports.Items.IndexOf(old));
            link.Enabled=ports.Items.Count>0;
            message=link.Enabled?"未连接":"无可用串口"; Invalidate();
        }
        void Connect(){
            if(ports.SelectedIndex<0)return;
            try{
                port=new SerialPort(ports.Text,115200,Parity.None,8,StopBits.One);
                port.ReadTimeout=100;port.Open();
                last=clock.ElapsedMilliseconds;partial="";message="等待数据";
                refresh.Enabled=false; ports.Enabled=false; link.Text="断开"; Invalidate();
            }catch(Exception){ClosePort("无法打开串口");}
        }
        void ClosePort(string reason){
            if(port!=null){try {port.Dispose();}catch(Exception){} port=null;}
            partial="";data=null;refresh.Enabled=true;ports.Enabled=true;link.Text="连接串口";message=reason;Invalidate();
        }
        internal void Feed(string chunk){
            string[] lines=(partial+chunk).Split('\n');
            partial=lines[lines.Length-1];
            if(partial.Length>256)partial="";
            for(int i=0;i<lines.Length-1;i++){
                Reading r=Reading.Parse(lines[i]);
                if(r==null)continue;
                data=r;last=clock.ElapsedMilliseconds;message="实时接收";Invalidate();
            }
        }
        void Box(Graphics g,int x,int y,int w,int h,Color c){
            using(GraphicsPath p=new GraphicsPath())
            using(Brush b=new SolidBrush(c)){
                p.AddArc(x,y,22,22,180,90);p.AddArc(x+w-22,y,22,22,270,90);
                p.AddArc(x+w-22,y+h-22,22,22,0,90);p.AddArc(x,y+h-22,22,22,90,90);
                p.CloseFigure();g.FillPath(b,p);
            }
        }
        static void LabelAt(Graphics g,string s,int x,int y,int size,Color c,bool bold=false){
            using(Font f=new Font("Microsoft YaHei UI",size,bold?FontStyle.Bold:FontStyle.Regular,GraphicsUnit.Pixel))
            using(Brush b=new SolidBrush(c))g.DrawString(s,f,b,x,y);
        }
        protected override void OnPaint(PaintEventArgs e){
            base.OnPaint(e);
            if(scale==0)return;
            Graphics g=e.Graphics; g.ScaleTransform(scale,scale);
            g.SmoothingMode=SmoothingMode.AntiAlias;
            g.TextRenderingHint=System.Drawing.Text.TextRenderingHint.AntiAliasGridFit;
            Reading r=data; bool active=r!=null;
            bool near=active && (r.Flags&1)!=0, alarm=active && (r.Flags&2)!=0;
            Color accent=alarm||near?red:blue;
            LabelAt(g,"HomeGuard",22,21,24,ink,true);
            LabelAt(g,"串口监视器",182,29,15,dim);
            Box(g,24,78,634,78,alarm||near?Hex(0xFFE6E2):Hex(0xE0EAFE));
            string title= !active?message:alarm?"开门告警":r.Seconds>0?"允许开门  "+r.Seconds+" 秒":
                near?"近距离告警":r.Door==2?"已授权开门":r.Door==0?"等待门角参考":"监测中";
            LabelAt(g,title,39,87,21,accent,true);
            string sub=active?(alarm?"关门后可在屏幕消警":r.Imu==3?"关门后请在 Sensors 页面归零":
                near?"检测到 30 cm 以内的物体":"正在接收 STM32 实时数据"):
                message=="无法打开串口"?"检查串口是否被占用，关闭串口助手后重试":
                message=="未收到数据"?"请检查端口和固件，需使用 LVGL 文本版":
                "选择开发板的 COM 口，点击连接串口";
            LabelAt(g,sub,41,121,14,dim);
            LabelAt(g,"115200   8N1",533,106,15,ink,true);
            Box(g,24,170,310,126,Color.White);Box(g,348,170,310,126,Color.White);
            LabelAt(g,"超声波距离",40,183,15,dim,true);LabelAt(g,"相对门角",364,183,15,dim,true);
            string dist=!active?"—":r.Mm<0?(r.Mm==-1?"无回波":r.Mm==-2?"超量程":"等待测距"):(r.Mm/10.0).ToString("0.0")+" cm";
            string angle=!active?"—":r.Imu==2?(r.Angle/10.0).ToString("+0.0;-0.0;0.0")+"°":
                r.Imu==1?"校准中":r.Imu==3?"需归零":"未就绪";
            LabelAt(g,dist,38,204,36,near?red:ink,true);LabelAt(g,angle,362,204,36,alarm?red:ink,true);
            LabelAt(g,"告警阈值  ≤ 30 cm",41,263,14,dim);LabelAt(g,"开门  ±15°     关门  ±8° 以内",365,263,14,dim);
            Box(g,24,310,634,80,Color.White);
            string[] names={"门状态","红灯","蜂鸣器","授权剩余"};
            string[] values={"—","—","—","—"};
            if(active){
                values[0]=new[]{"未知","已关门","合法开门","异常开门"}[r.Door];
                values[1]=near||alarm?"亮":"灭";
                values[2]=r.Muted==1?"已静音":(r.Flags&4)!=0?"响铃":alarm?"间歇中":"关闭";
                values[3]=r.Seconds+" 秒";
            }
            for(int i=0;i<4;i++){
                int x=41+i*156;
                LabelAt(g,names[i],x,321,14,dim);
                LabelAt(g,values[i],x,344,19,(i==1&&(near||alarm))||(i==2&&alarm&&r.Muted==0)?red:ink,true);
            }
            if(active)LabelAt(g,"●  "+message,553,391,12,blue);
        }
        [DllImport("user32.dll")]static extern bool SetProcessDPIAware();
        [STAThread]static int Main(string[] args){
            SetProcessDPIAware();Application.EnableVisualStyles();
            using(Monitor w=new Monitor()){
                if((args.Length==2 || args.Length==3) && args[0]=="--test"){
                    w.ShowInTaskbar=false;w.Opacity=0;w.Show();w.timer.Stop();
                    w.Feed("noise\nHG1,14");w.Feed("5,2,-164,3,7,0,0\r\n");
                    if(w.data==null || w.data.Angle!=-164 || w.data.Mm!=145)return 1;
                    w.Feed("HG1,1,2,1,9,0,0,0\n");if(w.data.Door!=3)return 2;
                    if(args.Length==3){
                        w.data=null;
                        w.Feed(System.IO.File.ReadAllText(args[2]));
                        if(w.data==null)return 3;
                        w.message="数据回放";
                    }
                    using(Bitmap b=new Bitmap(w.Width,w.Height)){w.DrawToBitmap(b,new Rectangle(0,0,w.Width,w.Height));b.Save(args[1]);}
                    return 0;
                }
                if(args.Length>=2 && args[0]=="--port"){
                    int i=w.ports.Items.IndexOf(args[1]);
                    if(i<0)return 4;
                    w.ports.SelectedIndex=i;
                    w.Shown+=delegate {w.Connect();};
                    if(args.Length==3){
                        w.ShowInTaskbar=false;w.Opacity=0;
                        Timer verify=new Timer();verify.Interval=2200;
                        verify.Tick+=delegate{
                            verify.Stop();
                            if(w.data!=null){
                                using(Bitmap b=new Bitmap(w.Width,w.Height)){
                                    w.DrawToBitmap(b,new Rectangle(0,0,w.Width,w.Height));b.Save(args[2]);
                                }
                            }
                            w.Close();
                        };
                        verify.Start();
                    }
                }
                Application.Run(w);
            }
            return 0;
        }
    }
}
