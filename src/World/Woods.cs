using System;
using System.Collections.Generic;
using System.Drawing;
partial class Game{
 public const int Width=3600,Height=1800;
 public static bool InTrees(Unit u){return u.k<6&&Woods.At(u.x,u.y);}
}
static class Woods{
 public struct Tree{public int x,y,kind;public float size;}
 public static readonly List<Tree> Canopy=new List<Tree>();
 static readonly byte[] cover=new byte[Game.Width*Game.Height];
 public static bool At(float a,float b){
 return a>=0&&b>=0&&a<Game.Width&&b<Game.Height&&cover[(int)b*Game.Width+(int)a]!=0;}
 static void Plant(int x,int y,int kind,float size){
 if(x<20||y<20||x>=Game.Width-20||y>=Game.Height-20||Math.Abs(x-Game.River(y))<25)return;
 for(int i=0;i<3;i++){
 int u=Game.zx[i],v=Game.zy[i];
 if(Math.Abs(x-u)<258&&Math.Abs(y-v)<83)return;
 if(Math.Abs(y-Road(x,u,v))<11)return;}
 if(Math.Abs(x-Crossing(y,405))<9||Math.Abs(x-Crossing(y,3175))<9)return;
 Canopy.Add(new Tree{x=x,y=y,kind=kind,size=size});
 int r=(int)(7.8f*size);
 for(int j=-r;j<=r;j++)for(int i=-r;i<=r;i++)if(i*i+j*j<=r*r)cover[(j+y)*Game.Width+x+i]=1;}
 static float Road(float x,int u,int v){
 if(x<420)return v+38*x/420;
 if(x<u-210)return v+38*(u-210-x)/(u-630);
 if(x<u+210)return v;
 if(x<3195)return v-48*(x-u-210)/(2985-u);
 return v-48+54*(x-3195)/405;}
 static float Crossing(float y,int x){return x+(y<450?-48+88*y/450:y<1045?40-72*(y-450)/595:-32+77*(y-1045)/755);}
 static Woods(){
 var r=new Random(12865);
 // Shared deterministic tree footprints for simulation, minimap and world.
 for(int i=0;i<115;i++){
 int cx=r.Next(235,Game.Width-235),cy=r.Next(40,Game.Height-40),w=r.Next(52,142),h=r.Next(34,84);
 double rot=r.Next(-5,5)*.16;
 for(int j=-h;j<h;j+=10)for(int k=-w;k<w;k+=10){
 if(k*k/(float)(w*w)+j*j/(float)(h*h)>.77+r.NextDouble()*.39)continue;
 Plant(cx+(int)(k*Math.Cos(rot)-j*Math.Sin(rot))+r.Next(-4,5),cy+(int)(k*Math.Sin(rot)+j*Math.Cos(rot))+r.Next(-4,5),r.Next(3),.88f+r.Next(60)*.01f);}}
 for(int i=0;i<110;i++){
 int x=r.Next(155,Game.Width-250),y=r.Next(15,Game.Height-10);
 for(int j=0;j<r.Next(13,36);j++)Plant(x+9*j,y-(int)(j*2.58)+r.Next(-2,3),r.Next(3),.82f+r.Next(36)*.01f);}
 for(int i=0;i<3;i++)for(int x=180;x<Game.Width-190;x+=11)if((x/102+i)%4==0)
 Plant(x,(int)Road(x,Game.zx[i],Game.zy[i])+r.Next(13,21),r.Next(3),1.05f+r.Next(36)*.01f);}
}
partial class Scene{
 static int[] Tile(string file,int dim,int cell){
 var pixels=new int[dim*dim];
 using(var stream=typeof(Scene).Assembly.GetManifestResourceStream(file))
 using(var src=new Bitmap(stream))
 using(var bitmap=new Bitmap(dim,dim)){
 int n=cell<0?src.Width:src.Width/2;
 using(var g=Graphics.FromImage(bitmap)){
 g.InterpolationMode=System.Drawing.Drawing2D.InterpolationMode.HighQualityBicubic;
 g.DrawImage(src,new Rectangle(0,0,dim,dim),cell<0?0:cell%2*n,cell<0?0:cell/2*n,n,n,GraphicsUnit.Pixel);}
 var data=bitmap.LockBits(new Rectangle(0,0,dim,dim),System.Drawing.Imaging.ImageLockMode.ReadOnly,System.Drawing.Imaging.PixelFormat.Format32bppArgb);
 System.Runtime.InteropServices.Marshal.Copy(data.Scan0,pixels,0,pixels.Length);bitmap.UnlockBits(data);}
 return pixels;}
 static class Textures{
 internal static readonly int[] grass=Tile("field.png",512,-1);
 internal static readonly int[][] trees=new int[8][];
 static Textures(){
 for(int i=0;i<8;i++){
 var a=trees[i]=Tile("oak.png",i<4?512:128,i%4);
 for(int j=0;j<a.Length;j++)a[j]=((uint)a[j]>>24)<65?0:Tint(a[j]&0xffffff,.84f);}}}
 void CastCanopy(){
 foreach(Item m in items){
 if(m.m!=null||m.x<24||m.y<24||m.x>=Game.Width-24||m.y>=Game.Height-24)continue;
 int[] leaf=Textures.trees[4+m.seed%4];
 for(int j=-9;j<=9;j++)for(int i=0;i<19;i++){
 int c=leaf[(122-6*i)*128+64+j*6];if(c==0)continue;
 int ix=((int)m.y+j+i/3)*Game.Width+(int)m.x+i;
 tex[ix]=Blend(tex[ix],0x211c11,94);}}}
}
partial class Scene{
 readonly int[] undergrowth=new int[1600*900];
 void Clearing(V p,float size){
 if(p.d<8||p.d>550||dist>580)return;
 float k=F*S/p.d;
 int xc=(int)(W*.5f+p.a*k),yc=(int)(H*.5f+(p.b-4*cp)*k);
 int rx=Math.Max(4,(int)(size*k)),ry=Math.Max(4,(int)(rx*(.61f+.37f*sp)));
 int l=Math.Max(0,xc-rx),r=Math.Min(W,xc+rx),a=Math.Max(0,yc-ry),b=Math.Min(H,yc+ry);
 float ix=1f/(rx*rx),iy=1f/(ry*ry);
 for(int j=a;j<b;j++){
 float yy=(j-yc)*(j-yc)*iy;
 for(int u=l,i=j*W+l;u<r;u++,i++){
 float f=(u-xc)*(u-xc)*ix+yy;
 if(f>=1||terrainZ[i]==0||undergrowth[i]==pixels[i])continue;
 pixels[i]=Blend(pixels[i],undergrowth[i],Math.Min(256,(int)(460*(1-f))));}}}
 void Village(int index){
 int wall=new[]{0xc1ad8e,0xb6ac98,0xbba685,0x948f82,0xb7ad8a,0xac9f87}[index];
 int tile=new[]{0x8b523f,0x4c4941,0x6a5951,0x656865,0x97644b,0x605e58}[index];
 float h=4.8f+index%3*.92f;
 Block(0,0,-1.7f,12,8,h+1.7f,wall);
 Block(0,0,-.8f,12.25f,8.25f,1.42f,0x676056);
 Block(0,0,h-.18f,13,9,.26f,0x352c24);
 for(int d=-1;d<=1;d+=2){
 Surface(At(-6.48f,0,h+2.6f),At(6.48f,0,h+2.6f),At(6.48f,d*4.5f,h),At(-6.48f,d*4.5f,h),Tint(tile,d==1?1.19f:.76f));
 Surface(At(6*d,-4,h),At(6*d,4,h),At(6*d,0,h+2.6f),At(6*d,0,h+2.6f),Tint(wall,d==1?.7f:.92f));
 for(int i=-1;i<=1;i++){
 float x=i*3.86f;
 Block(x,d*4.03f,1.57f,1.76f,.13f,2.29f,0x55493c);
 Block(x,d*4.12f,1.73f,1.48f,.07f,1.96f,d>0?0x44484a:0x303131);
 Block(x,d*4.15f,1.54f,1.89f,.28f,.14f,0xe6d7bd);
 Block(x,d*4.18f,1.7f,.09f,.07f,2,wall);}
 Block(d*6.05f,0,.49f,.31f,1.89f,3.54f,0x453526);
 Block(d*6.54f,0,4,.98f,2.42f,.26f,tile);}
 Block(0,0,h+2.54f,13,.35f,.2f,0x564d41);
 Block(-3,1.55f,h+1,.91f,1,2.64f,0x765744);
 Block(-3,1.55f,h+3.51f,1.17f,1.25f,.31f,0x454239);}
}

