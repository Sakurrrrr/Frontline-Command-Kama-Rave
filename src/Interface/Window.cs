using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Windows.Forms;
using System.Linq;
using System.Collections.Generic;
using System.Diagnostics;
using System.Net;
using System.Net.Sockets;
[assembly: System.Reflection.AssemblyTitle("Frontline Command: Kama Rave")]
[assembly: System.Reflection.AssemblyProduct("Frontline Command: Kama Rave")]
partial class Battle:Form{
 public const string GameTitle="Frontline Command: Kama Rave";
 [STAThread] static void Main(){Application.EnableVisualStyles();Application.Run(new Battle());}
 Bitmap map;
 public Game game;public int mode,side,army,rival=3,lane=1,field,pin;
 public string ip="",code="",local="";public Link link;
 public bool pause,help,confirm,drag;Point start,mouse;
 float scale,ox,oy;Graphics g;
 Dictionary<int,HashSet<int>> groups=new Dictionary<int,HashSet<int>>(); HashSet<int> selected=new HashSet<int>();
 List<Tuple<Rectangle,Action>> buttons=new List<Tuple<Rectangle,Action>>();
 Color ink=Color.FromArgb(14,22,26),panel=Color.FromArgb(28,41,46),muted=Color.FromArgb(162,183,187),white=Color.FromArgb(242,246,236),lime=Color.FromArgb(200,241,94),blue=Color.FromArgb(78,198,255),red=Color.FromArgb(255,109,91);
 Color Team(int s){return s<0?white:s==side?blue:red;}
 bool showFps;int fps,frameCount;Stopwatch meter=Stopwatch.StartNew();
 Stopwatch watch=Stopwatch.StartNew();float accum,send;
 Timer clock=new Timer{Interval=16};
 public Battle(){
 InitMap();scene.Detail(1);Text=GameTitle;BackColor=Color.FromArgb(8,13,16);
 ClientSize=new Size(1296,828);MinimumSize=new Size(880,620);DoubleBuffered=true;WindowState=FormWindowState.Maximized;KeyPreview=true;
 try{local=string.Join("   ",Dns.GetHostAddresses(Dns.GetHostName()).Where(a=>a.AddressFamily==AddressFamily.InterNetwork).Take(3).Select(a=>a.ToString()));}catch{}
 clock.Tick+=(o,e)=>Tick();clock.Start();watch.Restart();
 FormClosed+=(o,e)=>{Reset();foreach(var font in fonts.Values)font.Dispose();leftFmt.Dispose();centerFmt.Dispose();miniMap.Dispose();map.Dispose();scene.Dispose();hangar.Dispose();};
 }
 void Reset(){hud.Clear();accum=0;speedIndex=1;held.Clear();orbit=mini=pan=false;scene.Home(0);if(link!=null)link.Dispose();link=null;game=null;side=0;groups.Clear();selected.Clear();confirm=pause=help=drag=false;lane=1;buttons.Clear();}
 void Launch(){
 if(mode==0){buttons.Clear();game=new Game(army,rival,true,decks.Current(army),Card.Preset(new Random().Next(3)));Configure();game.Prepare(true);StartView();return;}
 if(mode==2&&(code.Length!=6||ip.Length==0)){field=ip.Length==0?0:1;return;}
 if(link!=null)link.Dispose();
 pin=mode==1?new Random().Next(100000,1000000):int.Parse(code);
 link=new Link{mine=decks.Current(army)};link.Start(mode==1,ip,army,pin);
 }
 public void Tick(){
 clock.Interval=WindowState==FormWindowState.Minimized&&mode==0?100:game==null?33:10;
 bool hardware=game!=null&&Visible&&!cpuOnly&&!gpuFailed;
 if(DoubleBuffered==hardware)DoubleBuffered=!hardware;
 float dt=Math.Min(.23f,(float)watch.Elapsed.TotalSeconds);watch.Restart();Camera(dt);
 if(link!=null&&link.ready){
 if(mode==1){
 if(game==null){game=new Game(army,link.other,true,link.mine,link.remote);Configure();game.Prepare(false);StartView();buttons.Clear();}
 int[] c;while(link.commands.TryDequeue(out c))game.Order(1,c[0],c[1],c[2],c[3]);
 }else if(link.latest!=null){bool first=game==null;side=1;game=link.latest;if(first){buttons.Clear();StartView();}}
 }
 if(game!=null&&side==0&&!Frozen()){
 accum+=dt*rates[speedIndex];while(accum>=.01666667f){game.Step(.01666667f,mode==0);accum-=.01666667f;}
 }
 if(mode==1&&game!=null&&link!=null&&!link.closed&&(send-=dt)<=0){send=.04f;link.frame=game.Pack();}
 if(WindowState!=FormWindowState.Minimized)Invalidate();
 }
 bool Frozen(){return game.win>=0||mode==0&&(pause||confirm||help)||link!=null&&link.closed;}
 void Box(Color c,float x,float y,float w,float h){using(var b=new SolidBrush(c))g.FillRectangle(b,x,y,w,h);}
 void Line(Color c,float x,float y,float X,float Y,float w=1){using(var p=new Pen(c,w))g.DrawLine(p,x,y,X,Y);}
 Dictionary<int,Font> fonts=new Dictionary<int,Font>();
 StringFormat leftFmt=new StringFormat{Alignment=StringAlignment.Near,LineAlignment=StringAlignment.Center,FormatFlags=StringFormatFlags.NoWrap};
 StringFormat centerFmt=new StringFormat{Alignment=StringAlignment.Center,LineAlignment=StringAlignment.Center,FormatFlags=StringFormatFlags.NoWrap};
 void Txt(string t,float x,float y,float size,Color c,bool bold=false,bool center=false){
 if(string.IsNullOrEmpty(t))return;
 int key=(int)(size*10)+(bold?10000:0);Font font;
 if(!fonts.TryGetValue(key,out font))fonts[key]=font=new Font("Segoe UI",size,bold?FontStyle.Bold:FontStyle.Regular,GraphicsUnit.Pixel);
 using(var b=new SolidBrush(c))g.DrawString(t,font,b,x,y,center?centerFmt:leftFmt);}
 void Btn(string t,int x,int y,int w,int h,Action act,bool active=false,int size=17){
 var rect=new Rectangle(x,y,w,h);bool hover=rect.Contains(mouse);
 Box(active?lime:hover?Color.FromArgb(56,76,80):panel,x,y,w,h);
 Txt(t,x+w/2,y+h/2,size,active?ink:white,true,true);buttons.Add(Tuple.Create(rect,act));}
 void Flag(int a,int x,int y){
 Color W=Color.White,R=Color.FromArgb(210,47,56),B=Color.FromArgb(28,79,170),Y=Color.Gold;
 Color[][] bands={new[]{Color.SeaGreen,W,R},new[]{B,Y},new[]{W,B,R},new[]{R,W,R,W,R,W,R,W,R,W,R,W,R},new[]{Color.Black,R,Y},new[]{B,W,R},new[]{W,R}};
 var m=bands[a];
 for(int i=0;i<m.Length;i++){
 if(a==5)Box(m[i],x+12*i,y,12,24);
 else Box(m[i],x,y+24*i/m.Length,36,24*(i+1)/m.Length-24*i/m.Length);}
 if(a==0){Box(m[0],x,y,36,11);Box(R,x,y+13,36,11);}
 if(a==3){Box(Color.MidnightBlue,x,y,17,13);for(int i=0;i<12;i++)Box(W,x+2+i%4*4,y+2+i/4*4,1,1);}
 }
 void Brand(){
 for(int i=0;i<3;i++)Line(lime,33+i*13,57,49+i*13,24,8);
 Txt("FRONTLINE COMMAND:",98,27,19,white,true);Txt("KAMA RAVE",98,52,23,lime,true); }
 void DrawMenu(){Lobby();}
 Rectangle Area(){return new Rectangle(Math.Min(start.X,mouse.X),Math.Min(start.Y,mouse.Y),Math.Abs(start.X-mouse.X),Math.Abs(start.Y-mouse.Y));}
 void Board(){
 selected.RemoveWhere(id=>!game.units.Any(t=>t.id==id&&t.s==side&&t.carrier==0));
 var state=g.Save();g.SetClip(new Rectangle(0,0,1440,810));World();Tactical();
 g.Restore(state);
 if(drag){var r=Area();Box(Color.FromArgb(45,lime),r.X,r.Y,r.Width,r.Height);using(var p=new Pen(lime))g.DrawRectangle(p,r);}
 }
 void DrawModal(){
 buttons.Clear();Box(Color.FromArgb(165,4,11,13),0,0,1440,920);
 Box(ink,331,174,778,572);Box(lime,331,174,778,5);
 if(help){
 Txt("Управление",380,232,31,white,true);
 string[] rows={"ЛКМ или рамка     Выбрать отряды. Shift добавляет к выбору.","ПКМ по карте     Двигаться в строю. ПКМ по врагу — выбрать цель.","Ctrl+A — все. X — остановить. Пробел — пауза с ИИ.","1–6     Купить отряд. Кнопки A, B, C сверху задают линию ввода.","WASD — камера. Q/E — поворот. R/F — наклон. Колесо — масштаб.","Зажмите колесо для вращения. C — к группе. H — скрыть метки.","Расставьте отряды на базе правой кнопкой. Enter — начать бой.","Tab — обзор. Home — база. Нажмите на мини-карту для перехода.","Ctrl + F1–F5     Запомнить группу. F1–F5 — выбрать. F7 — GPU/CPU. F9 — FPS. F11 — весь экран."};
 for(int i=0;i<rows.Length;i++)Txt(rows[i],380,295+i*39,18,i<4?white:muted);
 Btn("ПОНЯТНО",380,653,680,57,()=>help=false,true);return;}
 bool end=game.win>=0||link!=null&&link.closed;
 string title=game.win>=0?(game.win==side?"Победа":"Поражение"):end?"Соединение прервано":confirm?"Завершить матч?":"Пауза";
 Txt(title,720,328,40,white,true,true);
 Txt(Game.names[game.army[side]]+"   "+(int)game.score[side]+"  —  "+(int)game.score[1-side]+"   "+Game.names[game.army[1-side]],720,418,23,blue,true,true);
 if(!end)Btn("ПРОДОЛЖИТЬ",475,512,490,62,()=>{confirm=pause=false;},true);
 Btn("В ГЛАВНОЕ МЕНЮ",475,598,490,62,Reset,end);
 }
 bool Overlay(){return help||game!=null&&(Frozen()||confirm);}
 protected override void OnPaint(PaintEventArgs e){
 if(game!=null&&Visible&&!DoubleBuffered&&!cpuOnly&&!gpuFailed&&TryGpu())return;
 PaintLayer(e.Graphics,ClientSize.Width,ClientSize.Height);}
 void PaintLayer(Graphics target,int width,int height){
 g=target;float layoutH=810;scale=Math.Min(width/1440f,height/layoutH);if(scale<=0)return;
 ox=(width-1440*scale)/2;oy=(height-layoutH*scale)/2;
 g.InterpolationMode=InterpolationMode.NearestNeighbor;g.PixelOffsetMode=PixelOffsetMode.Half;g.TranslateTransform(ox,oy);g.ScaleTransform(scale,scale);g.SmoothingMode=game==null?SmoothingMode.AntiAlias:SmoothingMode.None;g.TextRenderingHint=System.Drawing.Text.TextRenderingHint.AntiAliasGridFit;
 buttons.Clear();if(game==null)Box(ink,0,0,1440,810);
 if(editing)Editor();else if(game==null)DrawMenu();else Board();
 if(Overlay())DrawModal();
 if(showFps){frameCount++;if(meter.ElapsedMilliseconds>=500){fps=(int)Math.Round(frameCount*1000.0/meter.Elapsed.TotalMilliseconds);frameCount=0;meter.Restart();}
 Box(ink,15,85,411,33);Txt(fps+" FPS   /   "+(drawingGpu?gpu.Name:"CPU"),28,101,15,lime,true);}
 }
 protected void Order(int op,int id,int x,int y){
 if(game==null||Overlay())return;
 if(side==0)game.Order(0,op,id,x,y);else if(link.commands.Count<128)link.commands.Enqueue(new[]{op,id,x,y});}
 Point Coord(MouseEventArgs e){return new Point((int)((e.X-ox)/scale),(int)((e.Y-oy)/scale));}

 protected override void OnMouseDown(MouseEventArgs e){
 mouse=Coord(e);
 if(editing){
 searching=false;
 if(e.Button==MouseButtons.Right){foreach(var t in tiles)if(t.Item1.Contains(mouse)){ChangeCard(t.Item2);Invalidate();return;}}
 if(e.Button==MouseButtons.Left&&!buttons.Any(t=>t.Item1.Contains(mouse))){spinning=true;return;}}
 if(e.Button==MouseButtons.Left)foreach(var b in buttons)if(b.Item1.Contains(mouse)){b.Item2();Invalidate();return;}
 if(game==null||Overlay()||mouse.Y<0||mouse.Y>=810||mouse.X<0||mouse.X>=1440)return;
 if(e.Button==MouseButtons.Middle){orbit=true;return;}
 if(e.Button==MouseButtons.Left&&radar.Contains(mouse)){mini=true;Jump();return;}
 if(hud.Any(r=>r.Contains(mouse)))return;
 if(e.Button==MouseButtons.Left&&(ModifierKeys&Keys.Alt)!=0){pan=true;return;}
 if(e.Button==MouseButtons.Left){start=mouse;drag=true;return;}
 if(e.Button==MouseButtons.Right){
 var ground=scene.Ground(mouse.X,mouse.Y);
 var target=Near(1-side,mouse.X,mouse.Y);
 if(!game.Deploy&&selected.Count==1){
 var foot=game.units.Find(t=>selected.Contains(t.id)&&t.k==1);
 if(foot!=null){
 int home=HoveredHouse();
 if(home>=0&&game.units.Any(t=>t.house==home&&game.Visible(side,t))){Notice("Дом занят");return;}
 if(home>=0){Order(14,foot.id,home,0);Notice("Приказ • занять дом");return;}
 Unit bus=game.units.Where(t=>t.s==side&&t.Bus&&Gap(t,mouse.X,mouse.Y)<23).OrderBy(t=>Gap(t,mouse.X,mouse.Y)).FirstOrDefault();
 if(bus!=null){if(game.Passenger(bus)!=null)Notice("Транспорт занят");else{Order(15,foot.id,bus.id,0);Notice("Посадка в транспорт");}return;}}}
 int x=(int)ground.X,y=(int)ground.Y;
 if(target==null&&(x<0||y<0||x>Game.Width||y>Game.Height))return;
 if(game.Deploy&&!Game.Inside(side+6,x,y)){Notice("Расстановка доступна только в своей зоне");return;}
 int i=0,n=Math.Max(1,formation==1?selected.Count:formation==2?1:(int)Math.Ceiling(Math.Sqrt(selected.Count)));
 foreach(int id in selected){
 if(target!=null)Order(7,id,target.id,0);
 else {
 int dx=(i%n*2-n+1)*23,dy=(i/n*2-(selected.Count+n-1)/n+1)*23;
 if(game.Deploy&&selected.Count>1){int cols=Math.Max((selected.Count+11)/12,Math.Min(4,n));int rows=(selected.Count+cols-1)/cols;
 int cx=(int)Game.Limit(x,side*(Game.Width-256)+38+(cols-1)*21,side*(Game.Width-256)+218-(cols-1)*21);
 int cy=(int)Game.Limit(y,64+(rows-1)*20,Game.Height-64-(rows-1)*20);
 Order(5,id,cx+(i%cols*2-cols+1)*21,cy+(i/cols*2-rows+1)*20);}
 else Order(5,id,x+dx,y+dy);}
 i++;}
 }}
 protected override void OnMouseUp(MouseEventArgs e){
 spinning=orbit=mini=pan=false;if(!drag||game==null||e.Button!=MouseButtons.Left)return;
 drag=false;mouse=Coord(e);
 if((ModifierKeys&Keys.Shift)==0)selected.Clear();
 var r=Area();if(r.Width+r.Height<10){var u=Near(side,mouse.X,mouse.Y);if(u!=null)selected.Add(u.id);}
 else foreach(var t in game.units)if(t.s==side&&t.carrier==0&&(r.Contains(Point.Round(Loc(t)))||r.Contains(Point.Round(Label(t)))))selected.Add(t.id);
 }
 protected override void OnKeyDown(KeyEventArgs e){
 if(e.KeyCode==Keys.F7){cpuOnly=!cpuOnly&&!gpuFailed;gpuFailed=false;Notice(cpuOnly?"Отрисовка на CPU":"Ускорение OpenGL");Invalidate();return;}
 if(e.KeyCode==Keys.F9){showFps=!showFps;frameCount=0;meter.Restart();return;}
 if(e.KeyCode==Keys.F8){scene.Detail((scene.quality+2)%3);Notice("Графика   /   "+new[]{"Быстро","Баланс","Качество"}[scene.quality]);return;}
 if(e.KeyCode==Keys.F11){bool full=FormBorderStyle==FormBorderStyle.None;WindowState=FormWindowState.Normal;FormBorderStyle=full?FormBorderStyle.Sizable:FormBorderStyle.None;WindowState=FormWindowState.Maximized;return;}
 if(editing){
 if(e.KeyCode==Keys.Back&&searching&&filterText.Length>0)filterText=filterText.Substring(0,filterText.Length-1);
 if(e.KeyCode==Keys.Enter&&searching){searching=false;return;}
 if(e.KeyCode==Keys.Escape&&matrix){matrix=false;buttons.Clear();Invalidate();return;}
 if(e.KeyCode==Keys.Escape){editing=false;buttons.Clear();Invalidate();}return;}
 if(e.KeyCode==Keys.Escape){if(help)help=false;else if(game==null)Reset();else if(pause)pause=false;else confirm=!confirm;return;}
 if(help)return;
 if(game==null&&mode==2&&(link==null||link.closed)){
 if(e.Control&&e.KeyCode==Keys.V){try{string paste=Clipboard.GetText().Trim();if(field==0&&paste.Length<=15&&paste.All(c=>char.IsDigit(c)||c==46))ip=paste;if(field==1&&paste.Length==6&&paste.All(c=>c>=48&&c<=57))code=paste;}catch{}return;}
 if(e.KeyCode==Keys.Tab)field=1-field;
 if(e.KeyCode==Keys.Back){if(field==0&&ip.Length>0)ip=ip.Substring(0,ip.Length-1);if(field==1&&code.Length>0)code=code.Substring(0,code.Length-1);}
 if(e.KeyCode==Keys.Enter)Launch();return;}
 if(game==null)return;
 if(e.KeyCode==Keys.Enter&&game.Deploy&&!Overlay()){Ready();return;}
 if(e.KeyCode==Keys.Space&&mode==0)pause=!pause;
 if(Overlay())return;
 if(e.KeyCode>=Keys.F1&&e.KeyCode<=Keys.F5){if(e.Control)groups[e.KeyValue]=new HashSet<int>(selected);else if(groups.ContainsKey(e.KeyValue))selected=new HashSet<int>(groups[e.KeyValue]);return;}
 CameraKey(e);if(e.Control&&e.KeyCode==Keys.A)selected=new HashSet<int>(game.units.Where(t=>t.s==side&&t.carrier==0).Select(t=>t.id));
 if(e.KeyCode==Keys.U)foreach(int id in selected)Order(13,id,0,0);
 if(e.KeyCode==Keys.X)foreach(int id in selected)Order(6,id,0,0);
 int k=e.KeyValue-49;if(k>=0&&k<6)Buy(k);
 }
 protected override bool IsInputKey(Keys k){return k==Keys.Left||k==Keys.Right||k==Keys.Up||k==Keys.Down||k==Keys.Tab||base.IsInputKey(k);}
 protected override void OnKeyPress(KeyPressEventArgs e){
 if(editing&&searching&&!char.IsControl(e.KeyChar)&&filterText.Length<21){filterText+=e.KeyChar;page=0;return;}
 if(editing||game!=null||mode!=2||help||link!=null&&!link.closed)return;
 char c=e.KeyChar;if(c==','||c=='ю')c='.';
 if(c>='0'&&c<='9'){if(field==0&&ip.Length<15)ip+=c;if(field==1&&code.Length<6)code+=c;}
 if(c=='.'&&field==0&&ip.Length<15)ip+=c;}
}





















