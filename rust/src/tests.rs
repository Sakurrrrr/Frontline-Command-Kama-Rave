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
    assert_eq!(d.quarters.len(), 48);
    for p in presets() {
        assert!(valid(&p));
    }
    assert!(!valid(&[0; 7]));
    assert!(!valid(&[1, 2, 3, 4, 5, 50]));
    for c in &d.cards {
        assert!(!c.name.is_empty() && c.hp > 0. && c.slots.len() <= 3 && !c.slots.is_empty());
    }
    for i in 0..8 {
        assert!(game::inside(i, POINTS[i].0, POINTS[i].1));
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
    g.units[index].x = d.quarters[0][0] + 24.;
    g.units[index].y = d.quarters[0][1];
    g.order(d, 0, Order::Enter(p.id, 0));
    for _ in 0..60 {
        g.step(d, 0.05, false);
    }
    assert_eq!(g.units[index].house, Some(0));
    g.order(d, 0, Order::Move(p.id, 123., 123.));
    assert!(g.units[index].house.is_none());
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
    t.y = 900.;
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
    let host = Link::start(true, String::new(), 182736, 0, g.decks[0].clone());
    sleep(Duration::from_millis(300));
    let peer = Link::start(false, "127.0.0.1".into(), 182736, 3, g.decks[1].clone());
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
