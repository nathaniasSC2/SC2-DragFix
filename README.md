# SC2DragFix

Fixes the StarCraft II bug on Windows where the camera jumps when you drag-scroll with the middle mouse button.

### [Download](https://github.com/nathaniasSC2/SC2-DragFix/releases/latest)

## Install

Close SC2 and put `d3d9.dll` in your newest `StarCraft II\Versions\Base` folder (the one with the highest number). Do it again after every SC2 patch. Delete it to uninstall.

The [DXVK](https://github.com/doitsujin/dxvk) download has a second file, `dxvk.dll`. Put it in the same folder.

## How it works

While you drag, SC2 keeps checking how far the cursor is from the center of the window, scrolls by that much, and puts the cursor back. Sometimes Windows still reports an old position, and the camera jumps.

During a drag, this gives SC2 your raw mouse movement instead. That's the whole fix, and it's all in [sc2dragfix.cpp](sc2dragfix.cpp).

It runs inside SC2 and replaces two Windows functions there, `GetCursorInfo` and `SetCursorPos`. It doesn't edit game files, read or change game data, or go online.

It follows your Windows pointer speed, but not "Enhance pointer precision".

Blizzard hasn't approved it, so use it at your own risk.

## Check it yourself

Run `build.cmd` (needs the free Visual Studio Build Tools with C++). With the same compiler (MSVC 14.51.36231) you get the same DLL as the download, apart from the build timestamp.

## Problems?

Make a file called `sc2dragfix.ini` next to the DLL with this in it, play until it happens, and [open an issue](https://github.com/nathaniasSC2/SC2-DragFix/issues) with `sc2dragfix.log`:

    [sc2dragfix]
    log=1

MIT license. Not affiliated with Blizzard.
