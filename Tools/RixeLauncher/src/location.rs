//! The user's install location is a small local setting, not a game/profile file.
use std::os::windows::ffi::{OsStrExt, OsStringExt};
use std::{
    fs::{self, OpenOptions},
    io::{Read, Write},
    os::windows::fs::MetadataExt,
    path::{Component, Path, PathBuf, Prefix},
};
use windows_sys::Win32::{
    Foundation::HWND,
    Storage::FileSystem::{MOVEFILE_REPLACE_EXISTING, MOVEFILE_WRITE_THROUGH, MoveFileExW},
    System::Com::{COINIT_APARTMENTTHREADED, CoInitializeEx, CoTaskMemFree, CoUninitialize},
    UI::Shell::{
        BIF_NEWDIALOGSTYLE, BIF_RETURNONLYFSDIRS, BROWSEINFOW, SHBrowseForFolderW,
        SHGetPathFromIDListW,
    },
};
fn wide(s: &std::ffi::OsStr) -> Vec<u16> {
    s.encode_wide().chain(Some(0)).collect()
}
fn localapp() -> Result<PathBuf, String> {
    std::env::var_os("LOCALAPPDATA")
        .map(PathBuf::from)
        .filter(|p| is_local_absolute(p))
        .ok_or("Local application directory unavailable".into())
}
fn error(e: impl std::fmt::Display) -> String {
    e.to_string()
}
fn ordinary_dir(path: &Path) -> Result<(), String> {
    let m = fs::symlink_metadata(path).map_err(error)?;
    if !m.is_dir() || m.file_type().is_symlink() || m.file_attributes() & 0x400 != 0 {
        return Err("Install folder must not be a junction or symbolic link".into());
    }
    Ok(())
}
fn is_local_absolute(path: &Path) -> bool {
    matches!(path.components().next(),Some(Component::Prefix(p)) if matches!(p.kind(),Prefix::Disk(_)|Prefix::VerbatimDisk(_)))
        && path.is_absolute()
}
fn validate_parent(path: &Path) -> Result<(), String> {
    if !is_local_absolute(path) {
        return Err("Choose an absolute folder on a local disk".into());
    }
    for p in path.ancestors() {
        if !p.as_os_str().is_empty() {
            ordinary_dir(p)?;
        }
    }
    Ok(())
}
fn settings_dir() -> Result<PathBuf, String> {
    Ok(localapp()?.join("FRAYSHIFT-Launcher-Settings"))
}
pub fn configured_path() -> Result<PathBuf, String> {
    if let Some(value) = std::env::var_os("FRAYSHIFT_INSTALL_ROOT") {
        let p = PathBuf::from(value);
        if !is_local_absolute(&p) {
            return Err("Install directory must be absolute".into());
        }
        return Ok(p);
    }
    read_path_in(&settings_dir()?, localapp()?.join("FRAYSHIFT-Launcher"))
}
fn read_path_in(folder: &Path, fallback: PathBuf) -> Result<PathBuf, String> {
    // Only a genuinely absent setting permits the default. Do not mask I/O errors
    // or follow a reparse point instead of the saved choice.
    match fs::symlink_metadata(folder) {
        Ok(_) => validate_parent(folder)?,
        Err(e) if e.kind() == std::io::ErrorKind::NotFound => return Ok(fallback),
        Err(e) => return Err(error(e)),
    }
    let file = folder.join("install-root.txt");
    match fs::symlink_metadata(&file) {
        Ok(m) => {
            if !m.is_file()
                || m.file_type().is_symlink()
                || m.file_attributes() & 0x400 != 0
                || m.len() > 4096
            {
                return Err("Invalid install location setting".into());
            }
            let mut b = String::new();
            fs::File::open(file)
                .map_err(error)?
                .take(4097)
                .read_to_string(&mut b)
                .map_err(error)?;
            if b.len() > 4096 {
                return Err("Install location too long".into());
            }
            let p = PathBuf::from(b);
            if !is_local_absolute(&p) {
                return Err("Saved install directory is invalid".into());
            }
            Ok(p)
        }
        Err(e) if e.kind() == std::io::ErrorKind::NotFound => Ok(fallback),
        Err(e) => Err(error(e)),
    }
}
pub fn create_root() -> Result<PathBuf, String> {
    let root = configured_path()?;
    if root.exists() {
        validate_parent(&root)?;
    } else {
        validate_parent(root.parent().ok_or("Invalid install directory")?)?;
        fs::create_dir(&root).map_err(error)?;
    }
    Ok(root)
}
/// Ask before replacing an explicit saved choice, an existing install folder,
/// or a location that cannot be inspected safely.
pub fn leaving_needs_confirmation() -> bool {
    match (configured_path(), settings_dir()) {
        (Ok(current), Ok(settings)) => {
            saved_location_might_exist(&settings) || needs_confirmation(&current)
        }
        _ => true,
    }
}
fn saved_location_might_exist(folder: &Path) -> bool {
    !matches!(fs::symlink_metadata(folder.join("install-root.txt")),
        Err(e) if e.kind() == std::io::ErrorKind::NotFound)
}
fn needs_confirmation(current: &Path) -> bool {
    if !is_local_absolute(current) || !current.parent().is_some_and(|p| validate_parent(p).is_ok())
    {
        return true;
    }
    // Existing folders may contain data even without an activation record.
    !matches!(fs::symlink_metadata(current),
        Err(e) if e.kind() == std::io::ErrorKind::NotFound)
}
// Lightweight UI hint, not a verification: the worker still verifies the
// signed installation and rollback target before taking any action.
fn activation_hint(path: &Path) -> (bool, bool) {
    if validate_parent(path).is_err() || ordinary_dir(&path.join("activations")).is_err() {
        return (false, false);
    }
    let count = fs::read_dir(path.join("activations")).map_or(0, |rd| {
        rd.filter_map(Result::ok)
            .filter(|e| {
                e.path().extension().is_some_and(|x| x == "json")
                    && e.file_type().is_ok_and(|t| t.is_file())
            })
            .take(2)
            .count()
    });
    (count > 0, count > 1)
}
pub fn installation_hint() -> (bool, bool) {
    configured_path().map_or((false, false), |p| activation_hint(&p))
}
pub fn choose_folder(hwnd: HWND, title: &str) -> Result<Option<PathBuf>, String> {
    if std::env::var_os("FRAYSHIFT_INSTALL_ROOT").is_some() {
        return Err("Install path is fixed by the environment".into());
    }
    let hr = unsafe { CoInitializeEx(std::ptr::null_mut(), COINIT_APARTMENTTHREADED as u32) };
    if hr < 0 {
        return Err("Cannot open native folder picker".into());
    }
    let mut display = [0u16; 260];
    let title = wide(std::ffi::OsStr::new(title));
    let bi = BROWSEINFOW {
        hwndOwner: hwnd,
        pidlRoot: std::ptr::null_mut(),
        pszDisplayName: display.as_mut_ptr(),
        lpszTitle: title.as_ptr(),
        ulFlags: BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE,
        lpfn: None,
        lParam: 0,
        iImage: 0,
    };
    let selected = unsafe { SHBrowseForFolderW(&bi) };
    let mut path = [0u16; 260];
    let cancelled = selected.is_null();
    let ok = !cancelled && unsafe { SHGetPathFromIDListW(selected, path.as_mut_ptr()) } != 0;
    unsafe {
        if !selected.is_null() {
            CoTaskMemFree(selected.cast());
        }
        CoUninitialize();
    }
    if cancelled {
        return Ok(None);
    }
    if !ok {
        return Err("Selected folder is unavailable or its path is too long".into());
    }
    let n = path.iter().position(|v| *v == 0).unwrap_or(path.len());
    let parent = PathBuf::from(std::ffi::OsString::from_wide(&path[..n]));
    validate_parent(&parent)?;
    Ok(Some(
        if parent
            .file_name()
            .is_some_and(|x| x == "FRAYSHIFT-Launcher")
        {
            parent
        } else {
            parent.join("FRAYSHIFT-Launcher")
        },
    ))
}
pub fn save_path(path: &Path) -> Result<(), String> {
    save_path_in(&settings_dir()?, path)
}
fn save_path_in(folder: &Path, path: &Path) -> Result<(), String> {
    if path.exists() {
        validate_parent(path)?;
    } else {
        validate_parent(path.parent().ok_or("Invalid location")?)?;
    }
    validate_parent(folder.parent().ok_or("Invalid settings folder")?)?;
    match fs::create_dir(folder) {
        Ok(()) => {}
        Err(e) if e.kind() == std::io::ErrorKind::AlreadyExists => {}
        Err(e) => return Err(error(e)),
    };
    ordinary_dir(folder)?;
    let file = folder.join("install-root.txt");
    let temp = folder.join(format!(".path-{}.tmp", std::process::id()));
    let text = path.to_str().ok_or("Unsupported path encoding")?;
    if text.len() > 4096 {
        return Err("Install location too long".into());
    }
    let mut f = OpenOptions::new()
        .write(true)
        .create_new(true)
        .open(&temp)
        .map_err(error)?;
    let written = f.write_all(text.as_bytes()).and_then(|_| f.sync_all());
    drop(f);
    let saved = written.map_err(error).and_then(|_| {
        if unsafe {
            MoveFileExW(
                wide(temp.as_os_str()).as_ptr(),
                wide(file.as_os_str()).as_ptr(),
                MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH,
            )
        } == 0
        {
            return Err("Cannot save install location".into());
        }
        Ok(())
    });
    if saved.is_err() {
        // Only the file created above; a leftover would make every retry fail.
        let _ = fs::remove_file(&temp);
    }
    saved
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn activation_hint_is_read_only_and_requires_two_records_for_rollback() {
        let t = tempfile::tempdir().unwrap();
        let game = t.path().join("game");
        let activations = game.join("activations");
        assert_eq!(activation_hint(&game), (false, false));
        assert!(!game.exists());
        fs::create_dir_all(&activations).unwrap();
        fs::write(activations.join(".activation-pending.tmp"), b"fixture").unwrap();
        fs::create_dir(activations.join("invalid.json")).unwrap();
        assert_eq!(activation_hint(&game), (false, false));
        fs::write(activations.join("1.json"), b"fixture").unwrap();
        assert_eq!(activation_hint(&game), (true, false));
        fs::write(activations.join("2.json"), b"fixture").unwrap();
        assert_eq!(activation_hint(&game), (true, true));
        assert_eq!(fs::read(activations.join("1.json")).unwrap(), b"fixture");
    }
    #[test]
    fn save_location_is_atomic_and_does_not_create_game_directory() {
        let t = tempfile::tempdir().unwrap();
        let settings = t.path().join("settings");
        let default = t.path().join("default");
        let target = t.path().join("game A");
        let target2 = t.path().join("game B");
        assert_eq!(read_path_in(&settings, default.clone()).unwrap(), default);
        save_path_in(&settings, &target).unwrap();
        assert_eq!(read_path_in(&settings, default.clone()).unwrap(), target);
        assert!(!target.exists());
        save_path_in(&settings, &target2).unwrap();
        assert_eq!(read_path_in(&settings, default).unwrap(), target2);
        assert!(!target2.exists());
    }
    #[test]
    fn unavailable_location_is_not_silently_replaced() {
        let t = tempfile::tempdir().unwrap();
        // Chosen but not installed yet: nothing to protect.
        assert!(!needs_confirmation(&t.path().join("game")));
        // Missing parent, as after a drive or folder disappears.
        assert!(needs_confirmation(&t.path().join("gone").join("game")));
        let installed = t.path().join("installed");
        fs::create_dir_all(installed.join("activations")).unwrap();
        fs::write(installed.join("activations").join("1.json"), b"fixture").unwrap();
        assert!(needs_confirmation(&installed));
    }
    #[test]
    fn missing_or_invalid_saved_choice_does_not_silently_disappear() {
        let t = tempfile::tempdir().unwrap();
        let settings = t.path().join("settings");
        let fallback = t.path().join("default");
        let target = t.path().join("game");
        assert!(!saved_location_might_exist(&settings));
        save_path_in(&settings, &target).unwrap();
        assert!(saved_location_might_exist(&settings));
        assert_eq!(read_path_in(&settings, fallback.clone()).unwrap(), target);
        // Existing empty folder can still be a former installation.
        fs::create_dir(&target).unwrap();
        assert!(needs_confirmation(&target));
        // A saved network path must be rejected before probing it.
        fs::write(settings.join("install-root.txt"), r"\remotesharegame").unwrap();
        assert!(read_path_in(&settings, fallback.clone()).is_err());
        assert!(needs_confirmation(Path::new(r"\remotesharegame")));
        // A non-directory settings root is not the same as an absent setting.
        let invalid = t.path().join("invalid");
        fs::write(&invalid, b"fixture").unwrap();
        assert!(read_path_in(&invalid, fallback).is_err());
    }
    #[test]
    fn failed_save_can_be_retried() {
        let t = tempfile::tempdir().unwrap();
        let settings = t.path().join("settings");
        let target = t.path().join("game");
        // A directory in place of the setting file makes the replacement fail.
        fs::create_dir_all(settings.join("install-root.txt")).unwrap();
        assert!(save_path_in(&settings, &target).is_err());
        assert_eq!(fs::read_dir(&settings).unwrap().count(), 1);
        fs::remove_dir(settings.join("install-root.txt")).unwrap();
        save_path_in(&settings, &target).unwrap();
        assert_eq!(read_path_in(&settings, t.path().into()).unwrap(), target);
    }
    #[test]
    fn relative_and_network_paths_not_accepted() {
        assert!(validate_parent(Path::new("relative")).is_err());
        assert!(validate_parent(Path::new(r"\\remote\share")).is_err());
    }
}
