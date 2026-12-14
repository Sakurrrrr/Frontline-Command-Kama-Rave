using System;
using System.Drawing;
using System.Windows.Forms;
using System.Diagnostics;
using System.Linq;
class FrameTest:Battle{
 [STAThread] static void Main(){
 using(var f=new FrameTest())using(var bmp=new Bitmap(1920,1080))using(var g=Graphics.FromImage(bmp)){
 f.WindowState=FormWindowState.Normal;f.ClientSize=bmp.Size;f.game=new Game(0,3);
 for(int n=0;n<3;n++)for(int s=0;s<2;s++)for(int k=0;k<5;k++){f.game.cash[s]=500;f.game.Order(s,k,0,0,n);}
 if(Environment.GetCommandLineArgs().Length>1)f.scene.Detail(0);f.scene.x=320;f.scene.y=540;f.scene.pitch=48;f.scene.dist=620;
 for(int k=0;k<3;k++){
 f.scene.dist=k==2?112:620;if(k==2){f.scene.x=95;f.scene.y=540;}
 double[] frames=new double[48];
 for(int i=-4;i<48;i++){
 var sw=Stopwatch.StartNew();
 if(k>0)f.scene.yaw+=3;f.game.Step(.025f,false);
 var st=g.Save();f.OnPaint(new PaintEventArgs(g,f.ClientRectangle));g.Restore(st);g.Flush();
 if(i>=0)frames[i]=sw.Elapsed.TotalMilliseconds;}
 Console.WriteLine("quality "+f.scene.quality+" "+k+" avg "+frames.Average()+" p95 "+frames.OrderBy(n=>n).ElementAt(45));}
 }} }


