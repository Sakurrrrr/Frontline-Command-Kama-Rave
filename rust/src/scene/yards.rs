//! Decorative yards in building-local coordinates. No new gameplay obstacles.
use super::{empty, Builder};
use crate::data::{Instance, Shape};
use bevy::prelude::*;

pub(super) fn detail(b: &mut Builder, seed: usize, map: usize, w: f32, z: f32, h: f32) {
    let paint = [0x4d706b, 0x966049, 0x586776, 0x8c8064, 0x657853][seed % 5];
    let wood = 0x897152;
    let white = 0xe1d7b6;
    let dark = 0x464945;
    let edge = z * 0.5;
    let x = w * 0.38;
    let sign = if seed % 2 == 0 { 1. } else { -1. };
    let side = sign * (w * 0.5 + 0.97);
    // Paths, gates, rain barrels, low hedges and corner posts.
    b.block([0., -0.15, edge + 1.23], [1.61, 0.44, 2.52], 0xa7a18d);
    for s in [-1., 1.] {
        b.block([s * 1.1, 0.69, edge + 2.35], [0.2, 1.94, 0.2], white);
        b.block(
            [s * (x * 0.5 + 1.1), 0.54, edge + 2.35],
            [x, 1.35, 0.15],
            paint,
        );
    }
    let y = h + z * 0.235;
    if seed % 3 == 0 {
        b.block([x * 0.55, y - 0.56, 0.], [0.71, 3.54, 0.74], 0x835342);
        b.block([x * 0.55, y + 1.24, 0.], [0.9, 0.18, 0.9], dark);
    }
    match (seed + map) % 5 {
        0 => {
            for i in 0..3 {
                let a = side.signum() * (side.abs() + i as f32 * 0.76);
                b.block([a, -0.05, 0.], [0.62, 0.39, z * 0.78], 0x604935);
                b.block(
                    [a, 0.26, 0.],
                    [0.42, 0.37, z * 0.74],
                    [0x5c742e, 0x8b903f, 0x576428][i],
                );
            }
        }
        1 => {
            b.block([side, 0.93, 0.], [1.87, 2.43, 3.4], wood);
            b.slat([side, 2.16, 0.], [2.25, 0.18, 3.71], -sign * 0.17, paint);
            b.block([side, 0.88, 1.74], [1.26, 1.98, 0.13], dark);
            b.block([side, 1.17, 1.83], [1.26, 0.15, 0.08], wood);
        }
        2 => {
            for i in 0..4 {
                let t = i as f32;
                b.block(
                    [side, 0.38 + t * 0.4, 0.],
                    [1.57 - t * 0.18, 0.38, 3.1],
                    if i % 2 == 0 { 0x745238 } else { 0x936a42 },
                );
            }
            b.block([side, 1.84, 0.], [1.85, 0.16, 3.58], paint);
        }
        3 => {
            b.block([side, 0.75, -1.], [1.52, 1.78, 1.52], 0x54716f);
            for y in [0.35, 1.34, 1.67] {
                b.block([side, y, -1.], [1.59, 0.11, 1.59], dark);
            }
            b.block([side, 0.28, 1.31], [1.6, 0.91, 2.14], 0x596c35);
        }
        _ => {
            b.block([side, 2.89, edge], [0.19, 6.65, 0.19], wood);
            b.block([side, 6., edge], [1.81, 0.15, 0.16], dark);
            for s in [-1., 1.] {
                b.block([side + s * 0.72, 6.21, edge], [0.17, 0.35, 0.19], white);
            }
            b.block([side, 4.96, edge + 0.43], [0.17, 0.17, 0.86], dark);
            b.block([side, 4.89, edge + 0.87], [0.45, 0.22, 0.54], white);
        }
    }
    match map {
        0 => {
            for s in [-1., 1.] {
                b.block([s * w * 0.66, 0.53, 0.], [0.16, 1.57, z * 1.52], wood);
                for i in -2..=2 {
                    b.block(
                        [s * w * 0.66, 0.72, i as f32 * z * 0.36],
                        [0.25, 1.92, 0.22],
                        dark,
                    );
                }
            }
            b.block([x, 0.96, edge + 2.4], [0.49, 0.49, 0.39], 0x3e6479);
        }
        1 if seed % 4 == 0 => {
            // Garden cold frames
            for i in 0..3 {
                b.slat(
                    [-side, 0.49, i as f32 * 1.22 - 1.22],
                    [1.73, 0.95, 1.17],
                    sign * 0.13,
                    0x8daba0,
                );
            }
        }
        2 if seed % 3 == 0 => {
            for z in [-1.22, 1.22] {
                b.round([-side, 0.94, z], 1.08, 1.91, true, 0xb0924f);
                b.round([-side, 0.94, z], 1.1, 0.14, true, wood);
            }
        }
        _ => {}
    }
}
pub fn kama(t: &Instance, model: &Shape) -> Shape {
    let size = model.points.iter().fold(Vec3::ZERO, |a, p| a.max(p.abs())) * t.size;
    let mut b = Builder {
        origin: Vec3::ZERO,
        mesh: empty(),
    };
    let seed = (t.pos.x * 13. + t.pos.z) as usize;
    detail(
        &mut b,
        seed,
        0,
        size.x * 2.,
        size.z * 2.,
        size.y - size.z * 0.47,
    );
    b.mesh
}
