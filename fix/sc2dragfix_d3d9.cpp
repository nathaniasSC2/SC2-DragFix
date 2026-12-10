// sc2dragfix_d3d9.cpp - in-process fix for StarCraft II's middle-mouse drag-scroll camera jump.
//
// It does NOT patch any code and does NOT use any inline-hook library. It uses two documented
// Windows mechanisms only:
//   1. A pass-through d3d9.dll: SC2 loads d3d9.dll by name from its folder (the way DXVK does).
//      Every Direct3D export here is a jump stub (stubs.asm) that forwards to d3d9_real.dll
//      (DXVK renamed, or a copy of the system d3d9.dll). This module contains no graphics code.
//   2. A thread-scoped WH_GETMESSAGE hook (SetWindowsHookEx) on the thread that owns the game
//      window. It runs inside that thread as it takes a message off its queue and may drop the
//      one being retrieved. It is the documented Windows way to see a thread's messages.
//
// THE BUG (proven by tracing): when the game takes a middle press it puts the
// cursor on the CENTRE of its window and from then on reads each mouse position as a distance
// from the centre (the drag), putting the cursor back there every frame. The jump happens only at
// the start: a position that is still at the press point, hundreds of px from the centre, is read
// as one huge drag. Such a position reaches the game two ways: a mouse-move queued before the
// centring, and Windows putting the cursor back near the press point just after it.
//
// THE FIX (drag_guard.h): while a press is guarded, each mouse-move gets one question, asked of
// the message's position and of the live cursor: is it nearer the press point than the centre?
// A message that is, is dropped. A cursor that is, is put on the centre. Everything else passes
// untouched, so real hand movement is never held back. Nothing is done at the press itself: the
// game notes where the cursor is then and puts it back there on release.
//
// Settings: sc2dragfix_inproc.ini next to SC2_x64.exe.
//   mode=fixhook       the fix, no logging (daily use)
//   mode=fixhooklog    the fix, plus sc2dragfix_trace.log: every press and the mouse-moves of its
//                      first quarter second, with what was done to each (diagnosis)
//   mode=off           forward D3D9 and do nothing else
//   guard_ms=40        the guard ends at the first clean move that comes this long after the
//                      press or after the last position it had to correct
//   min_press_px=64    a press nearer the window centre than this is not guarded
//   hud_zone=0         1: a middle press on the bottom HUD (minimap, clock, buttons, panels) is left
//                      completely alone - the game starts no camera drag there. Decided at the press
//                      from the press position only. See hud_outline.h.
//   hud_outline=       optional replacement outline, "x0,x1,y x0,x1,y ..." in percent of the window
//   log=               optional full path for the trace log

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <share.h>
#include "hud_outline.h"
#include "drag_guard.h"

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "kernel32.lib")

#define SC2DRAGFIX_VERSION "1.3.0-test1"

// ---- Direct3D 9 pass-through --------------------------------------------------------------
// Pointer table used by the jump stubs in stubs.asm; order must match that file exactly.
static const char* const kExports[] = {
    "Direct3DCreate9", "Direct3DCreate9Ex", "Direct3DCreate9On12", "Direct3DCreate9On12Ex",
    "Direct3DShaderValidatorCreate9", "Direct3D9EnableMaximizedWindowedModeShim",
    "D3DPERF_BeginEvent", "D3DPERF_EndEvent", "D3DPERF_GetStatus", "D3DPERF_QueryRepeatFrame",
    "D3DPERF_SetMarker", "D3DPERF_SetOptions", "D3DPERF_SetRegion",
    "DebugSetLevel", "DebugSetMute", "PSGPError", "PSGPSampleTexture",
};
static const int kExportCount = sizeof kExports / sizeof kExports[0];
extern "C" void* g_fn[kExportCount] = { 0 };
static HMODULE g_real;
static INT_PTR WINAPI MissingExport() { return 0; }   // for exports the real DLL lacks

static bool LoadReal(const wchar_t* dir)
{
    wchar_t path[MAX_PATH];
    _snwprintf_s(path, MAX_PATH, _TRUNCATE, L"%s\\d3d9_real.dll", dir);
    g_real = LoadLibraryW(path);
    if (!g_real) return false;
    for (int i = 0; i < kExportCount; i++)
    {
        void* p = (void*)GetProcAddress(g_real, kExports[i]);
        g_fn[i] = p ? p : (void*)MissingExport;
    }
    return true;
}

namespace {

HMODULE g_self;
wchar_t g_dir[MAX_PATH];
wchar_t g_logPath[MAX_PATH];
FILE* g_log;
CRITICAL_SECTION g_logCs;
LARGE_INTEGER g_freq, g_t0;
volatile LONG g_stop = 0;

bool g_enabled = false;          // mode=fixhook or fixhooklog
bool g_logging = false;          // mode=fixhooklog
int g_guardMs = 40;
int g_minPressPx = 64;

bool g_hudZone = false;          // hud_zone=1
HudStep g_hud[kHudMaxSteps];     // the HUD outline in use (built-in, or hud_outline= from the ini)
int g_hudCount = 0;

double Now()
{
    LARGE_INTEGER t; QueryPerformanceCounter(&t);
    return (double)(t.QuadPart - g_t0.QuadPart) * 1000.0 / (double)g_freq.QuadPart;
}

// The trace log is buffered and written out by the worker thread, so that logging puts no file
// write between the game and its messages.
void Log(const char* fmt, ...)
{
    if (!g_log) return;
    char body[320];
    va_list ap; va_start(ap, fmt);
    _vsnprintf_s(body, sizeof body, _TRUNCATE, fmt, ap);
    va_end(ap);
    EnterCriticalSection(&g_logCs);
    fprintf(g_log, "%11.3f t%-6lu %s\n", Now(), GetCurrentThreadId(), body);
    LeaveCriticalSection(&g_logCs);
}

void FlushLog()
{
    if (!g_log) return;
    EnterCriticalSection(&g_logCs);
    fflush(g_log);
    LeaveCriticalSection(&g_logCs);
}

inline GuardPoint Gp(POINT p) { GuardPoint g = { p.x, p.y }; return g; }

// The centre of a window's client area in screen coordinates: where the game puts the cursor for
// a drag. Also gives the client size, for the HUD check.
bool WindowCentre(HWND wnd, RECT* client, POINT* centre)
{
    if (!wnd || !GetClientRect(wnd, client) || client->right <= 1 || client->bottom <= 1) return false;
    POINT c = { client->right / 2, client->bottom / 2 };
    if (!ClientToScreen(wnd, &c)) return false;
    *centre = c;
    return true;
}

// Is this middle press on the bottom HUD? Both the press message's own position and the live
// cursor must be on it. Any doubt answers no, and the press gets the fix.
bool PressIsOnHud(HWND wnd, const RECT& client, POINT msgPt, POINT cursor)
{
    if (!ScreenToClient(wnd, &msgPt) || !ScreenToClient(wnd, &cursor)) return false;
    return PressOnHud(g_hud, g_hudCount, client.right, client.bottom, msgPt.x, msgPt.y, cursor.x, cursor.y);
}

// ---- the guard ----------------------------------------------------------------------------
// All of this runs on the thread that owns the game window, inside its own message retrieval, and
// nothing else touches the state, so there is no lock. SC2 peeks at a message (PM_NOREMOVE) and
// then takes it, so every message comes through twice; acting both times is deliberate.
DragGuard g_guard = { false, { 0, 0 }, { 0, 0 }, 0 };

// Trace only (mode=fixhooklog): the press being written up.
const double kTraceMs = 250;       // every held move is logged for this long after a press
const double kTraceAfterMs = 40;   // and every move for this long after its release
struct Trace { double pressT, releaseT; bool guarded; } g_trace = { -1e9, -1e9, false };

// 1 = showing, 0 = hidden; "/null" when no cursor shape is set.
void CursorState(char* out, size_t n)
{
    CURSORINFO ci; ci.cbSize = sizeof ci;
    if (!GetCursorInfo(&ci)) { _snprintf_s(out, n, _TRUNCATE, "?"); return; }
    _snprintf_s(out, n, _TRUNCATE, "%lu%s", ci.flags, ci.hCursor ? "" : "/null");
}

void OnPress(const MSG* m, bool taking, bool doubleClick)
{
    POINT cursor;
    if (!GetCursorPos(&cursor)) cursor = m->pt;
    HWND wnd = GetAncestor(m->hwnd, GA_ROOT);
    RECT client; POINT centre = { 0, 0 };
    const char* kind;
    double now = Now();
    if (doubleClick)   // trace only, changes nothing: does the game ever get one, and does it drag?
    {
        kind = "double-click (not handled)";
        WindowCentre(wnd, &client, &centre);
    }
    else
    {
        g_guard.armed = false;
        if (!WindowCentre(wnd, &client, &centre)) kind = "no window";
        else if (g_hudZone && PressIsOnHud(wnd, client, m->pt, cursor)) kind = "hud";
        else if (!GuardPress(g_guard, Gp(cursor), Gp(centre), g_minPressPx, now)) kind = "near centre";
        else kind = "guarded";
    }

    if (!g_logging) return;
    g_guard.press = Gp(cursor); g_guard.centre = Gp(centre);   // for the trace of an unguarded press
    g_trace.pressT = now; g_trace.releaseT = -1e9; g_trace.guarded = g_guard.armed;
    char cur[24]; CursorState(cur, sizeof cur);
    Log("PRESS %s %s msg=%ld,%ld cursor=%ld,%ld centre=%ld,%ld shown=%s",
        taking ? "take" : "peek", kind, m->pt.x, m->pt.y, cursor.x, cursor.y, centre.x, centre.y, cur);
    HWND fg = GetForegroundWindow();
    if (fg != wnd) Log("# press window %p is not the foreground window %p", (void*)wnd, (void*)fg);
}

// A mouse-move with the middle button held.
void OnMove(MSG* m, bool taking)
{
    POINT cursor;
    if (!GetCursorPos(&cursor)) return;
    POINT pt = m->pt;
    double now = Now();
    bool wasArmed = g_guard.armed;
    int act = GuardMove(g_guard, Gp(pt), Gp(cursor), now, g_guardMs);
    if (act & kGuardCentre) SetCursorPos(g_guard.centre.x, g_guard.centre.y);
    if (act & kGuardDrop) { m->message = WM_NULL; m->wParam = 0; m->lParam = 0; }

    if (!g_logging) return;
    double since = now - g_trace.pressT;
    bool pressSide = GuardNearerPress(g_guard, Gp(pt)) || GuardNearerPress(g_guard, Gp(cursor));
    // After the first quarter second only a guarded press is still watched, and only for a
    // position on the press side: corrected (the guard was still on) or LATE (it reached the game).
    if (since > kTraceMs && !(g_trace.guarded && pressSide)) return;
    char cur[24]; CursorState(cur, sizeof cur);
    Log("MOVE %s +%.2f pt=%ld,%ld cursor=%ld,%ld %s%s%s shown=%s",
        taking ? "take" : "peek", since, pt.x, pt.y, cursor.x, cursor.y,
        act == (kGuardDrop | kGuardCentre) ? "DROP+CENTRE" : act == kGuardDrop ? "DROP" : act == kGuardCentre ? "CENTRE" : "pass",
        wasArmed ? (g_guard.armed ? "" : " guard-ends") : " unguarded",
        (!act && g_trace.guarded && pressSide) ? " LATE" : "", cur);
}

void OnRelease(const MSG* m, bool taking)
{
    GuardRelease(g_guard);
    if (!g_logging) return;
    double now = Now();
    POINT cursor = { 0, 0 }; GetCursorPos(&cursor);
    Log("RELEASE %s +%.2f msg=%ld,%ld cursor=%ld,%ld", taking ? "take" : "peek", now - g_trace.pressT, m->pt.x, m->pt.y, cursor.x, cursor.y);
    g_trace.releaseT = now;
}

// Trace only: the first moves after a release, to see the game put the cursor back.
void TraceAfterRelease(const MSG* m, bool taking)
{
    double since = Now() - g_trace.releaseT;
    if (since > kTraceAfterMs) return;
    POINT cursor = { 0, 0 }; GetCursorPos(&cursor);
    char cur[24]; CursorState(cur, sizeof cur);
    Log("AFTER %s +%.2f pt=%ld,%ld cursor=%ld,%ld shown=%s", taking ? "take" : "peek", since, m->pt.x, m->pt.y, cursor.x, cursor.y, cur);
}

// Runs on the game thread as each message is retrieved (WH_GETMESSAGE). For anything but a
// middle-button message or a mouse-move with the middle button held, it is one comparison.
LRESULT CALLBACK GetMsgProc(int code, WPARAM wParam, LPARAM lParam)
{
    if (code >= 0)
    {
        MSG* m = (MSG*)lParam;
        bool taking = wParam == PM_REMOVE;
        switch (m->message)
        {
        case WM_MOUSEMOVE:
            if (m->wParam & MK_MBUTTON) { if (g_guard.armed || g_logging) OnMove(m, taking); }
            else if (g_logging) TraceAfterRelease(m, taking);
            break;
        case WM_MBUTTONDOWN:   OnPress(m, taking, false); break;
        case WM_MBUTTONUP:     OnRelease(m, taking); break;
        case WM_MBUTTONDBLCLK: if (g_logging) OnPress(m, taking, true); break;
        }
    }
    return CallNextHookEx(0, code, wParam, lParam);
}

// ---- install the hook on the thread that owns the game window ------------------------------
// Only the worker thread touches this. It has to stay alive: Windows removes a hook when the
// thread that installed it exits.
struct Hooked { DWORD tid; HHOOK hook; };
const int kMaxHooked = 4;
Hooked g_hooked[kMaxHooked];
int g_hookedCount = 0;

BOOL CALLBACK HookWindowThread(HWND wnd, LPARAM)
{
    DWORD pid = 0, tid = GetWindowThreadProcessId(wnd, &pid);
    if (pid != GetCurrentProcessId() || !IsWindowVisible(wnd)) return TRUE;
    for (int i = 0; i < g_hookedCount; i++) if (g_hooked[i].tid == tid) return TRUE;
    if (g_hookedCount == kMaxHooked) return FALSE;
    HHOOK h = SetWindowsHookExW(WH_GETMESSAGE, GetMsgProc, g_self, tid);
    if (h)
    {
        g_hooked[g_hookedCount].tid = tid; g_hooked[g_hookedCount].hook = h; g_hookedCount++;
        Log("# hooked thread %lu (window %p)", tid, (void*)wnd);
    }
    return TRUE;
}

void DropDeadThreads()
{
    for (int i = 0; i < g_hookedCount;)
    {
        HANDLE th = OpenThread(SYNCHRONIZE, FALSE, g_hooked[i].tid);
        bool dead = !th || WaitForSingleObject(th, 0) == WAIT_OBJECT_0;
        if (th) CloseHandle(th);
        if (dead) { UnhookWindowsHookEx(g_hooked[i].hook); g_hooked[i] = g_hooked[--g_hookedCount]; } else i++;
    }
}

// Looks for the game window ten times a second until it is there, then once a second in case a
// window ever turns up on another thread. Looking is a walk over the desktop's top-level windows.
DWORD WINAPI Worker(LPVOID)
{
    Log("# worker started; mode=%s pid=%lu", g_logging ? "fixhooklog" : "fixhook", GetCurrentProcessId());
    while (!g_stop)
    {
        DropDeadThreads();
        EnumWindows(HookWindowThread, 0);
        FlushLog();
        Sleep(g_hookedCount ? 1000 : 100);
    }
    return 0;
}

int ReadInt(const wchar_t* ini, const wchar_t* key, int def, int lo, int hi)
{
    int v = (int)GetPrivateProfileIntW(L"inproc", key, def, ini);
    return v < lo ? lo : v > hi ? hi : v;
}

void ReadConfig()
{
    wchar_t ini[MAX_PATH];
    _snwprintf_s(ini, MAX_PATH, _TRUNCATE, L"%s\\sc2dragfix_inproc.ini", g_dir);
    wchar_t mode[32];
    GetPrivateProfileStringW(L"inproc", L"mode", L"fixhook", mode, 32, ini);
    g_enabled = (_wcsicmp(mode, L"fixhook") == 0 || _wcsicmp(mode, L"fixhooklog") == 0);
    g_logging = (_wcsicmp(mode, L"fixhooklog") == 0);
    g_guardMs = ReadInt(ini, L"guard_ms", 40, 1, 1000);
    g_minPressPx = ReadInt(ini, L"min_press_px", 64, 0, 10000);
    g_hudZone = GetPrivateProfileIntW(L"inproc", L"hud_zone", 0, ini) != 0;
    wchar_t outline[512];
    GetPrivateProfileStringW(L"inproc", L"hud_outline", L"", outline, 512, ini);
    g_hudCount = ParseHudOutline(outline, g_hud, kHudMaxSteps);
    if (g_hudCount == 0)   // nothing given, or something wrong with it: the built-in outline
    {
        for (int i = 0; i < kHudDefaultCount; i++) g_hud[i] = kHudDefault[i];
        g_hudCount = kHudDefaultCount;
    }
    GetPrivateProfileStringW(L"inproc", L"log", L"", g_logPath, MAX_PATH, ini);
    if (!g_logPath[0]) _snwprintf_s(g_logPath, MAX_PATH, _TRUNCATE, L"%s\\sc2dragfix_trace.log", g_dir);
}

} // namespace

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        g_self = hinst;
        DisableThreadLibraryCalls(hinst);
        InitializeCriticalSection(&g_logCs);
        QueryPerformanceFrequency(&g_freq); QueryPerformanceCounter(&g_t0);
        GetModuleFileNameW(hinst, g_dir, MAX_PATH);
        wchar_t* slash = wcsrchr(g_dir, L'\\'); if (slash) *slash = 0;
        if (!LoadReal(g_dir))
        {
            MessageBoxW(NULL, L"sc2dragfix d3d9.dll: d3d9_real.dll not found next to it. Run install-inproc.ps1 -Uninstall to restore the game.", L"SC2DragFix", MB_ICONERROR);
            return FALSE;
        }
        ReadConfig();
        if (g_logging)
        {
            g_log = _wfsopen(g_logPath, L"a", _SH_DENYNO);
            if (g_log) setvbuf(g_log, NULL, _IOFBF, 1 << 16);
            Log("=== sc2dragfix " SC2DRAGFIX_VERSION " loaded in %S ===", g_dir);
            Log("# guard_ms=%d min_press_px=%d hud_zone=%d outline steps=%d", g_guardMs, g_minPressPx, g_hudZone ? 1 : 0, g_hudCount);
        }
        if (g_enabled) CreateThread(NULL, 0, Worker, NULL, 0, NULL);
    }
    else if (reason == DLL_PROCESS_DETACH)
    {
        InterlockedExchange(&g_stop, 1);
        for (int i = 0; i < g_hookedCount; i++) UnhookWindowsHookEx(g_hooked[i].hook);
        if (g_log) { fclose(g_log); g_log = 0; }
        if (g_real) { FreeLibrary(g_real); g_real = 0; }
    }
    return TRUE;
}
