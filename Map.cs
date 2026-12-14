using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Linq;
static class Terrain{
 public static Bitmap Make(Scene scene){
 var bmp=new Bitmap(Game.Width,Game.Height);
 var r=new Random(87);
 using(var g=Graphics.FromImage(bmp))using(var b=new SolidBrush(Color.Black))using(var p=new Pen(Color.Black)){
 g.Clear(Color.FromArgb(110,127,85));
 g.TranslateTransform(Game.Width/2,Game.Height/2);g.RotateTransform(-16);
 Color[] colors={Color.FromArgb(135,143,78),Color.FromArgb(162,158,87),Color.FromArgb(166,142,101),Color.FromArgb(113,126,69),Color.FromArgb(122,138,76),Color.FromArgb(137,116,85)};
 for(int y=-1450;y<1450;y+=57)for(int x=-2100;x<2100;){
 int w=r.Next(38,155);b.Color=colors[r.Next(colors.Length)];g.FillRectangle(b,x,y,w-2,56);
 p.Color=Color.FromArgb(78,187,154,116);g.DrawLine(p,x,y,x+w,y);
 if((w%7)==0){p.Color=Color.FromArgb(126,199,176,139);p.Width=2.2f;g.DrawLine(p,x,y,x,y+57);p.Width=1;}
 if(w%4==0)for(int a=0;a<w;a+=4){b.Color=Color.FromArgb(100+(a%9)*9,50,59,25);g.FillEllipse(b,x+a,y-1,4+(a%3),3+(a%4));}
 p.Color=Color.FromArgb(16,28,44,21);
 for(int j=0;j<w-2;j+=5)g.DrawLine(p,x+j,y,x+j,y+56);
 x+=w;}
 g.ResetTransform();
 for(int i=0;i<850000;i++){
 b.Color=Color.FromArgb(r.Next(5,27),r.Next(2)==0?Color.Black:Color.White);
 g.FillRectangle(b,r.Next(Game.Width),r.Next(Game.Height),r.Next(1,5),r.Next(1,4));}
 foreach(var tree in Woods.Canopy){
 scene.Plant(tree.x,tree.y,tree.kind,tree.size);
 int sz=(int)(tree.size*11);b.Color=Color.FromArgb(153,35,39,16);g.FillEllipse(b,tree.x-sz/2+4,tree.y-sz/2+3,sz,sz);
 b.Color=Color.FromArgb(58+tree.kind*7,66+tree.kind*8,33);g.FillEllipse(b,tree.x-sz/2,tree.y-sz/2,sz,sz);
 for(int l=0;l<14;l++){int q=r.Next(33);b.Color=Color.FromArgb(147,57+q,65+q,25+q/2);g.FillEllipse(b,tree.x+r.Next(-sz/2,sz/2)-2,tree.y+r.Next(-sz/2,sz/2)-2,5,4);}
 }
 g.SmoothingMode=SmoothingMode.AntiAlias;
 var river=Enumerable.Range(-3,Game.Height/4+8).Select(i=>new PointF(Game.River(i*4),i*4)).ToArray();
 Action<PointF[],Color,float> line=(pts,c,w)=>{p.Color=c;p.Width=w;g.DrawLines(p,pts);};
 line(river,Color.FromArgb(74,99,69),42);line(river,Color.FromArgb(183,176,132),34);
 line(river,Color.FromArgb(48,86,96),30);line(river,Color.FromArgb(63,111,125),24);
 line(river,Color.FromArgb(78,123,136),13);
 for(int i=0;i<3;i++){
 int y=Game.zy[i],x=Game.zx[i];
 var road=new[]{new PointF(0,y),new PointF(420,y+38),new PointF(x-210,y),new PointF(x+210,y),new PointF(3195,y-48),new PointF(Game.Width,y+6)};
 line(road,Color.FromArgb(92,81,62),12);line(road,Color.FromArgb(201,187,148),9);
 line(road,Color.FromArgb(164,150,119),6);
 p.DashStyle=DashStyle.Dash;p.Color=Color.FromArgb(150,221,202,166);p.Width=.8f;g.DrawLines(p,road);p.DashStyle=DashStyle.Solid;
 b.Color=Color.FromArgb(60,64,57);g.FillRectangle(b,x-37,y-9,74,18);
 b.Color=Color.FromArgb(181,176,155);g.FillRectangle(b,x-36,y-6,72,12);
 int l=0;
 foreach(var home in Game.Houses){
 if(Math.Abs(home.Y-y)>100)continue;
 int xx=home.X-6,yy=home.Y-4;
 scene.House(xx,yy,l++%6);
 b.Color=Color.FromArgb(100,10,15,12);g.FillRectangle(b,xx+3,yy+4,13,9);
 b.Color=Color.FromArgb(219,201,171);g.FillRectangle(b,xx,yy,12,8);
 b.Color=r.Next(2)==0?Color.FromArgb(138,83,60):Color.FromArgb(95,95,85);g.FillRectangle(b,xx,yy+3,12,5);}
 }
 foreach(int x in new[]{405,3175}){
 var path=new[]{new PointF(x-48,0),new PointF(x+40,450),new PointF(x-32,1045),new PointF(x+45,Game.Height)};
 line(path,Color.FromArgb(94,93,76),8);line(path,Color.FromArgb(189,175,140),6);}
 b.Color=Color.FromArgb(22,14,17,9);g.FillRectangle(b,0,0,Game.Width,Game.Height);
 p.Color=Color.FromArgb(9,230,248,214);p.Width=1;
 for(int i=0;i<Game.Width;i+=90){g.DrawLine(p,i,0,i,Game.Height);g.DrawLine(p,0,i,Game.Width,i);}
 }
 return bmp;
 }
}







