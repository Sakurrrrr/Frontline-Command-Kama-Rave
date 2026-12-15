use crate::{data::*, game::Game, State};
use bevy::{
    asset::RenderAssetUsages,
    prelude::*,
    render::{
        mesh::Indices,
        render_resource::{Extent3d, PrimitiveTopology, TextureDimension, TextureFormat},
    },
};
use std::collections::{HashMap, HashSet};
#[derive(Resource)]
pub struct Art {
    local: HashMap<usize, Shape>,
    pack: crate::fleet_pack::Pack,
    models: Vec<Shape>,
    cache: HashMap<usize, Handle<Mesh>>,
    paint: Handle<StandardMaterial>,
    livery: Handle<StandardMaterial>,
    digital: Handle<StandardMaterial>,
    burned: Handle<StandardMaterial>,
    tree: Vec<Handle<Mesh>>,
    trees: Vec<Instance>,
    shadow: Handle<Mesh>,
    shade: Handle<StandardMaterial>,
}
#[derive(Component)]
pub struct Part(u32, i32);
#[derive(Component)]
pub struct Wood;
#[derive(Component)]
pub struct Detail;
fn geometry(positions: Vec<[f32; 3]>, colors: Vec<[f32; 4]>) -> Mesh {
    Mesh::new(
        PrimitiveTopology::TriangleList,
        RenderAssetUsages::RENDER_WORLD,
    )
    .with_inserted_attribute(Mesh::ATTRIBUTE_POSITION, positions)
    .with_inserted_attribute(Mesh::ATTRIBUTE_COLOR, colors)
}
fn add_shape(
    shape: &Shape,
    points: &mut Vec<[f32; 3]>,
    colors: &mut Vec<[f32; 4]>,
    offset: Vec3,
    scale: f32,
) {
    for &[a, b, c, col] in &shape.faces {
        let rgb = Color::srgb_u8((col >> 16) as u8, (col >> 8) as u8, col as u8).to_linear();
        let n = (shape.points[b] - shape.points[a])
            .cross(shape.points[c] - shape.points[a])
            .normalize_or_zero();
        let shade = 0.76 + 0.32 * n.y.abs() + 0.12 * n.x.abs();
        for i in [a, b, c] {
            points.push((offset + shape.points[i] * scale).to_array());
            colors.push([rgb.red * shade, rgb.green * shade, rgb.blue * shade, 1.]);
        }
    }
}
fn shape_mesh(s: &Shape) -> Mesh {
    let (mut v, mut c) = (vec![], vec![]);
    add_shape(s, &mut v, &mut c, Vec3::ZERO, 1.);
    geometry(v, c)
}
#[derive(Component)]
pub struct Terrain;
#[derive(Component)]
pub struct Neighborhood(Vec2);
#[derive(Component)]
pub struct Canopy;
const GROVE: f32 = 180.;
fn grove_center(p: Vec3) -> Vec2 {
    ((Vec2::new(p.x, p.z) / GROVE).floor() + Vec2::splat(0.5)) * GROVE
}
fn distant_woods(trees: &[Instance], models: &[Shape]) -> HashMap<(i32, i32), Shape> {
    let dimensions: Vec<_> = models[..12]
        .iter()
        .map(|m| m.points.iter().fold(Vec3::ZERO, |a, p| a.max(p.abs())))
        .collect();
    let mut groups = HashMap::new();
    for (i, t) in trees.iter().enumerate() {
        let cell = grove_center(t.pos);
        let mesh = groups
            .entry((cell.x as i32, cell.y as i32))
            .or_insert_with(|| Shape {
                points: vec![],
                faces: vec![],
            });
        let base = mesh.points.len();
        let size = dimensions[t.kind] * t.size;
        let col = [0x43562c, 0x354824, 0x596830, 0x364929, 0x546434, 0x44582e][(i + t.kind) % 6];
        mesh.points
            .extend([t.pos + Vec3::Y * size.y, t.pos + Vec3::Y * size.y * 0.09]);
        for j in 0..5 {
            let (s, c) = (j as f32 * std::f32::consts::TAU / 5. + i as f32 * 0.37).sin_cos();
            mesh.points.push(t.pos + Vec3::new(s, 0.44, c) * size);
            let k = base + 2 + j;
            let l = base + 2 + (j + 1) % 5;
            mesh.faces
                .extend([[base, k, l, col], [base + 1, l, k, col - 0x101007]]);
        }
    }
    groups
}
pub fn setup(
    old: Option<Res<Data>>,
    s: Res<State>,
    previous: Query<Entity, With<Terrain>>,
    meadow: Option<Res<Meadow>>,
    mut commands: Commands,
    mut meshes: ResMut<Assets<Mesh>>,
    mut materials: ResMut<Assets<StandardMaterial>>,
    mut images: ResMut<Assets<Image>>,
) {
    if old.as_ref().is_some_and(|d| d.map == s.map) {
        return;
    }
    for e in &previous {
        commands.entity(e).despawn();
    }
    if let Some((e, _)) = meadow.as_ref().and_then(|m| m.mesh.as_ref()) {
        commands.entity(*e).despawn();
    }
    let (d, mut g) = crate::maps::load(s.map);
    let local = crate::local_models::load(&mut g);
    let nx = d.grid();
    let ny = d.grid_rows();
    let dx = d.width / nx as f32;
    let dy = d.height / ny as f32;
    let use_gpu = RenderAssetUsages::RENDER_WORLD;
    commands.insert_resource(Meadow {
        pixels: g
            .pixels
            .chunks_exact(4)
            .map(|p| [p[2], p[1], p[0]])
            .collect(),
        cell: None,
        mesh: None,
    });
    crate::scene::shadows::bake(&d, &mut g.pixels, &g.instances, &g.scenery);
    let tex = images.add(Image::new(
        Extent3d {
            width: d.pixels() as u32,
            height: d.pixel_rows() as u32,
            depth_or_array_layers: 1,
        },
        TextureDimension::D2,
        g.pixels,
        TextureFormat::Bgra8UnormSrgb,
        use_gpu,
    ));
    let terrain = materials.add(StandardMaterial {
        base_color_texture: Some(tex),
        unlit: true,
        cull_mode: None,
        ..default()
    });
    let paint = materials.add(StandardMaterial {
        unlit: true,
        cull_mode: None,
        ..default()
    });
    let mut pos = Vec::new();
    let mut uv = Vec::new();
    let mut idx = Vec::new();
    let mut colors = vec![];
    for j in 0..=ny {
        for i in 0..=nx {
            let n = j * (nx + 1) + i;
            pos.push([i as f32 * dx, d.ground[n], j as f32 * dy]);
            uv.push([i as f32 / nx as f32, j as f32 / ny as f32]);
            let v = (1. + (d.ground[n] - d.ground[n.saturating_sub(1)]) * 0.06).clamp(0.65, 1.2);
            colors.push([v, v, v, 1.]);
            let k = n as u32;
            if i < nx && j < ny {
                let next = k + nx as u32 + 1;
                idx.extend([k, next + 1, k + 1, k, next, next + 1]);
            }
        }
    }
    // Blend the tiled field detail only on close views. Keep roads above the detail pass.
    use bevy::image::{
        CompressedImageFormats, ImageAddressMode, ImageSampler, ImageSamplerDescriptor, ImageType,
    };
    let sampler = ImageSampler::Descriptor(ImageSamplerDescriptor {
        address_mode_u: ImageAddressMode::Repeat,
        address_mode_v: ImageAddressMode::Repeat,
        ..ImageSamplerDescriptor::linear()
    });
    let tile = images.add(
        Image::from_buffer(
            include_bytes!("../../assets/textures/field.png"),
            ImageType::Extension("png"),
            CompressedImageFormats::NONE,
            true,
            sampler,
            use_gpu,
        )
        .unwrap(),
    );
    let detail = materials.add(StandardMaterial {
        base_color_texture: Some(tile),
        base_color: Color::srgba(1., 1., 1., 0.26),
        alpha_mode: AlphaMode::Blend,
        unlit: true,
        cull_mode: None,
        ..default()
    });
    let detail_uv: Vec<[f32; 2]> = pos.iter().map(|p| [p[0] / 42., p[2] / 42.]).collect();
    let mut high = pos.clone();
    for p in &mut high {
        p[1] += 0.025;
    }
    let detail_mesh = geometry(high, colors.clone())
        .with_inserted_attribute(Mesh::ATTRIBUTE_UV_0, detail_uv)
        .with_inserted_indices(Indices::U32(idx.clone()));
    commands.spawn((
        Mesh3d(meshes.add(detail_mesh)),
        MeshMaterial3d(detail),
        Detail,
        Terrain,
    ));
    let ground = geometry(pos, colors)
        .with_inserted_attribute(Mesh::ATTRIBUTE_UV_0, uv)
        .with_inserted_indices(Indices::U32(idx));
    commands.spawn((Mesh3d(meshes.add(ground)), MeshMaterial3d(terrain), Terrain));
    let (mut pts, mut cols) = (vec![], vec![]);
    if d.map == 0 {
        for &(x, y) in &[(2090., 320.), (1800., 900.), (1510., 1480.)] {
            add_shape(
                &g.scenery[18],
                &mut pts,
                &mut cols,
                Vec3::new(x * WORLD, 0., y * WORLD),
                WORLD,
            );
        }
        add_shape(
            &crate::scene::sites(&d, &local.sites),
            &mut pts,
            &mut cols,
            Vec3::ZERO,
            1.,
        );
    } else {
        if d.map == 1 {
            add_shape(&crate::scene::park(&d), &mut pts, &mut cols, Vec3::ZERO, 1.);
        }
        let mut blocks: HashMap<(i32, i32), Vec<_>> = HashMap::new();
        for &home in &d.homes {
            blocks
                .entry((home.0 as i32 / 400, home.1 as i32 / 400))
                .or_default()
                .push(home);
        }
        for (&(gx, gy), group) in &blocks {
            let trim = shape_mesh(&crate::scene::village(&d, group, true, &local.buildings));
            commands.spawn((
                Terrain,
                Neighborhood(Vec2::new(gx as f32 * 400. + 200., gy as f32 * 400. + 200.)),
                Mesh3d(meshes.add(trim)),
                MeshMaterial3d(paint.clone()),
            ));
            let mesh = shape_mesh(&crate::scene::village(&d, group, false, &local.buildings));
            commands.spawn((
                Terrain,
                Mesh3d(meshes.add(mesh)),
                MeshMaterial3d(paint.clone()),
            ));
        }
    }
    for road in &g.roads {
        add_shape(road, &mut pts, &mut cols, Vec3::ZERO, 1.);
    }
    let mut trees = vec![];
    for obj in g.instances {
        if obj.kind < 12 {
            trees.push(obj);
        } else {
            if d.map == 0 && obj.kind < 18 {
                add_shape(
                    &crate::scene::yards::kama(&obj, &g.scenery[obj.kind]),
                    &mut pts,
                    &mut cols,
                    obj.pos,
                    1.,
                );
            }
            add_shape(&g.scenery[obj.kind], &mut pts, &mut cols, obj.pos, obj.size);
        }
    }
    for (x, y, dx, dy, count) in [
        (0., 0., dx, 0., nx),
        (0., d.height, dx, 0., nx),
        (0., 0., 0., dy, ny),
        (d.width, 0., 0., dy, ny),
    ] {
        for i in 0..count {
            for (k, bottom) in [
                (0, false),
                (1, false),
                (1, true),
                (0, false),
                (0, true),
                (1, true),
            ] {
                let a = x + dx * (i + k) as f32;
                let b = y + dy * (i + k) as f32;
                pts.push([a, if bottom { -60. } else { d.height(a, b) }, b]);
                cols.push(if bottom {
                    [0., 0., 0., 1.]
                } else {
                    [0.07, 0.043, 0.025, 1.]
                });
            }
        }
    }
    commands.spawn((
        Mesh3d(meshes.add(geometry(pts, cols))),
        MeshMaterial3d(paint.clone()),
        Terrain,
    ));
    for ((x, y), mesh) in distant_woods(&trees, &g.scenery) {
        commands.spawn((
            Terrain,
            Neighborhood(Vec2::new(x as f32, y as f32)),
            Canopy,
            Mesh3d(meshes.add(shape_mesh(&mesh))),
            MeshMaterial3d(paint.clone()),
        ));
    }
    let tree = g.scenery[..12]
        .iter()
        .map(|m| meshes.add(shape_mesh(m)))
        .collect();
    let shadow = meshes.add(Circle::new(1.));
    let shade = materials.add(StandardMaterial {
        unlit: true,
        base_color: Color::srgba(0.03, 0.03, 0.015, 0.46),
        alpha_mode: AlphaMode::Blend,
        cull_mode: None,
        ..default()
    });
    const SIZE: u32 = 512;
    let mut pattern = Vec::with_capacity((SIZE * SIZE * 4) as usize);
    for j in 0..SIZE {
        for i in 0..SIZE {
            let x = i as f32 / SIZE as f32;
            let y = j as f32 / SIZE as f32;
            let mut f = 0.;
            for (n, weight) in [(5., 0.54), (12., 0.26), (24., 0.14), (55., 0.06)] {
                let sample = |a: f32, b: f32| crate::fx::noise((a + 2.) * n, (b + 2.) * n);
                f += weight
                    * ((sample(x, y) * (1. - x) + sample(x - 1., y) * x) * (1. - y)
                        + (sample(x, y - 1.) * (1. - x) + sample(x - 1., y - 1.) * x) * y);
            }
            let base = if f < 0.42 {
                159.
            } else if f < 0.565 {
                211.
            } else {
                241.
            };
            let grain = crate::fx::hash(j * SIZE + i);
            let grit = crate::fx::hash((j / 5) * SIZE + i / 5);
            let tone = (base - 19. + grain * 35. + grit * 19.) as u8;
            let earth = if f > 0.54 { 13 } else { 0 };
            pattern.extend([
                tone,
                tone.saturating_sub(earth / 2),
                tone.saturating_sub(earth),
                255,
            ]);
        }
    }
    let mut fabric = Image::new(
        Extent3d {
            width: SIZE,
            height: SIZE,
            depth_or_array_layers: 1,
        },
        TextureDimension::D2,
        pattern,
        TextureFormat::Rgba8UnormSrgb,
        use_gpu,
    );
    fabric.sampler = ImageSampler::Descriptor(ImageSamplerDescriptor {
        address_mode_u: ImageAddressMode::Repeat,
        address_mode_v: ImageAddressMode::Repeat,
        ..ImageSamplerDescriptor::linear()
    });
    let mut digital_fabric = fabric.clone();
    for j in 0..SIZE {
        for i in 0..SIZE {
            let pixel = (j * SIZE + i) as usize * 4;
            let sample = ((j / 9 * 9) * SIZE + i / 9 * 9) as usize * 4;
            let tone = fabric.data[sample] as f32;
            let grain = (crate::fx::hash(j * SIZE + i) - 0.5) * 39.;
            let tint = if tone < 188. {
                [0.61, 0.72, 0.69]
            } else if tone < 226. {
                [0.88, 1., 0.96]
            } else {
                [1.16, 1.05, 0.98]
            };
            for k in 0..3 {
                digital_fabric.data[pixel + k] = (tone * tint[k] + grain) as u8;
            }
        }
    }
    let digital = materials.add(StandardMaterial {
        base_color_texture: Some(images.add(digital_fabric)),
        unlit: true,
        cull_mode: None,
        ..default()
    });
    let livery = materials.add(StandardMaterial {
        base_color_texture: Some(images.add(fabric)),
        unlit: true,
        cull_mode: None,
        ..default()
    });
    let burned = materials.add(StandardMaterial {
        base_color: Color::srgb(0.39, 0.31, 0.26),
        unlit: true,
        cull_mode: None,
        ..default()
    });
    commands.insert_resource(Art {
        local: local.units,
        pack: local.pack,
        burned,
        livery,
        digital,
        models: g.models,
        cache: default(),
        paint,
        tree,
        trees,
        shadow,
        shade,
    });
    commands.insert_resource(d);
    if old.is_some() {
        return;
    }
    commands.spawn((
        Camera3d::default(),
        Projection::Perspective(PerspectiveProjection {
            fov: 0.89,
            near: 0.35,
            far: 28000.,
            ..default()
        }),
        bevy::core_pipeline::tonemapping::Tonemapping::None,
        Msaa::Off,
    ));
}
impl Art {
    fn coating(&self, m: usize) -> Handle<StandardMaterial> {
        if m / 48 == 1 {
            self.digital.clone()
        } else {
            self.livery.clone()
        }
    }
    fn model(&mut self, model: usize, meshes: &mut Assets<Mesh>) -> Handle<Mesh> {
        if !self.cache.contains_key(&model) {
            let cache_id = model;
            let far = model >= 5000;
            let model = if far { model - 5000 } else { model };
            let generated;
            let key = model
                .checked_sub(9)
                .filter(|m| !crate::scene::kamaz::applies(m % 1000));
            let packed = key
                .filter(|i| !self.local.contains_key(&(i % 1000)))
                .and_then(|i| self.pack.shape(i));
            let imported = key.and_then(|i| self.local.get(&i)).or(packed.as_ref());
            let bespoke = if imported.is_none() {
                crate::scene::fleet::custom(model)
            } else {
                None
            };
            let shape = if let Some(mesh) = imported {
                mesh
            } else if let Some(ref mesh) = bespoke {
                mesh
            } else if model >= 3000 {
                generated = crate::scene::distant_squad(model - 3000);
                &generated
            } else if model >= 1000 {
                generated = crate::scene::assembly(&self.models[model % 1000], model >= 2000);
                &generated
            } else {
                &self.models[model]
            };
            let mut v = vec![];
            let mut c = vec![];
            let lod;
            let shape = if far {
                lod = crate::scene::finish::distant(shape);
                if lod.faces.is_empty() {
                    shape
                } else {
                    &lod
                }
            } else {
                shape
            };
            add_shape(shape, &mut v, &mut c, Vec3::ZERO, 1.);
            if !far
                && (imported.is_none() && bespoke.is_none() && model >= 9 && model < 2000
                    || packed.is_some()
                        && (1009..1345).contains(&model)
                        && (model - 1009) % 24 / 3 == 1)
            {
                add_shape(
                    &crate::scene::kit(model % 1000 - 9, shape),
                    &mut v,
                    &mut c,
                    Vec3::ZERO,
                    1.,
                );
            }
            if !far && model % 1000 >= 9 && (model < 3000 || packed.is_some()) {
                let trim = crate::scene::finish::seams(shape, model % 1000 - 9);
                add_shape(&trim, &mut v, &mut c, Vec3::ZERO, 1.);
            }
            let uv: Vec<[f32; 2]> = v
                .iter()
                .map(|p| [(p[0] + p[1] * 0.55) / 17., (p[2] + p[1] * 0.82) / 17.])
                .collect();
            for (p, rgb) in v.iter().zip(&mut c) {
                let exposure = 0.72 + 0.79 * (p[1] / 5.).clamp(0., 1.);
                let dust = (1. - p[1] / 3.6).clamp(0., 1.);
                for i in 0..3 {
                    rgb[i] += dust * [0.042, 0.033, 0.023][i];
                }
                for channel in &mut rgb[..3] {
                    *channel *= exposure;
                }
            }
            let h = meshes.add(geometry(v, c).with_inserted_attribute(Mesh::ATTRIBUTE_UV_0, uv));
            self.cache.insert(cache_id, h);
        }
        self.cache[&model].clone()
    }
}
pub fn draw(
    clock: Res<Time>,
    mut commands: Commands,
    d: Res<Data>,
    s: Res<State>,
    mut art: ResMut<Art>,
    mut meshes: ResMut<Assets<Mesh>>,
    mut parts: Query<(Entity, &Part, &mut Transform)>,
    mut last_patch: Local<Option<(i32, i32, i32)>>,
    mut forest: Local<HashMap<usize, Entity>>,
    mut yards: Query<(&Neighborhood, Option<&Canopy>, &mut Visibility), Without<Detail>>,
    mut detail: Query<&mut Visibility, With<Detail>>,
) {
    let radius = if s.eye.dist > 2550. {
        0.
    } else {
        (s.eye.dist * 1.35 + 340.).min(if s.low { 520. } else { 1250. })
    };
    let patch = (
        (s.eye.x / 18.) as i32,
        (s.eye.y / 18.) as i32,
        (radius / 15.) as i32,
    );
    let detailed = |p: Vec2| {
        p.distance_squared(Vec2::new(patch.0 as f32, patch.1 as f32) * 18.)
            < (patch.2 as f32 * 15.).powi(2)
    };
    for (block, canopy, mut v) in &mut yards {
        if canopy.is_some() {
            *v = if detailed(block.0) {
                Visibility::Hidden
            } else {
                Visibility::Visible
            };
            continue;
        }
        let near = block.0.distance(Vec2::new(s.eye.x, s.eye.y)) < if s.low { 690. } else { 1450. };
        *v = if near && s.eye.dist < if s.low { 1450. } else { 2300. } {
            Visibility::Visible
        } else {
            Visibility::Hidden
        };
    }
    *detail.single_mut() = if s.eye.dist < 445. && !s.low {
        Visibility::Visible
    } else {
        Visibility::Hidden
    };
    if d.is_changed() {
        for (_, e) in forest.drain() {
            commands.entity(e).despawn();
        }
    }
    let mut needed = HashSet::new();

    if d.is_changed() || *last_patch != Some(patch) {
        *last_patch = Some(patch);
        for (i, t) in art.trees.iter().enumerate() {
            let close = detailed(grove_center(t.pos));
            if close && !forest.contains_key(&i) {
                let id = commands
                    .spawn((
                        Mesh3d(art.tree[t.kind].clone()),
                        MeshMaterial3d(art.paint.clone()),
                        Transform::from_translation(t.pos)
                            .with_scale(Vec3::splat(t.size))
                            .with_rotation(Quat::from_rotation_y(i as f32 * 1.37)),
                        Wood,
                    ))
                    .id();
                forest.insert(i, id);
            } else if !close {
                if let Some(e) = forest.remove(&i) {
                    commands.entity(e).despawn();
                }
            }
        }
    }
    let mut existing: HashMap<_, _> = parts.iter().map(|(e, p, _)| ((p.0, p.1), e)).collect();
    let preview;
    let active = if s.edit {
        let mut g = Game::new(
            &d,
            [s.army, 0],
            [presets()[0].clone(), presets()[0].clone()],
            0.,
            1.,
            0.,
            false,
        );
        g.units.truncate(1);
        let u = &mut g.units[0];
        u.model = s.army * 48 + s.inspect;
        u.id = 100000 + u.model as u32;
        u.x = 84. + s.eye.dist * 0.4;
        u.y = 1200.;
        u.a = u.x;
        u.b = u.y;
        u.yaw = clock.elapsed_secs() * 0.32;
        g.time = clock.elapsed_secs();
        preview = g;
        Some(&preview)
    } else {
        s.game.as_ref()
    };
    if let Some(game) = active {
        for cue in &game.cues {
            let Some((id, model, yaw, p, burned)) = cue.vehicle(s.side) else {
                continue;
            };
            let index = if burned { -2 } else { -1 };
            needed.insert((id, index));
            if existing.contains_key(&(id, index)) {
                continue;
            }
            {
                let mesh = art.model(9 + model, &mut meshes);
                let mat = if burned {
                    art.burned.clone()
                } else {
                    art.coating(model)
                };
                let tr = Transform::from_xyz(p.x, d.height(p.x, p.z), p.z)
                    .with_scale(Vec3::splat(SCALE[model % 24 / 3]))
                    .with_rotation(
                        Quat::from_rotation_y(-yaw)
                            * Quat::from_rotation_x(if burned { 0.12 } else { 0. }),
                    );
                commands.spawn((
                    Mesh3d(mesh.clone()),
                    MeshMaterial3d(mat),
                    tr,
                    Part(id, index),
                ));
            }
        }
        let camera_pos = s.eye.transform(&d).translation;
        for u in &game.units {
            if u.passenger != 0 || u.house.is_some() || !game.visible(&d, s.side, u) {
                continue;
            }
            let k = u.k();
            let scale = SCALE[k];
            let rot = Quat::from_rotation_y(-u.yaw);
            let point = Vec3::new(u.x, d.height(u.x, u.y), u.y);
            let packed = !crate::scene::kamaz::applies(u.model)
                && art.pack.has(u.model)
                && !art.local.contains_key(&u.model);
            let split = if crate::scene::kamaz::applies(u.model) {
                false
            } else if packed {
                art.pack.split(u.model)
            } else {
                art.local.contains_key(&(1000 + u.model))
                    || (crate::scene::fleet::split(u.model) && !art.local.contains_key(&u.model))
            };
            let mut part = |index: i32, model: usize, tr: Transform| {
                let key = (u.id, index);
                needed.insert(key);
                if let Some(&e) = existing.get(&key) {
                    *parts.get_mut(e).unwrap().2 = tr;
                    return;
                }
                let (m, mat) = if model == usize::MAX {
                    (art.shadow.clone(), art.shade.clone())
                } else {
                    (art.model(model, &mut meshes), art.coating(u.model))
                };
                commands.spawn((Mesh3d(m), MeshMaterial3d(mat), tr, Part(u.id, index)));
            };
            let at = |p| {
                Transform::from_translation(p)
                    .with_scale(Vec3::splat(scale))
                    .with_rotation(rot)
            };
            let shade = |p: Vec3, w: f32, h: f32| {
                Transform::from_translation(p + Vec3::Y * 0.22)
                    .with_rotation(rot * Quat::from_rotation_x(-std::f32::consts::FRAC_PI_2))
                    .with_scale(Vec3::new(w, h, 1.))
            };
            let t = -game.time + u.id as f32 * 0.77;
            let motion = if u.moving { 1. } else { 0. };
            if k == 1 {
                let n = squad(u.model);
                if !s.edit && point.distance(camera_pos) > if s.low { 185. } else { 435. } {
                    part(
                        90,
                        3000 + n,
                        Transform::from_translation(point).with_rotation(rot),
                    );
                    continue;
                }
                for j in 0..n {
                    let (x, z) = crate::scene::formation(j, n);
                    let phase = t * 12. + j as f32 * 2.43;
                    let mut p = point + rot * Vec3::new(x, 0., z);
                    p.y = d.height(p.x, p.z);
                    let stride = motion * phase.sin();
                    let facing =
                        rot * Quat::from_rotation_y((t * 1.35 + j as f32 * 3.71).sin() * 0.16);
                    let mut torso = at(p);
                    torso.translation.y += stride.abs() * 0.075 + 0.016 * (phase * 0.22).sin();
                    torso.rotation = facing
                        * Quat::from_rotation_z(-0.09 * motion)
                        * Quat::from_rotation_x(stride * 0.045);
                    let id = j as i32 * 4;
                    part(id, (if packed { 1009 } else { 9 }) + u.model, torso);
                    part(id + 1, usize::MAX, shade(p, 0.86, 0.47));
                    for b in 0..2 {
                        let side = b as f32 * 2. - 1.;
                        let hip = Vec3::Y * 3.18 * scale;
                        let mut leg = at(if packed {
                            p
                        } else {
                            p + facing * Vec3::Z * side * scale * 0.43
                        });
                        leg.rotation = facing * Quat::from_rotation_z(stride * side * 0.55);
                        leg.translation += hip - leg.rotation * hip;
                        part(
                            id + 2 + b,
                            if packed {
                                (if b == 0 { 2009 } else { 4009 }) + u.model
                            } else {
                                2 + game.armies[u.side]
                            },
                            leg,
                        );
                    }
                }
            } else {
                let mut p = point + Vec3::Y * if s.edit && k >= 6 { 2. } else { u.lift() };
                if k >= 6 {
                    p.y += (t * 1.72).sin() * if k == 6 { 0.52 } else { 0.18 };
                }
                let mut body = at(p);
                if k < 6 {
                    let delta = rot * Vec3::X * 4.;
                    let slope = (d.height(p.x + delta.x, p.z + delta.z)
                        - d.height(p.x - delta.x, p.z - delta.z))
                        / 8.;
                    let across = rot * Vec3::Z * 2.;
                    let roll = (d.height(p.x + across.x, p.z + across.z)
                        - d.height(p.x - across.x, p.z - across.z))
                        / 4.;
                    let bounce = (t * (9. + (u.model % 3) as f32)).sin() * motion;
                    body.translation.y += bounce.abs() * 0.046;
                    body.rotation *= Quat::from_rotation_z(slope.atan() + bounce * 0.009)
                        * Quat::from_rotation_x(
                            -roll.atan() + u.bank * if k == 2 { 0.022 } else { 0.058 },
                        );
                } else {
                    body.rotation *= Quat::from_rotation_x(
                        u.bank * if k == 7 { 0.68 } else { 0.27 } + 0.024 * (t * 1.6).sin(),
                    ) * Quat::from_rotation_z(if k == 6 {
                        -0.10 * motion
                    } else {
                        0.045 * motion
                    });
                }
                let distant =
                    !s.edit && point.distance(camera_pos) > if s.low { 360. } else { 780. };
                if distant {
                    part(91, 5009 + u.model, body);
                } else if split {
                    part(0, 1009 + u.model, body);
                    let mut top = body;
                    top.rotation *= Quat::from_rotation_y(if packed && k == 6 {
                        t * 19.
                    } else {
                        -u.swivel + if s.edit { (t * 0.84).sin() * 0.53 } else { 0. }
                    });
                    part(3, 2009 + u.model, top);
                } else {
                    part(0, 9 + u.model, body);
                }
                part(1, usize::MAX, shade(point, 12. * scale, 6. * scale));
                if u.cmd {
                    part(2, 1, body);
                }
                if k == 6 && !packed {
                    let h = [0.88, 1.04, 1.12, 0.96, 0.86, 1.07]
                        [u.model % 3 + (u.model % 48 / 24) * 3]
                        * 10.4;
                    part(
                        2,
                        0,
                        at(p + body.rotation * Vec3::new(-0.5, h, 0.) * scale)
                            .with_rotation(body.rotation * Quat::from_rotation_y(t * 19.)),
                    );
                }
            }
        }
    }
    for (key, e) in existing.drain() {
        if !needed.contains(&key) {
            commands.entity(e).despawn();
        }
    }
}

#[derive(Resource)]
pub struct Meadow {
    pixels: Vec<[u8; 3]>,
    cell: Option<(i32, i32)>,
    mesh: Option<(Entity, Handle<Mesh>)>,
}
// Only rebuild the near grass patch when crossing a cell or switching quality.
pub fn grass(
    mut commands: Commands,
    mut grass: ResMut<Meadow>,
    d: Res<Data>,
    s: Res<State>,
    art: Res<Art>,
    mut meshes: ResMut<Assets<Mesh>>,
) {
    let cell = if s.eye.dist < 175. && !s.low {
        Some((
            (s.eye.x / 24.).round() as i32,
            (s.eye.y / 24.).round() as i32,
        ))
    } else {
        None
    };
    if grass.cell == cell {
        return;
    }
    grass.cell = cell;
    if let Some((entity, _)) = grass.mesh.take() {
        commands.entity(entity).despawn();
    }
    let Some((i, j)) = cell else {
        return;
    };
    let mut v = vec![];
    let mut c = vec![];
    for y in (j * 24 - 90).max(0)..(j * 24 + 90).min(d.height as i32) {
        for x in (i * 24 - 90).max(0)..(i * 24 + 90).min(d.width as i32) {
            let id = d.index(x as f32, y as f32) as u32;
            let [r, g, b] = grass.pixels[id as usize];
            if b >= g || r > g.saturating_add(12) || g < 65 || crate::fx::hash(id) < 0.48 {
                continue;
            }
            let a = x as f32 + crate::fx::hash(id + 234);
            let z = y as f32 + crate::fx::hash(id + 654);
            let h = d.height(a, z) - 0.055;
            let patch_factor = 0.65 + 0.65 * crate::fx::noise(a * 0.28, z * 0.28);
            let hue = g as f32 / 160.;
            for k in 0..3 {
                let f = crate::fx::hash(id * 4 + k);
                let w = 0.045 + f * 0.04;
                let height = (0.19 + 0.38 * f) * patch_factor;
                let (sn, cs) = (f * 6.28).sin_cos();
                let px = a + cs * 0.16;
                let pz = z + sn * 0.16;
                v.extend([
                    [px - w * sn, h, pz + w * cs],
                    [px + w * sn, h, pz - w * cs],
                    [px + cs * 0.15 + 0.075, h + height, pz + sn * 0.14],
                ]);
                let base = [0.046 * hue, 0.058 * hue, 0.012, 1.];
                let tip = if f > 0.88 {
                    [0.54 * hue, 0.39 * hue, 0.088, 1.]
                } else {
                    [0.25 * hue, 0.29 * hue, 0.057, 1.]
                };
                c.extend([base, base, tip]);
            }
        }
    }
    if !v.is_empty() {
        let mesh = meshes.add(geometry(v, c));
        let e = commands
            .spawn((Mesh3d(mesh.clone()), MeshMaterial3d(art.paint.clone())))
            .id();
        grass.mesh = Some((e, mesh));
    }
}
