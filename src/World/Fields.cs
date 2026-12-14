using System;
partial class Scene{
 int[] sky=new int[1024*256];
 static float Hash(int x,int y){
 unchecked{int n=x*374761393+y*668265263;n=(n^(n>>13))*1274126177;return ((n^(n>>16))&65535)/65535f;}}
 static float Noise(float x,float y){
 int a=(int)x,b=(int)y;float u=x-a,v=y-b;u*=u*(3-2*u);v*=v*(3-2*v);
 return (Hash(a,b)*(1-u)+Hash(a+1,b)*u)*(1-v)+(Hash(a,b+1)*(1-u)+Hash(a+1,b+1)*u)*v;}
 bool pattern;
 void Atmosphere(){Stencils();
 for(int i=0;i<1024;i++)for(int j=0;j<256;j++){
 float x=i*.013f,y=j*.016f;
 float cloud=Noise(x,y)*.53f+Noise(x*2,y*2)*.24f+Noise(x*5,y*5)*.13f+Noise(x*12,y*12)*.07f+Noise(x*26,y*26)*.03f;
 int c=Blend(0x6485a4,0xd1dad6,j);
 int color=Blend(c,0xf5eee1,(int)Game.Limit((cloud-.29f)*520,0,221));
 sky[j*1024+i]=i<928?color:Blend(color,sky[j*1024],(i-928)*256/96);}
 }
 public System.Collections.Generic.HashSet<int> marks;
 void Halo(Unit unit){
 if(active!=null){active.Ring(unit.x,unit.y,18,Game.Limit(dist/390,.76f,2.1f),0,18);return;}
 V prev=new V(),outer=new V();float thick=Game.Limit(dist/390, .76f,2.1f);
 int steps=dist>370?24:72;
 for(int i=0;i<=steps;i++){
 float a=i*6.283185f/steps,c=(float)Math.Cos(a),s=(float)Math.Sin(a);
 float u=unit.x+18*c,v=unit.y+18*s;
 V p=View(u,v,Height(u,v)+.24f),q=View(u+c*thick,v+s*thick,Height(u+c*thick,v+s*thick)+.24f);
 if(i>0){Face(prev,p,q,0xfffcde);Face(prev,outer,q,0xfffcde);}prev=p;outer=q;}
 }
}



partial class Scene{
 readonly int[] grit=new int[256*256];
 void SeedLandscape(){
 for(int i=0;i<256;i++)for(int j=0;j<256;j++){
 float a=Noise(i*.07f,j*.07f)*.49f+Noise(i*.23f,j*.23f)*.26f+Hash(i,j)*.25f;
 grit[i*256+j]=(int)(a*185)-92;}
}
 void Fields(){
 for(int j=0;j<Game.Height;j++)for(int i=0;i<Game.Width;i++){
 int index=j*Game.Width+i,c=tex[index]&0xffffff;
 float broad=Noise(i*.014f,j*.014f)*.64f+Noise(i*.046f,j*.046f)*.36f;
 float light=.81f+.38f*broad+(Hash(i,j)-.5f)*.13f;
 if((c&255)>(c>>8&255)){
 light+=.13f*Noise(i*.033f,j*.66f);c=Blend(c,0x69766a,130);}
 else if((c>>8&255)>(c&255)+15)c=Blend(c,0x998543,(int)(broad*65));
 tex[index]=Tint(c,light);}CastCanopy();
 foreach(Item m in items){
 if(m.x<0||m.y<0||m.x>=Game.Width||m.y>=Game.Height)continue;
 int r=m.m!=null?9:(int)(m.s*8);
 for(int a=-r;a<=r;a++)for(int b=-r;b<=r;b++){
 int xx=(int)m.x+a+5,yy=(int)m.y+b+3;
 if(xx<0||xx>=Game.Width||yy<0||yy>=Game.Height)continue;
 float t=m.m!=null?Math.Max(Math.Abs(a)*.12f,Math.Abs(b)*.16f):(a*a+b*b)*1f/(r*r);
 if(t<1){int at=yy*Game.Width+xx;tex[at]=Blend(tex[at],0x221f14,(int)(123*(1-t*t)));}}}
 }
 void Pasture(){
 if(dist>226||quality==0)return;
 int step=dist>132?2:1;
 int a=(int)x-105,b=(int)y-105;
 float camera=F*S;
 for(int i=Math.Max(1,a);i<a+210&&i<Game.Width-1;i+=step)for(int j=Math.Max(1,b);j<b+210&&j<Game.Height-1;j+=step){
 if(W==736&&((i+j)&1)!=0)continue;
 float forward=(j-y)*cs-(i-x)*sn;
 if(forward*cp>dist-6||Math.Abs((i-x)*cs+(j-y)*sn)>.92f*(dist-forward*cp)+6)continue;
 int col=tex[j*Game.Width+i],g=col>>8&255;
 if(g<(col&255)+28||g+4<(col>>16)||g<50||g>154)continue;
 float X=i+Hash(i,j),Y=j+Hash(j,i);
 V p=View(X,Y,Height(X,Y));
 if(p.d<9||p.d>208||Math.Abs(p.a)>.87f*p.d||Math.Abs(p.b)>.5f*p.d+2)continue;
 float k=camera/p.d,z=1/p.d;
 int px=(int)(W*.5f+p.a*k),py=(int)(H*.5f+p.b*k);
 if(px<12||px>=W-12||py<0||py>=H)continue;
 int hash=(i*717+j*491+i*j*17)&255;
 int len=Math.Min(py,Math.Min(26,(int)(k*(.38f+hash*.0046f)*cp)));
 int baseColor=Tint(col,.64f+hash*.0014f),tip=Blend(col,hash>242?0xebbd54:0xb8ac54,108);
 for(int s=-1;s<=1;s++){
 int n=s==0?len:len*2/3;
 for(int h=0;h<n;h++){
 int pos=(py-h)*W+px+s*(1+h*2/n)+(h*(hash%7-3))/11;
 if(depth[pos]<=z+.000008f){pixels[pos]=Blend(pixels[pos],h*2<n?baseColor:tip,164);depth[pos]=z;}}}}}
}


partial class Scene{
 // Shade only the occupied pixels of nearby units. The landscape already has baked lighting.
 void Relief(V p){
 if(p.d<8||p.d>145||quality==0||W==736)return;
 float k=F*S/p.d;
 int xc=(int)(W*.5f+p.a*k),yc=(int)(H*.5f+p.b*k);
 int l=Math.Max(6,xc-(int)(k*23)),r=Math.Min(W-6,xc+(int)(k*23));
 int top=Math.Max(6,yc-(int)(k*23)),bottom=Math.Min(H-6,yc+(int)(k*19));
 for(int y=top;y<bottom;y++)for(int i=y*W+l;i<y*W+r;i++){
 float z=depth[i];if(z<=terrainZ[i]||z<=0)continue;
 int c=pixels[i];if(c>=0x1000000||c==0xfffcde)continue;
 float t=z*z*.34f,limit=z+t;
 int dark=(depth[i-4]>limit?1:0)+(depth[i+4]>limit?1:0)+(depth[i-4*W]>limit?1:0)+(depth[i+4*W]>limit?1:0);
 int high=(depth[i-2]<z-t?1:0)+(depth[i-2*W]<z-t?1:0);
 if(dark>0)c=Blend(c,0x1e1a15,dark*24);
 if(high>0)c=Blend(c,0xf5dfaa,high*17);
 pixels[i]=c|0x1000000;}}
 void Footprint(float x,float y,float a,float dx,float dy){
 if(active!=null){active.Ring(x,y,dx,0,a,dy);return;}
 float c=Cos(a*rad),s=Sin(a*rad);
 V before=new V();
 V mid=View(x,y,Height(x,y)+.31f);
 for(int i=0;i<=24;i++){
 double q=i*Math.PI/12;float u=dx*Super(Cos(q),.42f),v=dy*Super(Sin(q),.42f);
 float X=x+u*c-v*s,Y=y+v*c+u*s;
 V point=View(X,Y,Height(X,Y)+.26f);
 if(i!=0)Face(mid,before,point,0x1000000);before=point;}}
}









