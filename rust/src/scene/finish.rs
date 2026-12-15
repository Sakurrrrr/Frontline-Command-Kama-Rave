//! Add narrow painted edges at strong creases, once when the mesh is cached.
use super::*;
use std::collections::BTreeMap;

pub fn seams(s: &Shape, m: usize) -> Shape {
    let mut edges = BTreeMap::new();
    let mut out = empty();
    let cloth = m % 24 / 3 == 1;
    let min_len = if cloth { 0.42 } else { 1.25 };
    for &[a, b, c, color] in &s.faces {
        let p = s.points[a];
        let q = s.points[b];
        let r = s.points[c];
        let normal = (q - p).cross(r - p).normalize_or_zero();
        for (i, j, k) in [(a, b, c), (b, c, a), (c, a, b)] {
            let u = s.points[i];
            let v = s.points[j];
            if u.distance_squared(v) < min_len * min_len {
                continue;
            }
            let key = (i.min(j), i.max(j));
            let Some((other, third)) = edges.remove(&key) else {
                edges.insert(key, (normal, k));
                continue;
            };
            if normal.dot(other).abs() > 0.84 {
                continue;
            }
            let tangent = (v - u).normalize();
            for (n, t, opposite) in [(normal, k, third), (other, third, k)] {
                let outward = if n.dot(s.points[opposite] - u) > 0. {
                    -n
                } else {
                    n
                };
                let offset = outward * if cloth { 0.006 } else { 0.011 };
                let inward = (s.points[t] - u)
                    .reject_from_normalized(tangent)
                    .normalize_or_zero();
                let width = if cloth { 0.022 } else { 0.048 };
                let a = out.points.len();
                let col = if outward.y > 0.38 {
                    ((color >> 1) & 0x7f7f7f) + 0x757061
                } else {
                    ((color >> 1) & 0x7f7f7f) + 0x10100e
                };
                out.points.extend([
                    u + offset,
                    v + offset,
                    v + offset + inward * width,
                    u + offset + inward * width,
                ]);
                out.faces
                    .extend([[a, a + 1, a + 2, col], [a, a + 2, a + 3, col]]);
            }
        }
    }
    out
}
