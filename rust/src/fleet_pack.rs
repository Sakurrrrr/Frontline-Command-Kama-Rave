//! KRM1 stores local Y-up vertex positions and RGB triangles, sorted by moving part.
//! Keep the compact bytes in RAM, expanding only visible meshes on a cache miss.
use crate::data::Shape;
use bevy::prelude::*;
use std::path::Path;
struct Entry {
    start: usize,
    vertices: usize,
    faces: usize,
    first: usize,
    second: usize,
}
#[derive(Default)]
pub struct Pack {
    bytes: Vec<u8>,
    entries: Vec<Entry>,
}
fn word(s: &[u8]) -> usize {
    u32::from_le_bytes(s[..4].try_into().unwrap()) as usize
}
fn point(s: &[u8]) -> Vec3 {
    Vec3::from_array(std::array::from_fn(|i| {
        f32::from_bits(word(&s[i * 4..]) as u32)
    }))
}
impl Pack {
    pub fn load(path: &Path) -> Option<Self> {
        if path.metadata().ok()?.len() > 128 * 1024 * 1024 {
            return None;
        }
        Self::parse(std::fs::read(path).ok()?)
    }
    fn parse(bytes: Vec<u8>) -> Option<Self> {
        let mut rest = bytes.strip_prefix(b"KRM1")?;
        let mut entries = Vec::new();
        for m in 0..336 {
            let head = rest.get(..20)?;
            let [id, n, f, a, b] = std::array::from_fn(|i| word(&head[4 * i..]));
            if id != m
                || !(3..=48000).contains(&n)
                || !(1..=16000).contains(&f)
                || a == 0
                || a > b
                || b > f
            {
                return None;
            }
            if (m % 24 / 3 == 1 && !(a < b && b < f)) || (m % 24 / 3 == 6 && a == f) {
                return None;
            }
            rest = &rest[20..];
            let start = bytes.len() - rest.len();
            let data = rest.get(..n * 12 + f * 16)?;
            for v in data[..n * 12].chunks_exact(12) {
                let p = point(v);
                if !p.is_finite() || p.abs().max_element() > 60. {
                    return None;
                }
            }
            for tri in data[n * 12..].chunks_exact(16) {
                if [0, 4, 8].iter().any(|&i| word(&tri[i..]) >= n) {
                    return None;
                }
            }
            entries.push(Entry {
                start,
                vertices: n,
                faces: f,
                first: a,
                second: b,
            });
            rest = &rest[data.len()..];
        }
        rest.is_empty().then_some(Self { bytes, entries })
    }
    pub fn has(&self, m: usize) -> bool {
        m < self.entries.len()
    }
    pub fn split(&self, m: usize) -> bool {
        self.entries.get(m).is_some_and(|e| e.first < e.faces)
    }
    pub fn shape(&self, key: usize) -> Option<Shape> {
        let e = self.entries.get(key % 1000)?;
        let range = match key / 1000 {
            0 => 0..e.faces,
            1 => 0..e.first,
            2 => e.first..e.second,
            4 => e.second..e.faces,
            _ => return None,
        };
        if range.is_empty() {
            return None;
        }
        let (verts, tris) = self.bytes[e.start..].split_at(e.vertices * 12);
        Some(Shape {
            points: verts.chunks_exact(12).map(point).collect(),
            faces: range
                .map(|j| std::array::from_fn(|i| word(&tris[j * 16 + 4 * i..])))
                .collect(),
        })
    }
}
#[test]
fn validate_local_pack() {
    assert!(Pack::parse(b"KRM1".to_vec()).is_none());
    if let Some(path) = std::env::var_os("KAMA_TEST_PACK") {
        let p = Pack::load(Path::new(&path)).unwrap();
        for i in 0..336 {
            let full = p.shape(i).unwrap();
            if i % 24 / 3 != 1 {
                let lod = crate::scene::finish::distant(&full);
                assert!(
                    !lod.faces.is_empty() && lod.faces.len() <= full.faces.len(),
                    "{i}"
                );
                assert!(lod.points.iter().all(|v| v.is_finite()));
            }
            let edges = crate::scene::finish::seams(&full, i);
            assert!(edges.points.iter().all(|v| v.is_finite()));
            if p.split(i) {
                let total: usize = [1000, 2000, 4000]
                    .iter()
                    .filter_map(|j| p.shape(i + j))
                    .map(|s| s.faces.len())
                    .sum();
                assert_eq!(total, full.faces.len());
            }
        }
    }
}
