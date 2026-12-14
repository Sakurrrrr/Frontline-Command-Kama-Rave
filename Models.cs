using System;
partial class Scene{
 static readonly int[] colors={0x649477,0x899352,0x708052,0xb09d77,0x667565,0x72877c,0x897864};
 static readonly int[] stripe={0xe3efd4,0xf6cb42,0xdedcda,0xc0cfeb,0xe39c42,0x8bc4e1,0xe07b68};
 Mesh rotor;
 Mesh Rotor(){
 if(rotor!=null)return rotor;
 build=new Mesh();
 for(int i=-1;i<=1;i+=2){
 Block(i*7.5f,0,0,15,.88f,.28f,0x222e30);
 Block(0,i*7.5f,0,.88f,15,.28f,0x222e30);
 Block(i*14.75f,0,.28f,1,.88f,.1f,0xebbc53);
 Block(0,i*14.75f,.28f,.88f,1,.1f,0xebbc53);}
 Round(0,0,.1f,1,.7f,.45f,0x687571);
 return rotor=build;
 }
 Mesh Custom(int team,int nation,int id,int lod){
 int k=Card.Kind(id),tier=id%3,series=id/24;
 int paint=Tint(Livery[nation],.92f+tier*.08f),dark=Tint(paint,.62f),light=Tint(paint,1.24f),accent=stripe[nation];
 int glass=0x28414f,tire=0x232925,mark=team==0?0x42c8fa:0xf56451;
 bool low=lod==1,near=lod==0;
 if(k<5){
 build=Vehicle(k,team,nation,tier,low);
 if(low)return build;
 if(k==1){
 if(near){
 Block(0,0,2.7f,2.5f,3.2f,.45f,tire);
 Block(.56f,0,7.02f,1.9f,2.1f,.27f,dark);
 for(int d=-1;d<=1;d+=2){
 Block(-.18f,d*1.14f,6.17f,.86f,.45f,1,glass);
 Block(-.11f,d*1.51f,4.92f,.86f,.97f,.38f,accent);
 Block(1.13f,d*.68f,3.1f,.62f,1,1,dark);
 Block(-1.95f,d*.85f,3.4f,.42f,.38f,2.26f,light);}
 if(series==1){Round(-1.6f,0,5.48f,.64f,.64f,1.4f,light);Block(.35f,0,7.6f,1.5f,1.3f,.25f,accent);}
 else Block(-1.73f,0,5.35f,1.44f,2.66f,.66f,dark);}
 return build;}
 if(series==1){
 Block(-6.5f,0,6.82f,5,8,2,dark,.85f);
 for(int i=0;i<4;i++)Block(-8+i,0,8.85f,.42f,7,.16f,light);}
 if(!near)return build;
 float end=(k==0?16:23)*.5f+(tier-1)*.5f;
 for(int d=-1;d<=1;d+=2){
 for(int i=-2;i<=2;i++){
 Block(i*2.7f,d*6.09f,4.62f,2.5f,.28f,1.16f,(i+nation+tier)%2==0?dark:paint);
 Block(i*2.7f,d*6.25f,5.1f,.31f,.18f,.31f,light);}
 Block(-end*.76f,d*5.25f,6.3f,2.8f,1.6f,1.25f,dark);
 Block(-end*.76f,d*5.25f,7.58f,.52f,1.62f,.1f,accent);
 Block(end*.72f,d*4.4f,6.83f,1.9f,1.13f,.19f,light);
 if(k==0||k==4){
 Block(3.55f,d*5.4f,7.9f,.38f,2.8f,.3f,dark);
 Block(3.55f,d*6.67f,7.7f,.55f,.72f,1.73f,glass);
 Block(1.45f,d*4.12f,7.1f,.36f,.42f,3.45f,paint);
 Block(.8f,d*4.22f,8.11f,5.3f,.12f,.18f,0x91bac6);
 if(k==4)for(int j=0;j<4;j++)Block(-9+j*2,d*5.08f,7,1.87f,.22f,4.8f,j%2==0?paint:dark);
 }else{
 for(int i=-8;i<=8;i++)Block(i*1.25f,d*6.7f,4.59f,1.1f,1.15f,.14f,i%2==0?dark:light);
 Block(-4,d*3.5f,10.45f,1.42f,1.1f,.7f,dark);
 Block(-4,d*3.5f,11.16f,.42f,1,.16f,accent);}
 }
 for(int i=-3;i<=3;i++)Block(end*.97f,i*.69f,4.76f,.65f,.4f,.82f,tire);
 for(int i=0;i<=tier;i++)Block(-3.2f+i*1.25f,0,k==0||k==4?11.13f:10.73f,.52f,6.4f,.1f,accent);
 if(k==4)Round(-8,3,12.58f,.89f,.82f,.86f,0xf6ab41);
 return build;}
 build=new Mesh();
 if(k==5){
 float length=23+tier*2;
 Block(0,0,2,length,10,3.5f,dark);
 Block(8,0,5,8,11,6,paint,.89f,-1);
 Block(8,0,8.31f,7.9f,10.88f,2.93f,glass,.88f,-.5f);
 Block(7.5f,0,11.24f,7.8f,10.4f,.64f,paint);
 Block(-4,0,5,length-8,11,series==0?7:3,paint,.95f);
 if(series==1)for(int j=-1;j<2;j++)Block(-4+j*4,0,7.96f,3.8f,9,3+tier,dark);
 foreach(int d in new[]{-1,1}){
 Block(8,d*5.5f,6,3,.36f,1.55f,mark);
 if(low)continue;
 for(int i=0;i<3+tier;i++)Round(9-i*19f/(2+tier),d*4.7f,2.5f,2.46f,2.46f,2*d,tire,10,true);
 for(int i=-2;i<=2;i++)Block(-4+i*3,d*5.51f,5.4f,.46f,.4f,series==0?6.6f:2.55f,dark);
 Block(12,d*3.72f,6,.45f,1.88f,.8f,0xffdb94);
 Block(7.5f,d*4.65f,11.91f,6,.65f,.25f,accent);}
 if(near){for(int i=-3;i<=3;i++)Block(12,i*.66f,5.62f,.3f,.42f,2.4f,tire);
 for(int i=-1;i<=1;i++)Block(7,i*1.85f,11.93f,4.7f,.62f,.17f,dark);}
 return build;}
 if(k==6){
 Block(1,0,1,17,9,6.5f,paint,.77f,-1);
 Block(6,0,3,8.5f,8.8f,4.22f,glass,.7f,-1.7f);
 Block(-11,0,3.5f,14,2.8f,2.6f,paint,.81f);
 Block(-16,0,6,4.3f,1.1f,5,paint,.48f,-1.1f);
 Block(-15,0,5.4f,3.3f,9,.77f,accent);
 Round(-.5f,0,7.5f,1.22f,.68f,2.9f,tire);
 foreach(int d in new[]{-1,1}){
 Block(-3,d*4.3f,3.5f,4.1f,.64f,1.5f,mark);
 if(low)continue;
 Block(-1,d*2.4f,7,7+tier,2.45f,1.68f,dark,.72f);
 Block(0,d*4,-.54f,14,.62f,.62f,tire);
 for(int i=-1;i<=1;i+=2)Block(i*4,d*3.55f,0,.66f,.67f,2,light);
 Block(4,d*4,3.2f,.55f,.74f,4.2f,paint);
 if(series==1)Block(-2,d*5.35f,1.6f,8,2.45f,2.33f,dark,.9f);
 if(near)for(int j=0;j<3;j++)Block(-5+j*2,d*3.97f,5.44f,1.6f,.63f,1.36f,glass);}
 return build;}
 // Fictional lift craft
 Block(0,0,0,27,6.8f,5,paint,.66f,-1);
 Block(7,0,4,9,4,2.82f,glass,.53f,-1.5f);
 Block(13,0,1,6,4,2.5f,light,.25f,2);
 for(int d=-1;d<=1;d+=2){
 int span=13+tier;
 int n=build.points.Count;
 build.points.Add(new P(9,d*2,2));build.points.Add(new P(-5+series*4,d*span,2));build.points.Add(new P(-10,d*span,2));build.points.Add(new P(-10,d*2,2));Quad(n,n+1,n+2,n+3,paint);
 Block(-10,d*4,2,6,1,6,paint,.45f,-2);
 Block(-12,d*4,7.97f,2.72f,.55f,.52f,accent);
 Block(-7+series*2,d*span,2,5,.71f,.46f,mark);
 if(low)continue;
 Block(-6,d*4,1,14,3,3.5f,dark);
 Block(-12.9f,d*4,1.15f,.9f,2.66f,2.8f,tire);
 Round(-3,d*7,2.14f,2.2f,2.2f,.45f,dark,10);
 Round(-3,d*7,2.6f,1.68f,1.68f,.12f,glass,10);
 if(near)for(int j=0;j<4;j++)Block(-4+j*.64f,d*7,2.8f,.33f,2.5f,.12f,light);}
 return build;
 }
}

