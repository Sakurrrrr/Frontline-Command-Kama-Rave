//! Residential groups are computed once at load time. Stable ordering keeps
//! order and occupancy IDs identical on both clients.
use crate::data::{Data, Home};
use bevy::prelude::*;

#[derive(Clone, Copy)]
pub struct Lot {
    pub center: Vec2,
    along: Vec2,
    half: Vec2,
    pub roof: f32,
}
impl Lot {
    pub fn new(x: f32, y: f32, angle: f32, width: f32, depth: f32, roof: f32) -> Self {
        Self {
            center: Vec2::new(x, y),
            along: Vec2::from_angle(angle),
            half: Vec2::new(width, depth) * 0.5,
            roof,
        }
    }
    pub fn regional(&(x, y, a, k, d): &Home) -> Self {
        let (w, h, r) = if d[0] > 0 {
            (
                d[0] as f32,
                (d[1] as f32).min(d[0] as f32 * 0.94),
                d[2] as f32,
            )
        } else {
            match k {
                0 => (9., 6., 4.7),
                1 => (13., 8., 6.),
                _ => (26., 13., 9.),
            }
        };
        Self::new(x, y, a, w, h, r)
    }
    pub fn corners(&self) -> [Vec2; 4] {
        let x = self.along * (self.half.x + 2.);
        let y = self.along.perp() * (self.half.y + 2.);
        [
            self.center - x - y,
            self.center + x - y,
            self.center + x + y,
            self.center - x + y,
        ]
    }
    fn distance(&self, p: Vec2) -> f32 {
        let v = p - self.center;
        let local = Vec2::new(v.dot(self.along), v.dot(self.along.perp()));
        (local.abs() - self.half).max(Vec2::ZERO).length_squared()
    }
}

// Split across the widest gaps between streets. The middle bias avoids
// repeatedly peeling a handful of houses off a dense settlement.
pub const MAX_SPAN: f32 = 145.;
fn fits(group: &[Lot], lot: &Lot) -> bool {
    group.len() < 8
        && group
            .iter()
            .all(|other| other.center.distance_squared(lot.center) <= MAX_SPAN * MAX_SPAN)
}
fn partition(lots: &mut [Lot], out: &mut Vec<Vec<Lot>>, loose: &mut Vec<Lot>) {
    let n = lots.len();
    if n <= 8 {
        if n < 4 {
            loose.extend_from_slice(lots);
            return;
        }
        if lots.iter().all(|a| {
            lots.iter()
                .all(|b| a.center.distance_squared(b.center) <= MAX_SPAN * MAX_SPAN)
        }) {
            out.push(lots.to_vec());
            return;
        }
        // Separate remote houses before fitting the remainder to adjacent groups.
        let mut widest = (0., 0, 1);
        for axis in 0..2 {
            lots.sort_by(|a, b| a.center[axis].total_cmp(&b.center[axis]));
            for k in 1..n {
                let gap = lots[k].center[axis] - lots[k - 1].center[axis];
                if gap > widest.0 {
                    widest = (gap, axis, k);
                }
            }
        }
        let (_, axis, k) = widest;
        lots.sort_by(|a, b| a.center[axis].total_cmp(&b.center[axis]));
        let (a, b) = lots.split_at_mut(k);
        partition(a, out, loose);
        partition(b, out, loose);
        return;
    }
    let mut best = (f32::NEG_INFINITY, 0, n / 2);
    for axis in 0..2 {
        lots.sort_by(|a, b| a.center[axis].total_cmp(&b.center[axis]));
        for k in 4..=n - 4 {
            let gap = lots[k].center[axis] - lots[k - 1].center[axis];
            let balance = k.min(n - k) as f32 / n as f32;
            let score = (1. + gap) * (0.4 + balance);
            if score > best.0 {
                best = (score, axis, k);
            }
        }
    }
    let (_, axis, k) = best;
    lots.sort_by(|a, b| a.center[axis].total_cmp(&b.center[axis]));
    let (a, b) = lots.split_at_mut(k);
    partition(a, out, loose);
    partition(b, out, loose);
}

impl Data {
    pub fn group_houses(&mut self, mut lots: Vec<Lot>) {
        self.blocks.clear();
        self.quarters.clear();
        let mut loose = vec![];
        partition(&mut lots, &mut self.blocks, &mut loose);
        // Keep isolated buildings in the landscape without linking distant villages.
        while let Some(lot) = loose.pop() {
            let distance = |a: &Lot| a.center.distance_squared(lot.center);
            let nearest = |group: &[Lot]| group.iter().map(distance).fold(f32::INFINITY, f32::min);
            if let Some(b) = self
                .blocks
                .iter_mut()
                .filter(|b| fits(b, &lot))
                .min_by(|a, b| nearest(a).total_cmp(&nearest(b)))
            {
                b.push(lot);
                continue;
            }
            loose.sort_by(|a, b| distance(b).total_cmp(&distance(a)));
            let mut candidates = vec![lot];
            let mut selected = vec![];
            for (i, p) in loose.iter().enumerate().rev() {
                if distance(p) > MAX_SPAN * MAX_SPAN || candidates.len() == 8 {
                    break;
                }
                if fits(&candidates, p) {
                    candidates.push(*p);
                    selected.push(i);
                }
            }
            if candidates.len() >= 4 {
                for i in selected {
                    loose.remove(i);
                }
                self.blocks.push(candidates);
            }
        }
        for block in &self.blocks {
            let mean = block.iter().map(|b| b.center).sum::<Vec2>() / block.len() as f32;
            let house = block
                .iter()
                .min_by(|a, b| {
                    a.center
                        .distance_squared(mean)
                        .total_cmp(&b.center.distance_squared(mean))
                })
                .unwrap();
            let Vec2 { x, y } = house.center;
            let step = house.half.length() + 12.;
            let exit = if y + step < self.height - 25. {
                y + step
            } else {
                y - step
            };
            self.quarters.push([x, y, exit]);
        }
        // Warehouses on Kama remain independent of residential groups.
        if self.map == 0 {
            for &(x, z, _) in &self.points {
                let (a, b) = crate::data::site(x, z);
                self.quarters.push([a - 14., b - 9., b + 13.]);
                self.blocks
                    .push(vec![Lot::new(a - 14., b - 9., 0., 54., 31., 12.)]);
            }
        }
    }
    pub fn quarter_at(&self, p: Vec2, mut roof_distance: impl FnMut(&Lot) -> f32) -> Option<usize> {
        let mut nearest = None;
        let mut best = f32::INFINITY;
        for (i, group) in self.blocks.iter().enumerate() {
            for lot in group {
                let dist = lot.center.distance_squared(p);
                if dist > 160. * 160. {
                    continue;
                }
                let edge = lot.distance(p);
                let score = if edge <= 16. {
                    edge + dist * 0.0001
                } else {
                    32. + roof_distance(lot)
                };
                if score < best {
                    best = score;
                    nearest = Some(i);
                }
            }
        }
        nearest
    }
}
