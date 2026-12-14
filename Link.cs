using System;
using System.Net;
using System.Net.Sockets;
using System.IO;
using System.Threading;
using System.Collections.Concurrent;
class Link:IDisposable {
 public const int Port=38471;
 public volatile string status="Подключение…";
 public volatile bool ready,closed;
 public volatile Game latest;
 public byte[] frame;
 public int other;public int[] mine=Card.Preset(0),remote;
 public ConcurrentQueue<int[]> commands=new ConcurrentQueue<int[]>();
 TcpClient peer;TcpListener listener;
 public void Start(bool host,string ip,int army,int pin,bool test=false){
 var t=new Thread(()=>Run(host,ip,army,pin,test));t.IsBackground=true;t.Start();
 }
 void Run(bool host,string ip,int army,int pin,bool test=false){
 try{
 if(host){
 listener=new TcpListener(test?IPAddress.Loopback:IPAddress.Any,Port);listener.Start(1);
 status="Ожидание второго игрока…";
 while(!closed&&!listener.Pending())Thread.Sleep(40);
 if(closed)return;
 peer=listener.AcceptTcpClient();listener.Stop();
 }else{
 peer=new TcpClient();IPAddress addr=IPAddress.Parse(ip);
 if(addr.AddressFamily!=AddressFamily.InterNetwork)throw new FormatException();
 var ar=peer.BeginConnect(addr,Port,null,null);
 if(!ar.AsyncWaitHandle.WaitOne(6500))throw new IOException();
 peer.EndConnect(ar);
 }
 if(closed)return;
 peer.NoDelay=true;peer.ReceiveTimeout=6000;peer.SendTimeout=4000;
 var stream=peer.GetStream();var r=new BinaryReader(stream);var w=new BinaryWriter(stream);
 if(host){
 if(r.ReadInt32()!=0x46524338||r.ReadInt32()!=pin){w.Write(-1);status="Неверный код матча";return;}
 other=r.ReadInt32();remote=Card.Read(r);if(other<0||other>6)throw new IOException();
 w.Write(army);
 }else{
 w.Write(0x46524338);w.Write(pin);w.Write(army);Card.Write(w,mine);other=r.ReadInt32();
 if(other<0||other>6){status="Неверный код матча";return;}
 }
 ready=true;status="Соединение установлено";
 while(!closed){
 if(host){
 var data=Interlocked.Exchange(ref frame,null);
 if(data==null){Thread.Sleep(5);continue;}
 w.Write(data);
 int count=r.ReadInt32();if(count<0||count>64||commands.Count>256)throw new IOException();
 for(int i=0;i<count;i++)commands.Enqueue(new[]{r.ReadInt32(),r.ReadInt32(),r.ReadInt32(),r.ReadInt32()});
 }else{
 latest=Game.Unpack(r);
 int count=Math.Min(commands.Count,64);
 using(var buf=new MemoryStream())using(var bw=new BinaryWriter(buf)){
 bw.Write(count);int[] cmd;
 for(int i=0;i<count;i++){if(!commands.TryDequeue(out cmd))throw new IOException();foreach(int n in cmd)bw.Write(n);}
 w.Write(buf.ToArray());}
 }
 }
 }catch(FormatException){status="Проверьте адрес IPv4";}
 catch(Exception){status=ready?"Связь с игроком потеряна":"Нет подключения. Проверьте IP и порт";}
 finally{Dispose();}
 }
 public void Dispose(){closed=true;try{if(listener!=null)listener.Stop();if(peer!=null)peer.Close();}catch{}}
}







