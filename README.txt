SC2DragFix 1.3.0
================

Fixes the StarCraft II camera jump when you start a middle-mouse drag
while your mouse is moving.

https://github.com/nathaniasSC2/SC2-DragFix


INSTALL

  1. Unzip this whole folder.
  2. Close StarCraft II.
  3. Run SC2DragFix-Setup.exe and click Install on the build marked
     (current).

After every SC2 patch, install again. Each patch puts the game in a new
folder and leaves the fix behind.

Radeon RX 5000 or 6000 card? Untick DXVK before you install. It runs very
badly on those.

Windows may warn you because Setup isn't signed. Click More info, then Run
anyway. If Setup says access denied, click Restart as administrator.


REMOVE

Close the game, run Setup and click Remove.


IF THE GAME WON'T START

Untick DXVK in Setup and click Install again. If it still won't start,
click Remove.


GOOD TO KNOW

The fix runs inside SC2, the same way DXVK does. It doesn't read or write
the game's memory, patch any code, make any clicks or key presses, or
connect to the internet. It drops the bad mouse-moves that cause the jump
and puts the cursor where the game wanted it. The page above explains it
in full, with the source.

Blizzard hasn't approved this, or DXVK, and I can't promise how they'll
treat it. Use it at your own risk.

MIT licensed, see LICENSE.txt. DXVK and the libraries in Setup are in
THIRD-PARTY.txt. Not affiliated with Blizzard.
