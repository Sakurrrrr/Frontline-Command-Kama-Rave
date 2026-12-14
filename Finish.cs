using System;
partial class Scene{
 Mesh Finish(Mesh m,int team,int nation,int id,int lod){
 int k=Card.Kind(id),v=id%3+3*(id/24),p=colors[nation],dark=Tint(p,.59f),light=Tint(p,1.3f);
 int stripeColor=stripe[nation];
 int badge=new[]{0xf6d888,0xccddd9,0xc96b44,0x879ea5,0x283532,0xf5ecd1}[v];
 float length=new[]{.89f,1f,1.07f,1.13f,.91f,1.02f}[v],width=new[]{.91f,.96f,1.06f,.89f,1.12f,1.05f}[v];
 float height=new[]{.88f,1.04f,1.12f,.96f,.86f,1.07f}[v];
 build=m;
 if(lod!=1){
 if(k==6){
 if(v==0||v==4){Block(-3,0,8.65f,6,6,.4f,badge);Block(-11,0,6.12f,2,2.4f,.12f,badge);}
 if(v==1||v==5){Block(-15,0,3.8f,5,14,.62f,dark);Block(-12,0,4.2f,2,2.9f,2.5f,badge);}
 if(v==2){Block(-4,0,1.2f,11,10,5.9f,p,.93f);Block(-5,0,7.2f,3,8.5f,.4f,badge);}
 if(v==3)Block(-5,0,6.8f,4,8,2.2f,dark,.72f);
 for(int d=-1;d<=1;d+=2){
 if(v==1||v==4)Round(-12,d*5.2f,2.9f,1.6f,1.5f,4.4f,p);
 if(v==2||v==5)Block(-3,d*5.4f,1.1f,12,2.66f,2.8f,dark,.85f);
 Block(-2,d*4.62f,4,5,.25f,.6f,badge);
 Block(-14,d*1.35f,4,3,.32f,1,badge);
 if(lod==0)for(int i=0;i<5;i++)Block(-5+i*.82f,d*2.35f,8.56f,.44f,1.59f,.27f,dark);}
 }else if(k==7){
 for(int d=-1;d<=1;d+=2){
 if(v==0||v==3)Block(-7,4*d,4.4f,8,1.5f,.44f,badge);
 if(v==1||v==4)Block(-7,d*10,2.26f,5,7,.33f,badge);
 if(v==2||v==5){Block(-8,d*8,2.55f,11,2.8f,2.7f,dark,.76f);Block(-8,d*8,5.28f,4,2,.15f,badge);}
 if(v>=3)Block(6,d*4,2.2f,3,7,.5f,p);
 if(v==4)Block(-11,d*6,2,4,2,8,p,.19f,-2);
 Block(-3,d*4,4.46f,3.6f,2.4f,.2f,stripeColor);}
 Block(-5,0,4.93f,6.2f,.88f,.28f,badge);
 }else if(k==1){
 for(int d=-1;d<=1;d+=2)Block(.13f,d*1.56f,4.39f,1.35f,1,.6f,badge);
 if(v==0||v==3)Round(0,0,7.03f,1.7f,1.6f,.2f,dark);
 if(v==5)Block(-.6f,0,4.7f,2.66f,3.9f,.77f,light);
 if(v==2||v==4)Block(0,0,7.63f,1,1.52f,.25f,badge);
 }else{
 float z=k==4?12.62f:k==5&&v>=3?10.3f:k==5?12.1f:k==0?11.2f:6.93f;
 float x=k==4||k==5?-6:k==0?1:-7.9f;
 if(v==1||v==2||v==5)for(int d=-1;d<=1;d+=2)Block(x,d*3.1f,z,5,1.25f,1.1f,dark);
 if(v==3||v==4)Block(x,0,z,4.9f,7,1.4f,p,.87f);
 for(int d=-1;d<=1;d+=2){
 Block(x,d*3.1f,z+(v==0?0:1.12f),2.2f,1.27f,.16f,badge);
 Block(0,d*5.98f,5,4,.46f,.64f,badge);
 if(k==5||k==4){Block(-4,d*5.55f,6.3f,12,.3f,1,badge);
 if(v==4||v==5)Round(-9,d*5.61f,8,2,2,d*.71f,0x242a26,10,true);}
 if(k==0&&v==3)Block(-2,d*5.8f,5.95f,8,1.8f,2.1f,dark);
 if(k==2||k==3)Block(-3,d*4.9f,8.2f,2,1.4f,1,badge);}
 if(k==0&&v==0)Round(-3,0,11.4f,1.76f,1.7f,1.1f,dark);
 if(k==5&&v==2)Block(-3,0,12.12f,11,9,2,light,.8f);
 if(lod==0)for(int j=0;j<4;j++)Block(5+j*.7f,2,6.84f,.39f,2.29f,.22f,(j+nation)%2==0?light:dark);
 }}
 float tint=new[]{1.13f,.96f,.81f,1.03f,.89f,1.15f}[v];
 for(int i=0;i<m.points.Count;i++){
 P pt=m.points[i];pt.a*=length;pt.b*=width;pt.c*=k==1?1:height;m.points[i]=pt;}
 for(int j=0;j<m.faces.Count;j++){
 Tri t=m.faces[j];if((t.col&255)<170)t.col=Tint(t.col,tint);m.faces[j]=t;}
 return m;}
 static float RotorHeight(int id){return 10.4f*new[]{.88f,1.04f,1.12f,.96f,.86f,1.07f}[id%3+3*(id/24)];}
}

