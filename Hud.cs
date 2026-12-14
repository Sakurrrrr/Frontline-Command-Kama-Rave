using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Linq;
using System.Collections.Generic;
using System.Windows.Forms;
partial class Battle{
 static readonly string[] abbr={"РЗВ","ПЕХ","ТНК","ПДЖ","СНБ","ТРН","ВРТ","СМЛ"};
 static readonly Color glass=Color.FromArgb(209,24,32,24),leaf=Color.FromArgb(199,55,67,39),sage=Color.FromArgb(197,222,159),stroke=Color.FromArgb(170,157,174,113);
 int shop=-2,turn,formation,speedIndex=1;bool collapsed=false;
 float[] rates={.5f,1,2};
 string note="";long until;System.Diagnostics.Stopwatch wall=System.Diagnostics.Stopwatch.StartNew();
 int[] oldOwners=new int[6];
 List<Rectangle> hud=new List<Rectangle>();
 void Notice(string t){note=t;until=wall.ElapsedMilliseconds+3200;}
 void Overview(){
 scene.yaw=side==0?90:-90;scene.pitch=30;scene.x=side==0?1046:Game.Width-1046;scene.y=Game.Height/2;scene.dist=2300;scene.Sync();}
 void StartView(){zoomTarget=0;seen.Clear();plumes.Clear();
 shop=-1;turn=formation=0;speedIndex=1;collapsed=false;hud.Clear();oldOwners=Enumerable.Repeat(-1,6).ToArray();
 Overview();Notice("Расстановка   •   Выберите отряд и укажите место на базе правой кнопкой");}
 void Ready(){if(!game.ready[side]){Order(9,0,0,0);until=0;shop=-2;selected.Clear();}}
 void Pane(int x,int y,int w,int h,Color c){
 hud.Add(new Rectangle(x,y,w,h));Box(c,x,y,w,h);using(var p=new Pen(stroke))g.DrawRectangle(p,x,y,w,h);}
 void Key(string label,int x,int y,int w,int h,Action a,bool active=false,int size=14){
 var r=new Rectangle(x,y,w,h);Pane(x,y,w,h,active?white:r.Contains(mouse)?Color.FromArgb(240,88,103,63):leaf);
 Txt(label,x+w/2,y+h/2,size,active?ink:sage,true,true);buttons.Add(Tuple.Create(r,a));}
 void CenterOnGroup(){if(selected.Count!=0)CameraKey(new KeyEventArgs(Keys.C));else scene.Home(side);}
 void Buy(int i){
 var c=game.At(side,i);
 if(game.Deploy&&game.ready[side]){Notice("Ожидание второго игрока");return;}
 if(game.cash[side]<c.cost){Notice("Не хватает резерва");return;}
 if(game.CountSide(side)+(c.kind==1?2:1)>24){Notice("Лимит 24 • пехота с машиной занимает два места");return;}
 Order(10,i,0,lane);Notice(c.name+"   /   Ввод по линии "+"ABC"[lane]);}
 void Shop(){
 Key(((int)game.cash[side])+"    +"+game.Income(side),15,13,113,34,()=>shop=shop==-2?-1:-2,shop!=-2,17);
 Key("★  ШТАБ   90",874,13,139,34,()=>{if(game.cash[side]<90||game.CountSide(side)>=24)Notice("Нужно 90 резерва и свободное место");else Order(11,0,0,lane);});
 if(shop==-2){Key("РЕЗЕРВ  ›",133,13,98,34,()=>shop=-1);return;}
 for(int j=0;j<8;j++){int k=tabs[j];Key(abbr[k],133+87*j,13,83,34,()=>shop=shop==k?-1:k,shop==k,16);}
 Key("×",830,13,34,34,()=>shop=-2,false,21);
 int n=0,peek=-1;
 for(int i=0;i<game.decks[side].Length;i++){
 int id=i;Card c=game.At(side,i);if(shop>=0&&shop!=c.kind||shop<0&&i>=6)continue;
 int x=15+n++*137;
 Pane(x,53,132,90,glass);var rect=new Rectangle(x,53,132,90);
 if(rect.Contains(mouse)){peek=i;Box(Color.FromArgb(90,132,145,80),x,53,132,90);}
 g.DrawImage(scene.Icon(game.army[side],c.id),x+11,53,111,66);
 var st=g.Save();g.TranslateTransform(x+4,57);g.ScaleTransform(.58f,.58f);Flag(game.army[side],0,0);g.Restore(st);
 Box(ink,x+94,54,37,18);
 Txt(c.cost.ToString(),x+112,63,14,game.cash[side]>=c.cost?Color.FromArgb(255,181,70):red,true,true);
 Box(ink,x+2,91,23,15);Txt((i+1).ToString(),x+14,98,11,sage,true,true);
 Strip(c,x,53,132,90,rect.Contains(mouse));
 buttons.Add(Tuple.Create(rect,(Action)(()=>Buy(id))));}
 if(peek>=0){
 Card detail=game.At(side,peek);Pane(15,192,316,178,glass);
 Txt(detail.name,28,215,19,white,true);Txt(detail.cost+" рез.",238,214,15,Color.Gold,true);
 Txt(Card.roles[detail.kind],28,244,16,sage,true);
 Txt("Прочность     "+detail.hp+"       Обзор    "+detail.vision,28,278,15,white);
 Txt("Скорость       "+detail.speed+"        Радиус   "+detail.range,28,307,15,white);
 Txt(Card.brief[detail.kind],28,344,12,sage);}
 if(n==0){Pane(15,53,289,46,glass);Txt("В деке нет карт этого класса",27,75,15,white,true);}
 Pane(15,150,225,32,glass);Txt("ЛИНИЯ ВВОДА",23,166,12,sage,true);
 for(int i=0;i<3;i++){int j=i;Key("ABC"[i].ToString(),130+37*i,151,35,30,()=>lane=j,lane==i);}
 }
 void ZoneOverlay(int i){
 int s=i>=6?i-6:game.owner[i];Color c=Team(s);
 PointF[] p=Game.zones[i].Select(a=>scene.Project(a.X,a.Y,.6f)).ToArray();
 if(p.Any(q=>q.X==-5000||Math.Abs(q.X)>7000||Math.Abs(q.Y)>7000))return;
 if(scene.dist<195)return;
 using(var b=new SolidBrush(Color.FromArgb(s<0?34:58,c)))g.FillPolygon(b,p);
 using(var pen=new Pen(Color.FromArgb(206,c),s<0?1.6f:2.4f))g.DrawPolygon(pen,p);
 PointF t=scene.Project(Game.sx[i],Game.sy[i],3);
 if(i>=6)t=scene.Project(Game.sx[i],Game.sy[i],5);
 float size=Game.Limit(25000/scene.dist,17,32);
 if(t.X<0||t.X>1440||t.Y<0||t.Y>810)return;
 string title=Game.places[i];
 Txt(title,t.X+1,t.Y+2,size,Color.FromArgb(165,ink),true,true);Txt(title,t.X,t.Y,size,white,true,true);
 if(i<6){
 Txt("+ "+Game.value[i],t.X,t.Y-size,size*.75f,white,true,true);
 if(game.cap[i]!=0){Box(ink,t.X-36,t.Y+size*.8f,72,5);Box(Team(game.cap[i]>0?0:1),t.X-36,t.Y+size*.8f,72*Math.Abs(game.cap[i]),5);}}
 }
 void Tactical(){
 hud.Clear();Shop();
 Pane(1152,13,274,141,glass);g.DrawImage(miniMap,radar);
 Box(Color.FromArgb(86,7,17,13),radar.X,radar.Y,radar.Width,radar.Height);
 for(int i=0;i<8;i++){
 Color c=Team(i<6?game.owner[i]:i-6);
 using(var pen=new Pen(Color.FromArgb(155,c)))g.DrawPolygon(pen,Game.zones[i].Select(q=>MapPoint(q)).ToArray());}
 foreach(var u in game.units)if(game.Visible(side,u)){PointF t=MapPoint(u.P);Box(ink,t.X-3,t.Y-3,7,7);Box(selected.Contains(u.id)?lime:Team(u.s),t.X-2,t.Y-2,5,5);}
 var state=g.Save();g.SetClip(radar);
 var corners=new[]{scene.Ground(0,0),scene.Ground(1440,0),scene.Ground(1440,810),scene.Ground(0,810)};
 if(corners.All(q=>q.X!=-999))g.DrawPolygon(Pens.White,corners.Select(MapPoint).ToArray());
 else{var a=MapPoint(new PointF(scene.x,scene.y));float angle=scene.yaw*.017453293f;foreach(int d in new[]{-1,1})Line(white,a.X,a.Y,a.X+75*(float)Math.Sin(angle+d*.55f),a.Y-75*(float)Math.Cos(angle+d*.55f));}
 var center=MapPoint(new PointF(scene.x,scene.y));Line(white,center.X-6,center.Y,center.X+6,center.Y,2);Line(white,center.X,center.Y-6,center.X,center.Y+6,2);g.Restore(state);
 Key("База",1152,160,63,31,()=>scene.Home(side));Key("Обзор",1220,160,70,31,Overview);Key("?",1295,160,42,31,()=>help=true);Key("Меню",1342,160,84,31,()=>confirm=true);
 Pane(1152,201,274,146,glass);
 Key(game.Deploy?"РАССТАНОВКА":mode!=0?"СЕТЬ  1 × 1":"СКОРОСТЬ   "+rates[speedIndex]+"×",1156,205,186,29,()=>{if(mode==0&&!game.Deploy)speedIndex=(speedIndex+1)%3;});
 Key(mode==0?"Пауза":"Сеть",1347,205,75,29,()=>{if(mode==0)pause=true;else Notice("В сетевом матче паузы нет");});
 Txt(TimeSpan.FromSeconds(Math.Max(0,game.duration-game.time)).ToString(@"mm\:ss"),1289,256,22,white,true,true);
 for(int i=0;i<2;i++){
 int s=i==0?side:1-side,y=285+i*32;
 Box(Team(s),1162,y-9,4,19);Txt(Game.names[game.army[s]],1174,y,14,white,true);
 Txt((int)game.score[s]+" / "+game.Goal,1321,y,14,Team(s),true);
 Box(Team(s),1174,y+12,239*game.score[s]/game.Goal,2);}
 for(int i=0;i<6;i++)if(oldOwners[i]!=game.owner[i]){
 oldOwners[i]=game.owner[i];Notice(Game.places[i]+"   /   "+(game.owner[i]<0?"Нейтральный сектор":game.owner[i]==side?"Сектор захвачен":"Сектор занят соперником"));}
 if(wall.ElapsedMilliseconds<until&&(!game.Deploy||selected.Count==0)){Pane(406,game.Deploy?663:100,595,31,glass);Txt(note,703,game.Deploy?679:116,14,white,true,true);}
 if(game.Deploy)Key(game.ready[side]?"ОЖИДАНИЕ ИГРОКА":mode==0?"НАЧАТЬ БОЙ":"ГОТОВ К БОЮ",596,738,248,48,Ready,!game.ready[side],18);
 Pane(1152,665,274,131,glass);
 Txt("ПРИКАЗЫ   /   "+selected.Count+"   •   В СТРОЮ "+game.units.Count(u=>u.s==side)+"/24",1162,684,13,sage,true);
 Key("К отряду",1160,704,124,36,CenterOnGroup);
 Key("Стоп",1291,704,127,36,()=>{foreach(int id in selected)Order(6,id,0,0);});
 Key("Выбрать все",1160,748,124,38,()=>selected=new HashSet<int>(game.units.Where(t=>t.s==side&&t.carrier==0).Select(t=>t.id)));
 Key(new[]{"Группа","Линия","Колонна"}[formation],1291,748,127,38,()=>formation=(formation+1)%3);
 var list=game.units.Where(t=>selected.Contains(t.id)).ToArray();
 if(list.Length>0)Inspector(list);
 else{Pane(15,763,305,33,glass);Txt("ЛКМ   Выбор     ПКМ   Приказ     C   Осмотр",25,779,13,sage,true);}
 }
 PointF MapPoint(PointF p){return new PointF(radar.X+p.X*radar.Width/Game.Width,radar.Y+p.Y*radar.Height/Game.Height);}
 int current;
 void Inspector(Unit[] list){
 Unit u=list[current%list.Length];Card c=u.card;
 int y=collapsed?760:559;
 Pane(15,y,282,796-y,glass);
 Txt(u.Command?"★  КОМАНДНАЯ МАШИНА":c.name.ToUpper()+"   /   "+Card.roles[c.kind],25,y+17,14,sage,true);
 Key(collapsed?"+":"−",265,y+3,28,28,()=>collapsed=!collapsed);
 if(collapsed)return;
 g.DrawImage(scene.Preview(game.army[side],c.id,turn),29,591,253,152);
 Key("‹",23,655,30,32,()=>turn=(turn+11)%12);Key("›",259,655,30,32,()=>turn=(turn+1)%12);
 Box(ink,26,738,260,6);Box(sage,26,738,260*u.h/u.max,6);
 Txt((int)u.h+" / "+(int)u.max,26,767,15,white,true);
 Key("Отряд "+(current%list.Length+1)+" / "+list.Length,147,753,138,33,()=>current=(current+1)%list.Length);
 if(!game.Deploy){
 Pane(442,724,554,72,glass);
 Pane(442,647,554,72,glass);
 Txt("БРОНЯ  "+c.armor+"%     /     "+(c.kind==4?"РЕМОНТ":"УРОН")+"  •  РАДИУС  •  ИНТЕРВАЛ",453,661,12,sage,true);
 for(int j=0;j<c.systems.Length;j++){
 int index=j;var w=c.systems[j];bool on=(u.disabled&(1<<j))==0;
 int x=449+j*181;
 Key(w.title+"   "+(on?"ВКЛ":"ВЫКЛ"),x,673,177,25,()=>Order(12,u.id,index,0),on,13);
 Txt(w.power+"   /   "+w.reach+"   /   "+w.delay.ToString("0.00")+" с",x+88,708,12,on?white:muted,true,true);}
 var foot=u.Bus?game.Passenger(u):null;
 if(foot!=null)Key("Высадить [U]   •   "+foot.card.name,442,607,320,35,()=>Order(13,u.id,0,0),true);
 else if(u.house>=0)Key("Покинуть дом",442,607,225,35,()=>Order(5,u.id,(int)u.x+27,(int)u.y+26));
 else if(u.k==1||u.Command||u.Bus){Pane(442,607,554,35,glass);Txt(u.Command?"★  Захватывает сектор за 6 с":u.Bus?"Свободно   •   Выберите пехоту и нажмите ПКМ по машине":"ПКМ по дому или транспорту   •   Приблизьте камеру",454,624,14,sage,true);}
 string[] labels={"СОСТОЯНИЕ","СКОРОСТЬ","ОБЗОР","РАДИУС"};
 string[] val={u.house>=0?"В доме":Game.InTrees(u)?"В лесу":u.D(u.a,u.b)>4?"В пути":u.flash>0?"Активен":"На месте",c.speed.ToString(),c.vision.ToString(),u.Reach.ToString()};
 for(int i=0;i<4;i++){int x=511+138*i;Txt(labels[i],x,744,13,sage,true,true);Txt(val[i],x,773,18,white,true,true);}}
 }
}









