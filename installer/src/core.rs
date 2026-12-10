// Finding StarCraft II, reading what is in each Versions\Base* folder, and installing / removing
// the fix there:
//   d3d9.dll        the fix (forwards every Direct3D call to d3d9_real.dll)
//   d3d9_real.dll   what it forwards to: the d3d9.dll that was already there (DXVK's, usually),
//                   renamed; or else the DXVK that comes with Setup; or else a copy of Windows' own
//   sc2dragfix_inproc.ini  the fix's settings
// Removing puts the folder back the way it was.

use sha2::{Digest, Sha256};
use std::fs;
use std::io;
use std::path::{Path, PathBuf};

pub const RELEASE_DLL_SHA256: &str = "0d0edabbe856e9e3954c120bf48bee2b863fd2e5079bd7aad7127118cc55aa79";
/// The zip's folder for people who install by hand. Setup installs the same files.
const FILES: &str = "Drag and drop";
/// The DXVK in there: x64\d3d9.dll from the official release, renamed to d3d9_real.dll.
pub const DXVK_VERSION: &str = "3.2.1";
pub const DXVK_SHA256: &str = "4dfa75535232d7197e20d03a04e4929883d0c8090338cd3d6a9d611d9bedb3db";
const OURS: &str = "d3d9.dll";
const REAL: &str = "d3d9_real.dll";
const INI: &str = "sc2dragfix_inproc.ini";

/// What the fix forwards to, or what a d3d9.dll that is not the fix is.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Kind {
    System,  // a copy of Windows' own d3d9.dll
    Bundled, // the DXVK Setup brought
    Dxvk,    // a DXVK the user already had
    Other, // some other d3d9.dll the user had (kept and restored like DXVK)
}

#[derive(Clone, Debug, PartialEq)]
pub enum State {
    Clean,
    Foreign(Kind),                          // a d3d9.dll that is not the fix; fix not installed
    Installed { backend: Kind },
    Replaced(Kind),                         // the fix's d3d9_real.dll is there but d3d9.dll was replaced (e.g. DXVK installed afterwards)
    Broken(&'static str),
}

impl State {
    pub fn removable(&self) -> bool {
        matches!(self, State::Installed { .. } | State::Replaced(_) | State::Broken(_))
    }
    pub fn installed(&self) -> bool {
        matches!(self, State::Installed { .. })
    }
    pub fn text(&self) -> String {
        match self {
            State::Clean => "Not installed".into(),
            State::Foreign(Kind::Dxvk) => "Not installed (DXVK is here)".into(),
            State::Foreign(_) => "Not installed (another d3d9.dll is here)".into(),
            State::Installed { backend: Kind::Bundled } => "Installed, with DXVK".into(),
            State::Installed { backend: Kind::Dxvk } => "Installed, with your own DXVK".into(),
            State::Installed { backend: Kind::Other } => "Installed, with your other d3d9.dll".into(),
            State::Installed { backend: Kind::System } => "Installed".into(),
            State::Replaced(Kind::Dxvk) => "DXVK replaced the fix: install again".into(),
            State::Replaced(_) => "Another d3d9.dll replaced the fix: install again".into(),
            State::Broken(why) => (*why).into(),
        }
    }
}

pub struct Build {
    pub name: String,
    pub dir: PathBuf,
    pub has_exe: bool,
    pub state: State,
}

// ---------------------------------------------------------------- files

fn contains(path: &Path, needle: &[u8]) -> bool {
    match fs::read(path) {
        Ok(b) => b.windows(needle.len()).any(|w| w == needle),
        Err(_) => false,
    }
}

fn utf16(s: &str) -> Vec<u8> {
    s.encode_utf16().flat_map(|c| c.to_le_bytes()).collect()
}

/// The fix's DLL is small and carries its ini's name.
fn is_fix(path: &Path) -> bool {
    let small = fs::metadata(path).map(|m| m.len() < 2 * 1024 * 1024).unwrap_or(false);
    small && contains(path, &utf16(INI))
}

/// DXVK's d3d9.dll is ~7 MB and contains the string DXVK; Windows' is ~1.8 MB.
fn is_dxvk(path: &Path) -> bool {
    let big = fs::metadata(path).map(|m| m.len() > 4 * 1024 * 1024).unwrap_or(false);
    big || contains(path, b"DXVK")
}

fn kind_of(path: &Path) -> Kind {
    if is_dxvk(path) {
        Kind::Dxvk
    } else {
        Kind::Other
    }
}

fn sha256(bytes: &[u8]) -> String {
    Sha256::digest(bytes).iter().map(|b| format!("{:02x}", b)).collect()
}

fn ini_value(dir: &Path, key: &str) -> Option<String> {
    let text = fs::read_to_string(dir.join(INI)).ok()?;
    text.lines().find_map(|l| {
        let (k, v) = l.split_once('=')?;
        (k.trim() == key).then(|| v.trim().to_string())
    })
}

/// What d3d9_real.dll is. The file decides. Only a file that is byte for byte the DXVK Setup put
/// there (the ini has its SHA-256) counts as Setup's own; any other DXVK is the user's and is put
/// back on removal. The ini's backend=dxvk (written whenever an existing d3d9.dll was kept)
/// protects a kept file that does not look like DXVK.
fn backend_of(dir: &Path) -> Kind {
    let real = dir.join(REAL);
    if is_dxvk(&real) {
        let brought = ini_value(dir, "dxvk_sha256");
        if brought.is_some() && brought == fs::read(&real).ok().map(|b| sha256(&b)) {
            Kind::Bundled
        } else {
            Kind::Dxvk
        }
    } else if ini_value(dir, "backend").as_deref() == Some("dxvk") {
        Kind::Other
    } else {
        Kind::System
    }
}

pub fn inspect(dir: &Path) -> State {
    let ours = dir.join(OURS);
    let real = dir.join(REAL);
    match (ours.is_file(), real.is_file()) {
        (false, false) => State::Clean,
        (true, false) if is_fix(&ours) => {
            State::Broken("Broken: d3d9_real.dll is missing, the game won't start. Install or Remove fixes it.")
        }
        (true, false) => State::Foreign(kind_of(&ours)),
        (true, true) if is_fix(&ours) => State::Installed { backend: backend_of(dir) },
        (true, true) => State::Replaced(kind_of(&ours)),
        (false, true) => State::Broken("Half removed: d3d9_real.dll is left. Install or Remove fixes it."),
    }
}

fn system_d3d9() -> PathBuf {
    let win = std::env::var_os("SystemRoot").unwrap_or_else(|| "C:\\Windows".into());
    PathBuf::from(win).join("System32").join("d3d9.dll")
}

fn write_ini(dir: &Path, backend: Kind, dxvk: Option<&Dll>) -> io::Result<()> {
    let backend = match (backend, dxvk) {
        (Kind::System, _) => "backend=system\r\n".to_string(),
        (Kind::Bundled, Some(d)) => format!("backend=bundled\r\ndxvk_sha256={}\r\n", d.sha256),
        _ => "backend=dxvk\r\n".to_string(),
    };
    let text = format!("[inproc]\r\nmode=fixhook\r\nhud_zone=1\r\n{}", backend);
    fs::write(dir.join(INI), text)
}

/// Puts the fix in a build's folder. `dxvk` is the DXVK to run the game on where the user has no
/// d3d9.dll of their own; None means Windows' own Direct3D there.
pub fn install(dir: &Path, dll: &Dll, dxvk: Option<&Dll>) -> io::Result<String> {
    let ours = dir.join(OURS);
    let real = dir.join(REAL);
    let has_ours = ours.is_file();
    let ours_is_fix = has_ours && is_fix(&ours);
    let kept = if real.is_file() {
        if has_ours && !ours_is_fix {
            // Something (usually a DXVK update) replaced the fix: that file is what to forward to now.
            let k = kind_of(&ours);
            fs::remove_file(&real)?;
            fs::rename(&ours, &real)?;
            k
        } else {
            backend_of(dir)
        }
    } else if has_ours && !ours_is_fix {
        let k = kind_of(&ours);
        fs::rename(&ours, &real)?;
        k
    } else {
        Kind::System
    };
    let backend = match (kept, dxvk) {
        // Something of the user's own: never touched.
        (Kind::Dxvk | Kind::Other, _) => kept,
        (_, Some(d)) => {
            fs::write(&real, &d.bytes)?;
            Kind::Bundled
        }
        (_, None) => {
            fs::copy(system_d3d9(), &real)?;
            Kind::System
        }
    };
    write_ini(dir, backend, dxvk)?;
    fs::write(&ours, &dll.bytes)?;
    Ok(match backend {
        Kind::System => "installed, without DXVK".into(),
        Kind::Bundled => format!("installed, with DXVK {}", DXVK_VERSION),
        Kind::Dxvk => "installed, your own DXVK kept".into(),
        Kind::Other => "installed, your d3d9.dll kept".into(),
    })
}

pub fn remove(dir: &Path) -> io::Result<String> {
    let ours = dir.join(OURS);
    let real = dir.join(REAL);
    let ini = dir.join(INI);
    let ours_is_fix = ours.is_file() && is_fix(&ours);
    if !real.is_file() && !ours_is_fix {
        return Ok("not installed".into());
    }
    let mut msg = String::from("removed");
    if ours_is_fix {
        fs::remove_file(&ours)?;
    }
    if real.is_file() {
        let backend = backend_of(dir);
        if !ours.exists() && matches!(backend, Kind::Dxvk | Kind::Other) {
            fs::rename(&real, &ours)?;
            msg = if backend == Kind::Dxvk { "removed, your own DXVK put back".into() } else { "removed, your d3d9.dll put back".into() };
        } else {
            fs::remove_file(&real)?;
        }
    }
    match fs::remove_file(&ini) {
        Err(e) if e.kind() != io::ErrorKind::NotFound => return Err(e),
        _ => {}
    }
    Ok(msg)
}

pub fn explain(e: &io::Error) -> String {
    match e.raw_os_error() {
        Some(5) => "access denied (restart as administrator)".into(),
        Some(32) | Some(33) => "a file is in use (close StarCraft II)".into(),
        _ => e.to_string(),
    }
}

pub fn is_access_denied(e: &io::Error) -> bool {
    e.raw_os_error() == Some(5) || e.kind() == io::ErrorKind::PermissionDenied
}

// ---------------------------------------------------------------- finding the game

/// The StarCraft II folder (the one with Versions in it) for whatever the user picked.
pub fn normalize_root(p: &Path) -> Option<PathBuf> {
    let mut cur = Some(p);
    for _ in 0..3 {
        let d = cur?;
        if d.join("Versions").is_dir() {
            return Some(d.to_path_buf());
        }
        cur = d.parent();
    }
    None
}

fn same_path(a: &Path, b: &Path) -> bool {
    let n = |p: &Path| p.to_string_lossy().trim_end_matches('\\').to_lowercase();
    n(a) == n(b)
}

pub fn add_root(roots: &mut Vec<PathBuf>, p: PathBuf) -> PathBuf {
    if let Some(r) = roots.iter().find(|r| same_path(r, &p)) {
        return r.clone();
    }
    roots.push(p.clone());
    p
}

fn fixed_drives() -> Vec<String> {
    use windows_sys::Win32::Storage::FileSystem::{GetDriveTypeW, GetLogicalDrives};
    const DRIVE_FIXED: u32 = 3;
    let mask = unsafe { GetLogicalDrives() };
    (0..26)
        .filter(|i| mask & (1 << i) != 0)
        .map(|i| format!("{}:\\", (b'A' + i as u8) as char))
        .filter(|d| {
            let w: Vec<u16> = d.encode_utf16().chain(Some(0)).collect();
            unsafe { GetDriveTypeW(w.as_ptr()) == DRIVE_FIXED }
        })
        .collect()
}

pub fn find_installs() -> Vec<PathBuf> {
    use winreg::enums::{HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE};
    use winreg::RegKey;
    let mut cands: Vec<PathBuf> = Vec::new();
    let reg = [
        (HKEY_LOCAL_MACHINE, r"SOFTWARE\WOW6432Node\Blizzard Entertainment\StarCraft II", "InstallPath"),
        (HKEY_LOCAL_MACHINE, r"SOFTWARE\Blizzard Entertainment\StarCraft II", "InstallPath"),
        (HKEY_CURRENT_USER, r"SOFTWARE\Blizzard Entertainment\StarCraft II", "InstallPath"),
        (HKEY_LOCAL_MACHINE, r"SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall\StarCraft II", "InstallLocation"),
        (HKEY_LOCAL_MACHINE, r"SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\StarCraft II", "InstallLocation"),
        (HKEY_LOCAL_MACHINE, r"SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall\StarCraft II Public Test", "InstallLocation"),
    ];
    for (hive, key, value) in reg {
        if let Ok(k) = RegKey::predef(hive).open_subkey(key) {
            if let Ok(v) = k.get_value::<String, _>(value) {
                if !v.is_empty() {
                    cands.push(PathBuf::from(v.trim_end_matches('\\')));
                }
            }
        }
    }
    for var in ["ProgramFiles(x86)", "ProgramFiles"] {
        if let Some(pf) = std::env::var_os(var) {
            cands.push(PathBuf::from(pf).join("StarCraft II"));
        }
    }
    for d in fixed_drives() {
        for sub in ["StarCraft II", r"Games\StarCraft II", r"Battle.net\StarCraft II", r"Program Files (x86)\StarCraft II"] {
            cands.push(PathBuf::from(&d).join(sub));
        }
    }
    let mut roots = Vec::new();
    for c in cands {
        if c.join("Versions").is_dir() {
            add_root(&mut roots, c);
        }
    }
    roots
}

/// Every Versions\Base<number> folder, newest first.
pub fn builds(root: &Path) -> Vec<Build> {
    let mut v: Vec<(u64, Build)> = Vec::new();
    if let Ok(rd) = fs::read_dir(root.join("Versions")) {
        for e in rd.flatten() {
            let name = e.file_name().to_string_lossy().to_string();
            let num = name.get(..4).filter(|p| p.eq_ignore_ascii_case("base")).and_then(|_| name[4..].parse::<u64>().ok());
            if let (Some(n), true) = (num, e.path().is_dir()) {
                let dir = e.path();
                v.push((
                    n,
                    Build { has_exe: dir.join("SC2_x64.exe").is_file(), state: inspect(&dir), name, dir },
                ));
            }
        }
    }
    v.sort_by_key(|a| std::cmp::Reverse(a.0));
    v.into_iter().map(|(_, b)| b).collect()
}

pub fn sc2_running() -> bool {
    use windows_sys::Win32::Foundation::{CloseHandle, INVALID_HANDLE_VALUE};
    use windows_sys::Win32::System::Diagnostics::ToolHelp::{
        CreateToolhelp32Snapshot, Process32FirstW, Process32NextW, PROCESSENTRY32W, TH32CS_SNAPPROCESS,
    };
    unsafe {
        let snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if snap == INVALID_HANDLE_VALUE {
            return false;
        }
        let mut pe: PROCESSENTRY32W = std::mem::zeroed();
        pe.dwSize = std::mem::size_of::<PROCESSENTRY32W>() as u32;
        let mut found = false;
        let mut ok = Process32FirstW(snap, &mut pe);
        while ok != 0 {
            let len = pe.szExeFile.iter().position(|&c| c == 0).unwrap_or(pe.szExeFile.len());
            let name = String::from_utf16_lossy(&pe.szExeFile[..len]).to_lowercase();
            if name == "sc2_x64.exe" || name == "sc2.exe" {
                found = true;
                break;
            }
            ok = Process32NextW(snap, &mut pe);
        }
        CloseHandle(snap);
        found
    }
}

// ---------------------------------------------------------------- the DLL we install

pub struct Dll {
    pub bytes: Vec<u8>,
    pub sha256: String,
}

impl Dll {
    pub fn is_release(&self) -> bool {
        self.sha256 == RELEASE_DLL_SHA256
    }
}

/// A file in the zip's drag and drop folder, next to this exe.
fn release_file(name: &str) -> Option<PathBuf> {
    Some(std::env::current_exe().ok()?.parent()?.join(FILES).join(name))
}

/// The DXVK that came with Setup, if it is there and is the official file.
pub fn load_dxvk() -> Option<Dll> {
    let bytes = fs::read(release_file(REAL)?).ok()?;
    let sha256 = sha256(&bytes);
    (sha256 == DXVK_SHA256).then_some(Dll { bytes, sha256 })
}

/// The fix.
pub fn load_dll() -> Result<Dll, String> {
    let path = release_file(OURS).ok_or("no folder")?;
    let bytes = fs::read(&path).map_err(|_| {
        "The \"Drag and drop\" folder isn't next to this program. Unzip everything first.".to_string()
    })?;
    if !is_fix(&path) {
        return Err("The d3d9.dll in the \"Drag and drop\" folder isn't SC2DragFix.".into());
    }
    let sha256 = sha256(&bytes);
    Ok(Dll { bytes, sha256 })
}

// ---------------------------------------------------------------- admin

pub fn is_admin() -> bool {
    unsafe { windows_sys::Win32::UI::Shell::IsUserAnAdmin() != 0 }
}

/// Start this exe again elevated, on the same StarCraft II folder. True if it started.
pub fn restart_as_admin(root: Option<&Path>) -> bool {
    use windows_sys::Win32::UI::Shell::ShellExecuteW;
    use windows_sys::Win32::UI::WindowsAndMessaging::SW_SHOWNORMAL;
    let Ok(exe) = std::env::current_exe() else { return false };
    let w = |s: &str| s.encode_utf16().chain(Some(0)).collect::<Vec<u16>>();
    let params = root.map(|r| format!("--root \"{}\"", r.display())).unwrap_or_default();
    let (verb, file, params) = (w("runas"), w(&exe.to_string_lossy()), w(&params));
    let r = unsafe {
        ShellExecuteW(std::ptr::null_mut(), verb.as_ptr(), file.as_ptr(), params.as_ptr(), std::ptr::null(), SW_SHOWNORMAL)
    };
    r as isize > 32
}
