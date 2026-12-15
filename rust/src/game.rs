use crate::data::*;
use serde::{Deserialize, Serialize};
#[derive(Clone, Serialize, Deserialize, Debug)]
pub enum Order {
    Buy(usize, usize),
    Ready,
    Move(u32, f32, f32),
    Stop(u32),
    Focus(u32, u32),
    Enter(u32, usize),
    Load(u32, u32),
    Unload(u32),
    Toggle(u32, usize),
}
use Order::*;
#[derive(Clone, Serialize, Deserialize)]
pub struct Unit {
    pub id: u32,
    pub side: usize,
    pub model: usize,
    pub cmd: bool,
    pub included: bool,
    pub x: f32,
    pub y: f32,
    pub a: f32,
    pub b: f32,
    pub yaw: f32,
    pub bank: f32,
    pub swivel: f32,
    pub moving: bool,
    pub look: f32,
    pub hp: f32,
    pub passenger: u32,
    pub board: u32,
    pub house: Option<usize>,
    pub enter: Option<usize>,
    pub focus: u32,
    pub off: u8,
    pub cool: [f32; 3],
}
impl Unit {
    pub fn k(&self) -> usize {
        self.model % 24 / 3
    }
    pub fn bus(&self) -> bool {
        self.k() == 5 && !self.cmd
    }
    pub fn lift(&self) -> f32 {
        match self.k() {
            6 => 28.,
            7 => 46.,
            _ => 0.,
        }
    }
    pub fn dist(&self, x: f32, y: f32) -> f32 {
        (self.x - x).hypot(self.y - y)
    }
    pub fn card<'a>(&self, d: &'a Data) -> &'a Card {
        &d.cards[if self.cmd { 336 } else { self.model }]
    }
    pub fn name<'a>(&self, d: &'a Data) -> &'a str {
        if self.included {
            &d.cards[self.model - 12].transport
        } else {
            &self.card(d).name
        }
    }
    pub fn stop(&mut self) {
        self.moving = false;
        self.a = self.x;
        self.b = self.y;
        self.board = 0;
        self.enter = None;
        self.focus = 0;
    }
}
#[derive(Clone, Serialize, Deserialize)]
pub struct Game {
    pub armies: [usize; 2],
    pub decks: [Vec<usize>; 2],
    pub units: Vec<Unit>,
    pub ready: [bool; 2],
    pub cash: [f32; 2],
    pub scores: [f32; 2],
    pub owner: [i8; 12],
    pub cap: [f32; 12],
    pub goal: f32,
    pub time: f32,
    pub elimination: bool,
    pub winner: Option<usize>,
    pub cues: Vec<crate::fx::Cue>,
    pub remaining: [Vec<u8>; 2],
    seq: u32,
    think: f32,
    turn: usize,
}
fn angle(v: f32) -> f32 {
    v.sin().atan2(v.cos())
}
pub fn value(i: usize) -> f32 {
    if i == 2 || i == 3 {
        3.
    } else {
        2.
    }
}
pub fn polygon(d: &Data, i: usize) -> [(f32, f32); 6] {
    let (x, y, _) = d.points[i];
    let (r, h) = if i < 6 { (410., 385.) } else { (200., 234.) };
    let j = if i % 2 == 0 { 22. } else { -22. };
    [
        (x - r, y - h + 36.),
        (x - 65. + j, y - h),
        (x + r - 12., y - h + 13.),
        (x + r, y + h - 44.),
        (x + 71., y + h),
        (x - r + 12., y + h - 10.),
    ]
}
pub fn inside(d: &Data, i: usize, x: f32, y: f32) -> bool {
    let p = polygon(d, i);
    (0..6).all(|j| {
        let (a, b) = p[j];
        let (c, d) = p[(j + 1) % 6];
        (c - a) * (y - b) >= (d - b) * (x - a)
    })
}
// Stock is indexed by the deck card, including a separate command card.
pub fn stock(n: usize) -> u8 {
    if n == 48 {
        return 8;
    }
    if n > 48 {
        return 0;
    }
    let base = [12, 16, 10, 8, 10, 16, 8, 6][n % 24 / 3];
    base - (n % 3 + n / 24) as u8
}
pub fn max_entities() -> usize {
    2 * (0..=48)
        .map(|n| stock(n) as usize * (1 + usize::from(n % 24 / 3 == 1)))
        .sum::<usize>()
}
impl Game {
    pub fn new(
        d: &Data,
        armies: [usize; 2],
        decks: [Vec<usize>; 2],
        cash: f32,
        goal: f32,
        time: f32,
        elimination: bool,
    ) -> Self {
        let mut g = Self {
            armies,
            decks,
            units: vec![],
            ready: [false; 2],
            cash: [cash; 2],
            scores: [0.; 2],
            owner: [-1; 12],
            cap: [0.; 12],
            goal,
            time,
            elimination,
            winner: None,
            cues: Vec::new(),
            remaining: std::array::from_fn(|_| (0..=48).map(stock).collect()),
            seq: 0,
            think: 0.,
            turn: 0,
        };
        for s in 0..2 {
            for j in 0..6 {
                g.spawn(d, s, g.decks[s][j], j / 2);
            }
            g.spawn(d, s, 48, 1);
        }
        g
    }
    pub fn count(&self, s: usize) -> usize {
        self.units.iter().filter(|u| u.side == s).count()
    }
    pub fn deploy(&self) -> bool {
        !self.ready[0] || !self.ready[1]
    }
    pub fn income(&self, s: usize) -> f32 {
        3. + (0..6)
            .filter(|&j| self.owner[j] == s as i8)
            .map(value)
            .sum::<f32>()
    }
    pub fn can_buy(&self, s: usize, n: usize, l: usize) -> bool {
        s < 2 && self.remaining[s].get(n).is_some_and(|&r| r > 0) && self.lane_open(s, n, l)
    }
    pub fn lane_open(&self, s: usize, n: usize, l: usize) -> bool {
        if l >= 6 {
            return false;
        }
        if self.deploy() {
            return l / 3 == s;
        }
        self.owner[6 + l] == s as i8
            || (n == 48
                && !self.units.iter().any(|u| u.side == s && u.cmd)
                && !self.owner[6..].contains(&(s as i8))
                && l / 3 == s)
    }
    fn spawn(&mut self, d: &Data, s: usize, n: usize, l: usize) {
        if self.remaining[s][n] == 0 {
            return;
        }
        self.remaining[s][n] -= 1;
        let field = !self.deploy() && self.owner[6 + l] == s as i8;
        let base = if field {
            d.points[6 + l].0 - 81.
        } else if s == 0 {
            60.
        } else {
            d.width - 222.
        };
        let lane = d.points[6 + if field { l } else { s * 3 + l % 3 }].1;
        let mut x = base;
        let mut y = lane;
        // Fill loose rows first, then use a denser grid for large reserves.
        let mut fallback = None;
        let mut found = false;
        for i in 0..28 + 9 * 17 {
            let spacing = if i < 28 { 40. } else { 17. };
            if i < 28 {
                x = base + (if !field && s == 1 { 3 - i % 4 } else { i % 4 }) as f32 * 54.;
                y = lane + [0., -50., 50., -100., 100., 150., -150.][i / 4];
            } else {
                let j = i - 28;
                x = base + (j % 9) as f32 * 20.;
                y = lane + ((j / 9) as f32 - 8.) * 19.;
            }
            let occupied = self.units.iter().any(|u| {
                u.passenger == 0 && (u.x - x).abs() < spacing && (u.y - y).abs() < spacing
            });
            if occupied && fallback.is_some() {
                continue;
            }
            if (field && d.map == 0 && built_up(x, y))
                || (d.map != 0
                    && (d.surface[d.index(x, y)] == 6
                        || d.homes
                            .iter()
                            .any(|&(a, b, ..)| (x - a).abs() < 17. && (y - b).abs() < 14.)))
            {
                continue;
            }
            if occupied {
                fallback = Some((x, y));
                continue;
            }
            found = true;
            break;
        }
        if !found {
            (x, y) = fallback.unwrap_or((base + 81., lane));
        }
        let model = self.armies[s] * 48 + if n == 48 { 16 } else { n };
        self.seq += 1;
        let mut u = Unit {
            id: self.seq,
            side: s,
            model,
            cmd: n == 48,
            included: false,
            x,
            y,
            a: x,
            b: y,
            bank: 0.,
            swivel: 0.,
            moving: false,
            look: s as f32 * std::f32::consts::PI,
            yaw: s as f32 * std::f32::consts::PI,
            hp: 0.,
            passenger: 0,
            board: 0,
            house: None,
            enter: None,
            focus: 0,
            off: 0,
            cool: [0.; 3],
        };
        u.hp = u.card(d).hp;
        if u.k() == 1 {
            self.seq += 1;
            u.passenger = self.seq;
            self.units.push(u.clone());
            u.id = self.seq;
            u.passenger = 0;
            u.included = true;
            u.model += 12;
            u.hp = u.card(d).hp;
        }
        self.units.push(u);
    }
    pub fn visible(&self, d: &Data, s: usize, v: &Unit) -> bool {
        if v.side == s {
            return true;
        }
        if v.passenger != 0 {
            return false;
        }
        let wooded = v.k() < 6 && d.forest(v.x, v.y);
        self.units.iter().any(|u| {
            u.side == s && u.hp > 0. && u.passenger == 0 && {
                let radius = if wooded {
                    if u.k() == 0 {
                        100.
                    } else {
                        54.
                    }
                } else {
                    u.card(d).vision
                };
                let dx = u.x - v.x;
                let dy = u.y - v.y;
                dx * dx + dy * dy <= radius * radius
            }
        })
    }
    pub fn view(&self, d: &Data, s: usize) -> Self {
        let mut g = self.clone();
        g.units.retain(|v| self.visible(d, s, v));
        g.decks[1 - s].clear();
        g.remaining[1 - s].fill(0);
        g.cues.retain_mut(|cue| cue.for_player(s));
        for u in &mut g.units {
            if u.side != s {
                let moving = u.moving;
                u.stop();
                u.moving = moving;
                u.off = 0;
            }
        }
        g
    }
    pub fn order(&mut self, d: &Data, s: usize, o: Order) {
        if self.winner.is_some() || self.deploy() && self.ready[s] {
            return;
        }
        let deploy = self.deploy();
        let id = match o {
            Ready => {
                self.ready[s] = true;
                return;
            }
            Buy(n, l) => {
                if !self.can_buy(s, n, l) || n != 48 && !self.decks[s].contains(&n) {
                    return;
                }
                let c = &d.cards[if n == 48 {
                    336
                } else {
                    self.armies[s] * 48 + n
                }];
                if self.cash[s] >= c.cost as f32 {
                    self.cash[s] -= c.cost as f32;
                    self.spawn(d, s, n, l);
                }
                return;
            }
            Move(id, ..)
            | Stop(id)
            | Focus(id, _)
            | Enter(id, _)
            | Load(id, _)
            | Unload(id)
            | Toggle(id, _) => id,
        };
        let Some(i) = self
            .units
            .iter()
            .position(|u| u.id == id && u.side == s && u.passenger == 0)
        else {
            return;
        };
        if let Move(_, x, y) = o {
            if !x.is_finite()
                || !y.is_finite()
                || deploy && (if s == 0 { x > 280. } else { x < d.width - 280. })
            {
                return;
            }
            let u = &mut self.units[i];
            u.stop();
            u.house = None;
            u.a = x.clamp(25., d.width - 25.);
            u.b = y.clamp(32., d.height - 32.);
            if deploy {
                u.x = u.a;
                u.y = u.b;
            }
            return;
        }
        if deploy {
            return;
        }
        match o {
            Stop(_) => self.units[i].stop(),
            Toggle(_, j) if j < self.units[i].card(d).slots.len() => self.units[i].off ^= 1 << j,
            Enter(_, j)
                if self.units[i].k() == 1
                    && j < d.quarters.len()
                    && !self.units.iter().any(|v| v.house == Some(j)) =>
            {
                let u = &mut self.units[i];
                u.stop();
                u.house = None;
                u.enter = Some(j);
                [u.a, u.b, _] = d.quarters[j];
            }
            Load(_, b)
                if self.units[i].k() == 1
                    && self
                        .units
                        .iter()
                        .any(|v| v.side == s && v.bus() && v.id == b)
                    && !self.units.iter().any(|v| v.passenger == b) =>
            {
                let u = &mut self.units[i];
                u.stop();
                u.house = None;
                u.board = b;
            }
            Unload(_) if self.units[i].bus() => self.unload(i),
            Focus(_, t)
                if self.units[i].k() != 4
                    && self
                        .units
                        .iter()
                        .any(|v| v.id == t && v.side != s && self.visible(d, s, v)) =>
            {
                self.units[i].stop();
                self.units[i].focus = t;
            }
            _ => {}
        }
    }
    fn unload(&mut self, i: usize) {
        let bus = &self.units[i];
        let (id, x, y) = (bus.id, bus.x, bus.y);
        if let Some(p) = self.units.iter_mut().find(|p| p.passenger == id) {
            p.passenger = 0;
            p.x = x;
            p.y = y + if y > 900. { -32. } else { 32. };
            p.stop();
        }
    }
    fn ai(&mut self, d: &Data) {
        self.turn += 1;
        let deck = &self.decks[1];
        let n = if self.remaining[1][48] > 0 && !self.units.iter().any(|u| u.side == 1 && u.cmd) {
            Some(48)
        } else {
            (0..deck.len())
                .map(|i| deck[(self.turn + i) % deck.len()])
                .find(|&n| {
                    self.remaining[1][n] > 0
                        && self.cash[1] >= d.cards[self.armies[1] * 48 + n].cost as f32
                })
        };
        let entry = (0..6)
            .map(|i| (self.turn + i) % 6)
            .find(|&l| self.owner[6 + l] == 1);
        if let Some(n) = n {
            self.order(d, 1, Buy(n, entry.unwrap_or(4)));
        }
        for i in 0..self.units.len() {
            let u = &self.units[i];
            if u.side != 1 || u.passenger != 0 {
                continue;
            }
            if u.bus() && u.x < d.width - 850. {
                self.unload(i);
            }
            let u = &self.units[i];
            if u.dist(u.a, u.b) > 3.
                || u.cmd && (0..6).any(|j| inside(d, j, u.x, u.y) && self.owner[j] != 1)
            {
                continue;
            }
            if u.cmd && entry.is_none() {
                let (x, y, _) = d.points[10];
                self.order(d, 1, Move(u.id, x, y));
                continue;
            }
            let Some(j) = (0..6).filter(|&j| self.owner[j] != 1).min_by_key(|&j| {
                let (x, y, _) = d.points[j];
                u.dist(x, y) as i32
                    + if u.cmd {
                        0
                    } else {
                        self.units
                            .iter()
                            .filter(|v| v.side == 1 && inside(d, j, v.a, v.b))
                            .count() as i32
                            * 110
                    }
            }) else {
                continue;
            };
            let (x, y, _) = d.points[j];
            if !inside(d, j, u.x, u.y) {
                self.order(
                    d,
                    1,
                    Move(
                        u.id,
                        x + (i % 5) as f32 * 25. - 50.,
                        y + (i % 3) as f32 * 32. - 32.,
                    ),
                );
            }
        }
    }
    pub fn step(&mut self, d: &Data, dt: f32, bot: bool) {
        if self.deploy() || self.winner.is_some() {
            return;
        }
        self.time -= dt;
        crate::fx::advance(&mut self.cues, dt);
        self.think -= dt;
        if bot && self.think <= 0. {
            self.think = 3.;
            self.ai(d);
        }
        for s in 0..2 {
            self.cash[s] = (self.cash[s] + dt * self.income(s)).min(3000.);
        }
        let seen: Vec<_> = self
            .units
            .iter()
            .map(|u| self.visible(d, 1 - u.side, u))
            .collect();
        for i in 0..self.units.len() {
            let mut u = self.units[i].clone();
            if u.passenger != 0 || u.hp <= 0. {
                continue;
            }

            if u.board != 0 {
                if let Some(bus) = self.units.iter().find(|v| {
                    v.id == u.board && v.hp > 0. && !self.units.iter().any(|p| p.passenger == v.id)
                }) {
                    u.a = bus.x;
                    u.b = bus.y;
                    if u.dist(u.a, u.b) < 24. {
                        u.passenger = u.board;
                        u.stop();
                        self.units[i] = u;
                        continue;
                    }
                } else {
                    u.stop();
                }
            }
            if let Some(q) = u.enter {
                if u.dist(u.a, u.b) < 17. {
                    if !self.units.iter().any(|v| v.house == Some(q)) {
                        u.house = Some(q);
                        u.x = u.a;
                        u.y = u.b;
                    }
                    u.stop();
                }
            }
            let c = u.card(d);
            if u.focus != 0 {
                if let Some((_, t)) = self
                    .units
                    .iter()
                    .enumerate()
                    .find(|(j, t)| seen[*j] && t.id == u.focus && t.hp > 0.)
                {
                    let reach = c
                        .slots
                        .iter()
                        .enumerate()
                        .find(|(j, _)| u.off & (1 << j) == 0)
                        .map_or(0., |(_, w)| w.range);
                    if u.house.is_none() && reach > 0. && u.dist(t.x, t.y) > reach * 0.94 {
                        u.a = t.x;
                        u.b = t.y;
                    } else {
                        u.a = u.x;
                        u.b = u.y;
                    }
                } else {
                    u.stop();
                }
            }
            let dist = u.dist(u.a, u.b);
            u.moving = dist > 0.1;
            let rate = [3.5, 6., 1.35, 1.55, 2., 2.55, 2.2, 1.3][u.k()]
                * (0.94 + 0.06 * (u.model % 3) as f32);
            let dir = if u.moving {
                (u.b - u.y).atan2(u.a - u.x)
            } else {
                if matches!(u.k(), 2 | 3) {
                    u.yaw
                } else {
                    u.look
                }
            };
            let diff = angle(dir - u.yaw);
            u.yaw = angle(u.yaw + diff.clamp(-rate * dt, rate * dt));
            u.bank += (diff.clamp(-1., 1.) - u.bank) * (dt * 5.).min(1.);
            if u.moving {
                u.look = dir;
                let river = 3000. - u.y * 0.5
                    + 32. * WORLD * ((u.y - 1200.) * std::f32::consts::PI / (290. * WORLD)).sin();
                let slow = u.k() < 6
                    && (if d.map != 0 {
                        d.surface[d.index(u.x, u.y)] == 6
                    } else {
                        (u.x - river).abs() < 22. * WORLD
                            && !LANES.iter().any(|y| (u.y - y).abs() < 18. * WORLD)
                    });
                let step = (dt
                    * c.speed
                    * if d.map != 0 && u.k() < 6 && matches!(d.surface[d.index(u.x, u.y)], 7 | 8) {
                        1.25
                    } else {
                        1.
                    }
                    * (1. - diff.abs() * 0.72).clamp(0., 1.)
                    * if slow { 0.32 } else { 1. }
                    / dist)
                    .min(1.);

                u.x += (u.a - u.x) * step;
                u.y += (u.b - u.y) * step;
            }
            for (j, w) in c.slots.iter().enumerate() {
                u.cool[j] -= dt;
                if u.cool[j] > 0. || u.off & (1 << j) != 0 {
                    continue;
                }
                let repair = u.k() == 4;
                let target = self
                    .units
                    .iter()
                    .enumerate()
                    .filter(|(k, t)| {
                        t.hp > 0.
                            && t.passenger == 0
                            && (u.x - t.x).abs() <= w.range
                            && (u.y - t.y).abs() <= w.range
                            && u.dist(t.x, t.y) <= w.range
                            && (if repair {
                                t.side == u.side && t.id != u.id && t.hp < t.card(d).hp
                            } else {
                                t.side != u.side && seen[*k]
                            })
                    })
                    .min_by_key(|(_, t)| {
                        if t.id == u.focus {
                            -1
                        } else {
                            (u.dist(t.x, t.y) * 10.) as i32
                        }
                    })
                    .map(|(k, _)| k);
                if let Some(k) = target {
                    let t = &mut self.units[k];

                    u.cool[j] = w.delay;
                    u.look = (t.y - u.y).atan2(t.x - u.x);
                    if repair {
                        t.hp = (t.hp + w.power).min(t.card(d).hp);
                    } else {
                        t.hp -= w.power
                            * (1. - t.card(d).armor * 0.01)
                            * if t.house.is_some() { 0.5 } else { 1. };
                    }
                    let cue = crate::fx::Cue::new(d, &u, t, j, w.power, seen[i], seen[k]);
                    crate::fx::record(&mut self.cues, cue);
                }
            }
            let desired = angle(u.look - u.yaw);
            u.swivel = angle(u.swivel + angle(desired - u.swivel).clamp(-2.2 * dt, 2.2 * dt));
            self.units[i] = u;
        }
        for i in 0..self.units.len() {
            let u = &self.units[i];
            if u.hp <= 0. {
                if self.elimination && !u.included {
                    self.scores[1 - u.side] += u.card(d).cost as f32;
                }
                if u.bus() {
                    self.unload(i);
                }
            }
        }
        self.units.retain(|u| u.hp > 0.);
        for i in 0..self.units.len() {
            if self.units[i].passenger != 0 {
                if let Some(t) = self.units.iter().find(|t| t.id == self.units[i].passenger) {
                    let (x, y) = (t.x, t.y);
                    let p = &mut self.units[i];
                    p.x = x;
                    p.y = y;
                    p.stop();
                }
                continue;
            }
            let (before, tail) = self.units.split_at_mut(i);
            let u = &mut tail[0];
            if u.house.is_some() {
                continue;
            }
            for v in before {
                if v.passenger != 0 || v.house.is_some() || v.lift() != u.lift() {
                    continue;
                }
                if (u.x - v.x).abs() >= 16. || (u.y - v.y).abs() >= 16. {
                    continue;
                }
                let r = u.dist(v.x, v.y);
                if r >= 16. {
                    continue;
                }
                let a = (u.y - v.y).atan2(u.x - v.x);
                let push = (16. - r) * 0.25;
                u.x = (u.x + a.cos() * push).clamp(25., d.width - 25.);
                u.y = (u.y + a.sin() * push).clamp(32., d.height - 32.);
                v.x = (v.x - a.cos() * push).clamp(25., d.width - 25.);
                v.y = (v.y - a.sin() * push).clamp(32., d.height - 32.);
            }
        }
        for j in 0..POINTS.len() {
            let mut here = [false; 2];
            for u in &self.units {
                if u.cmd && inside(d, j, u.x, u.y) {
                    here[u.side] = true;
                }
            }
            if here[0] != here[1] {
                self.cap[j] =
                    (self.cap[j] + if here[0] { dt / 6. } else { -dt / 6. }).clamp(-1., 1.);
                if self.cap[j].abs() >= 1. {
                    self.owner[j] = if here[0] { 0 } else { 1 };
                } else if self.owner[j] == 0 && self.cap[j] <= 0.
                    || self.owner[j] == 1 && self.cap[j] >= 0.
                {
                    self.owner[j] = -1;
                }
            }
            if j < 6 && !self.elimination && self.owner[j] >= 0 && here != [true, true] {
                self.scores[self.owner[j] as usize] += dt * value(j);
            }
        }
        if self.time <= 0. || self.scores.iter().any(|&v| v >= self.goal) {
            self.winner = Some(usize::from(self.scores[1] > self.scores[0]));
        }
    }
}
