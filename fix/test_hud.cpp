// test_hud.cpp - checks hud_outline.h on its own. Build and run with fix\test.cmd.
// Not part of the DLL.

#include <stdio.h>
#include "hud_outline.h"

static int g_fail = 0;
static void Check(bool ok, const char* what)
{
    if (!ok) { g_fail++; printf("FAIL  %s\n", what); }
}

struct Spot { double x, y; bool hud; const char* what; };

int main()
{
    // Positions read off 16:9 in-game frames (percent of width, percent of height).
    static const Spot spots[] = {
        // on the HUD
        {  8.0, 87.0, true,  "middle of the minimap" },
        {  1.0, 75.5, true,  "top-left corner of the minimap" },
        { 14.5, 98.0, true,  "bottom-right corner of the minimap" },
        {  2.0, 72.0, true,  "idle-worker button" },
        {  6.0, 72.0, true,  "army button" },
        { 11.0, 73.5, true,  "frame bar left of the clock" },
        { 15.6, 73.0, true,  "game clock" },
        { 17.0, 80.0, true,  "minimap buttons" },
        { 50.0, 90.0, true,  "info panel" },
        { 50.0, 81.0, true,  "top edge of the info panel" },
        { 75.0, 90.0, true,  "portrait" },
        { 90.0, 90.0, true,  "command card" },
        { 81.0, 79.0, true,  "top-left command card button" },
        { 85.0, 76.5, true,  "frame bar above the command card" },
        { 90.0, 75.0, true,  "help button" },
        { 97.0, 75.0, true,  "menu button" },
        { 99.9, 99.9, true,  "bottom-right pixel" },
        {  0.0, 99.9, true,  "bottom-left pixel" },
        // terrain: must always get the fix
        { 50.0, 50.0, false, "centre of the screen" },
        { 50.0, 79.5, false, "terrain just above the info panel" },
        { 30.0, 78.0, false, "control-group tab row" },
        { 20.0, 79.0, false, "terrain right of the minimap buttons" },
        {  2.0, 69.0, false, "terrain above the idle-worker button" },
        { 11.0, 71.5, false, "terrain above the frame bar" },
        { 15.6, 70.5, false, "terrain above the clock" },
        { 18.0, 73.0, false, "terrain right of the clock" },
        { 78.0, 79.0, false, "terrain left of the command card" },
        { 85.0, 74.5, false, "terrain above the command card frame bar" },
        { 95.0, 72.5, false, "terrain above the menu buttons" },
        {  0.0,  0.0, false, "top-left pixel" },
        { 99.9,  0.0, false, "top-right pixel" },
        { 50.0,  2.0, false, "top edge" },
    };
    for (const Spot& s : spots)
        Check(PercentOnHud(kHudDefault, kHudDefaultCount, s.x, s.y) == s.hud, s.what);

    // The built-in outline covers the whole width with no gap or overlap, and never reaches
    // above kHudMinY.
    Check(kHudDefault[0].x0 == 0.0 && kHudDefault[kHudDefaultCount - 1].x1 == 100.0, "outline spans the full width");
    for (int i = 0; i < kHudDefaultCount; i++)
    {
        Check(kHudDefault[i].x0 < kHudDefault[i].x1, "step has width");
        Check(kHudDefault[i].y >= kHudMinY && kHudDefault[i].y <= 100.0, "step height in range");
        if (i) Check(kHudDefault[i].x0 == kHudDefault[i - 1].x1, "steps are contiguous");
    }
    // Nothing in the top 69% of the screen is ever HUD, at any x.
    for (double x = 0; x < 100.0; x += 0.05)
        for (double y = 0; y < 69.9; y += 0.5)
            if (PercentOnHud(kHudDefault, kHudDefaultCount, x, y)) { Check(false, "HUD found in the top 69% of the screen"); x = 100; break; }

    // Pixels: 3840x2160 and the 3560x2002 frames the outline was measured on.
    Check(ClientPointOnHud(kHudDefault, kHudDefaultCount, 3840, 2160, 300, 1900), "4K: minimap pixel");
    Check(!ClientPointOnHud(kHudDefault, kHudDefaultCount, 3840, 2160, 1920, 1080), "4K: centre pixel");
    Check(!ClientPointOnHud(kHudDefault, kHudDefaultCount, 3840, 2160, 1920, 1730), "4K: terrain just above the info panel");
    Check(ClientPointOnHud(kHudDefault, kHudDefaultCount, 3840, 2160, 1920, 1745), "4K: top of the info panel");
    Check(ClientPointOnHud(kHudDefault, kHudDefaultCount, 3560, 2002, 555, 1460), "3560x2002: clock pixel");
    Check(!ClientPointOnHud(kHudDefault, kHudDefaultCount, 3840, 2160, -1, 1900), "left of the window");
    Check(!ClientPointOnHud(kHudDefault, kHudDefaultCount, 3840, 2160, 300, 2160), "below the window");
    Check(!ClientPointOnHud(kHudDefault, kHudDefaultCount, 3840, 2160, 3840, 1900), "right of the window");
    // Any shape other than 16:9 never counts as HUD.
    Check(!ClientPointOnHud(kHudDefault, kHudDefaultCount, 3440, 1440, 300, 1300), "21:9 window");
    Check(!ClientPointOnHud(kHudDefault, kHudDefaultCount, 1920, 1200, 100, 1100), "16:10 window");
    Check(!ClientPointOnHud(kHudDefault, kHudDefaultCount, 0, 0, 0, 0), "empty window");
    Check(ClientPointOnHud(kHudDefault, kHudDefaultCount, 1920, 1080, 100, 1000), "1080p: minimap pixel");

    // Both the press position and the live cursor must be on the HUD.
    Check(PressOnHud(kHudDefault, kHudDefaultCount, 3840, 2160, 300, 1900, 310, 1890), "both on the minimap");
    Check(!PressOnHud(kHudDefault, kHudDefaultCount, 3840, 2160, 300, 1900, 300, 1400), "press on minimap, cursor on terrain");
    Check(!PressOnHud(kHudDefault, kHudDefaultCount, 3840, 2160, 300, 1400, 300, 1900), "press on terrain, cursor on minimap");
    Check(!PressOnHud(kHudDefault, kHudDefaultCount, 3840, 2160, 1920, 1080, 1920, 1080), "both at the centre");

    // Parser.
    HudStep s[kHudMaxSteps];
    Check(ParseHudOutline(L"", s, kHudMaxSteps) == 0, "empty text");
    Check(ParseHudOutline(0, s, kHudMaxSteps) == 0, "null text");
    int n = ParseHudOutline(L"0,8.2,70 8.2,13.8,72.5 13.8,17.4,71.5 17.4,18.4,75 18.4,80,80.5 80,88.8,75.5 88.8,100,73.5", s, kHudMaxSteps);
    Check(n == kHudDefaultCount, "default outline text parses");
    for (int i = 0; i < n && i < kHudDefaultCount; i++)
        Check(s[i].x0 == kHudDefault[i].x0 && s[i].x1 == kHudDefault[i].x1 && s[i].y == kHudDefault[i].y, "parsed step equals built-in step");
    Check(ParseHudOutline(L"  0,100,80.5  ", s, kHudMaxSteps) == 1 && s[0].y == 80.5, "one step with spaces");
    Check(ParseHudOutline(L"0,100,7", s, kHudMaxSteps) == 0, "height above the limit is refused (typo 7 for 70)");
    Check(ParseHudOutline(L"0,100,59.9", s, kHudMaxSteps) == 0, "height just above the limit is refused");
    Check(ParseHudOutline(L"0,100,101", s, kHudMaxSteps) == 0, "height past the bottom is refused");
    Check(ParseHudOutline(L"50,50,80", s, kHudMaxSteps) == 0, "zero-width step is refused");
    Check(ParseHudOutline(L"60,50,80", s, kHudMaxSteps) == 0, "backwards step is refused");
    Check(ParseHudOutline(L"-1,50,80", s, kHudMaxSteps) == 0, "negative x is refused");
    Check(ParseHudOutline(L"0,101,80", s, kHudMaxSteps) == 0, "x past the right edge is refused");
    Check(ParseHudOutline(L"0,100", s, kHudMaxSteps) == 0, "missing value is refused");
    Check(ParseHudOutline(L"0,100,80,5", s, kHudMaxSteps) == 0, "extra value is refused");
    Check(ParseHudOutline(L"0;100;80", s, kHudMaxSteps) == 0, "wrong separator is refused");
    Check(ParseHudOutline(L"abc", s, kHudMaxSteps) == 0, "garbage is refused");
    Check(ParseHudOutline(L"0,10,80 10,20,80 20,30,80", s, 2) == 0, "too many steps is refused");

    if (g_fail) { printf("%d check(s) FAILED\n", g_fail); return 1; }
    printf("all HUD outline checks passed\n");
    return 0;
}
