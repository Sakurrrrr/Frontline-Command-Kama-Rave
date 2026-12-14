//! Short-lived world-space effects. All quads use one procedurally generated
//! texture atlas and a single transparent draw, sorted back to front.
use crate::{data::Data, game::Unit, State};
use bevy::{
    asset::RenderAssetUsages,
    prelude::*,
    render::{
        render_resource::{Extent3d, PrimitiveTopology, TextureDimension, TextureFormat},
        view::NoFrustumCulling,
    },
};
use serde::{Deserialize, Serialize};
pub const LIMIT: usize = 160;

#[derive(Clone, Serialize, Deserialize)]
pub struct Cue {
    from: [f32; 3],
    to: [f32; 3],
    source: u8,
    target: u8,
    pub age: f32,
    flight: f32,
    size: f32,
    seed: u32,
    repair: bool,
    pub wreck: bool,
    air: bool,
    remains: Option<(u32, usize, f32)>,
}
fn anchor(d: &Data, u: &Unit) -> Vec3 {
    let height = if u.house.is_some() {
        6.0
    } else if u.k() == 1 {
        1.55
    } else {
        2.35
    };
    Vec3::new(u.x, d.height(u.x, u.y) + u.lift() + height, u.y)
}
impl Cue {
    pub fn new(
        d: &Data,
        u: &Unit,
        t: &Unit,
        slot: usize,
        power: f32,
        seen: bool,
        target_seen: bool,
    ) -> Self {
        let a = anchor(d, u);
        let b = anchor(d, t);
        let dir = (b - a).normalize_or_zero();
        let offset: f32 = if u.k() == 1 || u.house.is_some() {
            0.8
        } else if slot == 0 && matches!(u.k(), 2 | 3) {
            6.3
        } else {
            3.
        };
        let mask = |s: usize, seen| if seen { 3 } else { 1 << s };
        Self {
            from: (a + dir * offset.min(a.distance(b) * 0.45)).to_array(),
            to: b.to_array(),
            source: mask(u.side, seen),
            target: mask(t.side, target_seen),
            age: 0.,
            flight: (a.distance(b) / 510.).clamp(0.055, 0.31),
            size: (power / 13.).sqrt().clamp(0.44, 1.55),
            seed: u.id * 37 + t.id * 13 + slot as u32 * 11,
            repair: u.k() == 4,
            wreck: t.hp <= 0.,
            air: t.k() >= 6,
            remains: (t.hp <= 0. && t.k() != 1 && t.k() < 6).then_some((t.id, t.model, t.yaw)),
        }
    }
    pub fn vehicle(&self, side: usize) -> Option<(u32, usize, f32, Vec3, bool)> {
        if self.target & (1 << side) == 0 {
            return None;
        }
        self.remains
            .map(|(id, model, yaw)| (id, model, yaw, Vec3::from(self.to), self.age >= self.flight))
    }
    pub fn valid(&self) -> bool {
        self.from
            .iter()
            .chain(&self.to)
            .all(|n| n.is_finite() && n.abs() < 12000.)
            && (0.0..=7.).contains(&self.age)
            && (0.05..=0.32).contains(&self.flight)
            && (0.4..=1.6).contains(&self.size)
            && self
                .remains
                .is_none_or(|(_, m, y)| m < 336 && y.is_finite())
    }
    pub fn for_player(&mut self, side: usize) -> bool {
        if self.target & (1 << side) == 0 {
            return false;
        }
        if self.source & (1 << side) == 0 {
            self.from = self.to;
        }
        true
    }
}
pub fn advance(cues: &mut Vec<Cue>, dt: f32) {
    cues.retain_mut(|c| {
        c.age += dt;
        c.age
            < c.flight
                + if c.wreck {
                    6.5
                } else if c.repair {
                    0.6
                } else {
                    1.1
                }
    })
}
pub fn record(cues: &mut Vec<Cue>, cue: Cue) {
    if cues.len() >= LIMIT {
        let i = cues.iter().position(|v| !v.wreck).unwrap_or(0);
        cues.remove(i);
    }
    cues.push(cue);
}
pub(crate) fn hash(mut n: u32) -> f32 {
    n ^= n >> 16;
    n = n.wrapping_mul(0x7feb352d);
    n ^= n >> 15;
    n = n.wrapping_mul(0x846ca68b);
    (n ^ (n >> 16)) as f32 / u32::MAX as f32
}
pub(crate) fn noise(x: f32, y: f32) -> f32 {
    let base = x.floor() as u32 + 4096 * y.floor() as u32;
    let smooth = |v: f32| v * v * (3. - 2. * v);
    let a = smooth(x.fract());
    let b = smooth(y.fract());
    let row = |i| hash(i) * (1. - a) + hash(i + 1) * a;
    row(base) * (1. - b) + row(base + 4096) * b
}
fn atlas() -> Image {
    let mut pixels = Vec::with_capacity(4 * 128 * 512);
    for y in 0..128 {
        for x in 0..512 {
            let u = ((x % 128) as f32 + 0.5) / 64. - 1.;
            let v = (y as f32 + 0.5) / 64. - 1.;
            let r = u.hypot(v);
            let cloud = |k: f32| noise((u + 2.) * k, (v + 2.) * k);
            let f = 0.53 * cloud(3.) + 0.26 * cloud(7.) + 0.14 * cloud(14.) + 0.07 * cloud(31.);
            let (rgb, alpha) = match x / 128 {
                0 => (1., (1. - r).max(0.).powi(3)),
                1 => (
                    0.36 + 0.64 * f,
                    ((0.66 - r + (f - 0.42) * 0.81) * 4.).clamp(0., 1.) * (1. - r * r).max(0.),
                ),
                2 => (1., (1. - (r - 0.84).abs() * 11.).max(0.) * (0.2 + f)),
                _ => (
                    1.,
                    (1. - u.abs().powi(4)).max(0.) * (1. - v.abs()).max(0.).powi(2),
                ),
            };
            let g = (rgb * 255.) as u8;
            pixels.extend([g, g, g, (255. * alpha.clamp(0., 1.)) as u8]);
        }
    }
    Image::new(
        Extent3d {
            width: 512,
            height: 128,
            depth_or_array_layers: 1,
        },
        TextureDimension::D2,
        pixels,
        TextureFormat::Rgba8UnormSrgb,
        RenderAssetUsages::RENDER_WORLD,
    )
}
#[derive(Resource)]
pub struct Batch(Handle<Mesh>);
pub fn setup(
    mut commands: Commands,
    mut meshes: ResMut<Assets<Mesh>>,
    mut images: ResMut<Assets<Image>>,
    mut materials: ResMut<Assets<StandardMaterial>>,
) {
    let material = materials.add(StandardMaterial {
        base_color_texture: Some(images.add(atlas())),
        unlit: true,
        alpha_mode: AlphaMode::Blend,
        cull_mode: None,
        ..default()
    });
    let mesh = meshes.add(
        Mesh::new(
            PrimitiveTopology::TriangleList,
            RenderAssetUsages::default(),
        )
        .with_inserted_attribute(Mesh::ATTRIBUTE_POSITION, vec![[0_f32; 3]; 3])
        .with_inserted_attribute(Mesh::ATTRIBUTE_COLOR, vec![[0_f32; 4]; 3])
        .with_inserted_attribute(Mesh::ATTRIBUTE_UV_0, vec![[0_f32; 2]; 3]),
    );
    commands.spawn((
        Mesh3d(mesh.clone()),
        MeshMaterial3d(material),
        NoFrustumCulling,
    ));
    commands.insert_resource(Batch(mesh));
}
type Rgba = [f32; 4];
struct Particle {
    p: Vec3,
    x: Vec3,
    y: Vec3,
    tile: u8,
    color: Rgba,
    depth: f32,
}
struct Spray {
    parts: Vec<Particle>,
    eye: Vec3,
    right: Vec3,
    up: Vec3,
    forward: Vec3,
    low: bool,
}
impl Spray {
    fn quad(&mut self, p: Vec3, x: Vec3, y: Vec3, tile: u8, color: Rgba) {
        let depth = (p - self.eye).dot(self.forward);
        if depth < 0.2 || color[3] < 0.008 || self.parts.len() >= if self.low { 1600 } else { 5200 }
        {
            return;
        }
        if ((p - self.eye).dot(self.right)).abs() > depth * 1.6 + 45.
            || ((p - self.eye).dot(self.up)).abs() > depth * 0.65 + 45.
        {
            return;
        }
        self.parts.push(Particle {
            p,
            x,
            y,
            tile,
            color,
            depth,
        });
    }
    fn ball(&mut self, p: Vec3, r: f32, tile: u8, angle: f32, color: Rgba) {
        let (s, c) = angle.sin_cos();
        self.quad(
            p,
            (self.right * c + self.up * s) * r,
            (self.up * c - self.right * s) * r,
            tile,
            color,
        );
    }
    fn line(&mut self, a: Vec3, b: Vec3, width: f32, color: Rgba) {
        let x = (b - a) * 0.5;
        self.quad(
            (a + b) * 0.5,
            x,
            x.cross(self.forward).normalize_or_zero() * width,
            3,
            color,
        );
    }
    fn shot(&mut self, c: &Cue, side: usize) {
        if c.target & (1 << side) == 0 {
            return;
        }
        let a = Vec3::from(c.from);
        let b = Vec3::from(c.to);
        let dir = (b - a).normalize_or_zero();
        let t = c.age;
        let size = c.size;
        let zoom = (b.distance(self.eye) / 320.).clamp(1., 4.);
        let rand = |i: u32| hash(c.seed.wrapping_mul(57).wrapping_add(i));
        if c.source & (1 << side) != 0 {
            if c.repair {
                for j in 0..3 {
                    let f = t * 2.7 - j as f32 * 0.18;
                    if (0.0..=1.).contains(&f) {
                        self.ball(a.lerp(b, f), 1.6 * zoom, 0, 0., [0.13, 1., 0.6, 0.94]);
                    }
                }
            } else {
                if t < 0.1 {
                    let f = 1. - t * 10.;
                    self.ball(a, size * 6. * zoom, 0, 0., [1., 0.22, 0.015, f]);
                    self.ball(a, size * 2.8 * zoom, 0, 0., [1., 0.96, 0.65, f]);
                    self.line(
                        a - dir,
                        a + dir * (2. + size * 2.),
                        size * 0.9 * zoom,
                        [1., 0.7, 0.21, f],
                    );
                }
                if t < c.flight {
                    let tip = a.lerp(b, t / c.flight);
                    let tail = a.lerp(b, (t / c.flight - 0.22).max(0.));
                    self.line(tail, tip, 0.45 * size * zoom, [1., 0.34, 0.025, 0.96]);
                    self.line(tail.lerp(tip, 0.3), tip, 0.14 * zoom, [1., 0.98, 0.65, 1.]);
                    self.ball(tip, 1.1 * zoom, 0, 0., [1., 0.8, 0.28, 1.]);
                }
                if t < 0.85 {
                    self.ball(
                        a + dir * t * 3. + Vec3::Y * t * 2.,
                        (1. + t * 3.) * size,
                        1,
                        t,
                        [0.65, 0.57, 0.45, (0.85 - t) * 0.63],
                    );
                }
            }
        }
        let t = t - c.flight;
        if t < 0. {
            return;
        }
        if c.repair {
            self.ball(b, 3. * zoom, 0, 0., [0.08, 1., 0.45, (0.6 - t) * 0.9]);
            return;
        }
        let r = if c.wreck { 5.8 } else { size * 1.35 };
        if t < 0.38 {
            let f = 1. - t / 0.38;
            self.ball(b, r * 2.7 * zoom, 0, 0., [1., 0.23, 0.015, f]);
            self.ball(b, r * 2. * zoom, 0, 0., [1., 0.91, 0.56, f]);
            if !c.air {
                self.quad(
                    b - Vec3::Y * 1.9,
                    Vec3::X * r * (0.8 + t * 7.),
                    Vec3::Z * r * (0.8 + t * 7.),
                    2,
                    [0.9, 0.6, 0.26, f * 0.8],
                );
            }
        }
        if t < 1. {
            let count = if self.low {
                4
            } else if c.wreck {
                26
            } else {
                9
            };
            for i in 0..count {
                let angle = rand(i * 4) * 6.283185;
                let life = 0.22 + rand(i * 4 + 1) * if c.wreck { 0.73 } else { 0.3 };
                if t > life {
                    continue;
                }
                let speed = 5. + rand(i * 4 + 2) * r * 3.4;
                let v = Vec3::new(angle.sin(), rand(i * 4 + 3) * 1.45, angle.cos()) * speed;
                let path = |q: f32| b + v * q - Vec3::Y * 15. * q * q;
                let p = path(t);
                if p.y < b.y - 2. {
                    continue;
                }
                self.line(
                    path((t - 0.06).max(0.)),
                    p,
                    0.14 * zoom,
                    [1., 0.61, 0.12, 1. - t / life],
                );
                self.ball(p, 0.38 * zoom, 0, 0., [1., 0.86, 0.38, 1. - t / life]);
            }
        }
        if c.wreck && t < 0.92 {
            for j in 0..if self.low { 4 } else { 12 } {
                let f = t - j as f32 * 0.012;
                if f < 0. {
                    continue;
                }
                let phase = (f / 0.8).min(1.);
                let ang = rand(301 + j) * std::f32::consts::TAU;
                let dist = (0.8 + rand(360 + j) * 4.7) * (1. - (-f * 13.).exp());
                let p = b + Vec3::new(
                    ang.cos() * dist,
                    f * (5. + rand(320 + j) * 9.),
                    ang.sin() * dist,
                ) - self.forward * 3.2;
                let radius = (1.9 + rand(380 + j) * 3.) * (1. + phase * 0.6);
                self.ball(
                    p,
                    radius,
                    1,
                    ang + f,
                    [1., 0.055 + 0.21 * (1. - phase), 0.005, 0.96 * (1. - phase)],
                );
                self.ball(
                    p - self.forward * 0.6,
                    radius * 0.86,
                    0,
                    ang,
                    [1., 0.77, 0.12, (1. - phase) * 0.98],
                );
            }
        }
        let life = if c.wreck { 6.5 } else { 1.1 };
        if t >= life {
            return;
        }
        let n = if c.wreck {
            if self.low {
                9
            } else {
                24
            }
        } else if self.low {
            1
        } else {
            4
        };
        for i in 0..n {
            let f = t - i as f32 / n as f32 * life * 0.48;
            if f < 0. {
                continue;
            }
            let angle = rand(i + 132) * 6.283185;
            let p = b + Vec3::new(
                angle.cos() * r * 0.63 + f * 1.45,
                f * (2.8 + rand(i + 101) * 2.1),
                angle.sin() * r * 0.65 + f * 0.55,
            );
            let opacity = (1. - t / life) * (1. - f / life);
            let radius = (0.62 + rand(i + 230) * 0.53) * r + f * 1.8;
            let gray = if c.wreck {
                0.045 + 0.13 * (f / life)
            } else {
                0.35
            };
            self.ball(
                p,
                radius,
                1,
                angle + f * 0.45,
                [gray, gray * 0.91, gray * 0.82, opacity * 0.9],
            );
            if f < 0.73 && t < life * 0.52 {
                let hot = 1. - f / 0.73;
                self.ball(
                    p - self.forward * r * 0.33,
                    radius * hot * 1.45,
                    1,
                    angle - f,
                    [1., 0.04 + hot * 0.29, 0.007, hot * opacity],
                );
                self.ball(
                    p - self.forward * r * 0.46,
                    radius * hot,
                    0,
                    angle,
                    [1., 0.77, 0.13, hot],
                );
            }
        }
    }
}
pub fn draw(
    state: Res<State>,
    data: Res<Data>,
    batch: Res<Batch>,
    mut meshes: ResMut<Assets<Mesh>>,
    camera: Query<&Transform, With<Camera3d>>,
    mut had: Local<bool>,
) {
    let tr = camera.single();
    let mut fx = Spray {
        parts: Vec::new(),
        eye: tr.translation,
        forward: *tr.forward(),
        right: *tr.right(),
        up: *tr.up(),
        low: state.low,
    };
    if let Some(game) = &state.game {
        for cue in game.cues.iter().rev() {
            fx.shot(cue, state.side);
        }
        if !game.deploy() && state.eye.dist < 600. {
            for u in &game.units {
                if u.passenger != 0 || u.house.is_some() || !game.visible(&data, state.side, u) {
                    continue;
                }
                let p = anchor(&data, u);
                let dir = Vec3::new(u.yaw.cos(), 0., u.yaw.sin());
                let clock = -game.time + hash(u.id) * 11.;
                if u.k() != 1 && u.hp < u.card(&data).hp * 0.42 {
                    for i in 0..if state.low { 4 } else { 10 } {
                        let f = (clock * 0.52 + i as f32 / 10.).rem_euclid(1.);
                        let position = p - dir * 1.6
                            + Vec3::new(f * 3., 1.4 + f * 10., (clock + f * 3.).sin() * f);
                        fx.ball(
                            position,
                            1.35 + f * 3.,
                            1,
                            f * 3. + i as f32,
                            [0.055, 0.048, 0.04, 0.9 * (1. - f)],
                        );
                        if u.hp < u.card(&data).hp * 0.19 && f < 0.24 {
                            fx.ball(position, 1.7, 0, 0., [1., 0.19, 0.008, 1. - f * 4.]);
                        }
                    }
                }
                if !state.low && u.k() < 6 && u.k() != 1 && u.dist(u.a, u.b) > 1. {
                    for i in 0..6 {
                        let f = (clock * 1.8 + i as f32 / 6.).rem_euclid(1.);
                        let mut pt = p - dir * (4. + 12. * f)
                            + Vec3::new(dir.z, 0., -dir.x)
                                * (if i % 2 == 0 { 1. } else { -1. })
                                * 1.5;
                        pt.y = data.height(pt.x, pt.z) + 0.48 + f;
                        fx.ball(
                            pt,
                            1.2 + f * 2.7,
                            1,
                            i as f32 + f,
                            [0.49, 0.36, 0.19, 0.46 * (1. - f)],
                        );
                    }
                }
            }
        }
    }
    if fx.parts.is_empty() && !*had {
        return;
    }
    *had = !fx.parts.is_empty();
    fx.parts
        .sort_unstable_by(|a, b| b.depth.total_cmp(&a.depth));
    let n = fx.parts.len() * 6;
    let mut pos = Vec::with_capacity(n);
    let mut colors = Vec::with_capacity(n);
    let mut uv = Vec::with_capacity(n);
    for q in fx.parts {
        for (a, b) in [
            (-1., -1.),
            (-1., 1.),
            (1., 1.),
            (-1., -1.),
            (1., 1.),
            (1., -1.),
        ] {
            pos.push((q.p + q.x * a + q.y * b).to_array());
            colors.push(q.color);
            uv.push([(q.tile as f32 + 0.5 + 0.49 * a) * 0.25, 0.5 + b * 0.49]);
        }
    }
    if pos.is_empty() {
        pos.resize(3, [0.; 3]);
        colors.resize(3, [0.; 4]);
        uv.resize(3, [0.; 2]);
    }
    let mesh = meshes.get_mut(&batch.0).unwrap();
    mesh.insert_attribute(Mesh::ATTRIBUTE_POSITION, pos);
    mesh.insert_attribute(Mesh::ATTRIBUTE_COLOR, colors);
    mesh.insert_attribute(Mesh::ATTRIBUTE_UV_0, uv);
}
