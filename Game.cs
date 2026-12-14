using System;
using System.Collections.Generic;
using System.Linq;
using System.IO;
using System.Drawing;
partial class Unit {
 public float Lift{get{return k==6?28:k==7?46:0;}}
 public Card card; public int slot; public int id,s,k,focus=-1,hit=-1;
 public float x,y,a,b,h,max,flash,angle;
 public PointF P {get{return new PointF(x,y);}}
 public float D(float X,float Y){return Game.D(x-X,y-Y);}
}
partial class Game {
 public static string[] names={"Татарстан","Украина","РФ","США","Германия","Франция","Польша"};
 public int[][] decks;
 public Card At(int s,int slot){return Card.Get(army[s],decks[s][slot]);}
 public static int[] zx={2090,1800,1510},zy={320,900,1480};
 public static float D(float x,float y){return (float)Math.Sqrt(x*x+y*y);}
 public static float Limit(float v,float a,float b){return Math.Max(a,Math.Min(b,v));}
 public static float River(float y){return 2250-y*.5f+32*(float)Math.Sin((y-900)*Math.PI/290);}
 public List<Unit> units=new List<Unit>();
 public int[] army; public float[] cash={160,160}, score={0,0}, cap=new float[6];
 public int[] owner={-1,-1,-1,-1,-1,-1};
 public int win=-1,seq; public float time; float think=1; Random rnd=new Random();
 public Game(int a,int b,bool init=true,int[] first=null,int[] second=null){
 army=new[]{a,b};decks=new[]{first??Card.Preset(0),second??Card.Preset(0)};
 if(!decks.All(Card.Valid))throw new ArgumentException();
 if(init)for(int s=0;s<2;s++)for(int i=0;i<6;i++)Spawn(s,i,i/2,i%2);
 }
 public int Price(int s,int slot){return At(s,slot).cost;}
 void Spawn(int s,int slot,int lane,int col){
 Card card=At(s,slot);
 float x=82+col*87,y=zy[lane]+(col==0?-23:23);
 if(s==1)x=Width-x;
 if(Deploy){for(int i=0;i<20;i++){var pt=Staging(s,lane,i%4);float yy=pt.Y+(i/4-2)*42;if(!units.Any(t=>t.s==s&&t.D(pt.X,yy)<35)){x=pt.X;y=yy;break;}}}
 float m=card.hp;
 units.Add(new Unit{id=++seq,s=s,k=card.kind,card=card,slot=slot,x=x,y=y,a=x,b=y,h=m,max=m,angle=s*180});
 }
 public bool Visible(int side,Unit t){
 if(t.carrier!=0)return false;if(side==t.s)return true;
 bool wooded=InTrees(t);foreach(Unit u in units)if(u.s==side&&u.h>0&&u.carrier==0){float x=u.x-t.x,y=u.y-t.y;int v=wooded?(u.k==0?100:54):u.card.vision;if(x*x+y*y<v*v)return true;}return false;
 }
 // Commands 0..4 and 8 recruit, 5 move, 6 stop, 7 focus
 public void Order(int s,int op,int id,int x,int y){
 if(win>=0||op<0||op>15)return;
 if(op==9){ready[s]=true;return;}
 if(Deploy&&ready[s])return;
 if(op==11){if(y>=0&&y<3&&cash[s]>=90&&CountSide(s)<24){cash[s]-=90;CommandCar(s,y);}return;}
 if(op<5||op==8||op==10){if(op==8)op=5;else if(op==10)op=id;if(op<0||op>=decks[s].Length)return;
 int n=units.Count(t=>t.s==s);
 if(cash[s]<Price(s,op)||n+(At(s,op).kind==1?2:1)>24||y<0||y>2)return;
 cash[s]-=Price(s,op);Spawn(s,op,y,n%2);if(At(s,op).kind==1)Mount(units.Last());return;
 }
 Unit u=units.Find(t=>t.id==id&&t.s==s);if(u==null||u.carrier!=0)return;
 if(op==12){if(x>=0&&x<u.card.systems.Length)u.disabled^=1<<x;return;}
 if(op==13){if(u.Bus&&!Deploy)Unload(u);return;}
 if(op==14||op==15){
 if(Deploy||u.k!=1)return;
 if(op==14){
 if(x<0||x>=Houses.Count||units.Any(t=>t.house==x))return;
 u.enter=x;u.board=0;u.a=Houses[x].X;u.b=Houses[x].Y;}
 else{
 Unit car=units.Find(t=>t.s==s&&t.id==x&&t.Bus);
 if(car==null||Passenger(car)!=null)return;
 u.board=x;u.enter=-1;}
 u.focus=-1;u.house=-1;return;}
 u.board=0;u.enter=-1;if(op==5)u.house=-1;
 u.focus=-1;
 if(Deploy){if(op==5&&Inside(6+s,x,y)){u.a=u.x=x;u.b=u.y=y;}return;}
 if(op==7){Unit v=units.Find(t=>t.s!=s&&t.id==x);if(v!=null&&Visible(s,v)&&u.k!=4)u.focus=x;return;}
 u.a=op==6?u.x:Limit(x,25,Width-25);u.b=op==6?u.y:Limit(y,32,Height-32);
 }
 void AI(){
 int lane=rnd.Next(3);
 int k=rnd.Next(decks[1].Length);
 if(!units.Any(t=>t.s==1&&t.Command))Order(1,11,0,0,lane);
 else if(cash[1]>=Price(1,k))Order(1,10,k,0,lane);
 foreach(Unit u in units.Where(t=>t.s==1&&t.carrier==0)){
 if(u.Bus&&u.x<Width-550)Unload(u);
 if(u.Command&&Enumerable.Range(0,6).Any(j=>owner[j]!=1&&Inside(j,u.x,u.y)))continue;
 int l=Enumerable.Range(0,6).OrderBy(j=>u.D(sx[j],sy[j])+(owner[j]==1?320:0)+units.Count(t=>t.s==1&&D(t.a-sx[j],t.b-sy[j])<128)*125).First();
 if(u.a>Width-290||u.D(u.a,u.b)<4&&owner[l]!=1&&u.D(sx[l],sy[l])>110)
 Order(1,5,u.id,sx[l]+(u.k>=3?76:rnd.Next(-45,40)),sy[l]+rnd.Next(-52,53));
 }
 }
 public void Step(float dt,bool bot){
 if(win>=0||Deploy)return;time+=dt;
 if(bot&&(think-=dt)<=0){think=3;AI();}
 for(int i=0;i<2;i++)cash[i]=Math.Min(3000,cash[i]+dt*Income(i));
 foreach(Unit u in units){
 if(u.h<=0||u.carrier!=0)continue;
 if(u.k==1){Arrive(u);if(u.carrier!=0)continue;}
 u.flash-=dt;
 Unit f=u.focus<0?null:units.Find(v=>v.id==u.focus&&v.h>0);
 if(f!=null&&Visible(u.s,f)){
 if(u.house<0&&u.Reach>0&&u.D(f.x,f.y)>u.Reach*.94){u.a=f.x;u.b=f.y;}else{u.a=u.x;u.b=u.y;}
 }else{u.focus=-1;f=null;}
 float d=u.D(u.a,u.b);
 if(d>0.1){
 bool water=u.k<6&&Math.Abs(u.x-River(u.y))<22&&!zy.Any(y=>Math.Abs(u.y-y)<18);
 float step=Math.Min(d,dt*u.card.speed*(water?.32f:1));
 u.angle=(float)(Math.Atan2(u.b-u.y,u.a-u.x)*180/Math.PI);
 u.x+=(u.a-u.x)*step/d;u.y+=(u.b-u.y)*step/d;
 }
 Fire(u,f,dt);
 }
 foreach(Unit bus in units)if(bus.h<=0&&bus.Bus)Unload(bus);
 if(elimination)foreach(var dead in units)if(dead.h<=0)score[1-dead.s]+=dead.card.cost;
 units.RemoveAll(t=>t.h<=0);
 foreach(Unit p in units)if(p.carrier!=0){Unit bus=units.Find(t=>t.id==p.carrier);if(bus!=null){p.x=p.a=bus.x;p.y=p.b=bus.y;}}
 for(int i=0;i<units.Count;i++)for(int j=0;j<i;j++){
 Unit u=units[i],v=units[j];float d=u.D(v.x,v.y);if(u.carrier!=0||v.carrier!=0||u.house>=0||v.house>=0||d>=38||u.k!=v.k&&(u.k>=6||v.k>=6))continue;
 float dx=d==0?1:(u.x-v.x)/d,dy=d==0?0:(u.y-v.y)/d;
 float push=(38-d)*.27f;
 u.x=Limit(u.x+dx*push,25,Width-25);v.x=Limit(v.x-dx*push,25,Width-25);
 u.y=Limit(u.y+dy*push,32,Height-32);v.y=Limit(v.y-dy*push,32,Height-32);
 }
 for(int j=0;j<6;j++){
 bool a=false,b=false;foreach(Unit u in units)if(u.Command&&Inside(j,u.x,u.y)){if(u.s==0)a=true;else b=true;}
 if(a!=b)cap[j]=Limit(cap[j]+(a?1:-1)*dt/6,-1,1);
 if(cap[j]>=1)owner[j]=0;else if(cap[j]<=-1)owner[j]=1;
 else if(owner[j]==0&&cap[j]<=0||owner[j]==1&&cap[j]>=0)owner[j]=-1;
 if(!elimination&&owner[j]>=0&&!(a&&b))score[owner[j]]+=dt*value[j];
 }
 if(score.Max()>=Goal||time>=duration)win=score[0]>=score[1]?0:1;
 }
 public byte[] Pack(){
 using(var ms=new MemoryStream())using(var w=new BinaryWriter(ms)){
 w.Write(Goal);w.Write(duration);w.Write(income);w.Write(elimination);w.Write(time);w.Write(win);w.Write(ready[0]);w.Write(ready[1]);
 for(int i=0;i<2;i++){w.Write(army[i]);Card.Write(w,decks[i]);w.Write(cash[i]);w.Write(score[i]);}
 for(int i=0;i<6;i++){w.Write(owner[i]);w.Write(cap[i]);}
 var list=units.Where(t=>t.s==1||Visible(1,t)).ToList();w.Write(list.Count);
 foreach(Unit u in list){w.Write(u.id);w.Write(u.s);w.Write(u.slot);w.Write(u.card.id);w.Write(u.carrier);w.Write(u.house);w.Write(u.disabled);w.Write(u.x);w.Write(u.y);w.Write(u.s==1?u.a:u.x);w.Write(u.s==1?u.b:u.y);w.Write(u.h);w.Write(u.max);w.Write(u.angle);w.Write(u.hit);w.Write(u.flash);}
 return ms.ToArray();}
 }
 static int Read(BinaryReader r,int min,int max){int n=r.ReadInt32();if(n<min||n>max)throw new IOException();return n;}
 static float Num(BinaryReader r){float n=r.ReadSingle();if(!(Math.Abs(n)<1000000))throw new IOException();return n;}
 public static Game Unpack(BinaryReader r){
 Game g=new Game(0,0,false);g.Goal=Read(r,500,10000);g.duration=Read(r,300,7200);g.income=Read(r,1,10);g.elimination=r.ReadBoolean();g.time=Num(r);g.win=Read(r,-1,1);g.ready[0]=r.ReadBoolean();g.ready[1]=r.ReadBoolean();
 for(int i=0;i<2;i++){g.army[i]=Read(r,0,6);g.decks[i]=Card.Read(r);g.cash[i]=Num(r);g.score[i]=Num(r);}
 for(int i=0;i<6;i++){g.owner[i]=Read(r,-1,1);g.cap[i]=Num(r);}
 int count=Read(r,0,48);
 for(int i=0;i<count;i++)g.units.Add(new Unit{id=r.ReadInt32(),s=Read(r,0,1),slot=Read(r,-2,39),k=Read(r,0,47),carrier=Read(r,0,int.MaxValue),house=Read(r,-1,Houses.Count-1),disabled=Read(r,0,7),x=Num(r),y=Num(r),a=Num(r),b=Num(r),h=Num(r),max=Num(r),angle=Num(r),hit=r.ReadInt32(),flash=Num(r)});
 foreach(Unit u in g.units){if(u.slot>=g.decks[u.s].Length)throw new IOException();if(u.slot<0&&Card.Kind(u.k)!=5)throw new IOException();u.card=u.slot<0?Card.Special(g.army[u.s],u.k,u.Command):g.At(u.s,u.slot);u.k=u.card.kind;}
 return g;
 }
}







partial class Unit {
 public int carrier,house=-1,enter=-1,board,disabled;
 public float[] timers=new float[3];
 public bool Command {get{return slot==-1;}}
 public bool Bus {get{return k==5&&!Command;}}
 public string Title {get{return Command?"КШМ • ШТАБ":card.name;}}
 public float Reach {get{for(int j=0;j<card.systems.Length;j++)if((disabled&(1<<j))==0)return card.systems[j].reach;return 0;}}
}
class SystemSlot {
 public string title; public int power,reach;public float delay;
 public SystemSlot(string n,int p,int r,float d){title=n;power=p;reach=r;delay=d;}
}
partial class Card {
 public int armor; public SystemSlot[] systems;
 public void Equip(int v,int w){
 armor=Math.Max(0,new[]{11,2,36,16,10,14,9,5}[kind]+(id%3-1)*4+v-id/24*2);
 power=Math.Max(2,power+v+id/24);
 var slots=new List<SystemSlot>();
 string[] main={"Автопушка","Винтовки","Пушка","Орудие","Ремонт","Пулемёт","Ракеты","Ракеты"};
 slots.Add(new SystemSlot(main[kind],power,range,delay));
 if(kind!=4){
 slots.Add(new SystemSlot(new[]{"Пулемёт","Гранатомёт","Пулемёт","Пулемёт","","Автомат","Пушка","Пушка"}[kind],Math.Max(2,power/3+w/2),range*2/3,delay*.78f));
 if(kind==2||kind==6||kind==7)slots.Add(new SystemSlot(kind==2?"Ракеты":"Подвеска",power/2+3,range/2,delay*2.35f));}
 systems=slots.ToArray();}
 public static Card Special(int army,int id,bool command){
 var c=(Card)Get(army,id).MemberwiseClone();
 if(command){c.name="Командная машина";c.cost=90;c.speed=54;c.armor=21;c.hp=125;c.power=5;c.range=85;c.delay=1.3f;c.systems=new[]{new SystemSlot("Пулемёт",5,85,1.3f)};}
 else{c.cost=0;c.name=Get(army,id-12).transport;}
 return c;}
}
partial class Game {
 public static readonly List<Point> Houses=VillageLayout();
 static List<Point> VillageLayout(){
 var result=new List<Point>();var r=new Random(743);
 for(int i=0;i<3;i++)foreach(int offset in new[]{-165,165})
 for(int n=0;n<35;n++){
 var p=new Point(zx[i]+offset+r.Next(-5,5)*16+6,zy[i]+(r.Next(2)==0?1:-1)*r.Next(1,5)*14+4);
 if(!result.Contains(p))result.Add(p);}
 return result;}
 public Unit Passenger(Unit bus){return units.Find(t=>t.carrier==bus.id);}
 public int CountSide(int s){return units.Count(t=>t.s==s);}
 public void CommandCar(int s,int lane){
 var c=Card.Special(army[s],16,true);
 var p=Staging(s,lane,3);
 units.Add(new Unit{id=++seq,slot=-1,s=s,k=5,card=c,x=p.X,a=p.X,y=p.Y+80,b=p.Y+80,h=c.hp,max=c.hp,angle=180*s});}
 void Mount(Unit foot){
 var c=Card.Special(army[foot.s],foot.card.id+12,false);
 foot.carrier=++seq;
 units.Add(new Unit{id=seq,slot=-2,s=foot.s,k=5,card=c,x=foot.x,a=foot.x,y=foot.y,b=foot.y,h=c.hp,max=c.hp,angle=foot.angle});}
 void Unload(Unit bus){
 Unit p=Passenger(bus);if(p==null)return;
 p.carrier=0;p.x=p.a=Limit(bus.x,25,Width-25);p.y=p.b=Limit(bus.y+(bus.y>Height/2?-42:42),32,Height-32);}
 void Arrive(Unit u){
 if(u.board!=0){
 Unit bus=units.Find(t=>t.id==u.board&&t.h>0);
 if(bus==null||Passenger(bus)!=null){u.board=0;u.a=u.x;u.b=u.y;return;}
 u.a=bus.x;u.b=bus.y;
 if(u.D(bus.x,bus.y)<45){u.carrier=bus.id;u.board=0;u.focus=-1;}}
 if(u.enter>=0&&u.D(u.a,u.b)<24){
 if(!units.Any(t=>t.house==u.enter)){u.house=u.enter;u.x=u.a;u.y=u.b;}else{u.a=u.x;u.b=u.y;}
 u.enter=-1;}}
 void Fire(Unit u,Unit focus,float dt){
 for(int i=0;i<u.card.systems.Length;i++){
 var w=u.card.systems[i];u.timers[i]-=dt;
 if(u.timers[i]>0||(u.disabled&(1<<i))!=0)continue;
 Unit target=null;float best=w.reach;
 foreach(Unit v in units){
 if(v.h<=0||v.carrier!=0||(u.k==4?v.s!=u.s||v==u||v.h>=v.max:v.s==u.s))continue;
 float r=u.D(v.x,v.y);if(r>w.reach||v!=focus&&r>best)continue;
 if(u.k!=4&&!Visible(u.s,v))continue;
 target=v;best=r;if(v==focus)break;}
 if(target==null)continue;
 u.hit=target.id;u.flash=.19f;u.timers[i]=w.delay;
 u.angle=(float)(Math.Atan2(target.y-u.y,target.x-u.x)*180/Math.PI);
 if(u.k==4)target.h=Math.Min(target.max,target.h+w.power);
 else target.h-=w.power*(1-target.card.armor*.01f)*(target.house<0?1f:.5f);
 }}
}
