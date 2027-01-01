// SPDX-License-Identifier: GPL-3.0-only
// Offline fittings from installed, unencrypted resource pages only.
// Interactive mode keeps an index in memory until its anonymous pipe closes.
use flate2::read::ZlibDecoder;
use sixng_core::{
    drawable, groom, matlib,
    meta7a::Meta,
    peddeco::{self, Image},
    pso,
    resource::Resource,
    tattooproj::Projection,
    texture, ttpf, wardrobe,
};
use std::collections::{BTreeMap, HashMap, VecDeque};
use std::fs::File;
use std::io::{BufRead, Read, Seek, SeekFrom, Write};
use std::os::windows::fs::MetadataExt;
use std::path::{Path, PathBuf};
use std::sync::Arc;

const LIMIT: usize = 46 * 1024 * 1024;
const KIT: u32 = 0xf795e8ba;
const UPPER: u32 = 0xb4d9d470;
const LOWER: u32 = 0xe0622b84;
const THIS: u32 = 0x275822c4;
const CATALOG: &str = include_str!("mango-outfits.txt");
const INDEX: &str = include_str!("OutfitModels.inc");

fn local(path: &Path, size: u64) -> Option<File> {
    for p in path.ancestors() {
        let meta = p.symlink_metadata().ok()?;
        if meta.file_attributes() & (0x400 | 0x1000 | 0x40) != 0 {
            return None;
        }
        if p == path && (!meta.is_file() || meta.len() != size) {
            return None;
        }
    }
    File::open(path).ok()
}
fn page(file: &mut File, s: &str) -> Option<Vec<u8>> {
    let mut nums = s.split(',').map(|x| x.parse::<u64>().ok());
    let (offset, packed, size) = (nums.next()??, nums.next()??, nums.next()??);
    file.seek(SeekFrom::Start(offset)).ok()?;
    let mut dst = Vec::with_capacity(size as usize);
    if packed == size {
        file.take(size).read_to_end(&mut dst).ok()?;
    } else {
        ZlibDecoder::new(file.take(packed))
            .take(size + 1)
            .read_to_end(&mut dst)
            .ok()?;
    }
    (dst.len() as u64 == size).then_some(dst)
}
fn archive(file: &mut File, id: &str) -> Option<pso::Pso> {
    let mut data = Vec::new();
    for stream in INDEX
        .lines()
        .find_map(|s| s.strip_prefix(id))?
        .split_whitespace()
    {
        data.extend(page(file, stream)?);
    }
    pso::parse(&data)
}
fn read(file: &mut File, pages: &str) -> Option<Resource> {
    let mut parts = pages.split_whitespace();
    let system = parts.next()?.parse::<usize>().ok()?;
    let mut sys = Vec::new();
    for _ in 0..system {
        sys.extend(page(file, parts.next()?)?);
    }
    let mut gfx = Vec::new();
    for p in parts {
        gfx.extend(page(file, p)?);
    }
    Some(Resource {
        sys,
        gfx,
        gfx_base: 0,
    })
}

struct Stores(Vec<ttpf::Ttpf>, HashMap<u64, u64>);
impl Stores {
    // This installation's texture deduplication index includes skin,
    // fabric and tattoo aliases which have no independent TTDB entry.
    fn aliases(dir: &Path) -> Option<HashMap<u64, u64>> {
        let mut f = local(&dir.join("textures.rpf"), 192585024)?;
        let mut data = Vec::new();
        for range in INDEX
            .lines()
            .find_map(|s| s.strip_prefix("E "))?
            .split_whitespace()
        {
            data.extend(page(&mut f, range)?);
        }
        ttpf::parse_dupes(&data)
    }
    fn open(dir: &Path) -> Self {
        let base = dir.join("data/ttdb/peds");
        let mut stores = Vec::new();
        for (name, size) in [
            ("ttdb_peds_0_3", 953116416),
            ("ttdb_peds_1_3", 965556736),
            ("ttdb_peds_2_3", 937699072),
            ("ttdb_peds_3_3", 957291520),
            ("peds_loose", 135676160),
            ("decorations_0_3", 494316032),
            ("decorations_1_3", 510001152),
            ("decorations_2_3", 491507456),
            ("decorations_3_3", 497391360),
        ] {
            let path = base.join(format!("{name}.ttpf"));
            let Some(mut f) = local(&path, size) else {
                continue;
            };
            // Bound both allocation counts before opening an external texture table.
            let mut b = [0u8; 16];
            if f.read_exact(&mut b).is_err() || &b[..4] != b"RDS5" {
                continue;
            }
            let n = u32::from_le_bytes(b[4..8].try_into().unwrap());
            if n > 1_000_000
                || f.seek(SeekFrom::Start(((16 + 8 * n + 255) & !255) as u64))
                    .is_err()
                || f.read_exact(&mut b).is_err()
                || u32::from_le_bytes(b[8..12].try_into().unwrap()) > 250_000
            {
                continue;
            }
            if let Ok(store) = ttpf::Ttpf::open(&path) {
                stores.push(store)
            }
        }
        Self(stores, Self::aliases(dir).unwrap_or_default())
    }
    fn image(&self, id: u64, cap: u32) -> Option<Image> {
        if id == 0 {
            return None;
        }
        let find = |key| self.0.iter().find_map(|s| Some((s, s.get(key)?)));
        let (file, tex) = find(id).or_else(|| find(*self.1.get(&id)?))?;
        if tex.width.max(tex.height) > 8192 || tex.size > 64 * 1024 * 1024 {
            return None;
        }
        let (fmt, mips) = ttpf::decode_bc_mips(file, tex, cap)?;
        let (w, h, src) = mips.first()?;
        if *w > 1024 || *h > 1024 {
            return None;
        }
        Some(Image {
            w: *w,
            h: *h,
            rgba: texture::to_rgba(fmt, src, *w, *h).ok()?,
            srgb: peddeco::dxgi_is_srgb(tex.dxgi_format),
        })
    }
}

// Resolve the actual item, then inherit just its missing state, fabric, print
// and skin masks from the template chain. A lowered hood leaves the hair visible.
#[derive(Default, Clone, PartialEq, Eq)]
struct Item {
    zone: u8,
    id: String,
    layer: u32,
    masks: Vec<(u32, String)>,
    prints: Vec<u32>,
    preset: u32,
    color: u64,
    normal: u64,
}
struct Kits<'a> {
    meta: Meta<'a>,
    offsets: HashMap<u32, usize>,
}
impl<'a> Kits<'a> {
    fn new(meta: Meta<'a>) -> Self {
        let mut offsets = HashMap::new();
        for at in meta.objects(KIT) {
            offsets.entry(meta.r.u32(at)).or_insert(at);
        }
        Self { meta, offsets }
    }
}
fn fit(kit: &Kits, id: u32, zone: u8) -> Option<Item> {
    let mut out = Item {
        zone,
        ..Item::default()
    };
    let m = &kit.meta;
    let mut key = id;
    let mut state = 0;
    for _ in 0..10 {
        if key == 0 {
            break;
        }
        let at = *kit.offsets.get(&key)?;
        let it = m.object(KIT, at, 0)?;
        key = it["TemplateName"].as_u64()? as u32;
        if out.preset == 0 {
            out.preset = it["GarmentPreset"].as_u64()? as u32;
        }
        if out.prints.is_empty() {
            for t in it["PropertyTags"].as_array()? {
                if t["Key"].as_u64() == Some(peddeco::TAG as u64) {
                    out.prints.extend(
                        t["Item"]
                            .as_array()?
                            .iter()
                            .filter_map(|x| x.as_u64().map(|n| n as u32)),
                    );
                }
            }
        }
        let states = it["States"].as_array()?;
        let Some(s) = states
            .iter()
            .find(|s| {
                if state == 0 {
                    matches!(s["StateName"].as_u64(), Some(0x9ed83011 | 0x3e73c25e))
                } else {
                    s["StateName"].as_u64() == Some(state)
                }
            })
            .or_else(|| states.first())
        else {
            continue;
        };
        if state == 0 {
            state = s["StateName"].as_u64()?;
        }
        if out.layer == 0 {
            out.layer = s["KitLayer"].as_u64()? as u32;
        }
        if out.masks.is_empty() {
            for t in s["35ff19d7"].as_array()? {
                out.masks
                    .push((t["Key"].as_u64()? as u32, t["Item"].as_str()?.to_owned()));
            }
        }
        let asset = &s["Asset"];
        if out.id.is_empty() && asset["Drawable"].as_str()? != "0000000000000000" {
            out.id = asset["Drawable"].as_str()?.to_owned();
        }
        if out.color == 0 {
            out.color = u64::from_str_radix(asset["Albedo"].as_str()?, 16).ok()?
        }
        if out.normal == 0 {
            out.normal = u64::from_str_radix(asset["d689b17f"].as_str()?, 16).ok()?
        }
    }
    (!out.id.is_empty() || zone == 20).then_some(out)
}
#[derive(Default)]
struct Salon {
    guides: Vec<String>,
    dyes: BTreeMap<u8, &'static str>,
    prints: Vec<u32>,
    swatch: bool,
    wearing_hat: bool,
}

fn select(kit: &Kits, actor: usize, ids: &[String], thumb: bool) -> Option<(Vec<Item>, Salon)> {
    if ids.len() > 24 || (thumb && ids.len() != 1) {
        return None;
    }
    let mut salon = Salon::default();
    let mut chosen = BTreeMap::new();
    let mut hair_band = None;
    for id in ids {
        if id.len() != 8 {
            return None;
        }
        let line = CATALOG.lines().find(|l| l.starts_with(id))?;
        let mut fields = line.split('\t').skip(1);
        let body = fields.next()?.parse::<usize>().ok()?;
        if body != 0 && body != actor {
            return None;
        }
        let zone = match fields.next()? {
            "Tops" => 1,
            "Bottoms" => 2,
            "Shoes" => 3,
            "Jackets" => 5,
            "Hats" => 6,
            "Glasses" => 7,
            "Masks" => 8,
            "Headphones" => 9,
            "Necklaces" => 10,
            "Watches" => 11,
            "Bracelets" => 12,
            "Rings" => 13,
            "Nails" => 14,
            "Piercings" => 15,
            "Grills" => 16,
            "Hairstyles" => 31,
            "Hair Color" => 32,
            "Facial Hair" => 33,
            "Facial Hair Color" => 34,
            "Eyebrows" => 35,
            "Makeup" => 36,
            "Tattoos" => 38,
            "Chest Hair" => 41,
            _ => return None,
        };
        if chosen
            .insert(zone, u32::from_str_radix(id, 16).ok()?)
            .is_some()
        {
            return None;
        }
        // Some hairstyles also include a hair tie or band in slot 6.
        // Only a hat chosen by the user should crop the hairstyle.
        salon.wearing_hat |= zone == 6;
        if zone < 31 {
            continue;
        }
        fields.next()?;
        let name = fields.next()?;
        fields.next()?;
        if zone == 31
            && !name.contains("Hair Tie")
            && [
                "Bleached", "Blonde", "Blond", "Pink", "Blue", "Green", "Red ", "Black",
                "Platinum", "Yellow", "Purple",
            ]
            .iter()
            .any(|key| name.contains(key))
        {
            salon.dyes.entry(32).or_insert(name);
        }
        if matches!(zone, 32 | 34 | 35) {
            salon.dyes.insert(zone, name);
            continue;
        }
        // A salon selection can resolve to several independent kits: e.g.
        // a Lucia makeup preset can include both brow and lash guide sets.
        for piece in fields.next().unwrap_or(id).split(',') {
            let key = u32::from_str_radix(piece, 16).ok()?;
            if zone == 41 && key == 0x9092f625 {
                // Shaved chest and hairy chest share the same base groom.
                continue;
            }
            let prefix = match zone {
                31 => "H",
                33 => "F",
                36 => "BL",
                41 => "T",
                _ => "",
            };
            if let Some(tag) = prefix.chars().find_map(|kind| {
                let tag = format!("{kind}{piece} ");
                INDEX
                    .lines()
                    .any(|line| line.starts_with(&tag))
                    .then_some(tag)
            }) {
                salon.guides.push(tag);
            } else if zone == 31 && fit(kit, key, 6).is_some() {
                // Tied headbands use an ordinary drawable beneath the groom.
                hair_band = Some(key);
            } else if matches!(zone, 36 | 38) {
                salon.prints.extend(fit(kit, key, 20)?.prints);
            }
        }
    }
    if let Some(key) = hair_band {
        chosen.entry(6).or_insert(key);
    }
    // A thumbnail of a garment has no underlay, avatar, or unrelated
    // accessories. Color/beauty cards use only their character's head.
    let focus = *chosen.keys().next_back().unwrap_or(&0);
    if thumb && focus == 38 {
        salon.swatch = true;
        return Some((Vec::new(), salon));
    }
    if thumb && focus < 31 {
        let (&zone, &key) = chosen.iter().next()?;
        return Some((vec![fit(kit, key, zone)?], salon));
    }
    if thumb && focus == 34 {
        for key in ["F5BB615AC ", "F6F454FAF ", "F77C1F232 "] {
            salon.guides.push(key.into());
        }
    }
    // A draft can be incomplete. Give it the same base pieces as Night.
    let defaults = if actor == 1 {
        [0xab96d66c, 0x918988bb, 0x8cd5d915]
    } else {
        [0x2165e156, 0xf53b2587, 0xd59d86ae]
    };
    if !thumb || focus == 41 {
        for (i, key) in defaults.into_iter().enumerate() {
            chosen.entry(1 + i as u8).or_insert(key);
        }
    }
    let has_beard = chosen.contains_key(&33);
    let mut items: Vec<_> = chosen
        .into_iter()
        .filter(|&(zone, _)| zone <= 16)
        .map(|(zone, key)| fit(kit, key, zone))
        .collect::<Option<_>>()?;
    let (face, eyes, arms, legs) = if actor == 1 {
        (
            Item {
                id: "a674874bd45cedc3".into(),
                color: 0xc85ee3b916769181,
                normal: 0x65cea2e4bac4151a,
                ..Item::default()
            },
            0xcb3b9d2c,
            0x3799c88d,
            0xa653999b,
        )
    } else {
        (
            Item {
                id: "1304094779782622".into(),
                color: 0x8edb5664da38c47e,
                normal: 0x953715153d75447c,
                ..Item::default()
            },
            0xdde93772,
            0xb52b167e,
            0x8b28959c,
        )
    };
    items.push(face);
    items.push(fit(kit, eyes, 0)?);
    if !thumb || focus == 41 {
        for (key, layer) in [(arms, UPPER), (legs, LOWER)] {
            let mut item = fit(kit, key, 0)?;
            item.layer = layer;
            if items.iter().any(|p| p.masks.iter().any(|x| x.0 == layer)) {
                items.push(item);
            }
        }
    }
    if !salon.guides.iter().any(|s| s.starts_with('H')) {
        salon.guides.push(format!("H{actor} "));
    }
    if !salon.guides.iter().any(|s| s.starts_with('B')) {
        salon.guides.push(format!("B{actor} "));
    }
    // The brow and lash guides are separate from the character's head.
    // Use the neutral lash set when no makeup set supplied its own.
    if actor == 2 && !salon.guides.iter().any(|s| s.starts_with('L')) {
        salon.guides.push("L18C412D7 ".into());
    }
    if actor == 1
        && salon.dyes.contains_key(&34)
        && !has_beard
        && !salon.guides.iter().any(|s| s.starts_with('F'))
    {
        salon.guides.push("F1F9F4954 ".into());
    }
    Some((items, salon))
}

// Index the offsets once. Decode only materials used by visible items.
struct Fabrics<'a> {
    meta: Meta<'a>,
    offsets: HashMap<(u32, u32), usize>,
    lib: matlib::Library,
}
impl<'a> Fabrics<'a> {
    fn new(meta: Meta<'a>) -> Self {
        let mut offsets = HashMap::new();
        for (bucket, step, schema) in [(0x107, 176, matlib::PRESET), (0x103, 88, matlib::BASE)] {
            for block in meta.objects(bucket) {
                for n in 0..16 {
                    let at = block + 16 + n * step;
                    offsets.entry((schema, meta.r.u32(at))).or_insert(at + 8);
                }
            }
        }
        Self {
            meta,
            offsets,
            lib: matlib::Library::default(),
        }
    }
    fn record(&self, schema: u32, id: u32) -> Option<matlib::Record> {
        let &at = self.offsets.get(&(schema, id))?;
        Some(matlib::record(&self.meta.object(schema, at, 0)?))
    }
    fn resolve(&mut self, items: &[Item]) -> &matlib::Library {
        for item in items {
            if item.preset == 0 || self.lib.presets.contains_key(&item.preset) {
                continue;
            }
            if let Some(preset) = self.record(matlib::PRESET, item.preset) {
                for &id in &preset.bases {
                    if id != 0 && !self.lib.base.contains_key(&id) {
                        if let Some(r) = self.record(matlib::BASE, id) {
                            self.lib.base.insert(id, r);
                        }
                    }
                }
                self.lib.presets.insert(item.preset, preset);
            }
        }
        &self.lib
    }
}

type V = [f32; 3];
type U = [f32; 2];
struct Vertex {
    p: V,
    n: V,
    limbs: [i8; 2],
    uv: U,
    print: U,
    tint: [u8; 3],
}
#[derive(Default)]
struct Batch {
    zone: u8,
    eyes: bool,
    vertices: Vec<Vertex>,
    kind: u32,
    w: u32,
    h: u32,
    rgba: Vec<u8>,
    normal: Vec<u8>,
}
fn ease(t: f32) -> f32 {
    let a = t.clamp(0., 1.);
    a * a * (3. - 2. * a)
}

// Shoulder drop, elbow flex, wrist sweep and head turn. The side-specific
// bends are applied in the bind pose, before the whole body turns. Keep
// fingers, cuff and jewelry on the same transform as the forearm.
#[derive(Clone, Copy, Hash, PartialEq, Eq)]
struct Stance(u8);
impl Stance {
    fn portrait(ids: &[String]) -> Self {
        // A preset has one top per character. Resolve it by hash so the pose
        // stays attached to the outfit across translations and display order.
        const TOPS: [&str; 14] = [
            "AB96D66C", "2165E156", "1DEDADEC", "F92F9309", "661296B5", "9406A31E", "3FF8BCDF",
            "97E3270F", "A60049E7", "17DBE602", "6C7B677E", "F11C5D68", "FB36335B", "F45EE009",
        ];
        Self(
            ids.iter()
                .find_map(|s| TOPS.iter().position(|&id| id == s))
                .unwrap_or(14) as u8
                / 2
                + 1,
        )
    }
    fn arms(self, right: bool, male: bool) -> (f32, f32, f32, f32) {
        // The bind mesh already flexes both elbows and curls the fingers.
        // Leave the hands beside the thighs. Vary which shoulder is relaxed
        // without lifting a hand into the jacket or the shirt print.
        let lead = [0.35, -0.75, 0.52, 0.95, -0.56, 0.7, -0.9, 0.25, -0.32][self.0 as usize];
        let bias = if right { lead } else { -lead };
        let drop = if male { 0.663 } else { 0.638 };
        let flex = if male { -0.45 } else { -0.50 };
        let sweep = if male { 0.025 } else { 0.043 };
        (
            drop + 0.025 * bias,
            flex - 0.075 * bias,
            sweep - 0.057 * bias,
            -0.115,
        )
    }
    fn torso(self, mut p: V, mut n: V, male: bool) -> (V, V) {
        {
            // Weight over one hip, the free foot half a step forward. Keep
            // both soles level. The same transform moves the garment seams,
            // jewelry and hair, so swapping a piece never resets the pose.
            let side = if male { 1. } else { -1. };
            let leg = ease((-p[2] - 0.10) / 0.75);
            let across = 2. * ease((side * p[0] + 0.07) / 0.14) - 1.;
            let chest = ease((p[2] + 0.05) / 0.53);
            let head = ease((p[2] - if male { 0.44 } else { 0.36 }) / 0.114);
            let stance = if self.0 == 0 { 0.30 } else { 0.72 };
            let hip = stance * if male { 0.056 } else { 0.068 };
            let knee = 4. * leg * (1. - leg) * (1. - across) * 0.5;
            let stride = if male { 0.115 } else { 0.106 };
            let step = stance * (across * leg * stride - 0.052 * knee);
            let turn = stance
                * side
                * (0.120 - 0.22 * chest + 0.15 * head + (0.102 * across - 0.13) * leg);
            let (s, c) = turn.sin_cos();
            let x = p[0];
            p[0] = c * x - s * p[1]
                + side * (hip * (1. - leg) + stance * (-0.056 * chest + 0.012 * knee));
            p[1] = s * x + c * p[1] + step;
            n = [c * n[0] - s * n[1], s * n[0] + c * n[1], n[2]];
            let (s, c) = (side * stance * (0.086 * chest - 0.13 * head)).sin_cos();
            let x = p[0];
            p[0] = c * x - s * (p[2] - 0.4);
            p[2] = s * x + c * (p[2] - 0.4) + 0.4;
            n = [c * n[0] - s * n[2], n[1], s * n[0] + c * n[2]];
        }
        if self.0 == 0 {
            return (p, n);
        }
        // Portraits build on the same weight transfer as the editor.
        let turn = [0., 0.39, 0.24, 0.12, 0.32, 0.36, -0.29, 0.33, 0.08][self.0 as usize];
        let angle = [0., -0.42, 0.17, -0.22, -0.30, -0.35, 0.57, 0.06, -0.11][self.0 as usize];
        let side = if male { 1. } else { -1. };
        let head = ease((p[2] - if male { 0.47 } else { 0.38 }) / 0.115);
        let chest = ease((p[2] + 0.12) / 0.48);
        let (s, c) = (side * (angle + turn * (head - 0.32 * chest))).sin_cos();
        let x = p[0];
        p[0] = x * c - p[1] * s;
        p[1] = x * s + p[1] * c;
        n = [c * n[0] - s * n[1], s * n[0] + c * n[1], n[2]];
        p[0] += side * turn * 0.095 * chest;
        (p, n)
    }
}
fn posed(mut p: V, mut n: V, zone: u8, male: bool, stance: Stance) -> (V, V, [i8; 2]) {
    // A watch is supplied in its local frame. Orient it on the forearm.
    if zone == 11 && p[2] < -0.75 {
        let at = if male {
            [-0.55, -0.135, 0.11]
        } else {
            [-0.51, -0.156, 0.045]
        };
        let rotate = |[x, y, z]: V| {
            [
                -0.50 * x + 0.643 * y - 0.583 * z,
                -0.42 * x - 0.766 * y - 0.49 * z,
                -0.76 * x + 0.652 * z,
            ]
        };
        let q = rotate([p[0], p[1], p[2] + 1.0]);
        p = std::array::from_fn(|i| at[i] + 1.14 * q[i]);
        n = rotate(n);
    }
    let mut d = p[0].abs();
    // Measure side and influence before folding the arms over the body.
    // The leg split softens through the crotch and is rigid at the boots.
    let mut limbs = [0; 2];
    if matches!(zone, 0 | 2 | 3) && p[2] < -0.04 {
        let leg = ease((-p[2] - 0.04) / 0.18);
        let seam = 0.056 - 0.052 * ease((-p[2] - 0.18) / 0.16);
        limbs[1] = (127. * p[0].signum() * leg * ease(d / seam)).round() as i8;
    }
    // Bare legs and feet also use zone 0. A wide boot or sandal must
    // never pick up the elbow or shoulder weights.
    let (joint, top) = if male { (0.199, 0.410) } else { (0.177, 0.335) };
    if d > joint - 0.039 && p[2] > -0.15 && matches!(zone, 0 | 1 | 5 | 11..=14) {
        let (drop, flex, sweep, turn) = stance.arms((p[0] > 0.) == male, male);
        // Project along the bind arm, so each cross section rotates as a unit.
        // Fade only at the shoulder and keep torso vertices out of the bend.
        let along = (d - joint) * 0.77 + (top - p[2]) * 0.64;
        let outside = ease((d - joint + 0.039) / 0.068);
        let arm = ease((d - 0.225) / if male { 0.075 } else { 0.054 });
        let height = ease((p[2] - top + 0.191) / 0.108);
        let weight = outside * ease((along + 0.065) / 0.152) * (arm + (1. - arm) * height);
        if weight == 0. {
            return (p, n, limbs);
        }
        let side = p[0].signum();
        limbs = [(127. * side * weight).round() as i8, 0];
        let elbow = if male { 0.397 } else { 0.372 };
        let (pivot, z) = if male { (0.005, 0.244) } else { (0.018, 0.18) };
        let along = (d - elbow) * 0.67 + (z - p[2]) * 0.66 - (p[1] + pivot) * 0.3;
        let bend = ease((along + 0.091) / 0.18) * ease((d - 0.245) / 0.09);
        if bend > 0. {
            let (s, c) = (bend * flex).sin_cos();
            let (y, dz) = (p[1] + pivot, p[2] - z);
            p[1] = c * y + s * dz - pivot;
            p[2] = z - s * y + c * dz;
            n = [n[0], c * n[1] + s * n[2], -s * n[1] + c * n[2]];
            let (s, c) = (bend * sweep).sin_cos();
            let (x, dz) = (d - elbow, p[2] - z);
            d = elbow + c * x + s * dz;
            p[2] = z - s * x + c * dz;
            n = [
                c * n[0] + s * n[2] * side,
                n[1],
                -s * n[0] * side + c * n[2],
            ];
            let (s, c) = (bend * turn).sin_cos();
            let (x, y) = (d - elbow, p[1] + pivot);
            d = elbow + c * x + s * y;
            p[1] = -pivot - s * x + c * y;
            n = [
                c * n[0] + s * n[1] * side,
                -s * n[0] * side + c * n[1],
                n[2],
            ];
        }
        let (s, c) = (drop * weight).sin_cos();
        let (x, z) = (d - joint, p[2] - top);
        p[0] = side * (joint + c * x + s * z);
        p[2] = top - s * x + c * z;
        n = [
            c * n[0] + s * n[2] * side,
            n[1],
            -s * n[0] * side + c * n[2],
        ];
    }
    (p, n, limbs)
}

fn geometry(
    r: &Resource,
    idx: usize,
    items: &[Item],
    male: bool,
    lib: &matlib::Library,
    thumb: bool,
    stance: Stance,
) -> Option<(Batch, Vec<drawable::Shader>)> {
    let item = &items[idx];
    let under_jacket = item.zone == 1 && items.iter().any(|p| p.zone == 5);
    let mut batch = Batch {
        zone: item.zone,
        ..Batch::default()
    };
    let info = drawable::describe(r);
    let cross: Vec<_> = items
        .iter()
        .enumerate()
        .filter(|(i, _)| *i != idx)
        .flat_map(|(_, p)| p.masks.iter())
        .filter(|v| v.0 == item.layer)
        .collect();
    let own: Vec<_> = item.masks.iter().filter(|v| v.0 == THIS).collect();
    let blob = |b: &drawable::GfxBuffer| {
        r.gfx
            .get(b.gfx_off as usize..(b.gfx_off + b.bytes) as usize)
    };
    let default = match item.zone {
        0 => {
            if male {
                [166, 115, 96]
            } else {
                [148, 110, 85]
            }
        }
        1 => [188, 187, 178],
        2 => [67, 91, 120],
        3 => [162, 158, 150],
        7 => [33, 44, 55],
        10 | 12 | 13 | 15 | 16 => [207, 167, 105],
        _ => [55, 55, 60],
    };
    let palette: [[u8; 3]; 8] = std::array::from_fn(|i| {
        lib.colour(item.preset, i, 0)
            .or_else(|| lib.colour(item.preset, 0, 0))
            .map_or(default, |c| [c[0], c[1], c[2]])
    });
    // Keep the skin and its sleeve on the same detailed seam in stance
    // portraits. Coarse triangles cross short cuffs when the elbow bends.
    let upper = item.layer == UPPER || (item.zone == 1 && !under_jacket);
    let lod = if thumb && (stance.0 == 0 || !upper) {
        info.models
            .iter()
            .filter(|m| !m.part && m.lod <= 2)
            .map(|m| m.lod)
            .max()
            .unwrap_or(0)
    } else {
        0
    };
    for model in info.models.iter().filter(|m| m.lod == lod && !m.part) {
        for &j in &model.geometries {
            let g = info.geometries.get(j)?;
            let vb = info.buffers.get(g.vertex_buffer)?;
            let ib = info.buffers.get(g.index_buffer)?;
            let mesh = drawable::decode_mesh(blob(vb)?, vb.mesh_blob.as_ref()?, blob(ib)?);
            let uv = |slot| mesh.uvs.iter().find(|x| x.0 == slot).map(|x| &x.1);
            let base = uv(3);
            let print = uv(4).or(base);
            for tri in mesh.indices.chunks_exact(3) {
                let first = tri[0] as usize;
                // Open jackets expose the shirt placket and collar. Suppress
                // loose sleeves that would otherwise intersect the outer rig.
                if under_jacket && mesh.positions[first][0].abs() > 0.175 {
                    continue;
                }
                if let Some(region) = mesh.regions.as_ref().and_then(|v| v.get(first)) {
                    if cross
                        .iter()
                        .any(|v| wardrobe::mask_has(&v.1, region[0] as u32))
                        || own
                            .iter()
                            .any(|v| wardrobe::mask_has(&v.1, region[1] as u32))
                    {
                        continue;
                    }
                }
                let sub = mesh
                    .colors
                    .as_ref()
                    .and_then(|v| v.get(first))
                    .map_or(0, |v| usize::from(v[1] / 4) & 7);
                for &vi in tri {
                    let i = vi as usize;
                    let mut p = *mesh.positions.get(i)?;
                    if under_jacket {
                        let t = ((p[0].abs() - 0.055) / 0.105).clamp(0., 1.);
                        p[0] *= 1. - 0.15 * t;
                        // Leave the exposed front clear of the chest, even on
                        // fitted blouses. Tuck just the panels under the lapel.
                        let panel = ease((p[0].abs() - 0.070) / 0.073);
                        p[1] *= if p[1] < 0. {
                            1.025 - 0.245 * panel
                        } else {
                            0.96 - 0.18 * t
                        };
                    }
                    let n = mesh
                        .normals
                        .as_ref()
                        .and_then(|v| v.get(i))
                        .copied()
                        .unwrap_or([0., -1., 0.]);
                    // Leave uncovered skin at its original radius. Give only
                    // the fabric at the sleeve a small amount of clearance.
                    if matches!(item.zone, 1 | 5) && !under_jacket {
                        let d = p[0].abs();
                        let lift = 0.0025 * ease((d - 0.218) / 0.06) * ease((0.42 - d) / 0.07);
                        for k in 0..3 {
                            p[k] += n[k] * lift;
                        }
                    }
                    let (p, n, limbs) = posed(p, n, item.zone, male, stance);
                    let coord = |set: Option<&Vec<U>>| {
                        set.and_then(|v| v.get(i)).copied().unwrap_or_default()
                    };
                    batch.vertices.push(Vertex {
                        p,
                        n,
                        limbs,
                        uv: coord(base),
                        print: coord(print),
                        tint: palette[sub],
                    });
                }
            }
        }
    }
    Some((batch, info.shaders))
}

fn pixel(map: &Image, x: u32, y: u32, w: u32, h: u32) -> [u8; 4] {
    let i = 4 * ((y * map.h / h) * map.w + x * map.w / w) as usize;
    map.rgba[i..i + 4].try_into().unwrap()
}
fn material(
    packs: &mut File,
    item: &Item,
    b: &mut Batch,
    shaders: &[drawable::Shader],
    stores: &Stores,
    cat: &peddeco::Catalogue,
    lib: &matlib::Library,
    thumb: bool,
) {
    let slot = |param: &str| {
        shaders
            .iter()
            .flat_map(|s| &s.textures)
            .find(|t| t.param_hash == param)
            .and_then(|t| u64::from_str_radix(&t.hash64, 16).ok())
            .unwrap_or_default()
    };
    let face = matches!(item.id.as_str(), "a674874bd45cedc3" | "1304094779782622");
    b.eyes = item.zone == 0 && item.layer == 0 && !face;
    let cap = if thumb {
        128
    } else if face || matches!(item.zone, 1 | 5) {
        512
    } else if item.zone <= 3 {
        256
    } else {
        128
    };
    let fabric = lib.presets.contains_key(&item.preset);
    let diffuse = if fabric {
        stores.image(slot("8adb8480"), cap)
    } else {
        stores
            .image(item.color, cap)
            .or_else(|| stores.image(slot("c8e8c282"), cap))
    };
    let normal = stores
        .image(item.normal, cap)
        .or_else(|| stores.image(slot("1e77bf4c"), cap));
    let spec = if item.zone != 0 {
        stores.image(slot("c6f46e79"), cap)
    } else {
        None
    };
    let records: Vec<_> = item
        .prints
        .iter()
        .flat_map(|&id| cat.records(id))
        .filter(|d| {
            item.zone != 0
                || peddeco::skin_slot(d.category)
                    == Some(match item.layer {
                        UPPER => "body upper",
                        LOWER => "body lower",
                        _ => "head",
                    })
        })
        .collect();
    let decals: Vec<_> = records
        .iter()
        .flat_map(|d| peddeco::masked(&d.layers))
        .collect();
    let flat = diffuse.is_none() && normal.is_none() && spec.is_none() && decals.is_empty();
    if flat {
        return;
    }
    let wide = item.zone != 0
        && !decals.is_empty()
        && b.vertices.iter().any(|v| v.uv[0] > 1.05 || v.uv[0] < -0.05);
    let offset = if wide && b.vertices.iter().any(|v| v.uv[0] < -0.1) {
        1.
    } else {
        0.
    };
    let w = if wide { 2 * cap } else { cap };
    let h = cap;
    let mut canvas = Image {
        w,
        h,
        rgba: Vec::with_capacity((4 * w * h) as usize),
        srgb: true,
    };
    b.normal.reserve((2 * w * h) as usize);
    let baked = !decals.is_empty() || diffuse.is_some();
    let tint = lib
        .colour(item.preset, 0, 0)
        .map(|[r, g, b, _]| [r, g, b])
        .unwrap_or(b.vertices[0].tint);
    let colors: [[u8; 3]; 8] = std::array::from_fn(|i| {
        lib.colour(item.preset, i, 0)
            .map_or(tint, |[r, g, b, _]| [r, g, b])
    });
    // Keep independently coloured panels where UV islands share a material.
    let main = if baked && diffuse.is_none() {
        tint
    } else {
        [255; 3]
    };
    for y in 0..h {
        for x in 0..w {
            let get = |img: &Image| pixel(img, x % cap, y, cap, cap);
            let (mut color, mut gloss) = (
                main,
                if b.eyes {
                    205
                } else if item.zone >= 10 {
                    125
                } else {
                    38
                },
            );
            if let Some(image) = &diffuse {
                // Layered clothing uses a separate sub-material ID map or
                // per-vertex panel numbers. Skin and eyes use direct sRGB.
                let [r, g, bl, _] = get(image);
                color = if fabric {
                    colors[((r as usize * 63 + 127) / 255).min(7)]
                } else {
                    [r, g, bl]
                };
            }
            if let Some(image) = &spec {
                let [r, g, bl, _] = get(image);
                let light =
                    (1. + (bl as f32 - 128.) * 0.002 + (g as f32 - 128.) * 0.001).clamp(0.55, 1.35);
                color = color.map(|v| (v as f32 * light) as u8);
                gloss = (28. + r as f32 * 0.35) as u8;
            }
            canvas
                .rgba
                .extend_from_slice(&[color[0], color[1], color[2], gloss]);
            let [nx, ny, ..] = normal.as_ref().map(get).unwrap_or([128, 128, 255, 255]);
            b.normal.extend_from_slice(&[nx, ny]);
        }
    }
    if wide {
        for v in &mut b.vertices {
            v.uv[0] = (v.uv[0] + offset) * 0.5;
        }
    }
    if !decals.is_empty() {
        // The game's print placement uses the garment's second set of UVs.
        // Rasterize those coordinates in the actual (possibly two-tile) layout.
        let tris: Vec<_> = b
            .vertices
            .chunks_exact(3)
            .map(|t| std::array::from_fn(|i| (t[i].uv, t[i].print)))
            .collect();
        // Skin decals can use a separate six-channel projection mesh. Only
        // load it for the selected skin area and referenced UV streams.
        let body = item.zone == 0 && matches!(item.layer, UPPER | LOWER);
        let projection = records.iter().find_map(|r| {
            if item.zone != 0 || r.projection == 0 {
                return None;
            }
            let prefix = format!("{:016x} ", r.projection);
            let pages = INDEX.lines().find_map(|s| s.strip_prefix(&prefix))?;
            Some(Projection::from_resource(&read(packs, pages)?))
        });
        if body && projection.is_some() {
            let factor = if item.layer == UPPER { 2 } else { 1 };
            canvas = peddeco::uv_layout_wide(&canvas, &tris, factor);
            let source = Image {
                w,
                h,
                srgb: false,
                rgba: b
                    .normal
                    .chunks_exact(2)
                    .flat_map(|n| [n[0], n[1], 0, 255])
                    .collect(),
            };
            let packed = peddeco::uv_layout_wide(&source, &tris, factor);
            b.normal = packed
                .rgba
                .chunks_exact(4)
                .flat_map(|p| [p[0], p[1]])
                .collect();
            for v in &mut b.vertices {
                v.uv = v.print;
            }
        }
        let (w, h) = (canvas.w as usize, canvas.h as usize);
        let mut maps = BTreeMap::new();
        let at = usize::from(body);
        if let Some(p) = &projection {
            for (layer, _) in &decals {
                let carry = layer.mode as usize;
                if carry != at && carry < 6 && layer.record_uv as usize == at {
                    maps.entry(carry).or_insert_with(|| {
                        let mut map = peddeco::UvMap::new(w, h, &p.pairs(at, carry));
                        map.dilate_gutters(&p.at_tris(at), 2);
                        map
                    });
                }
            }
        }
        let garment = (item.zone != 0).then(|| {
            let mut map = peddeco::UvMap::new(w, h, &tris);
            map.dilate_gutters(&[], 2);
            map
        });
        let uv: Vec<_> = decals
            .iter()
            .map(|(l, _)| {
                if projection.is_some() && l.record_uv as usize == at {
                    maps.get(&(l.mode as usize))
                        .map_or(peddeco::LayerUv::Own, peddeco::LayerUv::Map)
                } else if let Some(map) = garment.as_ref().filter(|_| l.record_uv == 1) {
                    peddeco::LayerUv::MappedRecord(map)
                } else {
                    peddeco::LayerUv::Space
                }
            })
            .collect();
        peddeco::bake_mapped(
            &mut canvas,
            &decals,
            &[],
            &uv,
            &|id| {
                stores
                    .image(id, if thumb { 128 } else { 512 })
                    .map(Arc::new)
            },
            None,
            if body && projection.is_some() && item.layer == UPPER {
                peddeco::Space::BodyUpper
            } else if body && projection.is_some() {
                peddeco::Space::SecondSet
            } else if wide {
                peddeco::Space::Tiled2X
            } else {
                peddeco::Space::Part
            },
        );
    }
    if baked {
        for v in &mut b.vertices {
            v.tint = [255; 3];
            if face {
                // Soften the scalp between visible guide strands.
                let hairline = if item.id == "a674874bd45cedc3" {
                    0.783
                } else {
                    0.681
                };
                let weight = ((v.p[2] - hairline + (v.p[1] + 0.065).clamp(0., 0.15) * 0.45) * 70.)
                    .clamp(0., 1.);
                v.tint = [(255. - 199. * weight) as u8; 3];
            } else if item.zone == 0 && item.layer != 0 {
                // The body atlas has a different neutral base from the face.
                v.tint = if v.p[0].abs() < 0.18 && v.p[2] > 0.1 {
                    [183, 195, 185]
                } else {
                    [185, 179, 174]
                };
            }
        }
    }
    b.kind = 2;
    b.w = canvas.w;
    b.h = canvas.h;
    b.rgba = canvas.rgba;
}
// The runtime applies procedural dyes. Approximate their main tone from
// the English catalog name, independent of the current UI language.
fn dye(name: &str, fallback: [u8; 3]) -> [u8; 3] {
    let c = [
        ("Black", [18, 15, 15]),
        ("White", [204, 207, 204]),
        ("Rose", [214, 142, 135]),
        ("Magenta", [178, 36, 112]),
        ("Pink", [227, 94, 146]),
        ("Peach", [225, 146, 117]),
        ("Yellow", [221, 175, 69]),
        ("Purple", [115, 59, 143]),
        ("Silver", [179, 177, 175]),
        ("Platinum", [220, 207, 183]),
        ("Copper", [158, 73, 37]),
        ("Strawberry", [180, 103, 55]),
        ("Chestnut", [100, 54, 35]),
        ("Orange", [222, 90, 27]),
        ("Brown", [92, 54, 32]),
        ("Ash", [156, 137, 108]),
        ("Blonde", [196, 158, 97]),
        ("Blond", [196, 158, 97]),
        ("Bleached", [190, 160, 112]),
        ("Blue", [55, 102, 158]),
        ("Green", [61, 138, 82]),
        ("Red", [162, 46, 26]),
        ("Lilac", [152, 108, 189]),
    ]
    .into_iter()
    .find(|&(part, _)| name.contains(part))
    .map_or(fallback, |(_, c)| c);
    c.map(|v| {
        if name.contains("Dark") {
            (u16::from(v) * 2 / 3) as u8
        } else if name.contains("Light")
            || name.contains("Bleach")
            || name.contains("Pale")
            || name.contains("Pastel")
        {
            v + (255 - v) / 3
        } else {
            v
        }
    })
}
fn hair_tones(name: &str, fallback: [u8; 3]) -> ([u8; 3], [u8; 3], bool) {
    for sep in [" & ", " with ", "-"] {
        if let Some((a, b)) = name.split_once(sep) {
            let from = dye(a, fallback);
            return (from, dye(b, from), name.contains("Ombr"));
        }
    }
    let tone = dye(name, fallback);
    if name.contains("Balayage") || name.contains("Highlights") {
        return (fallback, tone, name.contains("Balayage"));
    }
    (tone, tone, false)
}

// The packed GPU vertex stores a strand tangent and signed radius instead
// of crossed strips. Both render passes expand the same centre line.
fn strand_vertices(
    out: &mut Vec<Vertex>,
    points: &[V],
    steps: usize,
    radius: f32,
    tones: ([u8; 3], [u8; 3], bool),
    seed: usize,
    cutoff: f32,
    moving: bool,
    width: impl Fn(usize) -> f32,
) {
    let count = points.len();
    if count < 2 || steps == 0 {
        return;
    }
    let mut length = 0.;
    let mut end = count - 1;
    while end > 0 && points[end] == points[end - 1] {
        end -= 1;
    }
    if end == 0 {
        return;
    }
    for ab in points[..=end].windows(2) {
        length += (0..3)
            .map(|i| (ab[1][i] - ab[0][i]).powi(2))
            .sum::<f32>()
            .sqrt();
    }
    if !length.is_finite() || length < 0.00005 {
        return;
    }
    let freedom = if moving {
        ease((length - 0.034) / 0.23)
    } else {
        0.
    };
    let variation = ((seed.wrapping_mul(2654435761) >> 8) & 255) as f32 / 255.;
    let n = steps.min(end);
    let mut last: Option<(V, f32, f32, [u8; 3], V)> = None;
    for s in 0..=n {
        let j = (s * end + n / 2) / n;
        let t = s as f32 / n as f32;
        let here = points[j];
        let mix = if tones.2 {
            ease((t - 0.23 + variation * 0.12) / 0.65)
        } else if variation < 0.37 {
            1.
        } else {
            0.
        };
        let tone: [u8; 3] = std::array::from_fn(|i| {
            let c = tones.0[i] as f32 * (1. - mix) + tones.1[i] as f32 * mix;
            (c * (0.71 + 0.21 * t + 0.34 * variation) + variation * 3.) as u8
        });
        let r = radius * (width(j) * 3300.).clamp(0.65, 1.14) * (1. - 0.87 * t * t * t);
        // One tangent per sample, shared by adjacent segments so their
        // edges meet when a lock bends or the camera turns.
        let left = points[(s.saturating_sub(1) * end + n / 2) / n];
        let right = points[((s + 1).min(n) * end + n / 2) / n];
        let axis: V = std::array::from_fn(|k| right[k] - left[k]);
        let l = axis.iter().map(|f| f * f).sum::<f32>().sqrt().max(1e-8);
        let point = (here, t * t * freedom, r, tone, axis.map(|v| v / l));
        if let Some(prev) = last {
            if prev.0[2].max(here[2]) <= cutoff && here != prev.0 {
                for (sign, (p, free, r, tint, n)) in [
                    (-1., prev),
                    (1., prev),
                    (1., point),
                    (-1., prev),
                    (1., point),
                    (-1., point),
                ] {
                    out.push(Vertex {
                        p,
                        n,
                        limbs: [0; 2],
                        uv: [free, sign * r],
                        print: [0.; 2],
                        tint,
                    });
                }
            }
        }
        last = Some(point);
    }
}

fn hair(
    f: &mut File,
    actor: usize,
    prefix: &str,
    hat: bool,
    salon: &Salon,
    thumb: bool,
) -> Option<Batch> {
    let kind = prefix.as_bytes()[0];
    let main = kind == b'H';
    let (shade, base, radius, budget) = match kind {
        b'B' => (35, [55, 37, 29], 0.00029, 22_000),
        b'L' => (0, [21, 17, 16], 0.00024, 22_000),
        b'F' => (34, [43, 29, 21], 0.00041, 54_000),
        b'T' => (0, [65, 41, 28], 0.00033, 24_000),
        _ if actor == 1 => (32, [54, 37, 24], 0.00084, 300_000),
        _ => (32, [30, 19, 16], 0.00094, 330_000),
    };
    let tones = salon
        .dyes
        .get(&shade)
        .map_or((base, base, false), |name| hair_tones(name, base));
    let base = tones.0;
    let mut batch = Batch {
        zone: 4,
        ..Batch::default()
    };
    let guides = INDEX
        .lines()
        .filter_map(|s| s.strip_prefix(prefix))
        .collect::<Vec<_>>();
    let mut groups = Vec::new();
    let mut total = 0.;
    for line in guides {
        let mut strand = groom::parse(&read(f, line)?).ok()?;
        if strand.points_per_strand < 2 || strand.points.len() > 150_000 {
            return None;
        }
        if main && (actor == 2 || prefix == "H7605D5AE ") {
            strand.settle(None);
        }
        // This top knot is listed as unisex but authored for the lower head.
        if actor == 1 && prefix == "H7605D5AE " {
            for p in &mut strand.points {
                p[2] += 0.105;
            }
        }
        let importance = (strand.stored_strands().max(1) as f32).sqrt();
        total += importance;
        groups.push((strand, importance));
    }
    let short = main && actor == 1 && groups.iter().all(|(g, _)| g.points_per_strand <= 22);
    let slots = if thumb {
        if main {
            48000
        } else if kind == b'F' {
            8000
        } else {
            4500
        }
    } else if short {
        156000
    } else {
        budget
    };
    let mut roots = 0;
    for (strand, importance) in groups {
        let per_group = ((slots as f32 * importance / total) as usize).max(1);
        let k = strand.points_per_strand;
        if main {
            // The archive stores sparse simulation guides. Fill their actual
            // root triangles under the locks, avoiding disconnected wisps,
            // braid gaps, partings and triangles spanning the forehead.
            let centre = if actor == 1 {
                [0., -0.007, 0.706]
            } else {
                [0., -0.009, 0.603]
            };
            for root in &strand.roots {
                if roots >= if thumb { 17000 } else { 45000 } {
                    break;
                }
                let mut tri = [[0.; 3]; 3];
                for (i, &guide) in root.iter().enumerate() {
                    tri[i] = *strand.points.get(guide as usize * k)?;
                }
                let width = if actor == 1 { 0.027 } else { 0.036 };
                if (0..3).any(|i| {
                    let a = tri[i];
                    let b = tri[(i + 1) % 3];
                    let hairline = -0.065 + 0.121 * ease((-a[1] - 0.027) / 0.062);
                    a[2] < centre[2] + hairline
                        || (hat && a[2] > centre[2] + 0.014)
                        || (0..3).map(|j| (a[j] - b[j]).powi(2)).sum::<f32>() > width * width
                }) {
                    continue;
                }
                roots += 3;
                for p in tri {
                    let len = (0..3)
                        .map(|i| (p[i] - centre[i]).powi(2))
                        .sum::<f32>()
                        .sqrt()
                        .max(0.001);
                    let n: V = std::array::from_fn(|i| (p[i] - centre[i]) / len);
                    batch.vertices.push(Vertex {
                        p: std::array::from_fn(|i| p[i] + 0.0016 * n[i]),
                        n,
                        limbs: [0; 2],
                        uv: [0.; 2],
                        print: [0.; 2],
                        tint: {
                            // Soften the edge of the scalp at the temples and nape.
                            let rim = ease(
                                (p[2] - centre[2] + 0.064 - 0.121 * ease((-p[1] - 0.027) / 0.062))
                                    / 0.038,
                            );
                            let amount = 0.50 + rim * 0.50;
                            std::array::from_fn(|i| {
                                (f32::from(base[i]) * 0.76 * amount
                                    + [157., 111., 86.][i] * (1. - amount))
                                    as u8
                            })
                        },
                    });
                }
            }
        }
        // Use the archive's interpolated curls and clumps. Bound samples
        // by segment count, not the number of source guides.
        let steps = (if thumb {
            (k / 8).clamp(2, 8)
        } else if main {
            (k / 3).clamp(3, 24)
        } else {
            (k / 4).clamp(2, 6)
        })
        .min(k - 1);
        let want = (per_group / (6 * steps)).max(1);
        let stored = strand.stored_strands();
        let share = (want as f32 / stored.max(1) as f32).min(1.);
        let coat = strand.coat(share);
        let data = if coat.points.is_empty() {
            &strand.points
        } else {
            &coat.points
        };
        let count = data.len() / k;
        let take = count.min(want);
        let r = if main && thumb {
            0.00255
        } else if short {
            0.00098
        } else if !main && thumb {
            radius * 1.35
        } else {
            radius
        };
        let r = r
            * (1. / share)
                .sqrt()
                .clamp(1., if main { 2.15 } else { 1.35 });
        let cutoff = if !main || !hat {
            f32::INFINITY
        } else if actor == 1 {
            0.72
        } else {
            0.619
        };
        for s in 0..take {
            let start = (s * count / take) * k;
            // Blend the sparse edge of short cuts into the nape, where
            // expanding an isolated strand otherwise leaves a dark fleck.
            let root = data[start];
            let fade = if short {
                ease((0.677 - root[2]) / 0.049) * ease((root[1] - 0.006) / 0.05)
            } else {
                0.
            };
            let edge = |tone: [u8; 3]| {
                std::array::from_fn(|i| {
                    let c = f32::from(tone[i]);
                    (c + ([166., 115., 96.][i] - c) * fade * 0.75) as u8
                })
            };
            strand_vertices(
                &mut batch.vertices,
                &data[start..start + k],
                steps,
                r * (1. - 0.60 * fade),
                (edge(tones.0), edge(tones.1), tones.2),
                s,
                cutoff,
                main && !thumb,
                |j| strand.width_at(j, k),
            );
        }
    }
    Some(batch)
}
// A tattoo card showcases the primary ink artwork on a curved sample.
// In the full fitting we keep the clothing and UV placement untouched.
fn ink_swatch(
    deco: &peddeco::Catalogue,
    stores: &Stores,
    salon: &Salon,
    male: bool,
) -> Option<Batch> {
    let skin = if male {
        [178, 131, 107, 38]
    } else {
        [165, 126, 101, 38]
    };
    for record in salon.prints.iter().flat_map(|&id| deco.records(id)) {
        for (layer, _) in peddeco::masked(&record.layers) {
            let Some(&id) = layer.textures.first() else {
                continue;
            };
            let Some(img) = stores.image(id, 256).map(Arc::new) else {
                continue;
            };
            let (w, h) = (img.w, img.h);
            if w == 0 || h == 0 || w > 256 || h > 256 {
                continue;
            }
            let mut swatch = Image {
                w,
                h,
                rgba: skin.repeat((w * h) as usize),
                srgb: true,
            };
            let mut ink = layer.clone();
            ink.zone = [[1., 0., 0.], [0., 1., 0.], [0., 0., 1.]];
            ink.uv = ink.zone;
            ink.clip = [[0.; 4]; 4];
            peddeco::bake(
                &mut swatch,
                &[(&ink, None)],
                &|key| (key == id).then(|| img.clone()),
                None,
                peddeco::Space::Part,
            );
            let mut lo = [w, h];
            let mut hi = [0, 0];
            for (i, p) in swatch.rgba.chunks_exact_mut(4).enumerate() {
                p[3] = skin[3];
                if (0..3).any(|c| p[c].abs_diff(skin[c]) > 8) {
                    let (x, y) = (i as u32 % w, i as u32 / w);
                    lo = [lo[0].min(x), lo[1].min(y)];
                    hi = [hi[0].max(x + 1), hi[1].max(y + 1)];
                }
            }
            if hi[0] <= lo[0] || hi[1] <= lo[1] {
                continue;
            }
            let pad = (w.max(h) / 28).max(1);
            let x0 = lo[0].saturating_sub(pad) as f32 / w as f32;
            let x1 = (hi[0] + pad).min(w) as f32 / w as f32;
            let y0 = lo[1].saturating_sub(pad) as f32 / h as f32;
            let y1 = (hi[1] + pad).min(h) as f32 / h as f32;
            let ratio = ((x1 - x0) * w as f32 / ((y1 - y0) * h as f32)).clamp(0.18, 5.);
            let mut slab = Batch {
                zone: 0,
                kind: 2,
                w,
                h,
                rgba: swatch.rgba,
                normal: vec![128; (2 * w * h) as usize],
                ..Batch::default()
            };
            for i in 0..16 {
                for (dx, v) in [(0, 0.), (0, 1.), (1, 1.), (0, 0.), (1, 1.), (1, 0.)] {
                    let u = (i + dx) as f32 / 16.;
                    let (s, c) = ((u - 0.5) * 0.66).sin_cos();
                    let scale = ratio.min(1.);
                    slab.vertices.push(Vertex {
                        limbs: [0; 2],
                        p: [
                            s * scale,
                            (1. - c) * scale,
                            (0.5 - v) * 0.66 * scale / ratio,
                        ],
                        n: [s, -c, 0.],
                        uv: [x0 + u * (x1 - x0), y0 + v * (y1 - y0)],
                        print: [0.; 2],
                        tint: [255; 3],
                    });
                }
            }
            return Some(slab);
        }
    }
    None
}

fn packet(batches: &[Arc<Batch>], thumb: bool) -> Option<Vec<u8>> {
    let count: usize = batches.iter().map(|b| b.vertices.len()).sum();
    let size = 20
        + count * 24
        + batches
            .iter()
            .map(|b| 20 + b.rgba.len() + b.normal.len())
            .sum::<usize>();
    if size > LIMIT || count == 0 || count > 1_560_000 || batches.len() > 65 {
        return None;
    }
    let mut out = Vec::with_capacity(size);
    let mut lo = [10f32; 3];
    let mut hi = [-10f32; 3];
    for v in batches.iter().flat_map(|b| &b.vertices) {
        for i in 0..3 {
            if !v.p[i].is_finite() || v.p[i].abs() > 1.5 || !v.n[i].is_finite() {
                return None;
            }
            lo[i] = lo[i].min(v.p[i]);
            hi[i] = hi[i].max(v.p[i]);
        }
        if !v.uv.iter().all(|u| u.abs() < 4096.) {
            return None;
        }
    }
    let span = (0..3).map(|i| hi[i] - lo[i]).fold(0., f32::max);
    if span < if thumb { 0.001 } else { 1.4 } {
        return None;
    }
    for x in [1, count as u32, 0, batches.len() as u32, 0] {
        out.extend(x.to_le_bytes());
    }
    for b in batches {
        for v in &b.vertices {
            for i in [0, 2, 1] {
                let p =
                    (v.p[i] - (lo[i] + hi[i]) * 0.5) * if i == 1 { -60000. } else { 60000. } / span;
                out.extend((p.round() as i16).to_le_bytes());
            }
            out.extend([v.n[0], v.n[2], -v.n[1]].map(|x| (x * 127.).round() as i8 as u8));
            out.extend(v.tint);
            out.extend([
                if b.eyes {
                    205
                } else if b.zone == 4 {
                    55
                } else {
                    34
                },
                b.zone,
                v.limbs[0] as u8,
                v.limbs[1] as u8,
            ]);
            let mut uv = v.uv;
            if b.zone == 4 {
                uv[1] /= span;
            }
            for uv in uv {
                out.extend(uv.to_le_bytes());
            }
        }
    }
    let mut start = 0;
    for b in batches {
        let n = b.vertices.len() as u32;
        for x in [start, n, b.w, b.h, b.kind] {
            out.extend(x.to_le_bytes());
        }
        start += n;
        out.extend(&b.rgba);
        out.extend(&b.normal);
    }
    (out.len() == size).then_some(out)
}

// An LRU of final surfaces keeps expensive head, groom and layered materials
// hot while the user changes one item. The actor, every cross-mask, pose,
// material and print are part of the key. Never reuse a clipped sleeve on a
// different outfit. No bytes from the game are persisted by this helper.
#[derive(PartialEq, Eq)]
enum Surface {
    Piece {
        stance: Stance,
        actor: usize,
        thumb: bool,
        piece: Item,
        jacket: bool,
        masks: Vec<String>,
    },
    Groom {
        stance: Stance,
        actor: usize,
        thumb: bool,
        prefix: String,
        hat: bool,
        dyes: BTreeMap<u8, &'static str>,
    },
}
#[derive(Default)]
struct Surfaces {
    bytes: usize,
    rows: VecDeque<(Surface, Arc<Batch>, usize)>,
}
impl Surfaces {
    fn resolve(
        &mut self,
        key: Surface,
        render: impl FnOnce() -> Option<Batch>,
    ) -> Option<Arc<Batch>> {
        if let Some(i) = self.rows.iter().position(|(k, _, _)| k == &key) {
            let entry = self.rows.remove(i)?;
            let result = entry.1.clone();
            self.rows.push_back(entry);
            return Some(result);
        }
        let b = Arc::new(render()?);
        let size = b.vertices.capacity() * std::mem::size_of::<Vertex>()
            + b.rgba.capacity()
            + b.normal.capacity();
        const BUDGET: usize = 72 * 1024 * 1024;
        if size <= BUDGET {
            while self.bytes + size > BUDGET || self.rows.len() >= 96 {
                self.bytes -= self.rows.pop_front()?.2;
            }
            self.bytes += size;
            self.rows.push_back((key, b.clone(), size));
        }
        Some(b)
    }
}
struct Session<'a> {
    packs: File,
    kits: Kits<'a>,
    fabrics: Fabrics<'a>,
    deco: peddeco::Catalogue,
    stores: Stores,
    refs: HashMap<&'static str, &'static str>,
    cache: Surfaces,
}
impl Session<'_> {
    fn render(&mut self, args: &[String]) -> Option<Vec<u8>> {
        let tile = args.first().is_some_and(|s| s == "--tile");
        let thumb = tile || args.first().is_some_and(|s| s == "--portrait");
        let args = if thumb { &args[1..] } else { args };
        let actor = match args.first()?.as_str() {
            "Jason" => 1,
            "Lucia" => 2,
            _ => return None,
        };
        let (mut items, salon) = select(&self.kits, actor, &args[1..], tile)?;
        let stance = if thumb && !tile {
            Stance::portrait(&args[1..])
        } else {
            Stance(0)
        };
        if salon.swatch {
            let b = ink_swatch(&self.deco, &self.stores, &salon, actor == 1)?;
            return packet(&[Arc::new(b)], true);
        }
        for item in &mut items {
            if item.zone == 0
                && (item.layer != 0
                    || matches!(item.id.as_str(), "a674874bd45cedc3" | "1304094779782622"))
            {
                item.prints.extend_from_slice(&salon.prints);
            }
        }
        let lib = self.fabrics.resolve(&items);
        let mut batches = Vec::new();
        for (i, item) in items.iter().enumerate() {
            let jacket = item.zone == 1 && items.iter().any(|p| p.zone == 5);
            let key = Surface::Piece {
                stance,
                actor,
                thumb,
                piece: item.clone(),
                jacket,
                masks: items
                    .iter()
                    .enumerate()
                    .filter(|(j, _)| *j != i)
                    .flat_map(|(_, p)| p.masks.iter())
                    .filter(|v| v.0 == item.layer)
                    .map(|(_, m)| m.clone())
                    .collect(),
            };
            let b = self.cache.resolve(key, || {
                let res = read(&mut self.packs, self.refs.get(item.id.as_str())?)?;
                let (mut b, shaders) = geometry(&res, i, &items, actor == 1, lib, thumb, stance)?;
                if !b.vertices.is_empty() {
                    material(
                        &mut self.packs,
                        item,
                        &mut b,
                        &shaders,
                        &self.stores,
                        &self.deco,
                        lib,
                        thumb,
                    );
                }
                if !tile {
                    for v in &mut b.vertices {
                        (v.p, v.n) = stance.torso(v.p, v.n, actor == 1);
                    }
                }
                Some(b)
            })?;
            if b.vertices.is_empty() {
                if matches!(item.zone, 2 | 3 | 5) || (item.zone == 1 && !jacket) {
                    return None;
                }
                continue;
            }
            batches.push(b);
        }
        for prefix in &salon.guides {
            if prefix.starts_with('T') && !items.iter().any(|i| i.zone == 0 && i.layer == UPPER) {
                continue;
            }
            let hat = salon.wearing_hat;
            let key = Surface::Groom {
                stance,
                actor,
                thumb,
                prefix: prefix.clone(),
                hat,
                dyes: salon.dyes.clone(),
            };
            let b = self.cache.resolve(key, || {
                let mut b = hair(&mut self.packs, actor, prefix, hat, &salon, thumb)?;
                if !tile {
                    for v in &mut b.vertices {
                        (v.p, v.n) = stance.torso(v.p, v.n, actor == 1);
                    }
                }
                Some(b)
            })?;
            if !b.vertices.is_empty() {
                batches.push(b);
            }
        }
        packet(&batches, tile)
    }
}
fn run() -> Option<()> {
    let args: Vec<_> = std::env::args().skip(1).collect();
    let game = PathBuf::from(std::env::var_os("MANGO_OUTFIT_GAME")?);
    if !game.is_absolute() || game.to_string_lossy().starts_with('\u{5c}') {
        return None;
    }
    let mut packs = local(&game.join("packs.rpf"), 4798213264)?;
    let mut data = local(&game.join("data.rpf"), 481544304)?;
    for file in [&mut packs, &mut data] {
        let mut b = [0; 4];
        file.read_exact(&mut b).ok()?;
        if &b != b"9FPR" {
            return None;
        }
    }
    let kits = archive(&mut packs, "K ")?;
    let fabrics = archive(&mut data, "M ")?;
    let mut session = Session {
        kits: Kits::new(kits.meta()),
        fabrics: Fabrics::new(fabrics.meta()),
        deco: peddeco::Catalogue::from_pso(&archive(&mut data, "D ")?, "")?,
        stores: Stores::open(&game),
        refs: INDEX.lines().filter_map(|s| s.split_once(' ')).collect(),
        cache: Surfaces::default(),
        packs,
    };
    let mut out = std::io::stdout().lock();
    let mut emit = |bytes: Vec<u8>| {
        out.write_all(&(bytes.len() as u32).to_le_bytes()).ok()?;
        out.write_all(&bytes).ok()?;
        out.flush().ok()
    };
    if args.len() != 1 || args[0] != "--pipe" {
        return emit(session.render(&args)?);
    }
    // Parent owns the pipe. A bad item yields an empty packet, not a dead
    // session. End of stream or malformed framing releases the whole cache.
    let mut stdin = std::io::stdin().lock();
    loop {
        let mut line = String::new();
        if (&mut stdin).take(256).read_line(&mut line).ok()? == 0 {
            return Some(());
        }
        if !line.ends_with('\n') || !line.is_ascii() {
            return None;
        }
        let request: Vec<_> = line.split_ascii_whitespace().map(str::to_owned).collect();
        emit(session.render(&request).unwrap_or_default())?;
    }
}
fn main() {
    let _ = rayon::ThreadPoolBuilder::new()
        .num_threads(2)
        .build_global();
    if run().is_none() {
        std::process::exit(1);
    }
}

#[cfg(test)]
mod pose_tests {
    use super::*;

    #[test]
    fn all_stances_keep_both_soles_on_the_floor() {
        for male in [true, false] {
            for id in 0..=8 {
                for x in [-0.11, 0.11] {
                    let (p, n) = Stance(id).torso([x, -0.05, -0.94], [0., 0., -1.], male);
                    assert!((p[2] + 0.94).abs() < 1e-6);
                    assert_eq!(n, [0., 0., -1.]);
                }
            }
        }
    }

    #[test]
    fn every_stance_keeps_relaxed_wrists_below_the_waist() {
        for (male, x, y, z) in [(true, 0.55, -0.135, 0.11), (false, 0.51, -0.156, 0.045)] {
            for id in 0..=8 {
                for side in [-1., 1.] {
                    let stance = Stance(id);
                    let (p, n, limbs) = posed([x * side, y, z], [0., -1., 0.], 0, male, stance);
                    assert_eq!(limbs, [(side * 127.) as i8, 0]);
                    assert!(p[0] * side > 0.21 && p[1].abs() < 0.1);
                    let (p, _) = stance.torso(p, n, male);
                    assert!(p[2] < -0.05, "wrist height {} in stance {}", p[2], id);
                }
            }
        }
    }

    #[test]
    fn trousers_boots_and_skin_share_leg_weights() {
        for side in [-1., 1.] {
            for male in [true, false] {
                for zone in [0, 2, 3] {
                    let point = [0.105 * side, -0.03, -0.84];
                    let (_, _, limbs) = posed(point, [0., 0., -1.], zone, male, Stance(0));
                    assert_eq!(limbs, [0, (127. * side) as i8]);
                }
            }
        }
    }

    #[test]
    fn hair_tones_follow_the_colour_order() {
        let base = [42, 30, 26];
        let (root, end, ombre) = hair_tones("Blonde-Brown Ombré", base);
        assert!(ombre && root[0] > end[0]);
        let (pink, black, ombre) = hair_tones("Magenta & Black", base);
        assert!(!ombre && pink[0] > black[0] && pink[2] > black[2]);
    }

    #[test]
    fn hair_ribbon_is_tapered_and_meets_at_the_bend() {
        let points = [[0., 0., 0.], [0.012, 0., 0.12], [0.04, 0.06, 0.22]];
        let mut out = Vec::new();
        let tones = ([17, 14, 12], [42, 36, 35], true);
        strand_vertices(&mut out, &points, 2, 0.001, tones, 7, 1., true, |_| 0.0003);
        assert_eq!(out.len(), 12);
        assert_eq!(out[0].uv[0], 0.);
        assert!(out[11].uv[0] > 0.);
        assert_eq!(out[0].uv[1], -out[1].uv[1]);
        assert!(out[11].uv[1].abs() < out[0].uv[1].abs());
        assert_eq!(
            (out[5].p, out[5].n, out[5].uv),
            (out[6].p, out[6].n, out[6].uv)
        );
        out.clear();
        strand_vertices(&mut out, &points, 2, 0.001, tones, 7, 0.15, true, |_| {
            0.0003
        });
        assert_eq!(out.len(), 6);
    }

    #[test]
    fn upper_arm_retains_its_width_on_both_sides() {
        // Sample a diameter perpendicular to the upper arm in bind space.
        for (male, x, z) in [(true, 0.310, 0.318), (false, 0.286, 0.251)] {
            for side in [-1., 1.] {
                let edge = |offset: f32| {
                    let p = [side * (x + 0.64 * offset), 0.02, z + 0.77 * offset];
                    posed(p, [0., -1., 0.], 0, male, Stance(0)).0
                };
                let (a, b) = (edge(-0.04), edge(0.04));
                let width = (0..3).map(|i| (a[i] - b[i]).powi(2)).sum::<f32>().sqrt();
                assert!((0.072..0.088).contains(&width), "upper arm width {}", width);
            }
        }
    }

    #[test]
    fn arm_pose_leaves_waist_and_collar_in_place() {
        let n = [0., -1., 0.];
        for male in [true, false] {
            for p in [
                [0.166, -0.02, 0.01],
                [-0.17, 0.02, 0.03],
                [0.09, -0.04, 0.44],
            ] {
                assert_eq!(posed(p, n, 1, male, Stance(0)), (p, n, [0; 2]));
            }
        }
    }

    #[test]
    fn skin_and_sleeves_share_the_same_joint_transform() {
        for male in [true, false] {
            for side in [-1., 1.] {
                for x in [0.23, 0.29, 0.39, 0.5] {
                    let p = [side * x, -0.06, 0.57 - 0.85 * x];
                    let n = [0.6, -0.8, 0.];
                    let skin = posed(p, n, 0, male, Stance(0));
                    for zone in [1, 5] {
                        assert_eq!(posed(p, n, zone, male, Stance(0)), skin);
                    }
                    let length2 = skin.1.iter().map(|v| v * v).sum::<f32>();
                    assert!((length2 - 1.).abs() < 1e-5);
                }
            }
        }
    }
}
