use ed25519_dalek::{Signer, SigningKey};
use frayshift_launcher::install::InstallRoot;
use rixe_integrity::{Entry, Manifest, hash_file, manifest_to_json};
use serde_json::json;
use sha2::{Digest, Sha256};
use std::{
    fs::{self, File},
    io::Write,
    path::{Path, PathBuf},
};
use tempfile::TempDir;
use zip::write::SimpleFileOptions;
fn hex(b: &[u8]) -> String {
    b.iter().map(|x| format!("{x:02x}")).collect()
}
struct Fixture {
    desc: Vec<u8>,
    sig: [u8; 64],
    manifest: Vec<u8>,
    zip: PathBuf,
    key: [u8; 32],
}
fn fixture(p: &Path, n: u64, payload: &[u8], extra: Option<&str>) -> Fixture {
    let version = format!("v1.0.{n}");
    let zip = p.join(format!("test{n}.zip"));
    let files = [
        ("fps.exe", payload),
        ("fps/Content/Paks/fps.pak", b"synthetic data".as_slice()),
    ];
    let mut z = zip::ZipWriter::new(File::create(&zip).unwrap());
    let mut entries = Vec::new();
    for (name, data) in files {
        z.start_file(name, SimpleFileOptions::default()).unwrap();
        z.write_all(data).unwrap();
        entries.push(Entry {
            path: name.into(),
            size: data.len() as u64,
            sha256: hex(&Sha256::digest(data)),
        });
    }
    if let Some(name) = extra {
        z.start_file(name, SimpleFileOptions::default()).unwrap();
        z.write_all(b"bad").unwrap();
    }
    z.finish().unwrap();
    let manifest = manifest_to_json(&Manifest {
        version: version.clone(),
        files: entries,
    })
    .into_bytes();
    let (size, hash) = hash_file(&zip).unwrap();
    let desc=serde_json::to_vec(&json!({"format":1,"sequence":n,"version":version,"archive":{"name":"game.zip","bytes":size,"sha256":hash},"manifest":{"name":"manifest.json","bytes":manifest.len(),"sha256":hex(&Sha256::digest(&manifest))}})).unwrap();
    let signing = SigningKey::from_bytes(&[9; 32]); // throwaway fixture, never a production key
    Fixture {
        sig: signing.sign(&desc).to_bytes(),
        key: signing.verifying_key().to_bytes(),
        manifest,
        desc,
        zip,
    }
}
fn install(root: &InstallRoot, f: &Fixture) -> Result<String, String> {
    root.install(&f.desc, &f.sig, &f.key, &f.manifest, &f.zip)
}
fn folders() -> (TempDir, PathBuf, PathBuf) {
    let t = tempfile::tempdir().unwrap();
    let game = t.path().join("game");
    let source = t.path().join("source");
    fs::create_dir(&game).unwrap();
    fs::create_dir(&source).unwrap();
    (t, game, source)
}
#[test]
fn install_update_rollback_preserves_profile() {
    let (_t, game, source) = folders();
    let r = InstallRoot::open(&game).unwrap();
    fs::write(r.profile_dir().join("career.sav"), b"player progress").unwrap();
    let a = fixture(&source, 1, b"version one", None);
    let id1 = install(&r, &a).unwrap();
    assert_eq!(
        fs::read(r.current_verified(&a.key).unwrap().unwrap().join("fps.exe")).unwrap(),
        b"version one"
    );
    let b = fixture(&source, 2, b"version two", None);
    let id2 = install(&r, &b).unwrap();
    assert_ne!(id1, id2);
    assert_eq!(
        fs::read(r.current_verified(&b.key).unwrap().unwrap().join("fps.exe")).unwrap(),
        b"version two"
    );
    r.rollback(&id1, &b.key).unwrap();
    assert_eq!(
        fs::read(r.current_verified(&a.key).unwrap().unwrap().join("fps.exe")).unwrap(),
        b"version one"
    );
    assert!(install(&r, &a).is_err());
    assert_eq!(
        fs::read(r.profile_dir().join("career.sav")).unwrap(),
        b"player progress"
    );
    drop(r);
    let r = InstallRoot::open(&game).unwrap();
    assert_eq!(
        fs::read(r.current_verified(&a.key).unwrap().unwrap().join("fps.exe")).unwrap(),
        b"version one"
    );
}
#[test]
fn invalid_release_keeps_active_and_refuses_extra_entries() {
    let (_t, game, source) = folders();
    let r = InstallRoot::open(&game).unwrap();
    let a = fixture(&source, 1, b"first", None);
    install(&r, &a).unwrap();
    let b = fixture(&source, 2, b"second", Some("Saved/career.sav"));
    assert!(install(&r, &b).is_err());
    let c = fixture(&source, 3, b"third", None);
    fs::write(&c.zip, b"corrupt ZIP").unwrap();
    assert!(install(&r, &c).is_err());
    let d = fixture(&source, 4, b"fourth", None);
    let mut corrupted = d.manifest.clone();
    corrupted.push(b' ');
    assert!(
        r.install(&d.desc, &d.sig, &d.key, &corrupted, &d.zip)
            .is_err()
    );
    assert_eq!(
        fs::read(r.current_verified(&a.key).unwrap().unwrap().join("fps.exe")).unwrap(),
        b"first"
    );
}
#[test]
fn refuses_tampered_install_and_incomplete_activation() {
    let (_t, game, source) = folders();
    let r = InstallRoot::open(&game).unwrap();
    let a = fixture(&source, 1, b"first", None);
    let id = install(&r, &a).unwrap();
    fs::write(
        game.join("activations").join(".activation-abandoned.tmp"),
        b"partial",
    )
    .unwrap();
    let p = r.current_verified(&a.key).unwrap().unwrap();
    fs::write(p.join("fps.exe"), b"corrupted").unwrap();
    assert!(r.current_verified(&a.key).is_err());
    assert!(r.rollback(&id, &a.key).is_err());
}
#[test]
fn concurrent_access_refused() {
    let (_t, game, _source) = folders();
    let _r = InstallRoot::open(&game).unwrap();
    assert!(InstallRoot::open(&game).is_err());
}

#[test]
fn repairs_signed_current_and_retains_profile() {
    let (_t, game, source) = folders();
    let r = InstallRoot::open(&game).unwrap();
    let a = fixture(&source, 1, b"original", None);
    install(&r, &a).unwrap();
    let payload = r.current_verified(&a.key).unwrap().unwrap();
    fs::write(r.profile_dir().join("career.sav"), b"keep").unwrap();
    fs::write(payload.join("fps.exe"), b"corrupted").unwrap();
    assert!(r.current_verified(&a.key).is_err());
    r.repair_current(&a.key, &a.zip).unwrap();
    assert_eq!(fs::read(payload.join("fps.exe")).unwrap(), b"original");
    assert_eq!(
        fs::read(r.profile_dir().join("career.sav")).unwrap(),
        b"keep"
    );
    assert!(r.current_verified(&a.key).is_ok());
}

/// The public feed, answered from memory.
struct Feed {
    fixture: Fixture,
    bytes: Vec<u8>,
}
impl frayshift_launcher::download::Transport for Feed {
    fn get(
        &self,
        url: &str,
        offset: u64,
    ) -> Result<frayshift_launcher::download::Response, String> {
        let full = if url.ends_with("FRAYSHIFT-release.json") {
            self.fixture.desc.clone()
        } else if url.ends_with("FRAYSHIFT-release.sig") {
            self.fixture.sig.to_vec()
        } else if url.ends_with("manifest.json") {
            self.fixture.manifest.clone()
        } else if url.ends_with("game.zip") {
            self.bytes.clone()
        } else {
            return Err("unknown URL".into());
        };
        if offset > full.len() as u64 {
            return Err("invalid test range".into());
        }
        let tail = full[offset as usize..].to_vec();
        Ok(frayshift_launcher::download::Response {
            status: if offset == 0 { 200 } else { 206 },
            length: Some(tail.len() as u64),
            content_range: if offset == 0 {
                None
            } else {
                Some(format!(
                    "bytes {}-{}/{}",
                    offset,
                    full.len() - 1,
                    full.len()
                ))
            },
            body: Box::new(std::io::Cursor::new(tail)),
        })
    }
}
fn feed(fixture: Fixture) -> Feed {
    let bytes = fs::read(&fixture.zip).unwrap();
    Feed { fixture, bytes }
}
#[test]
fn paused_complete_download_keeps_previous_activation_and_resumes() {
    use frayshift_launcher::client;
    use std::sync::atomic::{AtomicBool, Ordering};
    let (_t, game, source) = folders();
    let r = InstallRoot::open(&game).unwrap();
    let a = fixture(&source, 1, b"previous", None);
    let old = install(&r, &a).unwrap();
    fs::write(r.profile_dir().join("career.sav"), b"keep").unwrap();
    let next = feed(fixture(&source, 2, b"next", None));
    let cancel = AtomicBool::new(false);
    let result = client::install_latest(&next, &r, &a.key, &cancel, |label, n, total| {
        if label == "Game" && n == total {
            cancel.store(true, Ordering::Relaxed);
        }
    });
    assert_eq!(result.unwrap_err(), "download paused");
    assert_eq!(r.current_id().unwrap(), Some(old));
    assert_eq!(r.highest_accepted().unwrap(), 1);
    assert_eq!(
        fs::read(r.profile_dir().join("career.sav")).unwrap(),
        b"keep"
    );
    cancel.store(false, Ordering::Relaxed);
    client::install_latest(&next, &r, &a.key, &cancel, |_, _, _| {}).unwrap();
    assert_eq!(r.highest_accepted().unwrap(), 2);
    assert_eq!(
        fs::read(r.profile_dir().join("career.sav")).unwrap(),
        b"keep"
    );
}
#[test]
fn signed_feed_end_to_end_and_same_version_is_noop() {
    use frayshift_launcher::client;
    use std::sync::atomic::AtomicBool;
    let (_t, game, source) = folders();
    let r = InstallRoot::open(&game).unwrap();
    let f = fixture(&source, 1, b"trusted", None);
    let k = f.key;
    let feed = feed(f);
    let cancel = AtomicBool::new(false);
    assert!(
        client::install_latest(&feed, &r, &k, &cancel, |_, _, _| {})
            .unwrap()
            .contains("Installed and verified")
    );
    assert!(
        client::install_latest(&feed, &r, &k, &cancel, |_, _, _| {})
            .unwrap()
            .contains("Already up to date")
    );
    // The same feed, stopped before its activation: finished without downloading again.
    forget_activation(&game, 1);
    fs::rename(game.join("downloads"), source.join("old-downloads")).unwrap();
    fs::create_dir(game.join("downloads")).unwrap();
    assert!(
        client::install_latest(&feed, &r, &k, &cancel, |_, _, _| {})
            .unwrap()
            .contains("Installed and verified")
    );
    assert_eq!(fs::read_dir(game.join("downloads")).unwrap().count(), 0);
    let payload = r.current_verified(&k).unwrap().unwrap();
    assert_eq!(fs::read(payload.join("fps.exe")).unwrap(), b"trusted");
    fs::write(payload.join("fps.exe"), b"broken").unwrap();
    client::repair(&feed, &r, &k, &cancel, |_, _| {}).unwrap();
    assert!(r.current_verified(&k).is_ok());
}

#[test]
fn signed_launcher_update_staged_side_by_side_never_executed() {
    let (_t, game, source) = folders();
    let r = InstallRoot::open(&game).unwrap();
    let f = fixture(&source, 1, b"game", None);
    let binary = source.join("launcher-fixture.exe");
    fs::write(&binary, b"not an executable; fixture").unwrap();
    let (n, h) = hash_file(&binary).unwrap();
    let mut desc: serde_json::Value = serde_json::from_slice(&f.desc).unwrap();
    desc["launcher"] =
        json!({"sequence":2,"asset":{"name":"frayshift-launcher.exe","bytes":n,"sha256":h}});
    let desc = serde_json::to_vec(&desc).unwrap();
    let signer = SigningKey::from_bytes(&[9; 32]);
    let sig = signer.sign(&desc).to_bytes();
    let staged = r
        .prepare_launcher(&desc, &sig, &f.key, 1, &binary)
        .unwrap()
        .unwrap();
    assert!(
        staged.starts_with(game.join("launcher-versions"))
            || staged
                .canonicalize()
                .unwrap()
                .starts_with(game.canonicalize().unwrap().join("launcher-versions"))
    );
    assert_eq!(fs::read(&staged).unwrap(), b"not an executable; fixture");
    assert!(
        r.prepare_launcher(&desc, &sig, &f.key, 2, &binary)
            .unwrap()
            .is_none()
    );
    fs::write(&binary, b"tampered").unwrap();
    assert!(r.prepare_launcher(&desc, &sig, &f.key, 1, &binary).is_err());
    fs::write(&staged, b"altered staged file").unwrap();
    fs::write(&binary, b"not an executable; fixture").unwrap();
    assert!(r.prepare_launcher(&desc, &sig, &f.key, 1, &binary).is_err());
}

#[test]
fn signed_differential_builds_exact_new_version_and_leaves_old_untouched() {
    let (_t, game, source) = folders();
    let root = InstallRoot::open(&game).unwrap();
    let mut state = 1234567u64;
    let old: Vec<u8> = (0..100_000)
        .map(|_| {
            state ^= state << 13;
            state ^= state >> 7;
            state ^= state << 17;
            state as u8
        })
        .collect();
    let mut new = old.clone();
    new[20_000..20_008].copy_from_slice(b"FRAYSHFT");
    let a = fixture(&source, 1, &old, None);
    let old_id = install(&root, &a).unwrap();
    let old_payload = root.current_verified(&a.key).unwrap().unwrap();
    let b = fixture(&source, 2, &new, None);
    let target = source.join("target");
    fs::create_dir_all(target.join("fps/Content/Paks")).unwrap();
    fs::write(target.join("fps.exe"), &new).unwrap();
    fs::write(target.join("fps/Content/Paks/fps.pak"), b"synthetic data").unwrap();
    let patch_dir = source.join("patch");
    let report = rixe_integrity::patch::make(&old_payload, &target, &patch_dir, "v1.0.2").unwrap();
    assert_eq!(report.written.len(), 1);
    assert_eq!(
        fs::read(patch_dir.join("manifest.json")).unwrap(),
        b.manifest
    );
    let patch_zip = source.join("patch.zip");
    let mut zw = zip::ZipWriter::new(File::create(&patch_zip).unwrap());
    for name in ["manifest.json", "files/fps.exe.zst"] {
        zw.start_file(name, SimpleFileOptions::default()).unwrap();
        zw.write_all(&fs::read(patch_dir.join(name)).unwrap())
            .unwrap();
    }
    zw.finish().unwrap();
    let (n, h) = hash_file(&patch_zip).unwrap();
    let (_, base_hash) = hash_file(&a.zip).unwrap();
    assert!(n < hash_file(&b.zip).unwrap().0);
    let mut desc: serde_json::Value = serde_json::from_slice(&b.desc).unwrap();
    desc["patches"] = json!([{"from_sequence":1,"from_archive_sha256":base_hash,"asset":{"name":"patch.zip","bytes":n,"sha256":h}}]);
    let desc = serde_json::to_vec(&desc).unwrap();
    let key = SigningKey::from_bytes(&[9; 32]);
    let sig = key.sign(&desc).to_bytes();
    fs::write(root.profile_dir().join("career.sav"), b"persist").unwrap();
    // Existing unrelated staging artefacts are never swept. A malformed but
    // correctly signed patch fails after creating its own working directory.
    let preserve = game.join("versions/.patch-preexisting-fixture");
    fs::create_dir(&preserve).unwrap();
    fs::write(preserve.join("keep.txt"), b"keep").unwrap();
    let bad_zip = source.join("bad-patch.zip");
    let mut bad = zip::ZipWriter::new(File::create(&bad_zip).unwrap());
    bad.start_file("manifest.json", SimpleFileOptions::default())
        .unwrap();
    bad.write_all(&b.manifest).unwrap();
    bad.start_file("files/unexpected.zst", SimpleFileOptions::default())
        .unwrap();
    bad.write_all(b"unexpected").unwrap();
    bad.finish().unwrap();
    let (bad_size, bad_hash) = hash_file(&bad_zip).unwrap();
    let mut bad_desc: serde_json::Value = serde_json::from_slice(&desc).unwrap();
    bad_desc["patches"][0]["asset"] =
        json!({"name":"bad-patch.zip","bytes":bad_size,"sha256":bad_hash});
    let bad_desc = serde_json::to_vec(&bad_desc).unwrap();
    let bad_sig = key.sign(&bad_desc).to_bytes();
    let failure = root
        .install_patch(&bad_desc, &bad_sig, &b.key, &b.manifest, &bad_zip)
        .unwrap_err();
    assert!(
        failure.contains("unexpected or oversized patch frame"),
        "{failure}"
    );
    let assert_stages = || {
        let stages: Vec<_> = fs::read_dir(game.join("versions"))
            .unwrap()
            .map(|e| e.unwrap().path())
            .filter(|p| {
                p.file_name()
                    .unwrap()
                    .to_string_lossy()
                    .starts_with(".patch-")
            })
            .collect();
        assert_eq!(stages, vec![preserve.clone()]);
        assert_eq!(fs::read(preserve.join("keep.txt")).unwrap(), b"keep");
        assert_eq!(
            fs::read(root.profile_dir().join("career.sav")).unwrap(),
            b"persist"
        );
    };
    assert_stages();
    assert_eq!(root.current_verified(&a.key).unwrap().unwrap(), old_payload);
    let id2 = root
        .install_patch(&desc, &sig, &b.key, &b.manifest, &patch_zip)
        .unwrap();
    assert_ne!(old_id, id2);
    assert_stages();
    // The same differential update can finish after a stop before activation.
    forget_activation(&game, 2);
    assert_eq!(root.highest_accepted().unwrap(), 1);
    assert_eq!(
        root.install_patch(&desc, &sig, &b.key, &b.manifest, &patch_zip)
            .unwrap(),
        id2
    );
    assert_stages();
    assert_eq!(
        fs::read(
            root.current_verified(&b.key)
                .unwrap()
                .unwrap()
                .join("fps.exe")
        )
        .unwrap(),
        new
    );
    assert_eq!(fs::read(old_payload.join("fps.exe")).unwrap(), old);
    assert_eq!(
        fs::read(root.profile_dir().join("career.sav")).unwrap(),
        b"persist"
    );
    root.rollback(&old_id, &a.key).unwrap();
    assert_eq!(
        fs::read(
            root.current_verified(&a.key)
                .unwrap()
                .unwrap()
                .join("fps.exe")
        )
        .unwrap(),
        old
    );
}

#[test]
fn launcher_replay_rejected_after_newer_signed_candidate() {
    let (_t, game, source) = folders();
    let r = InstallRoot::open(&game).unwrap();
    let f = fixture(&source, 1, b"game", None);
    let binary = source.join("candidate.exe");
    fs::write(&binary, b"fixture candidate").unwrap();
    let (n, h) = hash_file(&binary).unwrap();
    let signer = SigningKey::from_bytes(&[9; 32]);
    let signed = |seq| {
        let mut desc: serde_json::Value = serde_json::from_slice(&f.desc).unwrap();
        desc["launcher"] =
            json!({"sequence":seq,"asset":{"name":"frayshift-launcher.exe","bytes":n,"sha256":h}});
        let desc = serde_json::to_vec(&desc).unwrap();
        let sig = signer.sign(&desc).to_bytes();
        (desc, sig)
    };
    let (a, sig_a) = signed(2);
    r.prepare_launcher(&a, &sig_a, &f.key, 1, &binary).unwrap();
    let (b, sig_b) = signed(3);
    r.prepare_launcher(&b, &sig_b, &f.key, 2, &binary).unwrap();
    assert_eq!(r.highest_launcher_sequence(&f.key).unwrap(), 3);
    assert!(r.prepare_launcher(&a, &sig_a, &f.key, 1, &binary).is_err());
}

/// The signed inventory asks for more room than any disk has: nothing may be
/// downloaded or staged, and the installed version must stay active.
/// Free space is only measured on Windows, the only system of the launcher.
#[cfg(windows)]
#[test]
fn refuses_before_downloading_when_the_disk_is_too_small() {
    use frayshift_launcher::{
        client,
        download::{Response, Transport},
    };
    use std::{cell::RefCell, io::Cursor, sync::atomic::AtomicBool};
    struct Feed {
        desc: Vec<u8>,
        sig: Vec<u8>,
        manifest: Vec<u8>,
        asked: RefCell<Vec<String>>,
    }
    impl Transport for Feed {
        fn get(&self, url: &str, _: u64) -> Result<Response, String> {
            let name = url.rsplit('/').next().unwrap().to_string();
            self.asked.borrow_mut().push(name.clone());
            let bytes = match name.as_str() {
                "FRAYSHIFT-release.json" => self.desc.clone(),
                "FRAYSHIFT-release.sig" => self.sig.clone(),
                "manifest.json" => self.manifest.clone(),
                _ => return Err("payload requested".into()),
            };
            Ok(Response {
                status: 200,
                length: Some(bytes.len() as u64),
                content_range: None,
                body: Box::new(Cursor::new(bytes)),
            })
        }
    }
    let (_t, game, source) = folders();
    let root = InstallRoot::open(&game).unwrap();
    let a = fixture(&source, 1, b"first", None);
    install(&root, &a).unwrap();
    let (base_size, base_hash) = hash_file(&a.zip).unwrap();
    let manifest = manifest_to_json(&Manifest {
        version: "v1.0.2".into(),
        files: vec![Entry {
            path: "fps.exe".into(),
            size: 1 << 60,
            sha256: "0".repeat(64),
        }],
    })
    .into_bytes();
    let desc = serde_json::to_vec(&json!({
        "format":1,"sequence":2,"version":"v1.0.2",
        "archive":{"name":"game.zip","bytes":base_size,"sha256":"1".repeat(64)},
        "manifest":{"name":"manifest.json","bytes":manifest.len(),"sha256":hex(&Sha256::digest(&manifest))},
        "patches":[{"from_sequence":1,"from_archive_sha256":base_hash,
            "asset":{"name":"patch.zip","bytes":10,"sha256":"2".repeat(64)}}]
    }))
    .unwrap();
    let sig = SigningKey::from_bytes(&[9; 32]).sign(&desc).to_bytes();
    let feed = Feed {
        desc,
        sig: sig.to_vec(),
        manifest,
        asked: RefCell::default(),
    };
    let before = fs::read_dir(game.join("versions")).unwrap().count();
    let failure =
        client::install_latest(&feed, &root, &a.key, &AtomicBool::new(false), |_, _, _| {})
            .unwrap_err();
    assert!(failure.contains("Not enough free disk space"), "{failure}");
    assert_eq!(
        *feed.asked.borrow(),
        [
            "FRAYSHIFT-release.json",
            "FRAYSHIFT-release.sig",
            "manifest.json"
        ]
    );
    assert_eq!(fs::read_dir(game.join("versions")).unwrap().count(), before);
    assert!(root.current_verified(&a.key).unwrap().is_some());
    assert_eq!(root.highest_accepted().unwrap(), 1);
}

/// Undo only the activation record, as if the process had stopped between the
/// rename of the verified folder and the write of its activation.
fn forget_activation(game: &Path, generation: u64) {
    fs::remove_file(game.join("activations").join(format!("{generation}.json"))).unwrap();
}
fn hidden(game: &Path, prefix: &str) -> usize {
    fs::read_dir(game.join("versions"))
        .unwrap()
        .filter(|e| {
            e.as_ref()
                .unwrap()
                .file_name()
                .to_string_lossy()
                .starts_with(prefix)
        })
        .count()
}
#[test]
fn update_interrupted_before_activation_can_be_finished() {
    let (_t, game, source) = folders();
    let r = InstallRoot::open(&game).unwrap();
    let a = fixture(&source, 1, b"one", None);
    install(&r, &a).unwrap();
    let b = fixture(&source, 2, b"two", None);
    let id = install(&r, &b).unwrap();
    forget_activation(&game, 2);
    assert_eq!(r.highest_accepted().unwrap(), 1);
    assert_eq!(install(&r, &b).unwrap(), id);
    let payload = r.current_verified(&b.key).unwrap().unwrap();
    assert_eq!(fs::read(payload.join("fps.exe")).unwrap(), b"two");
    // An active version is still never installed twice.
    assert!(install(&r, &b).is_err());
}
#[test]
fn damaged_folder_without_activation_is_set_aside_not_activated() {
    let (_t, game, source) = folders();
    let r = InstallRoot::open(&game).unwrap();
    let a = fixture(&source, 1, b"first install", None);
    let id = install(&r, &a).unwrap();
    forget_activation(&game, 1);
    let exe = game.join("versions").join(&id).join("payload/fps.exe");
    fs::write(&exe, b"damaged").unwrap();
    assert_eq!(install(&r, &a).unwrap(), id);
    assert_eq!(fs::read(&exe).unwrap(), b"first install");
    assert!(r.current_verified(&a.key).unwrap().is_some());
    // Nothing is deleted: the damaged folder keeps its content under another name.
    assert_eq!(hidden(&game, ".damaged-"), 1);
}
#[cfg(windows)]
#[test]
fn folder_in_use_is_left_in_place_until_it_can_be_read() {
    use std::os::windows::fs::OpenOptionsExt;
    let (_t, game, source) = folders();
    let r = InstallRoot::open(&game).unwrap();
    let a = fixture(&source, 1, b"in use", None);
    let id = install(&r, &a).unwrap();
    forget_activation(&game, 1);
    let folder = game.join("versions").join(&id);
    // Another program (an antivirus, for example) holds one file without sharing it.
    let held = fs::OpenOptions::new()
        .read(true)
        .share_mode(0)
        .open(folder.join("payload/fps.exe"))
        .unwrap();
    assert!(install(&r, &a).is_err());
    assert!(folder.is_dir());
    assert_eq!(hidden(&game, ".damaged-"), 0);
    assert_eq!(r.current_id().unwrap(), None);
    drop(held);
    assert_eq!(install(&r, &a).unwrap(), id);
    assert_eq!(hidden(&game, ".damaged-"), 0);
}
#[test]
fn repair_leaves_no_full_copy_behind() {
    let (_t, game, source) = folders();
    let r = InstallRoot::open(&game).unwrap();
    let a = fixture(&source, 1, b"original", None);
    install(&r, &a).unwrap();
    let exe = r.current_verified(&a.key).unwrap().unwrap().join("fps.exe");
    for _ in 0..2 {
        fs::write(&exe, b"damaged").unwrap();
        r.repair_current(&a.key, &a.zip).unwrap();
    }
    assert_eq!(fs::read(&exe).unwrap(), b"original");
    assert_eq!(hidden(&game, ".repair-"), 0);
    // The damaged files stay available in the backup folder.
    assert!(fs::read_dir(game.join("repair-backups")).unwrap().count() > 0);
}
#[test]
fn repair_restores_damaged_signed_metadata() {
    use frayshift_launcher::client;
    use std::sync::atomic::AtomicBool;
    let (_t, game, source) = folders();
    let r = InstallRoot::open(&game).unwrap();
    let f = fixture(&source, 1, b"only version", None);
    let k = f.key;
    let id = install(&r, &f).unwrap();
    fs::write(r.profile_dir().join("career.sav"), b"player progress").unwrap();
    let folder = game.join("versions").join(&id);
    let feed = feed(f);
    let cancel = AtomicBool::new(false);
    for name in ["release.json", "release.sig", "manifest.json"] {
        fs::write(folder.join(name), b"damaged").unwrap();
        assert!(r.current_verified(&k).is_err());
        client::repair(&feed, &r, &k, &cancel, |_, _| {}).unwrap();
        fs::remove_file(folder.join(name)).unwrap();
        client::repair(&feed, &r, &k, &cancel, |_, _| {}).unwrap();
    }
    // Even when the whole version folder is lost.
    fs::rename(&folder, source.join("lost")).unwrap();
    client::repair(&feed, &r, &k, &cancel, |_, _| {}).unwrap();
    let payload = r.current_verified(&k).unwrap().unwrap();
    assert_eq!(fs::read(payload.join("fps.exe")).unwrap(), b"only version");
    assert_eq!(
        fs::read(r.profile_dir().join("career.sav")).unwrap(),
        b"player progress"
    );
    // Only the version and its three signed files: no temporary file is left.
    assert_eq!(fs::read_dir(&folder).unwrap().count(), 4);
}
#[test]
fn repair_never_restores_metadata_of_another_release() {
    use frayshift_launcher::client;
    use std::sync::atomic::AtomicBool;
    let (_t, game, source) = folders();
    let r = InstallRoot::open(&game).unwrap();
    let a = fixture(&source, 1, b"one", None);
    let id = install(&r, &a).unwrap();
    let release = game.join("versions").join(&id).join("release.json");
    fs::write(&release, b"damaged").unwrap();
    let cancel = AtomicBool::new(false);
    // Wrong signature, then a correctly signed but different release.
    let mut forged = fixture(&source, 1, b"one", None);
    forged.sig[0] ^= 1;
    assert!(client::repair(&feed(forged), &r, &a.key, &cancel, |_, _| {}).is_err());
    let newer = feed(fixture(&source, 2, b"two", None));
    let error = client::repair(&newer, &r, &a.key, &cancel, |_, _| {}).unwrap_err();
    assert!(error.contains("not the published one"), "{error}");
    // Refused before anything of the other release is written.
    assert_eq!(hidden(&game, "2-"), 0);
    assert_eq!(fs::read(&release).unwrap(), b"damaged");
    assert_eq!(r.current_id().unwrap(), Some(id));
    // The newer release still installs normally over the damaged one.
    client::install_latest(&newer, &r, &a.key, &cancel, |_, _, _| {}).unwrap();
    let payload = r.current_verified(&a.key).unwrap().unwrap();
    assert_eq!(fs::read(payload.join("fps.exe")).unwrap(), b"two");
}
/// After a rollback the update button changes nothing, so the message must not send there.
#[test]
fn repair_after_a_rollback_names_the_way_out() {
    use frayshift_launcher::client;
    use std::sync::atomic::AtomicBool;
    let (_t, game, source) = folders();
    let r = InstallRoot::open(&game).unwrap();
    let a = fixture(&source, 1, b"one", None);
    let b = fixture(&source, 2, b"two", None);
    let k = a.key;
    let first = install(&r, &a).unwrap();
    let second = install(&r, &b).unwrap();
    r.rollback_previous(&k).unwrap();
    assert_eq!(r.current_id().unwrap(), Some(first.clone()));
    fs::write(
        game.join("versions").join(&first).join("release.json"),
        b"damaged",
    )
    .unwrap();
    let feed = feed(b);
    let cancel = AtomicBool::new(false);
    let error = client::repair(&feed, &r, &k, &cancel, |_, _| {}).unwrap_err();
    assert!(error.contains("Restore previous"), "{error}");
    assert!(client::install_latest(&feed, &r, &k, &cancel, |_, _, _| {}).is_err());
    assert_eq!(r.current_id().unwrap(), Some(first));
    r.rollback_previous(&k).unwrap();
    assert_eq!(r.current_id().unwrap(), Some(second));
    let payload = r.current_verified(&k).unwrap().unwrap();
    assert_eq!(fs::read(payload.join("fps.exe")).unwrap(), b"two");
}
#[test]
fn repair_names_the_unlisted_files_that_block_verification() {
    let (_t, game, source) = folders();
    let r = InstallRoot::open(&game).unwrap();
    let a = fixture(&source, 1, b"original", None);
    let id = install(&r, &a).unwrap();
    let payload = r.current_verified(&a.key).unwrap().unwrap();
    let extra = payload.join("desktop.ini");
    fs::write(&extra, b"added by another program").unwrap();
    // The whole text: the window has room for about two lines of it.
    let folder = Path::new("versions").join(&id).join("payload");
    assert_eq!(
        r.repair_current(&a.key, &a.zip).unwrap_err(),
        format!(
            "repair incomplete. Not part of the game, move out: desktop.ini. Folder: {}",
            folder.display()
        )
    );
    // Many files: three names, then how many others.
    for n in 1..=4 {
        fs::write(payload.join(format!("extra{n}.txt")), b"added").unwrap();
    }
    let error = r.repair_current(&a.key, &a.zip).unwrap_err();
    assert!(error.contains(" (+2). Folder: "), "{error}");
    // Reported, never removed.
    assert!(extra.is_file());
}
/// Both causes are named when a damaged game file could not be replaced either.
#[cfg(windows)]
#[test]
fn repair_names_unlisted_files_and_remaining_damage() {
    use std::os::windows::fs::OpenOptionsExt;
    let (_t, game, source) = folders();
    let r = InstallRoot::open(&game).unwrap();
    let a = fixture(&source, 1, b"original", None);
    install(&r, &a).unwrap();
    let payload = r.current_verified(&a.key).unwrap().unwrap();
    fs::write(payload.join("desktop.ini"), b"added by another program").unwrap();
    let exe = payload.join("fps.exe");
    fs::write(&exe, b"damaged!").unwrap();
    // Another program reads the file and refuses its replacement (FILE_SHARE_READ only).
    let held = fs::OpenOptions::new()
        .read(true)
        .share_mode(1)
        .open(&exe)
        .unwrap();
    let error = r.repair_current(&a.key, &a.zip).unwrap_err();
    assert!(error.contains("desktop.ini"), "{error}");
    assert!(error.contains("damaged files remain"), "{error}");
    drop(held);
}

/// The signed feed plus a differential asset whose first transfer is cut short.
struct FlakyPatch {
    feed: Feed,
    requests: std::cell::RefCell<Vec<(String, u64)>>,
}
impl frayshift_launcher::download::Transport for FlakyPatch {
    fn get(
        &self,
        url: &str,
        offset: u64,
    ) -> Result<frayshift_launcher::download::Response, String> {
        let name = url.rsplit('/').next().unwrap().to_string();
        self.requests.borrow_mut().push((name.clone(), offset));
        if name != "patch.zip" {
            return self.feed.get(url, offset);
        }
        let first = offset == 0;
        let body: &[u8] = if first { b"0123" } else { b"456789" };
        Ok(frayshift_launcher::download::Response {
            status: if first { 200 } else { 206 },
            length: None,
            content_range: (!first).then(|| "bytes 4-9/10".into()),
            body: Box::new(std::io::Cursor::new(body.to_vec())),
        })
    }
}
#[test]
fn interrupted_patch_resumes_instead_of_downloading_the_full_game() {
    use frayshift_launcher::client;
    use std::sync::atomic::AtomicBool;
    let (_t, game, source) = folders();
    let r = InstallRoot::open(&game).unwrap();
    let a = fixture(&source, 1, b"previous", None);
    let old = install(&r, &a).unwrap();
    let mut b = fixture(&source, 2, b"next", None);
    let (_, base) = hash_file(&a.zip).unwrap();
    let mut desc: serde_json::Value = serde_json::from_slice(&b.desc).unwrap();
    desc["patches"] = json!([{"from_sequence":1,"from_archive_sha256":base,
        "asset":{"name":"patch.zip","bytes":10,"sha256":hex(&Sha256::digest(b"0123456789"))}}]);
    b.desc = serde_json::to_vec(&desc).unwrap();
    b.sig = SigningKey::from_bytes(&[9; 32]).sign(&b.desc).to_bytes();
    let net = FlakyPatch {
        feed: feed(b),
        requests: Default::default(),
    };
    let cancel = AtomicBool::new(false);
    let run = || client::install_latest(&net, &r, &a.key, &cancel, |_, _, _| {});
    let full_requested = || net.requests.borrow().iter().any(|(n, _)| n == "game.zip");

    assert_eq!(run().unwrap_err(), "download interrupted; resume available");
    assert!(!full_requested());
    assert_eq!(r.current_id().unwrap(), Some(old));

    // Resumed at byte 4. The completed asset is not a usable patch here, so the
    // existing full-ZIP fallback must still apply.
    run().unwrap();
    assert!(net.requests.borrow().contains(&("patch.zip".into(), 4)));
    assert!(full_requested());
    assert_eq!(r.highest_accepted().unwrap(), 2);
}
