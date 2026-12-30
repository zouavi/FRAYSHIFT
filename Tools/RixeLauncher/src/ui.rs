//! Minimal native Win32 interface, without WebView, browser runtime, service,
//! tray process or background telemetry. Network and hashing run on one worker.
use frayshift_launcher::{client, install::InstallRoot, platform, winhttp::WinHttp};
use std::{
    cell::RefCell,
    path::PathBuf,
    ptr::null_mut,
    sync::{
        Arc,
        atomic::{AtomicBool, Ordering},
        mpsc::{self, Receiver, Sender},
    },
    thread,
};
use windows_sys::Win32::UI::Input::KeyboardAndMouse::EnableWindow;
use windows_sys::Win32::{
    Foundation::*,
    Graphics::Gdi::*,
    System::LibraryLoader::GetModuleHandleW,
    UI::{Shell::ShellExecuteW, WindowsAndMessaging::*},
};
const UPDATE: u16 = 101;
const VERIFY: u16 = 102;
const PLAY: u16 = 103;
const REPAIR: u16 = 104;
const ROLLBACK: u16 = 105;
const ZIP: u16 = 106;
const CANCEL: u16 = 107;
const BG: u32 = 0x1d1714;
const INK: u32 = 0xe8e5de;

fn wide(s: &str) -> Vec<u16> {
    s.encode_utf16().chain(Some(0)).collect()
}
#[derive(Clone, Copy)]
enum Action {
    Update,
    Verify,
    Play,
    Repair,
    Rollback,
}
enum Event {
    Status(String),
    Done(Result<String, String>),
    Exit,
}
struct Ui {
    status: HWND,
    buttons: Vec<HWND>,
    cancel_button: HWND,
    brush: HBRUSH,
    header_font: HFONT,
    rx: Option<Receiver<Event>>,
    cancel: Arc<AtomicBool>,
    closing: bool,
    key: Option<[u8; 32]>,
}
thread_local! {static UI:RefCell<Option<Ui>>=const{RefCell::new(None)};}
fn configured_path() -> Result<PathBuf, String> {
    let p = PathBuf::from(
        std::env::var_os("LOCALAPPDATA").ok_or("Local application directory unavailable")?,
    );
    let root = std::env::var_os("FRAYSHIFT_INSTALL_ROOT")
        .map(PathBuf::from)
        .unwrap_or_else(|| p.join("FRAYSHIFT-Launcher"));
    if !root.is_absolute() {
        return Err("Install directory must be absolute".into());
    }
    Ok(root)
}
fn root_path() -> Result<PathBuf, String> {
    let root = configured_path()?;
    if !root.exists() {
        std::fs::create_dir(&root).map_err(|e| e.to_string())?;
    }
    Ok(root)
}
fn action(
    a: Action,
    key: [u8; 32],
    cancel: Arc<AtomicBool>,
    tx: Sender<Event>,
) -> Result<String, String> {
    let root = InstallRoot::open(&root_path()?)?;
    if !matches!(a, Action::Verify) && !platform::game_closed()? {
        return Err("Close FRAYSHIFT before this operation.".into());
    }
    let mut last_progress = String::new();
    let mut progress = |label: &str, n: u64, total: u64| {
        let pct = (u128::from(n) * 100 / u128::from(total.max(1))) as u32;
        let msg = format!("{label}: {pct}%");
        if msg != last_progress {
            last_progress = msg.clone();
            let _ = tx.send(Event::Status(msg));
        }
    };
    match a {
        Action::Update => {
            if let Some(exe) = client::launcher_update(
                &WinHttp,
                &root,
                &key,
                client::launcher_sequence(),
                &cancel,
                |n, total| progress("Launcher", n, total),
            )? {
                let expected = exe
                    .file_name()
                    .and_then(|n| n.to_str())
                    .and_then(|n| n.split_once('-'))
                    .and_then(|(n, _)| n.parse::<u64>().ok())
                    .ok_or("Invalid launcher update identifier")?;
                drop(root);
                let mut child = std::process::Command::new(exe)
                    .arg(format!("--launcher-handoff={expected}"))
                    .spawn()
                    .map_err(|e| e.to_string())?;
                thread::sleep(std::time::Duration::from_secs(1));
                if child.try_wait().map_err(|e| e.to_string())?.is_some() {
                    return Err(
                        "New launcher exited before startup; current launcher retained".into(),
                    );
                }
                let _ = tx.send(Event::Exit);
                Ok("Launcher updated.".into())
            } else {
                client::install_latest(&WinHttp, &root, &key, &cancel, progress)
            }
        }
        Action::Verify => {
            root.current_verified(&key)?.ok_or("No installed version")?;
            Ok("Game integrity verified.".into())
        }
        Action::Play => {
            platform::start_verified(&root, &key)?;
            let _ = tx.send(Event::Exit);
            Ok("Game launched.".into())
        }
        Action::Repair => {
            client::repair(&WinHttp, &root, &key, &cancel, |n, total| {
                progress("Repair download", n, total)
            })?;
            Ok("Game repaired and verified.".into())
        }
        Action::Rollback => {
            root.rollback_previous(&key)?;
            Ok("Previous verified version restored.".into())
        }
    }
}
fn set_status(ui: &Ui, value: &str) {
    unsafe {
        SetWindowTextW(ui.status, wide(value).as_ptr());
    }
}
fn controls(ui: &Ui, busy: bool) {
    unsafe {
        for h in &ui.buttons {
            EnableWindow(*h, (!busy && ui.key.is_some()) as i32);
        }
        EnableWindow(ui.cancel_button, busy as i32);
    }
}
fn begin(a: Action) {
    UI.with_borrow_mut(|state| {
        let Some(ui) = state.as_mut() else {
            return;
        };
        if ui.rx.is_some() {
            return;
        }
        let Some(key) = ui.key else {
            set_status(ui, "Production signing key is not configured.");
            return;
        };
        ui.cancel.store(false, Ordering::Relaxed);
        let cancel = Arc::clone(&ui.cancel);
        let (tx, rx) = mpsc::channel();
        ui.rx = Some(rx);
        controls(ui, true);
        set_status(ui, "Working — keep this window open.");
        thread::spawn(move || {
            let result = action(a, key, cancel, tx.clone());
            let _ = tx.send(Event::Done(result));
        });
    });
}
unsafe fn child(
    parent: HWND,
    class: &str,
    text: &str,
    id: u16,
    rect: (i32, i32, i32, i32),
    style: u32,
) -> HWND {
    let (x, y, w, h) = rect;
    let handle = unsafe {
        CreateWindowExW(
            0,
            wide(class).as_ptr(),
            wide(text).as_ptr(),
            WS_CHILD | WS_VISIBLE | style,
            x,
            y,
            w,
            h,
            parent,
            id as usize as HMENU,
            GetModuleHandleW(null_mut()),
            null_mut(),
        )
    };
    unsafe {
        SendMessageW(
            handle,
            WM_SETFONT,
            GetStockObject(DEFAULT_GUI_FONT) as usize,
            1,
        )
    };
    handle
}
unsafe extern "system" fn wndproc(hwnd: HWND, msg: u32, w: WPARAM, l: LPARAM) -> LRESULT {
    match msg {
        WM_CREATE => {
            let brush = unsafe { CreateSolidBrush(BG) };
            let font = unsafe {
                CreateFontW(
                    32,
                    0,
                    0,
                    0,
                    FW_BOLD as i32,
                    0,
                    0,
                    0,
                    DEFAULT_CHARSET as u32,
                    OUT_DEFAULT_PRECIS as u32,
                    CLIP_DEFAULT_PRECIS as u32,
                    DEFAULT_QUALITY as u32,
                    DEFAULT_PITCH as u32,
                    wide("Segoe UI").as_ptr(),
                )
            };
            let header = unsafe { child(hwnd, "STATIC", "FRAYSHIFT", 0, (28, 20, 440, 48), 0) };
            unsafe {
                SendMessageW(header, WM_SETFONT, font as usize, 1);
            }
            unsafe {
                child(
                    hwnd,
                    "STATIC",
                    "WINDOWS LAUNCHER   /   Private development",
                    0,
                    (30, 72, 540, 24),
                    0,
                );
                child(
                    hwnd,
                    "STATIC",
                    "Fast updates  •  verified files  •  no background service",
                    0,
                    (30, 100, 540, 24),
                    0,
                );
            }
            let key = client::production_key();
            let status_text = if key.is_some() {
                "Ready. Check for an update or launch your verified game."
            } else {
                "Signing key not configured. This private build cannot download or launch public releases."
            };
            let status = unsafe { child(hwnd, "STATIC", status_text, 0, (30, 138, 535, 64), 0) };
            let mut buttons = Vec::new();
            for (id, label, rect) in [
                (UPDATE, "Install / update", (30, 218, 162, 42)),
                (PLAY, "Play", (206, 218, 162, 42)),
                (VERIFY, "Verify files", (382, 218, 162, 42)),
                (REPAIR, "Repair", (30, 274, 162, 36)),
                (ROLLBACK, "Restore previous", (206, 274, 162, 36)),
            ] {
                buttons.push(unsafe {
                    child(
                        hwnd,
                        "BUTTON",
                        label,
                        id,
                        rect,
                        WS_TABSTOP | BS_PUSHBUTTON as u32,
                    )
                });
            }
            unsafe {
                child(
                    hwnd,
                    "BUTTON",
                    "ZIP backup",
                    ZIP,
                    (382, 274, 162, 36),
                    WS_TABSTOP | BS_PUSHBUTTON as u32,
                );
            }
            let cancel_button = unsafe {
                child(
                    hwnd,
                    "BUTTON",
                    "Pause download",
                    CANCEL,
                    (30, 326, 162, 34),
                    WS_TABSTOP | BS_PUSHBUTTON as u32,
                )
            };
            unsafe {
                child(
                    hwnd,
                    "STATIC",
                    "Your player data is separate from all installed versions.",
                    0,
                    (205, 334, 355, 36),
                    0,
                );
            }
            let ui = Ui {
                status,
                buttons,
                cancel_button,
                brush,
                header_font: font,
                rx: None,
                cancel: Arc::new(AtomicBool::new(false)),
                closing: false,
                key,
            };
            controls(&ui, false);
            UI.with_borrow_mut(|s| *s = Some(ui));
            unsafe {
                SetTimer(hwnd, 1, 125, None);
            }
            // Existing installations check and apply new authenticated releases on startup.
            if key.is_some() && configured_path().is_ok_and(|p| p.join("activations").is_dir()) {
                begin(Action::Update);
            }
            0
        }
        WM_COMMAND => {
            match (w & 0xffff) as u16 {
                UPDATE => begin(Action::Update),
                VERIFY => begin(Action::Verify),
                PLAY => begin(Action::Play),
                REPAIR => begin(Action::Repair),
                ROLLBACK => {
                    if unsafe {
                        MessageBoxW(
                            hwnd,
                            wide("Restore the last verified version? Player data stays in place.")
                                .as_ptr(),
                            wide("FRAYSHIFT").as_ptr(),
                            MB_YESNO | MB_ICONQUESTION,
                        )
                    } == IDYES
                    {
                        begin(Action::Rollback);
                    }
                }
                ZIP => unsafe {
                    ShellExecuteW(
                        hwnd,
                        wide("open").as_ptr(),
                        wide("https://github.com/zouavi/FRAYSHIFT/releases").as_ptr(),
                        null_mut(),
                        null_mut(),
                        SW_SHOWNORMAL,
                    );
                },
                CANCEL => UI.with_borrow(|s| {
                    if let Some(ui) = s.as_ref() {
                        ui.cancel.store(true, Ordering::Relaxed);
                        set_status(ui, "Pausing safely…");
                    }
                }),
                _ => {}
            };
            0
        }
        WM_TIMER => {
            let mut close = false;
            UI.with_borrow_mut(|s| {
                if let Some(ui) = s.as_mut() {
                    let events: Vec<_> = ui
                        .rx
                        .as_ref()
                        .map(|r| r.try_iter().collect())
                        .unwrap_or_default();
                    for e in events {
                        match e {
                            Event::Status(t) => set_status(ui, &t),
                            Event::Done(r) => {
                                set_status(ui, &r.unwrap_or_else(|e| format!("Stopped: {e}")));
                                ui.rx = None;
                                controls(ui, false);
                                if ui.closing {
                                    close = true;
                                }
                            }
                            Event::Exit => close = true,
                        }
                    }
                }
            });
            if close {
                unsafe {
                    DestroyWindow(hwnd);
                }
            }
            0
        }
        WM_CTLCOLORSTATIC => UI.with_borrow(|s| {
            if let Some(ui) = s.as_ref() {
                unsafe {
                    SetTextColor(w as HDC, INK);
                    SetBkColor(w as HDC, BG);
                };
                ui.brush as LRESULT
            } else {
                unsafe { DefWindowProcW(hwnd, msg, w, l) }
            }
        }),
        WM_ERASEBKGND => UI.with_borrow(|s| {
            if let Some(ui) = s.as_ref() {
                let mut rect: RECT = unsafe { std::mem::zeroed() };
                unsafe {
                    GetClientRect(hwnd, &mut rect);
                    FillRect(w as HDC, &rect, ui.brush);
                }
                1
            } else {
                unsafe { DefWindowProcW(hwnd, msg, w, l) }
            }
        }),
        WM_CLOSE => {
            let busy = UI.with_borrow_mut(|s| {
                if let Some(ui) = s.as_mut()
                    && ui.rx.is_some()
                {
                    ui.closing = true;
                    ui.cancel.store(true, Ordering::Relaxed);
                    set_status(ui, "Stopping safely.");
                    return true;
                }
                false
            });
            if !busy {
                unsafe {
                    DestroyWindow(hwnd);
                }
            }
            0
        }
        WM_DESTROY => {
            unsafe {
                KillTimer(hwnd, 1);
            };
            UI.with_borrow_mut(|s| {
                if let Some(ui) = s.take() {
                    unsafe {
                        DeleteObject(ui.brush);
                        DeleteObject(ui.header_font);
                    }
                }
            });
            unsafe {
                PostQuitMessage(0);
            };
            0
        }
        _ => unsafe { DefWindowProcW(hwnd, msg, w, l) },
    }
}
pub fn run() -> Result<(), String> {
    let instance = unsafe { GetModuleHandleW(null_mut()) };
    let class = wide("FRAYSHIFT_LAUNCHER_NATIVE");
    let wc = WNDCLASSW {
        lpfnWndProc: Some(wndproc),
        hInstance: instance,
        hCursor: unsafe { LoadCursorW(null_mut(), IDC_ARROW) },
        lpszClassName: class.as_ptr(),
        ..unsafe { std::mem::zeroed() }
    };
    if unsafe { RegisterClassW(&wc) } == 0 {
        return Err("Cannot register launcher window".into());
    }
    let hwnd = unsafe {
        CreateWindowExW(
            0,
            class.as_ptr(),
            wide("FRAYSHIFT Launcher").as_ptr(),
            WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
            CW_USEDEFAULT,
            CW_USEDEFAULT,
            600,
            420,
            null_mut(),
            null_mut(),
            instance,
            null_mut(),
        )
    };
    if hwnd.is_null() {
        return Err("Cannot create launcher window".into());
    }
    unsafe {
        ShowWindow(hwnd, SW_SHOW);
        UpdateWindow(hwnd);
    };
    let mut msg: MSG = unsafe { std::mem::zeroed() };
    loop {
        let n = unsafe { GetMessageW(&mut msg, null_mut(), 0, 0) };
        if n <= 0 {
            break;
        }
        unsafe {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    Ok(())
}
