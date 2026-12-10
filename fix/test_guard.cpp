// test_guard.cpp - checks drag_guard.h on its own. Build and run with fix\test.cmd.
// Not part of the DLL. The positions are from trace logs of real drags on a 3840x2160 screen
// (window centre 1920,1080).

#include <stdio.h>
#include "drag_guard.h"

static int g_fail = 0;
static void Check(bool ok, const char* what)
{
    if (!ok) { g_fail++; printf("FAIL  %s\n", what); }
}

static const GuardPoint kCentre = { 1920, 1080 };
static const double kGuardMs = 40;
static const long kMinPress = 64;

int main()
{
    DragGuard g;

    // A queued move from before the game centred the cursor: message at the press point, cursor
    // already on the centre. Drop it, leave the cursor alone.
    Check(GuardPress(g, GuardPoint{ 3794, 71 }, kCentre, kMinPress, 0.0), "a press far from the centre is guarded");
    Check(GuardMove(g, GuardPoint{ 3794, 71 }, kCentre, 0.6, kGuardMs) == kGuardDrop, "queued pre-centring move: dropped, cursor left alone");
    Check(GuardMove(g, GuardPoint{ 3791, 74 }, GuardPoint{ 1921, 1080 }, 0.7, kGuardMs) == kGuardDrop, "the same move a few px off: dropped");

    // Windows put the cursor back near the press point: message and cursor are both there.
    Check(GuardMove(g, GuardPoint{ 3784, 80 }, GuardPoint{ 3784, 80 }, 1.1, kGuardMs) == (kGuardDrop | kGuardCentre), "cursor put back at the press point: dropped and centred");

    // The same, but the message lags the cursor by more than a couple of pixels (a fast hand).
    // An earlier version dropped this without centring and left the cursor at the press point.
    Check(GuardMove(g, GuardPoint{ 3784, 80 }, GuardPoint{ 3760, 95 }, 1.2, kGuardMs) == (kGuardDrop | kGuardCentre), "cursor put back, message lagging it: still centred");

    // The message is from after the centring but the cursor has been put back since: the message
    // is fine to read, the cursor still has to go to the centre.
    Check(GuardMove(g, GuardPoint{ 1925, 1078 }, GuardPoint{ 3780, 85 }, 1.3, kGuardMs) == kGuardCentre, "clean message, cursor put back: message passes, cursor centred");

    // Real hand movement from the centre passes, however fast. An earlier version dropped anything further
    // than 60 px from the centre here.
    Check(GuardMove(g, GuardPoint{ 2010, 1080 }, GuardPoint{ 2012, 1080 }, 3.0, kGuardMs) == 0, "90 px of real movement in one read: passes");
    Check(GuardMove(g, GuardPoint{ 1920, 1351 }, GuardPoint{ 1920, 1351 }, 5.0, kGuardMs) == 0, "271 px of real movement in one read: passes");
    Check(g.armed, "still guarded 5 ms after the press");

    // Traced: press 448 px from the centre, real movement 224 px from the centre in one read.
    GuardPress(g, GuardPoint{ 2022, 1516 }, kCentre, kMinPress, 0.0);
    Check(GuardMove(g, GuardPoint{ 2072, 1244 }, GuardPoint{ 2072, 1244 }, 43.8, kGuardMs) == 0, "traced: 224 px of movement, press 448 px out: passes");

    // Traced: the cursor was left at the press point (1903,0) and drifted 429 px along the top
    // edge while every move was dropped. It is still nearer the press point: centre it.
    GuardPress(g, GuardPoint{ 1903, 0 }, kCentre, kMinPress, 0.0);
    Check(GuardMove(g, GuardPoint{ 1490, 0 }, GuardPoint{ 1474, 0 }, 77.8, kGuardMs) == (kGuardDrop | kGuardCentre), "traced: cursor drifting along the edge from the press point: centred");

    // Exactly half way is not "nearer the press point".
    GuardPress(g, GuardPoint{ 2920, 1080 }, kCentre, kMinPress, 0.0);
    Check(GuardMove(g, GuardPoint{ 2420, 1080 }, GuardPoint{ 2420, 1080 }, 1.0, kGuardMs) == 0, "exactly half way: passes");
    Check(GuardMove(g, GuardPoint{ 2421, 1080 }, GuardPoint{ 2419, 1080 }, 1.0, kGuardMs) == kGuardDrop, "one px past half way: dropped");

    // A press near the centre is not guarded, and nothing is done to its moves.
    Check(!GuardPress(g, GuardPoint{ 1960, 1100 }, kCentre, kMinPress, 0.0), "a press 45 px from the centre is not guarded");
    Check(GuardMove(g, GuardPoint{ 1960, 1100 }, GuardPoint{ 1960, 1100 }, 1.0, kGuardMs) == 0, "unguarded press: move left alone");
    Check(GuardPress(g, GuardPoint{ 1984, 1080 }, kCentre, kMinPress, 0.0), "a press exactly 64 px out is guarded");
    Check(!GuardPress(g, GuardPoint{ 1983, 1080 }, kCentre, kMinPress, 0.0), "a press 63 px out is not");

    // The guard ends at the first clean move more than guardMs after the press...
    GuardPress(g, GuardPoint{ 100, 100 }, kCentre, kMinPress, 1000.0);
    Check(GuardMove(g, kCentre, kCentre, 1010.0, kGuardMs) == 0 && g.armed, "clean move 10 ms in: still guarded");
    Check(GuardMove(g, kCentre, kCentre, 1040.0, kGuardMs) == 0 && g.armed, "clean move exactly at guardMs: still guarded");
    Check(GuardMove(g, kCentre, kCentre, 1040.5, kGuardMs) == 0 && !g.armed, "clean move past guardMs: guard ends");
    Check(GuardMove(g, GuardPoint{ 100, 100 }, GuardPoint{ 100, 100 }, 1041.0, kGuardMs) == 0, "after the guard ended nothing is touched");

    // ...or after the last correction, whichever is later.
    GuardPress(g, GuardPoint{ 100, 100 }, kCentre, kMinPress, 0.0);
    Check(GuardMove(g, GuardPoint{ 110, 104 }, GuardPoint{ 110, 104 }, 39.0, kGuardMs) == (kGuardDrop | kGuardCentre), "cursor put back 39 ms in: corrected");
    Check(GuardMove(g, kCentre, kCentre, 41.0, kGuardMs) == 0 && g.armed, "clean move 2 ms after a correction: still guarded");
    Check(GuardMove(g, kCentre, kCentre, 79.5, kGuardMs) == 0 && !g.armed, "clean move 40.5 ms after the correction: guard ends");

    // A stutter: the first move after the press arrives long after guardMs. It is still checked.
    // An earlier version let the first move past its 80 ms cap through without looking at it.
    GuardPress(g, GuardPoint{ 3839, 1099 }, kCentre, kMinPress, 0.0);
    Check(GuardMove(g, GuardPoint{ 3839, 1099 }, GuardPoint{ 3835, 1101 }, 200.0, kGuardMs) == (kGuardDrop | kGuardCentre), "first move 200 ms after the press: still checked and corrected");
    Check(g.armed, "and the guard stays on after correcting it");

    // Release ends the guard.
    GuardRelease(g);
    Check(!g.armed && GuardMove(g, GuardPoint{ 3839, 1099 }, GuardPoint{ 3839, 1099 }, 201.0, kGuardMs) == 0, "release ends the guard");

    // A second monitor to the left: negative coordinates.
    GuardPress(g, GuardPoint{ -3700, 150 }, GuardPoint{ -1920, 1080 }, kMinPress, 0.0);
    Check(GuardMove(g, GuardPoint{ -3698, 152 }, GuardPoint{ -1920, 1080 }, 1.0, kGuardMs) == kGuardDrop, "negative coordinates: queued move dropped");
    Check(GuardMove(g, GuardPoint{ -1990, 1100 }, GuardPoint{ -1990, 1100 }, 2.0, kGuardMs) == 0, "negative coordinates: real movement passes");

    if (g_fail) { printf("%d check(s) FAILED\n", g_fail); return 1; }
    printf("drag guard: all checks passed\n");
    return 0;
}
