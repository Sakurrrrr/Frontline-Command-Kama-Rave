using System;
using System.Drawing;
using System.Threading;
using System.Linq;
using System.Windows.Forms;
class Verify:Battle{
 void Shot(string name){
 using(var b=new Bitmap(ClientSize.Width,ClientSize.Height)){
 using(var gr=Graphics.FromImage(b))OnPaint(new PaintEventArgs(gr,ClientRectangle));
 using(var small=new Bitmap(b,1080,b.Height*1080/b.Width))small.Save(name+".png",System.Drawing.Imaging.ImageFormat.Png);
 }}
 void ClickAt(int x,int y){OnMouseDown(new MouseEventArgs(MouseButtons.Left,1,x,y,0));OnMouseUp(new MouseEventArgs(MouseButtons.Left,1,x,y,0));}
 static Game ObserverMatch(){
 var match=new Game(0,3);
 Unit target=match.units[2],viewer=match.units[8];
 match.units.RemoveAll(t=>t!=target&&t!=viewer);
 var tree=Woods.Canopy.First(t=>t.x>480&&t.x<1800&&t.y>230&&t.y<830&&t.size>1.25f);
 target.x=target.a=tree.x;target.y=target.b=tree.y;
 viewer.x=viewer.a=tree.x-115;viewer.y=viewer.b=tree.y;
 return match;}
 static void WoodsCheck(Verify f){
 var match=ObserverMatch();var target=match.units[0];var viewer=match.units[1];
 if(!Game.InTrees(target)||!match.Visible(0,target)||match.Visible(1,target))throw new Exception("concealment");
 var data=Game.Unpack(new System.IO.BinaryReader(new System.IO.MemoryStream(match.Pack())));
 if(data.units.Count!=1||data.units[0].s!=1)throw new Exception("forest packet");
 match.Order(1,7,viewer.id,target.id,0);
 if(viewer.focus!=-1)throw new Exception("hidden click");
 match.Step(.01f,false);if(viewer.hit!=-1)throw new Exception("hidden target");
 viewer.x=viewer.a=target.x-75;viewer.card=Card.Get(3,1);viewer.k=0;
 if(!match.Visible(1,target))throw new Exception("scout");
 viewer.card=Card.Get(3,7);viewer.k=2;
 if(match.Visible(1,target))throw new Exception("distance");
 viewer.x=viewer.a=target.x-45;
 match.Order(1,7,viewer.id,target.id,0);
 if(viewer.focus!=target.id)throw new Exception("near");
 viewer.x=viewer.a=target.x-115;match.Step(.01f,false);
 if(viewer.focus!=-1)throw new Exception("lost contact");
 target.k=6;if(!match.Visible(1,target))throw new Exception("air");
 target.k=2;match.Order(0,5,target.id,2090,1010);
 if(target.a!=2090||target.b!=1010)throw new Exception("larger bounds");
 float oldX=f.scene.x,oldY=f.scene.y,oldDist=f.scene.dist,oldPitch=f.scene.pitch,oldYaw=f.scene.yaw;
 var saved=f.game;f.ClearContacts();f.game=ObserverMatch();f.scene.x=target.x;f.scene.y=target.y;
 f.scene.dist=96;f.scene.pitch=32;f.scene.yaw=-20;f.scene.Detail(2);f.Shot("forest");f.ClearContacts();f.game=saved;var foot=saved.units[1];f.scene.x=foot.x;f.scene.y=foot.y;f.scene.pitch=13;f.scene.dist=31;f.scene.yaw=-77;f.Shot("troops");f.scene.Detail(1);
 f.game=saved;f.scene.x=oldX;f.scene.y=oldY;f.scene.pitch=oldPitch;f.scene.yaw=oldYaw;f.scene.dist=oldDist;f.scene.Sync();
 foreach(int x in new[]{1,Game.Width-1})foreach(int y in new[]{1,Game.Height-1}){
 f.scene.x=x;f.scene.y=y;f.scene.pitch=58;f.scene.dist=75;f.scene.Sync();
 var pt=f.scene.Ground(720,405);if(Game.D(pt.X-x,pt.Y-y)>.1f)throw new Exception("edge picking");
 f.scene.Render(f.game,0);}
 f.scene.x=oldX;f.scene.y=oldY;f.scene.pitch=oldPitch;f.scene.yaw=oldYaw;f.scene.dist=oldDist;f.scene.Sync();
 Console.WriteLine("Four map corners OK. Forest and map OK, trees: "+Woods.Canopy.Count);}

 static void Mechanics(){
 var g=new Game(0,1,false);g.Order(1,10,1,0,1);
 Unit car=g.units.Last(),foot=g.Passenger(car);
 if(foot==null||g.Visible(1,foot))throw new Exception("embark");
 g.Order(1,13,car.id,0,0);
 if(!g.Visible(1,foot))throw new Exception("unload");
 g.Order(1,15,foot.id,car.id,0);g.Step(.05f,false);
 if(g.Passenger(car)!=foot)throw new Exception("reload");
 g.Order(1,13,car.id,0,0);
 var p=Game.Houses[0];foot.x=p.X-60;foot.y=p.Y;
 g.Order(1,14,foot.id,0,0);
 for(int i=0;i<100;i++)g.Step(.05f,false);
 if(foot.house!=0||foot.x!=p.X)throw new Exception("house");
 g.Order(1,12,foot.id,0,0);
 var state=Game.Unpack(new System.IO.BinaryReader(new System.IO.MemoryStream(g.Pack())));
 if(state.units[0].house!=0||state.units[0].disabled!=1||!state.units[1].Bus)throw new Exception("packet");
 g.Order(1,5,foot.id,200,200);if(foot.house!=-1)throw new Exception("leave");
 g.Order(0,10,2,0,0);Unit tank=g.units.Last();
 tank.x=tank.a=foot.x+50;tank.y=tank.b=foot.y;
 for(int i=0;i<3;i++)g.Order(0,12,tank.id,i,0);
 g.Step(.05f,false);if(foot.h!=foot.max)throw new Exception("off");
 g.Order(0,12,tank.id,1,0);g.Step(.05f,false);
 if(Math.Abs(foot.max-foot.h-tank.card.systems[1].power*(1-foot.card.armor*.01f))>.001)throw new Exception("armor");
 Console.WriteLine("Transport, building, packet, toggles, armor OK");}
 [STAThread] static void Main(){Mechanics();
 using(var f=new Verify()){
 f.WindowState=FormWindowState.Normal;f.ClientSize=new Size(1440,920);f.decks=new DeckStore(System.IO.Path.GetFullPath("test-decks.txt"));f.decks.Save(0,0,Card.Preset(0));f.Shot("menu");
 f.ClientSize=new Size(1440,810);f.Shot("lobby");f.ClickAt(100,260);f.Shot("arsenal");
 f.OnMouseDown(new MouseEventArgs(MouseButtons.Right,1,55,282,0));f.Shot("changed");f.ClickAt(111,767);if(!f.decks.Current(0).Contains(6))throw new Exception("add");
 f.Shot("after");f.ClickAt(100,260);f.Shot("arsenal");f.ClickAt(170,62);f.Shot("all");f.ClickAt(706,65);f.Shot("rotor");
 f.ClickAt(372,63);f.Shot("infantry");f.ClickAt(1071,28);f.Shot("lineup");f.ClickAt(181,27);f.Shot("matrix");f.ClickAt(77,28);f.Shot("lineup");f.ClickAt(1291,27);f.Shot("changed");f.ClickAt(372,63);f.Shot("infantry");
 f.OnMouseDown(new MouseEventArgs(MouseButtons.Left,1,710,462,0));
 f.OnMouseMove(new MouseEventArgs(MouseButtons.Left,1,791,462,0));
 f.OnMouseUp(new MouseEventArgs(MouseButtons.Left,1,791,462,0));f.Shot("turn");
 f.decks=new DeckStore(System.IO.Path.GetFullPath("test-decks.txt"));
 var custom=new[]{0,4,7,10,3,13,18,21,30,31,32,38};
 if(!f.decks.Save(0,0,custom))throw new Exception("save");
 if(!new DeckStore(System.IO.Path.GetFullPath("test-decks.txt")).Current(0).SequenceEqual(custom))throw new Exception("persist");
 f.OnKeyDown(new KeyEventArgs(Keys.Escape));f.Shot("menu");
 var large=new Game(0,1,true,custom,custom);large.Order(0,10,11,0,0);
 if(large.units.Last().card.id!=38)throw new Exception("reserve");
 large.elimination=true;large.units[7].h=0;large.Step(.01f,false);if(large.score[0]!=large.At(1,1).cost)throw new Exception("elimination");
 var budget=Enumerable.Range(0,30).ToArray();if(!Card.Valid(budget)||Card.Valid(Enumerable.Range(0,31).ToArray()))throw new Exception("deck budget");
 if(!Card.Get(0,7).Matches("Булгар"))throw new Exception("old name");
 var names=new System.Collections.Generic.HashSet<string>();
 var catalog=new System.Collections.Generic.List<string>();
 for(int a=0;a<7;a++){
 for(int i=0;i<Card.Count;i++){var card=Card.Get(a,i);catalog.Add(Game.names[a]+"   /   "+Card.roles[card.kind]+"   /   "+card.name+(card.transport==null?"":"   /   "+card.transport));if(!card.Matches(card.name)||!card.Matches(card.fullName)||(card.kind==1&&(String.IsNullOrEmpty(card.transport)||!card.Matches(card.transport))))throw new Exception("caption");if(!names.Add(card.name))throw new Exception("duplicate "+card.name);f.scene.Icon(a,i);if(card.kind!=i%24/3)throw new Exception("class");}
 for(int n=0;n<3;n++){
 var match=new Game(a,0,true,Card.Preset(n),Card.Preset(n));
 match.Step(1,false);if(match.cash[0]!=163||match.cash[1]!=163)throw new Exception("income");
 match.Order(0,8,0,0,1);if(match.units.Last().card!=match.At(0,5))throw new Exception("slot 6");
 }}
 var capture=new Game(0,1,true,new[]{18,21,39,42,46,24});
 var testUnit=capture.units[0];testUnit.x=testUnit.a=Game.sx[1];testUnit.y=testUnit.b=Game.sy[1];
 for(int j=0;j<90;j++)capture.Step(.05f,false);if(capture.cap[1]!=0)throw new Exception("air capture");
 testUnit=capture.units[2];testUnit.x=testUnit.a=Game.sx[1];testUnit.y=testUnit.b=Game.sy[1];
 for(int j=0;j<82;j++)capture.Step(.05f,false);if(capture.cap[1]!=0)throw new Exception("transport");
 capture.CommandCar(0,0);testUnit=capture.units.Last();testUnit.x=testUnit.a=Game.sx[1]+70;testUnit.y=testUnit.b=Game.sy[1];
 for(int j=0;j<125;j++)capture.Step(.05f,false);if(capture.owner[1]!=0)throw new Exception("command");
 System.IO.File.WriteAllLines("NewNames.txt",catalog,System.Text.Encoding.UTF8);Console.WriteLine("336 cards + decks + capture OK");
 f.OnMouseDown(new MouseEventArgs(MouseButtons.Left,1,102,205,0));
 f.ClientSize=new Size(1440,810);f.Shot("deploy");f.ClickAt(151,28);f.Shot("supply");f.ClickAt(151,28);f.Shot("deploy");
 if(!f.game.Deploy)throw new Exception("deploy");
 f.game.Order(0,5,1,710,370);if(f.game.units[0].x!=82)throw new Exception("outside base");
 for(int k=0;k<8;k++)if(!Game.Inside(k,Game.sx[k],Game.sy[k]))throw new Exception("area");
 f.game.Order(0,5,1,100,110);if(f.game.units[0].x!=100)throw new Exception("place");
 f.game.Order(0,5,1,82,105);f.ClickAt(710,760);
 if(f.game.Deploy)throw new Exception("start");
 f.scene.Home(0);f.Shot("base");
 var p=f.scene.Project(82,Game.zy[1]-23,5);
 f.OnMouseDown(new MouseEventArgs(MouseButtons.Left,1,(int)p.X,(int)p.Y,0));
 f.OnMouseUp(new MouseEventArgs(MouseButtons.Left,1,(int)p.X,(int)p.Y,0));
 f.OnKeyDown(new KeyEventArgs(Keys.C));
 if(f.scene.dist!=105)throw new Exception("selection");
 f.scene.yaw=-37;f.scene.pitch=10;f.scene.dist=62;f.Shot("close");f.Shot("inspect");f.scene.Detail(2);f.scene.pitch=17;f.scene.dist=39;f.scene.yaw=-52;f.Shot("detail");f.scene.Detail(1);WoodsCheck(f);
 var original=f.game;f.game=new Game(0,3,true,new[]{18,21,39,42,46,24});
 f.scene.x=114;f.scene.y=213;f.scene.pitch=27;f.scene.yaw=-13;f.scene.dist=161;f.Shot("flight");f.game=original;
 var sw=System.Diagnostics.Stopwatch.StartNew();
 for(int i=0;i<20;i++){f.scene.yaw+=12;f.scene.Render(f.game,0);}
 Console.WriteLine("ms/frame "+sw.ElapsedMilliseconds/20.0);
 for(int i=0;i<36;i++){f.scene.pitch=19+i%7*11;f.scene.yaw=i*10;f.scene.dist=52+i*26;f.scene.Sync();
 var mark=f.scene.Project(f.scene.x+15,f.scene.y+7);var world=f.scene.Ground(mark.X,mark.Y);
 if(Game.D(world.X-f.scene.x-15,world.Y-f.scene.y-7)>.1)throw new Exception("projection");}
 f.OnKeyDown(new KeyEventArgs(Keys.Home));
 float previousZoom=f.scene.dist;f.OnMouseWheel(new MouseEventArgs(MouseButtons.None,0,720,442,120));
 if(f.scene.dist>=previousZoom)throw new Exception("zoom");
 f.OnMouseDown(new MouseEventArgs(MouseButtons.Middle,1,700,400,0));
 f.OnMouseMove(new MouseEventArgs(MouseButtons.Middle,1,740,440,0));
 f.OnMouseUp(new MouseEventArgs(MouseButtons.Middle,1,740,440,0));
 if(f.scene.yaw==0||f.scene.pitch==63)throw new Exception("orbit");
 f.OnKeyDown(new KeyEventArgs(Keys.W));float startY=f.scene.y;Thread.Sleep(30);f.Tick();f.OnKeyUp(new KeyEventArgs(Keys.W));if(f.scene.y>=startY)throw new Exception("move");
 Console.WriteLine("Camera OK");
 f.OnKeyDown(new KeyEventArgs(Keys.Tab));f.OnKeyDown(new KeyEventArgs(Keys.Control|Keys.A));
 f.OnMouseDown(new MouseEventArgs(MouseButtons.Right,1,720,442,0));
 if(f.game.units.First().a<500)throw new Exception("order");
 for(int i=0;i<230;i++)f.game.Step(.05f,true);
 f.Shot("board");f.scene.dist=325;f.scene.pitch=38;f.scene.yaw=32;f.Shot("battle");f.OnKeyDown(new KeyEventArgs(Keys.Tab));f.Shot("sectors");
 for(int i=0;i<38000&&f.game.win<0;i++)f.game.Step(.05f,true);
 Console.WriteLine("Winner "+f.game.win+" time "+f.game.time);if(f.game.win<0)throw new Exception();
 }
 if(Environment.GetCommandLineArgs().Length==1)return;using(var a=new Verify())using(var b=new Verify())using(var host=new Link())using(var client=new Link()){
 a.ClientSize=new Size(1440,810);a.Shot("options");a.ClickAt(503,180);a.Shot("rules");a.ClickAt(505,302);a.link=host;b.link=client;a.mode=1;b.mode=2;a.army=2;b.army=4;
 client.mine=new[]{14,0,3,5,6,45,24,37,43};host.mine=new[]{13,0,1,2,39,43};host.Start(true,"",2,123456,true);Thread.Sleep(250);client.Start(false,"127.0.0.1",4,123456);
 for(int i=0;i<200&&!host.ready;i++)Thread.Sleep(20);
 if(!host.ready)throw new Exception(host.status+" "+client.status);
 for(int i=0;i<20;i++){a.Tick();b.Tick();Thread.Sleep(16);}
 if(b.game==null||b.side!=1||b.game.duration!=2700||!b.game.elimination)throw new Exception("client window");
 if(!a.game.decks[1].SequenceEqual(client.mine)||!b.game.decks[0].SequenceEqual(host.mine))throw new Exception("remote decks");a.game.Order(0,9,0,0,0);b.OnKeyDown(new KeyEventArgs(Keys.Enter));for(int i=0;i<15;i++){a.Tick();b.Tick();Thread.Sleep(16);}if(a.game.Deploy||b.game.Deploy)throw new Exception("network deploy");b.Shot("client");b.Order(10,8,0,1);
 for(int i=0;i<25;i++){a.Tick();b.Tick();Thread.Sleep(16);}
 if(a.game.units.Last().card.id!=43||b.game.units.Last().card.id!=43||a.game.units.Count!=17||b.game.units.Count!=10)throw new Exception("buy");
 var g=new Game(2,host.other);
 client.commands.Enqueue(new[]{5,7,533,465});
 for(int j=0;j<20;j++){g.Step(.05f,false);host.frame=g.Pack();Thread.Sleep(50);
 int[] cmd;while(host.commands.TryDequeue(out cmd))g.Order(1,cmd[0],cmd[1],cmd[2],cmd[3]);}
 if(client.latest==null||client.latest.units.Count!=6||client.latest.units.First().a!=533||client.latest.army[1]!=4)throw new Exception("sync");
 var test=ObserverMatch();for(int i=0;i<16;i++){host.frame=test.Pack();Thread.Sleep(35);}
 if(client.latest.units.Count!=1)throw new Exception("network hidden");
 test.units[1].x=test.units[0].x-45;
 for(int i=0;i<16;i++){host.frame=test.Pack();Thread.Sleep(35);}
 if(client.latest.units.Count!=2)throw new Exception("network revealed");
 Console.WriteLine("Network OK including woodland");
 }
 }
}



























