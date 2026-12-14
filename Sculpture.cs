using System;
using System.Collections.Generic;
partial class Scene {
 const int Coal=0x20201e, Rubber=0x302e28, Rim=0x736d5d, WindowGlass=0x243b43, Ivory=0xe1dcc0;
 static readonly int[] Livery={0x757b57,0x918d6d,0x596040,0xb6a27c,0x505c40,0x66714c,0x686b48};
 int olive,shade,edge,insignia,variant,serial;bool fine;
 static P At(float a,float b,float c){return new P(a,b,c);}
 static P Sub(P p,P q){return At(p.a-q.a,p.b-q.b,p.c-q.c);}
 static P Add(P p,P q){return At(p.a+q.a,p.b+q.b,p.c+q.c);}
 static P Mul(P p,float s){return At(p.a*s,p.b*s,p.c*s);}
 static P Cross(P p,P q){return At(p.b*q.c-p.c*q.b,p.c*q.a-p.a*q.c,p.a*q.b-p.b*q.a);}
 static P Norm(P p){return Mul(p,1/(float)Math.Sqrt(.000001+p.a*p.a+p.b*p.b+p.c*p.c));}
 static float Cos(double a){return (float)Math.Cos(a);}
 static float Sin(double a){return (float)Math.Sin(a);}
 static float Super(float x,float e){return Math.Sign(x)*(float)Math.Pow(Math.Abs(x),e);}
 static int Lit(int col,P normal){
 float key=-.46f*normal.a+.29f*normal.b+.82f*normal.c;
 return Tint(col,.61f+.17f*normal.c+.55f*Math.Max(0,key)+.11f*Math.Abs(normal.a));}
 void Surface(P a,P b,P c,P d,int color){
 int n=build.points.Count;build.points.Add(a);build.points.Add(b);build.points.Add(c);build.points.Add(d);
 Quad(n,n+1,n+2,n+3,color);}
 // Sections are perpendicular to X or Z. Each ring specifies the axis, centre, and two radii.
 void Loft(bool upright,int col,int n,float roundness,params float[] sections){
 int count=sections.Length/5,first=build.points.Count;
 for(int k=0;k<count;k++){
 int h=k*5;
 for(int i=0;i<n;i++){
 double angle=i*Math.PI*2/n;
 float a=sections[h+1]+sections[h+3]*Super(Cos(angle),roundness),b=sections[h+2]+sections[h+4]*Super(Sin(angle),roundness);
 build.points.Add(upright?At(a,b,sections[h]):At(sections[h],a,b));}}
 for(int k=0;k<count;k++)for(int i=0;i<n;i++){
 int a=first+n*k+i,b=first+n*k+(i+1)%n;
 if(k==0||k==count-1){
 if(i>0&&i<n-1)build.faces.Add(new Tri(first+n*k,a,b,Tint(col,k==0?.58f:upright?1.24f:.67f)));}
 if(k==0)continue;
 P v=build.points[a],v1=build.points[b];
 P normal=Norm(Cross(Sub(v1,v),Sub(v,build.points[a-n])));
 Quad(a-n,b-n,b,a,Lit(col,normal));}}
 void Tube(P a,P b,float r,float end,int col,int n=8){
 P axis=Norm(Sub(b,a)),u=Norm(Cross(axis,Math.Abs(axis.c)>.8f?At(0,1,0):At(0,0,1))),v=Cross(axis,u);
 int start=build.points.Count;
 for(int i=0;i<n;i++){
 double angle=i*Math.PI*2/n;P q=Add(Mul(u,Cos(angle)),Mul(v,Sin(angle)));
 build.points.Add(Add(a,Mul(q,r)));build.points.Add(Add(b,Mul(q,end)));}
 for(int i=0;i<n;i++){
 int k=start+i*2,l=start+(i+1)%n*2;double angle=(i+.5)*Math.PI*2/n;
 Quad(k,l,l+1,k+1,Lit(col,Add(Mul(u,Cos(angle)),Mul(v,Sin(angle)))));
 if(i>0&&i<n-1){build.faces.Add(new Tri(start,k,l,Lit(col,Mul(axis,-1))));build.faces.Add(new Tri(start+1,k+1,l+1,Lit(col,axis)));}}}
 void Rod(float x,float y,float z,float X,float Y,float Z,float radius,int color){
 Tube(At(x,y,z),At(X,Y,Z),radius,radius,color,6);}
 void Panel(float x,float y,float z,float l,float w,float h,int c){
 Block(x,y,z,l,w,h,c,.96f);if(fine&&l>.8f&&w>.8f)Block(x,y,z+h,l*.95f,w*.94f,.038f,Tint(c,1.22f));}
 void Disc(float x,float y,float z,float radius,float h,int color){
 Tube(At(x,y,z),At(x,y,z+h),radius,radius,color,fine?16:8);}
 void Tyre(float x,int d,float y,float z,float r,float thickness,bool track){
 int firstTyre=build.faces.Count;float outY=d*y;
 int n=fine?20:10;
 Tube(At(x,d*(y-thickness),z),At(x,outY,z),r,r*.97f,Rubber,n);
 Tube(At(x,outY,z),At(x,outY+.09f*d,z),r*.75f,r*.73f,Coal,n);
 for(int h=firstTyre;h<build.faces.Count;h++){Tri t=build.faces[h];t.col|=1<<24;build.faces[h]=t;} Tube(At(x,outY+.09f*d,z),At(x,outY+.17f*d,z),r*.64f,r*.59f,track?olive:Rim,n);
 if(!fine)return;
 Tube(At(x,outY+.17f*d,z),At(x,outY+.2f*d,z),r*.48f,r*.48f,shade,16);
 Tube(At(x,outY+.2f*d,z),At(x,outY+.3f*d,z),r*.26f,r*.21f,olive,10);
 for(int j=0;j<8;j++){
 double a=j*Math.PI/4;
 Block(x+r*.36f*Cos(a),outY+d*.23f,z+r*.36f*Sin(a)-.046f,.105f,.07f,.104f,0xaca38a);}
 if(!track)for(int j=0;j<24;j++){
 double a=j*Math.PI/12;P p=At(x+(r+.008f)*Cos(a),outY,z+(r+.008f)*Sin(a));
 P v=At(-Sin(a)*.21f,0,Cos(a)*.21f),w=At(.08f,-thickness*d,0);
 Surface(Sub(p,v),Add(p,v),Add(Add(p,v),w),Add(Sub(p,v),w),Lit(0x48433a,At(Cos(a),0,Sin(a)))|(1<<24));}}
 static string[] numerals={"abcdef","bc","abged","abgcd","fgbc","afgcd","afgecd","abc","abcdefg","abcdfg"};
 void Serial(float x,float y,float z,float size,int d){
 for(int i=0;i<3;i++){
 int digit=serial/(i==0?100:i==1?10:1)%10;
 foreach(char q in numerals[digit]){
 float a=(i-1)*.84f,b=0;
 bool h=q=='a'||q=='g'||q=='d';
 if(h)b=q=='a'?.57f:q=='d'?-.57f:0;
 else {a+=q=='b'||q=='c'?.28f:-.28f;b=q=='b'||q=='f'?.29f:-.29f;}
 Block(x+a*d*size,y,z+(b-(h?.046f:.245f))*size,(h?.53f:.093f)*size,.032f,(h?.093f:.49f)*size,Ivory);}}}
 void Tracks(int d,int wheels){
 float y=5.1f*d;
 Block(0,y,.27f,19.4f,2.4f,2.94f,Coal,1.08f);
 for(int i=0;i<wheels;i++){
 float a=-8.05f+i*16.1f/(wheels-1);Tyre(a,d,6.32f,1.64f,wheels==7?1.32f:1.53f,2.22f,true);}
 Tyre(10,d,6.23f,2.49f,1.12f,2.22f,true);Tyre(-10,d,6.23f,2.49f,1.12f,2.22f,true);
 if(fine)Belt(y); Panel(0,y,3.74f,23.5f,3.18f,.31f,shade);
 int panels=variant%2==0?7:9;
 for(int i=0;i<panels;i++){
 float len=21.7f/panels,xx=-10.85f+len*(i+.5f);
 float baseZ=variant==0?3.14f:variant==2?2.36f:2.73f;
 Block(xx,d*6.66f,baseZ,len-.07f,.32f,4.35f-baseZ,i%3==0?shade:olive);
 if(fine){
 Block(xx,d*6.855f,baseZ+.24f,len-.16f,.12f,3.97f-baseZ,i%4==1?shade:olive);
 for(int j=-1;j<=1;j+=2)Block(xx+j*(len*.5f-.25f),d*6.94f,3.91f,.108f,.08f,.106f,Rim);
 Panel(xx,y,4.07f,len-.085f,2.62f,.34f,olive);
 Block(xx,d*6.92f,baseZ+.11f,len-.2f,.09f,.074f,0x41392d);
 for(int j=-1;j<=1;j+=2){
 Block(xx+j*(len*.5f-.39f),d*6.89f,4.17f,.36f,.25f,.19f,shade);
 Block(xx+j*(len*.5f-.39f),d*6.89f,4.34f,.23f,.22f,.054f,Rim);}
 Block(xx,d*6.33f,4.42f,len-.16f,.09f,.07f,edge);}}
 }
 void Crawler(bool support){
 int count=(country==3||country==4||variant==5)?7:6;
 Loft(true,olive,16,.21f,1.1f,0,0,9.7f,4.3f,3.46f,.29f,0,11.67f,5.51f,4.54f,-.2f,0,11.31f,5.62f,5.25f,-1.23f,0,9.91f,5.12f);
 for(int d=-1;d<=1;d+=2){
 Tracks(d,count);
 Panel(-8,d*4.9f,4.35f,4.6f,2.25f,.76f,olive);
 Panel(6.6f,d*5.25f,4.36f,4.36f,2.33f,.63f,olive);
 Block(10.47f,d*4.83f,4.35f,1.15f,1.6f,.63f,shade);
 Tube(At(11.04f,d*4.88f,4.63f),At(11.15f,d*4.88f,4.63f),.26f,.23f,0xffe6af,10);
 if(fine){
 for(int i=-1;i<=1;i++)Rod(11.19f,d*4.88f+i*.29f,4.3f,11.19f,d*4.88f+i*.29f,5.05f,.036f,shade);
 Rod(11.18f,d*4.51f,5.02f,11.18f,d*5.23f,5.02f,.045f,olive);
 for(int i=0;i<10;i++)Panel(-10.5f+i*.42f,d*2,5.24f,.28f,3.39f,.13f,i%2==0?Coal:shade);
 for(int i=0;i<5;i++)for(int j=0;j<4;j++)Panel(5.1f+i*.83f,d*(.63f+j*1.1f),5.24f,.77f,1.01f,.19f,i%2==0?olive:shade);
 for(int i=0;i<4;i++){float x=-9.5f+i*1.1f;Rod(x,d*5.91f,5.17f,x,d*5.91f,5.65f,.06f,shade);}
 Rod(-9.5f,d*5.91f,5.65f,-6.2f,d*5.91f,5.65f,.063f,edge);
 
 Rod(-10.46f,d*6.18f,5.19f,-5.7f,d*6.18f,5.19f,.065f,edge);
 for(int i=0;i<6;i++)Block(10.03f,d*(.34f+i*.65f),4.77f,.61f,.56f,.117f,i%2==0?shade:olive,.81f);
 for(int i=0;i<4;i++){float x=-4.5f+i*2.35f;
 Block(x,d*5.61f,4.41f,2.16f,1.77f,.31f,shade);
 Block(x,d*5.61f,4.71f,2.05f,1.66f,.11f,olive);
 Block(x,d*6.42f,4.48f,.42f,.19f,.22f,Rim);}
 Block(-11.49f,d*4.82f,4.12f,.29f,.92f,.38f,0xa32d1d);}
 }
 Disc(0,0,5.08f,4.66f,.43f,Coal);
 bool soft=country==2||country==0||country==1&&variant!=2;
 float high=support?8.57f:variant==2?8.32f:7.94f;
 Loft(true,olive,soft?32:16,soft?.96f:.31f,
 5.41f,-.28f,0,5.11f,4.51f,5.72f,-.3f,0,5.79f,4.79f,6.19f,-.31f,0,5.96f,4.97f,high-.88f,-.68f,0,5.43f,4.57f,high-.33f,-.88f,0,4.87f,4.16f,high,-1,0,4.2f,3.77f);
 for(int d=-1;d<=1;d+=2){
 Panel(-4.05f,d*4.22f,6.04f,4.15f,1.93f,1.49f,shade);
 Block(-4.1f,d*5.21f,6.09f,3.84f,.12f,1.36f,olive);
 if(fine){
 Serial(-4.03f,d*5.29f,6.77f,.87f,d);Patch(-8.04f,d*6.96f,3.62f,1.19f,d);
 for(int i=0;i<7;i++){
 double a=.27+i*.193;
 float x=-.17f+(soft?6.14f:6.48f)*Cos(a),y=d*(soft?5.38f:5.76f)*Sin(a);
 int start=build.points.Count;
 Block(0,0,6.12f,1.04f,.88f,1.49f,i%3==0?shade:olive,.96f);
 Block(0,.448f,6.27f,.93f,.064f,1.16f,i%2==0?olive:shade,.97f);
 Block(.27f,.493f,7.23f,.112f,.07f,.11f,Rim);
 Block(-.27f,.493f,7.23f,.112f,.07f,.11f,Rim);
 for(int j=start;j<build.points.Count;j++){var p=build.points[j];float r=.52f*(p.c-6.12f);build.points[j]=At(x-p.a*Sin(a)+(p.b-r)*Cos(a),y+d*(p.a*Cos(a)+(p.b-r)*Sin(a)),p.c);}
 }
 Rod(-6.43f,d*4.47f,5.98f,-6.43f,d*4.47f,7.88f,.09f,shade);
 Rod(-6.43f,d*4.47f,7.88f,-6.43f,0,7.88f,.09f,edge);
 }
 Disc(-1.32f,d*1.85f,high,1.31f,.23f,shade);Disc(-1.32f,d*1.85f,high+.23f,1.1f,.23f,olive);
 if(fine){
 Rod(-.7f,d*1.81f,high+.43f,-.7f,d*1.81f,high+.71f,.074f,shade);
 Rod(-1.6f,d*1.81f,high+.43f,-1.6f,d*1.81f,high+.71f,.074f,shade);
 Rod(-.7f,d*1.81f,high+.71f,-1.6f,d*1.81f,high+.71f,.074f,shade);
 for(int i=0;i<7;i++){double a=i*.89;Block(-1.32f+1.16f*Cos(a),d*1.85f+1.16f*Sin(a),high+.16f,.27f,.27f,.19f,Rim);}
 Panel(1.37f,d*1.87f,high,1.43f,1.16f,.62f,shade);
 Block(2.105f,d*1.87f,high+.22f,.14f,.95f,.33f,WindowGlass);
 Disc(-3.9f,2.88f*d,high-.24f,.22f,.7f,shade);
 Rod(-3.9f,d*2.88f,high+.41f,-4.24f,d*2.88f,high+5.3f+d*.85f,.049f,Coal);}
 }
 if(!support){
 Tube(At(3.21f,0,6.81f),At(6.4f,0,6.81f),1.48f,.94f,olive,12);
 Tube(At(6.38f,0,6.81f),At(18.9f,0,6.81f),.53f,.34f,olive,12);
 foreach(float a in new[]{6.5f,7.08f,10.7f,11.4f,15.2f,18.75f}){float r=a<10?.62f:a<13?.55f:.415f;Tube(At(a,0,6.81f),At(a+.23f,0,6.81f),r,r,shade,12);}
 Tube(At(18.92f,0,6.81f),At(19.02f,0,6.81f),.29f,.27f,0x121412,10);
 }else{
 for(int i=-2;i<=2;i++){float y=i*1.26f;
 Tube(At(-5,y,high+1),At(6,y,high+4.4f),.65f,.62f,i%2==0?olive:shade,10);
 Tube(At(6,y,high+4.4f),At(6.12f,y,high+4.44f),.49f,.49f,Coal,10);}
 Panel(-2,0,high,4,6.2f,1.6f,shade);
 for(int i=-1;i<=1;i++)Rod(-4+i*4,-3.3f,high+2.1f+i*1.22f,-4+i*4,3.3f,high+2.1f+i*1.22f,.14f,edge);}
 }
}
partial class Scene {
 bool cast;
 byte[] mask=new byte[864*512],softMask=new byte[864*512];
 void GroundShade(){
 for(int i=0;i<W*H;i++)mask[i]=(byte)(depth[i]>0?181:0);
 for(int j=0;j<H;j++){
 int a=j*W,sum=0;
 for(int i=-6;i<W;i++){
 if(i+6<W)sum+=mask[a+i+6];if(i<0)continue;
 if(i>=7)sum-=mask[a+i-7];softMask[a+i]=(byte)(sum/13);}}
 Array.Clear(depth,0,W*H);Array.Clear(pixels,0,W*H);
 for(int i=0;i<W;i++){
 int sum=0;
 for(int j=-4;j<H;j++){
 if(j+4<H)sum+=softMask[(j+4)*W+i];if(j<0)continue;
 if(j>=5)sum-=softMask[(j-5)*W+i];pixels[j*W+i]=((sum/9)<<24)|0x090806;}}}
 void Details(){
 int[] offsets={2,-2,W*2,-W*2,5+5*W,-5+5*W,5-5*W,-5-5*W,11,-11,W*11,-W*11};
 for(int i=0;i<W*H;i++){
 float z=depth[i];if(z<=0)continue;
 int occlusion=0,rimLight=0;
 if(i>=12*W&&i<W*(H-12))foreach(int off in offsets){
 float delta=(depth[i+off]-z)/(z*z);
 if(delta>.39f&&delta<5)occlusion+=9;
 if(delta<-.61f&&(off==-2||off==-2*W))rimLight+=19;}
 int c=Tint(pixels[i],1.09f-occlusion*.0047f);
 pixels[i]=unchecked((int)0xff000000)|(rimLight==0?c:Blend(c,0xffebc4,rimLight));}}
}





partial class Scene{
 // Bake a light-space depth buffer once per near mesh. It also supplies
 // local crevice contrast under rails and around inset surfaces.
 readonly float[] sunDepth=new float[256*256];
 void BakeLight(Mesh m){
 Array.Clear(sunDepth,0,sunDepth.Length);
 var pp=new P[m.points.Count];
 for(int j=0;j<pp.Length;j++){
 var v=m.points[j];pp[j]=At(128+5.25f*(v.a+.64f*v.c),128+5.25f*(v.b-.42f*v.c),v.c+1);}
 foreach(var t in m.faces){
 P a=pp[t.a],b=pp[t.b],c=pp[t.c];
 int x0=Math.Max(0,(int)Math.Ceiling(Math.Min(a.a,Math.Min(b.a,c.a)))),x1=Math.Min(255,(int)Math.Max(a.a,Math.Max(b.a,c.a)));
 int y0=Math.Max(0,(int)Math.Ceiling(Math.Min(a.b,Math.Min(b.b,c.b)))),y1=Math.Min(255,(int)Math.Max(a.b,Math.Max(b.b,c.b)));
 P p=Sub(b,a),q=Sub(c,a);float det=p.a*q.b-p.b*q.a;
 if(Math.Abs(det)<.01f)continue;
 float div=1/det;
 for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++){
 float u=((x-a.a)*q.b-(y-a.b)*q.a)*div,v=((y-a.b)*p.a-(x-a.a)*p.b)*div;
 if(u<0||v<0||u+v>1)continue;
 int i=y*256+x;sunDepth[i]=Math.Max(sunDepth[i],a.c+u*p.c+v*q.c);}}
 for(int j=0;j<m.faces.Count;j++){
 Tri t=m.faces[j];P a=pp[t.a],b=pp[t.b],c=pp[t.c];
 P p=Mul(Add(Add(a,b),c),1f/3);
 int x=(int)(p.a+.5f),y=(int)(p.b+.5f);if(x<2||y<2||x>=254||y>=254)continue;
 int dark=0;
 for(int v=-1;v<=1;v++)for(int u=-1;u<=1;u++)if(sunDepth[(y+v)*256+x+u]>p.c+.27f)dark++;
 int col=t.col&0xffffff;
 float light=1.09f-.042f*dark;
 if(p.c<3.8f)light*=.92f;
 if((col&255)>165)light=1;
 t.col=Tint(col,light)|(t.col&0x1000000);m.faces[j]=t;}}
 void Belt(float y){
 var path=new System.Collections.Generic.List<P>();
 for(int i=-15;i<=15;i++)path.Add(At(i*.54f,y,.12f));
 for(int d=0;d<2;d++){
 int sign=d==0?1:-1;
 if(sign<0)for(int i=18;i>=-18;i--)path.Add(At(i*.54f,y,3.71f));
 for(int i=1;i<=5;i++){
 int j=sign==1?i:6-i;
 if(sign==1)path.Add(At(8.1f+j*.52f,y,.12f+j*.24f));}
 for(int i=0;i<=7;i++){double a=-1.05+i*.374;if(sign<0)a=1.568-i*.374;
 path.Add(At(sign*(10+1.25f*Cos(a)),y,2.46f+1.25f*Sin(a)));}
 if(sign<0)for(int j=5;j>=1;j--)path.Add(At(-8.1f-j*.52f,y,.12f+j*.24f));}
 for(int i=0;i<path.Count;i++){
 P a=path[i],b=path[(i+1)%path.Count],mid=Mul(Add(a,b),.5f),axis=Sub(b,a);
 float len=(float)Math.Sqrt(axis.a*axis.a+axis.c*axis.c);if(len<.04f)continue;
 int start=build.points.Count;
 Block(0,0,-.106f,len+.016f,2.72f,.212f,0x35312b);
 Block(0,0,-.155f,len*.73f,2.58f,.096f,i%4==0?0x594e41:0x493f35);
 Block(0,0,-.196f,.086f,2.67f,.06f,0x756851);
 for(int j=start;j<build.points.Count;j++){P p=build.points[j];
 build.points[j]=At(mid.a+(p.a*axis.a-p.c*axis.c)/len,y+p.b,mid.c+(p.a*axis.c+p.c*axis.a)/len);}}}
}

