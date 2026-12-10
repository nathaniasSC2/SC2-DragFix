// hud_outline.h - where StarCraft II's bottom HUD is, as fractions of the game window.
//
// Pure geometry, no Windows calls, so test_hud.cpp can check it on its own.
//
// A middle press on the HUD (minimap, clock, buttons, info panel, command card) starts no camera
// drag in the game, so there is nothing for the fix to do there; centring the cursor on such a
// press only gets in the way. With hud_zone=1 the fix leaves those presses completely alone.
//
// The decision uses the press position only, known at the press. Nothing waits to see what the
// game does: that was tried, and it made the fix unreliable.
//
// The outline is a row of steps across the screen: for a press at horizontal position x, the HUD
// starts at height y. Measured 2026-12-03 on 16:9 in-game frames of the Terran, Protoss and Zerg
// consoles; the buttons, clock and panels sit in the same place on all three. Values are percent
// of the window's width / height. Every cut-off sits slightly inside the HUD element, never on
// terrain: a press on terrain must always get the fix.

#pragma once
#include <stdlib.h>
#include <wchar.h>

struct HudStep { double x0, x1, y; };   // percent: from x0 (inclusive) to x1 (exclusive), HUD from y down

static const HudStep kHudDefault[] = {
    {  0.0,   8.2, 70.0 },   // idle-worker and army buttons, minimap below them
    {  8.2,  13.8, 72.5 },   // frame bar between the army button and the clock, minimap below
    { 13.8,  17.4, 71.5 },   // game clock, minimap buttons below
    { 17.4,  18.4, 75.0 },   // frame above the minimap buttons
    { 18.4,  80.0, 80.5 },   // info panel and portrait
    { 80.0,  88.8, 75.5 },   // frame bar above the command card, command card below
    { 88.8, 100.0, 73.5 },   // help / chat / menu buttons, command card below
};
static const int kHudDefaultCount = sizeof kHudDefault / sizeof kHudDefault[0];
static const int kHudMaxSteps = 16;

// The outline may never reach above this height (percent). A typo in the ini must not be able to
// switch the fix off over the playfield.
static const double kHudMinY = 60.0;

// Parses "x0,x1,y x0,x1,y ..." (percent, steps separated by spaces). Returns the number of steps,
// or 0 if anything about the text is wrong - the caller then keeps the built-in outline.
inline int ParseHudOutline(const wchar_t* text, HudStep* out, int maxSteps)
{
    if (!text) return 0;
    int n = 0;
    const wchar_t* p = text;
    for (;;)
    {
        while (*p == L' ' || *p == L'\t') p++;
        if (!*p) break;
        if (n >= maxSteps) return 0;
        double v[3];
        for (int i = 0; i < 3; i++)
        {
            wchar_t* end = 0;
            v[i] = wcstod(p, &end);
            if (end == p) return 0;
            p = end;
            if (i < 2) { if (*p != L',') return 0; p++; }
        }
        if (*p && *p != L' ' && *p != L'\t') return 0;
        if (!(v[0] >= 0.0 && v[0] < v[1] && v[1] <= 100.0)) return 0;
        if (!(v[2] >= kHudMinY && v[2] <= 100.0)) return 0;
        out[n].x0 = v[0]; out[n].x1 = v[1]; out[n].y = v[2];
        n++;
    }
    return n;
}

// Is the point (percent of window width, percent of window height) on the HUD?
inline bool PercentOnHud(const HudStep* steps, int count, double xPct, double yPct)
{
    for (int i = 0; i < count; i++)
        if (xPct >= steps[i].x0 && xPct < steps[i].x1) return yPct >= steps[i].y;
    return false;
}

// Is a client-area pixel of a w x h window on the HUD? The outline was measured at 16:9 only, so
// any other shape answers no. Points outside the window answer no.
inline bool ClientPointOnHud(const HudStep* steps, int count, long w, long h, long x, long y)
{
    if (w <= 1 || h <= 1) return false;
    double aspect = (double)w / (double)h;
    if (aspect < 1.76 || aspect > 1.80) return false;
    if (x < 0 || y < 0 || x >= w || y >= h) return false;
    return PercentOnHud(steps, count, 100.0 * (double)x / (double)w, 100.0 * (double)y / (double)h);
}

// A middle press counts as "on the HUD" only if BOTH the press message's own position and the
// live cursor are on it. Any doubt answers no, and the press gets the normal fix.
inline bool PressOnHud(const HudStep* steps, int count, long w, long h, long msgX, long msgY, long liveX, long liveY)
{
    return ClientPointOnHud(steps, count, w, h, msgX, msgY) && ClientPointOnHud(steps, count, w, h, liveX, liveY);
}
