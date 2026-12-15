//! Cached, game-scale vehicle meshes. Local +X is forward, Y up.
use super::*;
pub const SHEET: [(usize, &str); 16] = [
    (150, "M1A2 SEP v3 Abrams"),
    (159, "M2A4 Bradley"),
    (161, "Stryker Dragoon"),
    (144, "JLTV"),
    (145, "M-ATV"),
    (104, "Т-90М «Прорыв»"),
    (102, "Т-72Б3М"),
    (103, "Т-14 «Армата»"),
    (111, "БМП-3"),
    (113, "БТР-82А"),
    (54, "Т-64БВ"),
    (55, "Т-72Б3 • ТРОФЕЙ"),
    (63, "БМП-2"),
    (65, "БТР-80М"),
    (7, "Т-72Б3 «Идель»"),
    (17, "БМП-3 «Кабан»"),
];
const BLACK: usize = 0x232422;
const STEEL: usize = 0x46453e;
const GLASS: usize = 0x344c58;
const IVORY: usize = 0xfff9e3;
const RED: usize = 0xbf3422;
const SIDES: [f32; 2] = [-1., 1.];
pub fn split(m: usize) -> bool {
    matches!(m % 24 / 3, 2 | 3) || matches!(m, 17 | 63 | 65 | 111 | 113 | 159 | 161 | 144 | 145)
}
fn paint(m: usize) -> usize {
    match m {
        7 | 17 => 0x45623e,
        150 => 0x928669,
        161 => 0x767453,
        144 | 145 | 159 => 0xd6b781,
        _ => [
            0x627058, 0x948659, 0x626743, 0xb7a078, 0x53624d, 0x707351, 0x737352,
        ][m / 48],
    }
}
impl Builder {
    fn turn(&mut self, from: usize, p: [f32; 3], q: Quat) {
        let v = Vec3::from_array(p);
        for a in &mut self.mesh.points[from..] {
            *a = v + q * (*a - v);
        }
    }
    pub(super) fn slat(&mut self, p: [f32; 3], s: [f32; 3], angle: f32, c: usize) {
        let i = self.mesh.points.len();
        self.block(p, s, c);
        self.turn(i, p, Quat::from_rotation_z(angle));
    }
    pub(super) fn round(&mut self, p: [f32; 3], r: f32, w: f32, axle: bool, c: usize) {
        let i = self.mesh.points.len();
        let [x, y, z] = p;
        self.drum(x, y - w * 0.5, z, r, w, c);
        self.turn(
            i,
            p,
            if axle {
                Quat::from_rotation_x(std::f32::consts::FRAC_PI_2)
            } else {
                Quat::from_rotation_z(-std::f32::consts::FRAC_PI_2)
            },
        );
    }
    // Loft octagonal cross sections with a separate bevel at each station.
    pub(super) fn shell(&mut self, rings: &[[f32; 5]], c: usize) {
        let s = &mut self.mesh;
        for (k, &[y, x, l, w, d]) in rings.iter().enumerate() {
            let base = s.points.len();
            for (a, b) in [
                (l - d, -w),
                (l, d - w),
                (l, w - d),
                (l - d, w),
                (d - l, w),
                (-l, w - d),
                (-l, d - w),
                (d - l, -w),
            ] {
                s.points.push(Vec3::new(x + a, y, b));
            }
            if k > 0 {
                for j in 0..8 {
                    let a = base + j;
                    let b = base + (j + 1) % 8;
                    s.faces.extend([[a - 8, b - 8, b, c], [b, a, a - 8, c]]);
                }
            }
            if k == 0 || k + 1 == rings.len() {
                for j in 1..7 {
                    s.faces.push([base, base + j, base + j + 1, c]);
                }
            }
        }
    }
    fn wheels(&mut self, tracked: bool, n: usize, w: f32, c: usize) {
        let r = if tracked { 1.22 } else { 1.87 };
        for side in SIDES {
            let z = side * (w - 0.94);
            if tracked {
                self.block([0., 1.62, z], [18.6, 3.04, 1.97], BLACK);
                for j in 0..31 {
                    self.block([j as f32 * 0.6 - 9., 0.14, z], [0.52, 0.23, 2.1], STEEL);
                }
                for end in SIDES {
                    self.slat(
                        [9.39 * end, 1.88, z],
                        [0.54, 3.02, 2.04],
                        -0.48 * end,
                        STEEL,
                    );
                    for i in 0..6 {
                        let t = i as f32 * 0.46;
                        self.slat(
                            [(9.03 + t * 0.49) * end, 0.65 + t, z],
                            [0.33, 0.23, 2.13],
                            -0.48 * end,
                            BLACK,
                        );
                    }
                }
            }
            for j in 0..n {
                let x = (j as f32 / (n - 1) as f32 - 0.5)
                    * if n == 2 {
                        12.2
                    } else if n == 3 {
                        14.1
                    } else {
                        15.6
                    };
                let x = if n == 3 && j == 1 { -2.95 } else { x };
                let y = r + 0.12;
                for i in 0..8 {
                    let t = i as f32 * std::f32::consts::FRAC_PI_4;
                    self.block(
                        [
                            x + r * 0.46 * t.cos(),
                            y + r * 0.46 * t.sin(),
                            z + side * 1.12,
                        ],
                        [0.12, 0.12, 0.085],
                        0x968974,
                    );
                }
                for (rad, depth, offset, col) in [
                    (1., 1.82, 0., BLACK),
                    (0.84, 0.24, 0.89, if tracked { c } else { 0x33332f }),
                    (0.57, 0.16, 1.03, c),
                    (0.35, 0.1, 1.14, STEEL),
                    (0.22, 0.15, 1.21, c),
                ] {
                    self.round([x, y, z + side * offset], r * rad, depth, true, col);
                }
                if !tracked {
                    for a in 0..20 {
                        let t = a as f32 * std::f32::consts::TAU / 20.;
                        self.slat(
                            [x + r * t.cos(), y + r * t.sin(), z],
                            [0.17, 0.37, 1.75],
                            t,
                            0x363531,
                        );
                    }
                    self.block([x, 4.02, z], [4.58, 0.22, 2.24], c);
                }
            }
        }
    }
    fn cab(&mut self, m: usize, c: usize, light: bool, w: f32) {
        let variant = (m % 3 + 3 * (m % 48 / 24)) as f32;
        let front = if light {
            3.2 + variant * 0.26
        } else if matches!(m / 48, 0 | 4 | 5) {
            9.1
        } else {
            5.85 + variant * 0.32
        };
        let back = if light {
            -4.6 + variant * 0.26
        } else {
            front - 5.35 - variant * 0.17
        };
        let l = (front - back) * 0.5;
        let x = front - l;
        let h = if m == 145 {
            8.85
        } else if light {
            8.12
        } else {
            9.25
        };
        self.shell(
            &[
                [1.58, 0., 8.7, 1.95, 0.5],
                [3.1, 0., 9.2, w - 1.08, 0.72],
                [4.72, 0., 9.15, w - 1.12, 0.6],
            ],
            c,
        );
        self.shell(
            &[
                [3.48, x, l, w - 0.68, 0.51],
                [h - 2.8, x, l, w - 0.65, 0.4],
                [h, x - 0.35, l - 0.54, w - 1., 0.36],
            ],
            c,
        );
        self.block([x - 0.35, h, 0.], [l * 2. - 0.74, 0.19, w * 2. - 1.69], c);
        if front < 8. {
            for j in 0..7 {
                self.block(
                    [front + 0.38 + j as f32 * 0.29, 4.76, 0.],
                    [0.16, 0.1, 2.77],
                    STEEL,
                );
            }
        }
        self.block([9.21, 3.81, 0.], [0.19, 1.72, 4.3], BLACK);
        for i in 0..8 {
            self.block([9.35, 3.86, i as f32 * 0.52 - 1.82], [0.14, 1.54, 0.19], c);
        }
        self.block([9.24, 2.64, 0.], [0.65, 0.53, w * 1.83], STEEL);
        for side in SIDES {
            let z = side * (w - 0.53);
            self.slat(
                [front - 0.44, h - 1.41, side * (w - 1.55) * 0.5],
                [0.22, 2.33, w - 1.53],
                0.31,
                BLACK,
            );
            self.slat(
                [front - 0.35, h - 1.41, side * (w - 1.55) * 0.5],
                [0.19, 2.05, w - 1.85],
                0.31,
                GLASS,
            );
            self.block([9.23, 3.96, side * 2.83], [0.34, 0.72, 0.86], STEEL);
            self.round([9.45, 3.96, side * 2.83], 0.29, 0.15, false, 0xffe6ac);
            self.block(
                [front - 0.82, h - 2., z + side * 0.49],
                [0.14, 0.16, 1.65],
                BLACK,
            );
            self.block(
                [front - 0.82, h - 1.8, z + side * 1.23],
                [0.41, 1.14, 0.39],
                STEEL,
            );
            let count = if light { 2 } else { 1 };
            let span = (2. * l - 0.8) / count as f32;
            for j in 0..count {
                let a = back + 0.31 + span * (j as f32 + 0.5);
                self.block([a, h - 3.45, z], [span - 0.12, 2.3, 0.23], STEEL);
                self.block([a, h - 3.45, z + side * 0.09], [span - 0.27, 2.13, 0.19], c);
                self.block(
                    [a - 0.77, h - 2.95, z + side * 0.24],
                    [0.75, 0.15, 0.17],
                    BLACK,
                );
                self.block(
                    [a - 0.24, h - 1.46, z - side * 0.2],
                    [span - 1., 1.92, 0.38],
                    BLACK,
                );
                self.block([a - 0.24, h - 1.46, z], [span - 1.28, 1.64, 0.09], GLASS);
            }
            self.block([x, 3.32, z], [2. * l, 0.26, 1.04], STEEL);
        }
        if m % 24 / 3 == 4 {
            self.block([x, h + 0.38, 0.], [0.42, 0.23, 5.75], BLACK);
            for side in SIDES {
                self.block([x, h + 0.65, side * 2.35], [0.55, 0.44, 0.84], 0xfa9b1d);
            }
        }
        let length = back + 9.36;
        let mid = back - length * 0.5 - 0.25;
        let height = if light {
            6.05
        } else if m % 24 / 3 == 4 {
            9.35
        } else {
            8.68
        };
        self.shell(
            &[
                [4., mid, length * 0.5, w - 0.5, 0.2],
                [height - 0.76, mid, length * 0.5, w - 0.5, 0.24],
                [height, mid, length * 0.5, w - 1.14, 0.2],
            ],
            if light { c } else { 0x767054 },
        );
        for j in 0..6 {
            let a = mid + length * (j as f32 * 0.18 - 0.45);
            for side in SIDES {
                self.block(
                    [a, (height + 4.) * 0.5, side * (w - 0.48)],
                    [0.15, height - 4.9, 0.21],
                    STEEL,
                );
            }
            self.block([a, height, 0.], [0.14, 0.1, 2. * w - 2.3], STEEL);
        }
        if !light {
            self.drum(x - 0.5, h, 0., 1.42, 0.24, STEEL);
        }
    }

    fn armor(&mut self, m: usize, c: usize, w: f32, h: f32) {
        let wheel = matches!(m, 65 | 113 | 161);
        let low = if wheel { 4.13 } else { 2.83 };
        let slope = match m {
            103 => 5.3,
            111 | 63 | 17 => 4.65,
            150 => 3.65,
            159 => 2.06,
            65 | 113 => 3.12,
            _ => 2.45,
        };
        self.shell(
            &[
                [1.31, -0.42, 8.35, w - 2., 0.84],
                [low, -0.16, 10.48, w - 0.31, 0.92],
                [
                    h - 0.23,
                    -1.23 - (slope - 2.45) * 0.5,
                    9.1 - (slope - 2.45) * 0.5,
                    w - 0.79,
                    0.91,
                ],
                [
                    h,
                    -1.34 - (slope - 2.45) * 0.5,
                    8.81 - (slope - 2.45) * 0.5,
                    w - 1.,
                    0.8,
                ],
            ],
            c,
        );
        for side in SIDES {
            let z = side * w;
            self.block(
                [-0.5, (low + h) * 0.5 - 0.21, z - side * 0.56],
                [18.91, h - low, 0.89],
                STEEL,
            );
            for j in 0..6 {
                let t = (j as f32 + 0.5) / 6.;
                let angle = -(h - 0.23 - low).atan2(slope);
                let col = match (m, j) {
                    (7 | 17, 0 | 1) => RED,
                    (7 | 17, 2 | 3) => IVORY,
                    (55, 1 | 3 | 5) => IVORY,
                    _ => c,
                };
                self.slat(
                    [
                        10.32 - slope * t,
                        low + (h - 0.23 - low) * t + 0.063,
                        side * 1.59,
                    ],
                    [slope / angle.cos() / 6. - 0.03, 0.14, 3.11],
                    angle,
                    col,
                );
            }
            self.block([-0.25, low, z - side * 0.84], [19.9, 0.26, 2.01], c);
            for i in 0..10 {
                let x = i as f32 * 1.89 - 8.94;
                let col = match (m, i) {
                    (7 | 17, 1 | 6 | 9) => IVORY,
                    (7 | 17, 2 | 7) => RED,
                    (_, _) if (m + i) % 4 == 0 => 0x686649,
                    _ => c,
                };
                self.block(
                    [x, (h + low) * 0.5 - 0.23, z],
                    [1.82, h - low + 0.12, 0.34],
                    col,
                );
                for k in [-0.71, 0.71] {
                    self.block(
                        [x + k, h - 0.59, z + side * 0.19],
                        [0.13, 0.14, 0.08],
                        STEEL,
                    );
                }
                if matches!(m, 104 | 54 | 159) {
                    for r in 0..2 {
                        let height = (h - low) * 0.43;
                        self.block(
                            [x, low + height * (r as f32 + 0.12), z + side * 0.22],
                            [1.71, height - 0.085, 0.22],
                            col,
                        );
                        self.block(
                            [x - 0.62, low + height * (r as f32 + 0.22), z + side * 0.35],
                            [0.12, 0.12, 0.07],
                            STEEL,
                        );
                    }
                }
                if m == 161 {
                    for j in 0..6 {
                        self.block(
                            [x, low + j as f32 * 0.39, z + side * 0.47],
                            [1.91, 0.068, 0.07],
                            0x38392e,
                        );
                    }
                    self.block([x, low + 0.95, z + side * 0.42], [0.1, 2.18, 0.24], STEEL);
                }
            }
            if m / 48 == 1 {
                for y in [low + 0.43, low + 0.94] {
                    self.block(
                        [-0.7, y, z + side * (if m == 54 { 0.38 } else { 0.2 })],
                        [13.2, 0.26, 0.06],
                        IVORY,
                    );
                }
            }
            if m == 17 {
                self.crest(z + side * 0.24);
            }
            self.block(
                [8.87, low + 0.58, side * (w - 1.11)],
                [1.21, 0.85, 1.42],
                STEEL,
            );
            for i in [-0.32, 0.32] {
                self.round(
                    [9.51, low + 0.6, side * (w - 1.11) + i],
                    0.24,
                    0.15,
                    false,
                    0xffe6b1,
                );
            }
            for j in 0..9 {
                self.block(
                    [-9.66 + j as f32 * 0.38, h + 0.05, side * 2.06],
                    [0.24, 0.11, 2.34],
                    STEEL,
                );
            }
            self.block([-5.96, h + 0.02, side * (w - 1.47)], [3.2, 0.47, 0.86], c);
            for j in 0..7 {
                self.block(
                    [
                        5.51 - (slope - 2.45) + j as f32 * 0.29,
                        h + 0.04,
                        side * 1.72,
                    ],
                    [0.15, 0.095, 2.42],
                    STEEL,
                );
            }
        }
    }
    fn crest(&mut self, z: f32) {
        for (row, line) in [
            "     ##    ######",
            " ##   #########  ",
            "####  #######   #",
            "  ###########  ##",
            "   ############# ",
            "  ###     ###    ",
            " ## ##   ## ##   ",
        ]
        .iter()
        .enumerate()
        {
            for (i, v) in line.bytes().enumerate() {
                if v == b'#' {
                    self.block(
                        [
                            (8. - i as f32) * z.signum() * 0.26 - 1.41,
                            5.51 - row as f32 * 0.27,
                            z,
                        ],
                        [0.265, 0.28, 0.05],
                        IVORY,
                    );
                }
            }
        }
    }
    fn upper(&mut self, m: usize, c: usize, h: f32) {
        let (l, w, rise, cut, nose) = match m {
            144 => (1.31, 1.31, 1.47, 0.38, 3.),
            145 => (1.73, 1.42, 1.83, 0.41, 3.5),
            150 => (6.67, 4.35, 2.41, 1.43, 11.),
            159 => (3.52, 3.12, 2.85, 1., 7.),
            161 => (2.7, 2.32, 2.57, 0.79, 7.),
            104 => (5.71, 4.22, 2.18, 2.13, 12.),
            102 => (5.11, 4.04, 2.03, 2.45, 11.6),
            103 => (4.45, 3.1, 2.16, 1.45, 12.3),
            111 => (3.08, 2.92, 1.97, 1.64, 8.),
            113 => (2.17, 2., 2.15, 1.14, 5.4),
            54 => (4.73, 4.07, 2.14, 2.26, 11.),
            55 | 7 => (5.29, 4.13, 2.19, 2.17, 11.7),
            63 => (3.12, 2.66, 1.93, 1.61, 7.1),
            65 => (2.23, 2.25, 1.93, 1.32, 4.3),
            17 => (2.45, 2.27, 1.87, 0.88, 6.1),
            _ => (
                4.89 + (m / 48) as f32 * 0.23,
                4.14,
                2.05 + (m % 3) as f32 * 0.24,
                1.06 + (m % 3) as f32 * 0.45,
                10.6 + (m % 3) as f32 * 0.61,
            ),
        };
        let y = h + rise;
        self.drum(0., h - 0.12, 0., w * 0.84, 0.51, STEEL);
        self.shell(
            &[
                [h + 0.19, -0.45, l - 0.34, w - 0.38, cut],
                [h + 0.62, -0.49, l, w, cut],
                [y, -0.96, l * 0.8, w * 0.79, cut * 0.72],
            ],
            c,
        );
        if matches!(m, 104 | 159 | 150 | 161 | 7) {
            self.drum(-1.64, y + 0.24, 0., 0.74, 0.59, STEEL);
            self.block([-1.64, y + 1.02, 0.], [1.89, 0.83, 1.43], c);
            self.block([-0.65, y + 1.08, 0.], [0.18, 0.49, 1.14], GLASS);
            self.block([-1.6, y + 1.51, 0.], [2.14, 0.15, 1.61], STEEL);
        }
        if w > 2.65 {
            // Rear stowage basket and canvas rolls.
            for j in 0..3 {
                self.block(
                    [-l - 1.11, h + 0.62 + j as f32 * 0.42, 0.],
                    [0.12, 0.12, w * 1.52],
                    STEEL,
                );
            }
            for side in SIDES {
                self.block(
                    [-l - 0.64, h + 0.91, side * w * 0.74],
                    [1.08, 1.21, 0.13],
                    STEEL,
                );
                self.block(
                    [-l - 0.55, h + 0.57, side * w * 0.39],
                    [1.27, 0.16, w * 0.78],
                    STEEL,
                );
                self.round(
                    [-l - 0.42, h + 1.14, side * w * 0.36],
                    0.51,
                    w * 0.64,
                    true,
                    0x746347,
                );
                for k in [0.17, 0.54] {
                    self.round([-l - 0.42, h + 1.14, side * w * k], 0.54, 0.14, true, BLACK);
                }
                for j in 0..6 {
                    let t = j as f32 * std::f32::consts::TAU / 6.;
                    self.block(
                        [
                            -1. + t.cos() * w * 0.19,
                            y + 0.35,
                            side * w * 0.43 + t.sin() * w * 0.19,
                        ],
                        [0.11, 0.1, 0.12],
                        0x928975,
                    );
                }
            }
        }
        let r = if w > 3.5 { 0.34 } else { 0.19 };
        let end = l + nose - 0.7;
        for i in 0..4 {
            self.round(
                [l + nose * (0.14 + i as f32 * 0.19), h + rise * 0.51, 0.],
                r * 1.14,
                0.17,
                false,
                if m == 7 { IVORY } else { STEEL },
            );
        }
        for (x, len, rad, col) in [
            (l - 0.9, 2.1, 2.1 * r, STEEL),
            (l + nose * 0.5 - 0.86, nose, r, c),
            (end - 1.01, 1.67, r * 1.22, c),
            (end - 0.13, 0.31, r * 1.33, STEEL),
            (end + 0.04, 0.07, r * 0.86, BLACK),
        ] {
            self.round([x, h + rise * 0.51, 0.], rad, len, false, col);
        }
        if m == 111 {
            self.round(
                [l + 2.6, h + rise * 0.51, 0.51],
                6.9 * 0.017,
                6.9,
                false,
                STEEL,
            );
        }
        for side in SIDES {
            let z = side * w;
            self.drum(-1., y, side * w * 0.43, w * 0.264, 0.23, STEEL);
            self.drum(-1., y + 0.21, side * w * 0.43, w * 0.224, 0.12, c);
            self.block(
                [-l * 0.68, y + 0.88, side * w * 0.48],
                [0.061, 2.64 + (m % 3) as f32 * 0.44, 0.061],
                BLACK,
            );
            self.block(
                [-l * 0.68, y + 0.09, side * w * 0.48],
                [0.31, 0.45, 0.31],
                STEEL,
            );
            self.block([0.44, y + 0.27, side * w * 0.4], [0.77, 0.57, w * 0.47], c);
            self.block(
                [0.85, y + 0.3, side * w * 0.4],
                [0.09, 0.32, w * 0.36],
                GLASS,
            );
            if w > 3. && m != 103 {
                for j in 0..7 {
                    let x = (j as f32 - 3.) * (l - cut) * 0.28 - 0.49;
                    self.block(
                        [x, h + rise * 0.52, z],
                        [(l - cut) * 0.26, rise * 0.71, 0.42],
                        if m == 7 { IVORY } else { c },
                    );
                    if m == 7 {
                        self.slat(
                            [x, h + rise * 0.52, z + side * 0.23],
                            [0.55, 0.55, 0.08],
                            0.785,
                            RED,
                        );
                    }
                }
                for j in 0..5 {
                    let t = (j as f32 + 0.5) * 0.2;
                    let p = [
                        l - 0.45 - cut * t,
                        h + rise * 0.52,
                        side * (w - cut + cut * t),
                    ];
                    let start = self.mesh.points.len();
                    self.block(
                        p,
                        [0.52, 1.21, cut * 0.25],
                        if m == 7 && j % 2 == 0 { RED } else { c },
                    );
                    self.turn(start, p, Quat::from_rotation_y(side * 0.785));
                }
            }
        }
    }
}
pub fn custom(id: usize) -> Option<Shape> {
    if id >= 3000 || !(9..345).contains(&(id % 1000)) {
        return None;
    }
    let m = id % 1000 - 9;
    if super::kamaz::applies(m) {
        return Some(super::kamaz::build(m));
    }
    let k = m % 24 / 3;
    if matches!(k, 1 | 3 | 6 | 7) {
        return None;
    }
    let mut b = Builder {
        origin: Vec3::ZERO,
        mesh: empty(),
    };
    let c = match m {
        103 => 0x414f42,
        104 => 0x73704a,
        102 => 0x59633b,
        145 => 0xb09364,
        55 => 0x7d724d,
        _ => paint(m),
    };
    let armored = k == 2 || k == 5 && split(m);
    let tracked = armored && !matches!(m, 65 | 113 | 161);
    let w = if k == 2 {
        5.63
    } else if armored {
        4.93
    } else {
        4.21
    };
    let h = match m {
        144 => 8.12,
        145 => 8.85,
        159 => 6.88,
        161 => 6.45,
        113 | 65 => 6.03,
        17 | 63 | 111 => 5.78,
        _ => 5.04,
    };
    if id < 2000 {
        let count = if tracked {
            if matches!(m, 150 | 103) || m / 48 == 4 {
                7
            } else {
                6
            }
        } else if armored {
            4
        } else if k == 0 {
            2
        } else {
            3
        };
        b.wheels(tracked, count, w, c);
        if armored {
            b.armor(m, c, w, h);
        } else {
            b.cab(m, c, k == 0, w);
        }
    }
    if split(m) && id / 1000 != 1 {
        b.upper(m, c, h);
    }
    let (length, height, width) = match m {
        103 => (1.11, 0.88, 1.04),
        104 => (1., 1.05, 1.04),
        102 => (0.98, 0.96, 1.),
        144 => (0.92, 1., 1.04),
        145 => (0.97, 1.08, 1.09),
        63 | 111 => (1.02, 0.89, 1.),
        65 | 113 => (1.06, 0.91, 0.94),
        _ => (0.98 + 0.02 * (m % 3) as f32, 1., 1.),
    };
    for p in &mut b.mesh.points {
        if matches!(m, 65 | 113 | 103 | 111 | 63 | 17) && p.x > 5. && p.y > 4.22 && p.z.abs() > 3.3
        {
            p.x -= (p.x - 5.) * (p.y - 4.22).min(1.6) * 0.23;
        }
        *p *= Vec3::new(length, height, width);
    }
    Some(b.mesh)
}
