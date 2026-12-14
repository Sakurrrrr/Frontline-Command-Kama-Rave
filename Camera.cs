using System;
using System.Drawing;
using System.Linq;
using System.Windows.Forms;
using System.Collections.Generic;
partial class Battle{
 public Scene scene=new Scene();
 Bitmap miniMap; float zoomTarget;Point zoomPoint;
 HashSet<Keys> held=new HashSet<Keys>();
 bool orbit,pan,mini;
 void InitMap(){
 map=Terrain.Make(scene);miniMap=new Bitmap(map,radar.Size);scene.Texture(map);
 scene.Home(0);
  }
 bool Down(Keys k){return held.Contains(k);}
 void Camera(float dt){
 if(game==null||Overlay())return;
 if(zoomTarget>0){
 float next=scene.dist+(zoomTarget-scene.dist)*(1-(float)Math.Exp(-17*dt));
 if(Math.Abs(next-zoomTarget)<.25f){next=zoomTarget;zoomTarget=0;}
 ApplyZoom(zoomPoint,next);}
 float speed=dt*scene.dist*(Down(Keys.ShiftKey)?1.7f:.72f);
 scene.yaw+=dt*76*((Down(Keys.E)?1:0)-(Down(Keys.Q)?1:0));
 scene.pitch=Game.Limit(scene.pitch+dt*47*((Down(Keys.R)?1:0)-(Down(Keys.F)?1:0)),8,87);
 scene.Sync();
 scene.Move(speed*((Down(Keys.D)||Down(Keys.Right)?1:0)-(Down(Keys.A)||Down(Keys.Left)?1:0)),speed*((Down(Keys.S)||Down(Keys.Down)?1:0)-(Down(Keys.W)||Down(Keys.Up)?1:0)));
 }
 protected override void OnDeactivate(EventArgs e){base.OnDeactivate(e);held.Clear();pan=orbit=drag=mini=false;}
 protected override void OnKeyUp(KeyEventArgs e){held.Remove(e.KeyCode);}
 void CameraKey(KeyEventArgs e){
 if(!e.Control)held.Add(e.KeyCode);
 if(e.KeyCode==Keys.Home||e.KeyCode==Keys.C||e.KeyCode==Keys.Tab)zoomTarget=0;
 if(e.KeyCode==Keys.Home)scene.Home(side);
 if(e.KeyCode==Keys.Tab){scene.x=Game.Width/2+450;scene.y=Game.Height/2;scene.pitch=82;scene.dist=3050;scene.yaw=0;}
 if(e.KeyCode==Keys.C&&selected.Count>0){
 var list=game.units.Where(u=>selected.Contains(u.id)).ToList();
 if(list.Count>0){scene.x=list.Average(u=>u.x);scene.y=list.Average(u=>u.y);scene.dist=list.Any(t=>t.k>=6)?190:105;scene.pitch=20;}}
 scene.Sync();}
 protected override void OnMouseWheel(MouseEventArgs e){
 if(editing){zoom=Game.Limit(zoom+e.Delta/1200f,.6f,1.55f);Invalidate();return;}
 if(game==null||Overlay())return;
 zoomPoint=Coord(e);
 zoomTarget=Game.Limit((zoomTarget>0?zoomTarget:scene.dist)*(float)Math.Pow(.78,e.Delta/120.0),30,3400);
 ApplyZoom(zoomPoint,scene.dist+(zoomTarget-scene.dist)*.26f);}
 void ApplyZoom(Point m,float distance){
 var p=scene.Ground(m.X,m.Y);
 scene.dist=distance;
 scene.Sync();
 if(p.X>=0&&p.X<=Game.Width&&p.Y>=0&&p.Y<=Game.Height&&m.Y>0&&m.Y<810){
 var q=scene.Ground(m.X,m.Y);
 scene.x=Game.Limit(scene.x+p.X-q.X,0,Game.Width);scene.y=Game.Limit(scene.y+p.Y-q.Y,0,Game.Height);}
 scene.Sync();}
 Rectangle radar=new Rectangle(1156,17,266,133);
 void Jump(){scene.x=Game.Limit((mouse.X-radar.X)*(float)Game.Width/radar.Width,0,Game.Width);scene.y=Game.Limit((mouse.Y-radar.Y)*(float)Game.Height/radar.Height,0,Game.Height);scene.Sync();}
 protected override void OnMouseMove(MouseEventArgs e){
 Point old=mouse;mouse=Coord(e);if(editing&&spinning){previewAngle=((previewAngle+mouse.X-old.X)%360+360)%360;Invalidate();return;}if(game==null||Overlay())return;
 if(orbit){zoomTarget=0;scene.yaw-=(mouse.X-old.X)*.3f;scene.pitch=Game.Limit(scene.pitch+(mouse.Y-old.Y)*.23f,8,87);scene.Sync();}
 if(mini)Jump();
 if(pan)scene.Move((old.X-mouse.X)*scene.dist/850,(old.Y-mouse.Y)*scene.dist/670);}
 PointF Loc(Unit u){return scene.Project(u.x,u.y,5+u.Lift);}
 PointF Label(Unit u){var p=scene.Project(u.x,u.y,u.k==1?9:15+u.Lift);p.Y-=13;return p;}
 float Gap(Unit u,int x,int y){PointF a=Loc(u),b=Label(u);return Math.Min(Game.D(a.X-x,a.Y-y),Game.D(b.X-x,b.Y-y));}
 Unit Near(int s,int x,int y){return game.units.Where(t=>t.s==s&&game.Visible(side,t)&&Gap(t,x,y)<Math.Max(25,Math.Min(100,8200/scene.dist))).OrderBy(t=>Gap(t,x,y)).FirstOrDefault();}
 void Ring(float x,float y,float radius,Color color,float width,int n=64){
 using(var pen=new Pen(color,width)){
 PointF last=scene.Project(x+radius,y);
 for(int i=1;i<=n;i++){
 double a=i*Math.PI/32;var t=scene.Project(x+radius*(float)Math.Cos(a),y+radius*(float)Math.Sin(a));
 if(last.X!=-5000&&t.X!=-5000)g.DrawLine(pen,last,t);last=t;}
 }}
 int HoveredHouse(){
 if(scene.dist>950)return -1;
 float best=Game.Limit(6500/scene.dist,8,90);int found=-1;
 for(int i=0;i<Game.Houses.Count;i++){
 var h=Game.Houses[i];var p=scene.Project(h.X,h.Y,5);
 float d=Game.D(mouse.X-p.X,mouse.Y-p.Y);
 if(d<best){best=d;found=i;}}
 return found;}
 void World(){
 scene.marks=selected;var stage=g.Save();g.ResetTransform();g.ResetClip();
 g.CompositingMode=System.Drawing.Drawing2D.CompositingMode.SourceCopy;
 
 if(!drawingGpu)g.DrawImage(scene.Render(game,side),(int)ox,(int)oy,(int)Math.Ceiling(1440*scale),(int)Math.Ceiling(810*scale));g.Restore(stage);
 for(int j=0;j<8;j++)ZoneOverlay(j);Effects();
 if(!game.Deploy&&selected.Count==1&&game.units.Any(t=>t.k==1&&selected.Contains(t.id))){
 int i=HoveredHouse();if(i>=0){var h=Game.Houses[i];Ring(h.X,h.Y,10,lime,2);
 var pt=scene.Project(h.X,h.Y,12);Box(ink,pt.X-67,pt.Y-28,134,22);Txt("ПКМ • В дом",pt.X,pt.Y-17,13,sage,true,true);}}
 foreach(var u in game.units.Where(v=>game.Visible(side,v))){
 PointF p=Loc(u),l=Label(u);bool sel=selected.Contains(u.id);Color c=Team(u.s);
 if(sel){
 
 if(!game.Deploy&&selected.Count==1&&scene.dist>180)Ring(u.x,u.y,u.Reach,Color.FromArgb(126,lime),1);
 if(u.D(u.a,u.b)>5){
 PointF q=scene.Project(u.a,u.b);if(q.X!=-5000&&p.X!=-5000)Line(lime,p.X,p.Y,q.X,q.Y,2);Ring(u.a,u.b,5,lime,2);}
 }
 if(u.flash>0){
 Unit v=game.units.Find(t=>t.id==u.hit&&game.Visible(side,t));if(v!=null){
 var q=Loc(v);if(q.X!=-5000&&p.X!=-5000){Line(u.k==4?lime:Color.Gold,p.X,p.Y,q.X,q.Y,2);Box(white,q.X-3,q.Y-3,6,6);}}}
 if(l.X< -80||l.X>1520||l.Y>818||l.Y<0||Down(Keys.H))continue;
 float w=scene.dist<290?Math.Max(124,9*u.card.name.Length):44;
 if(u.Command||u.house>=0||u.Bus&&game.Passenger(u)!=null){
 Box(ink,l.X-43,l.Y-28,86,17);Txt(u.Command?"★ ШТАБ":u.house>=0?"ГАРНИЗОН":"ПЕХОТА",l.X,l.Y-20,11,Color.Gold,true,true);}
 else if(u.s==side&&Game.InTrees(u)){Box(Color.FromArgb(224,34,65,28),l.X-w/2,l.Y-27,w,16);Txt("ЛЕС",l.X,l.Y-19,11,Color.LightGreen,true,true);}
 Box(sel?lime:ink,l.X-w/2,l.Y-10,w,19);
 Txt(u.Command?"КШМ":w>50?u.card.name:new[]{"РЗВ","ПЕХ","БРН","ПДР","РЕМ","ТРН","ВЕР","АВИ"}[u.k],l.X,l.Y,13,sel?ink:c,true,true);
 Box(ink,l.X-w/2,l.Y+9,w,4);Box(c,l.X-w/2,l.Y+9,w*u.h/u.max,3);}
 }
}








