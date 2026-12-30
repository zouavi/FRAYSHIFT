//! Offline publisher helper. Never execute against a real owner key without the
//! owner's signing authorization. Accept exactly a 32-byte raw Ed25519 seed file
//! held outside the repository. No secret output, no network, no key generation.
use ed25519_dalek::{Signer, SigningKey};
use frayshift_launcher::release::verify_release;
use std::{
    fs::{self, OpenOptions},
    io::{Read, Write},
    path::Path,
};
fn run() -> Result<(), String> {
    let args: Vec<_> = std::env::args_os().skip(1).collect();
    if args.len() != 3 {
        return Err("usage: sign_descriptor RELEASE.json OWNER_KEY_FILE OUTPUT.sig".into());
    }
    let descriptor = Path::new(&args[0]);
    let key_path = Path::new(&args[1]);
    let output = Path::new(&args[2]);
    let repo = Path::new(env!("CARGO_MANIFEST_DIR"))
        .ancestors()
        .nth(2)
        .ok_or("cannot locate repository")?
        .canonicalize()
        .map_err(|_| "cannot locate repository")?;
    let key_location = key_path
        .canonicalize()
        .map_err(|_| "cannot open owner key")?;
    if key_location.starts_with(repo) {
        return Err("owner key must be stored outside the repository".into());
    }
    let mut seed = zeroize::Zeroizing::new([0u8; 32]);
    let mut k = fs::File::open(key_location).map_err(|_| "cannot open owner key")?;
    k.read_exact(&mut *seed)
        .map_err(|_| "invalid owner key size")?;
    let mut excess = [0u8; 1];
    if k.read(&mut excess).map_err(|_| "cannot read owner key")? != 0 {
        return Err("invalid owner key size".into());
    }
    let key = SigningKey::from_bytes(&seed);

    let mut bytes = Vec::new();
    fs::File::open(descriptor)
        .map_err(|_| "cannot open descriptor")?
        .take(32769)
        .read_to_end(&mut bytes)
        .map_err(|_| "cannot read descriptor")?;
    let sig = key.sign(&bytes).to_bytes();
    verify_release(&bytes, &sig, &key.verifying_key().to_bytes(), 0)?;
    let mut f = OpenOptions::new()
        .create_new(true)
        .write(true)
        .open(output)
        .map_err(|_| "cannot create signature (must not already exist)")?;
    f.write_all(&sig)
        .and_then(|_| f.sync_all())
        .map_err(|_| "cannot write signature")?;
    println!("Descriptor signed; keep the private key offline.");
    Ok(())
}
fn main() {
    if let Err(e) = run() {
        eprintln!("{e}");
        std::process::exit(1);
    }
}
