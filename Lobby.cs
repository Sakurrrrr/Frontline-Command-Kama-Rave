using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Linq;
partial class Battle{
 int goalChoice=1,timeChoice=1,bankChoice=1,rateChoice=1;
 bool destruction;
 readonly int[] goals={1500,3000,5000},minutes={15,30,45},banks={450,1500,2000},incomes={2,3,5};
 void Configure(){
 game.startCash=banks[bankChoice];game.duration=60*minutes[timeChoice];game.Goal=goals[goalChoice];game.income=incomes[rateChoice];game.elimination=destruction;}
 void Option(int row,string name,string val,Action step){
 int y=167+row*40;
 Txt(name,241,y+17,15,sage,true);
 if(mode==2)Txt("Задаёт хозяин",447,y+17,15,muted);
 else Key(val+"    ▾",435,y,219,34,step,false,15);}
 void Lobby(){
 hud.Clear();
 g.DrawImage(hangar,0,0,1440,810);
 Box(Color.FromArgb(190,3,10,24),0,0,1440,810);
 Color metal=Color.FromArgb(35,42,59);
 Box(metal,18,74,1030,660);Box(Color.FromArgb(12,18,27),209,116,824,595);
 Box(pine,218,122,804,35);Txt("ПАРАМЕТРЫ ИГРЫ",620,139,17,white,true,true);
 Brand();Txt("ШТАБ   /   ПЕРЕСТРЕЛКА",390,43,16,sage,true);
 for(int i=0;i<11;i++)for(int j=0;j<4;j++)Box(ink,37+i*14,94+j*7,8,4);
 Txt("НАВИГАЦИЯ",47,161,15,muted,true);
 Key(mode==0?"Начать":mode==1?"Создать":"Войти",35,181,155,50,Launch,true,19);
 Key("Армия",35,242,155,50,OpenDeck,false,18);
 Key("Управление",35,303,155,50,()=>help=true,false,16);
 string[] list={"Против ИИ","Создать матч","Подключиться"};
 for(int i=0;i<3;i++){int j=i;Key(list[i],35,416+i*53,155,43,()=>{Reset();mode=j;},mode==i,15);}
 Key("Выход",35,643,155,48,Close);
 Option(0,"Режим игры",destruction?"Уничтожение":"Захват",()=>destruction=!destruction);
 Option(1,"Очки на старте",banks[bankChoice]+" очк.",()=>bankChoice=(bankChoice+1)%3);
 Option(2,"Очки за победу",goals[goalChoice]+" очк.",()=>goalChoice=(goalChoice+1)%3);
 Option(3,"Лимит времени",minutes[timeChoice]+" мин.",()=>timeChoice=(timeChoice+1)%3);
 Option(4,"Доход",new[]{"Низкий","Средний","Высокий"}[rateChoice],()=>rateChoice=(rateChoice+1)%3);
 g.DrawImage(map,671,167,342,171);
 for(int i=0;i<8;i++){
 var p=Game.zones[i].Select(q=>new PointF(671+q.X*342/1440,167+q.Y*171/720)).ToArray();
 g.DrawPolygon(Pens.White,p);Txt(i>=6?"◆":Game.value[i].ToString(),671+Game.sx[i]*342/1440f,167+Game.sy[i]*171/720f,16,i<6?white:i==6?blue:red,true,true);}
 Txt("ТРИ ПЕРЕПРАВЫ    /    1 × 1",840,353,14,sage,true,true);
 Box(Color.FromArgb(46,63,92),219,384,804,60);
 Box(Color.FromArgb(87,41,46),219,450,804,60);
 Txt("ИГРОК",235,414,16,white,true);Txt(mode==0?"КОМПЬЮТЕР":"СОПЕРНИК",235,480,16,white,true);
 Flag(army,396,402);
 Key(Game.names[army]+"   ▾",447,394,184,39,()=>army=(army+1)%7);
 Key(titles[decks.active[army]]+"    ▾",643,394,235,39,()=>decks.active[army]=(decks.active[army]+1)%3);
 Txt("Готов",922,414,16,lime,true);
 if(mode==0){Flag(rival,396,468);Key(Game.names[rival]+"   ▾",447,460,184,39,()=>rival=(rival+1)%7);Txt("Случайная дека",659,480,16,white);}
 else Txt("Прямое подключение по IPv4",450,480,16,sage);
 Txt("ВЫБОР АРМИИ",239,544,14,muted,true);
 for(int i=0;i<7;i++){int j=i;Key("",389+89*i,523,81,44,()=>army=j,army==i);Flag(i,412+89*i,533);}
 if(mode==0){
 Txt(destruction?"Очки начисляются за уничтоженные отряды по их стоимости.":"Очки начисляются за удержание шести нейтральных секторов.",242,609,17,white);
 Txt("Захваченные секторы увеличивают доход в обоих режимах.",242,649,16,muted);}
 if(mode==1){
 Txt("IPv4   "+local,243,602,16,white,true);Txt("Код матча    "+(link==null?"—":pin.ToString()),243,646,21,lime,true);}
 if(mode==2){
 Txt("Адрес IPv4",241,600,15,sage);Txt("Код матча",641,600,15,sage);
 Key(ip+(field==0?"│":""),240,621,370,50,()=>field=0,field==0,20);
 Key(code+(field==1?"│":""),641,621,246,50,()=>field=1,field==1,20);}
 Pane(1064,75,355,346,Color.FromArgb(219,36,16,23));
 Box(sage,1071,83,341,32);Txt(GameTitle.ToUpperInvariant(),1082,99,14,ink,true);
 Txt("Три переправы",1084,148,22,white,true);
 Txt("Карта   •   2 базы   /   6 секторов",1084,183,16,sage);
 Txt("01   Выберите страну и деку.",1084,237,15,white);
 Txt("02   Настройте условия матча.",1084,274,15,white);
 Txt("03   Нажмите «"+(mode==0?"Начать":mode==1?"Создать":"Войти")+"».",1084,311,15,white);
 Txt(mode==0?"Одиночная игра":"Общая сеть    /    TCP 38471",1084,377,16,lime,true);
 Pane(1064,436,355,296,glass);
 Txt("АРМИЯ    /    "+Game.names[army],1084,463,17,white,true);
 int[] active=decks.Current(army);
 Txt(active.Length+" карт     •     "+Card.Total(active)+" / 60 очков активации",1084,498,15,sage,true);
 for(int i=0;i<6;i++)g.DrawImage(scene.Icon(army,active[i]),1080+i%3*109,514+i/3*70,102,62);
 Key("Конструктор дек",1080,668,322,44,OpenDeck,false,17);
 if(link!=null){
 Txt(link.status,232,757,16,link.closed?red:sage,true);
 if(!link.closed){buttons.Clear();Key("Отменить",822,741,188,42,Reset,true);}}
 }
}
