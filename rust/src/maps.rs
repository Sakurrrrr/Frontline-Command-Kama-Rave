use crate::data::*;
use bevy::prelude::*;
use std::io::Read;
pub const NAMES: [&str; 3] = ["Кама", "Шильна", "Атня"];
// Crop complete columns on both grids so the original scale and elevations stay intact.
pub const CUT_PIXELS: usize = 1260;
pub const CUT_CELLS: usize = 112;
const CUT_X: f32 = 2660.;
const SHILNA: Points = [
    (2150., 3320., "Б. ШИЛЬНА"),
    (3120., 720., "САДЫ"),
    (5290., 2060., "М. ШИЛЬНА"),
    (3960., 4150., "ПОЛЯ"),
    (6810., 3530., "ЛИТЕЙЩИК"),
    (930., 2330., "ОПУШКА"),
    (830., 860., "ВВОД A"),
    (690., 3380., "ВВОД B"),
    (1380., 4530., "ВВОД C"),
    (6920., 540., "ВВОД D"),
    (8040., 2220., "ВВОД E"),
    (7890., 4310., "ВВОД F"),
];
const ATNYA: Points = [
    (1880., 2060., "КУЮК"),
    (2960., 3720., "БЕРЕСКЕ"),
    (4240., 1690., "КУБЯН"),
    (5730., 3710., "АТНЯ"),
    (6490., 1410., "ШАШИ"),
    (7260., 2340., "КОШАР"),
    (710., 1170., "ВВОД A"),
    (1250., 2900., "ВВОД B"),
    (690., 4150., "ВВОД C"),
    (8390., 760., "ВВОД D"),
    (9060., 2240., "ВВОД E"),
    (8240., 3960., "ВВОД F"),
];
pub fn load(map: usize) -> (Data, Geometry) {
    let (mut d, mut g) = Data::load();
    if map == 0 {
        return (d, g);
    }
    let packed: &[u8] = if map == 1 {
        include_bytes!("../maps/shilna.bin")
    } else {
        include_bytes!("../maps/atnya.bin")
    };
    d.map = map;
    (d.width, d.height, d.points) = if map == 1 {
        (11400. - CUT_X, 5400., SHILNA)
    } else {
        (9600., 4800., ATNYA)
    };
    let mut raw = vec![];
    flate2::read::ZlibDecoder::new(packed)
        .read_to_end(&mut raw)
        .unwrap();
    let w = d.pixels();
    let h = d.pixel_rows();
    let side = d.grid();
    let skip = h / 180;
    d.ground.resize((side + 1) * (d.grid_rows() + 1), 0.);
    g.pixels.resize(w * h * 4, 255);
    let (cut, cells) = if map == 1 {
        (CUT_PIXELS, CUT_CELLS)
    } else {
        (0, 0)
    };
    let (surface, rest) = raw.split_at((w + cut) * h);
    d.surface.reserve(w * h);
    for row in surface.chunks_exact(w + cut) {
        d.surface.extend_from_slice(&row[cut..]);
    }
    let stride = (side + cells + 1) * 4;
    let (terrain, buildings) = rest.split_at(stride * (d.grid_rows() + 1));
    let num = |p: &[u8]| f32::from_le_bytes(p[..4].try_into().unwrap());
    for (line, row) in d
        .ground
        .chunks_exact_mut(side + 1)
        .zip(terrain.chunks_exact(stride))
    {
        for (z, p) in line.iter_mut().zip(row[cells * 4..].chunks_exact(4)) {
            *z = num(p);
        }
    }

    for p in buildings.chunks_exact(if map == 1 { 16 } else { 13 }) {
        let (x, y) = (num(p) - if map == 1 { CUT_X } else { 0. }, num(&p[4..]));
        if map == 1 && x < 25. {
            continue;
        }
        d.homes.push((
            x,
            y,
            num(&p[8..]),
            p[12],
            if map == 1 {
                [p[13], p[14], p[15]]
            } else {
                [0; 3]
            },
        ));
    }
    d.group_houses(d.homes.iter().map(crate::quarters::Lot::regional).collect());
    g.roads.clear();
    g.instances.clear();
    d.woods.clear();
    let palette: [u32; 25] = [
        0, 0x939052, 0x70834a, 0x847e59, 0x304b2c, 0x827b69, 0x376976, 0xb7aa86, 0xa69e90,
        0xd1bb93, 0x8c904d, 0x8e8259, 0x647944, 0x6a7446, 0x827444, 0x847353, 0x939650, 0xb6a365,
        0x737d46, 0x988755, 0x98825c, 0x697947, 0x7f884b, 0x86874a, 0xa4926a,
    ];
    if map == 1 {
        for j in 0..10 {
            for z in [944., 1007.] {
                let x = (3850. - CUT_PIXELS as f32 + j as f32 * 8.6) * d.width / w as f32;
                let y = z * d.height / h as f32;
                if d.surface[d.index(x, y)] != 6 {
                    g.instances.push(Instance {
                        pos: Vec3::new(x, d.height(x, y), y),
                        kind: j % 12,
                        size: 0.73,
                    });
                }
            }
        }
    }
    d.mini.clear();
    for (i, (&v, p)) in d
        .surface
        .iter()
        .zip(g.pixels.chunks_exact_mut(4))
        .enumerate()
    {
        let x = i % w;
        let y = i / w;
        let rand = crate::fx::hash(i as u32);
        let mut tone = 0.89 + rand * 0.19;
        if v >= 10 {
            tone += ((x + (y / 4)) % 5) as f32 * 0.013;
        }
        if v == 4 {
            tone = 0.72 + rand * 0.59;
            if rand > if map == 1 { 0.988 } else { 0.982 } {
                let a = x as f32 * d.width / w as f32;
                let b = y as f32 * d.height / h as f32;
                g.instances.push(Instance {
                    pos: Vec3::new(a, d.height(a, b), b),
                    kind: i % 12,
                    size: 0.83 + crate::fx::hash(i as u32 + 43) * 0.72,
                });
            }
        }
        if map == 1 {
            if v == 4 {
                tone *= 0.80;
            }
            if v >= 10 || v == 2 || v == 3 {
                tone *= 0.84 + 0.12 * crate::fx::noise(x as f32 / 60., y as f32 / 60.);
            }
            if v == 6 {
                tone *= 0.79;
            }
            if x > 2
                && y > 2
                && x + 3 < w
                && y + 3 < h
                && v != 6
                && [i - 2, i + 2, i - 2 * w, i + 2 * w]
                    .iter()
                    .any(|&j| d.surface[j] == 6)
            {
                tone *= 0.63;
            }
        }
        let c = if map == 1 {
            match v {
                4 => 0x213f36,
                3 => 0x637456,
                2 => 0x557c51,
                6 => 0x2d5556,
                _ => palette[v as usize],
            }
        } else {
            palette[v as usize]
        };
        for j in 0..3 {
            p[j] = (((c >> (8 * j)) & 255) as f32 * tone) as u8;
        }
        p[3] = 255;
        if x % skip == skip / 2 && y % skip == skip / 2 {
            d.mini.extend([p[2], p[1], p[0]]);
        }
    }
    // Yard trees and baked contact shadows keep the landscape readable from above.
    for (i, &(x, y, a, k, dims)) in d.homes.iter().enumerate() {
        let (sn, cs) = a.sin_cos();
        let (bw, bh) = if dims[0] > 0 {
            (dims[0] as f32 * 0.52, dims[1] as f32 * 0.52)
        } else {
            match k {
                0 => (5., 3.5),
                1 => (7., 4.5),
                _ => (14., 7.),
            }
        };
        for j in -9..=9 {
            for l in -9..=9 {
                let px = x + 3. + j as f32 * d.width / w as f32;
                let py = y + 4. + l as f32 * d.height / h as f32;
                let id = d.index(px, py);
                let rx = px - x - 3.;
                let ry = py - y - 4.;
                if (rx * cs + ry * sn).abs() < bw && (ry * cs - rx * sn).abs() < bh {
                    for val in &mut g.pixels[id * 4..id * 4 + 3] {
                        *val = (*val as f32 * 0.68) as u8;
                    }
                }
            }
        }
        if k < 2 {
            for j in 0..1 + i % 3 {
                let px = x - (10. + j as f32 * 4.) * sn + (j as f32 - 1.) * 7. * cs;
                let py = y + (10. + j as f32 * 4.) * cs + (j as f32 - 1.) * 7. * sn;
                if !matches!(d.surface[d.index(px, py)], 4 | 6 | 7 | 8) {
                    g.instances.push(Instance {
                        pos: Vec3::new(px, d.height(px, py), py),
                        kind: (i + j) % 12,
                        size: 0.46 + crate::fx::hash((i + j) as u32) * 0.43,
                    });
                }
            }
        }
    }
    (d, g)
}
