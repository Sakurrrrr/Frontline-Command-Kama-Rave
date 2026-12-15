use super::*;
use egui::{pos2, vec2, Align2, Color32 as Col, FontId, Pos2, Rect, RichText as Text, Stroke, Ui};
use Order::*;
const INK: Col = Col::from_rgb(15, 24, 27);
const MINT: Col = Col::from_rgb(172, 218, 122);
const PALE: Col = Col::from_rgb(223, 233, 221);
const GOLD: Col = Col::from_rgb(252, 189, 89);
const BLUE: Col = Col::from_rgb(113, 211, 255);
const RED: Col = Col::from_rgb(255, 132, 108);
fn panel() -> egui::Frame {
    egui::Frame::none()
        .fill(Col::from_rgba_unmultiplied(13, 23, 26, 241))
        .stroke(Stroke::new(1_f32, Col::from_rgb(77, 98, 90)))
        .inner_margin(13.)
}
fn button(ui: &mut Ui, name: impl Into<String>, active: bool, width: f32) -> bool {
    let btn = egui::Button::new(
        Text::new(name)
            .color(if active { INK } else { PALE })
            .size(14.)
            .strong(),
    )
    .fill(if active {
        MINT
    } else {
        Col::from_rgb(42, 59, 58)
    })
    .rounding(2.);
    ui.add_sized([width, 30.], btn).clicked()
}
fn head(ui: &mut Ui, t: &str) {
    ui.label(Text::new(t).size(12.).strong().color(MINT));
}
fn title(ui: &mut Ui) {
    head(ui, "F C    /    1.2.0       •       K A M A   R A V E");
    ui.label(
        Text::new("FRONTLINE COMMAND")
            .size(28.)
            .color(PALE)
            .strong(),
    );
    ui.separator();
}
fn army(ui: &mut Ui, id: &str, a: &mut usize) {
    egui::ComboBox::from_id_salt(id)
        .width(160.)
        .selected_text(ARMIES[*a])
        .show_ui(ui, |ui| {
            for (i, name) in ARMIES.iter().enumerate() {
                ui.selectable_value(a, i, *name);
            }
        });
}
fn stats(ui: &mut Ui, c: &Card, model: usize) {
    if model % 24 / 3 == 1 {
        ui.colored_label(MINT, format!("Отряд · {} человек", squad(model)));
    }
    ui.label(Text::new(&c.name).color(PALE).size(19.).strong());
    ui.label(format!(
        "Резерв  {}     Прочность  {:.0}     Броня  {:.0}%",
        c.cost, c.hp, c.armor
    ));
    ui.label(format!(
        "Скорость  {:.0}     Обзор  {:.0}",
        c.speed, c.vision
    ));
    if !c.transport.is_empty() {
        ui.colored_label(BLUE, format!("Транспорт   {}", c.transport));
    }
    for w in &c.slots {
        ui.label(format!(
            "{}    {:.0} / {:.0} / {:.2} с",
            w.title, w.power, w.range, w.delay
        ));
    }
}
fn deck(ui: &mut Ui, s: &mut State, d: &Data) {
    ui.set_width(655.);
    head(ui, "АРСЕНАЛ    /    КОНСТРУКТОР ДЕК");
    ui.horizontal(|ui| {
        let prev = s.army;
        army(ui, "army", &mut s.army);
        if prev != s.army {
            s.slot = s.decks.active[s.army];
            s.draft = s.decks.current(s.army);
        }
        for i in 0..3 {
            if button(ui, format!("Дека {}", i + 1), s.slot == i, 82.) {
                s.slot = i;
                s.draft = s.decks.decks[s.army][i].clone();
            }
        }
        if button(ui, "Назад", false, 90.) {
            s.edit = false;
            s.notice.clear();
        }
    });
    ui.horizontal(|ui| {
        ui.label("Поиск");
        ui.text_edit_singleline(&mut s.search);
        if ui.button("Сброс").clicked() {
            s.search.clear();
        }
        ui.colored_label(
            GOLD,
            format!(
                "{} / 60 очков    {} карт",
                s.draft.iter().map(|n| n % 3 + 1).sum::<usize>(),
                s.draft.len()
            ),
        );
    });
    ui.separator();
    egui::ScrollArea::vertical()
        .max_height((ui.ctx().screen_rect().height() - 355.).max(125.))
        .show(ui, |ui| {
            for (k, role) in ROLES.iter().enumerate() {
                head(ui, role);
                egui::Grid::new(k).num_columns(3).show(ui, |ui| {
                    for j in 0..6 {
                        let n = k * 3 + j % 3 + j / 3 * 24;
                        let c = &d.cards[s.army * 48 + n];
                        if !format!("{} {}", c.name, c.transport)
                            .to_lowercase()
                            .contains(&s.search.to_lowercase())
                        {
                            continue;
                        }
                        let selected = s.draft.contains(&n);
                        let res = ui.add_sized(
                            [200., 35.],
                            egui::Button::new(
                                Text::new(format!(
                                    "{} {}  / {}  ×{}",
                                    if selected { "+" } else { " " },
                                    c.name,
                                    n % 3 + 1,
                                    stock(n)
                                ))
                                .color(if selected {
                                    INK
                                } else {
                                    PALE
                                }),
                            )
                            .fill(if selected {
                                MINT
                            } else {
                                Col::from_rgb(42, 59, 58)
                            }),
                        );
                        if res.hovered() {
                            s.inspect = n;
                        }
                        if res.clicked() {
                            if selected {
                                s.draft.retain(|&id| id != n);
                            } else {
                                s.draft.push(n);
                            }
                        }
                        if j % 3 == 2 {
                            ui.end_row();
                        }
                    }
                });
            }
        });
    ui.separator();
    head(ui, "УРОН  /  РАДИУС  /  ИНТЕРВАЛ");
    stats(ui, &d.cards[s.army * 48 + s.inspect], s.inspect);
    ui.horizontal(|ui| {
        if button(ui, "Сохранить и выбрать", true, 200.) {
            if valid(&s.draft) {
                s.decks.decks[s.army][s.slot] = s.draft.clone();
                s.decks.active[s.army] = s.slot;
                match s.decks.save() {
                    Ok(()) => {
                        s.edit = false;
                        s.notice = "Дека сохранена".into();
                    }
                    Err(e) => s.notice = e.to_string(),
                }
            } else {
                s.notice = "6–40 карт, до 60 очков, нужна наземная карта".into();
            }
        }
        if button(ui, "Стандартная", false, 140.) {
            s.draft = presets()[s.slot].clone();
        }
    });
}
pub fn menu(ctx: &egui::Context, s: &mut State, d: &Data, exit: &mut EventWriter<AppExit>) {
    let mut style = (*ctx.style()).clone();
    style.spacing.item_spacing = vec2(7., 6.);
    style.visuals.override_text_color = Some(PALE);
    ctx.set_style(style);
    egui::Window::new("HQ")
        .title_bar(false)
        .resizable(false)
        .collapsible(false)
        .frame(panel())
        .anchor(Align2::LEFT_CENTER, [24., 0.])
        .show(ctx, |ui| {
            if s.edit {
                deck(ui, s, d);
            } else {
                ui.set_width(363.);
                title(ui);
                if s.link.is_some() {
                    ui.label("Подключение   /   TCP 38471");
                    if button(ui, "Отмена", false, 350.) {
                        s.reset();
                    }
                } else {
                    ui.horizontal(|ui| {
                        for i in [1, 2, 0] {
                            if button(ui, crate::maps::NAMES[i], d.map == i, 111.) {
                                s.map = i;
                                s.minimap = None;
                                s.notice.clear();
                            }
                        }
                    });
                    ui.label(format!(
                        "{} × {}    •    {} гарнизонов",
                        d.width,
                        d.height,
                        d.quarters.len()
                    ));
                    if d.map != 0 {
                        ui.small("© OpenStreetMap · OpenFreeMap · © OpenMapTiles");
                    }
                    ui.horizontal(|ui| {
                        ui.vertical(|ui| {
                            head(ui, "АРМИЯ");
                            army(ui, "mine", &mut s.army);
                        });
                        ui.vertical(|ui| {
                            head(ui, "СОПЕРНИК • ИИ");
                            army(ui, "bot", &mut s.rival);
                        });
                    });
                    ui.horizontal(|ui| {
                        if button(
                            ui,
                            format!("Арсенал   /   Дека {}", s.decks.active[s.army] + 1),
                            false,
                            174.,
                        ) {
                            s.edit = true;
                            s.slot = s.decks.active[s.army];
                            s.draft = s.decks.current(s.army);
                            s.inspect = s.draft[0];
                            s.search.clear();
                            s.notice.clear();
                        }
                        if button(
                            ui,
                            if s.elim {
                                "Уничтожение"
                            } else {
                                "Захват"
                            },
                            false,
                            174.,
                        ) {
                            s.elim = !s.elim;
                        }
                    });
                    ui.horizontal(|ui| {
                        if button(ui, format!("Резерв {}", s.cash), false, 119.) {
                            s.cash = match s.cash {
                                450 => 1500,
                                1500 => 2000,
                                _ => 450,
                            };
                        }
                        if button(ui, format!("Цель {}", s.goal), false, 110.) {
                            s.goal = match s.goal {
                                1500 => 3000,
                                3000 => 5000,
                                _ => 1500,
                            };
                        }
                        if button(ui, format!("{} мин", s.minutes), false, 110.) {
                            s.minutes = s.minutes % 45 + 15;
                        }
                    });
                    if button(ui, "НАЧАТЬ  /  ПРОТИВ ИИ", true, 355.) {
                        s.start(d, s.rival, presets()[1].clone());
                    }
                    ui.add_space(6.);
                    ui.separator();
                    head(ui, "СЕТЕВАЯ ИГРА    /    1 × 1");
                    ui.horizontal(|ui| {
                        ui.add(
                            egui::TextEdit::singleline(&mut s.ip)
                                .desired_width(180.)
                                .hint_text("IP хоста"),
                        );
                        ui.add(
                            egui::TextEdit::singleline(&mut s.pin)
                                .desired_width(145.)
                                .password(true)
                                .hint_text("Код • 6 цифр")
                                .char_limit(6),
                        );
                    });
                    ui.horizontal(|ui| {
                        for host in [true, false] {
                            if button(
                                ui,
                                if host {
                                    "Создать матч"
                                } else {
                                    "Подключиться"
                                },
                                false,
                                174.,
                            ) {
                                if s.pin.len() == 6 && s.pin.bytes().all(|n| n.is_ascii_digit()) {
                                    s.side = usize::from(!host);
                                    s.link = Some(Link::start(
                                        host,
                                        s.ip.clone(),
                                        s.pin.parse::<u32>().unwrap() | ((d.map as u32) << 20),
                                        s.army,
                                        s.decks.current(s.army),
                                        d.quarters.len(),
                                    ));
                                    s.notice = if host {
                                        "Ожидание соперника"
                                    } else {
                                        "Подключение…"
                                    }
                                    .into();
                                } else {
                                    s.notice = "Укажите общий шестизначный код".into();
                                }
                            }
                        }
                    });
                    ui.separator();
                    ui.horizontal(|ui| {
                        if button(
                            ui,
                            if s.low {
                                "Лес • экономно"
                            } else {
                                "Лес • подробно"
                            },
                            false,
                            174.,
                        ) {
                            s.low = !s.low;
                        }
                        if button(ui, "Выйти", false, 174.) {
                            exit.send(AppExit::Success);
                        }
                    });
                }
            }
            if !s.notice.is_empty() {
                ui.colored_label(GOLD, &s.notice);
            }
        });
    if s.edit {
        let c = &d.cards[s.army * 48 + s.inspect];
        let p = ctx.screen_rect().size();
        let center = pos2(p.x * 0.76, p.y * 0.8);
        ctx.layer_painter(egui::LayerId::background()).text(
            center,
            Align2::CENTER_CENTER,
            &c.name,
            FontId::proportional(24.),
            PALE,
        );
    }
}
fn project(cam: &Camera, gt: &GlobalTransform, d: &Data, x: f32, y: f32, h: f32) -> Option<Pos2> {
    cam.world_to_viewport(gt, Vec3::new(x, d.height(x, y) + h, y))
        .ok()
        .map(|p| pos2(p.x, p.y))
}
fn ground(cam: &Camera, gt: &GlobalTransform, d: &Data, p: Pos2) -> Option<Vec2> {
    let ray = cam.viewport_to_world(gt, Vec2::new(p.x, p.y)).ok()?;
    if ray.direction.y >= -0.01 {
        return None;
    }
    let (mut a, mut b) = (0., (ray.origin.y + 5.) / -ray.direction.y);
    for _ in 0..19 {
        let t = (a + b) * 0.5;
        let m = ray.get_point(t);
        if m.y > d.height(m.x, m.z) {
            a = t;
        } else {
            b = t;
        }
    }
    let v = ray.get_point(b);
    Some(Vec2::new(v.x, v.z))
}
fn team(i: usize, side: usize) -> Col {
    if i == side {
        BLUE
    } else {
        RED
    }
}
fn tag(p: &egui::Painter, at: Pos2, name: &str, color: Col, w: f32) {
    p.rect_filled(Rect::from_center_size(at, vec2(w, 21.)), 1., INK);
    p.text(
        at,
        Align2::CENTER_CENTER,
        name,
        FontId::proportional(13.),
        color,
    );
}
pub fn battle(
    ctx: &egui::Context,
    s: &mut State,
    d: &Data,
    cam: &Camera,
    gt: &GlobalTransform,
    keys: &ButtonInput<KeyCode>,
    mouse: &ButtonInput<MouseButton>,
    delta: Vec2,
    wheel: f32,
    dt: f32,
) {
    use KeyCode::*;
    let g = s.game.as_ref().unwrap();
    if !g.lane_open(s.side, 0, s.lane) {
        s.lane = (0..6)
            .find(|&l| g.lane_open(s.side, 0, l))
            .unwrap_or(1 + 3 * s.side);
    }
    let side = s.side;
    let area = ctx.screen_rect();
    let cursor = ctx.pointer_hover_pos().unwrap_or(pos2(-100., -100.));
    let painter = ctx.layer_painter(egui::LayerId::background());
    let pointer = ground(cam, gt, d, cursor);
    let mut back = false;
    let point = |x, y, h| project(cam, gt, d, x, y, h);
    let label = |u: &Unit| {
        point(
            u.x,
            u.y,
            u.lift() + if u.house.is_some() { 12. } else { 6. },
        )
    };
    let visible: Vec<_> = g
        .units
        .iter()
        .filter(|u| u.passenger == 0 && g.visible(d, side, u))
        .collect();
    let picked = visible
        .iter()
        .filter(|u| u.side == side && s.selected.contains(&u.id))
        .copied()
        .collect::<Vec<_>>();
    // Share the displaced label positions between drawing and mouse selection.
    let mut tags = std::collections::HashMap::new();
    let mut taken = Vec::<Rect>::new();
    for u in &visible {
        let Some(pos) = label(u) else { continue };
        if !area.expand(20.).contains(pos) {
            continue;
        }
        let wide = s.eye.dist < 430. || picked.len() == 1 && s.selected.contains(&u.id);
        let size = vec2(
            if wide { 152. } else { 57. },
            if u.cmd || u.house.is_some() || u.bus() {
                48.
            } else {
                27.
            },
        );
        let mut at = pos - vec2(0., 15.);
        for j in 0..50 {
            let r = Rect::from_center_size(at - vec2(0., (size.y - 27.) / 2.), size);
            if !taken.iter().any(|b| r.intersects(*b)) {
                taken.push(r);
                break;
            }
            let sign = if j % 2 == 0 { 1. } else { -1. };
            at = pos
                + vec2(
                    sign * (1 + j % 6 / 2) as f32 * size.x,
                    -15. - (j / 6) as f32 * 50.,
                );
            if at.x < size.x / 2. || at.x > area.right() - size.x / 2. {
                at.x = pos.x;
                at.y = pos.y - 65. - (j / 6) as f32 * 50.;
            }
        }
        tags.insert(u.id, at);
    }
    let mut nearest = None;
    let mut gap = 30.;
    for u in &visible {
        if let Some(p) = label(u) {
            let dist = cursor
                .distance(*tags.get(&u.id).unwrap_or(&p))
                .min(point(u.x, u.y, 2. + u.lift()).map_or(5000., |pos| cursor.distance(pos)));
            if dist < gap {
                gap = dist;
                nearest = Some(*u);
            }
        }
    }
    let mut hover = None;
    if picked.len() == 1 && picked[0].k() == 1 && s.eye.dist < 950. {
        if let Some(pos) = pointer {
            hover = d.quarter_at(pos, |lot| {
                point(lot.center.x, lot.center.y, lot.roof)
                    .map(|p| p.distance(cursor))
                    .filter(|&gap| gap < (6200. / s.eye.dist).clamp(7., 55.))
                    .unwrap_or(f32::INFINITY)
            });
        }
    }
    if g.deploy() {
        let x = if side == 0 { 0. } else { d.width - 280. };
        let strip: Vec<_> = [(x, 0.), (x + 280., 0.), (x + 280., d.height), (x, d.height)]
            .iter()
            .filter_map(|&(a, b)| point(a, b, 1.))
            .collect();
        if strip.len() == 4 {
            painter.add(egui::Shape::convex_polygon(
                strip,
                MINT.gamma_multiply(0.1),
                (1.5, MINT),
            ));
        }
    }
    if s.eye.dist > 185. {
        for (i, &(x, y, name)) in d.points.iter().enumerate() {
            let own = g.owner[i];
            let color = if own < 0 {
                PALE
            } else {
                team(own as usize, side)
            };
            let shape: Vec<_> = polygon(d, i)
                .iter()
                .filter_map(|&(a, b)| point(a, b, 0.8))
                .collect();
            if shape.len() == 6 {
                painter.add(egui::Shape::convex_polygon(
                    shape,
                    color.gamma_multiply(0.13),
                    Stroke::new(1.6_f32, color),
                ));
            }
            if let Some(p) = point(x, y, 4.) {
                let caption = if i < 6 {
                    format!("+{}   {}", value(i), name)
                } else {
                    name.into()
                };
                tag(&painter, p, &caption, color, 107.);
                if g.cap[i] != 0. {
                    painter.line_segment(
                        [
                            p + vec2(-52., 12.),
                            p + vec2(-52. + 104. * g.cap[i].abs(), 12.),
                        ],
                        Stroke::new(3_f32, team(usize::from(g.cap[i] < 0.), side)),
                    );
                }
            }
        }
    }
    for i in visible
        .iter()
        .filter_map(|u| u.house)
        .filter(|i| Some(*i) != hover)
        .chain(hover)
    {
        let q = &d.quarters[i];
        let owner = visible.iter().find(|u| u.house == Some(i));
        if hover != Some(i) && (owner.is_none() || s.eye.dist > 630.) {
            continue;
        }
        let c = owner.map_or(MINT, |u| team(u.side, side));
        for lot in &d.blocks[i] {
            let pts: Vec<_> = lot
                .corners()
                .iter()
                .filter_map(|p| point(p.x, p.y, 1.))
                .collect();
            if pts.len() == 4 {
                painter.add(egui::Shape::convex_polygon(
                    pts,
                    c.gamma_multiply(0.16),
                    Stroke::new(2_f32, c),
                ));
            }
        }
        if hover == Some(i) {
            if let Some(p) = point(q[0], q[1], 19.) {
                let count = d.blocks[i].len();
                let title = if count == 1 {
                    "Склад".to_owned()
                } else {
                    format!("Квартал • домов {count}")
                };
                let action = if owner.is_some() {
                    "Занято"
                } else {
                    "ПКМ — занять"
                };
                tag(&painter, p, &format!("{title}   |   {action}"), c, 252.);
            }
        }
    }
    for &u in &visible {
        let Some(p) = label(u) else { continue };
        let selected = s.selected.contains(&u.id);
        let c = if selected { MINT } else { team(u.side, side) };
        if selected {
            let pts: Vec<_> = (0..36)
                .filter_map(|i| {
                    let a = i as f32 * std::f32::consts::TAU / 36.;
                    let r = if u.k() == 1 { 8. } else { 18. * SCALE[u.k()] };
                    point(u.x + a.cos() * r, u.y + a.sin() * r, 0.4)
                })
                .collect();
            if pts.len() == 36 {
                painter.add(egui::Shape::closed_line(pts, Stroke::new(1.8_f32, PALE)));
            }
            if u.dist(u.a, u.b) > 3. {
                if let (Some(a), Some(b)) = (point(u.x, u.y, 1.), point(u.a, u.b, 1.)) {
                    painter.line_segment([a, b], (1.6, MINT));
                    painter.circle_stroke(b, 6., (2., MINT));
                }
            }
        }

        if !keys.pressed(KeyH) {
            let close = s.eye.dist < 430. || selected && picked.len() == 1;
            let w = if close { 148. } else { 49. };
            let text = if u.cmd {
                "КШМ"
            } else if close {
                u.name(d)
            } else {
                ["РЗВ", "ПЕХ", "ТНК", "ПДР", "РЕМ", "ТРН", "ВРТ", "СМЛ"][u.k()]
            };
            let Some(&at) = tags.get(&u.id) else {
                continue;
            };
            if at.distance(p) > 24. {
                painter.line_segment([p, at], (1., c.gamma_multiply(0.65)));
            }
            tag(&painter, at, text, c, w);
            painter.rect_filled(
                Rect::from_min_size(at + vec2(-w / 2., 10.), vec2(w * u.hp / u.card(d).hp, 3.)),
                0.,
                c,
            );
            let extra = if u.cmd {
                "ШТАБ"
            } else if u.house.is_some() {
                "ГАРНИЗОН"
            } else if u.bus() && g.units.iter().any(|v| v.passenger == u.id) {
                "ПЕХОТА"
            } else if u.k() < 6 && d.forest(u.x, u.y) {
                "ЛЕС"
            } else {
                ""
            };
            if !extra.is_empty() {
                tag(&painter, at - vec2(0., 21.), extra, GOLD, 78.);
            }
        }
    }
    let mut center = keys.just_pressed(KeyC);
    egui::Window::new("reserve")
        .anchor(Align2::LEFT_TOP, [10., 10.])
        .title_bar(false)
        .resizable(false)
        .frame(panel())
        .show(ctx, |ui| {
            ui.horizontal(|ui| {
                if button(
                    ui,
                    format!("{:.0}   +{}  /  РЕЗЕРВ", g.cash[side], g.income(side)),
                    s.shop,
                    156.,
                ) {
                    s.shop = !s.shop;
                }
                let hq = g.remaining[side][48];
                if ui
                    .add_enabled(
                        g.can_buy(side, 48, s.lane) && g.cash[side] >= d.cards[336].cost as f32,
                        egui::Button::new(format!("ШТАБ  {}  ×{}", d.cards[336].cost, hq)),
                    )
                    .clicked()
                {
                    s.queued.push(Buy(48, s.lane));
                }
                ui.label(format!("В строю  {}", g.count(side)));
                if s.stats {
                    ui.label(format!("{:.0} FPS", s.fps));
                }
            });
            if !g.lane_open(side, 0, s.lane) {
                ui.colored_label(
                    MINT,
                    if g.can_buy(side, 48, s.lane) {
                        "Вызовите резервную КШМ кнопкой «ШТАБ»"
                    } else {
                        "Поставьте КШМ на точку ввода на 6 секунд"
                    },
                );
            }
            if s.shop {
                ui.horizontal_wrapped(|ui| {
                    for (k, t) in ["РЗВ", "ПЕХ", "ТНК", "ПДР", "РЕМ", "ТРН", "ВРТ", "СМЛ"]
                        .iter()
                        .enumerate()
                    {
                        if button(ui, *t, k == s.tab, 50.) {
                            s.tab = k;
                        }
                    }
                });
                let mut count = 0;
                egui::Grid::new("recruits").num_columns(3).show(ui, |ui| {
                    for &id in &g.decks[side] {
                        if id % 24 / 3 != s.tab {
                            continue;
                        }
                        let c = &d.cards[g.armies[side] * 48 + id];
                        let left = g.remaining[side][id];
                        let r = ui.add_enabled(
                            g.can_buy(side, id, s.lane) && g.cash[side] >= c.cost as f32,
                            egui::Button::new(
                                Text::new(format!(
                                    "{}\n{}  ×{}  {}",
                                    c.name, c.cost, left, c.transport
                                ))
                                .color(
                                    if g.cash[side] >= c.cost as f32 {
                                        PALE
                                    } else {
                                        RED
                                    },
                                ),
                            )
                            .min_size(vec2(145., 54.)),
                        );
                        if r.clicked() {
                            s.queued.push(Buy(id, s.lane));
                        }
                        r.on_hover_ui(|ui| {
                            ui.label(format!("Запас на матч   {left} / {}", stock(id)));
                            stats(ui, c, id)
                        });
                        count += 1;
                        if count % 3 == 0 {
                            ui.end_row();
                        }
                    }
                });
                if count == 0 {
                    ui.label("В деке нет карт этого класса");
                }
                ui.horizontal(|ui| {
                    head(ui, "ВВОД");
                    for (i, n) in ["A", "B", "C", "D", "E", "F"].iter().enumerate() {
                        if ui
                            .add_enabled_ui(g.lane_open(side, 0, i), |ui| {
                                button(ui, *n, s.lane == i, 42.)
                            })
                            .inner
                        {
                            s.lane = i;
                        }
                    }
                });
            }
        });
    egui::Window::new("status")
        .anchor(Align2::RIGHT_TOP, [-10., 10.])
        .title_bar(false)
        .resizable(false)
        .frame(panel())
        .show(ctx, |ui| {
            let (rect, res) = ui.allocate_exact_size(
                vec2(238., 238. * d.height / d.width),
                egui::Sense::click_and_drag(),
            );
            let map = |x: f32, y: f32| {
                rect.min + vec2(x / d.width * rect.width(), y / d.height * rect.height())
            };
            let pen = ui.painter_at(rect);
            pen.rect_filled(rect, 1., Col::from_rgb(44, 59, 46));
            let tex = s.minimap.get_or_insert_with(|| {
                ctx.load_texture(
                    "map",
                    egui::ColorImage::from_rgb([d.mini.len() / 540, 180], &d.mini),
                    egui::TextureOptions::LINEAR,
                )
            });
            pen.image(
                tex.id(),
                rect,
                Rect::from_min_max(pos2(0., 0.), pos2(1., 1.)),
                Col::from_gray(175),
            );
            let footprint: Vec<_> = [
                area.left_top(),
                area.right_top(),
                area.right_bottom(),
                area.left_bottom(),
            ]
            .iter()
            .filter_map(|p| ground(cam, gt, d, *p))
            .map(|p| map(p.x, p.y))
            .collect();
            if footprint.len() == 4 {
                pen.add(egui::Shape::closed_line(footprint, (1.5, PALE)));
            }
            for i in 0..d.points.len() {
                let (a, b, _) = d.points[i];
                pen.rect_stroke(
                    Rect::from_center_size(
                        map(a, b),
                        if i < 6 {
                            vec2(
                                820. * rect.width() / d.width,
                                770. * rect.height() / d.height,
                            )
                        } else {
                            vec2(
                                400. * rect.width() / d.width,
                                468. * rect.height() / d.height,
                            )
                        },
                    ),
                    0.,
                    (
                        1.3,
                        if g.owner[i] < 0 {
                            PALE.gamma_multiply(0.7)
                        } else {
                            team(g.owner[i] as usize, side)
                        },
                    ),
                );
            }
            for u in &visible {
                pen.circle_filled(map(u.x, u.y), 2.6, team(u.side, side));
            }
            pen.circle_stroke(map(s.eye.x, s.eye.y), 5., (1.5, PALE));
            if let Some(p) = res.interact_pointer_pos() {
                s.eye.x = (p.x - rect.left()) / rect.width() * d.width;
                s.eye.y = (p.y - rect.top()) / rect.height() * d.height;
            }
            ui.horizontal(|ui| {
                if button(ui, "База", false, 65.) {
                    s.eye = Eye::home(side, d);
                }
                if button(ui, "Обзор", false, 74.) {
                    s.eye = Eye::overview(d);
                }
                if button(ui, "Меню", false, 80.) {
                    s.help = !s.help;
                }
            });
            let t = g.time.max(0.) as u32;
            ui.label(format!(
                "{:02}:{:02}    /   {}   •   {:.0}",
                t / 60,
                t % 60,
                if g.elimination {
                    "Уничтожение"
                } else {
                    "Захват"
                },
                g.goal
            ));
            for i in [side, 1 - side] {
                ui.colored_label(
                    team(i, side),
                    format!("{}     {:.0}", ARMIES[g.armies[i]], g.scores[i]),
                );
            }
            if s.link.is_none() && !g.deploy() {
                ui.horizontal(|ui| {
                    if button(ui, "Пауза", s.paused, 110.) {
                        s.paused = !s.paused;
                    }
                    if button(ui, format!("× {}", s.speed), false, 110.) {
                        s.speed = if s.speed == 2. { 0.5 } else { s.speed * 2. };
                    }
                });
            }
        });
    if let Some(u) = picked.first() {
        egui::Window::new("selection")
            .anchor(Align2::LEFT_BOTTOM, [10., -10.])
            .resizable(false)
            .title_bar(false)
            .frame(panel())
            .show(ctx, |ui| {
                let c = u.card(d);
                head(
                    ui,
                    &format!(
                        "{}   /   {} выбранных",
                        if u.k() == 1 {
                            format!("{} · {} чел.", u.name(d), squad(u.model))
                        } else {
                            u.name(d).to_owned()
                        },
                        picked.len()
                    ),
                );
                ui.label(format!(
                    "Прочность {:.0}/{:.0}    Броня {:.0}%    Скорость {:.0}",
                    u.hp, c.hp, c.armor, c.speed
                ));
                if !g.deploy() {
                    ui.horizontal(|ui| {
                        for (j, w) in c.slots.iter().enumerate() {
                            if button(
                                ui,
                                format!(
                                    "{}  {}",
                                    w.title,
                                    if u.off & (1 << j) == 0 {
                                        "ВКЛ"
                                    } else {
                                        "ВЫКЛ"
                                    }
                                ),
                                u.off & (1 << j) == 0,
                                134.,
                            ) {
                                s.queued.push(Toggle(u.id, j));
                            }
                        }
                    });
                    ui.horizontal(|ui| {
                        for w in &c.slots {
                            ui.add_sized(
                                [134., 16.],
                                egui::Label::new(format!(
                                    "{:.0}  /  {:.0}  /  {:.2} с",
                                    w.power, w.range, w.delay
                                )),
                            );
                        }
                    });
                    if let Some(j) = u.house {
                        if button(ui, "Покинуть квартал", false, 170.) {
                            s.queued.push(Move(u.id, u.x, d.quarters[j][2]));
                        }
                    } else if u.k() == 1 {
                        ui.label("ПКМ по кварталу или транспорту");
                    }
                    if picked
                        .iter()
                        .any(|t| t.bus() && g.units.iter().any(|p| p.passenger == t.id))
                        && button(ui, "Высадить [U]", true, 145.)
                    {
                        for t in &picked {
                            s.queued.push(Unload(t.id));
                        }
                    }
                }
                ui.horizontal(|ui| {
                    if button(ui, "Осмотр [C]", false, 114.) {
                        center = true;
                    }
                    if button(ui, "Стоп [X]", false, 103.) {
                        for t in &picked {
                            s.queued.push(Stop(t.id));
                        }
                    }
                    if button(ui, ["Группа", "Линия", "Колонна"][s.formation], false, 125.)
                    {
                        s.formation = (s.formation + 1) % 3;
                    }
                });
            });
    }
    if g.deploy() {
        egui::Window::new("ready")
            .anchor(Align2::CENTER_BOTTOM, [0., -13.])
            .resizable(false)
            .title_bar(false)
            .frame(panel())
            .show(ctx, |ui| {
                head(ui, "РАССТАНОВКА   /   ПКМ В СТАРТОВОЙ ПОЛОСЕ");
                if button(
                    ui,
                    if g.ready[side] {
                        "Ожидание игрока"
                    } else {
                        "НАЧАТЬ БОЙ  /  ENTER"
                    },
                    true,
                    252.,
                ) || keys.just_pressed(Enter)
                {
                    s.selected.clear();
                    s.queued.push(Ready);
                    s.shop = false;
                }
            });
    }
    if keys.just_pressed(Escape) {
        s.help = !s.help;
    }
    if s.help || g.winner.is_some() {
        egui::Window::new("menu").title_bar(false).resizable(false).anchor(Align2::CENTER_CENTER,[0.,0.]).frame(panel()).show(ctx,|ui|{
 title(ui);if let Some(w)=g.winner{ui.heading(if w==side{"Победа"}else{"Поражение"});}else{
 ui.label("WASD • камера     Q/E • поворот     R/F • наклон\nЛКМ • выбор    ПКМ • приказ    U • высадка\nКолесо • масштаб    Tab • карта    C • осмотр\nF8 • детализация    F9 • FPS     F11 • полный экран\nКШМ занимает точку ввода за 6 секунд.\nCtrl + F1–F5 • запомнить группу    F1–F5 • выбрать");
 if button(ui,"Вернуться",true,310.){s.help=false;}}
 if button(ui,"Завершить матч",false,310.){back=true;}});
        if back {
            s.reset();
        }
        return;
    }
    if keys.just_pressed(Tab) {
        s.eye = Eye::overview(d);
    }
    if keys.just_pressed(Home) {
        s.eye = Eye::home(side, d);
    }
    if center && !picked.is_empty() {
        s.eye.x = picked.iter().map(|u| u.x).sum::<f32>() / picked.len() as f32;
        s.eye.y = picked.iter().map(|u| u.y).sum::<f32>() / picked.len() as f32;
        s.eye.dist = if picked[0].k() > 5 { 140. } else { 68. };
        s.eye.pitch = 0.46;
    }
    if keys.just_pressed(Space) && s.link.is_none() {
        s.paused = !s.paused;
    }
    let ctrl = keys.pressed(ControlLeft) || keys.pressed(ControlRight);
    if ctrl && keys.just_pressed(KeyA) {
        s.selected = visible
            .iter()
            .filter(|v| v.side == side)
            .map(|u| u.id)
            .collect();
    }
    for (i, key) in [F1, F2, F3, F4, F5].iter().enumerate() {
        if keys.just_pressed(*key) {
            if ctrl {
                s.groups[i] = s.selected.clone();
            } else {
                s.selected = s.groups[i].clone();
            }
        }
    }
    for (i, key) in [Digit1, Digit2, Digit3, Digit4, Digit5, Digit6]
        .iter()
        .enumerate()
    {
        if keys.just_pressed(*key) {
            s.queued.push(Buy(g.decks[side][i], s.lane));
        }
    }
    for &id in &s.selected {
        if keys.just_pressed(KeyU) {
            s.queued.push(Unload(id));
        }
        if keys.just_pressed(KeyX) {
            s.queued.push(Stop(id));
        }
    }
    let axis = |a, b| f32::from(keys.pressed(a) as u8) - f32::from(keys.pressed(b) as u8);
    let e = &mut s.eye;
    e.yaw += axis(KeyQ, KeyE) * dt * 1.4;
    e.pitch += axis(KeyR, KeyF) * dt;
    if !ctrl {
        let x = axis(KeyD, KeyA) + axis(ArrowRight, ArrowLeft);
        let z = axis(KeyS, KeyW) + axis(ArrowDown, ArrowUp);
        let speed = e.dist * dt * if keys.pressed(ShiftLeft) { 1.5 } else { 0.65 };
        e.x += (x * e.yaw.cos() - z * e.yaw.sin()) * speed;
        e.y += (x * e.yaw.sin() + z * e.yaw.cos()) * speed;
    }
    if mouse.pressed(MouseButton::Middle) {
        e.yaw -= delta.x * 0.005;
        e.pitch += delta.y * 0.004;
    }
    e.pitch = e.pitch.clamp(0.14, 1.52);
    if !ctx.is_pointer_over_area() && area.contains(cursor) {
        if wheel != 0. {
            let dist = (e.dist * 0.81_f32.powf(wheel.clamp(-4., 4.)))
                .clamp(24., 1.32 * d.width.max(d.height * 1.6));
            if let Some(p) = pointer {
                if p.x >= 0. && p.x <= d.width && p.y >= 0. && p.y <= d.height {
                    e.x += (p.x - e.x) * (1. - dist / e.dist);
                    e.y += (p.y - e.y) * (1. - dist / e.dist);
                }
            }
            e.dist = dist;
        }
        if mouse.just_pressed(MouseButton::Left) {
            s.drag = Some(Vec2::new(cursor.x, cursor.y));
        }
        if mouse.just_pressed(MouseButton::Right) {
            if let Some(t) = nearest.filter(|v| v.side != side) {
                for &id in &s.selected {
                    s.queued.push(Focus(id, t.id));
                }
            } else if let Some(bus) =
                nearest.filter(|v| v.bus() && picked.len() == 1 && picked[0].k() == 1)
            {
                s.queued.push(Load(picked[0].id, bus.id));
            } else if let Some(j) = hover {
                s.queued.push(Order::Enter(picked[0].id, j));
            } else if let Some(p) =
                pointer.filter(|v| v.x >= 0. && v.y >= 0. && v.x <= d.width && v.y <= d.height)
            {
                let n = picked.len().max(1);
                let cols = match s.formation {
                    1 => n,
                    2 => 1,
                    _ => (n as f32).sqrt().ceil() as usize,
                };
                for (i, u) in picked.iter().enumerate() {
                    let x = (i % cols) as f32 - (cols - 1) as f32 * 0.5;
                    let y = (i / cols) as f32 - (n.div_ceil(cols) - 1) as f32 * 0.5;
                    s.queued.push(Move(u.id, p.x + x * 23., p.y + y * 23.));
                }
            }
        }
    }
    if let Some(v) = s.drag {
        let rect = Rect::from_two_pos(pos2(v.x, v.y), cursor);
        painter.rect_stroke(rect, 0., (1., MINT));
        if mouse.just_released(MouseButton::Left) {
            if !keys.pressed(ShiftLeft) {
                s.selected.clear();
            }
            if rect.size().length() < 7. {
                if let Some(u) = nearest.filter(|u| u.side == side) {
                    s.selected.insert(u.id);
                }
            } else {
                for u in visible.iter().filter(|u| u.side == side) {
                    if label(u).is_some_and(|p| rect.contains(p)) {
                        s.selected.insert(u.id);
                    }
                }
            }
            s.drag = None;
        }
    }
    e.x = e.x.clamp(0., d.width);
    e.y = e.y.clamp(0., d.height);
}
