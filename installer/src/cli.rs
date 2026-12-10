// Command-line use of the same installer:
//   SC2DragFix-Setup.exe --list                        [--root "D:\StarCraft II"]
//   SC2DragFix-Setup.exe --install current|all|BaseNNNNN [--no-dxvk] [--root ...]
//   SC2DragFix-Setup.exe --remove  current|all|BaseNNNNN [--root ...]
// Exit code 0 = done, 1 = something failed, 2 = bad arguments.

use crate::core;
use std::path::PathBuf;

const USAGE: &str = "SC2DragFix Setup

  SC2DragFix-Setup.exe                     open the window
  SC2DragFix-Setup.exe --list              list the game's builds and whether the fix is in each
  SC2DragFix-Setup.exe --install current   install on the newest build (or: all, or a name like Base98745)
  SC2DragFix-Setup.exe --remove all        remove from every build (or: current, or a name)

  --no-dxvk                use Windows' own Direct3D instead of the DXVK that comes with this
  --root \"D:\\StarCraft II\"   the StarCraft II folder, if it isn't found by itself
";

pub fn attach_console() {
    use windows_sys::Win32::System::Console::{AttachConsole, ATTACH_PARENT_PROCESS};
    unsafe {
        AttachConsole(ATTACH_PARENT_PROCESS);
    }
    println!();
}

pub fn run(args: &[String]) -> i32 {
    let mut root: Option<PathBuf> = None;
    let mut action: Option<(&str, String)> = None;
    let mut want_dxvk = true;
    let mut it = args.iter();
    while let Some(a) = it.next() {
        match a.as_str() {
            "--root" => root = it.next().map(PathBuf::from),
            "--no-dxvk" => want_dxvk = false,
            "--list" => action = Some(("list", String::new())),
            "--install" | "--remove" => match it.next() {
                Some(t) => action = Some((if a == "--install" { "install" } else { "remove" }, t.clone())),
                None => {
                    print!("{}", USAGE);
                    return 2;
                }
            },
            "--help" | "-h" | "/?" => {
                print!("{}", USAGE);
                return 0;
            }
            _ => {
                println!("Unknown argument: {}\n", a);
                print!("{}", USAGE);
                return 2;
            }
        }
    }
    let Some((action, target)) = action else {
        print!("{}", USAGE);
        return 2;
    };

    let root = match root {
        Some(r) => match core::normalize_root(&r) {
            Some(r) => r,
            None => {
                println!("No Versions folder in {}. Give the StarCraft II folder (the one that contains Versions).", r.display());
                return 1;
            }
        },
        None => match core::find_installs().into_iter().next() {
            Some(r) => r,
            None => {
                println!("Could not find StarCraft II. Run again with --root \"<the folder that contains Versions>\".");
                return 1;
            }
        },
    };
    let builds = core::builds(&root);
    println!("StarCraft II: {}", root.display());
    if builds.is_empty() {
        println!("No Versions\\Base* folders there.");
        return 1;
    }
    if action == "list" {
        for (i, b) in builds.iter().enumerate() {
            println!("  {:<12} {}{}", b.name, b.state.text(), if i == 0 { "  (current)" } else { "" });
        }
        return 0;
    }

    let chosen: Vec<&core::Build> = match target.to_lowercase().as_str() {
        "all" => builds.iter().collect(),
        "current" => builds.iter().take(1).collect(),
        t => builds.iter().filter(|b| b.name.to_lowercase() == t).collect(),
    };
    if chosen.is_empty() {
        println!("No build called {} here. Use current, all, or one of the names from --list.", target);
        return 2;
    }
    if core::sc2_running() {
        println!("StarCraft II is running. Close it first.");
        return 1;
    }
    let dll = if action == "install" {
        match core::load_dll() {
            Ok(d) => Some(d),
            Err(e) => {
                println!("{}", e);
                return 1;
            }
        }
    } else {
        None
    };
    let dxvk = if want_dxvk { core::load_dxvk() } else { None };
    if dll.is_some() && want_dxvk && dxvk.is_none() {
        println!("DXVK is missing from the \"Drag and drop\" folder. Unzip everything again, or add --no-dxvk.");
        return 1;
    }
    let mut rc = 0;
    for b in chosen {
        let r = match &dll {
            Some(_) if !b.has_exe => {
                println!("  {:<12} skipped (no SC2_x64.exe)", b.name);
                continue;
            }
            Some(d) => core::install(&b.dir, d, dxvk.as_ref()),
            None => core::remove(&b.dir),
        };
        match r {
            Ok(m) => println!("  {:<12} {}", b.name, m),
            Err(e) => {
                println!("  {:<12} failed: {}", b.name, core::explain(&e));
                rc = 1;
            }
        }
    }
    rc
}
