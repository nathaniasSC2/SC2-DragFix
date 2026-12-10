# SC2DragFix

Fixes the StarCraft II camera jump on Windows: you start a middle-mouse drag while your mouse is
moving, and the camera snaps half a screen or more in a random direction. People have been
reporting it since 2014.

### [Download the latest release](https://github.com/nathaniasSC2/SC2-DragFix/releases/latest)

## Install

1. Download `SC2DragFix-v1.3.0.zip` and unzip it.
2. Close StarCraft II.
3. Run `SC2DragFix-Setup.exe` and click **Install** on the build marked **(current)**.

That's it. Drag-scroll like normal.

![The Setup window](docs/setup.png)

- **After every SC2 patch, install again.** Each patch puts the game in a new folder and leaves the
  fix behind.
- **Radeon RX 5000 or 6000 card?** Untick DXVK before you install ([why](#dxvk)).
- **To remove it,** close the game, run Setup and click **Remove**. It puts everything back the way
  it was.
- **Windows warns you about Setup?** That's because it isn't signed. Click More info, then Run
  anyway.
- **Access denied?** Click **Restart as administrator** in Setup.

## What causes the jump

When you press the middle button, SC2 moves your cursor to the center of the window and hides it.
From then on, however far the cursor gets from the center is how far the camera scrolls.

If your mouse is moving as you press, Windows can still have a mouse-move waiting in line with your
*old* position. SC2 reads it after it moved the cursor, thinks you just dragged hundreds of pixels,
and throws the camera. Sometimes Windows also puts the cursor back where you pressed, which looks
the same to the game. A higher mouse polling rate makes both more likely.

## How the fix works

Right after you press the middle button, the fix asks one question about each mouse-move: **is it
closer to where you pressed, or to the center of the window?**

- **Closer to where you pressed:** that's the bad one. It gets thrown away, and if the cursor is
  back there too, it's put on the center, where the game wanted it.
- **Closer to the center:** that's your real movement. It goes through untouched.

After 40 milliseconds with nothing to correct, it leaves the rest of the drag alone. It adds no
delay.

## Does it inject into the game?

There's no injector, but the fix does run inside SC2, the same way DXVK does. Here's exactly what
that means.

**How it gets in.** SC2 loads a file called `d3d9.dll` from its own folder if there is one. That's
how DXVK loads on Windows, and it's how this loads. Nothing is forced into a running game. The
fix's `d3d9.dll` has no graphics code in it: every Direct3D call goes straight to the real one.

**What it uses.** One documented Windows function, `SetWindowsHookEx`, shows it the messages Windows
sends to the game window. It looks at mouse-moves and the middle button, and drops the bad moves.
`GetCursorPos` and `SetCursorPos` read the cursor and put it on the center.

**What it never does:**

- It doesn't read or write the game's memory, so it can't see units, the map or your opponent.
- It doesn't patch any code, in the game or in Windows.
- It doesn't make clicks or key presses.
- It doesn't connect to the internet.

You can check all of it: the fix is in the [`fix`](fix) folder, mostly
[`sc2dragfix_d3d9.cpp`](fix/sc2dragfix_d3d9.cpp), and the part that decides what to drop is
[`drag_guard.h`](fix/drag_guard.h).

### Can I get banned for it?

I can't promise you won't. Blizzard hasn't approved this, or DXVK. I've played with versions of this
fix since September 2026 and nothing has happened to my account, but that's only my experience. Use
it at your own risk.

## DXVK

[DXVK](https://github.com/doitsujin/dxvk) runs Direct3D 9 games like SC2 on Vulkan instead, for
better performance. It's a separate open-source project, and Setup includes its official 3.2.1 file.
It's what I play and test with. Expect a little stutter at first while it builds its shaders.

The fix doesn't need DXVK. Untick it in Setup and click Install again if:

- **You have a Radeon RX 5000 or 6000 card.** DXVK's developers say version 3 runs very badly with
  AMD's Windows driver for those.
- **The game won't start.** DXVK 3 needs a graphics driver with Vulkan 1.4, so updating yours might
  also fix it.

If you already have DXVK in the game folder, Setup keeps yours.

## Known quirks

![Green: the fix leaves middle presses here alone](docs/hud-zone.jpg)

- **The bottom HUD.** The fix leaves middle presses in the green area alone, so middle-clicking
  the minimap doesn't throw your cursor to the center. It's the same on
  [all three races](docs/hud-zone-all-races.jpg). This only works on 16:9 screens. On anything else
  the camera fix still works, but a middle press on the minimap can center your cursor.
- **Menus and control group tabs** aren't in the green area, so a middle press there can center your
  cursor too.
- **Observing.** Observer screens have less HUD, and a drag you start in the green area isn't
  protected. To protect it, set `hud_zone=0` in `sc2dragfix_inproc.ini`, next to `SC2_x64.exe`.
- **Big freezes.** If the game hangs right as you start a drag, the fix can throw away a bit of real
  movement. I saw it in 10 of 720 test drags, all during a sped-up replay.
- **Tested on one PC:** Windows 11, 4K, an NVIDIA card, a 500 Hz mouse, with DXVK. If it does something odd
  on yours, [open an issue](https://github.com/nathaniasSC2/SC2-DragFix/issues) with your
  resolution, mouse polling rate, graphics card and whether DXVK was ticked.

## Building it yourself

You need Windows and the free
[Visual Studio Build Tools](https://visualstudio.microsoft.com/visual-cpp-build-tools/) (C++).

- `fix\build.cmd` builds the fix to `fix\build\d3d9.dll`. `fix\test.cmd` runs its tests.
- `installer\build-release.cmd` builds Setup. It also needs [Rust](https://rustup.rs).

To use your own build, put `d3d9.dll` next to `SC2DragFix-Setup.exe`. Setup will point out that it
isn't the release build, and install it anyway.

## License

[MIT](LICENSE). DXVK and the libraries in Setup have their own licenses, in
[`THIRD-PARTY.txt`](THIRD-PARTY.txt). Not affiliated with Blizzard.
