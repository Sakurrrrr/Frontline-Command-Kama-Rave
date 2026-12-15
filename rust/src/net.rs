use crate::{data::valid, game::*};
use bincode::Options;
use serde::{Deserialize, Serialize};
use std::{
    io::{self, Read, Write},
    net::{IpAddr, TcpListener, TcpStream},
    sync::{
        mpsc::{self, Receiver, SyncSender, TryRecvError},
        Mutex,
    },
    time::Duration,
};
#[derive(Serialize, Deserialize)]
pub enum Message {
    Hello(u32, usize, Vec<usize>),
    Orders(Vec<Order>),
    Frame(Game),
}
pub struct Link {
    tx: SyncSender<Message>,
    rx: Mutex<Receiver<Result<Message, String>>>,
}
const PORT: u16 = 38471;
const PROTOCOL: u32 = 0x08000000;
fn packet(t: &mut TcpStream, m: &Message) -> io::Result<()> {
    let b = bincode::options()
        .serialize(m)
        .map_err(|_| io::ErrorKind::InvalidData)?;
    t.write_all(&(b.len() as u32).to_le_bytes())?;
    t.write_all(&b)
}
fn read(t: &mut TcpStream) -> io::Result<Message> {
    let mut n = [0; 4];
    t.read_exact(&mut n)?;
    let n = u32::from_le_bytes(n);
    if n > 1_048_576 {
        return Err(io::ErrorKind::InvalidData.into());
    }
    let mut b = vec![0; n as usize];
    t.read_exact(&mut b)?;
    bincode::options()
        .with_limit(1_048_576)
        .deserialize(&b)
        .map_err(|_| io::ErrorKind::InvalidData.into())
}
impl Link {
    pub fn start(
        host: bool,
        ip: String,
        pin: u32,
        army: usize,
        deck: Vec<usize>,
        houses: usize,
    ) -> Self {
        let (tx, out) = mpsc::sync_channel(4);
        let (input, rx) = mpsc::sync_channel(8);
        std::thread::spawn(move || {
            let work = || -> io::Result<()> {
                let mut t = if host {
                    let l = TcpListener::bind(("0.0.0.0", PORT))?;
                    l.set_nonblocking(true)?;
                    loop {
                        match l.accept() {
                            Ok((t, _)) => break t,
                            Err(e) if e.kind() == io::ErrorKind::WouldBlock => {}
                            Err(e) => return Err(e),
                        }
                        if matches!(out.try_recv(), Err(TryRecvError::Disconnected)) {
                            return Ok(());
                        }
                        std::thread::sleep(Duration::from_millis(50));
                    }
                } else {
                    let addr = ip
                        .parse::<IpAddr>()
                        .map_err(|_| io::ErrorKind::InvalidInput)?;
                    TcpStream::connect_timeout(&(addr, PORT).into(), Duration::from_secs(5))?
                };
                t.set_nonblocking(false)?;
                t.set_nodelay(true)?;
                t.set_read_timeout(Some(Duration::from_secs(10)))?;
                t.set_write_timeout(Some(Duration::from_secs(5)))?;
                if !host {
                    packet(&mut t, &Message::Hello(pin | PROTOCOL, army, deck.clone()))?;
                }
                let hello = read(&mut t)?;
                match &hello {
                    Message::Hello(p, a, d) if *p == (pin | PROTOCOL) && *a < 7 && valid(d) => {}
                    _ => return Err(io::Error::other("Проверьте карту, версию игры и код")),
                }
                if host {
                    packet(&mut t, &Message::Hello(pin | PROTOCOL, army, deck.clone()))?;
                }
                if input.send(Ok(hello)).is_err() {
                    return Ok(());
                }
                loop {
                    if host {
                        let Ok(m) = out.recv() else { break };
                        packet(&mut t, &m)?;
                    }
                    let m = read(&mut t)?;
                    match &m {
                        Message::Orders(o) if host && o.len() <= 4 * max_entities() => {}
                        Message::Frame(g)
                            if !host
                                && g.cues.len() <= crate::fx::LIMIT
                                && g.cues.iter().all(crate::fx::Cue::valid)
                                && g.units.len() <= max_entities()
                                && g.remaining.iter().all(|row| {
                                    row.len() == 49
                                        && row.iter().enumerate().all(|(n, &r)| r <= stock(n))
                                })
                                && g.armies.iter().all(|a| *a < 7)
                                && valid(&g.decks[1])
                                && g.owner.iter().all(|&x| (-1..=1).contains(&x))
                                && g.units.iter().all(|u| {
                                    u.side < 2
                                        && u.model < 336
                                        && (!u.included || u.k() == 5)
                                        && u.house.is_none_or(|j| j < houses)
                                        && u.yaw.is_finite()
                                        && u.swivel.is_finite()
                                        && u.bank.is_finite()
                                        && u.look.is_finite()
                                        && u.x.is_finite()
                                        && u.y.is_finite()
                                }) => {}
                        _ => return Err(io::ErrorKind::InvalidData.into()),
                    }
                    if input.send(Ok(m)).is_err() {
                        break;
                    }
                    if !host {
                        let Ok(m) = out.recv() else { break };
                        packet(&mut t, &m)?;
                    }
                }
                Ok(())
            };
            if let Err(e) = work() {
                let _ = input.send(Err(format!("Соединение прервано • {e}")));
            }
        });
        Self {
            tx,
            rx: Mutex::new(rx),
        }
    }
    pub fn recv(&self) -> Option<Result<Message, String>> {
        self.rx.lock().ok()?.try_recv().ok()
    }
    pub fn send(&self, m: Message) -> bool {
        self.tx.try_send(m).is_ok()
    }
}
