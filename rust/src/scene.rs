//! Procedural detail meshes, merged into the terrain or cached per model.
pub mod finish;
pub mod fleet;
pub mod kamaz;
pub mod shadows;
pub mod yards;
fn house_dims(kind: usize, dims: [u8; 3]) -> (f32, f32, f32) {
    if dims[0] > 0 {
        let z = (dims[1] as f32).min(dims[0] as f32 * 0.94);
        (dims[0] as f32, (dims[2] as f32 - z * 0.17).max(3.), z)
    } else {
        match kind {
            0 => (9., 3.2, 6.),
            1 => (13., 4.1, 8.),
            _ => (26., 6., 13.),
        }
    }
}
use crate::data::*;
use bevy::prelude::*;

fn empty() -> Shape {
    Shape {
        points: vec![],
        faces: vec![],
    }
}
struct Builder {
    origin: Vec3,
    mesh: Shape,
}
impl Builder {
    fn block(&mut self, pos: [f32; 3], size: [f32; 3], color: usize) {
        let s = &mut self.mesh;
        let i = s.points.len();
        for j in 0..8 {
            let sign = |m| if j & m == 0 { -0.5 } else { 0.5 };
            s.points.push(
                self.origin
                    + Vec3::from_array(pos)
                    + Vec3::from_array(size) * Vec3::new(sign(1), sign(2), sign(4)),
            );
        }
        for [a, b, c, d] in [
            [0, 1, 3, 2],
            [4, 6, 7, 5],
            [0, 2, 6, 4],
            [1, 5, 7, 3],
            [2, 3, 7, 6],
            [0, 4, 5, 1],
        ] {
            s.faces
                .extend([[i + a, i + b, i + c, color], [i + c, i + d, i + a, color]]);
        }
    }
    fn drum(&mut self, x: f32, y: f32, z: f32, r: f32, h: f32, color: usize) {
        let s = &mut self.mesh;
        let start = s.points.len();
        for j in 0..16 {
            let (a, b) = (j as f32 * std::f32::consts::TAU / 16.).sin_cos();
            for dy in [0., h] {
                s.points
                    .push(self.origin + Vec3::new(x + a * r, y + dy, z + b * r));
            }
            let i = start + j * 2;
            let n = start + (j + 1) % 16 * 2;
            s.faces
                .extend([[i, i + 1, n, color], [n, i + 1, n + 1, color]]);
            if j > 0 && j < 15 {
                s.faces
                    .extend([[start + 1, i + 1, n + 1, color], [start, n, i, color]]);
            }
        }
    }
}
pub fn park(d: &Data) -> Shape {
    let mut b = Builder {
        origin: Vec3::ZERO,
        mesh: empty(),
    };
    for z in [958., 994.] {
        for x in [3863., 3886., 3914.] {
            let x = (x - crate::maps::CUT_PIXELS as f32) * d.width / d.pixels() as f32;
            let y = z * d.height / d.pixel_rows() as f32;
            b.origin = Vec3::new(x, d.height(x, y), y);
            b.block([0., 0.55, 0.], [3.6, 0.18, 0.78], 0x925b31);
            b.block([0., 1.05, 0.37], [3.6, 0.65, 0.14], 0x855536);
            for side in [-1., 1.] {
                b.block([side * 1.35, 0.27, 0.], [0.2, 0.68, 0.7], 0x3e4543);
            }
            b.block([3.2, 2., 0.], [0.16, 4.2, 0.16], 0x363936);
            b.block([3.2, 4.25, 0.], [0.55, 0.6, 0.55], 0xf4dd9e);
            for k in [-0.78, 0., 0.78] {
                b.block([k, 0.89, 0.34], [0.075, 0.86, 0.075], 0x373832);
            }
            b.drum(3.2, 0., 0., 0.27, 0.45, 0x515453);
            b.block([3.2, 4.61, 0.], [0.73, 0.14, 0.73], 0x303935);
        }
    }
    b.mesh
}
// Locate the actual facade along Z at a normalized (x, y) position.
// This keeps trim on the walls of recessed and offset imported houses.
fn facade(mesh: &Shape, x: f32, y: f32, sign: f32) -> Option<f32> {
    let mut depth = None;
    for &[a, b, c, _] in &mesh.faces {
        let a = mesh.points[a];
        let u = mesh.points[b] - a;
        let v = mesh.points[c] - a;
        let normal = u.cross(v);
        if normal.z.abs() < 0.0001 || normal.z.abs() < 0.97 * normal.length() {
            continue;
        }
        let p = Vec2::new(x - a.x, y - a.y);
        let s = p.perp_dot(v.truncate()) / normal.z;
        let t = u.truncate().perp_dot(p) / normal.z;
        if s >= 0. && t >= 0. && s + t <= 1. {
            let z = a.z + s * u.z + t * v.z;
            if z * sign > 0.15 && depth.is_none_or(|old| z * sign > old * sign) {
                depth = Some(z);
            }
        }
    }
    depth
}
// Batch neighbouring houses into one mesh for frustum culling.
pub fn village(d: &Data, houses: &[Home], trim: bool, buildings: &[Option<Shape>; 12]) -> Shape {
    let mut b = Builder {
        origin: Vec3::ZERO,
        mesh: empty(),
    };
    for &(x, y, angle, kind, dims) in houses {
        let seed = (x as usize * 113 + y as usize) % 41;
        let (w, h, z) = house_dims(kind as usize, dims);
        if trim && w >= 6. && z >= 4. {
            let start = b.mesh.points.len();
            yards::detail(&mut b, seed, d.map, w, z, h);
            let rot = Quat::from_rotation_y(-angle);
            let offset = Vec3::new(x, d.height(x, y), y);
            for p in &mut b.mesh.points[start..] {
                *p = rot * *p + offset;
            }
        }
        let style = (kind as usize).min(2);
        if let Some(mesh) = buildings[style + 3 * (seed % 4)]
            .as_ref()
            .or(buildings[style].as_ref())
        {
            if !trim {
                let base = b.mesh.points.len();
                let rot = Quat::from_rotation_y(-angle);
                let origin = Vec3::new(x, d.height(x, y) - 0.45, y);
                let size = Vec3::new(w, h + z * 0.245 + 0.45, z);
                b.mesh
                    .points
                    .extend(mesh.points.iter().map(|&p| origin + rot * (p * size)));
                b.mesh.faces.extend(
                    mesh.faces
                        .iter()
                        .map(|&[a, b, c, col]| [a + base, b + base, c + base, col]),
                );
            } else {
                let rot = Quat::from_rotation_y(-angle);
                let origin = Vec3::new(x, d.height(x, y), y);
                let first = b.mesh.points.len();
                let tone = if seed % 2 == 0 { 0x75634c } else { 0x65685b };
                let full = h + z * 0.245 + 0.45;
                for sign in [-1., 1.] {
                    for side in [-0.245, 0., 0.245] {
                        let door = side == 0. && sign > 0.;
                        let cy = if door { 0.254 } else { 0.345 };
                        let Some(depth) = facade(mesh, side, cy, sign) else {
                            continue;
                        };
                        let glass = if door {
                            tone
                        } else if seed % 4 == 0 {
                            0x72828a
                        } else {
                            0x344653
                        };
                        let width = (w * 0.146).min(2.4);
                        let height = if door {
                            full * 0.37
                        } else {
                            (full * 0.195).min(1.7)
                        };
                        let y = cy * full - 0.45;
                        b.block(
                            [w * side, y, z * depth],
                            [width + 0.18, height + 0.16, 0.12],
                            0xc7bfa6,
                        );
                        b.block(
                            [w * side, y, z * depth + sign * 0.075],
                            [width, height, 0.055],
                            glass,
                        );
                    }
                }
                b.block([0., 0.65, -z * 0.68], [w * 1.35, 1.35, 0.16], tone);
                for sign in [-1., 1.] {
                    b.block(
                        [sign * w * 0.675, 0.64, -z * 0.2],
                        [0.14, 1.3, z * 0.98],
                        tone,
                    );
                    b.block(
                        [sign * w * 0.675, 0.8, z * 0.29],
                        [0.25, 1.6, 0.25],
                        0x999385,
                    );
                }
                for p in &mut b.mesh.points[first..] {
                    *p = origin + rot * *p;
                }
            }
            continue;
        }
        let start = b.mesh.points.len();
        let wall = [0xbca88d, 0xc0b895, 0x96674e, 0x91968a][seed % 4];
        let roof = [0x903f32, 0x405e56, 0x556a79, 0x777470, 0x794b3a][seed % 5];
        if !trim {
            b.block([0., h / 2. - 1., 0.], [w, h + 2., z], wall);
            for side in [-1., 1.] {
                let begin = b.mesh.points.len();
                b.block([0., h, side * z / 4.], [w + 1., 0.4, z * 0.57], roof);
                for p in &mut b.mesh.points[begin..] {
                    p.y += (z * 0.5 - p.z.abs()) * 0.49;
                }
                let i = b.mesh.points.len();
                for (py, pz) in [(h, -z * 0.5), (h, z * 0.5), (h + z * 0.245, 0.)] {
                    b.mesh.points.push(Vec3::new(side * w * 0.5, py, pz));
                }
                b.mesh.faces.push([i, i + 1, i + 2, wall]);
            }
        } else {
            for side in [-1., 1.] {
                if kind == 2 {
                    for j in [-w * 0.30, 0., w * 0.30] {
                        b.block(
                            [j, 2.1, side * (z / 2. + 0.08)],
                            [(w * 0.24).min(5.), (h * 0.8).min(4.4), 0.2],
                            0x434d52,
                        );
                    }
                } else {
                    for j in [-0.31, 0.31] {
                        b.block(
                            [j * w, h * 0.59, side * (z / 2. + 0.06)],
                            [1.65, 1.3, 0.14],
                            0x344953,
                        );
                    }
                }
            }
            if kind < 2 {
                b.block([0., 1.16, z / 2. + 0.07], [1.35, 2.4, 0.2], 0x553f30);
                b.block([-w * 0.29, h + 0.9, -1.], [0.8, 2.8, 0.8], 0x6d5549);
                b.block([w * 0.69, 0.36, 0.], [0.16, 1.6, z * 1.7], 0x71664d);
                if seed % 3 == 0 {
                    b.block([-w * 0.78, 1., -3.], [3.6, 2.8, 4.], 0x786750);
                    b.block([-w * 0.78, 2.5, -3.], [4., 0.3, 4.4], roof);
                }
            }
            if kind == 2 {
                if seed % 3 == 0 {
                    b.drum(-w * 0.25, 0., -z * 0.5 - 4., 3.4, 10., 0x969a93);
                    b.drum(-w * 0.25, 10., -z * 0.5 - 4., 3.65, 0.5, 0x535f60);
                } else {
                    b.block([0., h + z * 0.235, 0.], [w * 0.56, 1.4, 2.4], 0x526266);
                }
            } else {
                b.block([0., 2.74, z * 0.5 + 0.65], [2.5, 0.19, 1.58], roof);
                b.block([0., 0.1, z * 0.5 + 0.68], [2.3, 0.45, 1.5], 0x817e73);
                b.block([0., 0.32, -z * 0.85], [w * 1.4, 1.65, 0.15], 0x70624f);
            }
        }
        let rot = Quat::from_rotation_y(-angle);
        let offset = Vec3::new(x, d.height(x, y), y);
        for p in &mut b.mesh.points[start..] {
            *p = rot * *p + offset;
        }
    }
    b.mesh
}
fn insert_model(b: &mut Builder, s: &Shape, pos: Vec3, size: Vec3) {
    let base = b.mesh.points.len();
    b.mesh
        .points
        .extend(s.points.iter().map(|&v| b.origin + pos + v * size));
    b.mesh.faces.extend(
        s.faces
            .iter()
            .map(|&[a, c, d, rgb]| [a + base, c + base, d + base, rgb]),
    );
}
pub fn sites(d: &Data, sites: &[Option<Shape>; 8]) -> Shape {
    let mut b = Builder {
        origin: Vec3::ZERO,
        mesh: empty(),
    };
    let steel = 0x535f60;
    for (i, &(x, z, _)) in POINTS.iter().enumerate() {
        let (x, z) = site(x, z);
        b.origin = Vec3::new(x, d.height(x, z), z);
        b.block([0., -1.6, 0.], [102., 3.4, 68.], 0x77756b);
        // Perimeter lights, bollards, pallet stacks and marked loading bays.
        for sign in [-1., 1.] {
            for z in [-29., 27.] {
                b.block([47. * sign, 5.3, z], [0.31, 10.6, 0.31], steel);
                b.block([45.8 * sign, 10.6, z], [2.72, 0.17, 0.23], steel);
                b.block([44.7 * sign, 10.43, z], [1.35, 0.26, 0.82], 0xefe1c0);
            }
            for j in 0..8 {
                let z = -26. + j as f32 * 6.;
                b.block([49. * sign, 0.98, z], [0.54, 1.52, 0.54], 0xd3983d);
                b.block([49. * sign, 1.29, z], [0.58, 0.4, 0.58], 0x353639);
            }
        }
        for j in 0..5 {
            let x = -46. + j as f32 * 20.;
            b.block([x, 0.23, 23.], [0.23, 0.055, 19.], 0xe9dcba);
            for k in 0..=j % 3 {
                b.block(
                    [x + 2.2, 0.98 + 1.6 * k as f32, 27.],
                    [3.3, 1.5, 4.4],
                    0xa38862,
                );
                b.block(
                    [x + 2.2, 1.76 + 1.6 * k as f32, 27.],
                    [3.4, 0.12, 4.5],
                    0x564738,
                );
            }
        }
        if let (Some(hall), Some(cargo), Some(tower)) =
            (&sites[[0, 1, 6, 7][i % 4]], &sites[2], &sites[3 + i % 3])
        {
            insert_model(
                &mut b,
                hall,
                Vec3::new(-14., 0.1, -9.),
                Vec3::new(54., 14., 31.),
            );
            insert_model(
                &mut b,
                tower,
                Vec3::new(30., 0.1, -5.),
                Vec3::new(24., [10., 31., 20.][i % 3], 24.),
            );
            for j in 0..4 {
                let x = -37. + j as f32 * 20.;
                for k in 0..10 {
                    b.block(
                        [x - 7.5 + k as f32 * 1.65, 2.1, 24.51],
                        [0.22, 3.8, 0.11],
                        steel,
                    );
                }
                insert_model(
                    &mut b,
                    cargo,
                    Vec3::new(-37. + j as f32 * 20., 0.1, 22.),
                    Vec3::new(17., 4., 5.),
                );
            }
            for j in 0..5 {
                let x = -34. + j as f32 * 10.;
                b.block([x, 3.6, 6.45], [8., 7., 0.62], steel);
                b.block([x, 7.36, 7.25], [9., 0.31, 2.3], 0x99977e);
                for k in 1..6 {
                    b.block([x, k as f32 + 0.43, 6.83], [7.8, 0.11, 0.18], 0x89887a);
                }
            }
            continue;
        }
        // Loading bays with paneled doors, clerestory glazing and a deep canopy.
        b.block(
            [-14., 6., -9.],
            [54., 12., 31.],
            if i % 2 == 0 { 0xb3a38b } else { 0x8c928a },
        );
        b.block([-14., 12.4, -9.], [56., 1., 33.], steel);
        for j in 0..4 {
            let x = -34. + 13. * j as f32;
            b.block([x, 4., 6.7], [10., 8., 0.6], 0x434b47);
            b.block([x, 9.7, 6.7], [10., 1.7, 0.4], 0x324855);
            for k in 1..7 {
                b.block([x, k as f32 + 0.5, 7.1], [9.8, 0.12, 0.15], 0x828580);
            }
            b.block([x, 8.5, 9.], [12., 0.32, 5.], 0x979c91);
        }
        for j in 0..5 {
            let x = -37. + 13. * j as f32;
            b.block(
                [x, 1.9, 24.],
                [11., 3.6, 4.2],
                [0x984935, 0x405e66, 0x757448][(j + i) % 3],
            );
            for k in -4..=4 {
                b.block([x + k as f32, 2., 26.15], [0.12, 3.3, 0.18], steel);
            }
        }
        if i % 3 == 0 {
            // Elevated water tank.
            for x in [24., 34.] {
                for z in [-9., 1.] {
                    b.block([x, 12., z], [1.3, 24., 1.3], steel);
                }
            }
            b.drum(29., 23., -4., 10., 11., 0x99a9ab);
            b.drum(29., 26., -4., 10.1, 2., 0x983925);
            b.drum(29., 34., -4., 10.5, 0.8, steel);
        } else if i % 3 == 1 {
            for z in [-18., 0., 18.] {
                b.drum(30., 0., z, 8., 19., 0xc3bfb1);
                for h in [4., 11., 18.] {
                    b.drum(30., h, z, 8.1, 0.6, steel);
                }
                b.drum(30., 19., z, 6., 1., steel);
            }
        } else {
            b.block([30., 4., 0.], [22., 8., 33.], 0x966347);
            for z in [-9., 9.] {
                for k in 0..7 {
                    b.drum(
                        30.,
                        8. + k as f32 * 4.,
                        z,
                        3.6 - k as f32 * 0.19,
                        4.,
                        if k % 2 == 0 { 0xa94e37 } else { 0xd6d2c4 },
                    );
                }
            }
        }
    }
    b.mesh
}

pub fn kit(model: usize, s: &Shape) -> Shape {
    let mut b = Builder {
        origin: Vec3::ZERO,
        mesh: empty(),
    };
    let k = model % 24 / 3;
    let width = s.points.iter().map(|p| p.z.abs()).fold(0., f32::max);
    let cloth = [0x636040, 0x565638, 0x465141][model % 3];
    if k == 1 {
        for side in [-1., 1.] {
            b.block([-1.18, 4.14, side * 0.94], [0.48, 0.84, 0.34], 0x383d2d);
            b.block([0.87, 4.18, side * 0.36], [0.26, 0.69, 0.53], cloth);
            b.block([0.92, 4.37, side * 0.36], [0.24, 0.14, 0.57], 0x393e30);
            b.block([0., 5.14, side * 0.62], [1.87, 0.18, 0.22], 0x474739);
        }
        b.block([-1.13, 5.24, 0.], [0.66, 0.34, 1.81], 0x87815e);
        b.block([-1.06, 4.36, 0.], [0.7, 1.68, 1.72], cloth);
        b.block([-1.45, 4.12, 0.], [0.22, 0.76, 1.45], 0x484936);
        for z in [-0.52, 0.52] {
            b.block([-1.46, 4.36, z], [0.13, 1.78, 0.14], 0x2f3226);
            b.block([0.71, 3.68, z], [0.37, 0.58, 0.54], cloth);
        }
        if model % 3 == 1 {
            b.block([-1.27, 5.9, 0.64], [0.05, 2., 0.05], 0x272925);
        }
    } else if k < 6 {
        for side in [-1., 1.] {
            for j in 0..8 {
                b.block(
                    [-7.8 + j as f32 * 0.33, 4.87, side * (width - 0.8)],
                    [0.17, 0.14, 0.83],
                    0x34362e,
                );
            }
            b.block(
                [0., 3.86, side * (width - 0.1)],
                [16.4, 0.17, 0.23],
                0x262724,
            );
        }
        let heavy = matches!(k, 2 | 3);
        let h = if heavy { 3.9 } else { 3.35 };
        let x = if k == 0 { 7.1 } else { 8.65 };
        for sign in [-1., 1.] {
            let z = sign * (width - 0.18);
            b.block([0., h, z], [x * 1.98, 0.25, 0.44], 0x44483e);
            for j in 0..6 {
                let a = x * (j as f32 / 3. - 0.84);
                b.block([a, h + 0.38, z], [x * 0.305, 0.54, 0.47], cloth);
                for l in [-0.87, 0.87] {
                    b.block(
                        [a + l, h + 0.42, z + sign * 0.25],
                        [0.13, 0.13, 0.095],
                        0xa09978,
                    );
                }
            }
            b.block(
                [-x * 0.65, h + 1.1, z - sign * 0.38],
                [3.6, 1.05, 1.15],
                cloth,
            );
            for a in [-1.25, 1.25] {
                b.block(
                    [-x * 0.65 + a, h + 1.1, z - sign * 0.38],
                    [0.18, 1.14, 1.26],
                    0x292d25,
                );
            }
            b.block([-x, h + 0.22, z], [0.31, 0.43, 0.5], 0xb5321c);
            b.block([x, h + 0.25, z], [0.32, 0.42, 0.5], 0xffdea1);
        }
    } else {
        for sign in [-1., 1.] {
            let (x, y, z) = if k == 7 {
                (-2.2, 3., width - 0.45)
            } else {
                (-1., 4.7, width - 0.18)
            };
            b.block(
                [x, y, sign * z],
                [1., 0.32, 0.45],
                if sign < 0. { 0xff3d22 } else { 0x32ec83 },
            );
            if k == 7 {
                let edge = s
                    .points
                    .iter()
                    .max_by(|a, b| (sign * a.z).total_cmp(&(sign * b.z)))
                    .unwrap();
                b.block([edge.x, edge.y, edge.z], [1.54, 0.17, 0.14], 0x454947);
                b.block(
                    [edge.x + 0.69, edge.y, edge.z],
                    [0.32, 0.23, 0.24],
                    if sign < 0. { 0xff4630 } else { 0x49ff80 },
                );
            }
            if k == 6 {
                b.block(
                    [-1.9, 5.73, sign * (z - 0.08)],
                    [2.77, 1.27, 0.19],
                    0x66675a,
                );
                b.block([-1.86, 5., sign * z], [2.77, 0.11, 0.21], 0x252928);
                for j in 0..6 {
                    b.block(
                        [-3. + j as f32 * 0.42, 5.7, sign * z],
                        [0.2, 1.1, 0.17],
                        0x282f30,
                    );
                }
            }
        }
    }
    b.mesh
}
// Keep complete connected primitives together, including sloped panels.
pub fn assembly(s: &Shape, upper: bool) -> Shape {
    let mut result = Shape {
        points: s.points.clone(),
        faces: vec![],
    };
    let mut start = 0;
    let mut max = 0;
    for i in 0..=s.faces.len() {
        if i == s.faces.len() || s.faces[i][..3].iter().all(|&v| v > max) {
            let group = &s.faces[start..i];
            let elevated = group
                .iter()
                .flat_map(|f| &f[..3])
                .all(|&v| s.points[v].y > 5.25);
            if elevated == upper {
                result.faces.extend_from_slice(group);
            }
            start = i;
        }
        if i < s.faces.len() {
            max = max.max(*s.faces[i][..3].iter().max().unwrap());
        }
    }
    result
}
pub fn distant_squad(n: usize) -> Shape {
    let mut b = Builder {
        origin: Vec3::ZERO,
        mesh: empty(),
    };
    for i in 0..n {
        let (x, z) = formation(i, n);
        b.block([x, 0.95, z], [0.84, 1.9, 0.82], 0x444831);
        b.block([x, 2., z], [0.55, 0.44, 0.57], 0x676441);
    }
    b.mesh
}
pub fn formation(j: usize, n: usize) -> (f32, f32) {
    let row = j / 5;
    let count = (n - row * 5).min(5);
    let z = (j % 5) as f32 - (count - 1) as f32 * 0.5;
    (
        ((n.div_ceil(5) - 1) as f32 * 0.5 - row as f32) * 3.3 - z.abs() * 0.43,
        z * 2.7 + if row == 1 { 0.56 } else { 0. },
    )
}
