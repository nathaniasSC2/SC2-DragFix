# SC2DragFix

Fixes the bug in StarCraft II on Windows where the camera randomly jumps when you start a middle mouse drag. People have been reporting it since 2014.

### [Download](https://github.com/nathaniasSC2/SC2-DragFix/releases/latest)

## Install

Close SC2, unzip it, run `SC2DragFix-Setup.exe` and hit Install.

If you don't want to run an exe, open the `Drag and drop` folder and drag the 3 files into your newest `StarCraft II\Versions\Base` folder (the one with the highest number). Delete them to uninstall.

You have to do this again after every SC2 patch.

It comes with [DXVK](https://github.com/doitsujin/dxvk), which makes SC2 run better. If you have a Radeon RX 5000 or 6000, use Setup and untick DXVK, because it runs badly on those.

## How it works

When you press middle mouse, SC2 moves your cursor to the center of the screen and scrolls by how far it moves from there. If your mouse was already moving, the game can still read your old position and think you moved 1000 pixels. The fix throws those out.

It doesn't edit any game files, and it doesn't read or change the game's memory. SC2 loads it the same way it loads DXVK, which people have used for years and I've never heard of anyone getting banned for. The only extra thing it does is fix those mouse moves, with a normal Windows hook (`SetWindowsHookEx`).

Blizzard hasn't approved it, so use it at your own risk. My account's been fine since September.

## Middle clicking the HUD

![](docs/hud-zone.jpg)

Nothing changes in the green area. It only works on 16:9 though. On other resolutions, middle clicking the minimap can move your cursor to the center.

## Building

Run `fix\build.cmd` (needs Visual Studio Build Tools) and `installer\build-release.cmd` (needs Rust).

MIT license. DXVK and Setup's libraries are in [THIRD-PARTY.txt](THIRD-PARTY.txt). Not affiliated with Blizzard.
