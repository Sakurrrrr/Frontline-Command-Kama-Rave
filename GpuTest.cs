using System;
using System.Drawing;
using System.Diagnostics;
using System.Windows.Forms;
using System.Linq;
class GpuTest:Battle{
 [STAThread]static void Main(){
 using(var f=new GpuTest()){
 f.WindowState=FormWindowState.Normal;f.StartPosition=FormStartPosition.Manual;f.Location=new Point(-16000,-16000);f.ShowInTaskbar=false;f.ClientSize=new Size(1280,720);
 f.game=new Game(0,3);
 f.gpu=new Scene.Renderer(f.scene,f.Handle);
 Console.WriteLine(f.gpu.Name);
 f.scene.x=82;f.scene.y=Game.zy[1]-23;f.scene.dist=42;f.scene.yaw=-52;f.scene.pitch=17;
 f.RenderGpu(false);f.gpu.Capture("gpu-detail.png",1280,720);
 var t=Woods.Canopy.First(v=>v.x>480&&v.x<1800&&v.y>230&&v.y<830&&v.size>1.25f);
 f.scene.x=t.x;f.scene.y=t.y;f.scene.dist=84;f.scene.pitch=29;
 f.RenderGpu(false);f.gpu.Capture("gpu-forest.png",1280,720);
 var squad=f.game.units[2];squad.x=squad.a=t.x;squad.y=squad.b=t.y;
 f.scene.dist=112;f.scene.pitch=37;f.scene.yaw=40;f.RenderGpu(false);f.gpu.Capture("gpu-cover.png",1280,720);
 f.game=new Game(0,3);
 f.OnKeyDown(new KeyEventArgs(Keys.Tab));f.RenderGpu(false);f.gpu.Capture("overview.png",1280,720);
 f.scene.x=160;f.scene.y=1600;f.scene.yaw=38;f.scene.pitch=32;f.scene.dist=600;f.RenderGpu(false);f.gpu.Capture("edge.png",1280,720);
 f.scene.x=1800;f.scene.y=900;f.scene.dist=535;f.scene.pitch=47;
 f.RenderGpu(false);f.gpu.Capture("gpu-map.png",1280,720);
 var saved=f.game;f.game=new Game(0,1,false);
 f.game.Order(0,10,1,0,1);var car=f.game.units.Last();var foot=f.game.Passenger(car);
 var h=Game.Houses[0];car.x=car.a=h.X;car.y=car.b=h.Y+42;
 f.scene.x=h.X;f.scene.y=h.Y;f.scene.pitch=43;f.scene.yaw=0;f.scene.dist=116;
 f.RenderGpu(false);f.game.Order(0,13,car.id,0,0);
 foot.x=foot.a=h.X-32;foot.y=foot.b=h.Y;
 f.RenderGpu(false);
 var pos=f.scene.Project(foot.x,foot.y,5);
 f.OnMouseDown(new MouseEventArgs(MouseButtons.Left,1,(int)(pos.X*8/9),(int)(pos.Y*8/9),0));
 f.OnMouseUp(new MouseEventArgs(MouseButtons.Left,1,(int)(pos.X*8/9),(int)(pos.Y*8/9),0));
 f.RenderGpu(false);pos=f.scene.Project(h.X,h.Y,5);
 f.OnMouseDown(new MouseEventArgs(MouseButtons.Right,1,(int)(pos.X*8/9),(int)(pos.Y*8/9),0));
 for(int i=0;i<80;i++)f.game.Step(.05f,false);
 if(foot.house!=0)throw new Exception("Mouse garrison");
 f.RenderGpu(false);f.gpu.Capture("garrison.png",1280,720);
 f.OnMouseDown(new MouseEventArgs(MouseButtons.Left,1,470,610,0));
 if(foot.disabled!=1)throw new Exception("Weapon button");
 Console.WriteLine("Garrison and weapon clicks OK");
 f.game=saved;
 f.ClientSize=new Size(1920,1080);
 for(int n=0;n<3;n++)for(int s=0;s<2;s++)for(int k=0;k<5;k++){f.game.cash[s]=500;f.game.Order(s,k,0,0,n);}
 Console.WriteLine("Units "+f.game.units.Count);
 for(int k=0;k<3;k++){
 f.scene.x=k==2?95:320;f.scene.y=900;f.scene.pitch=48;f.scene.yaw=0;f.scene.dist=k==2?112:620;
 var ms=new double[48];
 for(int i=-4;i<48;i++){
 var sw=Stopwatch.StartNew();if(k>0)f.scene.yaw+=3;f.game.Step(.025f,false);
 f.RenderGpu(true);if(i>=0)ms[i]=sw.Elapsed.TotalMilliseconds;}
 Console.WriteLine(k+" avg "+ms.Average()+" p95 "+ms.OrderBy(v=>v).ElementAt(45));}
 f.Show();f.Tick();f.Refresh();
 if(f.gpu==null||f.DoubleBuffered)throw new Exception("GPU paint");
 f.OnKeyDown(new KeyEventArgs(Keys.F7));f.Tick();f.Refresh();
 if(!f.DoubleBuffered)throw new Exception("CPU toggle");
 f.OnKeyDown(new KeyEventArgs(Keys.F7));f.Tick();f.Refresh();
 if(f.gpu==null||f.DoubleBuffered)throw new Exception("GPU toggle");
 f.FormBorderStyle=FormBorderStyle.None;f.ClientSize=new Size(1110,630);f.Tick();f.Refresh();
 if(f.gpu==null)throw new Exception("resize");
 f.OnKeyDown(new KeyEventArgs(Keys.F9));f.Tick();f.Refresh();
 for(int q=0;q<3;q++){f.OnKeyDown(new KeyEventArgs(Keys.F8));f.Tick();f.Refresh();if(f.gpu==null)throw new Exception("quality");}
 Console.WriteLine("Window, GPU/CPU switch, quality, FPS and borderless resize OK");f.Close();
 }}}




