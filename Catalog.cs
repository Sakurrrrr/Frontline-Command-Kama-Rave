using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Linq;
using System.Collections.Generic;
using System.Windows.Forms;
partial class Scene{
 Bitmap display;int displayKey=-1;
 public Bitmap Exhibit(int army,int id,int angle){
 int key=army*100000+id*1000+angle;if(key==displayKey)return display;
 if(display!=null)display.Dispose();
 int w=W,b=H;float s=S,xx=x,yy=y,p=pitch,d=dist,rot=yaw;
 try{
 W=864;H=512;S=1.96f;x=y=0;yaw=angle-39;pitch=19;dist=100;Sync();h=6;
 Array.Clear(depth,0,W*H);Array.Clear(pixels,0,W*H);
 int kind=Card.Kind(id);dist=kind>=6?92:80;for(int pass=0;pass<2;pass++){cast=pass==0;
 if(kind==1){
 dist=102;h=5;
 Model(UnitModel(0,army,army==2?Card.Index(0,id%3+3*(id/24)):Card.Index(5,id%3+3*(id/24)),0),0,-9,0,20,1,0,0,true);
 for(int j=-2;j<=2;j++){
 float a=j*6,c=7+Math.Abs(j)*1.5f;
 float pose=55+j*6;Model(UnitModel(0,army,id,0),a,c,0,pose,1.3f,0,0,true);
 for(int leg=-1;leg<=1;leg+=2)Model(legs[army],a-leg*.57f*Sin(pose*rad),c+leg*.57f*Cos(pose*rad),0,pose,1.3f,0,0,true,.26f*leg*Cos(j),.25f*leg);}
 }else{
 Model(UnitModel(0,army,id,0),-1,0,0,0,1,0,0,true);
 if(kind==6)Model(Rotor(),-1.5f,0,RotorHeight(id),21);}
 if(cast)GroundShade();}Details();
 display=new Bitmap(W,H,System.Drawing.Imaging.PixelFormat.Format32bppArgb);
 var bits=display.LockBits(new Rectangle(0,0,W,H),System.Drawing.Imaging.ImageLockMode.WriteOnly,display.PixelFormat);
 System.Runtime.InteropServices.Marshal.Copy(pixels,0,bits.Scan0,W*H);display.UnlockBits(bits);displayKey=key;return display;
 }finally{cast=false;W=w;H=b;S=s;x=xx;y=yy;pitch=p;dist=d;yaw=rot;Sync();}
 }
}
partial class Battle{
 static int[] tabs={4,1,3,2,0,5,6,7};
 int previewAngle,page,comparison=-1;float zoom=1;
 bool hidden,searching,spinning;string filterText="";
 Bitmap hangar=LoadHangar();
 static Bitmap LoadHangar(){
 using(var stream=typeof(Battle).Assembly.GetManifestResourceStream("hangar.png"))
 using(var bmp=new Bitmap(stream))return new Bitmap(bmp,1440,810);}
 static string[] titles={"Sakur edition","Резерв","Мобильная группа"};
 Color pine=Color.FromArgb(224,19,44,28);
 List<Tuple<Rectangle,int>> tiles=new List<Tuple<Rectangle,int>>();
 void ChangeCard(int id){
 var d=drafts[slot].ToList();warning="";
 if(d.Contains(id))d.Remove(id);
 else if(d.Count>=40||Card.Total(d.ToArray())+id%3+1>60){warning="Не хватает очков или мест в деке.";return;}
 else d.Add(id);
 drafts[slot]=d.ToArray();inspect=id;}
 void MiniCard(int id,int x,int y,int w,int h,bool top){
 var card=Card.Get(army,id);bool included=drafts[slot].Contains(id);
 var r=new Rectangle(x,y,w,h);
 tiles.Add(Tuple.Create(r,id));
 int band=card.transport==null?18:28;
 bool on=inspect==id||r.Contains(mouse);
 Box(on?white:included?lime:stroke,x,y,w,h);
 g.DrawImage(hangar,new Rectangle(x+1,y+1,w-2,h-band-1),new Rectangle(280+id%5*96,254,462,290),GraphicsUnit.Pixel);
 Box(Color.FromArgb(59,16,30,18),x+1,y+1,w-2,h-band-1);
 var crop=g.Save();g.SetClip(new Rectangle(x+1,y+1,w-2,h-band-1),CombineMode.Intersect);
 float ww=Math.Min(w*1.34f,(h-band)*(card.kind==1?3.11f:3.58f));
 g.DrawImage(scene.Icon(army,id),x+(w-ww)*.5f,y+(h-band-ww*.6f)*.5f-1,ww,ww*.6f);g.Restore(crop);
 var state=g.Save();g.TranslateTransform(x+3,y+3);g.ScaleTransform(.47f,.47f);Flag(army,0,0);g.Restore(state);
 Box(Color.FromArgb(172,16,19,17),x+w-34,y+1,33,16);Txt(card.cost.ToString(),x+w-17,y+9,13,Color.FromArgb(255,176,69),true,true);
 Box(Color.FromArgb(198,32,46,19),x+3,y+h-band-16,23,15);
 Txt(card.points.ToString(),x+14,y+h-band-9,11,sage,true,true);
 Strip(card,x,y,w,h,on);
 if(included){Box(lime,x+1,y+1,3,h-2);Box(lime,x+1,y+h-3,w-2,2);}
 if(top&&r.Contains(mouse)){Box(ink,x+1,y+h-20,w-2,19);Txt("− УДАЛИТЬ",x+w/2,y+h-11,11,white,true,true);}
 buttons.Add(Tuple.Create(r,(Action)(()=>{if(top)ChangeCard(id);else {inspect=id;searching=false;warning="";if(matrix){matrix=false;category=card.kind;page=0;filterText="";}}})));}
 void Stats(Card c){
 Pane(1100,203,325,535,Color.FromArgb(230,19,32,26));
 Flag(army,1112,216);Txt(c.cost.ToString(),1159,227,19,Color.Gold,true);
 Txt(c.name,1211,227,c.name.Length>12?14:18,white,true);
 Txt(Card.roles[c.kind].ToUpper()+(c.transport==null?"":"   /   "+c.transport),1114,264,14,sage,true);
 Txt(c.points+" ОА",1351,264,16,white,true);
 Key(comparison<0?"Закрепить для сравнения":"Сравнение   /   "+Card.Get(army,comparison).name+"    ×",1113,288,298,32,()=>comparison=comparison<0?inspect:-1);
 var refCard=comparison<0?c:Card.Get(army,comparison);
 string[] labels={"ПРОЧНОСТЬ","СКОРОСТЬ","ОБЗОР","РАДИУС",c.kind==4?"РЕМОНТ":"СИЛА","ИНТЕРВАЛ","БРОНЯ, %"};
 Func<Card,float[]> vals=t=>new float[]{t.hp,t.speed,t.vision,t.range,t.power,t.delay,t.armor};
 float[] v=vals(c),refV=vals(refCard),max={210,160,400,250,30,2,50};
 for(int i=0;i<7;i++){
 int y=343+39*i;Txt(labels[i],1115,y,13,sage,true);
 if(comparison>=0)Txt(refV[i].ToString("0.##"),1298,y,14,muted,true);
 Txt(v[i].ToString("0.##"),1364,y,14,white,true);
 Box(ink,1115,y+13,290,7);Box(i%2==0?blue:sage,1115,y+13,290*v[i]/max[i],7);
 if(comparison>=0)Box(Color.Gold,1115+290*refV[i]/max[i],y+10,2,13);}
 Txt(Card.brief[c.kind],1113,620,12,white);
 Key(drafts[slot].Contains(inspect)?"Удалить из деки":"Добавить в деку  +"+c.points,1114,649,296,42,()=>ChangeCard(inspect),true,16);
 Txt("ПКМ по карте   /   Добавить или убрать",1114,711,13,sage);
 }
 void Editor(){
 hud.Clear();tiles.Clear();g.DrawImage(hangar,0,0,1440,810);
 if(matrix){MatrixView();return;}Box(Color.FromArgb(42,4,19,12),0,0,1440,810);
 float w=762*zoom,h=w*512/864,cx=hidden?720:756,cy=443;

 var state=g.Save();g.InterpolationMode=InterpolationMode.Bilinear;
 g.DrawImage(scene.Exhibit(army,inspect,previewAngle),cx-w/2,cy-h/2,w,h);g.Restore(state);
 Key(hidden?"Показать сетку":"Скрыть сетку",1120,760,148,34,()=>hidden=!hidden);
 Key("Назад",1276,760,148,34,()=>editing=false);
 Key("‹",605,750,48,42,()=>previewAngle=(previewAngle+345)%360,false,23);
 Key("›",952,750,48,42,()=>previewAngle=(previewAngle+15)%360,false,23);
 Pane(657,750,291,42,glass);Txt("ЛКМ   Вращать     Колесо   Масштаб",802,771,14,white,true,true);
 if(hidden)return;Key("ТАБЛИЦА",1023,12,148,32,()=>{matrix=true;searching=false;warning="";},false,15);
 int[] d=drafts[slot];
 Pane(14,12,994,32,glass);Txt("ГОСУДАРСТВА",23,28,12,sage,true);
 for(int i=0;i<7;i++){int j=i;Key("",150+i*64,13,60,30,()=>{SwitchArmy(j);},i==army);Flag(i,162+i*64,16);}
 for(int j=0;j<3;j++){int n=j;Key("Дека 0"+(j+1),678+j*110,13,106,30,()=>{slot=n;page=0;warning="";},j==slot);}
 Pane(14,49,994,31,glass);Txt("КАТЕГОРИИ",23,64,12,sage,true);
 Key("ВСЕ",150,49,75,31,()=>{category=-1;page=0;filterText="";},category<0);
 for(int i=0;i<8;i++){int k=tabs[i];Key("["+d.Count(n=>Card.Kind(n)==k)+"]   "+abbr[k],230+i*97,49,93,31,()=>{category=k;page=0;inspect=Card.Index(k,0);filterText="";},category==k);}
 Box(pine,14,86,994,35);
 Txt("ВОЙСКА   "+d.Length+" / 40",26,103,16,lime,true);
 Txt(titles[slot],502,103,21,white,true,true);
 Txt("ОЧКИ АКТИВАЦИИ   "+Card.Total(d)+" / 60",769,103,16,white,true);
 var chosen=d.Where(i=>category<0||Card.Kind(i)==category).ToArray();
 if(tray*8>=chosen.Length)tray=0;
 Pane(14,124,994,86,glass);Key("‹",18,129,36,74,()=>tray=(tray+Math.Max(1,(chosen.Length+7)/8)-1)%Math.Max(1,(chosen.Length+7)/8));
 for(int i=0;i<8;i++){int x=61+i*112;Box(Color.FromArgb(96,107,117,82),x,128,107,77);if(tray*8+i<chosen.Length)MiniCard(chosen[tray*8+i],x,128,107,77,true);}
 Key("›",961,129,42,74,()=>tray=(tray+1)%Math.Max(1,(chosen.Length+7)/8));
 Key("Поиск    "+filterText+(searching?"│":""),14,218,285,32,()=>searching=true,searching);
 Key("×",304,218,43,32,()=>{searching=false;filterText="";page=0;});
 var ids=Enumerable.Range(0,Card.Count).Where(i=>(category<0||Card.Kind(i)==category)&&Card.Get(army,i).Matches(filterText)).ToArray();
 int pages=Math.Max(1,(ids.Length+19)/20);page=Math.Min(page,pages-1);
 Key("‹",351,218,36,32,()=>page=(page+pages-1)%pages);
 Key((page+1)+" / "+pages,390,218,56,32,()=>page=0);
 Key("›",450,218,36,32,()=>page=(page+1)%pages);
 for(int i=0;i<20&&page*20+i<ids.Length;i++)MiniCard(ids[page*20+i],14+i%4*119,259+i/4*94,114,89,false);
 if(ids.Length==0){Pane(14,260,329,46,glass);Txt("Нет совпадений",27,283,15,white,true);}
 Stats(Card.Get(army,inspect));
 Key("Сохранить и выбрать",14,751,236,43,SaveDeck,true,17);
 Key("Сбросить",256,751,121,43,()=>{drafts[slot]=Card.Preset(slot);warning="";});
 if(warning!=""){Pane(20,696,553,42,ink);Txt(warning,31,717,15,red,true);}
 }
 int tray;
}






partial class Battle{
 bool matrix;
 void Caption(string label,float x,float y,float width,float height,Color color){
 var st=g.Save();
 float size=height>=17?14:12;
 int key=(int)(size*10)+10000;
 Font font;
 if(!fonts.TryGetValue(key,out font))fonts[key]=font=new Font("Segoe UI",size,FontStyle.Bold,GraphicsUnit.Pixel);
 float actual=g.MeasureString(label,font).Width;
 g.TranslateTransform(x,y);g.ScaleTransform(Math.Min(.96f,(width-4)/actual),1);
 Txt(label,0,0,size,color,true,true);g.Restore(st);}
 void Strip(Card c,int x,int y,int w,int h,bool focus){
 Color bg=focus?Color.FromArgb(239,240,226):Color.FromArgb(238,44,49,47);
 Color fg=focus?ink:Color.FromArgb(226,228,220);
 int band=c.transport==null?18:28;
 Box(bg,x+1,y+h-band,w-2,band-1);
 if(c.transport==null)Caption(c.name,x+w*.5f,y+h-10,w,18,fg);
 else{Caption(c.name,x+w*.5f,y+h-21,w,14,fg);
 Box(Color.FromArgb(82,138,150,129),x+2,y+h-15,w-4,1);
 Caption(c.transport,x+w*.5f,y+h-8,w,14,fg);}}
 void MatrixView(){
 Box(Color.FromArgb(95,5,14,6),0,0,1440,810);
 Pane(51,10,1338,43,pine);
 for(int i=0;i<7;i++){int j=i;Key("",61+i*52,15,49,33,()=>{SwitchArmy(j);},army==j);Flag(i,67+i*52,19);}
 Txt(titles[slot],719,31,23,white,true,true);
 int[] d=drafts[slot];Txt("СОСТАВ   "+d.Length+" / 40     ОА   "+Card.Total(d)+" / 60",950,31,15,sage,true);
 Key("В АНГАР",1231,15,148,32,()=>{matrix=false;category=Card.Kind(inspect);page=0;filterText="";});
 string[] groups={"РАЗВЕДКА","ПЕХОТА","ТАНКИ","ПОДДЕРЖКА","СНАБЖЕНИЕ","ТРАНСПОРТ","ВЕРТОЛЁТЫ","САМОЛЁТЫ"};
 for(int i=0;i<8;i++){
 int k=tabs[i],y=58+85*i;
 int count=d.Count(a=>Card.Kind(a)==k);
 Box(Color.FromArgb(198,24,36,19),51,y,1338,80);
 Box(Color.FromArgb(151,99,117,60),51,y+77,1338,4);
 Box(Color.FromArgb(194,47,63,34),51,y,208,76);
 Txt(groups[k],64,y+17,15,sage,true);
 Txt("В ДЕКЕ   "+count+" / 6",64,y+48,21,Color.FromArgb(157,236,117),true);
 for(int j=0;j<6;j++){
 int id=Card.Index(k,j),x=274+j*186;
 MiniCard(id,x,y+1,174,75,false);
 }}
 Key("Сохранить и выбрать",51,751,236,43,SaveDeck,true,17);
 Txt(warning==""?"ЛКМ   Осмотр в ангаре      •      ПКМ   Добавить или убрать из деки":warning,313,773,16,warning==""?white:red,true);
 Key("Назад",1231,751,158,43,()=>{matrix=false;editing=false;});}
}




