//! Verify a detached Ed25519 signature over the exact release descriptor bytes.
//! No key is fetched from the release URL. Production must embed an independently
//! established owner public key; the only keys here are injected by tests.
use ed25519_dalek::{Signature, VerifyingKey};
use serde_json::Value;
use sha2::{Digest, Sha256};

const MAX_DESCRIPTOR: usize = 32 * 1024;
const MAX_MANIFEST: u64 = 16 * 1024 * 1024;
const MAX_ARCHIVE: u64 = 64 * 1024 * 1024 * 1024;

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Asset {
    pub name: String,
    pub bytes: u64,
    pub sha256: String,
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct LauncherUpdate {
    pub sequence: u64,
    pub asset: Asset,
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Differential {
    pub from_sequence: u64,
    pub from_archive_sha256: String,
    pub asset: Asset,
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Release {
    pub sequence: u64,
    pub version: String,
    pub archive: Asset,
    pub manifest: Asset,
    pub launcher: Option<LauncherUpdate>,
    pub patches: Vec<Differential>,
}

fn token(s: &str, max: usize) -> bool {
    !s.is_empty()
        && s.len() <= max
        && !s.starts_with('.')
        && !s.ends_with('.')
        && !s.contains("..")
        && s.bytes()
            .all(|b| b.is_ascii_alphanumeric() || b".-_".contains(&b))
}

fn asset(v: &Value, suffix: &str, limit: u64) -> Result<Asset, String> {
    let o = v.as_object().ok_or("asset must be an object")?;
    if o.len() != 3 {
        return Err("unexpected asset fields".into());
    }
    let name = o
        .get("name")
        .and_then(Value::as_str)
        .ok_or("missing asset name")?;
    let bytes = o
        .get("bytes")
        .and_then(Value::as_u64)
        .ok_or("missing asset length")?;
    let hash = o
        .get("sha256")
        .and_then(Value::as_str)
        .ok_or("missing asset hash")?;
    if !token(name, 128)
        || !name.ends_with(suffix)
        || !rixe_integrity::is_safe_rel(name)
        || bytes == 0
        || bytes > limit
        || hash.len() != 64
        || !hash
            .bytes()
            .all(|b| b.is_ascii_digit() || (b'a'..=b'f').contains(&b))
    {
        return Err("invalid asset metadata".into());
    }
    Ok(Asset {
        name: name.into(),
        bytes,
        sha256: hash.into(),
    })
}

/// `min_sequence` comes from the previously authenticated local release state,
/// not the remote server. Never silently accept a downgrade.
pub fn verify_release(
    bytes: &[u8],
    signature: &[u8],
    public_key: &[u8; 32],
    min_sequence: u64,
) -> Result<Release, String> {
    if bytes.is_empty() || bytes.len() > MAX_DESCRIPTOR || signature.len() != 64 {
        return Err("invalid signed descriptor size".into());
    }
    let key = VerifyingKey::from_bytes(public_key).map_err(|_| "invalid trusted public key")?;
    let sig = Signature::from_slice(signature).map_err(|_| "invalid signature encoding")?;
    key.verify_strict(bytes, &sig)
        .map_err(|_| "release signature verification failed")?;
    let v: Value = serde_json::from_slice(bytes).map_err(|_| "invalid signed JSON")?;
    let o = v.as_object().ok_or("descriptor must be an object")?;
    if o.keys().any(|k| {
        !matches!(
            k.as_str(),
            "format" | "sequence" | "version" | "archive" | "manifest" | "launcher" | "patches"
        )
    }) || o.get("format").and_then(Value::as_u64) != Some(1)
    {
        return Err("unsupported release descriptor".into());
    }
    let sequence = o
        .get("sequence")
        .and_then(Value::as_u64)
        .ok_or("missing sequence")?;
    let version = o
        .get("version")
        .and_then(Value::as_str)
        .ok_or("missing version")?;
    if sequence == 0 || sequence < min_sequence || !token(version, 64) {
        return Err("invalid or older release".into());
    }
    let archive = asset(
        o.get("archive").ok_or("missing archive")?,
        ".zip",
        MAX_ARCHIVE,
    )?;
    let manifest = asset(
        o.get("manifest").ok_or("missing manifest")?,
        ".json",
        MAX_MANIFEST,
    )?;
    let launcher = o
        .get("launcher")
        .map(|v| {
            let item = v.as_object().ok_or("invalid launcher update")?;
            if item.len() != 2 {
                return Err("invalid launcher update fields".to_string());
            }
            let sequence = item
                .get("sequence")
                .and_then(Value::as_u64)
                .filter(|n| *n > 0)
                .ok_or("invalid launcher sequence")?;
            let asset = asset(
                item.get("asset").ok_or("missing launcher asset")?,
                ".exe",
                32 * 1024 * 1024,
            )?;
            Ok(LauncherUpdate { sequence, asset })
        })
        .transpose()?;
    let mut patches = Vec::new();
    if let Some(value) = o.get("patches") {
        let values = value.as_array().ok_or("invalid patch list")?;
        if values.len() > 8 {
            return Err("too many patch choices".into());
        }
        for value in values {
            let record = value.as_object().ok_or("invalid patch record")?;
            if record.len() != 3 {
                return Err("invalid patch fields".into());
            }
            let from_sequence = record
                .get("from_sequence")
                .and_then(Value::as_u64)
                .filter(|n| *n > 0 && *n < sequence)
                .ok_or("invalid patch base sequence")?;
            let from_archive_sha256 = record
                .get("from_archive_sha256")
                .and_then(Value::as_str)
                .ok_or("missing patch base hash")?;
            if from_archive_sha256.len() != 64
                || !from_archive_sha256
                    .bytes()
                    .all(|b| b.is_ascii_digit() || (b'a'..=b'f').contains(&b))
            {
                return Err("invalid patch base hash".into());
            }
            let asset = asset(
                record.get("asset").ok_or("missing patch asset")?,
                ".zip",
                MAX_ARCHIVE,
            )?;
            if asset.bytes >= archive.bytes
                || patches
                    .iter()
                    .any(|p: &Differential| p.from_sequence == from_sequence)
            {
                return Err("patch is not smaller or base is repeated".into());
            }
            patches.push(Differential {
                from_sequence,
                from_archive_sha256: from_archive_sha256.into(),
                asset,
            });
        }
    }
    Ok(Release {
        sequence,
        version: version.into(),
        archive,
        manifest,
        launcher,
        patches,
    })
}

impl Asset {
    pub fn matches_bytes(&self, bytes: &[u8]) -> bool {
        bytes.len() as u64 == self.bytes && hex(&Sha256::digest(bytes)) == self.sha256
    }
}

impl Release {
    /// URLs are constructed, never supplied by remote JSON. Redirect policy is enforced
    /// by the downloader, independently of this function.
    pub fn release_url(&self, asset: &Asset) -> String {
        format!(
            "https://github.com/zouavi/FRAYSHIFT/releases/download/{}/{}",
            self.version, asset.name
        )
    }
}

pub(crate) fn hex(bytes: &[u8]) -> String {
    bytes.iter().map(|b| format!("{b:02x}")).collect()
}

#[cfg(test)]
mod tests {
    use super::*;
    use ed25519_dalek::{Signer, SigningKey};
    use serde_json::json;
    fn descriptor(seq: u64) -> Value {
        json!({"format":1,"sequence":seq,"version":"v1.0.0-test.1", "archive":{"name":"frayshift.zip","bytes":4,"sha256":hex(&Sha256::digest(b"test"))}, "manifest":{"name":"manifest.json","bytes":2,"sha256":hex(&Sha256::digest(b"{}"))}})
    }
    fn check(v: &Value, floor: u64) -> Result<Release, String> {
        let bytes = serde_json::to_vec(v).unwrap();
        let key = SigningKey::from_bytes(&[7; 32]); // deterministic fixture ONLY
        verify_release(
            &bytes,
            &key.sign(&bytes).to_bytes(),
            &key.verifying_key().to_bytes(),
            floor,
        )
    }
    #[test]
    fn trusted_signed_descriptor() {
        let r = check(&descriptor(2), 1).unwrap();
        assert!(r.archive.matches_bytes(b"test"));
        assert!(!r.archive.matches_bytes(b"evil"));
        assert_eq!(
            r.release_url(&r.archive),
            "https://github.com/zouavi/FRAYSHIFT/releases/download/v1.0.0-test.1/frayshift.zip"
        );
    }
    #[test]
    fn rejects_rollback() {
        assert!(check(&descriptor(1), 2).is_err());
    }
    #[test]
    fn rejects_path_and_url_injection() {
        for name in [
            "../evil.zip",
            "C:evil.zip",
            "CON.zip",
            "https://evil.zip",
            "foo%2fbar.zip",
            "foo\\bar.zip",
        ] {
            let mut v = descriptor(2);
            v["archive"]["name"] = json!(name);
            assert!(check(&v, 0).is_err(), "{name}");
        }
        let mut v = descriptor(2);
        v["version"] = json!("../evil");
        assert!(check(&v, 0).is_err());
    }
    #[test]
    fn rejects_mutation_and_wrong_key() {
        let key = SigningKey::from_bytes(&[7; 32]);
        let wrong = SigningKey::from_bytes(&[8; 32]);
        let mut bytes = serde_json::to_vec(&descriptor(1)).unwrap();
        let sig = key.sign(&bytes).to_bytes();
        assert!(verify_release(&bytes, &sig, &wrong.verifying_key().to_bytes(), 0).is_err());
        bytes.push(b' ');
        assert!(verify_release(&bytes, &sig, &key.verifying_key().to_bytes(), 0).is_err());
    }
    #[test]
    fn rejects_invalid_metadata() {
        let mut v = descriptor(1);
        v["manifest"]["bytes"] = json!(MAX_MANIFEST + 1);
        assert!(check(&v, 0).is_err());
        let mut v = descriptor(1);
        v["archive"]["sha256"] = json!("x");
        assert!(check(&v, 0).is_err());
        let mut v = descriptor(1);
        v["unknown"] = json!(true);
        assert!(check(&v, 0).is_err());
    }
}
