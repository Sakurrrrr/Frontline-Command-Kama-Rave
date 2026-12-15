//! Cab-over trucks for the RT roster. X points forward.
use super::{empty, Builder};
use crate::data::Shape;
use bevy::prelude::*;

pub fn applies(m: usize) -> bool {
    matches!(m, 12 | 13 | 15 | 16 | 36 | 39..=41)
}

pub fn build(m: usize) -> Shape {
    let mut b = Builder {
        origin: Vec3::ZERO,
        mesh: empty(),
    };
    let c = [0x576544, 0x435847, 0x707354][m % 3];
    let tyre = 0x202021;
    let frame = 0x363836;
    let steel = 0x62645c;
    let glass = 0x293d49;
    let long = matches!(m, 16 | 39 | 40);
    let shop = matches!(m, 12 | 13 | 36);
    let rear = if long { -13. } else { -10.5 };
    let len = 5. - rear;
    let mid = 5. - len / 2.;
    b.block([mid + 2., 2.55, 0.], [len + 5., 1.1, 5.2], frame);
    b.shell(
        &[
            [3.48, 8.35, 2.95, 3.54, 0.34],
            [6.62, 8.35, 2.95, 3.54, 0.34],
            [9.36, 8.1, 2.58, 3.42, 0.39],
            [9.62, 8.1, 2.43, 3.34, 0.38],
        ],
        c,
    );
    b.block([8.11, 9.43, 0.], [5.49, 0.16, 7.11], c);
    b.block([11.32, 5.12, 0.], [0.12, 2.41, 5.62], tyre);
    for i in 0..8 {
        b.block(
            [11.42, 4.12 + i as f32 * 0.28, 0.],
            [0.17, 0.095, 5.52],
            steel,
        );
    }
    b.block([11.55, 5.9, 0.], [0.16, 0.37, 1.96], 0xc7c8b7);
    b.block([11.23, 3.09, 0.], [1., 1.26, 7.66], frame);
    for x in [7.95, rear + 2.55, rear + 6.84] {
        b.round([x, 1.97, 0.], 0.49, 6.6, true, frame);
        for s in [-1., 1.] {
            for (r, w, z, t) in [
                (1.96, 1.27, 3.1, tyre),
                (1.2, 0.18, 3.71, steel),
                (0.96, 0.17, 3.82, c),
                (0.5, 0.23, 3.93, frame),
            ] {
                b.round([x, 1.97, s * z], r, w, true, t);
            }
            for i in 0..20 {
                let angle = i as f32 * std::f32::consts::TAU / 20.;
                let (sin, cos) = angle.sin_cos();
                b.slat(
                    [x + 1.94 * cos, 1.97 + 1.94 * sin, s * 3.1],
                    [0.14, 0.38, 1.35],
                    angle,
                    0x282825,
                );
                if i % 2 == 0 {
                    b.block(
                        [x + 0.74 * cos, 1.97 + 0.74 * sin, s * 3.94],
                        [0.13; 3],
                        steel,
                    );
                }
            }
            b.block([x, 4.15, 3.1 * s], [4.32, 0.23, 1.7], frame);
            b.block([x - 2.1, 2.58, 3.1 * s], [0.15, 3.27, 1.52], tyre);
        }
    }
    for s in [-1., 1.] {
        for (x, w, t) in [(11.04, 3.01, tyre), (11.11, 2.79, glass)] {
            b.slat(
                [x, 7.94, s * 1.52],
                [0.17, if t == tyre { 2.57 } else { 2.29 }, w],
                0.22,
                t,
            );
        }
        b.slat([11.33, 7.35, s * 1.54], [0.1, 0.09, 2.21], 0.22, tyre);
        b.block([8.5, 7.94, 3.48 * s], [3.6, 2.36, 0.14], tyre);
        b.block([8.5, 7.94, 3.56 * s], [3.35, 2.13, 0.07], glass);
        b.block([9.39, 7.94, 3.62 * s], [0.11, 2.14, 0.08], frame);
        b.block([8.61, 5.46, 3.56 * s], [3.81, 2.25, 0.1], c);
        b.block([7.21, 6.07, 3.66 * s], [0.71, 0.15, 0.16], tyre);
        for (i, col) in [0x17865c, 0xeee7d0, 0xb3352b].iter().enumerate() {
            b.block(
                [8.62, 5.69 - i as f32 * 0.17, s * 3.64],
                [1.23, 0.17, 0.08],
                *col,
            );
        }
        b.block([10.11, 8.68, 4. * s], [0.13, 0.13, 1.35], frame);
        b.block([10.11, 8.14, 4.58 * s], [0.25, 1.41, 0.61], tyre);
        b.block([11.79, 3.22, 2.75 * s], [0.17, 0.67, 1.12], 0xf3e3bb);
        b.block([11.76, 3.22, 3.47 * s], [0.15, 0.61, 0.28], 0xe69032);
        b.block([rear, 3.38, s * 3.1], [0.35, 0.48, 0.81], 0xa63224);
        b.block([3.15, 2.62, s * 3.14], [3.97, 2.22, 1.7], c);
        for x in [1.81, 4.5] {
            b.block([x, 2.62, s * 3.14], [0.18, 2.29, 1.76], frame);
        }
        for i in 0..3 {
            b.block(
                [10.65, 1.8 + i as f32 * 0.92, s * 3.12],
                [1.27, 0.16, 1.48],
                steel,
            );
        }
    }
    b.block([mid, 4.52, 0.], [len, 0.4, 7.71], frame);
    if shop {
        b.block([mid, 7.71, 0.], [len, 6., 7.48], c);
        b.block([mid, 10.82, 0.], [len + 0.16, 0.27, 7.74], steel);
        for s in [-1., 1.] {
            for x in [mid - 3., mid + 3.] {
                b.block([x, 9.1, s * 3.76], [3.4, 1.46, 0.16], glass);
            }
            b.block([mid, 6.47, s * 3.76], [len, 0.26, 0.12], 0xe3c487);
        }
        b.block([rear, 7.42, 0.], [0.2, 5.37, 3.4], frame);
    } else {
        for j in 0..5 {
            let y = 4.98 + j as f32 * 0.52;
            for s in [-1., 1.] {
                b.block([mid, y, 3.73 * s], [len, 0.47, 0.21], c);
                b.block([mid + s * len * 0.5, y, 0.], [0.23, 0.47, 7.53], c);
            }
        }
        for i in 0..6 {
            for s in [-1., 1.] {
                b.block(
                    [rear + len * i as f32 / 5., 5.88, 3.87 * s],
                    [0.23, 2.92, 0.18],
                    steel,
                );
            }
        }
        if m == 39 || m == 40 {
            for i in 0..3 {
                b.block(
                    [rear + 3.1 + i as f32 * 5.2, 6.22, 0.],
                    [4.87, 3., 6.67],
                    0x8c7855,
                );
            }
        } else {
            let fabric = if m == 15 { 0x756f53 } else { 0x535f49 };
            for i in 0..8 {
                let x = rear + len * (i as f32 + 0.5) / 8.;
                let l = len / 16.;
                b.shell(
                    &[
                        [7.1, x, l, 3.7, 0.06],
                        [9.85, x, l, 3.59, 0.04],
                        [10.61, x, l, 2.86, 0.05],
                        [10.74, x, l - 0.09, 2.66, 0.06],
                    ],
                    fabric,
                );
                for s in [-1., 1.] {
                    b.block([x - l, 8.26, 3.68 * s], [0.11, 3.05, 0.14], frame);
                }
            }
        }
    }
    b.mesh
}
