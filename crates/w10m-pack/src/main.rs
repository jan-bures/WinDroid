use std::collections::BTreeMap;
use std::fs::File;
use std::io::Write;
use std::path::Path;
use std::process::ExitCode;
use w10m_pack::index::{Codec, Content, Pack};
use w10m_pack::{pack, unpack, Context, Result};

const USAGE: &str = "\
w10m-pack pack DIR FILE [--codec cm|lzma] [--block MB] [--table BITS] [--threads N] [--time SECONDS]
                        [--attributes TSV] [--sample N] [--mix-machines] [--skip PATH,PATH..]
                        [--dump FILE]
    Packs a directory. TSV has lines of a path on drive C:, a tab and Windows' attributes in hex.
w10m-pack unpack FILE DIR [--at OFFSET --size BYTES] [--threads N] [--memory MB] [--update] [--repair] [--progress]
    Unpacks into a new directory. The pack may be a part of the file, as an asset is of an APK.
    Goes on where it was interrupted. --progress writes lines for a program to read.
    --update: a directory with another image becomes this one, and what Windows has made or changed there stays.
    --repair: what Windows has made or changed there goes, and only what is missing is unpacked.
w10m-pack verify FILE DIR [--at OFFSET --size BYTES] [--threads N]
    Compares the files in a directory with the pack's checksums.
w10m-pack info FILE [--at OFFSET --size BYTES] [--files]
w10m-pack dock-files FILE
    Check the expected build 15254 docking file paths in the index only.
w10m-pack shell-assets FILE WIDTHxHEIGHT
    Check indexed ShellChrome filenames only. A match cannot establish UIX compatibility.";

struct Args {
    plain: Vec<String>,
    named: BTreeMap<String, String>,
}

impl Args {
    fn read() -> Result<Args> {
        let mut a = Args { plain: vec![], named: BTreeMap::new() };
        let mut i = std::env::args().skip(1);
        while let Some(x) = i.next() {
            match x.strip_prefix("--") {
                Some(n @ ("update" | "repair" | "progress" | "files" | "mix-machines")) => {
                    a.named.insert(n.into(), String::new());
                }
                Some(n @ ("codec" | "block" | "table" | "threads" | "time" | "attributes" | "sample" | "at" | "size" | "memory" | "dump" | "skip")) => {
                    a.named.insert(n.into(), i.next().ok_or(format!("--{n} needs a value"))?);
                }
                Some(n) => return Err(format!("unknown option --{n}")),
                None => a.plain.push(x),
            }
        }
        Ok(a)
    }
    fn number(&self, name: &str) -> Result<Option<u64>> {
        self.named.get(name).map(|v| v.parse().context(|| format!("--{name} {v}"))).transpose()
    }
    fn has(&self, name: &str) -> bool {
        self.named.contains_key(name)
    }
    fn open(&self, path: &str) -> Result<Pack> {
        Pack::open(File::open(path).context(|| path.into())?, self.number("at")?.unwrap_or(0), self.number("size")?)
    }
}

fn run() -> Result<()> {
    let a = Args::read()?;
    let plain: Vec<&str> = a.plain.iter().map(|s| s.as_str()).collect();
    let threads = a.number("threads")?.unwrap_or(0) as usize;
    match plain[..] {
        ["pack", dir, file] => {
            let mut attributes = BTreeMap::new();
            if let Some(p) = a.named.get("attributes") {
                for l in std::fs::read_to_string(p).context(|| p.clone())?.lines().filter(|l| !l.is_empty()) {
                    let (path, bits) = l.split_once('\t').ok_or(format!("{p}: no tab in {l:?}"))?;
                    attributes.insert(format!("c/{}", path.replace('\\', "/")).to_lowercase(), u32::from_str_radix(bits.trim_start_matches("0x"), 16).context(|| l.into())?);
                }
            }
            let o = pack::Options {
                codec: match a.named.get("codec").map(|s| s.as_str()) {
                    None | Some("cm") => Codec::Cm,
                    Some("lzma") => Codec::Lzma,
                    Some(c) => return Err(format!("unknown codec {c}")),
                },
                block: (a.number("block")?.unwrap_or(48) as usize).clamp(1, 1024) << 20,
                table: a.number("table")?.unwrap_or(26).clamp(18, 30) as u8,
                threads: if threads == 0 { 4 } else { threads },
                time: a.number("time")?.unwrap_or(1506902400), // 2017-10-02, a day after the build
                attributes,
                sample: a.number("sample")?.unwrap_or(1),
                mix_machines: a.has("mix-machines"),
                skip: a.named.get("skip").map_or(vec![], |s| s.split(',').map(Into::into).collect()),
                dump: a.named.get("dump").map(Into::into),
            };
            let t = std::time::Instant::now();
            let r = pack::pack(Path::new(dir), Path::new(file), &o)?;
            println!("{} files, {} bytes; {} different contents, {} bytes, in {} blocks", r.files, r.bytes, r.objects, r.unique, r.blocks);
            println!("{} bytes, {:.2}% of the files, {:.1} s, id {}", r.packed, r.packed as f64 * 100.0 / r.bytes as f64, t.elapsed().as_secs_f64(), r.id);
        }
        ["unpack", file, dir] => {
            let o = unpack::Options { threads, memory: a.number("memory")?.map(|m| m << 20), update: a.has("update"), repair: a.has("repair") };
            let lines = a.has("progress");
            let t = std::time::Instant::now();
            let p = a.open(file)?;
            // Existing diagnostic channel, one cumulative monotonic timestamp per
            // transition. The Android reader keeps these lines in unpack.log.
            let stamp = |stage: &str| {
                writeln!(std::io::stdout(), "d unpack_stage={stage} elapsed_us={}", t.elapsed().as_micros()).is_ok()
            };
            if lines && !stamp("index_ready") {
                return Err("stopped".into());
            }
            let last = std::sync::Mutex::new(None);
            let r = unpack::unpack(&p, Path::new(dir), &o, &|s| {
                if !lines {
                    return true;
                }
                let mut previous = last.lock().unwrap();
                if previous.replace(s.stage) != Some(s.stage) && !stamp(s.stage) {
                    return false;
                }
                // Stops when nobody listens any more: the app has ended.
                writeln!(std::io::stdout(), "p {} {} {} {}", s.done, s.total, s.work.name(), s.stage).is_ok()
            })?;
            if lines && !stamp("complete") {
                return Err("stopped".into());
            }
            let d = if lines { "d " } else { "" };
            r.notes.iter().for_each(|n| println!("{d}{n}"));
            println!("{d}{}: {} files, {} bytes, {} removed, {} blocks, {} threads, {:.1} s", r.work.name(), r.files, r.bytes, r.removed, r.blocks, r.threads, t.elapsed().as_secs_f64());
        }
        ["verify", file, dir] => {
            let n = unpack::verify(&a.open(file)?, Path::new(dir), threads)?;
            println!("{n} files are as they should be");
        }
        ["dock-files", file] => {
            let pack = a.open(file)?;
            let mut missing = 0;
            for name in DOCK_FILES {
                let status = indexed_file(&pack.index.entries, name);
                println!("{status} {name}");
                if status != "indexed" { missing += 1; }
            }
            if missing != 0 {
                return Err(format!("docking file checks failed in this pack index: {missing}"));
            }
            println!("Indexed files only. Registration, display topology and Continuum operation remain unverified.");
        }
        ["shell-assets", file, mode] => {
            let pack = a.open(file)?;
            shell_assets(&pack.index.entries, mode)?;
            println!("Indexed ShellChrome pair found for {mode}. Contents and shell reflow remain unverified.");
        }
        ["info", file] => {
            let p = a.open(file)?;
            println!("id {}, {} entries, {} contents", p.id, p.index.entries.len(), p.index.objects.len());
            for (i, b) in p.index.blocks.iter().enumerate() {
                println!("{i:3} {:?} {:10} -> {:10} {:5} contents", b.codec, b.size, b.packed, b.count);
            }
            if a.has("files") {
                for e in &p.index.entries {
                    // The block, or how many parts a package has.
                    let place = match &e.content {
                        Content::Directory => "directory".into(),
                        Content::Object(i) => p.index.blocks.partition_point(|b| b.first + b.count <= *i).to_string(),
                        Content::Package { parts, .. } => format!("{} parts", parts.len()),
                    };
                    println!("{:08x} {:10} {place:>10} {}", e.crc, e.size, e.path);
                }
            }
        }
        _ => return Err(USAGE.into()),
    }
    Ok(())
}

fn main() -> ExitCode {
    match run() {
        Ok(()) => ExitCode::SUCCESS,
        Err(e) => {
            // The app shows the last line that begins with e.
            println!("e {}", e.replace('\n', " | "));
            eprintln!("{e}");
            ExitCode::FAILURE
        }
    }
}

// Build 15254, dual architecture. The controller path comes from its
// manifest. A shortcut, localized .mui or projection receiver cannot run it.
const DOCK_FILES: [&str; 7] = [
    "c/Windows/DockingController/AppxManifest.xml",
    "c/Windows/DockingController/DockingController.exe",
    "c/Windows/System32/MobileProjectionManager.dll",
    "c/Windows/SysArm32/MobileProjectionManager.dll",
    "c/Windows/System32/DisplayManager.dll",
    "c/Windows/SysArm32/DisplayManager.dll",
    "c/Windows/System32/ShellChromeAPI.dll",
];

fn indexed_file(entries: &[w10m_pack::index::Entry], path: &str) -> &'static str {
    let mut matches = entries.iter().filter(|e| e.path.eq_ignore_ascii_case(path));
    let Some(file) = matches.next() else { return "missing" };
    if matches.next().is_some() { return "ambiguous"; }
    if file.size == 0 || !matches!(file.content, Content::Object(_)) { return "invalid"; }
    "indexed"
}

// Conservative inventory for this fork's dual-architecture image. Do not
// load a DLL, substitute resources, or infer permission to switch modes.
fn shell_assets(entries: &[w10m_pack::index::Entry], mode: &str) -> Result<()> {
    let valid = |s: &str| {
        !s.starts_with('0') && s.bytes().all(|b| b.is_ascii_digit()) &&
            s.parse::<u32>().is_ok_and(|n| (200..=3840).contains(&n))
    };
    if !mode.split_once('x').is_some_and(|(w, h)| valid(w) && valid(h)) {
        return Err("expected WIDTHxHEIGHT with each dimension in 200..3840".into());
    }
    for directory in ["System32", "SysArm32"] {
        let path = format!("c/Windows/{directory}/ShellChromeAssets{mode}.dll");
        if indexed_file(entries, &path) != "indexed" {
            return Err(format!("No unique nonempty {directory} ShellChrome asset for {mode}"));
        }
    }
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;
    use w10m_pack::index::Entry;

    #[test]
    fn docking_requires_the_actual_controller_path() {
        let entry = |path: &str| Entry {
            path: path.to_ascii_lowercase(), content: Content::Object(0), size: 1, crc: 0, attributes: 0,
        };
        let mut entries: Vec<_> = DOCK_FILES.iter().map(|path| entry(path)).collect();
        assert!(DOCK_FILES.iter().all(|path| indexed_file(&entries, path) == "indexed"));
        let exe = "c/Windows/DockingController/DockingController.exe";
        entries.retain(|e| !e.path.eq_ignore_ascii_case(exe));
        entries.push(entry("c/Windows/DockingController/en-US/DockingController.exe.mui"));
        entries.push(entry("c/ProgramData/Microsoft/Windows/Start Menu/Programs/DockingController.lnk"));
        entries.push(entry("c/Windows/MiracastView/MiracastView.dll"));
        entries.push(entry("c/Windows/System32/DockingController.exe"));
        assert_eq!(indexed_file(&entries, exe), "missing");
        entries.push(Entry { content: Content::Directory, ..entry(exe) });
        assert_eq!(indexed_file(&entries, exe), "invalid");
        entries.pop();
        entries.push(Entry { size: 0, ..entry(exe) });
        assert_eq!(indexed_file(&entries, exe), "invalid");
        entries.push(Entry { path: exe.to_owned(), ..entry(exe) });
        assert_eq!(indexed_file(&entries, exe), "ambiguous");
    }

    #[test]
    fn shell_asset_inventory_is_exact_and_does_not_infer_fallbacks() {
        let entry = |dir| Entry {
            path: format!("c/Windows/{dir}/shellchromeassets1440x2560.DLL"),
            content: Content::Object(0), size: 1, crc: 0, attributes: 0,
        };
        let mut entries = vec![entry("System32"), entry("SysArm32.backup")];
        assert!(shell_assets(&entries, "1440x2560").is_err());
        entries[1] = entry("SysArm32");
        assert!(shell_assets(&entries, "1440x2560").is_ok());
        for mode in ["1080x2520", "1968x2184", "01440x2560", "0x0", "1440x2560/..", "2560x1440"] {
            assert!(shell_assets(&entries, mode).is_err());
        }
        entries.push(entry("SYSTEM32"));
        assert!(shell_assets(&entries, "1440x2560").is_err());
        entries.pop();
        entries[0].size = 0;
        assert!(shell_assets(&entries, "1440x2560").is_err());
        entries[0].size = 1;
        entries[0].content = Content::Directory;
        assert!(shell_assets(&entries, "1440x2560").is_err());
    }
}
