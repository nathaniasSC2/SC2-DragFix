// When you press middle mouse, SC2 puts the cursor in the center of its window and scrolls by how
// far it moves from there. The camera jumps when the game reads a position from before that:
// either an old mouse-move was still queued, or Windows put the cursor back.
//
// So right after a press, anything closer to the press than to the center is bad. A bad mouse-move
// gets dropped, a bad cursor position gets put on the center.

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
