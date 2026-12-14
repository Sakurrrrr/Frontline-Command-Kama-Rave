using System;
using System.Collections.Generic;
partial class Scene {
 readonly Queue<int> recent=new Queue<int>();
 Mesh Sculpt(int team,int nation,int id,int lod){
 int k=Card.Kind(id);
 country=nation;fine=lod==0;variant=id%3+3*(id/24);serial=100+(nation*131+id*17+team*79)%900;
 olive=Tint(Livery[nation],.91f+.035f*variant);shade=Tint(olive,.65f);edge=Tint(olive,1.27f);insignia=stripe[nation];
 if(fine){
 if(recent.Count>=40){int key=recent.Dequeue();vehicles[key/336,key/48%7,key%48,0]=null;}
 recent.Enqueue(team*336+nation*48+id);}
 build=new Mesh();
 build.nation=nation;build.paintU=(id*7+nation*5+3)%23;build.paintV=(id*5+nation*11+11)%23;if(lod==1)Distant(k,id);else switch(k){
 case 0: Carrier();break;
 case 1: Trooper();break;
 case 2:case 3:Crawler(k==3);break;
 case 4:case 5:Convoy(k==4);break;
 case 6:Flight(id);break;
 case 7:Jet();break;}
 float length=.92f+.02f*((variant+2*nation)%8),width=.95f+.02f*((nation+variant*3)%6);
 for(int i=0;i<build.points.Count;i++){P p=build.points[i];build.points[i]=At(p.a*length,p.b*width,p.c);}
 if(fine)BakeLight(build);
 if(k==1)for(int j=0;j<build.faces.Count;j++){Tri t=build.faces[j];t.col=Tint(t.col,1.34f);build.faces[j]=t;}return build;}
 void Carrier(){
 Loft(false,olive,10,.4f,-10,0,4.4f,3.8f,2,-8,0,4.5f,4.7f,2.4f,5,0,4.5f,4.7f,2.4f,10,0,4.1f,4,.65f);
 for(int d=-1;d<=1;d+=2){
 int n=(variant+country)%2+3;
 for(int i=0;i<n;i++)Tyre(-7.3f+i*14.6f/(n-1),d,4.86f,1.95f,1.95f,1.8f,false);
 Panel(-.6f,d*4.3f,4,18,1.26f,.34f,shade);
 Panel(-5,d*3.86f,5.25f,5,1.5f,1.25f,olive);
 Panel(4,d*1.72f,6.85f,1.45f,2,.19f,shade);
 Block(5,d*1.72f,6.85f,.5f,1.5f,.32f,WindowGlass);
 Rod(9,d*3,4.8f,9.52f,d*3,4.8f,.34f,Ivory);
 if(!fine)continue;
 Serial(-5,d*4.65f,5.85f,.74f,d);Patch(3.32f,d*4.74f,5.08f,1.3f,d);
 for(int i=0;i<5;i++)Block(-7+i,d*4.64f,5.34f,.09f,.12f,1,shade);
 for(int i=0;i<3;i++)Rod(-9,d*2,6.6f+i*.32f,-9,d*2,7+i*.32f,.11f,edge);}
 Disc(0,0,6.7f,2.4f,.35f,shade);
 Loft(true,olive,10,.63f,7,0,0,2.5f,2.2f,8.1f+variant*.2f,0,0,1.76f,1.65f);
 Disc(0,0,8.1f+variant*.2f,1,.28f,edge);
 Rod(-1,1,7,-1.7f,1,12,.052f,Coal);}
 void Convoy(bool service){
 Panel(0,0,1.85f,22,6,1.26f,shade);
 bool flat=country==0||country>=4||country==2&&variant>=3;
 if(flat)CabOver();else{
 Loft(false,olive,12,.29f,2,0,5.7f,4.2f,3.3f,6.5f,0,5.7f,4.2f,3.3f,8,0,4.6f,4,1.7f,11,0,4.4f,3.85f,1.4f);
 Panel(5,0,8.85f,5.5f,8,.33f,edge);
 Panel(11.25f,0,2.23f,.84f,9,.75f,shade);
 Block(11,0,3.2f,.15f,4,2.12f,Coal);
 for(int i=0;i<7;i++)Block(11.1f,0,3.37f+i*.28f,.14f,4,.1f,olive);
 }float roof=9+variant*.28f;
 Loft(false,service?olive:0x736d50,16,service?.22f:.46f,-11.6f,0,(roof+3)/2,4.34f,(roof-3)/2,1.4f,0,(roof+3)/2,4.34f,(roof-3)/2);
 for(int d=-1;d<=1;d+=2){
 foreach(float a in new[]{-9,-4.65f,7.45f}) Tyre(a,d,4.54f,1.96f,1.96f,2,false);
 Panel(-5,d*4.15f,4.05f,13.4f,1.1f,1.66f,olive);
 if(!flat){Panel(7,d*4.14f,4.06f,7.5f,1.59f,.27f,olive);
 Surface(At(7.96f,d*.1f,6.4f),At(7.96f,d*3.51f,6.4f),At(6.78f,d*3.48f,8.61f),At(6.78f,d*.1f,8.61f),WindowGlass);
 Panel(4.65f,d*4.18f,6.4f,3.65f,.14f,2.1f,0x354c4e);
 Rod(11,d*3,4.14f,11.23f,d*3,4.14f,.45f,Ivory);
 if(!fine)continue;
 Serial(4.8f,d*4.26f,5.45f,.87f,d);
 Rod(6.4f,d*4,7,6.6f,d*5.25f,7.9f,.082f,Coal);
 Panel(6.6f,d*5.25f,7.4f,.26f,.7f,1.3f,shade);
 Patch(3.13f,d*4.28f,5.36f,.88f,d);}
 if(!fine)continue;
 for(int i=0;i<7;i++){
 float a=-11.2f+2.01f*i;
 Panel(a,d*4.68f,4.1f,.14f,.14f,1.62f,shade);
 Rod(a,d*4.38f,5.72f,a,d*4.35f,roof-1,.073f,shade);
 Rod(a,d*4.35f,roof-1,a,d*3.26f,roof,.073f,shade);
 Rod(a,d*3.26f,roof,a,0,roof+.1f,.067f,shade);}
 if(service){Panel(-4,d*4.4f,6.5f,4,.13f,1.7f,shade);
 for(int i=-2;i<=2;i++)Panel(-4,d*4.49f,7.3f+i*.29f,3.82f,.12f,.09f,edge);}}}
 void Boot(int s){
 int fabric=Tint(Livery[s],.88f);
 Loft(true,fabric,9,.77f,.58f,0,0,.33f,.32f,1.4f,.09f,0,.39f,.35f,1.77f,.21f,0,.35f,.34f,2.65f,0,0,.46f,.43f,3.46f,0,0,.43f,.39f);
 Loft(true,Rubber,9,.54f,0,.18f,0,.61f,.35f,.32f,.18f,0,.6f,.33f,.49f,0,0,.38f,.34f,.94f,0,0,.35f,.31f);
 Loft(true,0x45412f,8,.61f,1.39f,.34f,0,.21f,.28f,1.7f,.44f,0,.22f,.33f,1.98f,.38f,0,.19f,.24f);Block(.15f,0,.02f,1.26f,.71f,.12f,Coal);}
 void Trooper(){
 int face=0xe6a57b;
 Loft(true,olive,10,.65f,3,0,0,.55f,.87f,3.8f,.01f,0,.52f,.81f,5.29f,.19f,0,.63f,1,5.61f,.23f,0,.46f,.68f);
 Panel(-.75f,0,3.49f,.95f,1.63f,1.62f+variant*.13f,shade);
 Panel(0,0,3.32f,1.23f,1.78f,.24f,Rubber);
 Loft(true,face,10,.84f,5.41f,.25f,0,.34f,.31f,5.82f,.41f,0,.44f,.42f,6.47f,.32f,0,.53f,.53f);
 Loft(true,olive,12,.88f,6.15f,.31f,0,.69f,.64f,6.52f,.28f,0,.64f,.6f,6.84f,.25f,0,.36f,.34f);
 Loft(true,shade,14,.91f,6.15f,.33f,0,.74f,.68f,6.27f,.32f,0,.72f,.67f);
 if(fine){
 Loft(true,face,10,.78f,5.57f,.52f,0,.33f,.29f,5.84f,.54f,0,.41f,.39f,6.15f,.47f,0,.43f,.43f);
 Rod(.93f,0,5.86f,.94f,0,6.04f,.072f,face);
 Block(.88f,0,5.71f,.065f,.24f,.043f,0x704638);
 Loft(true,shade,10,.41f,3.55f,.08f,0,.6f,.87f,4.88f,.21f,0,.59f,.93f,5.34f,.23f,0,.5f,.77f);
 for(int i=-1;i<=1;i++)Block(.79f,i*.43f,4.57f,.11f,.39f,.39f,olive);
 Rod(.36f,-.41f,5.33f,.86f,.6f,4.43f,.072f,Rubber);
 Panel(-1.11f,0,3.75f,.39f,1.53f,1.29f,olive);
 for(int i=0;i<3;i++)Panel(-1.3f,0,3.93f+i*.41f,.09f,1.39f,.088f,shade);}
 for(int d=-1;d<=1;d+=2){
 P elbow=At(.34f+d*.43f,d*1.16f,4.1f),hand=At(1.22f,d*.55f,4.44f+.26f*d);
 Tube(At(.11f,d*.89f,5.22f),elbow,.38f,.3f,olive);
 Tube(elbow,hand,.32f,.22f,olive);
 Tube(hand,Add(hand,At(.18f,-d*.22f,.01f)),.25f,.2f,Rubber);
 if(!fine)continue;
 Block(.9f,.19f*d,6.01f,.13f,.24f,.088f,0x493024);
 Rod(.89f,.08f*d,6.09f,.89f,.33f*d,6.1f,.041f,0x51362b);
 Tube(At(.26f,.44f*d,5.98f),At(.26f,.56f*d,5.98f),.2f,.17f,Rubber);
 Rod(.33f,d*.5f,6.14f,.63f,d*.29f,5.49f,.048f,shade);
 Rod(.44f,d*.68f,5.33f,.83f,d*.63f,4.57f,.104f,olive);
 Rod(.57f,d*.68f,5.4f,.61f,d*.53f,3.7f,.111f,shade);
 Panel(.65f,d*.39f,3.67f,.46f,.69f,.76f,shade);
 Panel(.89f,d*.39f,4.22f,.13f,.64f,.18f,edge);
 Panel(.93f,d*.39f,3.89f,.093f,.14f,.38f,olive);
 Rod(.31f,d*.63f,5.46f,.78f,d*.62f,4.9f,.082f,edge);
 Panel(0,d*.97f,2.87f,.62f,.35f,.68f,shade);
 Patch(.18f,d*1.26f,5.01f,.43f,d);}
 Rod(1.07f,-1,4.06f,1.18f,1.91f,5.08f,.118f,Coal);
 Panel(1.14f,-.41f,4,.31f,1.5f,.37f,Rubber);}

 void Flight(int id){
 float r=RotorHeight(id);
 Loft(false,olive,16,.87f,-17,0,6,.45f,.48f,-5,0,4,.93f,1.3f,-3,0,4,2.4f,2.41f,3,0,4,2.69f,2.73f,7,0,3.8f,2.17f,2.18f,9,0,3.15f,1.2f,1.19f,9.8f,0,3,.43f,.52f);
 Loft(false,WindowGlass,16,.92f,3.8f,0,5,.9f,.93f,5,0,5,2.53f,1.74f,7,0,4.54f,2.15f,1.51f,8.78f,0,3.84f,1.3f,.84f);
 Loft(true,olive,8,.35f,5,-15,0,1.64f,.36f,10,-16.4f,0,.81f,.18f);
 Disc(-.5f,0,6,.37f,r-6,Coal);Disc(-.5f,0,r-.36f,.81f,.46f,shade);
 for(int d=-1;d<=1;d+=2){
 Tube(At(-4,d*1.14f,6.09f),At(2,d*1.14f,6.42f),.76f,1.09f,shade,12);
 if(country==5||country==4||country==1){
 Rod(-2,d*2.04f,2.27f,-2,d*2.36f,.59f,.14f,shade);
 Tyre(-2,d,2.67f,.63f,.63f,.53f,false);
 Rod(6,d*.28f,2.21f,6,d*.28f,.5f,.11f,shade);
 Tyre(6,d,.51f,.5f,.5f,.37f,false);
 }else{
 Rod(-4,d*2.35f,.2f,6,d*2.35f,.2f,.17f,Rubber);
 Rod(6,d*2.35f,.2f,7,d*2.35f,.74f,.17f,Rubber);}
 for(int i=0;i<2;i++){
 if(country!=5&&country!=4&&country!=1)Rod(-2+i*6,d*1.3f,2.31f,-2+i*6,d*2.35f,.2f,.13f,shade);
 Panel(.25f+2.01f*i,d*2.59f,4,1.8f,.17f,1.19f,WindowGlass);}
 Rod(5,d*2.55f,4,5,d*1.48f,6.4f,.098f,edge);
 if(fine){
 Serial(1.2f,d*2.61f,3.21f,.73f,d);
 Patch(3.21f,d*2.65f,3.49f,.95f,d);
 Rod(-.91f,d*2.7f,3,-.91f,d*2.7f,5.51f,.044f,shade);
 Rod(1.35f,d*2.7f,3,1.35f,d*2.7f,5.51f,.044f,shade);
 Panel(-.49f,d*2.76f,3.77f,.52f,.09f,.09f,edge);}
 if(country==5||country==4||country==1){
 Tube(At(-3,d*2.08f,2.38f),At(3,d*2.08f,2.38f),.71f,.49f,olive,10);
 Panel(-14,d*1.6f,6,2.2f,3.5f,.19f,olive);
 if(fine)Panel(-1.78f,d*2.41f,4.07f,1.23f,.16f,1.05f,WindowGlass);}}
 Rod(5,0,6.77f,8.85f,0,4.7f,.092f,edge);
 Rod(-16,-.58f,5,-16,-.58f,10,.14f,Coal);
 Rod(-18.5f,-.58f,7.5f,-13.5f,-.58f,7.5f,.14f,Coal);}
 void Jet(){
 int alloy=Blend(olive,0x89979b,142);
 Loft(false,alloy,16,.86f,-13,0,3,1.51f,1.61f,-6,0,3,2.44f,2.03f,5,0,3,2,1.92f,10,0,3,1.36f,1.29f,16,0,2.91f,.1f,.12f);
 Loft(false,WindowGlass,16,.94f,1,0,4.66f,.73f,.48f,6,0,4.5f,1.39f,1.63f,8,0,4.5f,1.24f,1.31f,10,0,4,.7f,.26f);
 for(int d=-1;d<=1;d+=2){
 bool delta=country==5||country==4;bool single=delta||country==6||country==1;
 float span=(delta?11:10)+variant*.55f;
 P a=At(delta?8:6,d,3),b=At(delta?-7:-6,d*span,2.7f),c=At(-8,d*span,2.7f),e=At(delta?-11:-7,d,3),v=At(0,0,-.32f);
 Surface(a,b,c,e,Tint(alloy,1.21f));Surface(Add(a,v),Add(b,v),Add(c,v),Add(e,v),shade);
 Surface(a,b,Add(b,v),Add(a,v),alloy);Surface(e,c,Add(c,v),Add(e,v),shade);
 if(!delta)Surface(At(-6,d,3),At(-12,d*6,3),At(-14,d*6,3),At(-12,d,3),alloy);
 if(single){if(d==1)Loft(true,alloy,8,.34f,3.1f,-8,0,4,.41f,10,-11,0,1.5f,.11f);}else Loft(true,alloy,8,.34f,3.1f,-8,d*1.64f,4,.35f,9,-11,d*2.53f,1.5f,.12f);
 Tube(At(-13,d*1.49f,3),At(2,d*1.49f,3),1.01f,1.39f,alloy,12);
 Rod(-13.7f,d*1.49f,3,-12,d*1.49f,3,.96f,Coal);
 Rod(-7.93f,d*span,2.7f,-6,d*span,2.7f,.15f,insignia);
 Rod(6,d*1.41f,4.5f,6,0,6.18f,.084f,alloy);
 if(fine){float side=single?.27f:2.58f;Serial(-10,d*side,7.73f,.81f,d);Patch(-10.89f,d*(single?.21f:2.67f),single?8.98f:8.51f,1.1f,d);}}}
}

partial class Scene {
 // Art direction by faction, in the same order as Game.names.
 static readonly int[] ink={0x2d3529,0x444534,0x21281e,0x79664d,0x1e2522,0x242320,0x292c25};
 static readonly int[] dust={0xb3af87,0xccc6a1,0x929469,0xe9d4a9,0x905e42,0xaa7955,0x928263};
 
 static readonly int[][] patches={
 new[]{0x168c56,0xf5f2db,0xbe2933},new[]{0x226bb7,0xf9cd3a},new[]{0xf6f5ee,0x28528e,0xb32c32},
 new[]{0xb94438,0xefe9d2,0xb94438,0xefe9d2,0xb94438},new[]{0x20201f,0xbb342d,0xe4b441},new[]{0x25457e,0xe6e5d6,0xb53938},new[]{0xeee9dd,0xc32839}};
 int country,paintDark,paintLight;
 int[] weave;float density;
 readonly int[][] prints=new int[7][];
 void Stencils(){
 for(int n=0;n<7;n++){
 int[] map=prints[n]=new int[65536];
 int cell=n==1?4:n==2?2:1;
 for(int i=0;i<256;i++)for(int j=0;j<256;j++){
 float u=(i/cell*cell+9)*.036f,v=(j/cell*cell+5)*.043f;
 float a=Noise(u,v),b=Noise(u*2.7f,v*3.1f),c=Noise(u*6,v*6);
 float t=.66f*a+.25f*b+.09f*c;
 if(n==4)t=.46f*a+.32f*b+.22f*c;
 if(n==5)t=.82f*Noise(u*.78f,v*.86f)+.18f*b;
 if(n==1)t=.47f*a+.24f*b+.29f*c;
 int tone=t<.365f?14:t<.47f?85:t<.59f?127:237;
 if(n==3)tone=88+(int)(t*92);
 if(n==2)tone=46+(int)(t*118);
 map[i*256+j]=tone+(int)(Hash(i,j)*15)-7;}}}
 void Patch(float x,float y,float z,float w,int d){
 if(!fine)return;
 int[] colors=patches[country];float h=w*.59f;
 Block(x,y,z-h*.55f,w*1.08f,.055f,h*1.1f,Coal);
 for(int i=0;i<colors.Length;i++){
 float a=(i+.5f)/colors.Length;
 if(country==5)Block(x+w*(a-.5f)*d,y+d*.042f,z-h*.5f,w/3,.061f,h,colors[i]);
 else Block(x,y+d*.042f,z+h*(.5f-(i+1f)/colors.Length),w,.061f,h/colors.Length,colors[i]);}
 if(country==3)Block(x-w*.27f*d,y+d*.09f,z-h*.09f,w*.46f,.05f,h*.59f,0x253859);}
 void CabOver(){
 float roof=country==0?9.27f:country==4?10.43f:9.89f;
 Loft(true,olive,12,.19f,3.8f,7,0,4.14f,4.27f,6.12f,7,0,4.15f,4.3f,roof,6.54f,0,3.67f,4.17f);
 Panel(6.54f,0,roof,7.53f,8.52f,.28f,shade);
 Panel(11.25f,0,2.1f,1,9.12f,1.14f,shade);
 Panel(11.15f,0,3.42f,.25f,5.63f,2.5f,Coal);
 for(int i=0;i<7;i++)Panel(11.33f,0,3.6f+i*.32f,.21f,5.5f,.13f,country==0?Rim:shade);
 for(int d=-1;d<=1;d+=2){
 Surface(At(11.14f,d*.1f,6.39f),At(11.14f,d*3.77f,6.39f),At(10.43f,d*3.77f,roof-.41f),At(10.43f,d*.1f,roof-.41f),WindowGlass);
 Panel(7.86f,d*4.22f,6.45f,4.64f,.21f,roof-6.95f,0x30474d);
 Panel(7.21f,d*4.38f,4.2f,6.42f,1.09f,.38f,shade);
 Panel(11.32f,d*3.59f,3.71f,.31f,1.09f,.67f,Ivory);
 Panel(11.35f,d*3.59f,4.45f,.31f,1.09f,.24f,0xca712e);
 if(!fine)continue;
 Patch(9.16f,d*4.36f,5.61f,1.22f,d);
 Serial(6.27f,d*4.36f,5.52f,.78f,d);
 Rod(10,d*4.11f,roof-.38f,10,d*5.47f,roof-.64f,.09f,Coal);
 Rod(10,d*5.47f,roof-.64f,10,d*5.47f,6.7f,.08f,Coal);
 Panel(10,d*5.47f,6.7f,.42f,.91f,1.69f,Coal);
 Rod(11.22f,d*3.23f,6.34f,10.96f,d*1.4f,7.37f,.067f,Coal);
 Panel(8.61f,d*4.35f,6.43f,.12f,.1f,roof-6.88f,Coal);
 for(int i=0;i<2;i++)Panel(4.3f,d*4,2.41f+i*.82f,1.65f,1.28f,.18f,Rim);}
 Tyre(2.15f,1,1.02f,5.7f,1.95f,1.83f,false);
 if(country==4||country==6)Panel(6,0,roof+.24f,3.52f,4.82f,.33f,olive);}
}



partial class Scene{
 void Distant(int k,int id){
 if(k==1){
 Block(0,0,0,1.15f,1.58f,3.54f,shade);
 Block(0,0,3.4f,1.53f,2.29f,2.11f,olive,.82f);
 Block(.24f,0,5.51f,1.25f,1.38f,1.27f,edge,.79f);return;}
 if(k==6){
 Loft(false,olive,6,.86f,-17,0,6,.48f,.5f,-3,0,4,2.3f,2.54f,5,0,4,2.64f,2.63f,10,0,3,.6f,.63f);
 Block(-15,0,5,3,.62f,4.7f,shade,.43f,-1);
 Block(5.5f,0,4,5.1f,4.2f,2.3f,WindowGlass,.55f,-1);
 Block(-.5f,0,5,1.2f,1.2f,RotorHeight(id)-5,shade);return;}
 if(k==7){
 Loft(false,0x818882,6,.81f,-13,0,3,1.7f,1.45f,3,0,3,2.34f,2,16,0,3,.34f,.23f);
 for(int d=-1;d<=1;d+=2){
 Surface(At(6,0,3),At(-6,d*12,3),At(-8,d*12,3),At(-9,0,3),0x80867b);
 Block(-9,d*1.5f,3,7,.7f,6,0x696c63,.43f,-2);}
 Block(6,0,4.6f,6,2.37f,1.33f,WindowGlass,.67f);return;}
 if(k>=4){
 Block(0,0,.62f,21,8.48f,3.61f,Rubber);
 Block(-5,0,3,13,8.75f,6+variant*.24f,shade,.91f);
 Block(6,0,3,9,8.61f,3.47f,olive);
 Block(6,0,6,6.6f,8.36f,3,olive,.94f);
 Block(9.27f,0,6.4f,.12f,7,2,WindowGlass);return;}
 float w=k==0?4.6f:6.48f;
 for(int d=-1;d<=1;d+=2)Block(0,d*(w-1),0,20,2.22f,3.6f,Rubber,1.08f);
 Block(0,0,2.88f,22,w*2,2.48f,olive,.89f,-1);
 if(k==0){Block(-1,0,5,5,4,2.71f,shade,.77f);return;}
 Loft(true,olive,8,.56f,5,-.51f,0,5.91f,4.86f,8,-.81f,0,4.75f,3.71f);
 Block(-1,1.6f,8,2,2,.52f,edge);
 if(k==2)Block(11.9f,0,6.38f,14,.91f,.92f,shade);
 else Block(0,0,8,10,7,3,shade,.91f,2);}
}



