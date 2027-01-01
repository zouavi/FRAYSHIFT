//! Windows execution gate. No processes are modified or terminated.
use crate::install::InstallRoot;
use std::{io, path::Path, process::Command};
use windows_sys::Win32::{
    Foundation::{CloseHandle, INVALID_HANDLE_VALUE},
    System::Diagnostics::ToolHelp::*,
};
pub fn game_closed() -> Result<bool, String> {
    let snapshot = unsafe { CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0) };
    if snapshot == INVALID_HANDLE_VALUE {
        return Err("cannot determine whether the game is running".into());
    }
    let mut entry: PROCESSENTRY32W = unsafe { std::mem::zeroed() };
    entry.dwSize = std::mem::size_of::<PROCESSENTRY32W>() as u32;
    let mut ok = unsafe { Process32FirstW(snapshot, &mut entry) };
    if ok == 0 {
        unsafe {
            CloseHandle(snapshot);
        }
        return Err("cannot enumerate running programs".into());
    }
    let mut found = false;
    while ok != 0 {
        let n = entry
            .szExeFile
            .iter()
            .position(|v| *v == 0)
            .unwrap_or(entry.szExeFile.len());
        let name = String::from_utf16_lossy(&entry.szExeFile[..n]).to_ascii_lowercase();
        if matches!(
            name.as_str(),
            "fps.exe" | "fps-win64-shipping.exe" | "fps-win64-development.exe" | "frayshift.exe"
        ) {
            found = true;
            break;
        }
        ok = unsafe { Process32NextW(snapshot, &mut entry) };
    }
    let last = io::Error::last_os_error().raw_os_error();
    unsafe {
        CloseHandle(snapshot);
    }
    if !found && last != Some(18) {
        return Err("process enumeration incomplete".into());
    }
    Ok(!found)
}
/// Room this user may still write on the drive of `folder`; None when Windows cannot say.
pub fn free_space(folder: &Path) -> Option<u64> {
    use std::os::windows::ffi::OsStrExt;
    let name: Vec<u16> = folder.as_os_str().encode_wide().chain([0]).collect();
    let mut free = 0u64;
    let ok = unsafe {
        windows_sys::Win32::Storage::FileSystem::GetDiskFreeSpaceExW(
            name.as_ptr(),
            &mut free,
            std::ptr::null_mut(),
            std::ptr::null_mut(),
        )
    };
    (ok != 0).then_some(free)
}
pub fn start_verified(root: &InstallRoot, key: &[u8; 32]) -> Result<(), String> {
    if !game_closed()? {
        return Err("Close FRAYSHIFT before opening another instance".into());
    }
    let payload = root
        .current_verified(key)?
        .ok_or("No verified installation")?;
    let exe = payload.join("fps.exe");
    if !exe.is_file() {
        return Err("The verified game's start executable is missing".into());
    }
    let profile = root.profile_dir();
    // No shell, no user-controlled command. Profiles remain outside every version.
    let mut arg = std::ffi::OsString::from("-UserDir=");
    arg.push(Path::new(&profile));
    Command::new(exe)
        .current_dir(payload)
        .arg(arg)
        .spawn()
        .map_err(|e| e.to_string())?;
    Ok(())
}
