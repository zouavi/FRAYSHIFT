//! Native launcher UI. One prominent next action, status, progress and optional
//! maintenance; no web renderer and no background service.
use crate::location;
use frayshift_launcher::{client, install::InstallRoot, platform, winhttp::WinHttp};
use std::{
    cell::RefCell,
    ptr::null_mut,
    sync::{
        Arc,
        atomic::{AtomicBool, Ordering},
        mpsc::{self, Receiver, Sender},
    },
    thread,
};
use windows_sys::Win32::{
    Foundation::*,
    Globalization::GetUserDefaultUILanguage,
    Graphics::Gdi::*,
    System::LibraryLoader::GetModuleHandleW,
    UI::{
        Controls::{DRAWITEMSTRUCT, ODS_DISABLED, ODS_FOCUS, ODS_SELECTED},
        Input::KeyboardAndMouse::EnableWindow,
        Shell::ShellExecuteW,
        WindowsAndMessaging::*,
    },
};
const PRIMARY: u16 = 101;
const UPDATE: u16 = 102;
const VERIFY: u16 = 103;
const REPAIR: u16 = 104;
const ROLLBACK: u16 = 105;
const ZIP: u16 = 106;
const CANCEL: u16 = 107;
const LOCATION: u16 = 108;
const STATUS: u16 = 201;
const STATUS_TITLE: u16 = 202;
const DETAIL: u16 = 203;
const BG: u32 = 0x171310;
const PANEL: u32 = 0x241e19;
const OUTLINE: u32 = 0x433a32;
const ACCENT: u32 = 0xb3e37d;
const TEXT: u32 = 0xf3efe9;
const MUTED: u32 = 0xb6aaa0;
const INK: u32 = 0x201c15;
fn wide(s: &str) -> Vec<u16> {
    s.encode_utf16().chain(Some(0)).collect()
}
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
enum Lang {
    En,
    Fr,
}
impl Lang {
    fn current() -> Self {
        if unsafe { GetUserDefaultUILanguage() } & 0x3ff == 0x0c {
            Self::Fr
        } else {
            Self::En
        }
    }
    fn t(self, en: &'static str, fr: &'static str) -> &'static str {
        if self == Self::Fr { fr } else { en }
    }
}
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
enum Action {
    Update,
    Verify,
    Play,
    Repair,
    Rollback,
}
impl Action {
    fn can_pause(self) -> bool {
        matches!(self, Self::Update | Self::Repair)
    }
}
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
enum Mode {
    Setup,
    Install,
    Ready,
    Busy,
}
impl Mode {
    fn from(key: bool, installed: bool, busy: bool) -> Self {
        if busy {
            Self::Busy
        } else if !key {
            Self::Setup
        } else if installed {
            Self::Ready
        } else {
            Self::Install
        }
    }
    fn primary(self) -> Option<Action> {
        match self {
            Self::Install => Some(Action::Update),
            Self::Ready => Some(Action::Play),
            _ => None,
        }
    }
    fn allows(self, action: Action, previous: bool) -> bool {
        match self {
            Self::Install => action == Action::Update,
            Self::Ready => action != Action::Rollback || previous,
            Self::Setup | Self::Busy => false,
        }
    }
    fn title(self, l: Lang) -> &'static str {
        match self {
            Self::Setup => l.t("Release setup required", "Publication à configurer"),
            Self::Install => l.t("Get ready to play", "Prêt à installer"),
            Self::Ready => l.t("Installation detected", "Installation détectée"),
            Self::Busy => l.t("Working on your game", "Préparation de votre jeu"),
        }
    }
    fn primary_text(self, l: Lang, retry: Option<Action>) -> &'static str {
        match self {
            Self::Setup => l.t("Not available yet", "Bientôt disponible"),
            Self::Install if retry == Some(Action::Update) => {
                l.t("RESUME INSTALLATION", "REPRENDRE L'INSTALLATION")
            }
            Self::Install => l.t("INSTALL FRAYSHIFT", "INSTALLER FRAYSHIFT"),
            Self::Ready => l.t("PLAY FRAYSHIFT", "JOUER À FRAYSHIFT"),
            Self::Busy => l.t("PLEASE WAIT…", "PATIENTEZ…"),
        }
    }
    fn update_text(self, l: Lang, retry: Option<Action>) -> &'static str {
        if self == Self::Ready && retry == Some(Action::Update) {
            l.t("Resume update", "Reprendre la mise à jour")
        } else {
            l.t("Check for updates", "Rechercher une mise à jour")
        }
    }
    fn repair_text(self, l: Lang, retry: Option<Action>) -> &'static str {
        if self == Self::Ready && retry == Some(Action::Repair) {
            l.t("Resume repair", "Reprendre la réparation")
        } else {
            l.t("Repair game", "Réparer le jeu")
        }
    }
}
enum Event {
    Progress(String, Option<u32>),
    Done(Result<String, String>),
    Exit,
}

// An operation must always finish the timer and release the busy state,
// including when its worker disappears before it can send a Done event.
fn worker_events(rx: &Receiver<Event>, lang: Lang) -> Vec<Event> {
    let mut events = Vec::new();
    loop {
        match rx.try_recv() {
            Ok(event) => {
                let terminal = matches!(&event, Event::Done(_) | Event::Exit);
                events.push(event);
                if terminal {
                    break;
                }
            }
            Err(mpsc::TryRecvError::Empty) => break,
            Err(mpsc::TryRecvError::Disconnected) => {
                events.push(Event::Done(Err(lang
                    .t(
                        "The operation stopped unexpectedly. Try again.",
                        "L’opération s’est interrompue. Réessayez.",
                    )
                    .to_owned())));
                break;
            }
        }
    }
    events
}
struct Ui {
    status: HWND,
    title: HWND,
    path: HWND,
    primary: HWND,
    update: HWND,
    zip: HWND,
    manage: [HWND; 3],
    cancel_button: HWND,
    location_button: HWND,
    brush: HBRUSH,
    panel_brush: HBRUSH,
    header_font: HFONT,
    title_font: HFONT,
    body_font: HFONT,
    small_font: HFONT,
    button_font: HFONT,
    rx: Option<Receiver<Event>>,
    cancel: Arc<AtomicBool>,
    closing: bool,
    key: Option<[u8; 32]>,
    installed: bool,
    previous: bool,
    active: Option<Action>,
    retry: Option<Action>,
    percent: Option<u32>,
    lang: Lang,
}
thread_local! {static UI:RefCell<Option<Ui>>=const{RefCell::new(None)};}
fn action(
    a: Action,
    key: [u8; 32],
    cancel: Arc<AtomicBool>,
    tx: Sender<Event>,
) -> Result<String, String> {
    let root = InstallRoot::open(&location::create_root()?)?;
    if !matches!(a, Action::Verify) && !platform::game_closed()? {
        return Err("Close FRAYSHIFT before this operation.".into());
    }
    let mut last = (String::new(), None);
    let mut progress = |label: &str, n: u64, total: u64| {
        let pct = download_percent(n, total);
        if last.0 != label || last.1 != pct {
            last = (label.into(), pct);
            let _ = tx.send(Event::Progress(label.into(), pct));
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
fn set(h: HWND, text: &str) {
    unsafe {
        SetWindowTextW(h, wide(text).as_ptr());
    }
}
fn mode(ui: &Ui) -> Mode {
    Mode::from(ui.key.is_some(), ui.installed, ui.rx.is_some())
}
fn may_pause(active: Option<Action>, requested: bool, closing: bool) -> bool {
    active.is_some_and(Action::can_pause) && !requested && !closing
}
fn paused_error(error: &str) -> bool {
    error.eq_ignore_ascii_case("download paused")
}
fn resumable_error(error: &str) -> bool {
    paused_error(error) || error == "download interrupted; resume available"
}
fn download_percent(n: u64, total: u64) -> Option<u32> {
    (total > 0).then(|| (u128::from(n.min(total)) * 100 / u128::from(total)) as u32)
}
fn busy_text(action: Option<Action>, l: Lang) -> &'static str {
    match action {
        Some(Action::Update | Action::Repair) => l.t(
            "Downloads can be paused. Installation finishes safely once started.",
            "Pause possible pendant le téléchargement. L'installation entamée se termine en sécurité.",
        ),
        Some(Action::Verify) => l.t("Checking game files. Please wait.", "Vérification des fichiers. Patientez."),
        Some(Action::Play) => l.t("Checking the game before launch.", "Vérification du jeu avant le lancement."),
        Some(Action::Rollback) => l.t("Checking and restoring the previous version.", "Vérification et restauration de la version précédente."),
        None => l.t("Working safely.", "Opération en cours."),
    }
}
fn completed_text(action: Option<Action>, message: &str, l: Lang) -> String {
    if l == Lang::En {
        return message.into();
    }
    match action {
        Some(Action::Update) if message.starts_with("Already up to date") => {
            "Version actuelle ou restaurée vérifiée. Aucune modification.".into()
        }
        Some(Action::Update) => {
            if let Some(version) = message
                .strip_prefix("Installed and verified ")
                .or_else(|| message.strip_prefix("Differential update installed and verified "))
            {
                format!("Version {version} installée et vérifiée.")
            } else {
                message.into()
            }
        }
        Some(Action::Verify) => "Intégrité du jeu vérifiée.".into(),
        Some(Action::Repair) => "Jeu réparé et vérifié.".into(),
        Some(Action::Rollback) => "Version précédente restaurée et vérifiée.".into(),
        Some(Action::Play) => "Jeu lancé.".into(),
        None => message.into(),
    }
}
fn error_text(error: &str, l: Lang) -> String {
    if paused_error(error) {
        return l
            .t(
                "Download paused. Resume when ready.",
                "Téléchargement en pause. Reprenez quand vous voulez.",
            )
            .into();
    }
    if resumable_error(error) {
        return l
            .t(
                "Download interrupted. Resume when ready.",
                "Téléchargement interrompu. Vous pouvez reprendre.",
            )
            .into();
    }
    if l == Lang::Fr {
        if error.starts_with("Close FRAYSHIFT") {
            return "Fermez FRAYSHIFT avant cette opération, puis réessayez.".into();
        }
        if error == "No previous installed version" {
            return "Aucune version précédente installée à restaurer.".into();
        }
        if error == "release metadata unavailable or too large" {
            return "Publication indisponible ou invalide. Réessayez plus tard.".into();
        }
        if let Some((need, available)) = error
            .strip_prefix("Not enough free disk space: ")
            .and_then(|s| s.strip_suffix(" MiB available. Nothing was changed."))
            .and_then(|s| s.split_once(" MiB needed, "))
            && need.parse::<u64>().is_ok()
            && available.parse::<u64>().is_ok()
        {
            return format!(
                "Espace disque insuffisant : {need} Mio nécessaires, {available} Mio libres. Rien n'a changé."
            );
        }
    }
    format!("{} {error}", l.t("Stopped:", "Interrompu :"))
}
fn describe(ui: &Ui) {
    let l = ui.lang;
    let text = match mode(ui) {
        Mode::Setup => l.t(
            "Private preview. An official signed download is required before installation.",
            "Version privée. Un téléchargement officiel signé est nécessaire pour installer le jeu.",
        ),
        Mode::Install => l.t(
            "Install in the selected folder. Files are verified before the first launch.",
            "Installez dans le dossier choisi. Les fichiers sont vérifiés avant le premier lancement.",
        ),
        Mode::Ready => l.t(
            "Play to verify and start, or check for updates. Your saves stay separate.",
            "Jouez pour vérifier et lancer, ou recherchez une mise à jour. Vos sauvegardes restent séparées.",
        ),
        Mode::Busy => busy_text(ui.active, l),
    };
    set(ui.status, text);
}
fn refresh(ui: &Ui) {
    let l = ui.lang;
    let m = mode(ui);
    set(ui.title, m.title(l));
    set(ui.primary, m.primary_text(l, ui.retry));
    set(ui.update, m.update_text(l, ui.retry));
    set(ui.manage[1], m.repair_text(l, ui.retry));
    set(
        ui.path,
        &location::configured_path()
            .map(|p| p.display().to_string())
            .unwrap_or_else(|_| l.t("Location unavailable", "Dossier indisponible").into()),
    );
    unsafe {
        EnableWindow(ui.primary, m.primary().is_some() as i32);
        EnableWindow(ui.update, (m == Mode::Ready) as i32);
        EnableWindow(ui.manage[0], m.allows(Action::Verify, ui.previous) as i32);
        EnableWindow(ui.manage[1], m.allows(Action::Repair, ui.previous) as i32);
        EnableWindow(ui.manage[2], m.allows(Action::Rollback, ui.previous) as i32);
        EnableWindow(ui.zip, (m != Mode::Busy) as i32);
        EnableWindow(
            ui.cancel_button,
            may_pause(ui.active, ui.cancel.load(Ordering::Relaxed), ui.closing) as i32,
        );
        ShowWindow(
            ui.cancel_button,
            if ui.active.is_some_and(Action::can_pause) {
                SW_SHOW
            } else {
                SW_HIDE
            },
        );
        EnableWindow(
            ui.location_button,
            (m != Mode::Busy && std::env::var_os("FRAYSHIFT_INSTALL_ROOT").is_none()) as i32,
        );
    }
}
fn begin(hwnd: HWND, a: Action) {
    UI.with_borrow_mut(|s| {
        let Some(ui) = s.as_mut() else {
            return;
        };
        if !mode(ui).allows(a, ui.previous) {
            return;
        }
        let Some(key) = ui.key else {
            return;
        };
        // Only poll progress while a real worker exists; the idle window has no periodic timer.
        if unsafe { SetTimer(hwnd, 1, 125, None) } == 0 {
            set(
                ui.status,
                ui.lang.t(
                    "Unable to start operation. Try again.",
                    "Impossible de démarrer. Réessayez.",
                ),
            );
            return;
        }
        ui.cancel.store(false, Ordering::Relaxed);
        let cancel = Arc::clone(&ui.cancel);
        let (tx, rx) = mpsc::channel();
        ui.rx = Some(rx);
        ui.active = Some(a);
        if ui.retry == Some(a) {
            ui.retry = None;
        }
        ui.percent = None;
        refresh(ui);
        describe(ui);
        let _ = unsafe { InvalidateRect(hwnd, std::ptr::null(), 1) };
        // A failed spawn drops the sender; the timer reports the same
        // terminal error as any lost worker instead of leaving UI stuck.
        let _ = thread::Builder::new()
            .name("frayshift-worker".into())
            .spawn(move || {
                let r = action(a, key, cancel, tx.clone());
                let _ = tx.send(Event::Done(r));
            });
    });
}
fn font(height: i32, weight: i32) -> HFONT {
    unsafe {
        CreateFontW(
            height,
            0,
            0,
            0,
            weight,
            0,
            0,
            0,
            DEFAULT_CHARSET as u32,
            OUT_DEFAULT_PRECIS as u32,
            CLIP_DEFAULT_PRECIS as u32,
            CLEARTYPE_QUALITY as u32,
            DEFAULT_PITCH as u32,
            wide("Segoe UI").as_ptr(),
        )
    }
}
fn child(
    parent: HWND,
    class: &str,
    text: &str,
    id: u16,
    rect: (i32, i32, i32, i32),
    style: u32,
    font: HFONT,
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
    unsafe { SendMessageW(handle, WM_SETFONT, font as usize, 1) };
    handle
}
fn button(parent: HWND, text: &str, id: u16, rect: (i32, i32, i32, i32), f: HFONT) -> HWND {
    child(
        parent,
        "BUTTON",
        text,
        id,
        rect,
        WS_TABSTOP | BS_OWNERDRAW as u32,
        f,
    )
}
fn label(parent: HWND, text: &str, id: u16, rect: (i32, i32, i32, i32), f: HFONT) -> HWND {
    child(
        parent, "STATIC", text, id, rect, 0x0080, // SS_NOPREFIX (left-aligned static text)
        f,
    )
}
fn fill(hdc: HDC, rect: RECT, c: u32) {
    unsafe {
        let b = CreateSolidBrush(c);
        FillRect(hdc, &rect, b);
        DeleteObject(b);
    }
}
fn rect(x: i32, y: i32, w: i32, h: i32) -> RECT {
    RECT {
        left: x,
        top: y,
        right: x + w,
        bottom: y + h,
    }
}
fn draw_button(d: &DRAWITEMSTRUCT) -> LRESULT {
    let disabled = d.itemState & ODS_DISABLED != 0;
    let pressed = d.itemState & ODS_SELECTED != 0;
    let primary = d.CtlID == PRIMARY as u32;
    let (bg, fg, border) = if disabled {
        (0x302a25, 0x9b8e82, 0x3b342d)
    } else if primary {
        (if pressed { 0x8dbd5e } else { ACCENT }, INK, ACCENT)
    } else {
        (if pressed { 0x473b30 } else { 0x302a24 }, TEXT, OUTLINE)
    };
    let r = d.rcItem;
    fill(d.hDC, r, BG);
    unsafe {
        let brush = CreateSolidBrush(bg);
        let pen = CreatePen(PS_SOLID, 1, border);
        let oldb = SelectObject(d.hDC, brush);
        let oldp = SelectObject(d.hDC, pen);
        RoundRect(d.hDC, r.left, r.top, r.right, r.bottom, 9, 9);
        SelectObject(d.hDC, oldb);
        SelectObject(d.hDC, oldp);
        DeleteObject(brush);
        DeleteObject(pen);
        let mut text = [0u16; 256];
        let n = GetWindowTextW(d.hwndItem, text.as_mut_ptr(), text.len() as i32).max(0);
        let f = SendMessageW(d.hwndItem, WM_GETFONT, 0, 0) as HGDIOBJ;
        let oldf = if f.is_null() {
            null_mut()
        } else {
            SelectObject(d.hDC, f)
        };
        SetTextColor(d.hDC, fg);
        SetBkMode(d.hDC, TRANSPARENT as i32);
        let mut r = r;
        DrawTextW(
            d.hDC,
            text.as_ptr(),
            n,
            &mut r,
            DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS,
        );
        if !oldf.is_null() {
            SelectObject(d.hDC, oldf);
        }
        if d.itemState & ODS_FOCUS != 0 && !disabled {
            let r = rect(
                r.left + 4,
                r.top + 4,
                r.right - r.left - 8,
                r.bottom - r.top - 8,
            );
            DrawFocusRect(d.hDC, &r);
        }
    }
    1
}
fn progress_text(l: Lang, label: &str, pct: Option<u32>) -> String {
    let name = match label {
        "Installed files" => l.t(
            "Checking files already installed",
            "Vérification des fichiers déjà installés",
        ),
        "Manifest" => l.t("Checking release", "Vérification de la version"),
        "Game" => l.t("Downloading game", "Téléchargement du jeu"),
        "Differential update" => l.t("Downloading update", "Téléchargement de la mise à jour"),
        "Launcher" => l.t("Updating launcher", "Mise à jour du launcher"),
        "Repair download" => l.t("Downloading repair files", "Téléchargement pour réparation"),
        _ => l.t(
            "Preparing full download",
            "Préparation du téléchargement complet",
        ),
    };
    match pct {
        Some(100) => l
            .t(
                "Download complete; checking files.",
                "Téléchargement terminé ; vérification des fichiers.",
            )
            .into(),
        Some(pct) => format!("{name} — {pct}%"),
        None => name.into(),
    }
}
unsafe extern "system" fn wndproc(hwnd: HWND, msg: u32, w: WPARAM, l: LPARAM) -> LRESULT {
    match msg {
        WM_CREATE => {
            let lang = Lang::current();
            let brush = unsafe { CreateSolidBrush(BG) };
            let panel_brush = unsafe { CreateSolidBrush(PANEL) };
            let header_font = font(38, 800);
            let title_font = font(24, 650);
            let body_font = font(18, 400);
            let small_font = font(15, 400);
            let button_font = font(18, 650);
            label(hwnd, "FRAYSHIFT", 204, (28, 17, 300, 45), header_font);
            label(
                hwnd,
                lang.t("//  GAME LAUNCHER", "//  LANCEUR DU JEU"),
                0,
                (313, 34, 355, 25),
                small_font,
            );
            let title = label(hwnd, "", STATUS_TITLE, (43, 93, 620, 35), title_font);
            let status = label(hwnd, "", STATUS, (45, 134, 610, 47), body_font);
            let primary = button(hwnd, "", PRIMARY, (44, 190, 303, 46), button_font);
            let update = button(
                hwnd,
                lang.t("Check for updates", "Rechercher une mise à jour"),
                UPDATE,
                (359, 190, 305, 46),
                body_font,
            );
            let cancel_button = button(
                hwnd,
                lang.t("Pause", "Pause"),
                CANCEL,
                (560, 245, 104, 30),
                small_font,
            );
            label(
                hwnd,
                lang.t("INSTALLATION FOLDER", "DOSSIER D’INSTALLATION"),
                0,
                (28, 291, 380, 22),
                small_font,
            );
            let path = label(hwnd, "", DETAIL, (28, 318, 530, 27), body_font);
            let location_button = button(
                hwnd,
                lang.t("Change", "Modifier"),
                LOCATION,
                (563, 306, 117, 36),
                body_font,
            );
            label(
                hwnd,
                lang.t("MANAGE GAME", "GÉRER LE JEU"),
                0,
                (28, 360, 360, 22),
                small_font,
            );
            let manage = [
                button(
                    hwnd,
                    lang.t("Verify files", "Vérifier les fichiers"),
                    VERIFY,
                    (28, 385, 210, 39),
                    body_font,
                ),
                button(
                    hwnd,
                    lang.t("Repair game", "Réparer le jeu"),
                    REPAIR,
                    (249, 385, 210, 39),
                    body_font,
                ),
                button(
                    hwnd,
                    lang.t("Restore previous", "Version précédente"),
                    ROLLBACK,
                    (470, 385, 210, 39),
                    body_font,
                ),
            ];
            let zip = button(
                hwnd,
                lang.t("ZIP / official releases", "ZIP / versions officielles"),
                ZIP,
                (28, 442, 215, 36),
                body_font,
            );
            label(
                hwnd,
                lang.t(
                    "No background service. Player data stays separate.",
                    "Aucun service en arrière-plan. Sauvegardes séparées.",
                ),
                0,
                (247, 451, 440, 28),
                small_font,
            );
            let key = client::production_key();
            let (installed, previous) = location::installation_hint();
            let ui = Ui {
                status,
                title,
                path,
                primary,
                update,
                zip,
                manage,
                cancel_button,
                location_button,
                brush,
                panel_brush,
                header_font,
                title_font,
                body_font,
                small_font,
                button_font,
                rx: None,
                cancel: Arc::new(AtomicBool::new(false)),
                closing: false,
                key,
                installed,
                previous,
                active: None,
                retry: None,
                percent: None,
                lang,
            };
            refresh(&ui);
            describe(&ui);
            UI.with_borrow_mut(|s| *s = Some(ui));
            if key.is_some() && installed {
                begin(hwnd, Action::Update);
            }
            0
        }
        WM_DRAWITEM => {
            if l == 0 {
                0
            } else {
                draw_button(unsafe { &*(l as *const DRAWITEMSTRUCT) })
            }
        }
        WM_COMMAND => {
            match (w & 0xffff) as u16 {
                PRIMARY => {
                    let action = UI.with_borrow(|s| s.as_ref().and_then(|ui| mode(ui).primary()));
                    if let Some(action) = action {
                        begin(hwnd, action);
                    }
                }
                UPDATE => begin(hwnd, Action::Update),
                VERIFY => begin(hwnd, Action::Verify),
                REPAIR => begin(hwnd, Action::Repair),
                ROLLBACK => {
                    if !UI.with_borrow(|s| {
                        s.as_ref()
                            .is_some_and(|ui| mode(ui).allows(Action::Rollback, ui.previous))
                    }) {
                        return 0;
                    }
                    let lang = UI.with_borrow(|s| s.as_ref().map(|u| u.lang).unwrap_or(Lang::En));
                    if unsafe {
                        MessageBoxW(hwnd,wide(lang.t("Restore the last verified version? Player data stays in place.","Restaurer la version précédente vérifiée ? Vos sauvegardes restent en place.")).as_ptr(),wide("FRAYSHIFT").as_ptr(),MB_YESNO|MB_ICONQUESTION)
                    } == IDYES
                    {
                        begin(hwnd, Action::Rollback);
                    }
                }
                ZIP => {
                    if !UI.with_borrow(|s| s.as_ref().is_some_and(|ui| mode(ui) != Mode::Busy)) {
                        return 0;
                    }
                    let result = unsafe {
                        ShellExecuteW(
                            hwnd,
                            wide("open").as_ptr(),
                            wide("https://github.com/zouavi/FRAYSHIFT/releases").as_ptr(),
                            null_mut(),
                            null_mut(),
                            SW_SHOWNORMAL,
                        )
                    };
                    if result as isize <= 32 {
                        UI.with_borrow(|s| {
                            if let Some(ui) = s.as_ref() {
                                set(
                                    ui.status,
                                    ui.lang.t(
                                        "Could not open the official release page.",
                                        "Impossible d'ouvrir la page officielle.",
                                    ),
                                );
                            }
                        });
                    }
                }
                CANCEL => UI.with_borrow(|s| {
                    if let Some(ui) = s.as_ref()
                        && may_pause(ui.active, ui.cancel.load(Ordering::Relaxed), ui.closing)
                    {
                        ui.cancel.store(true, Ordering::Relaxed);
                        unsafe { EnableWindow(ui.cancel_button, 0) };
                        set(
                            ui.status,
                            ui.lang.t(
                                "Pause requested. Finishing the current safe step.",
                                "Pause demandée. Fin de l'étape en cours en sécurité.",
                            ),
                        );
                    }
                }),
                LOCATION => {
                    if !UI.with_borrow(|s| {
                        s.as_ref().is_some_and(|ui| {
                            mode(ui) != Mode::Busy
                                && std::env::var_os("FRAYSHIFT_INSTALL_ROOT").is_none()
                        })
                    }) {
                        return 0;
                    }
                    let lang = UI.with_borrow(|s| s.as_ref().map(|u| u.lang).unwrap_or(Lang::En));
                    match location::choose_folder(
                        hwnd,
                        lang.t(
                            "Choose the directory where FRAYSHIFT will be installed.",
                            "Choisissez le disque ou dossier d'installation de FRAYSHIFT.",
                        ),
                    ) {
                        Ok(Some(path)) => {
                            let agree = if location::leaving_needs_confirmation() {
                                (unsafe {
                                    MessageBoxW(hwnd,wide(lang.t("Changing the folder does not move your existing game or saves. Continue?","Changer le dossier ne déplace pas le jeu ni vos sauvegardes actuelles. Continuer ?")).as_ptr(),wide("FRAYSHIFT").as_ptr(),MB_YESNO|MB_ICONQUESTION)
                                }) == IDYES
                            } else {
                                true
                            };
                            if agree {
                                let result = location::save_path(&path);
                                UI.with_borrow_mut(|s| {
                                    if let Some(ui) = s.as_mut() {
                                        match result {
                                            Ok(()) => {
                                                (ui.installed, ui.previous) =
                                                    location::installation_hint();
                                                ui.retry = None;
                                                refresh(ui);
                                                describe(ui);
                                            }
                                            Err(e) => set(ui.status, &e),
                                        }
                                    }
                                });
                            }
                        }
                        Ok(None) => {}
                        Err(e) => UI.with_borrow(|s| {
                            if let Some(ui) = s.as_ref() {
                                set(ui.status, &e);
                            }
                        }),
                    }
                }
                _ => {}
            }
            0
        }
        WM_TIMER => {
            let mut close = false;
            UI.with_borrow_mut(|s| {
                if let Some(ui) = s.as_mut() {
                    let events: Vec<_> = ui
                        .rx
                        .as_ref()
                        .map(|r| worker_events(r, ui.lang))
                        .unwrap_or_default();
                    for e in events {
                        match e {
                            Event::Progress(label, pct) => {
                                ui.percent = pct;
                                if !ui.cancel.load(Ordering::Relaxed) && !ui.closing {
                                    set(ui.status, &progress_text(ui.lang, &label, pct));
                                }
                                unsafe { InvalidateRect(hwnd, &rect(45, 253, 499, 9), 1) };
                            }
                            Event::Done(result) => {
                                unsafe {
                                    KillTimer(hwnd, 1);
                                }
                                ui.rx = None;
                                let active = ui.active.take();
                                (ui.installed, ui.previous) = location::installation_hint();
                                ui.percent = None;
                                if matches!(&result, Err(e) if resumable_error(e)) {
                                    ui.retry = active;
                                } else if result.is_ok()
                                    && matches!(active, Some(Action::Update | Action::Rollback))
                                {
                                    ui.retry = None;
                                }
                                refresh(ui);
                                match result {
                                    Ok(t) => set(ui.status, &completed_text(active, &t, ui.lang)),
                                    Err(e) => set(ui.status, &error_text(&e, ui.lang)),
                                }
                                unsafe { InvalidateRect(hwnd, std::ptr::null(), 1) };
                                if ui.closing {
                                    close = true;
                                }
                            }
                            Event::Exit => {
                                unsafe {
                                    KillTimer(hwnd, 1);
                                }
                                close = true;
                            }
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
        WM_CTLCOLORSTATIC => UI.with(|s| {
            if let Ok(state) = s.try_borrow()
                && let Some(ui) = state.as_ref()
            {
                let id = unsafe { GetDlgCtrlID(l as HWND) } as u16;
                let (brush, bg, color) = if matches!(id, STATUS | STATUS_TITLE) {
                    (
                        ui.panel_brush,
                        PANEL,
                        if id == STATUS_TITLE { TEXT } else { MUTED },
                    )
                } else if id == DETAIL || id == 204 {
                    (ui.brush, BG, TEXT)
                } else {
                    (
                        ui.brush,
                        BG,
                        if l as HWND == ui.title { TEXT } else { MUTED },
                    )
                };
                unsafe {
                    SetTextColor(w as HDC, color);
                    SetBkColor(w as HDC, bg);
                }
                brush as LRESULT
            } else {
                unsafe { DefWindowProcW(hwnd, msg, w, l) }
            }
        }),
        WM_ERASEBKGND => {
            let mut r: RECT = unsafe { std::mem::zeroed() };
            unsafe {
                GetClientRect(hwnd, &mut r);
            };
            fill(w as HDC, r, BG);
            fill(w as HDC, rect(24, 81, 660, 195), PANEL);
            fill(w as HDC, rect(24, 81, 3, 195), ACCENT);
            fill(w as HDC, rect(28, 350, 652, 1), OUTLINE);
            fill(w as HDC, rect(28, 432, 652, 1), OUTLINE);
            UI.with(|s| {
                if let Ok(state) = s.try_borrow()
                    && let Some(ui) = state.as_ref()
                    && let Some(pct) = ui.percent
                {
                    fill(w as HDC, rect(45, 253, 499, 9), OUTLINE);
                    fill(
                        w as HDC,
                        rect(45, 253, (499 * pct.min(100) / 100) as i32, 9),
                        ACCENT,
                    );
                }
            });
            1
        }
        WM_CLOSE => {
            let busy = UI.with_borrow_mut(|s| {
                if let Some(ui) = s.as_mut()
                    && ui.rx.is_some()
                {
                    ui.closing = true;
                    if ui.active.is_some_and(Action::can_pause) {
                        ui.cancel.store(true, Ordering::Relaxed);
                    }
                    unsafe { EnableWindow(ui.cancel_button, 0) };
                    set(
                        ui.status,
                        ui.lang.t(
                            "Finishing safely before closing.",
                            "Fin sécurisée avant fermeture.",
                        ),
                    );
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
                        DeleteObject(ui.panel_brush);
                        for f in [
                            ui.header_font,
                            ui.title_font,
                            ui.body_font,
                            ui.small_font,
                            ui.button_font,
                        ] {
                            DeleteObject(f);
                        }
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
            720,
            540,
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
        let dark: i32 = 1;
        let _ = windows_sys::Win32::Graphics::Dwm::DwmSetWindowAttribute(
            hwnd,
            20,
            (&dark as *const i32).cast(),
            4,
        );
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
            if IsDialogMessageW(hwnd, &msg) == 0 {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }
    }
    Ok(())
}
#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn main_action_matches_truth() {
        assert_eq!(Mode::from(false, false, false).primary(), None);
        assert_eq!(
            Mode::from(true, false, false).primary(),
            Some(Action::Update)
        );
        assert_eq!(Mode::from(true, true, false).primary(), Some(Action::Play));
        assert_eq!(Mode::from(true, true, true).primary(), None);
        assert_eq!(
            Mode::Ready.primary_text(Lang::Fr, None),
            "JOUER À FRAYSHIFT"
        );
        assert_eq!(
            Mode::Install.primary_text(Lang::Fr, Some(Action::Update)),
            "REPRENDRE L'INSTALLATION"
        );
        assert_eq!(
            Mode::Ready.primary_text(Lang::En, Some(Action::Update)),
            "PLAY FRAYSHIFT"
        );
        assert_eq!(
            Mode::Ready.update_text(Lang::En, Some(Action::Update)),
            "Resume update"
        );
        assert_eq!(
            Mode::Ready.repair_text(Lang::En, Some(Action::Repair)),
            "Resume repair"
        );
    }
    #[test]
    fn unavailable_actions_are_rejected_even_without_button_state() {
        for action in [
            Action::Update,
            Action::Verify,
            Action::Play,
            Action::Repair,
            Action::Rollback,
        ] {
            assert!(!Mode::Setup.allows(action, true));
            assert!(!Mode::Busy.allows(action, true));
            assert_eq!(Mode::Install.allows(action, true), action == Action::Update);
            assert_eq!(
                Mode::Ready.allows(action, false),
                action != Action::Rollback
            );
            assert!(Mode::Ready.allows(action, true));
        }
    }
    #[test]
    fn only_a_download_worker_has_a_pause_action() {
        for action in [
            Action::Update,
            Action::Verify,
            Action::Play,
            Action::Repair,
            Action::Rollback,
        ] {
            assert_eq!(
                may_pause(Some(action), false, false),
                matches!(action, Action::Update | Action::Repair)
            );
            assert!(!may_pause(Some(action), true, false));
            assert!(!may_pause(Some(action), false, true));
        }
        assert!(!may_pause(None, false, false));
    }
    #[test]
    fn progress_is_not_invented_for_unknown_totals_or_final_verification() {
        assert_eq!(download_percent(0, 0), None);
        assert_eq!(download_percent(3, 10), Some(30));
        assert_eq!(download_percent(u64::MAX, 1), Some(100));
        assert!(!progress_text(Lang::En, "Installed files", None).contains('%'));
        assert!(progress_text(Lang::Fr, "Game", Some(100)).contains("vérification"));
        assert!(!progress_text(Lang::Fr, "Game", Some(100)).contains("100%"));
    }
    #[test]
    fn localized_status_distinguishes_pause_noop_and_installed_release() {
        assert!(paused_error("Download paused"));
        assert!(!paused_error("download interrupted; resume available"));
        assert!(resumable_error("download interrupted; resume available"));
        assert!(error_text("download paused", Lang::Fr).contains("pause"));
        assert!(
            completed_text(
                Some(Action::Update),
                "Already up to date (or a previous version was intentionally restored).",
                Lang::Fr
            )
            .contains("Aucune modification")
        );
        assert!(
            completed_text(
                Some(Action::Update),
                "Installed and verified v1.0.2",
                Lang::Fr
            )
            .contains("v1.0.2")
        );
        assert_eq!(
            error_text("technical detail", Lang::Fr),
            "Interrompu : technical detail"
        );
        assert_eq!(
            error_text(
                "Not enough free disk space: 123 MiB needed, 45 MiB available. Nothing was changed.",
                Lang::Fr
            ),
            "Espace disque insuffisant : 123 Mio nécessaires, 45 Mio libres. Rien n'a changé."
        );
    }
}

#[cfg(test)]
mod worker_event_tests {
    use super::*;

    #[test]
    fn idle_worker_has_no_fake_completion() {
        let (_tx, rx) = mpsc::channel();
        assert!(worker_events(&rx, Lang::En).is_empty());
    }

    #[test]
    fn disconnected_worker_finishes_with_error_after_progress() {
        let (tx, rx) = mpsc::channel();
        assert!(
            tx.send(Event::Progress("Repair".to_owned(), Some(45)))
                .is_ok()
        );
        drop(tx);
        let events = worker_events(&rx, Lang::Fr);
        assert!(matches!(
            &events[..],
            [Event::Progress(_, Some(45)), Event::Done(Err(_))]
        ));
    }

    #[test]
    fn normal_completion_is_not_followed_by_disconnection_error() {
        let (tx, rx) = mpsc::channel();
        assert!(tx.send(Event::Done(Ok("Verified".to_owned()))).is_ok());
        drop(tx);
        assert!(matches!(
            &worker_events(&rx, Lang::En)[..],
            [Event::Done(Ok(_))]
        ));
    }

    #[test]
    fn exit_is_terminal() {
        let (tx, rx) = mpsc::channel();
        assert!(tx.send(Event::Exit).is_ok());
        assert!(tx.send(Event::Done(Ok("Ignored".to_owned()))).is_ok());
        drop(tx);
        assert!(matches!(&worker_events(&rx, Lang::En)[..], [Event::Exit]));
    }
}
