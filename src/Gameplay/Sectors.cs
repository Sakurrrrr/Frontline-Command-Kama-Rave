using System;
using System.Drawing;
using System.Linq;
partial class Game{
 public static readonly string[] places={"FEODOR","CENTER","GREGORY","BORIS","CHARITON","ANNA","ELENA","DMITRI"};
 public static readonly int[] sx={1025,1025,1800,1800,2575,2575,155,Width-155}, sy={480,1320,480,1320,480,1320,900,900}, value={2,2,3,3,2,2,0,0};
 public static PointF[][] zones=CreateZones();
 static PointF[][] CreateZones(){
 var all=new PointF[8][];
 for(int i=0;i<8;i++){
 int a=sx[i],b=sy[i],r=i<6?308:145,t=i<6?290:Height/2-17,j=i%2==0?1:-1;
 all[i]=new[]{new PointF(a-r,b-t+36),new PointF(a-65+j*22,b-t),new PointF(a+r-12,b-t+13),new PointF(a+r,b+t-44),new PointF(a+71,b+t),new PointF(a-r+12,b+t-10)};
 }return all;
 }
 public static bool Inside(int i,float x,float y){
 var p=zones[i];
 for(int j=0;j<p.Length;j++){PointF a=p[j],b=p[(j+1)%p.Length];if((b.X-a.X)*(y-a.Y)<(b.Y-a.Y)*(x-a.X))return false;}return true;}
 public bool[] ready={true,true};
 public bool Deploy{get{return !ready[0]||!ready[1];}}
 public void Prepare(bool solo){
 foreach(var t in units.FindAll(v=>v.k==1&&v.carrier==0))Mount(t);
 for(int s=0;s<2;s++)CommandCar(s,1);
 ready[0]=false;ready[1]=false;cash[0]=cash[1]=startCash;
 if(solo)for(int i=0;i<16&&cash[1]>=40;i++)Order(1,10,i%decks[1].Length,0,i%3);ready[1]=solo;
 }
 public int Goal=3000,duration=1800,income=3,startCash=450;public bool elimination;
 public int Income(int s){int n=income;for(int j=0;j<6;j++)if(owner[j]==s)n+=value[j];return n;}
 public static PointF Staging(int s,int lane,int col){
 return new PointF(s==0?60+col*47:Width-60-col*47,zy[lane]);}
}



