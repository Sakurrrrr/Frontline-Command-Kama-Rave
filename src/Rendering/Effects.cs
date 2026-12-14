using System;
using System.Collections.Generic;
using System.Drawing;
using System.Linq;
partial class Scene{
 public static Bitmap Vapor(int frame,bool hot){
 const int dim=128;
 var b=new Bitmap(dim,dim,System.Drawing.Imaging.PixelFormat.Format32bppPArgb);
 var p=new int[dim*dim];
 for(int y=0;y<dim;y++)for(int x=0;x<dim;x++){
 float u=(x-64)/64f,v=(y-64)/64f,r=(float)Math.Sqrt(u*u+v*v);
 float t=frame*.083f;
 float a=x*.046f+t,beta=y*.046f+t*2;
 float n=Noise(a,beta)*.51f+Noise(a*2.7f,beta*2.7f)*.26f+Noise(a*6,beta*6)*.15f+Noise(a*15,beta*15)*.08f;
 float thickness=Game.Limit((1-r)*1.48f+(n-.67f)*1.42f,0,1);
 int alpha=(int)(thickness*(hot?248:197)*(1-frame/16f));
 int color=hot?Blend(0xda4311,0xfff4bd,(int)Game.Limit((n-.17f)*395+56*(1-r),0,255)):Blend(0x221f1c,0x999082,(int)Game.Limit((n-.22f)*346+frame*3,0,255));
 p[y*dim+x]=(alpha<<24)|Tint(color,alpha/255f);}
 var data=b.LockBits(new Rectangle(0,0,dim,dim),System.Drawing.Imaging.ImageLockMode.WriteOnly,b.PixelFormat);
 System.Runtime.InteropServices.Marshal.Copy(p,0,data.Scan0,p.Length);b.UnlockBits(data);return b;}
}
partial class Battle{
 class Plume{public float x,y,z,start;public int id;public bool own;}
 List<Plume> plumes=new List<Plume>();
 protected void ClearContacts(){seen.Clear();plumes.Clear();}
 Dictionary<int,Plume> seen=new Dictionary<int,Plume>();
 static readonly Bitmap[] vapour=Enumerable.Range(0,32).Select(n=>Scene.Vapor(n%16,n>=16)).ToArray();
 void Effects(){
 foreach(var item in seen.Values)if((side==0||item.own)&&!game.units.Any(t=>t.id==item.id)){
 item.start=game.time;plumes.Add(item);}
 seen.Clear();
 foreach(Unit u in game.units)if(game.Visible(side,u))seen[u.id]=new Plume{own=u.s==side,id=u.id,x=u.x,y=u.y,z=u.Lift};
 plumes.RemoveAll(p=>game.time-p.start>=4||game.time<p.start);
 foreach(var v in plumes){
 float age=game.time-v.start;
 var t=scene.Project(v.x,v.y,v.z);
 if(t.X< -150||t.X>1590||t.Y< -150||t.Y>960)continue;
 float f=Game.Limit(840/scene.dist,.7f,17);
 int frame=Math.Min(15,(int)(age*4));
 for(int j=0;j<5;j++){
 float a=j*2.39f,life=age+j*.025f;
 float x=t.X+f*((float)Math.Sin(a)*(2+life)+life*3),y=t.Y+f*((float)Math.Cos(a)*2-life*(5+j%4));
 float r=f*(6+life*2+j%3);
 g.DrawImage(vapour[frame],x-r,y-r,2*r,2*r);
 if(age<.64f){
 r=f*(3+6*(float)Math.Sin(age*4.8))*(1-age);
 g.DrawImage(vapour[16+(int)(age*25)],x-r,y-r,2*r,2*r);}}
 if(age<.55f)using(var pen=new Pen(Color.FromArgb((int)(220*(1-age/.55f)),255,191,81),1.5f)){
 for(int j=0;j<16;j++){
 float dx=(float)Math.Cos(j*2.39)*f*(11+j),dy=(float)Math.Sin(j*2.39)*f*(8+j)-11*f;
 float x=t.X+dx*age,y=t.Y+dy*age+age*age*15*f;g.DrawLine(pen,x,y,x-.05f*dx,y-.05f*dy);}}}}
}

