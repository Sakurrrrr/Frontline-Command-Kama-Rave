//! Bake soft ground shadows at map load. Overlapping trees take the darkest
//! sample, so dense woodland doesn't turn black.
use super::*;
pub fn bake(d: &Data, pixels: &mut [u8], objects: &[Instance], scenery: &[Shape]) {
    let cols = d.pixels();
    let rows = d.pixel_rows();
    let mut mask = vec![0u8; cols * rows];
    let sx = cols as f32 / d.width;
    let sy = rows as f32 / d.height;
    let mut stamp = |x: f32, y: f32, w: f32, z: f32, angle: f32, tree: bool| {
        let reach = w.hypot(z);
        let (sin, cos) = angle.sin_cos();
        let bottom = (((y + reach) * sy).ceil() as usize).min(rows);
        let right = (((x + reach) * sx).ceil() as usize).min(cols);
        for j in ((y - reach) * sy) as usize..bottom {
            let dy = (j as f32 + 0.5) / sy - y;
            for i in ((x - reach) * sx) as usize..right {
                let dx = (i as f32 + 0.5) / sx - x;
                let u = (cos * dx + sin * dy) / w;
                let v = (cos * dy - sin * dx) / z;
                let alpha = if tree {
                    (1. - u * u - v * v) * 83.
                } else {
                    (1. - u.abs().max(v.abs())) * 175.
                };
                let old = &mut mask[j * cols + i];
                *old = (*old).max((alpha as u8).min(74));
            }
        }
    };
    let extent: Vec<_> = scenery
        .iter()
        .map(|m| m.points.iter().fold(Vec3::ZERO, |a, p| a.max(p.abs())))
        .collect();
    for t in objects {
        let r = extent[t.kind] * t.size;
        let tree = t.kind < 12;
        stamp(
            t.pos.x - r.y * 0.39,
            t.pos.z + r.y * 0.25,
            r.x * 1.23 + 1.,
            r.z * 1.23 + 1.,
            0.,
            tree,
        );
    }
    for &(x, z, a, k, dims) in &d.homes {
        let (w, h, l) = super::house_dims(k as usize, dims);
        stamp(
            x - h * 0.45,
            z + h * 0.28,
            w * 0.59 + 2.,
            l * 0.59 + 2.,
            a,
            false,
        );
    }
    for (p, s) in pixels.chunks_exact_mut(4).zip(mask) {
        if s != 0 {
            for channel in &mut p[..3] {
                *channel = (*channel as u16 * (255 - s as u16) / 255) as u8;
            }
        }
    }
}
