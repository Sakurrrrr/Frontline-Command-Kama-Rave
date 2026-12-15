use bevy::prelude::*;
use std::io::Read;
pub const ARMIES: [&str; 7] = [
    "Татарстан",
    "Украина",
    "РФ",
    "США",
    "Германия",
    "Франция",
    "Польша",
];
pub const ROLES: [&str; 8] = [
    "Разведка",
    "Пехота",
    "Танки",
    "Поддержка",
    "Ремонт",
    "Транспорт",
    "Вертолёты",
    "Авиация",
];
pub const WORLD: f32 = 4. / 3.;

pub fn site(x: f32, z: f32) -> (f32, f32) {
    (
        x + if x < WIDTH / 2. { -115. } else { 115. },
        z + if z > HEIGHT / 2. { -94. } else { 94. },
    )
}
pub fn built_up(x: f32, z: f32) -> bool {
    POINTS.iter().any(|&(a, b, _)| {
        let (u, v) = site(a, b);
        (x - u).abs() < 61. && (z - v).abs() < 44.
    })
}
pub const WIDTH: f32 = 4800.;
pub const HEIGHT: f32 = 2400.;
pub const LANES: [f32; 3] = [320. * WORLD, 1200., 1480. * WORLD];
pub const POINTS: [(f32, f32, &str); 12] = [
    (1367., 640., "FEODOR"),
    (1367., 1760., "CENTER"),
    (2400., 640., "GREGORY"),
    (2400., 1760., "BORIS"),
    (3433., 640., "CHARITON"),
    (3433., 1760., "ANNA"),
    (510., LANES[0], "ВВОД A"),
    (510., LANES[1], "ВВОД B"),
    (510., LANES[2], "ВВОД C"),
    (4290., LANES[0], "ВВОД D"),
    (4290., LANES[1], "ВВОД E"),
    (4290., LANES[2], "ВВОД F"),
];
pub fn squad(model: usize) -> usize {
    10 + model % 3 + 3 * (model % 48 / 24)
}
pub const SCALE: [f32; 8] = [0.34, 0.34, 0.44, 0.45, 0.4, 0.4, 0.74, 0.79];
pub struct Slot {
    pub title: String,
    pub power: f32,
    pub range: f32,
    pub delay: f32,
}
pub struct Card {
    pub name: String,
    pub transport: String,
    pub cost: i32,
    pub hp: f32,
    pub speed: f32,
    pub armor: f32,
    pub vision: f32,
    pub slots: Vec<Slot>,
}
pub struct Shape {
    pub points: Vec<Vec3>,
    pub faces: Vec<[usize; 4]>,
}
pub struct Instance {
    pub kind: usize,
    pub pos: Vec3,
    pub size: f32,
}
pub struct Geometry {
    pub pixels: Vec<u8>,
    pub scenery: Vec<Shape>,
    pub instances: Vec<Instance>,
    pub roads: Vec<Shape>,
    pub models: Vec<Shape>,
}
pub type Home = (f32, f32, f32, u8, [u8; 3]);
pub type Points = [(f32, f32, &'static str); 12];
#[derive(Resource)]
pub struct Data {
    pub map: usize,
    pub width: f32,
    pub height: f32,
    pub points: Points,
    pub surface: Vec<u8>,
    pub homes: Vec<Home>,
    pub cards: Vec<Card>,
    pub ground: Vec<f32>,
    pub blocks: Vec<Vec<crate::quarters::Lot>>,
    pub quarters: Vec<[f32; 3]>,
    pub woods: Vec<bool>,
    pub mini: Vec<u8>,
}
struct Reader<'a>(&'a [u8]);
impl Reader<'_> {
    fn take(&mut self, n: usize) -> &[u8] {
        let (a, b) = self.0.split_at(n);
        self.0 = b;
        a
    }
    fn n(&mut self) -> usize {
        u32::from_le_bytes(self.take(4).try_into().unwrap()) as usize
    }
    fn f(&mut self) -> f32 {
        f32::from_bits(self.n() as u32)
    }
    fn text(&mut self) -> String {
        let n = self.n();
        String::from_utf8(self.take(n).to_vec()).unwrap()
    }
    fn shape(&mut self) -> Shape {
        let points = (0..self.n())
            .map(|_| Vec3::new(self.f(), self.f(), self.f()))
            .collect();
        let faces = (0..self.n())
            .map(|_| [self.n(), self.n(), self.n(), self.n()])
            .collect();
        Shape { points, faces }
    }
}
impl Data {
    pub fn load() -> (Self, Geometry) {
        let mut raw = Vec::new();
        flate2::read::DeflateDecoder::new(&include_bytes!("../world.bin")[..])
            .read_to_end(&mut raw)
            .unwrap();
        let mut r = Reader(&raw);
        let mut cards: Vec<Card> = (0..336)
            .map(|_| Card {
                name: r.text(),
                transport: r.text(),
                cost: r.n() as i32,
                hp: r.n() as f32,
                speed: r.n() as f32,
                armor: r.n() as f32,
                vision: r.n() as f32,
                slots: (0..r.n())
                    .map(|_| Slot {
                        title: r.text(),
                        power: r.n() as f32,
                        range: r.n() as f32,
                        delay: r.f(),
                    })
                    .collect(),
            })
            .collect();
        for (i, label) in crate::scene::fleet::SHEET {
            cards[i].name = label.into();
            if i % 24 / 3 == 5 {
                cards[i - 12].transport = label.into();
            }
        }
        cards.push(Card {
            name: "КШМ • ШТАБ".into(),
            transport: String::new(),
            cost: 90,
            hp: 125.,
            speed: 54.,
            armor: 21.,
            vision: 245.,
            slots: vec![Slot {
                title: "Пулемёт".into(),
                power: 5.,
                range: 85.,
                delay: 1.3,
            }],
        });
        let pixels = r.take(3600 * 1800 * 4).to_vec();
        let mut mini = Vec::with_capacity(360 * 180 * 3);
        for y in 0..180 {
            for x in 0..360 {
                let i = ((y * 10 + 5) * 3600 + x * 10 + 5) * 4;
                mini.extend([pixels[i + 2], pixels[i + 1], pixels[i]]);
            }
        }
        let ground = (0..241 * 121).map(|_| r.f()).collect();
        // Skip legacy garrison anchors. The visible houses define the groups.
        let anchors = r.n();
        r.take(anchors * 12);
        let scenery = (0..19).map(|_| r.shape()).collect();
        let mut woods = vec![false; 3600 * 1800];
        let instances: Vec<_> = (0..r.n())
            .filter_map(|_| {
                let kind = r.n();
                let x = r.f();
                let y = r.f();
                let z = r.f();
                let size = r.f();
                if kind < 12 && built_up(x * WORLD, y * WORLD) {
                    return None;
                }
                if kind < 12 {
                    let radius = (size * 7.8) as i32;
                    for a in -radius..=radius {
                        for b in -radius..=radius {
                            if a * a + b * b <= radius * radius {
                                woods[((y as i32 + b) * 3600 + x as i32 + a) as usize] = true;
                            }
                        }
                    }
                }
                Some(Instance {
                    kind,
                    pos: Vec3::new(x * WORLD, z, y * WORLD),
                    size,
                })
            })
            .collect();
        let roads = (0..r.n())
            .map(|_| {
                let mut road = r.shape();
                for p in &mut road.points {
                    p.x *= WORLD;
                    p.z *= WORLD;
                }
                road
            })
            .collect();
        let models = (0..345).map(|_| r.shape()).collect();
        assert!(r.0.is_empty());
        let mut data = Self {
            cards,
            ground,
            quarters: vec![],
            blocks: vec![],
            map: 0,
            width: WIDTH,
            height: HEIGHT,
            points: POINTS,
            surface: vec![],
            homes: vec![],
            woods,
            mini,
        };
        data.group_houses(
            instances
                .iter()
                .filter(|o| (12..18).contains(&o.kind))
                .map(|o| {
                    crate::quarters::Lot::new(
                        o.pos.x,
                        o.pos.z,
                        0.,
                        14. * o.size,
                        8. * o.size,
                        9. * o.size,
                    )
                })
                .collect(),
        );
        (
            data,
            Geometry {
                pixels,
                scenery,
                instances,
                roads,
                models,
            },
        )
    }
    pub fn height(&self, x: f32, y: f32) -> f32 {
        let n = self.grid();
        let stride = n + 1;
        let x = (x * n as f32 / self.width).clamp(0., n as f32 - 0.001);
        let y =
            (y * self.grid_rows() as f32 / self.height).clamp(0., self.grid_rows() as f32 - 0.001);
        let i = y as usize * stride + x as usize;
        let z = &self.ground[i..];
        let (a, b) = (x.fract(), y.fract());
        if a > b {
            z[0] + a * (z[1] - z[0]) + b * (z[stride + 1] - z[1])
        } else {
            z[0] + b * (z[stride] - z[0]) + a * (z[stride + 1] - z[stride])
        }
    }
    pub fn grid(&self) -> usize {
        if self.map == 1 {
            480 - crate::maps::CUT_CELLS
        } else {
            240
        }
    }
    pub fn grid_rows(&self) -> usize {
        if self.map == 1 {
            240
        } else {
            120
        }
    }
    pub fn pixel_rows(&self) -> usize {
        if self.map == 1 {
            2700
        } else {
            1800
        }
    }
    pub fn pixels(&self) -> usize {
        if self.map == 1 {
            5400 - crate::maps::CUT_PIXELS
        } else {
            3600
        }
    }
    pub fn index(&self, x: f32, y: f32) -> usize {
        let w = self.pixels();
        (y * self.pixel_rows() as f32 / self.height).clamp(0., (self.pixel_rows() - 1) as f32)
            as usize
            * w
            + (x * w as f32 / self.width).clamp(0., (w - 1) as f32) as usize
    }
    pub fn forest(&self, x: f32, y: f32) -> bool {
        if self.map != 0 {
            return self.surface[self.index(x, y)] == 4;
        }
        self.woods
            .get((y / WORLD) as usize * 3600 + (x / WORLD) as usize)
            .copied()
            .unwrap_or(false)
    }
}
pub fn valid(d: &[usize]) -> bool {
    (6..=40).contains(&d.len())
        && d.iter()
            .enumerate()
            .all(|(i, &n)| n < 48 && !d[..i].contains(&n))
        && d.iter().any(|i| i % 24 < 18)
        && d.iter().map(|i| i % 3 + 1).sum::<usize>() <= 60
}
pub fn presets() -> [Vec<usize>; 3] {
    [
        vec![1, 4, 7, 10, 3, 13],
        vec![24, 2, 4, 15, 20, 12],
        vec![0, 27, 5, 31, 21, 37],
    ]
}
pub struct Decks {
    pub decks: [[Vec<usize>; 3]; 7],
    pub active: [usize; 7],
    path: std::path::PathBuf,
}
impl Decks {
    pub fn load() -> Self {
        let dir = std::env::var_os("LOCALAPPDATA")
            .map(std::path::PathBuf::from)
            .unwrap_or_default()
            .join("FrontlineCommand");
        let path = dir.join("decks-rust.txt");
        let mut s = Self {
            decks: std::array::from_fn(|_| presets()),
            active: [0; 7],
            path,
        };
        let text = std::fs::read_to_string(&s.path)
            .or_else(|_| std::fs::read_to_string(dir.join("decks.txt")))
            .unwrap_or_default();
        for line in text.trim_start_matches('\u{feff}').lines() {
            if let Ok(v) = line
                .split_whitespace()
                .map(str::parse::<usize>)
                .collect::<Result<Vec<_>, _>>()
            {
                if v.len() > 3 && v[0] < 7 && v[1] < 3 && valid(&v[3..]) {
                    s.decks[v[0]][v[1]] = v[3..].to_vec();
                    if v[2] == 1 {
                        s.active[v[0]] = v[1];
                    }
                }
            }
        }
        s
    }
    pub fn current(&self, a: usize) -> Vec<usize> {
        self.decks[a][self.active[a]].clone()
    }
    pub fn save(&self) -> std::io::Result<()> {
        std::fs::create_dir_all(self.path.parent().unwrap())?;
        let mut text = String::new();
        for a in 0..7 {
            for j in 0..3 {
                text += &format!(
                    "{} {} {} {}\n",
                    a,
                    j,
                    (self.active[a] == j) as usize,
                    self.decks[a][j]
                        .iter()
                        .map(usize::to_string)
                        .collect::<Vec<_>>()
                        .join(" ")
                );
            }
        }
        let tmp = self.path.with_extension("tmp");
        std::fs::write(&tmp, text)?;
        std::fs::rename(tmp, &self.path)
    }
}
