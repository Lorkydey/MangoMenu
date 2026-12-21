// SPDX-License-Identifier: GPL-3.0-only
// Only linked by the separate, offline preview preparation tool.
use flate2::{read::ZlibDecoder, write::ZlibEncoder, Compression};
use rayon::prelude::*;
use regex::Regex;
use sixng_core::{texture, ttpf};
use std::collections::BTreeMap;
use std::ffi::OsString;
use std::fs::{File, OpenOptions};
use std::io::{self, Read, Seek, SeekFrom, Write};
use std::os::windows::ffi::OsStringExt;
use std::path::{Path, PathBuf};

const CATALOG: &str = include_str!("../../../src/mango_catalog.inc");
const DETAIL: &str = include_str!("../../../src/mango_high.inc");
// Only these ten stores are referenced by the 1.0.2.1 preview materials.
// Never enumerate the rest of the user's installation or create an asset index.
const STORES: &[(&str, u64)] = &[
    ("interiors/ttdb_interiors_0_3.ttpf", 883202048),
    ("interiors/ttdb_interiors_3_3.ttpf", 900875008),
    ("props/ttdb_props_0_3.ttpf", 1304458240),
    ("props/ttdb_props_1_3.ttpf", 1256908800),
    ("props/ttdb_props_2_3.ttpf", 1239990784),
    ("props/ttdb_props_3_3.ttpf", 1328911616),
    ("vehicles/ttdb_vehicles.ttpf", 195418624),
    ("vehicles/ttdb_vehicles_loose_0_1.ttpf", 838474496),
    ("vehicles/ttdb_vehicles_loose_1_1.ttpf", 890206208),
    ("weapons/ttdb_weapons.ttpf", 1421518080),
];
const EXPECTED_SLOTS: usize = 5321;
const EXPECTED_PAGES: usize = 1302;
type Material = [u64; 4]; // shader kind, base colour, normal, optional specular
type Slots = BTreeMap<u64, Material>;
type Map = (u32, u32, Vec<u8>);

fn invalid() -> io::Error {
    io::Error::from(io::ErrorKind::InvalidData)
}

fn archive(path: &Path, size: u64) -> io::Result<File> {
    let mut file = File::open(path)?;
    let mut header = [0; 4];
    file.read_exact(&mut header)?;
    if file.metadata()?.len() != size || &header != b"9FPR" {
        return Err(invalid());
    }
    Ok(file)
}

// A system page contains a table of 64-bit relative references to material
// descriptors. Scan for the longest contiguous table, then keep the texture
// hashes the preview renderer actually uses. Skip all GPU geometry pages.
fn collect_page(page: &[u8], part: u64, slots: &mut Slots) {
    let word = |at: usize| -> u64 {
        page.get(at..at + 8)
            .map(|p| u64::from_le_bytes(p.try_into().unwrap()))
            .unwrap_or(0)
    };
    let ptr = |at: usize| -> Option<usize> {
        let n = word(at).checked_sub(0x50000000)? as usize;
        (n < page.len()).then_some(n)
    };
    let (mut run, mut longest, mut start) = (0, 0, 0);
    for j in (0..page.len()).step_by(8) {
        if ptr(j).is_some_and(|p| page.get(p + 4..p + 8) == Some(b"atem")) {
            run += 1;
            if run > longest {
                longest = run;
                start = j + 8 - run * 8;
            }
        } else {
            run = 0;
        }
    }
    for i in 0..longest.min(65536) {
        let Some(shader) = ptr(start + i * 8) else {
            continue;
        };
        let (Some(params), Some(textures)) = (ptr(shader + 32), ptr(shader + 16)) else {
            continue;
        };
        let effect = word(shader) as u32;
        let kind = match effect {
            0xe68a4a98 | 0x348b6795 => 1,
            0x4aa38282 | 0x476ac73a | 0x99ad6fc9 | 0x03b27476 | 0x4d2b05e7 => 2,
            0xbd71bdbf | 0xfa9cc069 | 0x4917c9a9 | 0x886e660c | 0x4dc0ac6a | 0x389206d1 => continue,
            _ => 3,
        };
        let id = ((effect as u64) << 32) | (part << 16) | i as u64;
        for j in 0..page.get(params + 1).copied().unwrap_or(0) as usize {
            let Some(entry) = ptr(textures + j * 8).and_then(|t| ptr(t + 48)) else {
                continue;
            };
            if word(entry + 16) as u32 != 6 {
                continue;
            }
            let map = slots.entry(id).or_insert([kind, 0, 0, 0]);
            let hash = word(entry + 8);
            match (kind, word(params + 8 + j * 8) as u32) {
                (1, 0xc6f46e79) | (2, 0x346394ea) | (3, 0xc8e8c282) => map[1] = hash,
                (2, 0x84c69350) | (1 | 3, 0x1e77bf4c) => map[2] = hash,
                (1, 0x739e3d0d) | (3, 0xc6f46e79) => map[3] = hash,
                _ => {}
            }
        }
    }
}

fn collect(root: &Path) -> io::Result<Slots> {
    let mut files = [
        archive(&root.join("levels.rpf"), 76155065056)?,
        archive(&root.join("data.rpf"), 481544304)?,
    ];
    let mut slots = Slots::new();
    let blocks_re = Regex::new(r"\{(\d+)ULL,(\d+),(\d+)\}").unwrap();
    let parts_re = Regex::new(r"\{(\d+),(\d+),(\d+),(false|true)\}").unwrap();
    let mut page = Vec::new();
    for (text, detail) in [(CATALOG, 0), (DETAIL, 0x8000)] {
        let blocks: Vec<(u64, u64, usize)> = blocks_re
            .captures_iter(text)
            .map(|m| {
                (
                    m[1].parse().unwrap(),
                    m[2].parse().unwrap(),
                    m[3].parse().unwrap(),
                )
            })
            .collect();
        for (index, m) in parts_re.captures_iter(text).enumerate() {
            let first = m[1].parse::<usize>().unwrap();
            let count = m[2].parse::<usize>().unwrap();
            let file = &mut files[usize::from(&m[4] == "true")];
            page.clear();
            for &(offset, packed, size) in blocks.get(first..first + count).ok_or_else(invalid)? {
                file.seek(SeekFrom::Start(offset))?;
                let expected = page.len() + size;
                ZlibDecoder::new(Read::by_ref(file).take(packed))
                    .take(size as u64 + 1)
                    .read_to_end(&mut page)?;
                if page.len() != expected {
                    return Err(invalid());
                }
            }
            collect_page(&page, detail | index as u64, &mut slots);
        }
    }
    Ok(slots)
}

fn lookup(stores: &[ttpf::Ttpf], hash: u64) -> Option<(&ttpf::Ttpf, &ttpf::TtpfTex)> {
    if hash == 0 {
        return None;
    }
    stores.iter().find_map(|s| s.get(hash).map(|t| (s, t)))
}

fn decode(stores: &[ttpf::Ttpf], hash: u64) -> Option<Map> {
    let (s, t) = lookup(stores, hash)?;
    if !(16..=16384).contains(&t.width.max(t.height)) {
        return None;
    }
    let (fmt, levels) = ttpf::decode_bc_mips(s, t, 512)?;
    let (w, h, src) = levels.first()?;
    if *w == 0 || *h == 0 || *w > 512 || *h > 512 {
        return None;
    }
    let bytes = texture::to_rgba(fmt, src, *w, *h).ok()?;
    if bytes.len() != (*w * *h * 4) as usize {
        return None;
    }
    Some((*w, *h, bytes))
}

fn sample(map: &Option<Map>, x: u32, y: u32, w: u32, h: u32, default: [u8; 4]) -> [u8; 4] {
    if let Some((mw, mh, data)) = map {
        let i = ((y * mh / h) * mw + (x * mw / w)) as usize * 4;
        return data[i..i + 4].try_into().unwrap();
    }
    default
}

fn cook(set: &[ttpf::Ttpf], k: Material) -> Option<(u32, u32, Vec<u8>)> {
    let [kind, a, b, c] = k;

    let base = decode(set, a);
    let normal = decode(set, b);
    let extra = if kind == 1 { decode(set, c) } else { None };
    let (w, h, _) = base.as_ref().or(normal.as_ref())?;
    let (w, h) = (*w, *h);
    if !w.is_power_of_two() || !h.is_power_of_two() {
        return None;
    }
    let mut bytes = Vec::with_capacity((w * h * 6) as usize);
    for y in 0..h {
        for x in 0..w {
            let [nx, ny, ..] = sample(&normal, x, y, w, h, [128, 128, 255, 255]);
            let [r, g, b, _] = sample(
                &base,
                x,
                y,
                w,
                h,
                if kind == 1 {
                    [14, 140, 128, 255]
                } else {
                    [128; 4]
                },
            );
            let (cr, cg, cb, gloss) = if kind == 1 {
                // The modular weapon material has no base-colour texture. Bake a neutral
                // finish multiplier and roughness from both specular layers.
                let [edge, wear, d, ..] = sample(&extra, x, y, w, h, [0, 0, 128, 255]);
                let l = (98.
                    + 0.94 * r as f32
                    + 0.155 * edge as f32
                    + 0.12 * wear as f32
                    + 0.19 * (d as f32 - 128.)
                    + 0.17 * (b as f32 - 127.))
                    .clamp(54., 236.) as u8;
                (
                    l,
                    l,
                    l,
                    (77. + 0.7 * r as f32 + 0.37 * (143. - g as f32) + 0.13 * edge as f32)
                        .clamp(20., 198.) as u8,
                )
            } else if kind == 2 {
                let l = ((r as u16 + g as u16) / 2) as u8;
                (l, l, l, 128)
            } else {
                (r, g, b, if base.is_some() { 255 } else { 0 })
            };
            bytes.extend_from_slice(&[cr, cg, cb, gloss, nx, ny]);
        }
    }
    let mut e = ZlibEncoder::new(Vec::new(), Compression::fast());
    e.write_all(&bytes).ok()?;
    Some((w, h, e.finish().ok()?))
}

// Check both index lengths before the decoder allocates its tables. A damaged
// store might still have the expected file size.
fn check_tables(input: &mut (impl Read + Seek)) -> io::Result<()> {
    let mut header = [0; 16];
    input.read_exact(&mut header)?;
    let chunks = u32::from_le_bytes(header[4..8].try_into().unwrap());
    if &header[..4] != b"RDS5" || !(2..=65536).contains(&chunks) {
        return Err(invalid());
    }
    let offset = (16 + 8 * u64::from(chunks)).next_multiple_of(256);
    input.seek(SeekFrom::Start(offset))?;
    input.read_exact(&mut header)?;
    let entries = u32::from_le_bytes(header[8..12].try_into().unwrap());
    if &header[..4] != b"ETPF" || !(1..=16384).contains(&entries) {
        return Err(invalid());
    }
    Ok(())
}

// Keep the same table offsets and stable ordering as the material renderer.
fn build(root: &Path, output: &Path) -> io::Result<()> {
    let slots = collect(root)?;
    let dir = root.join("data/ttdb");
    let mut stores = Vec::new();
    for &(relative, bytes) in STORES {
        let path = dir.join(relative);
        if path.metadata()?.len() != bytes {
            return Err(invalid());
        }
        check_tables(&mut File::open(&path)?)?;
        stores.push(ttpf::Ttpf::open(&path).map_err(|_| invalid())?);
    }
    let mut distinct: BTreeMap<Material, Vec<u64>> = BTreeMap::new();
    for (&slot, &material) in &slots {
        let mut key = material;
        if key[0] == 3 {
            if lookup(&stores, key[1]).is_none() && lookup(&stores, key[3]).is_some() {
                key = [1, key[3], key[2], 0];
            } else {
                key[3] = 0;
            }
        }
        distinct.entry(key).or_default().push(slot);
    }

    let mut file = OpenOptions::new()
        .write(true)
        .create_new(true)
        .open(output)?;
    let mut offset = file.seek(SeekFrom::Start(16 + slots.len() as u64 * 24))?;
    let mut index = BTreeMap::new();
    let mut pages = 0;
    let keys: Vec<_> = distinct.keys().copied().collect();
    for chunk in keys.chunks(8) {
        let batch: Vec<_> = chunk.par_iter().map(|key| cook(&stores, *key)).collect();
        for (&key, maybe_page) in chunk.iter().zip(batch) {
            if let Some((w, h, bytes)) = maybe_page {
                let size = bytes.len() as u32;
                let meta = w | (h << 12) | (key[0] as u32) << 24;
                for &id in &distinct[&key] {
                    index.insert(id, (offset, size, meta));
                }
                file.write_all(&bytes)?;
                offset += size as u64;
                pages += 1;
            }
        }
    }
    if index.len() != EXPECTED_SLOTS || pages != EXPECTED_PAGES {
        return Err(invalid());
    }
    // Publish the header last. This is still a private temp file; only the
    // external builder can commit it to the final name.
    file.seek(SeekFrom::Start(16))?;
    for (id, (at, n, meta)) in index {
        file.write_all(&id.to_le_bytes())?;
        file.write_all(&at.to_le_bytes())?;
        file.write_all(&n.to_le_bytes())?;
        file.write_all(&meta.to_le_bytes())?;
    }
    file.seek(SeekFrom::Start(0))?;
    file.write_all(b"MMAT1021")?;
    file.write_all(&(EXPECTED_SLOTS as u64).to_le_bytes())?;
    file.sync_all()
}

unsafe fn wide_path(ptr: *const u16) -> Option<PathBuf> {
    if ptr.is_null() || !ptr.is_aligned() {
        return None;
    }
    for i in 0..32768 {
        if *ptr.add(i) == 0 {
            if i == 0 {
                return None;
            }
            return Some(PathBuf::from(OsString::from_wide(
                std::slice::from_raw_parts(ptr, i),
            )));
        }
    }
    None
}

/// Create a brand new MMAT1021 file for this install, without touching prior
/// output. Return 0 on success; nonzero means the caller must discard its temp.
///
/// # Safety
/// Both pointers must reference valid, NUL-terminated UTF-16 paths.
#[no_mangle]
pub unsafe extern "C" fn mango_build_materials(
    game_dir: *const u16,
    output_file: *const u16,
) -> i32 {
    std::panic::catch_unwind(|| {
        let (Some(root), Some(output)) = (wide_path(game_dir), wide_path(output_file)) else {
            return 1;
        };
        if output.exists() {
            return 2;
        }
        let Ok(pool) = rayon::ThreadPoolBuilder::new().num_threads(2).build() else {
            return 3;
        };
        if pool.install(|| build(&root, &output)).is_ok() {
            0
        } else {
            4
        }
    })
    .unwrap_or(5)
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn validates_store_table_sizes_before_decode() {
        let mut bytes = [0u8; 272];
        bytes[..4].copy_from_slice(b"RDS5");
        bytes[4] = 10;
        bytes[256..260].copy_from_slice(b"ETPF");
        bytes[264] = 20;
        assert!(check_tables(&mut io::Cursor::new(bytes)).is_ok());
        bytes[267] = 255;
        assert!(check_tables(&mut io::Cursor::new(bytes)).is_err());
        bytes[267] = 0;
        bytes[7] = 255;
        assert!(check_tables(&mut io::Cursor::new(bytes)).is_err());
    }
    #[test]
    fn rejects_empty_or_null_paths() {
        let empty = [0u16];
        unsafe {
            assert_eq!(mango_build_materials(std::ptr::null(), empty.as_ptr()), 1);
            assert_eq!(mango_build_materials(empty.as_ptr(), empty.as_ptr()), 1);
        }
    }
    #[test]
    fn ignores_out_of_bounds_material_references() {
        let mut slots = Slots::new();
        for n in 0..32 {
            let mut page = vec![0xff; 64 + n];
            page[..8].copy_from_slice(&(0x50000000u64 + 56 + n as u64).to_le_bytes());
            page[60 + n..].copy_from_slice(b"atem");
            collect_page(&page, 17, &mut slots);
        }
        assert!(slots.is_empty());
    }
    #[test]
    fn distinguishes_detail_and_catalog_slots() {
        let mut data = [0u8; 160];
        for (offset, ref_pos) in [(0, 8), (24, 48), (40, 64), (48, 80), (128, 136)] {
            data[offset..offset + 8].copy_from_slice(&(0x50000000u64 + ref_pos).to_le_bytes());
        }
        data[8..12].copy_from_slice(&0xe68a4a98u32.to_le_bytes());
        data[12..16].copy_from_slice(b"atem");
        data[65] = 1;
        data[72..76].copy_from_slice(&0x1e77bf4cu32.to_le_bytes());
        data[144] = 25;
        data[152] = 6;
        let mut slots = Slots::new();
        collect_page(&data, 0, &mut slots);
        collect_page(&data, 0x8000, &mut slots);
        assert_eq!(slots.len(), 2);
        assert_eq!(slots[&0xe68a4a9800000000], [1, 0, 25, 0]);
        assert_eq!(slots[&0xe68a4a9880000000], [1, 0, 25, 0]);
    }
}
