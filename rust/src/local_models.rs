//! Optional local Wavefront meshes, loaded once during map setup.
use crate::data::{Geometry, Shape};
use bevy::prelude::*;
use std::{collections::HashMap, fs, path::Path};

fn parse(src: &str, limit: usize, base: usize) -> Option<Shape> {
    let mut points = vec![];
    let mut faces = vec![];
    let mut color = base;
    for line in src.lines() {
        let mut words = line.split('#').next()?.split_whitespace();
        match words.next() {
            Some("v") => {
                if points.len() >= limit * 3 {
                    return None;
                }
                let mut next = || words.next()?.parse::<f32>().ok();
                let p = Vec3::new(next()?, next()?, next()?);
                if !p.is_finite() || p.abs().max_element() > 1e6 {
                    return None;
                }
                points.push(p);
            }
            Some("usemtl") => {
                let name = words.next()?;
                color = name
                    .strip_prefix("rgb_")
                    .filter(|s| s.len() == 6)
                    .and_then(|s| usize::from_str_radix(s, 16).ok())
                    .unwrap_or(base);
            }
            Some("f") => {
                let index = |s: &str| {
                    let n = s.split('/').next()?.parse::<isize>().ok()?;
                    let i = if n < 0 {
                        points.len().checked_sub(n.unsigned_abs())?
                    } else {
                        (n as usize).checked_sub(1)?
                    };
                    (i < points.len()).then_some(i)
                };
                let a = index(words.next()?)?;
                let mut b = index(words.next()?)?;
                let mut valid = false;
                for token in words {
                    if faces.len() >= limit {
                        return None;
                    }
                    let c = index(token)?;
                    if (points[b] - points[a])
                        .cross(points[c] - points[a])
                        .length_squared()
                        > 1e-14
                    {
                        faces.push([a, b, c, color]);
                    }
                    valid = true;
                    b = c;
                }
                if !valid {
                    return None;
                }
            }
            _ => {}
        }
    }
    if faces.is_empty() {
        return None;
    }
    let (lo, hi) = bounds(&points);
    if (hi - lo).min_element() < 0.00001 {
        return None;
    }
    if src.starts_with("# kama-local ") && limit == 16000 {
        return (lo.abs().max(hi.abs()).max_element() < 60.).then_some(Shape { points, faces });
    }
    let origin = Vec3::new((hi.x + lo.x) * 0.5, lo.y, (hi.z + lo.z) * 0.5);
    for p in &mut points {
        *p = (*p - origin) / (hi - lo);
    }
    Some(Shape { points, faces })
}
fn bounds(points: &[Vec3]) -> (Vec3, Vec3) {
    points.iter().fold(
        (Vec3::splat(f32::INFINITY), Vec3::splat(f32::NEG_INFINITY)),
        |(lo, hi), &p| (lo.min(p), hi.max(p)),
    )
}
fn read(path: &Path, limit: usize, color: usize) -> Option<Shape> {
    let meta = fs::metadata(path).ok()?;
    if !meta.is_file() || meta.len() > 4_194_304 {
        return None;
    }
    parse(&fs::read_to_string(path).ok()?, limit, color)
}
#[derive(Default)]
pub struct Overrides {
    pub pack: crate::fleet_pack::Pack,
    pub units: HashMap<usize, Shape>,
    pub buildings: [Option<Shape>; 12],
    pub sites: [Option<Shape>; 8],
}
pub fn load(g: &mut Geometry) -> Overrides {
    let mut set = Overrides::default();
    let Ok(exe) = std::env::current_exe() else {
        return set;
    };
    let Some(dir) = exe.parent() else { return set };
    let root = dir.join("models");
    if !root.is_dir() {
        return set;
    }
    set.pack = crate::fleet_pack::Pack::load(&root.join("fleet.krm")).unwrap_or_default();
    for (i, s) in g.scenery.iter_mut().enumerate() {
        let color = if i < 12 { 0x436338 } else { 0x938271 };
        if let Some(mut mesh) = read(&root.join(format!("scenery-{i}.obj")), 1000, color) {
            let (lo, hi) = bounds(&s.points);
            for p in &mut mesh.points {
                *p *= hi - lo;
                p.y += lo.y;
            }
            *s = mesh;
        }
    }
    for (i, slot) in set.buildings.iter_mut().enumerate() {
        *slot = read(&root.join(format!("building-{i}.obj")), 240, 0xa79378);
    }
    for (i, slot) in set.sites.iter_mut().enumerate() {
        *slot = read(&root.join(format!("site-{i}.obj")), 1200, 0x928879);
    }
    for m in 0..336 {
        let path = root.join(format!("unit-{m}.obj"));
        if !path
            .metadata()
            .is_ok_and(|f| f.is_file() && f.len() <= 4194304)
        {
            continue;
        }
        let Ok(src) = fs::read_to_string(path) else {
            continue;
        };
        if let Some(mut mesh) = parse(&src, 16000, 0x69704d) {
            if let Some(header) = src.strip_prefix("# kama-local ") {
                let pivot = header
                    .lines()
                    .next()
                    .and_then(|s| s.trim().parse::<usize>().ok())
                    .unwrap_or(0);
                if pivot > 0 && pivot < mesh.faces.len() {
                    for (id, faces) in [
                        (1000 + m, &mesh.faces[..pivot]),
                        (2000 + m, &mesh.faces[pivot..]),
                    ] {
                        set.units.insert(
                            id,
                            Shape {
                                points: mesh.points.clone(),
                                faces: faces.to_vec(),
                            },
                        );
                    }
                }
                set.units.insert(m, mesh);
                continue;
            }
            let (lo, hi) = bounds(&g.models[9 + m].points);
            let size = hi - lo;
            for p in &mut mesh.points {
                *p *= size;
                p.y += lo.y;
            }
            set.units.insert(m, mesh);
        }
    }
    set
}
#[test]
fn obj_import() {
    let src = "v 0 0 0\nv 1 0 0\nv 1 1 0\nv 0 1 1\nusemtl rgb_aabbcc\nf -4/1 -3/2 -2/3 -1/4";
    let mesh = parse(src, 2, 0).unwrap();
    assert_eq!(mesh.faces, [[0, 1, 2, 0xaabbcc], [0, 2, 3, 0xaabbcc]]);
    assert!(parse(src, 1, 0).is_none());
    for bad in ["0", "5", "-5", "a"] {
        assert!(parse(&src.replace("-1/4", bad), 2, 0).is_none());
    }
    assert!(parse(&src.replace("v 1", "v NaN"), 2, 0).is_none());
}
#[test]
fn sample_meshes() {
    for (src, limit) in [
        (
            include_str!("../../assets/local-models/building-1.obj"),
            240,
        ),
        (include_str!("../../assets/local-models/unit-15.obj"), 16000),
        (
            include_str!("../../assets/local-models/scenery-0.obj"),
            1000,
        ),
    ] {
        let mesh = parse(src, limit, 0).unwrap();
        assert!(mesh.faces.len() > 100);
        assert!(mesh.points.iter().all(|p| p.is_finite()));
    }
}
#[test]
fn validate_environment_pack() {
    if let Some(path) = std::env::var_os("KAMA_TEST_PACK") {
        let dir = Path::new(&path).parent().unwrap();
        for (family, count, limit) in [
            ("scenery", 19, 1000),
            ("building", 12, 240),
            ("site", 8, 1200),
        ] {
            for id in 0..count {
                let path = dir.join(format!("{family}-{id}.obj"));
                assert!(read(&path, limit, 0).is_some(), "{}", path.display());
            }
        }
    }
}
