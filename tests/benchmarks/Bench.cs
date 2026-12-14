using System;
using System.Diagnostics;
class Bench{
 static void Main(){
 using(var scene=new Scene())using(var map=Terrain.Make(scene)){
 scene.Texture(map);var game=new Game(0,3);
 for(int n=0;n<3;n++)for(int s=0;s<2;s++)for(int k=0;k<5;k++){game.cash[s]=500;game.Order(s,k,0,0,n);}
 for(int i=0;i<100;i++)game.Step(.05f,false);
 scene.x=320;scene.y=360;scene.pitch=48;scene.dist=620;
 for(int q=2;q>=0;q--){scene.Detail(q);scene.yaw=0; Console.WriteLine("Quality "+q);for(int k=0;k<2;k++){
 scene.Render(game,0);var sw=Stopwatch.StartNew();
 for(int i=0;i<45;i++){if(k==1)scene.yaw+=3;game.Step(.05f,false);scene.Render(game,0);}
 Console.WriteLine((k==0?"Static ":"Moving ")+sw.ElapsedMilliseconds/45.0);
 }}}}}

