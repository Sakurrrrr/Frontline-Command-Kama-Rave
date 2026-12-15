use super::*;
use std::sync::OnceLock;
fn data() -> &'static Data {
    static DATA: OnceLock<Data> = OnceLock::new();
    DATA.get_or_init(|| Data::load().0)
}
fn game() -> Game {
    let mut g = Game::new(
        data(),
        [0, 3],
        [presets()[0].clone(), presets()[0].clone()],
        450.,
        3000.,
        1800.,
        false,
    );
    g.ready = [true; 2];
    g
}
#[test]
fn catalog() {
    let d = data();
    assert_eq!(d.cards.len(), 337);
    assert_eq!(d.blocks.len(), d.quarters.len());
    let residential = &d.blocks[..d.blocks.len() - POINTS.len()];
    assert!(residential.iter().all(|b| (4..=8).contains(&b.len())));
    assert_eq!(residential.iter().map(Vec::len).sum::<usize>(), 163);
    for p in presets() {
        assert!(valid(&p));
    }
    assert!(!valid(&[0; 7]));
    assert!(!valid(&[1, 2, 3, 4, 5, 50]));
    for c in &d.cards {
        assert!(!c.name.is_empty() && c.hp > 0. && c.slots.len() <= 3 && !c.slots.is_empty());
    }
    for i in 0..POINTS.len() {
        assert!(game::inside(d, i, POINTS[i].0, POINTS[i].1));
    }
}
#[test]
fn transport() {
    let d = data();
    let mut g = game();
    let p = g
        .units
        .iter()
        .find(|v| v.side == 0 && v.passenger != 0)
        .unwrap()
        .clone();
    let index = g.units.iter().position(|u| u.id == p.id).unwrap();
    g.order(d, 0, Order::Unload(p.passenger));
    assert_eq!(g.units[index].passenger, 0);
    g.order(d, 0, Order::Load(p.id, p.passenger));
    for _ in 0..60 {
        g.step(d, 0.05, false);
    }
    assert_eq!(g.units[index].passenger, p.passenger);
    g.order(d, 0, Order::Unload(p.passenger));
    g.units[index].x = d.quarters[d.quarters.len() - 1][0] + 24.;
    g.units[index].y = d.quarters[d.quarters.len() - 1][1];
    g.order(d, 0, Order::Enter(p.id, d.quarters.len() - 1));
    for _ in 0..60 {
        g.step(d, 0.05, false);
    }
    assert_eq!(g.units[index].house, Some(d.quarters.len() - 1));
    g.order(d, 0, Order::Move(p.id, 123., 123.));
    assert!(g.units[index].house.is_none());
}
#[test]
fn residential_occupancy() {
    let d = data();
    let mut g = game();
    let mut a = g
        .units
        .iter()
        .find(|u| u.side == 0 && u.k() == 1)
        .unwrap()
        .clone();
    a.passenger = 0;
    a.x = d.quarters[0][0];
    a.y = d.quarters[0][1];
    a.stop();
    let mut b = a.clone();
    b.id = 98765;
    b.x += 26.;
    b.stop();
    g.units = vec![a.clone(), b.clone()];
    let target = |i: usize| {
        d.quarter_at(d.blocks[0][i].center, |_| f32::INFINITY)
            .unwrap()
    };
    assert_eq!(target(0), 0);
    assert_eq!(target(3), 0);
    g.order(d, 0, Order::Enter(a.id, target(0)));
    g.step(d, 0.05, false);
    assert_eq!(g.units[0].house, Some(0));
    g.order(d, 0, Order::Enter(b.id, target(3)));
    assert_eq!(g.units[1].enter, None);
    g.order(d, 0, Order::Move(a.id, a.x, d.quarters[0][2]));
    g.order(d, 0, Order::Enter(b.id, target(3)));
    assert_eq!(g.units[1].enter, Some(0));
}
#[test]
fn command_and_ai() {
    let d = data();
    let mut g = game();
    let u = g.units.iter_mut().find(|u| u.cmd && u.side == 0).unwrap();
    u.x = POINTS[0].0;
    u.y = POINTS[0].1;
    u.stop();
    for _ in 0..130 {
        g.step(d, 0.05, false);
    }
    assert_eq!(g.owner[0], 0);
    assert!(g.view(d, 1).units.iter().all(|u| u.side == 1));
    let mut g = game();
    for _ in 0..36010 {
        g.step(d, 0.05, true);
        if g.winner.is_some() {
            break;
        }
    }
    assert!(g.winner.is_some() && g.scores[1] > 0.);
}
#[test]
fn switches() {
    let d = data();
    let mut g = game();
    g.units.retain(|v| v.k() == 2);
    let t = &mut g.units[1];
    t.x = 100.;
    t.y = LANES[1];
    t.stop();
    for i in 0..3 {
        g.order(d, 0, Order::Toggle(g.units[0].id, i));
    }
    let h = g.units[1].hp;
    g.step(d, 0.04, false);
    assert_eq!(h, g.units[1].hp);
    assert!(!g.cues.iter().any(|c| c.vehicle(0).is_some()));
    g.order(d, 0, Order::Toggle(g.units[0].id, 0));
    g.step(d, 0.04, false);
    assert!(g.units[1].hp < h);
    assert!(!g.cues.is_empty() && g.cues.iter().all(|c| c.valid()));
}
#[test]
#[ignore]
fn network() {
    use std::{thread::sleep, time::Duration};
    let d = data();
    let mut g = game();
    let host = Link::start(
        true,
        String::new(),
        182736,
        0,
        g.decks[0].clone(),
        d.quarters.len(),
    );
    sleep(Duration::from_millis(300));
    let peer = Link::start(
        false,
        "127.0.0.1".into(),
        182736,
        3,
        g.decks[1].clone(),
        d.quarters.len(),
    );
    let wait = |link: &Link| {
        for _ in 0..300 {
            if let Some(v) = link.recv() {
                return v.unwrap();
            }
            sleep(Duration::from_millis(10));
        }
        panic!("timeout")
    };
    assert!(matches!(wait(&host), Message::Hello(_, 3, _)));
    assert!(matches!(wait(&peer), Message::Hello(_, 0, _)));
    host.send(Message::Frame(g.view(d, 1)));
    let Message::Frame(client) = wait(&peer) else {
        panic!()
    };
    let id = client.units[0].id;
    peer.send(Message::Orders(vec![Order::Move(id, 720., 550.)]));
    let Message::Orders(cmd) = wait(&host) else {
        panic!()
    };
    g.order(d, 1, cmd[0].clone());
    host.send(Message::Frame(g.view(d, 1)));
    let Message::Frame(client) = wait(&peer) else {
        panic!()
    };
    assert_eq!(client.units[0].a, 720.);
    peer.send(Message::Orders(vec![]));
    assert!(matches!(wait(&host),Message::Orders(cmd) if cmd.is_empty()));
    g.cash[1] = 100000.;
    g.owner[10] = 1;
    for n in g.decks[1].clone() {
        for _ in 0..stock(n) {
            g.order(d, 1, Order::Buy(n, 4));
        }
    }
    assert!(g.count(1) > 48);
    host.send(Message::Frame(g.view(d, 1)));
    let Message::Frame(client) = wait(&peer) else {
        panic!()
    };
    assert_eq!(client.count(1), g.count(1));
    assert_eq!(client.remaining[1], g.remaining[1]);
    assert!(client.remaining[0].iter().all(|&x| x == 0));
    peer.send(Message::Orders(vec![Order::Stop(id); client.count(1) * 3]));
    assert!(matches!(wait(&host), Message::Orders(v) if v.len()>128));
    // Exercise a snapshot larger than the old 64 KiB wire limit.
    use bincode::Options;
    let mut snapshot = g.view(d, 1);
    let mut copy = snapshot.units[0].clone();
    while snapshot.units.len() < max_entities() {
        copy.id += 1_000;
        snapshot.units.push(copy.clone());
    }
    let frame = Message::Frame(snapshot);
    assert!(bincode::options().serialized_size(&frame).unwrap() > 65536);
    host.send(frame);
    assert!(matches!(wait(&peer), Message::Frame(v) if v.units.len()==max_entities()));
}

#[test]
fn wreck_visibility_and_lifetime() {
    use crate::fx::{self, Cue};
    let mut g = game();
    g.units.retain(|v| v.k() == 2);
    g.units[1].hp = 0.;
    let mut cue = Cue::new(data(), &g.units[0], &g.units[1], 0, 15., false, false);
    assert!(!cue.for_player(0));
    assert!(cue.vehicle(0).is_none());
    assert!(cue.for_player(1));
    assert!(!cue.vehicle(1).unwrap().4);
    for _ in 0..fx::LIMIT + 2 {
        fx::record(&mut g.cues, cue.clone());
    }
    assert_eq!(g.cues.len(), fx::LIMIT);
    fx::advance(&mut g.cues, 0.4);
    assert!(g.cues[0].vehicle(1).unwrap().4);
    fx::advance(&mut g.cues, 6.6);
    assert!(g.cues.is_empty());
}

#[test]
fn match_stock() {
    let mut g = game();
    let d = data();
    g.owner[7] = 0;
    let before = g.remaining.clone();
    assert_eq!(before[0][48], stock(48) - 1);
    assert_eq!(before[0][3], stock(3) - 1);
    g.cash[0] = 0.;
    g.order(d, 0, Order::Buy(3, 1));
    g.order(d, 0, Order::Buy(usize::MAX, 1));
    assert_eq!(before, g.remaining);
    g.cash[0] = 100000.;
    let start = g.count(0);
    for _ in 0..before[0][3] {
        g.order(d, 0, Order::Buy(3, 1));
    }
    assert_eq!(g.count(0), start + 2 * before[0][3] as usize);
    assert!(g.count(0) > 24);
    assert_eq!(g.remaining[0][15], stock(15));
    g.units.retain(|u| u.side != 0);
    let cash = g.cash[0];
    g.order(d, 0, Order::Buy(3, 1));
    assert_eq!((cash, 0), (g.cash[0], g.count(0)));
    g.order(d, 0, Order::Buy(4, 1));
    assert_eq!(g.count(0), 2);
    assert_eq!(before[1], g.remaining[1]);
}
#[test]
fn neutral_reinforcements() {
    let d = data();
    let mut g = game();
    for _ in 0..150 {
        g.step(d, 0.05, false);
    }
    assert_eq!(g.owner, [-1; 12]);
    let unit = g.decks[0][0];
    let initial = (g.cash[0], g.count(0));
    g.order(d, 0, Order::Buy(unit, 1));
    assert_eq!(initial, (g.cash[0], g.count(0)));
    let pos = POINTS[7];
    for cmd in [false, true] {
        let u = g
            .units
            .iter_mut()
            .find(|u| u.side == 0 && u.cmd == cmd && u.passenger == 0)
            .unwrap();
        u.x = pos.0;
        u.y = pos.1;
        u.stop();
        for _ in 0..125 {
            g.step(d, 0.05, false);
        }
        assert_eq!(g.owner[7], if cmd { 0 } else { -1 });
    }
    assert_eq!(g.scores, [0., 0.]);
    assert!(!g.can_buy(1, unit, 1) && !g.can_buy(0, unit, 2));
    g.order(d, 0, Order::Buy(unit, 1));
    assert!(g.count(0) > initial.1);
    let u = g.units.last().unwrap();
    assert!(game::inside(d, 7, u.x, u.y));
}
#[test]
fn steering_and_squads() {
    let mut g = game();
    g.units.retain(|v| v.side == 0 && v.k() == 2);
    let u = &mut g.units[0];
    u.a = u.x;
    u.b = u.y + 200.;
    g.step(data(), 0.05, false);
    assert!((0.01..0.15).contains(&g.units[0].yaw));
    for _ in 0..45 {
        g.step(data(), 0.05, false);
    }
    assert!((g.units[0].yaw - std::f32::consts::FRAC_PI_2).abs() < 0.01);
    for army in 0..7 {
        let n: Vec<_> = [3, 4, 5, 27, 28, 29].map(|i| squad(army * 48 + i)).to_vec();
        assert_eq!(n, [10, 11, 12, 13, 14, 15]);
    }
}
#[test]
fn ai_opens_route() {
    let mut g = game();
    for _ in 0..550 {
        g.step(data(), 0.05, true);
    }
    assert_eq!(g.owner[10], 1);
}

#[test]
fn all_model_variants() {
    let (_, g) = Data::load();
    for (model, s) in g.models.iter().skip(9).enumerate() {
        let check = |shape: &data::Shape| {
            assert!(!shape.faces.is_empty(), "{model}");
            assert!(shape.points.iter().all(|p| p.is_finite()));
            assert!(shape
                .faces
                .iter()
                .all(|f| f[..3].iter().all(|&i| i < shape.points.len())));
        };
        if let Some(full) = scene::fleet::custom(model + 9) {
            check(&full);
            check(&scene::finish::seams(&full, model));
            if scene::fleet::split(model) {
                let a = scene::fleet::custom(model + 1009).unwrap();
                let b = scene::fleet::custom(model + 2009).unwrap();
                check(&a);
                check(&b);
                assert_eq!(a.faces.len() + b.faces.len(), full.faces.len());
            }
            continue;
        }
        check(s);
        check(&scene::finish::seams(s, model));
        let kit = scene::kit(model, s);
        assert!(!kit.faces.is_empty() && kit.points.iter().all(|p| p.is_finite()));
        if matches!(model % 24 / 3, 2 | 3) {
            let a = scene::assembly(s, false);
            let b = scene::assembly(s, true);
            assert!(!a.faces.is_empty() && !b.faces.is_empty());
            assert_eq!(a.faces.len() + b.faces.len(), s.faces.len());
        }
    }
}

#[test]
fn fleet_labels() {
    let mut ids = std::collections::HashSet::new();
    for (m, name) in scene::fleet::SHEET {
        assert!(ids.insert(m));
        assert_eq!(data().cards[m].name, name);
        assert!(scene::fleet::custom(m + 9).is_some());
        if m % 24 / 3 == 5 {
            assert_eq!(data().cards[m - 12].transport, name);
        }
    }
}
#[test]
fn regional_maps() {
    for id in 1..=2 {
        let (d, _) = maps::load(id);
        assert!(d.width > WIDTH && d.height > HEIGHT);
        assert_eq!(d.surface.len(), d.pixels() * d.pixel_rows());
        assert_eq!(d.ground.len(), (d.grid() + 1) * (d.grid_rows() + 1));
        assert_eq!(d.index(d.width, d.height), d.surface.len() - 1);
        assert!(d.height(d.width, d.height).is_finite());
        if id == 1 {
            assert_eq!(d.homes.len(), 7229);
            assert_eq!((d.width, d.height), (8740., 5400.));
            assert!(d.homes.iter().all(|h| h.0 >= 25. && h.0 < d.width));
            for i in 0..12 {
                for (x, y) in game::polygon(&d, i) {
                    assert!(x > 0. && x < d.width && y > 0. && y < d.height);
                }
            }
            assert!(d.surface.contains(&9));
            assert!(d.homes.iter().filter(|h| h.4[0] > 0).count() == 3459);
        }
        assert!(d.homes.len() > 900);
        assert_eq!(d.blocks.len(), d.quarters.len());
        assert!(d.blocks.iter().all(|b| (4..=8).contains(&b.len())));
        let assigned = d.blocks.iter().map(Vec::len).sum::<usize>();
        println!("{assigned} of {} homes", d.homes.len());
        assert!(assigned * 10 >= d.homes.len() * 9);
        let largest = d
            .blocks
            .iter()
            .flat_map(|b| {
                b.iter()
                    .flat_map(|a| b.iter().map(move |c| a.center.distance(c.center)))
            })
            .fold(0., f32::max);
        assert!(largest <= quarters::MAX_SPAN);
        println!("Map {id}: {} blocks, max span {largest}", d.blocks.len());
        for (i, b) in d.blocks.iter().enumerate().step_by(19) {
            for lot in b {
                assert_eq!(d.quarter_at(lot.center, |_| f32::INFINITY), Some(i));
            }
        }
        assert!(d.ground.iter().all(|v| v.is_finite() && *v >= 0.));
        assert_eq!(d.mini.len(), (if id == 1 { 276 } else { 360 }) * 180 * 3);
        for code in [4, 6, 7, 8] {
            assert!(d.surface.contains(&code));
        }
        for (j, &(x, y, _)) in d.points.iter().enumerate() {
            assert!(game::inside(&d, j, x, y));
            assert_eq!((0..12).filter(|&i| game::inside(&d, i, x, y)).count(), 1);
        }
        let mut g = Game::new(
            &d,
            [0, 3],
            [presets()[0].clone(), presets()[0].clone()],
            450.,
            3000.,
            1800.,
            false,
        );
        g.ready = [true; 2];
        let p = g
            .units
            .iter()
            .find(|u| u.passenger != 0 && u.side == 0)
            .unwrap()
            .clone();
        g.order(&d, 0, Order::Unload(p.passenger));
        let i = d.quarters.len() - 1;
        let u = g.units.iter_mut().find(|u| u.id == p.id).unwrap();
        u.x = d.quarters[i][0] + 2.;
        u.y = d.quarters[i][1];
        g.order(&d, 0, Order::Enter(p.id, i));
        for _ in 0..1300 {
            g.step(&d, 0.05, true);
        }
        assert_eq!(g.owner[10], 1);
        assert_eq!(
            g.units.iter().find(|u| u.id == p.id).unwrap().house,
            Some(i)
        );
    }
}
