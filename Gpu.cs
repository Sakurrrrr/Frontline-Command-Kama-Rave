using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;
using System.Windows.Forms;
partial class Scene{
 public sealed partial class Renderer:IDisposable{
 [DllImport("opengl32.dll")] static extern void glEnable(int cap);
 [DllImport("opengl32.dll")] static extern void glDisable(int cap);
 [DllImport("opengl32.dll")] static extern void glViewport(int x,int y,int w,int h);
 [DllImport("opengl32.dll")] static extern void glClear(int mask);
 [DllImport("opengl32.dll")] static extern void glMatrixMode(int mode);
 [DllImport("opengl32.dll")] static extern void glLoadIdentity();
 [DllImport("opengl32.dll")] static extern void glLoadMatrixf(float[] a);
 [DllImport("opengl32.dll")] static extern void glMultMatrixf(float[] a);
 [DllImport("opengl32.dll")] static extern void glFrustum(double l,double r,double b,double t,double n,double f);
 [DllImport("opengl32.dll")] static extern void glPushMatrix();
 [DllImport("opengl32.dll")] static extern void glPopMatrix();
 [DllImport("opengl32.dll")] static extern void glTranslatef(float x,float y,float z);
 [DllImport("opengl32.dll")] static extern void glRotatef(float a,float x,float y,float z);
 [DllImport("opengl32.dll")] static extern void glScalef(float x,float y,float z);
 [DllImport("opengl32.dll")] static extern void glColor4ub(byte r,byte g,byte b,byte a);
 [DllImport("opengl32.dll")] static extern void glVertex3f(float x,float y,float z);
 [DllImport("opengl32.dll")] static extern void glTexCoord2f(float u,float v);
 [DllImport("opengl32.dll")] static extern void glBegin(int n);
 [DllImport("opengl32.dll")] static extern void glEnd();
 [DllImport("opengl32.dll")] static extern void glGenTextures(int n,out int id);
 [DllImport("opengl32.dll")] static extern void glBindTexture(int target,int id);
 [DllImport("opengl32.dll")] static extern void glTexParameteri(int target,int key,int value);
 [DllImport("opengl32.dll")] static extern void glTexImage2D(int target,int level,int format,int width,int height,int border,int layout,int type,IntPtr data);
 [DllImport("opengl32.dll")] static extern void glTexSubImage2D(int target,int level,int x,int y,int width,int height,int layout,int type,IntPtr data);
 [DllImport("opengl32.dll")] static extern void glBlendFunc(int a,int b);
 [DllImport("opengl32.dll")] static extern void glFogfv(int mode,float[] f);
 [DllImport("opengl32.dll")] static extern void glFogf(int mode,float f);
 [DllImport("opengl32.dll")] static extern void glFogi(int mode,int v);
 [DllImport("opengl32.dll")] static extern int glGenLists(int n);
 [DllImport("opengl32.dll")] static extern void glNewList(int id,int mode);
 [DllImport("opengl32.dll")] static extern void glEndList();
 [DllImport("opengl32.dll")] static extern void glCallList(int id);
 [DllImport("opengl32.dll")] static extern void glDeleteLists(int id,int n);
 [DllImport("opengl32.dll")] static extern void glInterleavedArrays(int format,int stride,IntPtr data);
 [DllImport("opengl32.dll")] static extern void glDrawArrays(int kind,int first,int count);
 [DllImport("opengl32.dll")] static extern void glReadPixels(int x,int y,int w,int h,int format,int type,IntPtr dest);
 [DllImport("opengl32.dll")] static extern int glGetError();
 [DllImport("opengl32.dll")] static extern IntPtr glGetString(int what);
 [DllImport("opengl32.dll")] static extern IntPtr wglCreateContext(IntPtr dc);
 [DllImport("opengl32.dll")] static extern bool wglMakeCurrent(IntPtr dc,IntPtr ctx);
 [DllImport("opengl32.dll")] static extern bool wglDeleteContext(IntPtr ctx);
 [DllImport("opengl32.dll")] static extern IntPtr wglGetCurrentContext();
 [DllImport("user32.dll")] static extern IntPtr GetDC(IntPtr w);
 [DllImport("user32.dll")] static extern int ReleaseDC(IntPtr w,IntPtr dc);
 [DllImport("gdi32.dll")] static extern int ChoosePixelFormat(IntPtr dc,ref PixelFormatDesc fmt);
 [DllImport("gdi32.dll")] static extern int GetPixelFormat(IntPtr dc);
 [DllImport("gdi32.dll")] static extern bool SetPixelFormat(IntPtr dc,int id,ref PixelFormatDesc fmt);
 [DllImport("gdi32.dll")] static extern bool SwapBuffers(IntPtr dc);
 [StructLayout(LayoutKind.Sequential)]struct PixelFormatDesc{
 public ushort size,version;public uint flags;
 public byte type,color,r,rs,g,gs,b,bs,a,alphaShift,acc,ar,ag,ab,aa,depth,stencil,aux,layer,res;
 public uint mask,visible,damage;}
 const int Tex=3553,Depth=2929,BlendMode=3042,Fog=2912,Triangles=4;
 IntPtr window,dc,rc;
 readonly Scene s;
 public string Name;
 public readonly Bitmap Overlay=new Bitmap(1440,810,PixelFormat.Format32bppPArgb);
 public Graphics Ui;
 int field,foliage,skyTex,hud,land,buildings,grass,water,river,branches;
 [DllImport("opengl32.dll")] static extern void glDepthFunc(int func);
 [DllImport("opengl32.dll")] static extern void glAlphaFunc(int func,float cutoff);
 [DllImport("opengl32.dll")] static extern void glDepthMask(byte flag);
 Dictionary<Mesh,int> lists=new Dictionary<Mesh,int>();
 Dictionary<Grove,int> distant=new Dictionary<Grove,int>();
 public Renderer(Scene scene,IntPtr handle,bool allowSoftware=false){
 s=scene;window=handle;
 try{
 dc=GetDC(handle);
 PixelFormatDesc fmt=new PixelFormatDesc{size=40,version=1,flags=37,color=32,depth=24};
 if(GetPixelFormat(dc)==0){
 int id=ChoosePixelFormat(dc,ref fmt);if(id==0||!SetPixelFormat(dc,id,ref fmt))throw new Exception("Pixel format");}
 rc=wglCreateContext(dc);if(rc==IntPtr.Zero||!wglMakeCurrent(dc,rc))throw new Exception("WGL context");
 Name=Marshal.PtrToStringAnsi(glGetString(0x1f01))??"Unknown";
 if(!allowSoftware&&(Name.Contains("GDI Generic")||Name.ToLowerInvariant().Contains("llvmpipe")))throw new Exception(Name);
 Ui=Graphics.FromImage(Overlay);
 field=Texture(s.tex,Game.Width,Game.Height,true);glTexParameteri(Tex,10242,33071);glTexParameteri(Tex,10243,33071);
 skyTex=Texture(s.sky,1024,256,false);glTexParameteri(Tex,10242,10497);
 hud=Texture(null,1440,810,false);
 int[] leaf=new int[128*128];
 for(int i=0;i<leaf.Length;i++){int v=(int)(75+Hash(i%128,i/128)*125+Noise(i%128*.15f,i/128*.15f)*111);v=Math.Min(255,v);leaf[i]=v*65793;}
 foliage=Texture(leaf,128,128,true);
 BuildSurface();Camouflage();
 Prepare();Check();
 }catch{Dispose();throw;}}
 void Check(){int error=glGetError();if(error!=0)throw new Exception("OpenGL "+error);}
 public void Dispose(){
 if(rc!=IntPtr.Zero){if(wglGetCurrentContext()==rc)wglMakeCurrent(IntPtr.Zero,IntPtr.Zero);wglDeleteContext(rc);rc=IntPtr.Zero;}
 if(dc!=IntPtr.Zero){ReleaseDC(window,dc);dc=IntPtr.Zero;}
 if(Ui!=null){Ui.Dispose();Ui=null;}Overlay.Dispose();}
 static int Texture(int[] data,int w,int h,bool repeat,bool alpha=false){
 int id;glGenTextures(1,out id);glBindTexture(Tex,id);
 glTexParameteri(Tex,10242,repeat?10497:33071);glTexParameteri(Tex,10243,repeat?10497:33071);
 glTexParameteri(Tex,10241,repeat?9987:9729);glTexParameteri(Tex,10240,9729);
 for(int level=0;;level++){
 GCHandle pin=default(GCHandle);
 try{if(data!=null)pin=GCHandle.Alloc(data,GCHandleType.Pinned);
 glTexImage2D(Tex,level,data==null||alpha?6408:6407,w,h,0,32993,5121,data==null?IntPtr.Zero:pin.AddrOfPinnedObject());}
 finally{if(pin.IsAllocated)pin.Free();}
 if(!repeat||w==1&&h==1)break;
 int nw=Math.Max(1,w/2),nh=Math.Max(1,h/2);var smaller=new int[nw*nh];
 for(int j=0;j<nh;j++)for(int i=0;i<nw;i++){
 int k=2*j*w+2*i,l=k+(h>1?w:0),b=w>1?1:0;
 int color=Blend(Blend(data[k],data[k+b],128),Blend(data[l],data[l+b],128),128);
 if(alpha){int opacity=((data[k]>>24&255)+(data[k+b]>>24&255)+(data[l]>>24&255)+(data[l+b]>>24&255))/4;color|=opacity<<24;}
 smaller[j*nw+i]=color;}
 data=smaller;w=nw;h=nh;}
 return id;}
 [StructLayout(LayoutKind.Sequential)]struct Vertex{
 public float u,v;public uint rgba;public float x,y,z;
 public Vertex(float x,float y,float z,int color,float u,float v){
 this.x=x;this.y=y;this.z=z;this.u=u;this.v=v;
 rgba=0xff000000u|(uint)((color>>16&255)|(color&65280)|((color&255)<<16));}}
 static int BeginList(){int id=glGenLists(1);if(id==0)throw new Exception("GL list");glNewList(id,4864);return id;}
 static int Compile(Vertex[] a){
 GCHandle pin=GCHandle.Alloc(a,GCHandleType.Pinned);
 try{glInterleavedArrays(0x2a29,24,pin.AddrOfPinnedObject());int id=BeginList();
 glDrawArrays(Triangles,0,a.Length);glEndList();return id;}
 finally{pin.Free();}}
 int Geometry(Mesh m,bool tree=false){
 int id;if(lists.TryGetValue(m,out id))return id;
 var a=new Vertex[m.faces.Count*3];int i=0;
 foreach(Tri t in m.faces){
 P normal=tree?Cross(Sub(m.points[t.b],m.points[t.a]),Sub(m.points[t.c],m.points[t.a])):new P();
 float nx=Math.Abs(normal.a),ny=Math.Abs(normal.b),nz=Math.Abs(normal.c);
 for(int j=0;j<3;j++){
 P p=m.points[j==0?t.a:j==1?t.b:t.c];int c=t.col&0xffffff;
 float u=p.a+p.c*.61f+m.paintU,v=p.b+p.c*.96f+m.paintV;
 if(tree){
 bool green=(c>>8&255)>(c>>16&255);
 if(green&&detailed.Contains(m)){p.a*=.68f;p.b*=.68f;p.c=9+(p.c-9)*.81f;}
 c=Tint(c,green?.98f:1.13f);u=nx>ny?p.b:p.a;v=nz>Math.Max(nx,ny)?(nx>ny?p.a:p.b):p.c;}
 else if((m.paintU!=0||m.paintV!=0)&&t.col<0x1000000&&(c&255)<(c>>8&255)&&(c>>8&255)>53&&(c>>16)<(c>>8&255)*1.24f){
 int f=s.prints[m.nation][(((int)(u*10)&255)<<8)+((int)(v*10)&255)];
 c=Tint(Blend(c,f<128?ink[m.nation]:dust[m.nation],Math.Abs(f-128)/2),1.29f);
 u*=.27f;v*=.27f;}
 else{u=v=.078f;}
 a[i++]=new Vertex(p.a,p.b,p.c,c,u*.145f,v*.145f);}}
 id=Compile(a);lists.Add(m,id);return id;}
 static void Place(int id,float x,float y,float z,float angle,float scale){
 glPushMatrix();glTranslatef(x,y,z);glRotatef(angle,0,0,1);glScalef(scale,scale,scale);glCallList(id);glPopMatrix();}
 void Prepare(){
 for(int i=0;i<12;i++)for(int l=0;l<3;l++){if(l<2)detailed.Add(s.canopy[i,l]);Geometry(s.canopy[i,l],true);}
 foreach(Mesh m in s.homes)Geometry(m);Geometry(s.bridge);
 var roadNetwork=new Mesh();
 foreach(Item road in s.roads){
 int first=roadNetwork.points.Count;roadNetwork.points.AddRange(road.m.points);
 foreach(Tri t in road.m.faces)roadNetwork.faces.Add(new Tri(t.a+first,t.b+first,t.c+first,t.col));}
 detailed.Add(roadNetwork);int roadId=Geometry(roadNetwork);
 buildings=BeginList();glCallList(roadId);
 foreach(Item m in s.items)if(m.m!=null)Place(lists[m.m],m.x,m.y,m.z,0,m.s);
 for(int i=0;i<3;i++)Place(lists[s.bridge],Game.zx[i],Game.zy[i],0,0,1);
 glEndList();
 foreach(Grove tile in s.clusters){
 int list=BeginList();
 foreach(Stand m in tile.trees)Place(lists[s.canopy[m.seed,2]],m.x,m.y,m.z,m.angle,m.s);
 glEndList();distant[tile]=list;}
 var verts=new Vertex[(nx-1)*(ny-1)*6];int cursor=0;
 for(int i=0;i<nx-1;i++)for(int j=0;j<ny-1;j++){
 for(int k=0;k<6;k++){
 int a=i+(k==1||k==2||k==4?1:0),b=j+(k==2||k==4||k==5?1:0);
 float X=a*step,Y=b*step;
 const int c=0xffffff;
 verts[cursor++]=new Vertex(X,Y,s.levels[a,b],c,X/Game.Width,Y/Game.Height);}}
 land=Compile(verts);
 var wall=new List<Vertex>();
 MapRim((ax,ay,bx,by)=>{
 var a=new Vertex(ax,ay,s.levels[ax/step,ay/step],0x483a29,0,0);
 var b=new Vertex(bx,by,s.levels[bx/step,by/step],0x483a29,0,0);
 var c=new Vertex(ax,ay,-60,0x020306,0,0);
 var d=new Vertex(bx,by,-60,0x020306,0,0);
 wall.AddRange(new[]{a,b,c,b,c,d});});
 abyss=Compile(wall.ToArray());}
 int abyss;

 static void ScreenQuad(float u,float v,float u2,float v2){
 glBegin(7);
 glTexCoord2f(u,v);glVertex3f(-1,1,0);glTexCoord2f(u2,v);glVertex3f(1,1,0);
 glTexCoord2f(u2,v2);glVertex3f(1,-1,0);glTexCoord2f(u,v2);glVertex3f(-1,-1,0);glEnd();}
 static void Flat(){
 glDisable(Depth);glDisable(Fog);glEnable(Tex);glColor4ub(255,255,255,255);
 glMatrixMode(5889);glLoadIdentity();glMatrixMode(5888);glLoadIdentity();}
 void Forest(Game game,int side){
 folks.Clear();
 glEnable(Tex);glBindTexture(Tex,foliage);
 int quality=s.quality;
 float far=quality==2?2350:quality==1?1500:820;
 foreach(var tile in s.clusters){
 V p=s.View(tile.x,tile.y,tile.z);
 if(p.d< -99||p.d>far+95||Math.Abs(p.a)>.86f*p.d+125||Math.Abs(p.b)>.49f*p.d+114)continue;
 if(p.d>520){glCallList(distant[tile]);continue;}
 foreach(Stand m in tile.trees){
 V t=s.View(m.x,m.y,m.z);
 if(t.d< -16||Math.Abs(t.a)>.86f*t.d+24||Math.Abs(t.b)>.49f*t.d+30)continue;
 float size=m.s;
 if(t.d<23)size*=Game.Limit((t.d-7)/16,.03f,1);
 if(s.dist<500&&t.d<520){
 foreach(Unit u in game.units){
 if(u.k>=6||Math.Abs(m.x-u.x)>58||Math.Abs(m.y-u.y)>58||!game.Visible(side,u))continue;
 float dx=m.x-u.x,dy=m.y-u.y,along=dy*s.cs-dx*s.sn;
 if(along>0&&along<55&&s.sp*along<20){float gap=Math.Abs(dx*s.cs+dy*s.sn);size=Math.Min(size,m.s*Game.Limit((gap-7)/10+.018f*along*s.sp,.06f,1));}
 if(Game.InTrees(u))size=Math.Min(size,m.s*Game.Limit((u.D(m.x,m.y)-12)/14,.05f,1));}}
 int lod=t.d<(quality==2?160:quality==1?90:48)?0:t.d<(quality==2?395:quality==1?270:140)?1:2;
 Place(lists[s.canopy[m.seed,lod]],m.x,m.y,m.z,m.angle,size);
 if(lod<2)folks.Add(new Stand{x=m.x,y=m.y,z=m.z,s=size,angle=m.angle,seed=m.seed});}}
 LeafPass();
 glDisable(Tex);}
 readonly float[] pose=new float[16];
 readonly int[] fabrics=new int[7];
 void Camouflage(){
 for(int n=0;n<7;n++){
 int[] pixels=new int[256*256];
 for(int i=0;i<pixels.Length;i++){
 int t=s.prints[n][i];
 int c=t<128?Blend(0x5d5e59,0xcacbc1,t*2):Blend(0xcacbc1,0xffefd0,(t-128)*2);
 pixels[i]=Tint(c,1+s.grit[i]*.0022f);}
 for(int y=0;y<6;y++)for(int x=0;x<6;x++)pixels[y*256+x]=0xffffff;
 fabrics[n]=Texture(pixels,256,256,true);}}
 internal void Object3D(object obj,float x,float y,float z,float angle,float size,float dx,float dy,float stride,float stance){
 Mesh m=(Mesh)obj;int id=Geometry(m);
 float c=Cos(angle*rad)*size,sn=Sin(angle*rad)*size;
 pose[0]=c;pose[1]=sn;pose[2]=dx;pose[4]=-sn;pose[5]=c;pose[6]=dy;
 float a=stride*c-stance*sn,b=stride*sn+stance*c;
 pose[8]=-a/3.33f;pose[9]=-b/3.33f;pose[10]=size;
 pose[12]=x+a;pose[13]=y+b;pose[14]=z;pose[15]=1;
 bool painted=m.paintU!=0||m.paintV!=0;
 if(painted){glEnable(Tex);glBindTexture(Tex,fabrics[m.nation]);}
 glPushMatrix();glMultMatrixf(pose);glCallList(id);glPopMatrix();if(painted)glDisable(Tex);}
 internal void Ring(float x,float y,float radius,float thickness,float angle,float minor){
 bool shadow=thickness==0;
 if(shadow){glEnable(BlendMode);glBlendFunc(770,771);glColor4ub(20,18,14,118);glBegin(6);glVertex3f(x,y,s.Height(x,y)+.23f);}
 else{glColor4ub(254,253,227,255);glBegin(8);}
 int n=shadow?20:64;
 float c=Cos(angle*rad),sn=Sin(angle*rad);
 for(int i=0;i<=n;i++){
 float a=Cos(i*6.283185/n),b=Sin(i*6.283185/n);
 for(int j=0;j<(shadow?1:2);j++){
 float u=a*(radius+j*thickness),v=b*(minor+j*thickness);
 float X=x+u*c-v*sn,Y=y+v*c+u*sn;
 glVertex3f(X,Y,s.Height(X,Y)+(shadow?.22f:.46f));}}
 glEnd();glDisable(BlendMode);glColor4ub(255,255,255,255);}
 public void Draw(Game game,int side,int w,int h){
 if(wglGetCurrentContext()!=rc&&!wglMakeCurrent(dc,rc))throw new Exception("WGL lost");
 s.Sync();float scale=Math.Min(w/1440f,h/810f);int width=(int)Math.Round(1440*scale),height=(int)Math.Round(810*scale);
 glViewport((w-width)/2,(h-height)/2,width,height);glClear(16640);
 Flat();glBindTexture(Tex,skyTex);
 float horizon=.5f-s.sp*F/(810*s.cp);
 ScreenQuad(s.yaw/360, .98f-2.34f*horizon,s.yaw/360+.97f, .98f+2.34f*(1-horizon));
 glDisable(Tex);glColor4ub(2,3,6,255);
 float line=Math.Min(1,1-2*horizon);
 glBegin(7);glVertex3f(-1,line,0);glVertex3f(1,line,0);glVertex3f(1,-1,0);glVertex3f(-1,-1,0);glEnd();
 glEnable(Depth);glEnable(Fog);glFogi(2917,9729);
 glFogfv(2918,new float[]{.79f,.816f,.746f,1});glFogf(2915,s.dist*.88f+55);glFogf(2916,s.dist+1360);
 glMatrixMode(5889);glLoadIdentity();double near=Math.Max(1.6,s.dist*.055);
 glFrustum(-720*near/F,720*near/F,-405*near/F,405*near/F,near,7500);
 glMatrixMode(5888);
 glLoadMatrixf(new float[]{s.cs,s.sn*s.sp,-s.sn*s.cp,0,s.sn,-s.cs*s.sp,s.cs*s.cp,0,0,s.cp,s.sp,0,0,0,-s.dist,1});
 glTranslatef(-s.x,-s.y,-s.h);
 glDisable(Fog);glCallList(abyss);glEnable(Fog);glEnable(Tex);glBindTexture(Tex,field);glCallList(land);DetailGround(game.time);
 glDisable(Tex);glCallList(buildings);
 Forest(game,side);
 s.active=this;
 try{s.DrawUnits(game,side,false);}finally{s.active=null;}
 if(lists.Count>260){
 var clear=new List<Mesh>();foreach(var key in lists.Keys){
 bool fixedMesh=detailed.Contains(key)||key==s.commandMast||key==s.bridge||Array.IndexOf(s.homes,key)>=0;
 foreach(Mesh m in s.canopy)if(m==key)fixedMesh=true;
 if(!fixedMesh)clear.Add(key);}
 foreach(var key in clear){glDeleteLists(lists[key],1);lists.Remove(key);}}
 Flat();Check();}
 public void Finish(bool present){
 Ui.Flush();var b=Overlay.LockBits(new Rectangle(0,0,1440,810),ImageLockMode.ReadOnly,Overlay.PixelFormat);
 try{glBindTexture(Tex,hud);glTexSubImage2D(Tex,0,0,0,1440,810,32993,5121,b.Scan0);}finally{Overlay.UnlockBits(b);}
 glEnable(BlendMode);glBlendFunc(1,771);ScreenQuad(0,0,1,1);glDisable(BlendMode);Check();
 if(present&&!SwapBuffers(dc))throw new Exception("SwapBuffers");}
 public void Capture(string path,int w,int h){
 using(var output=new Bitmap(w,h,PixelFormat.Format32bppRgb)){
 var b=output.LockBits(new Rectangle(0,0,w,h),ImageLockMode.WriteOnly,output.PixelFormat);
 glReadPixels(0,0,w,h,32993,5121,b.Scan0);output.UnlockBits(b);
 output.RotateFlip(RotateFlipType.RotateNoneFlipY);output.Save(path,ImageFormat.Png);Check();}}
 }
 Renderer active;
}

partial class Battle{
 bool drawingGpu,gpuFailed,cpuOnly=Array.IndexOf(Environment.GetCommandLineArgs(),"--cpu")>=0;
 protected Scene.Renderer gpu;
 protected override CreateParams CreateParams{get{var p=base.CreateParams;p.ClassStyle|=32;return p;}}
 protected override void OnPaintBackground(PaintEventArgs e){if(DoubleBuffered||game==null||cpuOnly||gpuFailed)base.OnPaintBackground(e);}
 protected override void OnHandleDestroyed(EventArgs e){if(gpu!=null){gpu.Dispose();gpu=null;}base.OnHandleDestroyed(e);}
 bool TryGpu(){
 if(ClientSize.Width<2||ClientSize.Height<2)return true;
 try{
 if(gpu==null){gpu=new Scene.Renderer(scene,Handle);watch.Restart();}
 RenderGpu(true);return true;}
 catch(Exception ex){
 gpuFailed=true;if(gpu!=null){gpu.Dispose();gpu=null;}
 Notice("Режим CPU   /   "+ex.Message);return false;}}
 protected void RenderGpu(bool present){
 int w=ClientSize.Width,h=ClientSize.Height;
 scene.marks=selected;gpu.Draw(game,side,w,h);
 drawingGpu=true;
 try{
 gpu.Ui.ResetTransform();gpu.Ui.ResetClip();gpu.Ui.Clear(Color.Transparent);
 PaintLayer(gpu.Ui,1440,810);gpu.Finish(present);}
 finally{
 drawingGpu=false;scale=Math.Min(w/1440f,h/810f);ox=(w-1440*scale)/2;oy=(h-810*scale)/2;}}
}


partial class Scene{
 public sealed partial class Renderer{
 readonly HashSet<Mesh> detailed=new HashSet<Mesh>();readonly List<Stand> folks=new List<Stand>();
 readonly int[] twigs=new int[12],tufts=new int[8];
 void BuildSurface(){
 var detail=new int[512*512];
 for(int i=0;i<detail.Length;i++){
 int gray=(int)Game.Limit(128+((Textures.grass[i]>>8&255)-103)*1.12f,46,230);
 detail[i]=gray*65793;}
 grass=Texture(detail,512,512,true);
 var ripples=new int[128*128];
 for(int j=0;j<128;j++)for(int i=0;i<128;i++){
 float a=Noise(i*.07f,j*.41f)*.65f+.35f*Hash(i,j);
 ripples[j*128+i]=Blend(0x395b59,0xacc2ad,(int)(a*a*203));}
 water=Texture(ripples,128,128,true);
 var strip=new List<Vertex>();
 for(int j=0;j<Game.Height;j+=3){
 for(int i=0;i<6;i++){
 float y=j+(i==2||i==4||i==5?3:0),x=Game.River(y)+(i==1||i==2||i==4?14:-14);
 strip.Add(new Vertex(x,y,.18f,0xffffff,x*.028f,y*.039f));}}
 river=Compile(strip.ToArray());
 // Branch tips use an alpha-cut leaf texture on fixed, tilted branch meshes.
 var leaf=new int[128*128];
 var src=Textures.trees[0];var random=new Random(600);
 for(int j=0;j<128;j++)for(int i=0;i<128;i++){
 float x=(i-64)/64f,y=(j-64)/64f;
 float density=1-x*x-y*y+Noise(i*.09f,j*.09f)*.83f-.46f;
 int shade=src[(j+141)*512+i+164];
 int a=(int)Game.Limit((density+Hash(i/2,j/2)*.63f-.38f)*780,0,255);
 int value=(int)Game.Limit((shade>>8&255)*1.78f,51,254);
 leaf[j*128+i]=(a<<24)|value*65793;}
 branches=Texture(leaf,128,128,true,true);
 for(int k=0;k<12;k++){
 var vertices=new List<Vertex>();
 foreach(Tri tri in s.canopy[k,0].faces){
 if(random.Next(7)!=0||(tri.col>>8&255)<=(tri.col>>16&255))continue;
 P v=s.canopy[k,0].points[tri.a];
 if(v.c<3)continue;
 float a=(float)Math.Atan2(v.b,v.a)+(float)random.NextDouble()-.5f;
 float radius=1.23f+(float)random.NextDouble()*1.29f;
 P axis=At(-Sin(a)*radius,Cos(a)*radius,.25f);
 float tilt=.05f+.99f*(float)random.NextDouble();
 P up=At(Cos(a)*tilt*radius,Sin(a)*tilt*radius,radius*(1.25f-tilt));
 for(int i=0;i<6;i++){
 float u=i==1||i==2||i==4?1:0,w=i==2||i==4||i==5?1:0;
 P pt=Add(v,Add(Mul(axis,2*u-1),Mul(up,2*w-1)));
 vertices.Add(new Vertex(pt.a,pt.b,pt.c,Tint(tri.col,1.78f),u,w));}}
 twigs[k]=Compile(vertices.ToArray());}
 for(int k=0;k<tufts.Length;k++){
 var vertices=new List<Vertex>();
 for(int j=0;j<570;j++){
 float x=(float)random.NextDouble()*20,y=(float)random.NextDouble()*20,h=.24f+.69f*(float)random.NextDouble();
 int c=Tint(j%14==0?0xab9345:0x788343,.75f+h*.39f);
 vertices.Add(new Vertex(x-.085f,y,-.09f,0x454625,0,0));vertices.Add(new Vertex(x+.085f,y,-.09f,0x535426,0,0));
 vertices.Add(new Vertex(x+.19f,y+.08f,h,c,0,0));}
 tufts[k]=Compile(vertices.ToArray());}}
 void LeafPass(){
 glEnable(3008);glAlphaFunc(516,.37f);glBindTexture(Tex,branches);
 foreach(Stand m in folks)Place(twigs[m.seed],m.x,m.y,m.z,m.angle,m.s);
 glDisable(3008);}
 void DetailGround(float time){
 if(s.dist<430&&s.quality!=0){
 glDepthFunc(514);glDepthMask(0);glDisable(Fog);glEnable(BlendMode);
 glBlendFunc(774,768);glBindTexture(Tex,grass);
 glMatrixMode(5890);glScalef(Game.Width/28f,Game.Height/28f,1);glCallList(land);
 glLoadIdentity();glMatrixMode(5888);glDisable(BlendMode);glEnable(Fog);glDepthMask(1);glDepthFunc(513);}
 glBindTexture(Tex,water);glMatrixMode(5890);glTranslatef(0,time*.021f,0);
 glCallList(river);glLoadIdentity();glMatrixMode(5888);glDisable(Tex);
 if(s.dist>178||s.quality==0)return;
 for(int i=Math.Max(0,(int)s.x/20-6);i<=Math.Min(Game.Width/20-1,(int)s.x/20+6);i++)for(int j=Math.Max(0,(int)s.y/20-6);j<=Math.Min(Game.Height/20-1,(int)s.y/20+6);j++){
 int x=i*20,y=j*20,c=s.tex[(y+10)*Game.Width+x+10];
 if((c>>8&255)<(c>>16&255)-3||(c>>8&255)<(c&255)+26||Math.Abs(x-Game.River(y))<36)continue;
 float z=s.Height(x,y);V p=s.View(x,y,z);
 if(p.d< -26||p.d>145||Math.Abs(p.a)>.86f*p.d+33)continue;
 Array.Clear(pose,0,16);pose[0]=pose[5]=pose[10]=pose[15]=1;
 pose[2]=(s.Height(x+20,y)-z)/20;pose[6]=(s.Height(x,y+20)-z)/20;
 pose[12]=x;pose[13]=y;pose[14]=z;
 glPushMatrix();glMultMatrixf(pose);glCallList(tufts[(i*5+j*3)&7]);glPopMatrix();}}
 }}





