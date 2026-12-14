using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;
partial class Scene{
 Bitmap[,] icons=new Bitmap[7,Card.Count];
 Bitmap spun;int lastIcon=-1;
 public Bitmap Preview(int a,int id,int angle){
 if(angle==0)return Icon(a,id);
 int key=a*10000+id*100+angle;
 if(key!=lastIcon){if(spun!=null)spun.Dispose();spun=CreateIcon(a,id,angle);lastIcon=key;}return spun;}
 public Bitmap Icon(int a,int id){
 if(icons[a,id]!=null)return icons[a,id];
 return icons[a,id]=CreateIcon(a,id,0);}
 Bitmap CreateIcon(int a,int id,int angle){
 float oldX=x,oldY=y,oldYaw=yaw,oldPitch=pitch,oldDist=dist,oldS=S;
 int width=W,height=H;
 try{
 W=290;H=174;S=.75f;x=0;y=0;yaw=-22+angle*30;pitch=24;dist=angle==0?109:125;
 Sync();h=6;
 Array.Clear(depth,0,W*H);Array.Clear(pixels,0,W*H);
 Mesh m=UnitModel(0,a,id,0);
 if(Card.Kind(id)==1){
 dist=62;h=4;
 for(int i=-1;i<=1;i++){
 float a1=i*6,b1=Math.Abs(i)*3;
 Model(m,a1,b1,0,35);
 Model(legs[a],a1-.27f,b1+.38f,0,35);Model(legs[a],a1+.27f,b1-.38f,0,35);}
 }else {if(Card.Kind(id)>=6)dist=129;Model(m,-1,0,0,0,1,0,0,true);if(Card.Kind(id)==6)Model(Rotor(),-1.5f,0,RotorHeight(id),20);}
 for(int i=0;i<W*H;i++)if(depth[i]>0)pixels[i]|=unchecked((int)0xff000000);
 var image=new Bitmap(W,H,PixelFormat.Format32bppArgb);
 var bits=image.LockBits(new Rectangle(0,0,W,H),ImageLockMode.WriteOnly,PixelFormat.Format32bppArgb);
 Marshal.Copy(pixels,0,bits.Scan0,W*H);image.UnlockBits(bits);return image;
 }finally{W=width;H=height;S=oldS;x=oldX;y=oldY;yaw=oldYaw;pitch=oldPitch;dist=oldDist;Sync();}
 }
}








