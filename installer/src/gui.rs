// The window: pick the StarCraft II folder, see every build, install or remove per build or on all.

use crate::core::{self, Build, Dll};
use eframe::egui;
use std::path::PathBuf;

pub fn run(root: Option<PathBuf>) {
    let mut viewport = egui::ViewportBuilder::default()
        .with_title("SC2DragFix Setup")
        .with_inner_size([620.0, 460.0])
        .with_min_inner_size([480.0, 400.0]);
    if let Ok(icon) = eframe::icon_data::from_png_bytes(include_bytes!("../../docs/icon.png")) {
        viewport = viewport.with_icon(icon);
    }
    let options = eframe::NativeOptions { viewport, ..Default::default() };
    let _ = eframe::run_native("SC2DragFix Setup", options, Box::new(move |_cc| Ok(Box::new(App::new(root)))));
}

enum Target {
    One(usize),
    All,
}

enum Action {
    Install(Target),
    Remove(Target),
    Browse,
    Refresh,
    Admin,
}

struct App {
    roots: Vec<PathBuf>,
    root: Option<PathBuf>,
    builds: Vec<Build>,
    status: Option<(String, bool)>, // (text, is_error)
    need_admin: bool,
    is_admin: bool,
    dll: Result<Dll, String>,
    dxvk: Option<Dll>, // the DXVK that came with Setup
    use_dxvk: bool,
}

impl App {
    fn new(given: Option<PathBuf>) -> Self {
        let mut roots = core::find_installs();
        let mut status = None;
        let root = match given {
            Some(g) => match core::normalize_root(&g) {
                Some(r) => Some(core::add_root(&mut roots, r)),
                None => {
                    status = Some((format!("No Versions folder in {}.", g.display()), true));
                    roots.first().cloned()
                }
            },
            None => roots.first().cloned(),
        };
        let dxvk = core::load_dxvk();
        let mut app = App {
            use_dxvk: dxvk.is_some(),
            dxvk,
            roots,
            root,
            builds: Vec::new(),
            status,
            need_admin: false,
            is_admin: core::is_admin(),
            dll: core::load_dll(),
        };
        app.rescan();
        app
    }

    fn rescan(&mut self) {
        self.builds = self.root.as_deref().map(core::builds).unwrap_or_default();
    }

    fn apply(&mut self, install: bool, target: Target) {
        if core::sc2_running() {
            self.status = Some(("StarCraft II is running. Close it first.".into(), true));
            return;
        }
        let dll = match (&self.dll, install) {
            (Ok(d), true) => Some(d),
            (Err(e), true) => {
                self.status = Some((e.clone(), true));
                return;
            }
            _ => None,
        };
        let dxvk = self.dxvk.as_ref().filter(|_| self.use_dxvk);
        let idx: Vec<usize> = match target {
            Target::One(i) => vec![i],
            Target::All => (0..self.builds.len())
                .filter(|&i| if install { self.builds[i].has_exe } else { self.builds[i].state.removable() })
                .collect(),
        };
        let (mut done, mut errors) = (Vec::new(), Vec::new());
        self.need_admin = false;
        for i in idx {
            let b = &self.builds[i];
            let r = match dll {
                Some(d) => core::install(&b.dir, d, dxvk),
                None => core::remove(&b.dir),
            };
            match r {
                Ok(m) => done.push(format!("{}: {}", b.name, m)),
                Err(e) => {
                    self.need_admin |= core::is_access_denied(&e);
                    errors.push(format!("{}: {}", b.name, core::explain(&e)));
                }
            }
        }
        self.status = Some(if !errors.is_empty() {
            (errors.join("\n"), true)
        } else if done.is_empty() {
            ("Nothing to do.".into(), false)
        } else if done.len() == 1 {
            (format!("{}.", done[0]), false)
        } else {
            (format!("{} {} builds.", if install { "Installed on" } else { "Removed from" }, done.len()), false)
        });
        self.rescan();
    }

    fn browse(&mut self) {
        let Some(p) = rfd::FileDialog::new().set_title("Pick the StarCraft II folder").pick_folder() else { return };
        match core::normalize_root(&p) {
            Some(r) => {
                self.root = Some(core::add_root(&mut self.roots, r));
                self.status = None;
                self.rescan();
            }
            None => {
                self.status = Some((
                    format!("No Versions folder in {}. Pick the StarCraft II folder (the one that contains Versions).", p.display()),
                    true,
                ))
            }
        }
    }
}

/// Keep the end of a long path, which is the part that tells installs apart.
fn shorten(s: &str, max: usize) -> String {
    let n = s.chars().count();
    if n <= max || max < 8 {
        return s.to_string();
    }
    let tail: String = s.chars().skip(n - (max - 1)).collect();
    format!("…{}", tail)
}

const GREEN: egui::Color32 = egui::Color32::from_rgb(70, 170, 90);
const AMBER: egui::Color32 = egui::Color32::from_rgb(210, 150, 40);
const RED: egui::Color32 = egui::Color32::from_rgb(215, 70, 60);

impl eframe::App for App {
    fn ui(&mut self, ui: &mut egui::Ui, _frame: &mut eframe::Frame) {
        let ctx = ui.ctx().clone();
        let mut action: Option<Action> = None;
        let dll_ok = self.dll.is_ok();

        egui::Panel::bottom("footer").show(ui, |ui| {
            ui.add_space(4.0);
            ui.label("After every StarCraft II patch, run this again and install on the new build.");
            match &self.dll {
                Ok(d) if d.is_release() => {
                    ui.weak(format!("d3d9.dll: the release build, SHA-256 {}…", &d.sha256[..16]));
                }
                Ok(d) => {
                    ui.colored_label(AMBER, format!("d3d9.dll: not the release build, SHA-256 {}…", &d.sha256[..16]));
                }
                Err(e) => {
                    ui.colored_label(RED, e);
                }
            }
            ui.add_space(4.0);
        });

        egui::CentralPanel::default().show(ui, |ui| {
            ui.heading(format!("SC2DragFix {}", env!("CARGO_PKG_VERSION")));
            ui.label("Fixes the camera jump when you start a middle-mouse drag-scroll while the mouse is moving.");
            ui.add_space(10.0);

            ui.label("StarCraft II folder:");
            ui.horizontal(|ui| {
                let width = (ui.available_width() - 170.0).max(150.0);
                let shown = match &self.root {
                    Some(r) => shorten(&r.display().to_string(), (width / 8.0) as usize),
                    None => "not found, use Browse".into(),
                };
                let before = self.root.clone();
                egui::ComboBox::from_id_salt("root").selected_text(shown).width(width).show_ui(ui, |ui| {
                    for r in &self.roots {
                        ui.selectable_value(&mut self.root, Some(r.clone()), r.display().to_string());
                    }
                });
                if self.root != before {
                    action = Some(Action::Refresh);
                }
                if ui.button("Browse…").clicked() {
                    action = Some(Action::Browse);
                }
                if ui.button("Refresh").clicked() {
                    action = Some(Action::Refresh);
                }
            });
            ui.add_space(8.0);

            if self.root.is_some() && self.builds.is_empty() {
                ui.label("No Versions\\Base* folders in that folder.");
            }
            ui.add_enabled_ui(self.dxvk.is_some(), |ui| {
                ui.checkbox(&mut self.use_dxvk, format!("Include DXVK {} (recommended)", core::DXVK_VERSION));
            });
            ui.weak(if self.dxvk.is_some() {
                "Untick it for a Radeon RX 5000 or 6000 card, or if the game won't start, then click Install again."
            } else {
                "The dxvk folder isn't next to this program. Unzip the whole folder first to get it."
            });
            ui.add_space(8.0);

            let list_height = (ui.available_height() - 120.0).max(60.0);
            egui::ScrollArea::vertical().max_height(list_height).auto_shrink([false, true]).show(ui, |ui| {
                egui::Grid::new("builds").num_columns(3).striped(true).spacing([18.0, 8.0]).show(ui, |ui| {
                    for (i, b) in self.builds.iter().enumerate() {
                        ui.label(if i == 0 { format!("{}  (current)", b.name) } else { b.name.clone() });
                        let color = if b.state.installed() {
                            GREEN
                        } else if b.state.removable() {
                            AMBER
                        } else {
                            ui.visuals().text_color()
                        };
                        let text = if b.has_exe { b.state.text() } else { format!("{} (no SC2_x64.exe)", b.state.text()) };
                        ui.colored_label(color, text);
                        ui.horizontal(|ui| {
                            let label = if b.state.installed() { "Reinstall" } else { "Install" };
                            if ui.add_enabled(dll_ok && b.has_exe, egui::Button::new(label)).clicked() {
                                action = Some(Action::Install(Target::One(i)));
                            }
                            if ui.add_enabled(b.state.removable(), egui::Button::new("Remove")).clicked() {
                                action = Some(Action::Remove(Target::One(i)));
                            }
                        });
                        ui.end_row();
                    }
                });
            });
            ui.add_space(8.0);

            ui.horizontal(|ui| {
                let any = !self.builds.is_empty();
                if ui.add_enabled(dll_ok && any, egui::Button::new("Install on all builds")).clicked() {
                    action = Some(Action::Install(Target::All));
                }
                let any_removable = self.builds.iter().any(|b| b.state.removable());
                if ui.add_enabled(any_removable, egui::Button::new("Remove from all builds")).clicked() {
                    action = Some(Action::Remove(Target::All));
                }
            });
            ui.add_space(6.0);

            if let Some((text, err)) = &self.status {
                ui.colored_label(if *err { RED } else { GREEN }, text);
            }
            if self.need_admin && !self.is_admin && ui.button("Restart as administrator").clicked() {
                action = Some(Action::Admin);
            }
        });

        match action {
            Some(Action::Install(t)) => self.apply(true, t),
            Some(Action::Remove(t)) => self.apply(false, t),
            Some(Action::Browse) => self.browse(),
            Some(Action::Refresh) => self.rescan(),
            Some(Action::Admin) => {
                if core::restart_as_admin(self.root.as_deref()) {
                    ctx.send_viewport_cmd(egui::ViewportCommand::Close);
                } else {
                    self.status = Some(("Didn't restart as administrator.".into(), true));
                }
            }
            None => {}
        }
    }
}
