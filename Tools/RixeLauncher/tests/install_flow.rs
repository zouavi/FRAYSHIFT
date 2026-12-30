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

#[test]
fn signed_feed_end_to_end_and_same_version_is_noop() {
    use frayshift_launcher::{
        client,
        download::{Response, Transport},
    };
    use std::{io::Cursor, sync::atomic::AtomicBool};
    struct Feed {
        fixture: Fixture,
        bytes: Vec<u8>,
    }
    impl Transport for Feed {
        fn get(&self, url: &str, offset: u64) -> Result<Response, String> {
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
            Ok(Response {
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
                body: Box::new(Cursor::new(tail)),
            })
        }
    }
    let (_t, game, source) = folders();
    let r = InstallRoot::open(&game).unwrap();
    let f = fixture(&source, 1, b"trusted", None);
    let k = f.key;
    let bytes = fs::read(&f.zip).unwrap();
    let feed = Feed { fixture: f, bytes };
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
    let id2 = root
        .install_patch(&desc, &sig, &b.key, &b.manifest, &patch_zip)
        .unwrap();
    assert_ne!(old_id, id2);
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
