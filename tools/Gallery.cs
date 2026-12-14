using System;
using System.Drawing;
class Gallery{
 static void Main(){
 using(Scene scene=new Scene())using(Bitmap b=new Bitmap(1500,1000))using(Graphics g=Graphics.FromImage(b))using(var source=typeof(Scene).Assembly.GetManifestResourceStream("hangar.png"))using(Image hangar=Image.FromStream(source)){
 int[] units={8,1,18,9,15,22,6,12,5};
 for(int j=0;j<units.Length;j++){
 int x=j%3*500,y=j/3*333;
 g.SetClip(new Rectangle(x,y,500,333));
 g.DrawImage(hangar,x-214,y-95,910,512);
 g.DrawImage(scene.Exhibit(new[]{2,1,5,4,3,6,5,0,1}[j],units[j],new[]{340,15,10,3,1,350,68,355,15}[j]),x-48,y-5,596,353);
 g.DrawRectangle(Pens.Black,x,y,500,333);}
 b.Save("Gallery.png",System.Drawing.Imaging.ImageFormat.Png);
 for(int n=0;n<7;n++)for(int id=0;id<48;id++)scene.Exhibit(n,id,id*7);
 Console.WriteLine("336 exhibits OK");}}}

