// drag_guard.h - the decision at the heart of the fix.
//
// Pure arithmetic, no Windows calls, so test_guard.cpp can check it on its own.
//
// When StarCraft II takes a middle press it puts the cursor on the centre of its window and from
// then on reads every mouse position as a distance from that centre. A position that is still at
// the press point is read as one huge drag: the camera jump. Two things hand the game such a
// position, both in the first few milliseconds:
//   - a mouse-move that was queued before the game centred the cursor;
//   - Windows putting the cursor back near the press point right after the centring, when a mouse
//     report that was already on its way lands (about a third of drags).
//
// So while a press is guarded, every mouse-move gets one question, asked of two positions:
//
//     is it nearer the press point than the centre?
//
//   the message's own position is  -> the message is dropped (the game never reads it)
//   the live cursor is             -> the cursor is put on the centre
//
// Anything else passes untouched. No pixel tolerances: the dividing line sits half way between
// the press point and the centre, so it scales with how far out the press was. Real hand movement
// starts from the centre and would have to cover half that distance between two message reads to
// be mistaken.
//
// The guard ends at the first clean move that comes more than guardMs after the press or after
// the last position it had to correct. The move that ends it has been checked like every other.
//
// A press nearer the centre than minPressPx is not guarded. The jump there could be no bigger
// than a frame of ordinary hand movement, and cannot be told apart from it.

#pragma once

struct GuardPoint { long x, y; };

struct DragGuard
{
    bool armed;          // a middle press is being guarded
    GuardPoint press;    // where the cursor was when the game took the press
    GuardPoint centre;   // centre of the game window: where the game puts the cursor for a drag
    double lastBad;      // ms: the press, or the last time a position on the press side was seen
};

enum { kGuardDrop = 1, kGuardCentre = 2 };   // what to do with a mouse-move; 0 = nothing

inline long long GuardDist2(GuardPoint a, GuardPoint b)
{
    long long dx = (long long)a.x - b.x, dy = (long long)a.y - b.y;
    return dx * dx + dy * dy;
}

// The one question: is this position nearer the press point than the centre?
inline bool GuardNearerPress(const DragGuard& g, GuardPoint p)
{
    return GuardDist2(p, g.press) < GuardDist2(p, g.centre);
}

// A middle press at `press` in a window centred on `centre`. Returns whether it is guarded.
inline bool GuardPress(DragGuard& g, GuardPoint press, GuardPoint centre, long minPressPx, double now)
{
    g.press = press; g.centre = centre; g.lastBad = now;
    g.armed = GuardDist2(press, centre) >= (long long)minPressPx * minPressPx;
    return g.armed;
}

// A mouse-move with the middle button held: `msg` is the message's own position, `cursor` the
// live cursor. Returns kGuardDrop and/or kGuardCentre, or 0 to leave the move alone.
inline int GuardMove(DragGuard& g, GuardPoint msg, GuardPoint cursor, double now, double guardMs)
{
    if (!g.armed) return 0;
    int act = 0;
    if (GuardNearerPress(g, msg)) act |= kGuardDrop;
    if (GuardNearerPress(g, cursor)) act |= kGuardCentre;
    if (act) g.lastBad = now;
    else if (now - g.lastBad > guardMs) g.armed = false;
    return act;
}

inline void GuardRelease(DragGuard& g) { g.armed = false; }
