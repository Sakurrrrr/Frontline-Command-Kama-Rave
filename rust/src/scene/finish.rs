//! Add narrow painted edges at strong creases, once when the mesh is cached.
use super::*;
use std::collections::BTreeMap;

// Cluster nearby vertices once per vehicle. Keep the original face colours.
pub fn distant(s: &Shape) -> Shape {
    let mut cells = std::collections::HashMap::new();
    let mut out = empty();
    let mut weights = Vec::new();
    let remap: Vec<_> = s
        .points
        .iter()
        .map(|&p| {
            let key = (p / 1.26).round().as_ivec3();
            let id = *cells.entry(key).or_insert_with(|| {
                weights.push(0.);
                out.points.push(Vec3::ZERO);
                out.points.len() - 1
            });
            out.points[id] += p;
            weights[id] += 1.;
            id
        })
        .collect();
    for (p, n) in out.points.iter_mut().zip(weights) {
        *p /= n;
    }
    let mut unique = std::collections::HashSet::new();
    for &[a, b, c, color] in &s.faces {
        let [a, b, c] = [remap[a], remap[b], remap[c]];
        if a == b || b == c || a == c {
            continue;
        }
        let mut key = [a, b, c];
        key.sort_unstable();
        if unique.insert(key) {
            out.faces.push([a, b, c, color]);
        }
    }
    out
}

pub fn seams(s: &Shape, m: usize) -> Shape {
    // Imported models often duplicate positions across material boundaries.
    let mut weld = std::collections::HashMap::new();
    let vertex: Vec<usize> = s
        .points
        .iter()
        .enumerate()
        .map(|(i, p)| *weld.entry((*p * 1000.).round().as_ivec3()).or_insert(i))
        .collect();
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
            let key = (vertex[i].min(vertex[j]), vertex[i].max(vertex[j]));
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
