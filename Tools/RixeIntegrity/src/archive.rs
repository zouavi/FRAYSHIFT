//! Check the contents of a release ZIP against a manifest, without extracting it.
//!
//! `Tools/release/check_windows_zip.py` checks the paths and the layout; this reads and
//! hashes every file inside. Nothing is written.

use super::{Entry, Manifest, Report, hex, is_private, is_safe_rel, key};
use rayon::prelude::*;
use sha2::{Digest, Sha256};
use std::collections::BTreeMap;
use std::fs::File;
use std::io::{BufReader, Read};
use std::path::Path;
use zip::ZipArchive;

fn open(path: &Path) -> Result<ZipArchive<BufReader<File>>, String> {
    let file = File::open(path).map_err(|e| format!("cannot read {}: {e}", path.display()))?;
    ZipArchive::new(BufReader::with_capacity(1 << 20, file))
        .map_err(|e| format!("{} is not a readable ZIP: {e}", path.display()))
}

enum Outcome {
    Ok,
    Size,
    Hash,
    Unreadable,
}

fn check(archive: &mut ZipArchive<BufReader<File>>, index: usize, entry: &Entry) -> Outcome {
    let Ok(file) = archive.by_index(index) else {
        return Outcome::Unreadable;
    };
    if file.size() != entry.size {
        return Outcome::Size;
    }
    // One byte more than announced is enough to see a file that is too long.
    let mut file = file.take(entry.size + 1);
    let mut hasher = Sha256::new();
    let mut buf = vec![0u8; 1 << 20];
    let mut size = 0u64;
    loop {
        match file.read(&mut buf) {
            Ok(0) => break,
            Ok(n) => {
                hasher.update(&buf[..n]);
                size += n as u64;
            }
            Err(_) => return Outcome::Unreadable,
        }
    }
    if size != entry.size {
        Outcome::Size
    } else if hex(&hasher.finalize()) != entry.sha256 {
        Outcome::Hash
    } else {
        Outcome::Ok
    }
}

/// Compare the files inside the ZIP `path` with `manifest`. Read-only.
pub fn verify_zip(path: &Path, manifest: &Manifest) -> Result<Report, String> {
    let mut archive = open(path)?;
    let mut r = Report {
        checked: manifest.files.len(),
        ..Report::default()
    };
    let mut inside: BTreeMap<String, (usize, String)> = BTreeMap::new();
    for i in 0..archive.len() {
        let file = archive
            .by_index_raw(i)
            .map_err(|e| format!("entry {i}: {e}"))?;
        // The packaging script of Windows writes `\` between folders.
        let Ok(name) = file.name().map(|n| n.replace('\\', "/")) else {
            r.unknown
                .push(String::from_utf8_lossy(file.name_raw()).into_owned());
            continue;
        };
        if file.is_dir() {
            continue;
        }
        if file.is_symlink() {
            r.symlinks.push(name);
            continue;
        }
        if is_private(&name) {
            r.private.push(name.clone());
        }
        // An unsafe name, or the same name twice for Windows, matches no manifest entry.
        if !is_safe_rel(&name) || inside.contains_key(&key(&name)) {
            r.unknown.push(name);
            continue;
        }
        inside.insert(key(&name), (i, name));
    }
    let mut listed: Vec<(&Entry, usize)> = Vec::new();
    for e in &manifest.files {
        match inside.remove(&key(&e.path)) {
            Some((i, _)) => listed.push((e, i)),
            None => r.missing.push(e.path.clone()),
        }
    }
    r.unknown.extend(inside.into_values().map(|(_, name)| name));
    // Largest first, so that one big container does not start last and alone.
    listed.sort_by_key(|(e, _)| std::cmp::Reverse(e.size));
    let outcomes: Vec<(&Entry, Outcome)> = listed
        .par_iter()
        .with_max_len(1)
        .map_init(
            || open(path),
            |archive, (e, i)| match archive {
                Ok(a) => (*e, check(a, *i, e)),
                Err(_) => (*e, Outcome::Unreadable),
            },
        )
        .collect();
    for (e, o) in outcomes {
        match o {
            Outcome::Ok => r.ok += 1,
            Outcome::Size => r.size_mismatch.push(e.path.clone()),
            Outcome::Hash => r.hash_mismatch.push(e.path.clone()),
            Outcome::Unreadable => r.unreadable.push(e.path.clone()),
        }
    }
    for list in [
        &mut r.size_mismatch,
        &mut r.hash_mismatch,
        &mut r.unreadable,
    ] {
        list.sort();
    }
    for list in [&mut r.unknown, &mut r.private, &mut r.symlinks] {
        list.sort();
    }
    Ok(r)
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::build_manifest;
    use std::fs;
    use std::io::Write;
    use std::path::PathBuf;
    use tempfile::TempDir;
    use zip::write::SimpleFileOptions;

    const FILES: &[(&str, &[u8])] = &[("fps.exe", b"program"), ("Paks/a.ucas", b"container")];

    fn setup(zipped: &[(&str, &[u8])]) -> (TempDir, PathBuf, Manifest) {
        let d = TempDir::new().unwrap();
        for (rel, data) in FILES {
            let p = d.path().join("release").join(rel);
            fs::create_dir_all(p.parent().unwrap()).unwrap();
            fs::write(p, data).unwrap();
        }
        let manifest = build_manifest(&d.path().join("release"), "1").unwrap();
        let path = d.path().join("release.zip");
        let mut z = zip::ZipWriter::new(File::create(&path).unwrap());
        for (rel, data) in zipped {
            z.start_file(*rel, SimpleFileOptions::default()).unwrap();
            z.write_all(data).unwrap();
        }
        z.finish().unwrap();
        (d, path, manifest)
    }

    #[test]
    fn a_complete_zip_is_clean() {
        let (_d, zip, m) = setup(FILES);
        let r = verify_zip(&zip, &m).unwrap();
        assert!(r.is_clean(), "{r:?}");
        assert_eq!(r.ok, 2);
    }

    #[test]
    fn windows_separators_are_accepted_but_stay_checked() {
        let (_d, zip, m) = setup(&[
            ("fps.exe", b"program"),
            ("Paks\\a.ucas", b"container"),
            ("..\\escape.txt", b"x"),
        ]);
        let r = verify_zip(&zip, &m).unwrap();
        assert_eq!(
            (r.ok, r.unknown.as_slice()),
            (2, &["../escape.txt".to_string()][..])
        );
    }

    #[test]
    fn wrong_contents_are_reported() {
        let (_d, zip, m) = setup(&[
            ("fps.exe", b"PROGRAM"),
            ("Paks/a.ucas", b"short"),
            ("Saved/player.sav", b"mine"),
            ("../escape.txt", b"x"),
        ]);
        let r = verify_zip(&zip, &m).unwrap();
        assert_eq!(r.hash_mismatch, ["fps.exe"]);
        assert_eq!(r.size_mismatch, ["Paks/a.ucas"]);
        assert_eq!(r.private, ["Saved/player.sav"]);
        assert_eq!(r.unknown, ["../escape.txt", "Saved/player.sav"]);
    }

    #[test]
    fn a_missing_file_and_a_case_duplicate_are_reported() {
        let (_d, zip, m) = setup(&[("fps.exe", b"program"), ("FPS.exe", b"other")]);
        let r = verify_zip(&zip, &m).unwrap();
        assert_eq!(r.missing, ["Paks/a.ucas"]);
        assert_eq!(r.unknown, ["FPS.exe"]);
        assert_eq!(r.ok, 1);
    }

    #[test]
    fn damaged_archive_data_is_reported() {
        let (_d, zip, m) = setup(FILES);
        let mut bytes = fs::read(&zip).unwrap();
        let at = 30 + "fps.exe".len(); // first data byte after the first local header
        bytes[at] ^= 0xFF;
        bytes[at + 1] ^= 0xFF;
        fs::write(&zip, bytes).unwrap();
        let r = verify_zip(&zip, &m).unwrap();
        assert_eq!(r.ok, 1, "{r:?}");
        assert_eq!(r.anomalies(), 1);
    }

    #[test]
    fn something_else_than_a_zip_is_an_error() {
        let (d, _zip, m) = setup(FILES);
        assert!(verify_zip(&d.path().join("release/fps.exe"), &m).is_err());
    }
}
