//! Offline publisher preflight. Public key only; no signing, installation,
//! network, extraction, publication, or executable launch. Use a disposable
//! staging directory containing precisely the descriptor, signature and assets.
use ed25519_dalek::VerifyingKey;
use frayshift_launcher::release::{Asset, Release, verify_release};
use rixe_integrity::{archive::verify_zip, is_private, is_safe_rel, parse_manifest};
use sha2::{Digest, Sha256};
use std::{
    collections::BTreeSet,
    fs::{self, File, Metadata, OpenOptions},
    io::Read,
    path::{Path, PathBuf},
    time::SystemTime,
};

const DESCRIPTOR: &str = "FRAYSHIFT-release.json";
const SIGNATURE: &str = "FRAYSHIFT-release.sig";
const DESCRIPTOR_LIMIT: u64 = 32 * 1024;
const PAYLOAD_LIMIT: u64 = 128 * 1024 * 1024 * 1024;
type R<T> = Result<T, String>;

fn ordinary(path: &Path, directory: bool) -> R<Metadata> {
    let meta = fs::symlink_metadata(path).map_err(|_| "release path unavailable")?;
    if meta.file_type().is_symlink()
        || (directory && !meta.is_dir())
        || (!directory && !meta.is_file())
    {
        return Err("non-ordinary release file or directory refused".into());
    }
    #[cfg(windows)]
    {
        use std::os::windows::fs::MetadataExt;
        if meta.file_attributes() & 0x400 != 0 {
            return Err("release reparse point refused".into());
        }
    }
    Ok(meta)
}

// Keep the assets opened until the complete preflight ends. On Windows,
// share READ only so a normal writer/replacer cannot change the contents
// between our signed SHA check and the independent archive inventory check.
struct LockedFile {
    path: PathBuf,
    file: File,
    size: u64,
    modified: SystemTime,
}
impl LockedFile {
    fn open(path: &Path) -> R<Self> {
        let meta = ordinary(path, false)?;
        let mut options = OpenOptions::new();
        options.read(true);
        #[cfg(windows)]
        {
            use std::os::windows::fs::OpenOptionsExt;
            options.share_mode(1); // FILE_SHARE_READ, not WRITE or DELETE
        }
        let file = options.open(path).map_err(|_| "cannot read release file")?;
        let locked = Self {
            path: path.into(),
            file,
            size: meta.len(),
            modified: meta
                .modified()
                .map_err(|_| "release metadata unavailable")?,
        };
        locked.unchanged()?;
        Ok(locked)
    }

    fn unchanged(&self) -> R<()> {
        let path = ordinary(&self.path, false)?;
        let open = self
            .file
            .metadata()
            .map_err(|_| "release metadata unavailable")?;
        for meta in [path, open] {
            if meta.len() != self.size
                || meta
                    .modified()
                    .map_err(|_| "release metadata unavailable")?
                    != self.modified
            {
                return Err("release file changed during preflight".into());
            }
        }
        Ok(())
    }

    fn read_small(&mut self, max: u64) -> R<Vec<u8>> {
        if self.size == 0 || self.size > max {
            return Err("invalid release metadata size".into());
        }
        let mut bytes = Vec::new();
        (&mut self.file)
            .take(max + 1)
            .read_to_end(&mut bytes)
            .map_err(|_| "cannot read release metadata")?;
        if bytes.len() as u64 != self.size {
            return Err("release metadata length changed".into());
        }
        self.unchanged()?;
        Ok(bytes)
    }
}

fn public_key(raw: &str) -> R<[u8; 32]> {
    if raw.len() != 64 || !raw.bytes().all(|b| b.is_ascii_hexdigit()) {
        return Err("expected an independently trusted 64-hex-character PUBLIC key".into());
    }
    let mut key = [0; 32];
    for (i, pair) in raw.as_bytes().as_chunks::<2>().0.iter().enumerate() {
        key[i] = u8::from_str_radix(
            std::str::from_utf8(pair).map_err(|_| "invalid public key")?,
            16,
        )
        .map_err(|_| "invalid public key")?;
    }
    let pin = VerifyingKey::from_bytes(&key).map_err(|_| "invalid public key")?;
    if pin.is_weak() {
        return Err("weak public key refused".into());
    }
    Ok(key)
}

fn hex(bytes: &[u8]) -> String {
    bytes.iter().map(|b| format!("{b:02x}")).collect()
}

fn open_asset(folder: &Path, asset: &Asset) -> R<LockedFile> {
    let file = LockedFile::open(&folder.join(&asset.name))?;
    if file.size != asset.bytes {
        return Err("local asset size differs from signed descriptor".into());
    }
    Ok(file)
}

fn hash_asset(folder: &Path, asset: &Asset) -> R<LockedFile> {
    let mut file = open_asset(folder, asset)?;
    let mut digest = Sha256::new();
    let mut buffer = vec![0u8; 64 * 1024];
    let mut count = 0u64;
    loop {
        let n = file
            .file
            .read(&mut buffer)
            .map_err(|_| "cannot read asset")?;
        if n == 0 {
            break;
        }
        count += n as u64;
        if count > asset.bytes {
            return Err("local asset size differs from signed descriptor".into());
        }
        digest.update(&buffer[..n]);
    }
    if count != asset.bytes || hex(&digest.finalize()) != asset.sha256 {
        return Err("local asset SHA-256 differs from signed descriptor".into());
    }
    file.unchanged()?;
    Ok(file)
}

fn asset_set(release: &Release) -> R<BTreeSet<String>> {
    let mut names = BTreeSet::from([
        DESCRIPTOR.to_ascii_lowercase(),
        SIGNATURE.to_ascii_lowercase(),
    ]);
    let assets = [&release.archive, &release.manifest]
        .into_iter()
        .chain(release.launcher.iter().map(|item| &item.asset))
        .chain(release.patches.iter().map(|item| &item.asset));
    for asset in assets {
        // GitHub/Windows assets may not alias each other or the signed metadata.
        if !names.insert(asset.name.to_ascii_lowercase()) {
            return Err("colliding signed asset names".into());
        }
    }
    Ok(names)
}

fn exact_stage(folder: &Path, expected: &BTreeSet<String>) -> R<()> {
    let mut names = BTreeSet::new();
    for entry in fs::read_dir(folder).map_err(|_| "cannot read release staging directory")? {
        let entry = entry.map_err(|_| "cannot read release staging directory")?;
        ordinary(&entry.path(), false)?;
        let name = entry.file_name();
        let name = name
            .to_str()
            .ok_or("non-UTF8 staging filename refused")?
            .to_ascii_lowercase();
        if !names.insert(name) {
            return Err("colliding staging filenames".into());
        }
    }
    if &names != expected {
        return Err("staging directory has missing or unsigned extra files".into());
    }
    Ok(())
}

#[derive(Debug)]
struct Verified {
    sequence: u64,
    version: String,
    assets: usize,
    files: usize,
}

fn preflight(
    folder: &Path,
    trusted: &[u8; 32],
    expected_tag: &str,
    expected_sequence: u64,
) -> R<Verified> {
    ordinary(folder, true)?;
    if expected_sequence == 0 {
        return Err("expected release sequence must be positive".into());
    }
    let pin = VerifyingKey::from_bytes(trusted).map_err(|_| "invalid trusted public key")?;
    if pin.is_weak() {
        return Err("weak public key refused".into());
    }
    let mut descriptor_file = LockedFile::open(&folder.join(DESCRIPTOR))?;
    let mut signature_file = LockedFile::open(&folder.join(SIGNATURE))?;
    let descriptor = descriptor_file.read_small(DESCRIPTOR_LIMIT)?;
    let signature = signature_file.read_small(64)?;
    let release = verify_release(&descriptor, &signature, trusted, expected_sequence)?;
    if release.sequence != expected_sequence || release.version != expected_tag {
        return Err("signed descriptor differs from the intended release tag or sequence".into());
    }
    let names = asset_set(&release)?;
    exact_stage(folder, &names)?;
    let mut locks = vec![descriptor_file, signature_file];

    let mut manifest_file = open_asset(folder, &release.manifest)?;
    let bytes = manifest_file.read_small(release.manifest.bytes)?;
    if !release.manifest.matches_bytes(&bytes) {
        return Err("manifest SHA-256 differs from signed descriptor".into());
    }
    let manifest =
        parse_manifest(std::str::from_utf8(&bytes).map_err(|_| "invalid manifest encoding")?)
            .map_err(|_| "invalid integrity manifest")?;
    let total = manifest
        .files
        .iter()
        .try_fold(0u64, |sum, item| sum.checked_add(item.size))
        .ok_or("manifest sizes overflow")?;
    if manifest.version != release.version
        || manifest.files.is_empty()
        || manifest.files.len() > 100_000
        || total > PAYLOAD_LIMIT
        || manifest
            .files
            .iter()
            .any(|item| is_private(&item.path) || !is_safe_rel(&item.path))
    {
        return Err("manifest version or inventory differs from launcher requirements".into());
    }
    locks.push(manifest_file);
    let archive_file = hash_asset(folder, &release.archive)?;
    let archive_path = archive_file.path.clone();
    locks.push(archive_file);
    if let Some(update) = &release.launcher {
        locks.push(hash_asset(folder, &update.asset)?);
    }
    for patch in &release.patches {
        locks.push(hash_asset(folder, &patch.asset)?);
    }
    // Same extraction-free inventory check used by the installer. This is
    // a maintainer command, not part of launcher startup or idle use.
    let report =
        verify_zip(&archive_path, &manifest).map_err(|_| "cannot verify archive inventory")?;
    if !report.is_clean() || report.ok != manifest.files.len() {
        return Err("archive inventory does not match signed manifest".into());
    }
    exact_stage(folder, &names)?;
    for file in &locks {
        file.unchanged()?;
    }
    Ok(Verified {
        sequence: release.sequence,
        version: release.version,
        assets: names.len() - 2,
        files: manifest.files.len(),
    })
}

fn run() -> R<()> {
    let args: Vec<_> = std::env::args_os().skip(1).collect();
    if args.len() != 4 {
        return Err("usage: verify_descriptor RELEASE_STAGE TRUSTED_PUBLIC_KEY_HEX EXPECTED_TAG EXPECTED_SEQUENCE".into());
    }
    let key = public_key(args[1].to_str().ok_or("invalid public key encoding")?)?;
    let tag = args[2].to_str().ok_or("invalid expected tag")?;
    let sequence = args[3]
        .to_str()
        .ok_or("invalid expected sequence")?
        .parse()
        .map_err(|_| "invalid expected sequence")?;
    let result = preflight(Path::new(&args[0]), &key, tag, sequence)?;
    println!(
        "OFFLINE VERIFIED: {} sequence {}; {} signed assets ({} game files).",
        result.version, result.sequence, result.assets, result.files
    );
    println!(
        "NOT PROVEN: production key ownership/rotation, Authenticode, patch reconstruction, legal clearance, live service, installation/startup, or publication authorization."
    );
    Ok(())
}

fn main() {
    if let Err(e) = run() {
        eprintln!("REFUSED: {e}");
        std::process::exit(1);
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use ed25519_dalek::{Signer, SigningKey};
    use serde_json::{Value, json};
    use std::io::Write;
    use tempfile::TempDir;
    use zip::write::SimpleFileOptions;

    struct Fixture {
        _temp: TempDir,
        stage: PathBuf,
        key: SigningKey,
        descriptor: Value,
    }
    impl Fixture {
        fn new() -> Self {
            let temp = TempDir::new().unwrap();
            let stage = temp.path().join("release");
            fs::create_dir(&stage).unwrap();
            let mut writer = zip::ZipWriter::new(File::create(stage.join("game.zip")).unwrap());
            writer
                .start_file("fps.exe", SimpleFileOptions::default())
                .unwrap();
            writer.write_all(b"fixture game").unwrap();
            writer.finish().unwrap();
            let manifest = json!({"format":1,"version":"v1.0.0-test.2","files":[{"path":"fps.exe","size":12,"sha256":hex(&Sha256::digest(b"fixture game"))}]});
            fs::write(
                stage.join("manifest.json"),
                serde_json::to_vec(&manifest).unwrap(),
            )
            .unwrap();
            let descriptor = json!({"format":1,"sequence":2,"version":"v1.0.0-test.2",
                "archive":Self::asset(&stage,"game.zip"),"manifest":Self::asset(&stage,"manifest.json")});
            let fixture = Self {
                _temp: temp,
                stage,
                key: SigningKey::from_bytes(&[7; 32]),
                descriptor,
            };
            fixture.sign_fixture();
            fixture
        }
        fn asset(stage: &Path, name: &str) -> Value {
            let bytes = fs::read(stage.join(name)).unwrap();
            json!({"name":name,"bytes":bytes.len(),"sha256":hex(&Sha256::digest(&bytes))})
        }
        fn sign_fixture(&self) {
            // Fixed deterministic fixture key only, held in memory; no seed file.
            let bytes = serde_json::to_vec(&self.descriptor).unwrap();
            fs::write(self.stage.join(DESCRIPTOR), &bytes).unwrap();
            fs::write(self.stage.join(SIGNATURE), self.key.sign(&bytes).to_bytes()).unwrap();
        }
        fn verify(&self) -> R<Verified> {
            preflight(
                &self.stage,
                &self.key.verifying_key().to_bytes(),
                "v1.0.0-test.2",
                2,
            )
        }
    }

    #[test]
    fn independent_public_key_and_exact_release() {
        let f = Fixture::new();
        let key = public_key(&hex(&f.key.verifying_key().to_bytes())).unwrap();
        let result = preflight(&f.stage, &key, "v1.0.0-test.2", 2).unwrap();
        assert_eq!((result.sequence, result.assets, result.files), (2, 2, 1));
    }

    #[test]
    fn wrong_signature_key_tag_or_sequence_refused() {
        let f = Fixture::new();
        let wrong = SigningKey::from_bytes(&[8; 32]).verifying_key().to_bytes();
        assert!(preflight(&f.stage, &wrong, "v1.0.0-test.2", 2).is_err());
        assert!(
            preflight(
                &f.stage,
                &f.key.verifying_key().to_bytes(),
                "v1.0.0-test.3",
                2
            )
            .is_err()
        );
        for seq in [0, 1, 3] {
            assert!(
                preflight(
                    &f.stage,
                    &f.key.verifying_key().to_bytes(),
                    "v1.0.0-test.2",
                    seq
                )
                .is_err()
            );
        }
        fs::write(f.stage.join(SIGNATURE), [0u8; 64]).unwrap();
        assert!(f.verify().is_err());
        assert!(public_key("a1").is_err());
        assert!(public_key(&"00".repeat(32)).is_err());
    }

    #[test]
    fn descriptor_changed_without_resigning_refused() {
        let f = Fixture::new();
        let mut data = fs::read(f.stage.join(DESCRIPTOR)).unwrap();
        data.push(b' ');
        fs::write(f.stage.join(DESCRIPTOR), data).unwrap();
        assert!(f.verify().is_err());
    }

    #[test]
    fn missing_extra_or_changed_asset_refused() {
        let f = Fixture::new();
        fs::write(f.stage.join("other.exe"), b"not signed").unwrap();
        assert!(f.verify().is_err());
        fs::remove_file(f.stage.join("other.exe")).unwrap();
        let path = f.stage.join("game.zip");
        let mut bytes = fs::read(&path).unwrap();
        bytes[0] ^= 1;
        fs::write(&path, bytes).unwrap();
        assert!(f.verify().is_err());
        fs::remove_file(path).unwrap();
        assert!(f.verify().is_err());
    }

    #[test]
    fn signed_manifest_of_wrong_version_or_payload_refused() {
        let mut f = Fixture::new();
        let path = f.stage.join("manifest.json");
        let original: Value = serde_json::from_slice(&fs::read(&path).unwrap()).unwrap();
        let mut changed = original.clone();
        changed["version"] = json!("v1.0.0-test.1");
        fs::write(&path, serde_json::to_vec(&changed).unwrap()).unwrap();
        f.descriptor["manifest"] = Fixture::asset(&f.stage, "manifest.json");
        f.sign_fixture();
        assert!(f.verify().is_err());
        changed = original;
        changed["files"][0]["sha256"] = json!("0".repeat(64));
        fs::write(&path, serde_json::to_vec(&changed).unwrap()).unwrap();
        f.descriptor["manifest"] = Fixture::asset(&f.stage, "manifest.json");
        f.sign_fixture();
        assert!(f.verify().is_err());
    }

    #[test]
    fn optional_asset_bytes_and_collision_refused() {
        let mut f = Fixture::new();
        fs::write(f.stage.join("patch.zip"), b"x").unwrap();
        fs::write(f.stage.join("launcher.exe"), b"fixture launcher").unwrap();
        f.descriptor["patches"] = json!([{"from_sequence":1,"from_archive_sha256":"a".repeat(64),"asset":Fixture::asset(&f.stage,"patch.zip")}]);
        f.descriptor["launcher"] =
            json!({"sequence":1,"asset":Fixture::asset(&f.stage,"launcher.exe")});
        f.sign_fixture();
        assert_eq!(f.verify().unwrap().assets, 4); // no reconstruction claim
        fs::write(f.stage.join("launcher.exe"), b"Fixture launcher").unwrap();
        assert!(f.verify().is_err());
        fs::write(f.stage.join("launcher.exe"), b"fixture launcher").unwrap();
        fs::write(f.stage.join("patch.zip"), b"y").unwrap();
        assert!(f.verify().is_err());
        fs::write(f.stage.join("patch.zip"), b"x").unwrap();
        f.descriptor["patches"][0]["asset"]["name"] = json!("GAME.zip");
        f.sign_fixture();
        assert_eq!(f.verify().unwrap_err(), "colliding signed asset names");
    }
}
