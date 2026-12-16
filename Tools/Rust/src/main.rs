use std::{env, fs, path::{Path, Component}, process::ExitCode};

fn safe_relative(path: &Path) -> bool {
    !path.as_os_str().is_empty() && path.components().all(|c| matches!(c, Component::Normal(_)))
}

fn check(root: &Path, relative: &Path) -> bool {
    if !safe_relative(relative) { return false; }
    match (root.canonicalize(), root.join(relative).canonicalize()) {
        (Ok(base), Ok(file)) => file.starts_with(base) && fs::metadata(file).map(|m| m.is_file()).unwrap_or(false),
        _ => false,
    }
}

fn main() -> ExitCode {
    let mut args = env::args_os().skip(1);
    let Some(root) = args.next() else {
        eprintln!("Usage: frayshift-audit <repository-root> <relative-file>...");
        return ExitCode::from(2);
    };
    let files: Vec<_> = args.collect();
    if files.is_empty() { return ExitCode::from(2); }
    let mut ok = true;
    for file in files {
        let found = check(Path::new(&root), Path::new(&file));
        println!("{} {:?}", if found { "OK" } else { "FAIL" }, file);
        ok &= found;
    }
    if ok { ExitCode::SUCCESS } else { ExitCode::from(1) }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn rejects_traversal() {
        assert!(!safe_relative(Path::new("../LICENSE")));
        assert!(!safe_relative(Path::new("")));
    }
    #[test]
    fn checks_existing_and_missing_files() {
        let root = Path::new(env!("CARGO_MANIFEST_DIR"));
        assert!(check(root, Path::new("Cargo.toml")));
        assert!(!check(root, Path::new("missing-file-for-test")));
        assert!(!check(root, Path::new("src")));
    }
}
