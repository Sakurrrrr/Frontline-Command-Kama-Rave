using System;
using System.Collections.Generic;
partial class Scene{
 readonly Mesh[,] canopy=new Mesh[12,3];
 struct Stand{public float x,y,z,s,angle; public int seed;}
 class Grove{public float x,y,z;public List<Stand> trees=new List<Stand>();}
 readonly List<Grove> clusters=new List<Grove>();
 void BuildForest(){
 Mesh previous=build;
 for(int k=0;k<12;k++)for(int lod=0;lod<3;lod++){
 build=canopy[k,lod]=new Mesh();
 var rnd=new Random(4711+k*29);
 bool fir=k%3==1;
 int bark=k%4==0?0xaea890:0x60513e;
 int leaf=new[]{0x535e2c,0x344527,0x54612c,0x62632f}[k%4];
 float top=15+k%5;
 Tube(At(0,0,-.8f),At(.18f,-.2f,top*.81f),.51f,.11f,bark,lod==0?7:4);
 if(lod==2){Crown(0,0,top*.62f,fir?4:6,top*.43f,leaf,k,6,4,fir);
 if(!fir)for(int j=0;j<3;j++)Crown(3*Cos(j*2.09+k),3*Sin(j*2.09+k),top*.55f,3.8f,4.7f,leaf,j,4,3,false);continue;}
 for(int j=0;j<(fir?7:9);j++){
 float t=j/(fir?7f:9f),a=j*2.39996f+k*.6f;
 float spread=fir?.55f:(3.43f+(float)rnd.NextDouble())*(1-t*t);
 float x=spread*Cos(a),y=spread*Sin(a),z=top*(.36f+.54f*t);
 float r=fir?5.5f-3.7f*t:2.6f+(float)rnd.NextDouble()*1.25f;
 if(lod==0){
 Tube(At(0,0,z-3.4f),At(x,y,z),.19f,.065f,bark,4);
 for(int b=0;b<3;b++){
 float phi=a+b*2.1f;
 float X=x+Cos(phi)*r*.67f,Y=y+Sin(phi)*r*.67f;
 Tube(At(x*.6f,y*.6f,z-1.6f),At(X,Y,z+.62f),.083f,.028f,bark,3);
 Crown(X,Y,z+.7f,r*.63f,r*.58f,Tint(leaf,.78f+.37f*t),j+b*17,6,4,fir);}}
 Crown(x,y,z,r,fir?3.1f:3.58f,Tint(leaf,.73f+.44f*t),j+k*19,lod==0?9:5,lod==0?6:3,fir);}
 }
 build=previous;
 var tiles=new Dictionary<int,Grove>();
 foreach(var m in items)if(m.m==null){
 int col=(int)Math.Floor(m.x/105),row=(int)Math.Floor(m.y/105),id=row*100+col;Grove tile;
 if(!tiles.TryGetValue(id,out tile)){tile=new Grove{x=col*105+52,y=row*105+52};tile.z=Height(tile.x,tile.y);tiles[id]=tile;clusters.Add(tile);}
 tile.trees.Add(new Stand{x=m.x,y=m.y,z=m.z,s=m.s,seed=m.seed,angle=Hash((int)m.x,(int)m.y)*360});}}
 void Crown(float x,float y,float z,float r,float h,int leaf,int seed,int n,int bands,bool fir){
 int start=build.points.Count;
 for(int j=0;j<=bands;j++)for(int i=0;i<n;i++){
 float a=i*6.283185f/n,t=j/(float)bands;
 float radius=r*(fir?(j==0?0:1-t)*1.32f:Sin(t*Math.PI))*(.68f+.63f*Hash(i+seed,j));
 float lift=(t*2-1)+(j==0||j==bands?0:(Hash(seed-j,i)-.5f)*.38f);
 build.points.Add(At(x+radius*Cos(a),y+radius*Sin(a),z+lift*h));}
 for(int j=0;j<bands;j++)for(int i=0;i<n;i++){
 int a=start+j*n+i,b=start+j*n+(i+1)%n;
 int c=Tint(leaf,.57f+.6f*j/bands+.23f*Hash(i,j+seed)-.14f*Cos(i*6.283/n));
 if(j!=0)build.faces.Add(new Tri(a,b,a+n,c));
 if(j!=bands-1)build.faces.Add(new Tri(b,b+n,a+n,Tint(c,1.08f)));}}
 void CpuWoods(){
 foreach(Grove tile in clusters){
 V p=View(tile.x,tile.y,tile.z);
 float limit=quality==0?165:quality==1?305:445;
 if(p.d< -99||p.d>limit+88||Math.Abs(p.a)>.86f*p.d+125||Math.Abs(p.b)>.49f*p.d+114)continue;
 foreach(var m in tile.trees){
 V t=View(m.x,m.y,m.z);
 if(t.d<6||t.d>limit||Math.Abs(t.a)>.86f*t.d+18||Math.Abs(t.b)>.49f*t.d+26)continue;
 int lod=t.d<55&&quality==2?0:t.d<90&&quality>0?1:2;
 Model(canopy[m.seed,lod],m.x,m.y,m.z,m.angle,m.s);}}}
}


partial class Scene{
 readonly List<Item> roads=new List<Item>();
 void Routes(){
 for(int i=0;i<3;i++){
 int y=Game.zy[i],x=Game.zx[i];
 Route(5.2f,0,y,420,y+38,x-210,y,x+210,y,3195,y-48,Game.Width,y+6);}
 foreach(int x in new[]{405,3175})Route(3.2f,x-48,0,x+40,450,x-32,1045,x+45,Game.Height);}
 void Route(float half,params int[] pts){
 var previous=build;
 for(int k=0;k<pts.Length-2;k+=2){
 float a=pts[k],b=pts[k+1],dx=pts[k+2]-a,dy=pts[k+3]-b;
 float length=Game.D(dx,dy);dx/=length;dy/=length;
 int steps=(int)Math.Ceiling(length/4);
 for(int j=0;j<steps;j++){
 if(j%24==0){
 build=new Mesh();
 float mid=(j+Math.Min(steps-j,24)*.5f)*length/steps;
 roads.Add(new Item{x=a+mid*dx,y=b+mid*dy,z=Height(a+mid*dx,b+mid*dy),m=build,s=1});}
 float u=j*length/steps,v=(j+1)*length/steps;
 if(Math.Abs(a+dx*u-Game.River(b+dy*u))<25)continue;
 float offset=half>4?.18f:.105f;
 for(int d=-1;d<=1;d+=2){
 float w=d*half;
 P c=RoadPoint(a,b,dx,dy,u,0,offset+.09f),e=RoadPoint(a,b,dx,dy,v,0,offset+.09f);
 P side=RoadPoint(a,b,dx,dy,u,w*.84f,offset),tip=RoadPoint(a,b,dx,dy,v,w*.84f,offset);
 Surface(c,e,tip,side,half>4?0x958978:0xb8a684);
 Surface(side,tip,RoadPoint(a,b,dx,dy,v,w,.02f),RoadPoint(a,b,dx,dy,u,w,.02f),0xc0ad8e);
 if(half>4&&j%10==0){
 P marker=RoadPoint(a,b,dx,dy,u,w*1.14f,0);
 Block(marker.a,marker.b,marker.c-.15f,.22f,.22f,1.66f,0xd3c9aa);
 Block(marker.a,marker.b,marker.c+1,.245f,.245f,.31f,0x423e38);}}
 if(half>4&&j%3==0)Surface(RoadPoint(a,b,dx,dy,u,-.11f,.304f),RoadPoint(a,b,dx,dy,v,-.11f,.304f),RoadPoint(a,b,dx,dy,v,.11f,.304f),RoadPoint(a,b,dx,dy,u,.11f,.304f),0xe2d6ad);
 }}build=previous;}
 P RoadPoint(float a,float b,float dx,float dy,float u,float v,float h){
 float x=Game.Limit(a+dx*u-dy*v,0,Game.Width),y=Game.Limit(b+dy*u+dx*v,0,Game.Height);return At(x,y,Height(x,y)+h);}
}
