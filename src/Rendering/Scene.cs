using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;
using System.Linq;

partial class Scene:IDisposable {
 public float x=240,y=360,yaw=0,pitch=51,dist=435;
 const float rad=.017453293f,F=850;
 float cs,sn,cp,sp,h;
 public void Sync(){cs=(float)Math.Cos(yaw*rad);sn=(float)Math.Sin(yaw*rad);cp=(float)Math.Cos(pitch*rad);sp=(float)Math.Sin(pitch*rad);h=Height(x,y);}
 public void Move(float a,float b){x=Game.Limit(x+a*cs-b*sn,0,Game.Width);y=Game.Limit(y+a*sn+b*cs,0,Game.Height);Sync();}
 public void Home(int s){x=s==0?480:Game.Width-480;y=Game.Height/2+66;dist=861;yaw=0;pitch=63;Sync();}
 int W=1600,H=900;
 float S=1600/1440f;
 int[] pixels=new int[1600*900],tex=new int[Game.Width*Game.Height];
 float[] depth=new float[1600*900];
 Bitmap moving=new Bitmap(736,414,PixelFormat.Format32bppRgb);
 Bitmap buffer=new Bitmap(1600,900,PixelFormat.Format32bppRgb);
 int[] background=new int[1600*900];float[] terrainZ=new float[1600*900];
 float lastX=float.NaN,lastY,lastDist,lastYaw,lastPitch;
 public int quality=2;
 public void Detail(int q){
 if(q==quality)return;
 quality=q;W=q==2?1600:q==1?960:704;H=W*9/16;S=W/1440f;
 buffer.Dispose();buffer=new Bitmap(W,H,PixelFormat.Format32bppRgb);lastX=float.NaN;}
 public void Dispose(){if(display!=null)display.Dispose();if(spun!=null)spun.Dispose();moving.Dispose();buffer.Dispose();foreach(var icon in icons)if(icon!=null)icon.Dispose();}
 const int step=15,nx=Game.Width/step+1,ny=Game.Height/step+1;
 float[,] levels=new float[nx,ny];
 public float Height(float a,float b){
 float u=Game.Limit(a/step,0,nx-1.001f),v=Game.Limit(b/step,0,ny-1.001f);
 int i=(int)u,j=(int)v;u-=i;v-=j;
 float z=levels[i,j],l=levels[i+1,j],r=levels[i,j+1],m=levels[i+1,j+1];
 return u>v?z+u*(l-z)+v*(m-l):z+v*(r-z)+u*(m-r);}
 struct V{public float a,b,d,u,v;public V(float X,float Y,float Z,float U,float T){a=X;b=Y;d=Z;u=U;v=T;}}
 V View(float X,float Y,float Z){
 float a=(X-x)*cs+(Y-y)*sn,b=(Y-y)*cs-(X-x)*sn;
 return new V(a,b*sp-(Z-h)*cp,dist-b*cp-(Z-h)*sp,X,Y);}
 public PointF Project(float X,float Y,float z=0){
 V t=View(X,Y,Height(X,Y)+z);if(t.d<3)return new PointF(-5000,-5000);
 return new PointF(720+t.a*F/t.d,405+t.b*F/t.d);}
 public PointF Ground(float X,float Y){
 float a=(X-720)/F,b=(Y-405)/F,t=sp+b*cp;
 if(t<.01f)return new PointF(-999,-999);
 float u=a*cs-(b*sp-cp)*sn,v=a*sn+(b*sp-cp)*cs;
 float ox=x-dist*cp*sn,oy=y+dist*cp*cs,oz=h+dist*sp;
 float lo=0,hi=(oz+50)/t;
 for(int k=0;k<19;k++){float m=(lo+hi)*.5f;if(oz-t*m>Height(ox+u*m,oy+v*m))lo=m;else hi=m;}
 return new PointF(ox+u*hi,oy+v*hi);}
 static V Cut(V a,V b){float t=(4-a.d)/(b.d-a.d);return new V(a.a+(b.a-a.a)*t,a.b+(b.b-a.b)*t,4,a.u+(b.u-a.u)*t,a.v+(b.v-a.v)*t);}
 V Screen(V a){float q=1/a.d;return new V(W/2+a.a*F*S*q,H/2+a.b*F*S*q,q,a.u*q,a.v*q);}
 static int Blend(int a,int b,int f){
 return ((((a&0xff00ff)*(256-f)+(b&0xff00ff)*f)>>8)&0xff00ff)|((((a&0xff00)*(256-f)+(b&0xff00)*f)>>8)&0xff00);}
 void Face(V a,V b,V c,int color){
 if(a.d<4||b.d<4||c.d<4){
 if(a.d<4&&b.d<4&&c.d<4)return;
 if(a.d>=4){if(b.d>=4){V t=a;a=c;c=t;}else{V t=a;a=b;b=t;}}
 if(b.d<4){if(c.d<4){V t=b;b=c;c=t;}Face(Cut(a,c),Cut(b,c),c,color);return;}
 if(c.d<4){Face(Cut(a,b),b,Cut(c,b),color);return;}
 V p=Cut(a,b),q=Cut(a,c);Face(p,b,c,color);Face(p,c,q,color);return;}
 V A=Screen(a),B=Screen(b),C=Screen(c),tmp;
 if(A.b>B.b){tmp=A;A=B;B=tmp;}if(B.b>C.b){tmp=B;B=C;C=tmp;}if(A.b>B.b){tmp=A;A=B;B=tmp;}
 if(C.b<0||A.b>=H||C.b-A.b<.001f||Math.Max(A.a,Math.Max(B.a,C.a))<0||Math.Min(A.a,Math.Min(B.a,C.a))>=W)return;
 float y1=B.b-A.b,y2=C.b-A.b,x1=B.a-A.a,x2=C.a-A.a,det=x1*y2-x2*y1;
 if(Math.Abs(det)<.001f)return;
 float dz=((B.d-A.d)*y2-(C.d-A.d)*y1)/det,du=((B.u-A.u)*y2-(C.u-A.u)*y1)/det,dv=((B.v-A.v)*y2-(C.v-A.v)*y1)/det;
 float inv=1/y2;
 int last=Math.Min(H,(int)Math.Ceiling(C.b));
 for(int j=Math.Max(0,(int)Math.Ceiling(A.b));j<last;j++){
 float t=(j-A.b)*inv,L=A.a+t*x2,R=j<B.b?A.a+x1*(j-A.b)/y1:B.a+(C.a-B.a)*(j-B.b)/(C.b-B.b);
 int l=Math.Max(0,(int)Math.Ceiling(Math.Min(L,R))),r=Math.Min(W,(int)Math.Ceiling(Math.Max(L,R)));
 if(l>=r)continue;
 float z=A.d+(C.d-A.d)*t+(l-L)*dz;
 int pos=j*W+l,end=j*W+r;
 if(color<0){
 float U=A.u+(C.u-A.u)*t+(l-L)*du,T=A.v+(C.v-A.v)*t+(l-L)*dv;
 for(;pos<end;pos++,z+=dz,U+=du,T+=dv)if(z>depth[pos]){
 float k=1/z;int u=(int)(U*k),v=(int)(T*k);
 if((uint)u<Game.Width&&(uint)v<Game.Height){depth[pos]=z;int ix=v*Game.Width+u;
 if(k<(quality==2?720:quality==1?340:120)&&u<Game.Width-1&&v<Game.Height-1){
 int fx=(int)((U*k-u)*256),fy=(int)((T*k-v)*256);
 pixels[pos]=Blend(Blend(tex[ix],tex[ix+1],fx),Blend(tex[ix+Game.Width],tex[ix+Game.Width+1],fx),fy);
 if(k<215){int grain=grit[(((u*8+(fx>>5))&255)<<8)+((v*8+(fy>>5))&255)];
 int soil=pixels[pos];int tu=(u*19+fx*19/256)&511,tv=(v*19+fy*19/256)&511;
 int straw=Textures.grass[(tv<<9)+tu];int texel=((straw>>8)&255)-99;
 int shadeValue=texel+grain/2;pixels[pos]=Blend(soil,shadeValue>0?0xe7d697:0x181813,Math.Abs(shadeValue));}
 }else pixels[pos]=tex[ix];}}
 }else if(pattern&&(color&255)<((color>>8)&255)&&(color&255)<163&&((color>>8)&255)>53&&(color>>16)<210){
 float U=A.u+(C.u-A.u)*t+(l-L)*du,T=A.v+(C.v-A.v)*t+(l-L)*dv;
 int dark=Blend(color,paintDark,202),bright=Blend(color,paintLight,151);
 for(;pos<end;pos++,z+=dz,U+=du,T+=dv)if(z>depth[pos]){
 float scale=density/z;int tx=(int)(U*scale*4),ty=(int)(T*scale*4);
 int n=weave[(((tx>>2)&255)<<8)+((ty>>2)&255)];
 depth[pos]=z;int basecoat=n<128?Blend(dark,color,n*2):Blend(color,bright,(n-128)*2);
 int patina=grit[((tx&255)<<8)+(ty&255)]+(((tx*83+ty*151)^ty)&15)-8;
 pixels[pos]=Blend(basecoat,patina>0?0xc2b395:0x161710,Math.Abs(patina)*2/3);}
 }else for(;pos<end;pos++,z+=dz)if(z>depth[pos]){depth[pos]=z;pixels[pos]=color==0x1000000?Blend(pixels[pos],0x201c15,129):color;}
 }}
 struct P{public float a,b,c;public P(float x,float y,float z){a=x;b=y;c=z;}}
 struct Tri{public int a,b,c,col;public Tri(int x,int y,int z,int color){a=x;b=y;c=z;col=color;}}
 class Mesh{public float paintU,paintV;public int nation;public List<P> points=new List<P>();public List<Tri> faces=new List<Tri>();}
 Mesh build;
 static int Tint(int c,float k){return Math.Min(255,(int)((c>>16)*k))*65536+Math.Min(255,(int)((c>>8&255)*k))*256+Math.Min(255,(int)((c&255)*k));}
 void Quad(int a,int b,int c,int d,int col){build.faces.Add(new Tri(a,b,c,col));build.faces.Add(new Tri(c,d,a,col));}
 void Block(float X,float Y,float Z,float w,float l,float h,int col,float top=1,float shift=0){
 int i=build.points.Count;
 for(int j=0;j<2;j++){
 float a=w*.5f*(j==0?1:top),b=l*.5f*(j==0?1:top),z=Z+h*j,x=X+j*shift;
 build.points.Add(new P(x-a,Y-b,z));build.points.Add(new P(x+a,Y-b,z));build.points.Add(new P(x+a,Y+b,z));build.points.Add(new P(x-a,Y+b,z));}
 Quad(i,i+1,i+5,i+4,Tint(col,.71f));Quad(i+1,i+2,i+6,i+5,Tint(col,.6f));Quad(i+2,i+3,i+7,i+6,Tint(col,.86f));Quad(i+3,i,i+4,i+7,Tint(col,.97f));Quad(i+4,i+5,i+6,i+7,col);
 }
 void Round(float x,float y,float z,float r,float r2,float len,int col,int n=8,bool wheel=false){
 int k=build.points.Count;
 for(int i=0;i<n;i++){float a=i*6.283185f/n,u=(float)Math.Cos(a),v=(float)Math.Sin(a);
 build.points.Add(wheel?new P(x+r*u,y,z+r*v):new P(x+r*u,y+r*v,z));
 build.points.Add(wheel?new P(x+r2*u,y+len,z+r2*v):new P(x+r2*u,y+r2*v,z+len));}
 for(int i=0;i<n;i++){int j=k+i*2,l=k+(i+1)%n*2;Quad(j,j+1,l+1,l,Tint(col,.82f-.22f*(float)Math.Cos(i*6.283/n)));
 if(i>0&&i<n-1){build.faces.Add(new Tri(k+1,j+1,l+1,col));if(wheel)build.faces.Add(new Tri(k,j,l,col));}}
 }
 V[] cache=new V[8192];
 void Model(Mesh m,float X,float Y,float Z,float angle=0,float size=1,float tx=0,float ty=0,bool paint=false,float stride=0,float stance=0){
 if(active!=null){active.Object3D(m,X,Y,Z,angle,size,tx,ty,stride,stance);return;}
 if(cache.Length<m.points.Count)Array.Resize(ref cache,m.points.Count*2);pattern=paint&&!cast;if(pattern){int n=m.nation;weave=prints[n];paintDark=ink[n];paintLight=dust[n];density=n==1?18:n==4?15:n==2?22:10;}
 float c=(float)Math.Cos(angle*rad)*size,s=(float)Math.Sin(angle*rad)*size;
 for(int i=0;i<m.points.Count;i++){P p=m.points[i];if(stride!=0||stance!=0){float hip=Math.Max(0,3.33f-p.c)/3.33f;
 p.a+=stride*hip+(1-Math.Abs(hip*2-1))*.23f*Math.Abs(stride);p.b+=stance*hip;
 p.c+=Math.Abs(stride)*hip*.23f;}float height=Z+p.c*size+tx*p.a+ty*p.b;cache[i]=cast?View(X+p.a*c-p.b*s+.52f*height,Y+p.b*c+p.a*s-.24f*height,0):View(X+p.a*c-p.b*s,Y+p.b*c+p.a*s,height);if(paint){cache[i].u=p.a+p.c*.61f+24+m.paintU;cache[i].v=p.b+p.c*.96f+24+m.paintV;}}
 bool coat=pattern;foreach(Tri t in m.faces){pattern=coat&&t.col<0x1000000&&((t.col>>16)<(t.col>>8&255)*1.24f);Face(cache[t.a],cache[t.b],cache[t.c],t.col<0?t.col:t.col&0xffffff);}pattern=false;}

 Mesh Vehicle(int k,int team,int nation,int tier,bool low){
 build=new Mesh();
 int paint=team==0?0x718476:0x9d8463,dark=team==0?0x46584b:0x635746,mark=team==0?0x36c8ff:0xff6452,rubber=0x252a29,metal=0x515854;
 paint=Tint(new[]{0x649477,0x899352,0x708052,0xb09d77,0x667565,0x72877c,0x897864}[nation],.92f+tier*.08f);
 dark=Tint(paint,.66f);
 if(low){
 if(k==1){Block(0,0,0,3,3,7,paint,.7f);return build;}
 Block(0,0,0,k==0?16:22,13,6,paint,.85f);
 Block(-2,0,6,10,9,k==4?7:4,dark,.84f);
 Block(0,0,10.1f,5,4,1,mark);
 if(k==2)Block(11,0,8,15,2,2,dark);return build;}
 if(k==1){
 if(tier==2)Block(-1.6f,0,2.7f,1.8f,3.8f,3.3f,paint);
 if(tier==1)Block(-1,1,4,.2f,.2f,5,dark);
 Block(0,0,2.4f,2.2f,2.9f,3.3f,paint,.86f);Block(-1.3f,0,3,1.3f,2.3f,2.5f,dark);
 Round(.2f,0,5.6f,1,1,1.5f,0xc79978);Round(0,0,6.6f,1.4f,1.1f,1,paint);
 Block(.9f,0,6.15f,.5f,1.65f,.52f,0x263e42);Block(-1.98f,0,4,.2f,1.7f,.6f,mark);
 foreach(int d in new[]{-1,1})Block(.6f,d*1.5f,3.45f,1.2f,.9f,1.9f,dark,1,-.75f);
 Block(1.7f,0,3.75f,1,4,.75f,rubber);return build;}
 bool tracked=k==2||k==3;
 float L=(k==0?16:23)+tier-1;
 if(tier>0)for(int d=-1;d<=1;d+=2){
 Block(-L*.39f,d*4.8f,5.6f,3.2f,2.9f,2+tier,dark);
 if(tier==2)Block(-2,d*6.2f,4.55f,13,1.2f,1.5f,paint);}
 for(int j=0;j<=nation%3;j++)Block(L*.28f-j*1.35f,0,6.83f,.77f,8,.095f,dark);
 Block(0,0,1.35f,L-2,9,3.3f,dark);
 foreach(int d in new[]{-1,1}){
 if(tracked){Block(0,d*5.45f,.2f,L-1,3.2f,3.6f,rubber);Block(0,d*5.45f,3.6f,L,3.6f,1,paint);}
 int count=tracked?6:k==4?3:2;
 for(int i=0;i<count;i++){
 float a=(i/(float)(count-1)-.5f)*(L-5),r=tracked?1.66f:2.55f;
 Round(a,d*4.85f,r,r,r,d*2.35f,rubber,12,true);
 Round(a,d*7.23f,r,r*.65f,r*.65f,d*.18f,metal,10,true);
 Round(a,d*7.44f,r,r*.27f,r*.27f,d*.15f,dark,7,true);}
 if(tracked)for(int i=-4;i<=4;i++)Block(i*2.44f,d*7.08f,2.9f,2.33f,.34f,1.65f,i%3==0?dark:paint);
 }
 Block(0,0,4.55f,L,12,2.25f,paint,.82f,-.5f);
 for(int i=-1;i<=1;i+=2){Block(L*.45f,i*3.65f,5.1f,.88f,1.6f,.68f,0xffe6a2);Block(-L*.47f,i*3.65f,5.1f,.75f,1.4f,.55f,0xed7044);}
 if(tracked){
 for(int i=0;i<6;i++)Block(-9+i*.65f,0,6.82f,.42f,6,.24f,rubber);
 Block(-.3f,0,6.8f,12,10,3.3f,dark,.72f,-1);
 Block(-1,0,10.12f,8.5f,7.4f,.55f,paint,.91f);
 Round(-2,-1.45f,10.7f,1.95f,1.75f,.63f,dark,10);
 Block(.85f,1.6f,10.63f,2.8f,1.8f,1.1f,rubber);Block(2.28f,1.6f,10.91f,.14f,1.6f,.58f,0x7dc6d2);
 if(k==2){
 Block(6,0,7.3f,5,3.2f,2.6f,paint,.88f);
 Block(13,0,8.3f,14,1.2f,1.25f,metal);
 Block(19,0,8.1f,2.8f,1.65f,1.65f,dark);
 }else for(int d=-1;d<=1;d++){Block(3,d*2.75f,10.7f,14,2.55f,2.55f,paint);Block(10.03f,d*2.75f,11.02f,.2f,2,1.88f,rubber);}
 for(int d=-1;d<=1;d+=2){Block(-1,d*4.75f,7.3f,4,.55f,1.35f,mark);Block(-5,d*3.3f,9,.16f,.16f,6,rubber);}
 }else{
 Block(1,0,6.7f,8,9,3.8f,0x30474e,.81f,-.7f);
 Block(.3f,0,10.5f,7.6f,8.2f,.6f,paint);
 for(int d=-1;d<=1;d+=2){Block(0,4.15f*d,6.45f,.6f,.8f,4.1f,dark);Block(1,d*5.3f,5.65f,3,.6f,.95f,mark);}
 if(k==4){Block(-6,0,6.7f,8,10,5.8f,dark);Block(-6,0,12.55f,6,1.6f,.16f,0xf5f2e7);Block(-6,0,12.57f,1.6f,6,.16f,0xf5f2e7);}
 else{Round(-1,0,11,1.5f,1.5f,1.9f,dark);Block(-1,0,12.9f,1,5,1.2f,mark);Block(-4,-2,7,.14f,.14f,8,rubber);}
 }
 return build;}
 Mesh[,,,] vehicles=new Mesh[2,7,Card.Count,3];
 Mesh UnitModel(int s,int nation,int id,int lod){
 if(vehicles[s,nation,id,lod]==null)vehicles[s,nation,id,lod]=Sculpt(s,nation,id,lod);
 return vehicles[s,nation,id,lod];}
 Mesh[] homes=new Mesh[6],legs=new Mesh[7];Mesh bridge;
 struct Item{public int seed;public float x,y,z,s;public Mesh m;}
 List<Item> items=new List<Item>();
 public void Plant(float X,float Y,int n,float size){items.Add(new Item{x=X,y=Y,z=Height(X,Y),s=size,seed=n+3*((int)(X*7+Y*13)&3)});}
 public void House(int X,int Y,int n){items.Add(new Item{x=X+6,y=Y+4,z=Height(X+6,Y+4),m=homes[n],s=.92f+((int)X&3)*.06f});}
 public Scene(){Atmosphere();SeedLandscape();
 for(int i=0;i<nx;i++)for(int j=0;j<ny;j++){
 float a=i*step,b=j*step,f=Game.Limit((Math.Abs(a-Game.River(b))-38)/195,0,1);
 double q=Math.Sin(a*.016+b*.012)*5+Math.Cos(b*.023-a*.007)*4+Math.Sin(a*.029-b*.035)*2;
 levels[i,j]=(float)(f*(12+q));}
 for(int n=0;n<7;n++){build=legs[n]=new Mesh();build.nation=n;Boot(n);}
 for(int n=0;n<6;n++){build=homes[n]=new Mesh();Village(n);}
 build=commandMast=new Mesh();
 Block(-5,0,4,.27f,.27f,11,0x353934);
 Block(-3,0,12,4,.18f,2.7f,0xe5b94c);
 Block(-3,0,13,4.1f,.2f,.45f,0x292f26);
 build=bridge=new Mesh();Block(0,0,-.6f,72,17,1.6f,0x8c8271);
 foreach(int d in new[]{-1,1}){Block(0,d*8,1,72,.72f,1.7f,0xa69b85);
 for(int i=-3;i<=3;i++)Block(i*10,d*8,1,1.15f,1.1f,2.5f,0x64635a);}
 for(int j=-5;j<=5;j++)Block(j*6,0,1,3,.38f,.06f,0xf7edd5);
 }
 public void Texture(Bitmap map){
 var data=map.LockBits(new Rectangle(0,0,Game.Width,Game.Height),ImageLockMode.ReadOnly,PixelFormat.Format32bppArgb);Marshal.Copy(data.Scan0,tex,0,tex.Length);map.UnlockBits(data);Fields();BuildForest();Routes();}
 V[,] grid=new V[nx,ny];
 Mesh commandMast;
 static void MapRim(Action<int,int,int,int> segment){
 for(int i=0;i<Game.Width;i+=step){segment(i,0,i+step,0);segment(i,Game.Height,i+step,Game.Height);}
 for(int j=0;j<Game.Height;j+=step){segment(0,j,0,j+step);segment(Game.Width,j,Game.Width,j+step);}}
 void Landscape(Game game){
 MapRim((ax,ay,bx,by)=>{
 V top=View(ax,ay,levels[ax/step,ay/step]),end=View(bx,by,levels[bx/step,by/step]);
 V low=View(ax,ay,-60),bottom=View(bx,by,-60);
 Face(top,end,bottom,0x211c16);Face(top,low,bottom,0x15120f);});
 for(int i=0;i<nx;i++)for(int j=0;j<ny;j++){
 int a=i*step,b=j*step;
 bool edge=i<=1||j<=1||i>=nx-2||j>=ny-2;
 V p=grid[i,j]=View(a,b,levels[i,j]);
 if(i==0||j==0||!edge&&(p.d< -26||Math.Abs(p.a)>.86f*p.d+49||Math.Abs(p.b)>.49f*p.d+49))continue;
 const int col=-1;
 Face(grid[i-1,j-1],grid[i,j-1],p,col);Face(grid[i-1,j-1],grid[i-1,j],p,col);}
 Array.Copy(depth,terrainZ,W*H);if(dist<=580)Array.Copy(pixels,undergrowth,W*H);
 foreach(Item road in roads){V r=View(road.x,road.y,road.z);if(r.d> -65&&r.d<380&&Math.Abs(r.a)<.86f*r.d+72&&Math.Abs(r.b)<.5f*r.d+72)Model(road.m,0,0,0);}
 CpuWoods();
 foreach(Item m in items)if(m.m!=null){V t=View(m.x,m.y,m.z);
 if(t.d< -16||Math.Abs(t.a)>.86f*t.d+20||Math.Abs(t.b)>.49f*t.d+26)continue;
 Model(m.m,m.x,m.y,m.z,0,m.s);}
 Pasture();for(int i=0;i<3;i++)Model(bridge,Game.zx[i],Game.zy[i],0); int skyOffset=(int)(yaw*2.8444f);int horizon=(int)(H*.5f-sp*F*S/cp);
 for(int j=0;j<H;j++)for(int i=j*W;i<(j+1)*W;i++){
 float q=depth[i];if(q==0){pixels[i]=j>=horizon?0x020306:sky[(int)Game.Limit(250+(j-horizon)*.74f/S,0,255)*1024+(((int)((i-j*W)*.69f/S)+skyOffset)&1023)];continue;}
 if(q<.00625f){
 int f=(int)Game.Limit((1/q-Math.Max(160,dist*.92f))*(dist<210?.285f:.039f),0,246),c=pixels[i];
 pixels[i]=((((c&0xff00ff)*(256-f)+0xd000ba*f)>>8)&0xff00ff)|((((c&0xff00)*(256-f)+0xd100*f)>>8)&0xff00);}}

 }
 void Shadow(float a,float b,float z,float r,float l){
 if(active!=null){active.Ring(a,b,r,0,0,l);return;}
 V p=View(a,b,z+.17f);V last=View(a+r,b,z+.17f);
 for(int i=1;i<=12;i++){float u=a+r*(float)Math.Cos(i*Math.PI/6),v=b+l*(float)Math.Sin(i*Math.PI/6);
 V t=View(u,v,Height(u,v)+.22f);Face(p,last,t,0x1000000);last=t;}}

 int lastWidth;
 public Bitmap Render(Game game,int side){
 Sync();
 bool changed=x!=lastX||y!=lastY||dist!=lastDist||yaw!=lastYaw||pitch!=lastPitch;
 bool fast=quality==1&&changed;
 Bitmap target=fast?moving:buffer;
 W=target.Width;H=target.Height;S=W/1440f;
 int count=W*H;
 if(changed||lastWidth!=W){
 lastWidth=W;
 Array.Clear(depth,0,count);Landscape(game);
 lastX=x;lastY=y;lastDist=dist;lastYaw=yaw;lastPitch=pitch;
 if(!fast)Array.Copy(pixels,background,count);Array.Copy(terrainZ,depth,count);
 }else{Array.Copy(terrainZ,depth,count);Array.Copy(background,pixels,count);}
 if(dist<=580)foreach(Unit u in game.units)if(u.k<6&&game.Visible(side,u)&&Game.InTrees(u))Clearing(View(u.x,u.y,Height(u.x,u.y)),u.k==1?22:26);
 DrawUnits(game,side,fast);
 var bits=target.LockBits(new Rectangle(0,0,W,H),ImageLockMode.WriteOnly,PixelFormat.Format32bppRgb);Marshal.Copy(pixels,0,bits.Scan0,count);target.UnlockBits(bits);return target;}
 void DrawUnits(Game game,int side,bool fast){
 if(marks!=null&&marks.Count>0)foreach(Unit t in game.units)if(marks.Contains(t.id))Halo(t);
 foreach(Unit u in game.units){
 if(u.house>=0||!game.Visible(side,u))continue;
 float z=Height(u.x,u.y);int s=u.s==side?0:1;
 V center=View(u.x,u.y,z);
 if(center.d< -25||Math.Abs(center.a)>.86f*center.d+35||Math.Abs(center.b)>.49f*center.d+95)continue;
 int lod=center.d>(quality==0?150:quality==1?(fast?234:325):445)?1:center.d>(quality==0?72:quality==1?(fast?82:125):170)?2:0;
 Mesh model=UnitModel(s,game.army[u.s],u.card==null?u.k*3+1:u.card.id,lod);
 if(Math.Abs(u.x-Game.River(u.y))<34&&Game.zy.Any(j=>Math.Abs(j-u.y)<10))z+=1;
 if(u.k>=6){
 Shadow(u.x,u.y,z,13,7);
 float alt=z+u.Lift;
 Model(model,u.x,u.y,alt,u.angle,1,0,0,lod==0);
 if(u.k==6)Model(Rotor(),u.x-.5f,u.y,alt+RotorHeight(u.card.id),game.time*745);
 continue;}
 if(u.k==1){
 for(int j=-2;j<=2;j++){
 float sideOffset=j*6.3f,along=-Math.Abs(j)*3.86f+1.6f*Sin(j*4+u.id);
 float a=u.x+along*Cos(u.angle*rad)-sideOffset*Sin(u.angle*rad),b=u.y+along*Sin(u.angle*rad)+sideOffset*Cos(u.angle*rad),t=Height(a,b);
 if(lod==1){Model(model,a,b,t,u.angle);continue;}
 Shadow(a+1.2f,b+.35f,t,2.44f,1.12f);
 bool walking=u.D(u.a,u.b)>3;
 float swing=walking?.91f*Sin(game.time*13+j):.22f*Sin(2+j*4);
 float facing=u.angle+(walking?0:Sin(j*2.7+u.id)*19);
 for(int d=-1;d<=1;d+=2){float theta=facing*rad;
 Model(legs[game.army[u.s]],a-d*.43f*Sin(theta),b+d*.43f*Cos(theta),t,facing,1,0,0,lod==0,swing*d,d*.24f);}
 Model(model,a,b,t+(walking?.09f*Cos(game.time*26+j*2):0),facing,1,0,0,lod==0);}
 }else{if(lod==0){Footprint(u.x+1.6f,u.y+.63f,u.angle,11.4f,u.k==2||u.k==3?6.85f:5.05f);Footprint(u.x,u.y,u.angle,10.4f,5.95f);}else Shadow(u.x+1,u.y+1,z,14,10);float dx=(Height(u.x+9,u.y)-Height(u.x-9,u.y))/18,dy=(Height(u.x,u.y+7)-Height(u.x,u.y-7))/14;
 float co=(float)Math.Cos(u.angle*rad),si=(float)Math.Sin(u.angle*rad);
 Model(model,u.x,u.y,z-.065f,u.angle,1,dx*co+dy*si,dy*co-dx*si,lod==0);if(u.Command)Model(commandMast,u.x,u.y,z,u.angle);if(lod==0&&active==null)Relief(center);}
 }
 }
}



