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
        .filter(|p| p.is_absolute())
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
fn validate_parent(path: &Path) -> Result<(), String> {
    if !matches!(path.components().next(),Some(Component::Prefix(p)) if matches!(p.kind(),Prefix::Disk(_)|Prefix::VerbatimDisk(_)))
        || !path.is_absolute()
    {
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
        if !p.is_absolute() {
            return Err("Install directory must be absolute".into());
        }
        return Ok(p);
    }
    read_path_in(&settings_dir()?, localapp()?.join("FRAYSHIFT-Launcher"))
}
fn read_path_in(folder: &Path, fallback: PathBuf) -> Result<PathBuf, String> {
    let file = folder.join("install-root.txt");
    if file.exists() {
        ordinary_dir(folder)?;
        let m = fs::symlink_metadata(&file).map_err(error)?;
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
        if !p.is_absolute() {
            return Err("Saved install directory is invalid".into());
        }
        return Ok(p);
    }
    Ok(fallback)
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
pub fn installed() -> bool {
    configured_path().is_ok_and(|p| {
        fs::read_dir(p.join("activations")).is_ok_and(|mut rd| {
            rd.any(|e| e.is_ok_and(|e| e.path().extension().is_some_and(|x| x == "json")))
        })
    })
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
    let ok =
        !selected.is_null() && unsafe { SHGetPathFromIDListW(selected, path.as_mut_ptr()) } != 0;
    unsafe {
        if !selected.is_null() {
            CoTaskMemFree(selected.cast());
        }
        CoUninitialize();
    }
    if !ok {
        return Ok(None);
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
    f.write_all(text.as_bytes())
        .and_then(|_| f.sync_all())
        .map_err(error)?;
    drop(f);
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
}

#[cfg(test)]
mod tests {
    use super::*;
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
    fn relative_and_network_paths_not_accepted() {
        assert!(validate_parent(Path::new("relative")).is_err());
        assert!(validate_parent(Path::new(r"\\remote\share")).is_err());
    }
}
