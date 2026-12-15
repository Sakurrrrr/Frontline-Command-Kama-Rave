#![cfg_attr(all(windows, not(debug_assertions)), windows_subsystem = "windows")]
mod data;
mod fleet_pack;
mod fx;
mod game;
mod local_models;
mod maps;
mod net;
mod quarters;
mod render;
mod scene;
mod ui;
use bevy::{
    input::mouse::{MouseMotion, MouseWheel},
    prelude::*,
    render::view::screenshot::{save_to_disk, Screenshot},
    window::{PrimaryWindow, WindowMode},
};
use bevy_egui::{egui, EguiContexts, EguiPlugin};
use data::*;
use game::*;
use net::*;
use std::collections::HashSet;
const TITLE: &str = "Frontline Command: Kama Rave";
struct Eye {
    x: f32,
    y: f32,
    yaw: f32,
    pitch: f32,
    dist: f32,
}
impl Eye {
    fn overview(d: &Data) -> Self {
        Self {
            x: d.width * 0.5,
            y: d.height * 0.5,
            yaw: 0.,
            pitch: 1.41,
            dist: (d.width * 0.72).max(d.height * 1.35),
        }
    }
    fn home(s: usize, d: &Data) -> Self {
        Self {
            x: if s == 0 { 610. } else { d.width - 610. },
            y: d.points[7 + s * 3].1,
            yaw: if s == 0 { 1.57 } else { -1.57 },
            pitch: 0.93,
            dist: 1900.,
        }
    }
    fn target(&self, d: &Data) -> Vec3 {
        Vec3::new(self.x, d.height(self.x, self.y), self.y)
    }
    fn transform(&self, d: &Data) -> Transform {
        let center = self.target(d);
        let ray = Vec3::new(
            -self.yaw.sin() * self.pitch.cos(),
            self.pitch.sin(),
            self.yaw.cos() * self.pitch.cos(),
        );
        Transform::from_translation(center + ray * self.dist).looking_at(center, Vec3::Y)
    }
}
#[derive(Resource)]
struct State {
    map: usize,
    eye: Eye,
    game: Option<Game>,
    decks: Decks,
    army: usize,
    rival: usize,
    edit: bool,
    draft: Vec<usize>,
    slot: usize,
    tab: usize,
    search: String,
    inspect: usize,
    cash: i32,
    goal: i32,
    minutes: i32,
    elim: bool,
    low: bool,
    side: usize,
    selected: HashSet<u32>,
    groups: [HashSet<u32>; 5],
    link: Option<Link>,
    pin: String,
    ip: String,
    notice: String,
    paused: bool,
    shop: bool,
    lane: usize,
    queued: Vec<Order>,
    clock: f32,
    drag: Option<Vec2>,
    speed: f32,
    formation: usize,
    help: bool,
    stats: bool,
    fps: f32,
    smoke: bool,
    frame: u32,
    minimap: Option<egui::TextureHandle>,
}
impl State {
    fn new() -> Self {
        Self {
            eye: Eye {
                x: 2447.,
                y: 1153.,
                dist: 580.,
                pitch: 0.73,
                yaw: -0.68,
            },
            game: None,
            decks: Decks::load(),
            army: 0,
            rival: 3,
            edit: false,
            draft: vec![],
            slot: 0,
            tab: 0,
            search: String::new(),
            inspect: 0,
            cash: 450,
            goal: 3000,
            minutes: 30,
            elim: false,
            low: false,
            side: 0,
            map: if std::env::args().any(|a| a == "--smoke") {
                0
            } else {
                1
            },
            selected: default(),
            groups: default(),
            link: None,
            pin: "".into(),
            ip: "127.0.0.1".into(),
            notice: String::new(),
            paused: false,
            shop: false,
            lane: 1,
            queued: vec![],
            clock: 0.,
            drag: None,
            speed: 1.,
            formation: 0,
            help: false,
            stats: false,
            fps: 60.,
            smoke: std::env::args().any(|a| a == "--smoke"),
            frame: 0,
            minimap: None,
        }
    }
    fn start(&mut self, d: &Data, rival: usize, deck: Vec<usize>) {
        let mut g = Game::new(
            d,
            [self.army, rival],
            [self.decks.current(self.army), deck],
            self.cash as f32,
            self.goal as f32,
            self.minutes as f32 * 60.,
            self.elim,
        );
        if self.link.is_none() {
            g.ready[1] = true;
        }
        self.game = Some(g);
        self.eye = Eye::home(0, d);
        self.notice.clear();
        self.tab = 1;
    }
    fn reset(&mut self) {
        self.link = None;
        self.game = None;
        self.side = 0;
        self.paused = false;
        self.shop = false;
        self.help = false;
        self.selected.clear();
        self.groups = default();
        self.drag = None;
        self.queued.clear();
        self.notice.clear();
        self.speed = 1.;
        self.minimap = None;
    }
    fn tick(&mut self, d: &Data, dt: f32) {
        self.fps = self.fps * 0.94 + 0.06 / dt.max(0.001);
        while let Some(m) = self.link.as_ref().and_then(Link::recv) {
            match m {
                Ok(Message::Hello(_, a, v)) => {
                    if self.side == 0 {
                        self.start(d, a, v);
                    }
                }
                Ok(Message::Orders(orders)) => {
                    if let Some(g) = self.game.as_mut() {
                        for o in orders {
                            g.order(d, 1, o);
                        }
                    }
                }
                Ok(Message::Frame(g)) => {
                    if self.game.is_none() {
                        self.eye = Eye::home(1, d);
                        self.tab = 1;
                        self.notice.clear();
                    }
                    self.game = Some(g);
                    self.link
                        .as_ref()
                        .unwrap()
                        .send(Message::Orders(std::mem::take(&mut self.queued)));
                }
                Err(e) => {
                    self.reset();
                    self.notice = e;
                    return;
                }
            }
        }
        if let Some(g) = self.game.as_mut() {
            if self.side == 0 {
                for o in self.queued.drain(..) {
                    g.order(d, 0, o);
                }
                if !self.paused && (!self.help || self.link.is_some()) {
                    let mut left = dt.min(0.2) * self.speed;
                    while left > 0. {
                        let h = left.min(1. / 60.);
                        g.step(d, h, self.link.is_none());
                        left -= h;
                    }
                }
                self.clock -= dt;
                if let Some(link) = &self.link {
                    if self.clock <= 0. {
                        self.clock = 0.05;
                        link.send(Message::Frame(g.view(d, 1)));
                    }
                }
            }
            if self.side == 1 && g.winner.is_none() {
                fx::advance(&mut g.cues, dt.min(0.1));
            }
            self.selected.retain(|id| {
                g.units
                    .iter()
                    .any(|u| u.id == *id && u.side == self.side && u.passenger == 0)
            });
        }
    }
}
fn main() {
    App::new()
        .insert_resource(ClearColor(Color::srgb(0.01, 0.015, 0.022)))
        .insert_resource(State::new())
        .add_plugins(DefaultPlugins.set(WindowPlugin {
            primary_window: Some(Window {
                title: TITLE.into(),
                resolution: (1440_f32, 810_f32).into(),
                ..default()
            }),
            ..default()
        }))
        .add_plugins(EguiPlugin)
        .add_systems(Startup, fx::setup)
        .add_systems(
            Update,
            (
                render::setup,
                control,
                render::draw,
                render::grass,
                fx::draw,
            )
                .chain(),
        )
        .run();
}
fn control(
    mut s: ResMut<State>,
    d: Res<Data>,
    mut contexts: EguiContexts,
    time: Res<Time>,
    mut windows: Query<&mut Window, With<PrimaryWindow>>,
    mut cameras: Query<(&Camera, &GlobalTransform, &mut Transform), With<Camera3d>>,
    keys: Res<ButtonInput<KeyCode>>,
    mouse: Res<ButtonInput<MouseButton>>,
    mut wheels: EventReader<MouseWheel>,
    mut motion: EventReader<MouseMotion>,
    mut commands: Commands,
    mut exit: EventWriter<AppExit>,
) {
    let s = &mut *s;
    let ctx = contexts.ctx_mut();
    let mut window = windows.single_mut();
    let (cam, gt, mut trans) = cameras.single_mut();
    let dt = time.delta_secs();
    s.tick(&d, dt);
    let delta = motion.read().map(|m| m.delta).sum::<Vec2>();
    let wheel = wheels.read().map(|e| e.y).sum::<f32>();
    if keys.just_pressed(KeyCode::F11) {
        window.mode = if window.mode == WindowMode::Windowed {
            WindowMode::BorderlessFullscreen(MonitorSelection::Current)
        } else {
            WindowMode::Windowed
        };
    }
    if keys.just_pressed(KeyCode::F8) {
        s.low = !s.low;
    }
    if keys.just_pressed(KeyCode::F9) {
        s.stats = !s.stats;
    }
    if s.game.is_none() {
        ui::menu(ctx, s, &d, &mut exit);
        if s.game.is_none() {
            if s.edit {
                let k = s.inspect % 24 / 3;
                s.eye = Eye {
                    x: 84.,
                    y: 1206.,
                    dist: if k >= 6 { 45. } else { 23. },
                    pitch: 0.39,
                    yaw: 0.,
                };
            } else {
                s.eye = Eye {
                    x: d.points[2].0,
                    y: d.points[2].1,
                    dist: if d.map == 0 { 580. } else { 1050. },
                    pitch: 0.73,
                    yaw: -0.68,
                };
            }
        }
    } else {
        ui::battle(ctx, s, &d, cam, gt, &keys, &mouse, delta, wheel, dt);
    }
    if s.smoke {
        s.frame += 1;
        if s.frame == 25 {
            commands
                .spawn(Screenshot::primary_window())
                .observe(save_to_disk("lobby.png"));
        }
        if s.frame == 30 {
            s.edit = true;
            s.inspect = 7;
            s.draft = s.decks.current(0);
        }
        if s.frame == 45 {
            s.edit = false;
            s.decks.decks[0][s.decks.active[0]] = presets()[0].clone();
            s.start(&d, 3, presets()[0].clone());
            s.eye = Eye::overview(&d);
            s.shop = true;
        }
        if s.frame == 75 {
            commands
                .spawn(Screenshot::primary_window())
                .observe(save_to_disk("map.png"));
        }
        if s.frame == 80 {
            let g = s.game.as_mut().unwrap();
            g.cash[0] = 100000.;
            for n in g.decks[0].clone() {
                for _ in 0..stock(n) {
                    g.order(&d, 0, Order::Buy(n, 1));
                }
            }
            s.eye = Eye {
                x: 140.,
                y: d.points[7].1,
                dist: 365.,
                pitch: 1.13,
                yaw: 0.,
            };
        }
        if s.frame == 90 {
            commands
                .spawn(Screenshot::primary_window())
                .observe(save_to_disk("reserves.png"));
        }
        if s.frame == 95 {
            s.start(&d, 3, presets()[0].clone());
            s.queued.push(Order::Ready);
            s.shop = false;
            s.selected.insert(5);
            s.eye = Eye {
                x: 105.,
                y: 1200.,
                dist: 69.,
                pitch: 0.41,
                yaw: 0.4,
            };
        }
        if s.frame == 135 {
            commands
                .spawn(Screenshot::primary_window())
                .observe(save_to_disk("units.png"));
        }
        // Deterministic short encounter for checking particles, independent of frame rate.
        if s.frame == 145 {
            s.paused = true;
            s.eye = Eye {
                x: 128.,
                y: 1200.,
                dist: 59.,
                pitch: 0.31,
                yaw: 0.28,
            };
            let g = s.game.as_mut().unwrap();
            g.units.retain(|v| v.k() == 2);
            for u in &mut g.units {
                u.x = if u.side == 0 { 108. } else { 148. };
                u.y = 1200.;
                u.stop();
                u.cool = [0.; 3];
                if u.side == 1 {
                    u.hp = 1.;
                }
            }
            g.step(&d, 0.016, false);
            assert!(g.cues.iter().any(|c| c.wreck));
        }
        if (146..245).contains(&s.frame) {
            fx::advance(&mut s.game.as_mut().unwrap().cues, 1. / 60.);
        }
        for (frame, name) in [(148, "tracer.png"), (162, "burst.png"), (238, "smoke.png")] {
            if s.frame == frame {
                commands
                    .spawn(Screenshot::primary_window())
                    .observe(save_to_disk(name));
            }
        }
        if s.frame == 245 {
            s.eye = Eye {
                x: 132.,
                y: 1200.,
                dist: 27.,
                pitch: 0.44,
                yaw: -0.74,
            };
            let g = s.game.as_mut().unwrap();
            g.cues.clear();
            g.units.truncate(1);
            let u = &mut g.units[0];
            u.id = 500;
            u.model = 29;
            u.x = 132.;
            u.y = 1200.;
            u.a = 240.;
            u.b = 1200.;
            u.moving = true;
        }
        if (245..310).contains(&s.frame) {
            s.game.as_mut().unwrap().time -= 1. / 60.;
        }
        if s.frame == 275 {
            s.eye = Eye {
                x: 395.,
                y: 1294.,
                dist: 152.,
                pitch: 0.51,
                yaw: -0.54,
            };
        }
        for (frame, name) in [(265, "squad.png"), (299, "site.png")] {
            if s.frame == frame {
                commands
                    .spawn(Screenshot::primary_window())
                    .observe(save_to_disk(name));
            }
        }
        if s.frame == 350 {
            let (x, y, _) = d.points[2];
            let (i, q) = d
                .quarters
                .iter()
                .enumerate()
                .filter(|(i, _)| d.blocks[*i].len() == 6)
                .min_by_key(|(_, q)| ((q[0] - x).hypot(q[1] - y)) as i32)
                .unwrap();
            let g = s.game.as_mut().unwrap();
            let mut u = g.units[0].clone();
            u.id = 80000;
            u.cmd = false;
            u.model = 3;
            u.house = Some(i);
            u.x = q[0];
            u.y = q[1];
            u.passenger = 0;
            u.stop();
            g.units.push(u);
            s.paused = true;
            s.eye = Eye {
                x: q[0],
                y: q[1],
                dist: 163.,
                pitch: 0.91,
                yaw: 0.21,
            };
        }
        if s.frame == 360 {
            commands
                .spawn(Screenshot::primary_window())
                .observe(save_to_disk("quarter.png"));
        }
        if s.frame == 362 {
            s.eye.dist = 62.;
            s.eye.pitch = 0.56;
        }
        if s.frame == 364 {
            s.game.as_mut().unwrap().units.retain(|u| u.id != 80000);
            s.eye.dist = 73.;
        }
        if s.frame == 372 {
            s.eye = Eye {
                x: 5552.,
                y: 1950.,
                dist: 260.,
                pitch: 0.96,
                yaw: 0.12,
            };
        }
        if s.frame == 379 {
            commands
                .spawn(Screenshot::primary_window())
                .observe(save_to_disk("park.png"));
        }
        if s.frame == 310 || s.frame == 380 {
            s.reset();
            s.map = if s.frame == 310 { 1 } else { 2 };
        }
        if s.frame == 318 || s.frame == 388 {
            s.start(&d, 3, presets()[0].clone());
            s.eye = Eye::overview(&d);
        }
        if s.frame == 348 || s.frame == 418 {
            let (x, y, _) = d.points[if d.map == 1 { 2 } else { 3 }];
            let &(x, y, ..) = d
                .homes
                .iter()
                .min_by_key(|h| ((h.0 - x).hypot(h.1 - y)) as i32)
                .unwrap();
            s.eye = Eye {
                x,
                y,
                dist: 235.,
                pitch: 0.55,
                yaw: -0.57,
            };
        }
        for (frame, name) in [
            (339, "shilna.png"),
            (369, "shilna-village.png"),
            (409, "atnya.png"),
            (440, "atnya-village.png"),
        ] {
            if s.frame == frame {
                commands
                    .spawn(Screenshot::primary_window())
                    .observe(save_to_disk(name));
            }
        }
        if s.frame == 450 {
            s.reset();
            s.map = 0;
        }
        if s.frame == 458 {
            s.start(&d, 3, presets()[0].clone());
            s.paused = true;
        }
        if (459..571).contains(&s.frame) {
            let i = ((s.frame - 459) / 7) as usize;
            let m = if std::env::args().any(|a| a == "--local-gallery") {
                [
                    3, 15, 16, 39, 114, 163, 258, 306, 117, 165, 201, 309, 7, 17, 12, 198,
                ][i]
            } else {
                scene::fleet::SHEET[i].0
            };
            let g = s.game.as_mut().unwrap();
            g.units.truncate(1);
            g.cues.clear();
            let u = &mut g.units[0];
            u.id = 5000 + m as u32;
            u.model = m;
            u.x = 162.;
            u.y = 1160.;
            u.yaw = 2.39;
            u.swivel = 0.;
            u.cmd = false;
            u.moving = false;
            s.eye = Eye {
                x: 162.,
                y: 1158.,
                dist: if m % 24 / 3 >= 6 {
                    32.
                } else if m % 24 / 3 == 1 {
                    16.
                } else {
                    18.
                },
                pitch: 0.39,
                yaw: 0.,
            };
            if (s.frame - 459) % 7 == 5 {
                commands
                    .spawn(Screenshot::primary_window())
                    .observe(save_to_disk(format!("vehicle-{i}.png")));
            }
        }
        if s.frame >= 585 {
            exit.send(AppExit::Success);
        }
    }
    *trans = s.eye.transform(&d);
    if s.smoke && (459..571).contains(&s.frame) {
        if let Some(u) = s.game.as_ref().and_then(|g| g.units.first()) {
            trans.translation.y += u.lift();
        }
    }
}

#[cfg(test)]
mod tests;
