using System;
using System.IO;
using System.Linq;
using System.Drawing;
using System.Collections.Generic;

partial class Card {
 public string name;
 public int id,kind,cost,points,hp,speed,range,power,vision;
 public float delay;
 public static readonly string[] roles={"Разведка","Пехота","Бронегруппа","Поддержка","Ремонт","Транспорт","Вертолёты","Авиация"};
 static Card[,] all=new Card[7,Count];
 static Card(){
 int[] baseCost={40,55,95,85,60,55,90,110},health={65,115,180,75,85,105,73,61},pace={82,44,39,32,48,68,93,135},reach={100,115,146,224,112,92,139,155},impact={7,11,21,19,10,7,13,16};
 float[] period={.7f,.87f,1.3f,1.8f,1.1f,.95f,1.25f,1.5f};
 for(int a=0;a<7;a++){
 var words=Names(a);
 for(int i=0;i<Count;i++){
 int k=Kind(i),t=i%3-1,variant=i/24;
 // Each card trades attributes at equal draft cost.
 int v=(a*3+i*5+k*2)%7-3;
 int w=(a*5+i*2+k)%7-3;
 all[a,i]=new Card{id=i,name=words[i],kind=k,points=t+2,cost=baseCost[k]+t*15+variant*5,
 hp=health[k]+t*17+v*3-variant*9,speed=pace[k]-t*5-v*2+variant*9,
 range=reach[k]+t*9+w*3-variant*5,power=impact[k]+t*2,delay=period[k]*(1+w*.023f-variant*.075f),vision=k==0?365+t*35:k>=6?285:245};
 all[a,i].Equip(v,w);}Captions(a);}}
 public static Card Get(int a,int index){return all[a,index];}
 public static int[] Preset(int n){return (int[])(new[]{new[]{1,4,7,10,3,13},new[]{24,2,4,15,20,12},new[]{0,27,5,31,21,37}}[n]).Clone();}
 public static bool Valid(int[] d){return d!=null&&d.Length>=6&&d.Length<=40&&d.All(i=>i>=0&&i<Count)&&d.Distinct().Count()==d.Length&&d.Any(i=>Kind(i)<6)&&Total(d)<=60;}
 public static int Total(int[] d){return d.Sum(i=>i%3+1);}
 public static int[] Read(BinaryReader r){int len=r.ReadByte();if(len<6||len>40)throw new IOException();int[] d=new int[len];for(int i=0;i<len;i++)d[i]=r.ReadByte();if(!Valid(d))throw new IOException();return d;}
 public static void Write(BinaryWriter w,int[] d){if(!Valid(d))throw new IOException();w.Write((byte)d.Length);foreach(int i in d)w.Write((byte)i);}
}
class DeckStore{
 public int[][][] data=new int[7][][];
 public int[] active=new int[7];
 public int[] Current(int army){return data[army][active[army]];}
 string path;
 public DeckStore(string file=null){
 path=file??Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"FrontlineCommand","decks.txt");
 for(int i=0;i<7;i++)data[i]=new[]{Card.Preset(0),Card.Preset(1),Card.Preset(2)};
 try{if(File.Exists(path))foreach(string line in File.ReadAllLines(path)){
 var parts=line.Split(' ');if(parts.Length<9||parts.Length>43)continue;
 int[] p=new int[parts.Length];bool ok=true;for(int j=0;j<p.Length;j++)if(!int.TryParse(parts[j],out p[j]))ok=false;
 if(!ok||p[0]<0||p[0]>6||p[1]<0||p[1]>2)continue;
 int[] d=p.Skip(3).ToArray();if(!Card.Valid(d))continue;
 data[p[0]][p[1]]=d;if(p[2]==1)active[p[0]]=p[1];
 }}catch(IOException){}catch(UnauthorizedAccessException){}
 }
 public bool Save(int a,int slot,int[] d){
 if(!Card.Valid(d))return false;
 var lines=new List<string>();
 for(int i=0;i<7;i++)for(int j=0;j<3;j++)
 lines.Add(i+" "+j+" "+((i==a?slot:active[i])==j?1:0)+" "+string.Join(" ",i==a&&j==slot?d:data[i][j]));
 try{
 Directory.CreateDirectory(Path.GetDirectoryName(path));string tmp=path+".new";
 File.WriteAllLines(tmp,lines);if(File.Exists(path))File.Replace(tmp,path,null);else File.Move(tmp,path);
 }catch(IOException){return false;}catch(UnauthorizedAccessException){return false;}
 data[a][slot]=(int[])d.Clone();active[a]=slot;return true;
 }
}
partial class Battle{
 public DeckStore decks=new DeckStore();
 bool editing;int category,slot,inspect;int[][] drafts;string warning="";
 int[][][] working;int[] workingSlot;
 void SwitchArmy(int next){
 if(army==next)return;
 working[army]=drafts;workingSlot[army]=slot;army=next;slot=workingSlot[army];
 drafts=working[army]??decks.data[army].Select(d=>(int[])d.Clone()).ToArray();
 warning="";comparison=-1;filterText="";page=tray=0;searching=false;buttons.Clear();}
 void OpenDeck(){
 working=new int[7][][];workingSlot=(int[])decks.active.Clone();
 matrix=false;editing=true;warning="";slot=decks.active[army];filterText="";searching=false;page=0;hidden=false;comparison=-1;category=2;
 drafts=decks.data[army].Select(d=>(int[])d.Clone()).ToArray();inspect=7;buttons.Clear();}
 void SaveDeck(){
 if(!Card.Valid(drafts[slot])){warning="Нужно от 6 до 40 карт, хотя бы одна наземная и до 60 очков.";return;}
 if(!decks.Save(army,slot,drafts[slot])){warning="Не удалось записать файл дек.";return;}
 editing=false;buttons.Clear();}
}




