@echo off
rem Builds target\release\SC2DragFix-Setup.exe for the release zip.
rem Rust keeps source file paths in an exe for its error messages, so the cargo registry and
rem this folder are renamed in the build, and the PDB path is cut to its file name. That way
rem the exe carries no folder names from the PC it was built on.
setlocal
cd /d "%~dp0"
set "CARGODIR=%CARGO_HOME%"
if not defined CARGODIR set "CARGODIR=%USERPROFILE%\.cargo"
cargo build --release --locked --config "target.x86_64-pc-windows-msvc.rustflags=['--remap-path-prefix=%CARGODIR%=cargo', '--remap-path-prefix=%~dp0=installer\', '-C', 'link-arg=/PDBALTPATH:%%_PDB%%']" || exit /b 1
echo Built %~dp0target\release\SC2DragFix-Setup.exe
