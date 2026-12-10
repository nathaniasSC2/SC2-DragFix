// SC2DragFix Setup: puts the fix's d3d9.dll into StarCraft II's Versions\Base* folders and takes
// it out again. It is only an installer; the fix itself is the d3d9.dll shipped next to it.
#![windows_subsystem = "windows"]

mod cli;
mod core;
mod gui;

use std::path::PathBuf;

fn main() {
    let args: Vec<String> = std::env::args().skip(1).collect();
    // No arguments, or only --root <folder> (used by "Restart as administrator"): the window.
    // Anything else is the command line.
    match args.as_slice() {
        [] => gui::run(None),
        [flag, root] if flag == "--root" => gui::run(Some(PathBuf::from(root))),
        _ => {
            cli::attach_console();
            std::process::exit(cli::run(&args));
        }
    }
}
