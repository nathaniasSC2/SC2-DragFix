// SC2DragFix: stops the camera jumping when you drag-scroll with the middle mouse button in StarCraft II.
//
// While you drag, SC2 calls GetCursorInfo to see how far the cursor is from the center of the window,
// scrolls by that much, then calls SetCursorPos to put it back. Sometimes Windows still reports an old
// position, and the camera jumps. During a drag, this answers GetCursorInfo from raw mouse movement.

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <math.h>
#include <share.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#pragma comment(lib, "user32.lib")

// SC2 loads this file as d3d9.dll. stubs.asm passes every Direct3D call on to the real one.
static const char* const kExports[] = {
    "Direct3DCreate9", "Direct3DCreate9Ex", "Direct3DCreate9On12", "Direct3DCreate9On12Ex",
    "Direct3DShaderValidatorCreate9", "Direct3D9EnableMaximizedWindowedModeShim",
    "D3DPERF_BeginEvent", "D3DPERF_EndEvent", "D3DPERF_GetStatus", "D3DPERF_QueryRepeatFrame",
    "D3DPERF_SetMarker", "D3DPERF_SetOptions", "D3DPERF_SetRegion",
    "DebugSetLevel", "DebugSetMute", "PSGPError", "PSGPSampleTexture",
};
static const int kExportCount = sizeof(kExports) / sizeof(kExports[0]);
extern "C" void* g_fn[kExportCount] = {};

static BOOL(WINAPI* RealSetCursorPos)(int, int);
static BOOL(WINAPI* RealGetCursorInfo)(PCURSORINFO);

static SRWLOCK g_lock = SRWLOCK_INIT;
// g_x, g_y: where the cursor should be. g_told: the position SC2 was last given.
static bool    g_drag, g_read;
static double  g_x, g_y, g_scale;
static POINT   g_told;
static int     g_reads, g_packets, g_caught;
static FILE*   g_log;
static bool    g_dxvk;

static void Log(const char* fmt, ...)
{
    if (!g_log) return;
    SYSTEMTIME t;
    GetLocalTime(&t);
    fprintf(g_log, "%02d:%02d:%02d.%03d ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    va_list ap;
    va_start(ap, fmt);
    vfprintf(g_log, fmt, ap);
    va_end(ap);
    fputc('\n', g_log);
    fflush(g_log);
}

static bool MiddleHeld() { return (GetAsyncKeyState(VK_MBUTTON) & 0x8000) != 0; }

// Is this the center of the game window? That is where SC2 puts the cursor during a drag.
static bool IsCentre(int x, int y)
{
    HWND wnd = GetForegroundWindow();
    RECT r;
    if (!wnd || !GetClientRect(wnd, &r)) return false;
    POINT c = { r.right / 2, r.bottom / 2 };
    ClientToScreen(wnd, &c);
    return labs(x - c.x) <= 4 && labs(y - c.y) <= 4;
}

// The Windows pointer speed setting as a multiplier, so drags keep the speed you are used to.
static double PointerScale()
{
    static const double k[] = { 1 / 32.0, 1 / 16.0, .125, .25, .375, .5, .625, .75, .875, 1,
                                1.25, 1.5, 1.75, 2, 2.25, 2.5, 2.75, 3, 3.25, 3.5 };
    int speed = 10;
    SystemParametersInfoW(SPI_GETMOUSESPEED, 0, &speed, 0);
    return k[speed - 1];
}

static void EndDrag()
{
    if (g_drag) Log("drag reads=%d packets=%d caught=%d", g_reads, g_packets, g_caught);
    g_drag = g_read = false;
}

// SC2 centering the cursor with the middle button held starts a drag. Each time it centers again, take
// off only the movement it has already been given, so none is lost or counted twice.
static BOOL WINAPI MySetCursorPos(int x, int y)
{
    bool centre = IsCentre(x, y), held = MiddleHeld();
    BOOL ok = RealSetCursorPos(x, y);
    AcquireSRWLockExclusive(&g_lock);
    if (!centre) EndDrag();
    else if (held && !g_drag)
    {
        g_drag = true;
        g_x = x; g_y = y;
        g_scale = PointerScale();
        g_reads = g_packets = g_caught = 0;
    }
    else if (held && g_read) { g_x -= g_told.x - x; g_y -= g_told.y - y; }
    else if (held) { g_x = x; g_y = y; }
    g_read = false;
    ReleaseSRWLockExclusive(&g_lock);
    return ok;
}

// Outside a drag this is the normal Windows answer. During one, the position comes from raw input.
static BOOL WINAPI MyGetCursorInfo(PCURSORINFO ci)
{
    BOOL ok = RealGetCursorInfo(ci);
    if (!ok) return ok;
    bool held = MiddleHeld();
    AcquireSRWLockExclusive(&g_lock);
    if (!held) EndDrag();
    if (g_drag)
    {
        POINT os = ci->ptScreenPos;
        g_told = { lround(g_x), lround(g_y) };
        ci->ptScreenPos = g_told;
        g_read = true;
        g_reads++;
        if (labs(os.x - g_told.x) > 80 || labs(os.y - g_told.y) > 80)
        {
            g_caught++;
            Log("caught windows=%ld,%ld raw=%ld,%ld", os.x, os.y, g_told.x, g_told.y);
        }
    }
    ReleaseSRWLockExclusive(&g_lock);
    return ok;
}

// Adds up raw mouse movement during a drag.
static LRESULT CALLBACK RawProc(HWND wnd, UINT msg, WPARAM w, LPARAM l)
{
    RAWINPUT in;
    UINT size = sizeof(in);
    if (msg == WM_INPUT && GetRawInputData((HRAWINPUT)l, RID_INPUT, &in, &size, sizeof(RAWINPUTHEADER)) != (UINT)-1
        && in.header.dwType == RIM_TYPEMOUSE && !(in.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE))
    {
        AcquireSRWLockExclusive(&g_lock);
        if (g_drag)
        {
            g_x += in.data.mouse.lLastX * g_scale;
            g_y += in.data.mouse.lLastY * g_scale;
            g_packets++;
        }
        ReleaseSRWLockExclusive(&g_lock);
    }
    return DefWindowProcW(wnd, msg, w, l);
}

// Points one user32 function, in this process only, at ours. No SC2 code is changed.
static bool Redirect(const char* name, void* to, void** real)
{
    const uint8_t* p = (const uint8_t*)GetProcAddress(GetModuleHandleW(L"user32.dll"), name);
    if (p[0] == 0x48) p++;
    if (p[0] != 0xFF || p[1] != 0x25) return false;
    int32_t offset;
    memcpy(&offset, p + 2, 4);
    void** slot = (void**)(p + 6 + offset);
    DWORD old;
    if (!VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &old)) return false;
    *real = *slot;
    InterlockedExchangePointer(slot, to);
    VirtualProtect(slot, sizeof(void*), old, &old);
    return true;
}

static DWORD WINAPI Run(LPVOID module)
{
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
    WNDCLASSW wc = {};
    wc.lpfnWndProc = RawProc;
    wc.hInstance = (HINSTANCE)module;
    wc.lpszClassName = L"SC2DragFixRawSink";
    RegisterClassW(&wc);
    HWND wnd = CreateWindowExW(0, wc.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, wc.hInstance, NULL);
    RAWINPUTDEVICE mouse = { 1, 2, RIDEV_INPUTSINK, wnd };
    bool raw = RegisterRawInputDevices(&mouse, 1, sizeof(mouse)) != 0;
    bool set = Redirect("SetCursorPos", (void*)MySetCursorPos, (void**)&RealSetCursorPos);
    bool get = Redirect("GetCursorInfo", (void*)MyGetCursorInfo, (void**)&RealGetCursorInfo);
    Log("SC2DragFix 2.0 dxvk=%d raw=%d SetCursorPos=%d GetCursorInfo=%d", g_dxvk, raw, set, get);
    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) DispatchMessageW(&msg);
    return 0;
}

// Loads dxvk.dll if it is in the same folder, otherwise Windows' own d3d9.dll.
BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID)
{
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(module);
    wchar_t dir[MAX_PATH], path[MAX_PATH];
    GetModuleFileNameW(module, dir, MAX_PATH);
    *wcsrchr(dir, L'\\') = 0;
    swprintf_s(path, L"%s\\dxvk.dll", dir);
    HMODULE d3d9 = LoadLibraryW(path);
    g_dxvk = d3d9 != NULL;
    if (!d3d9)
    {
        GetSystemDirectoryW(path, MAX_PATH);
        wcscat_s(path, L"\\d3d9.dll");
        d3d9 = LoadLibraryW(path);
    }
    for (int i = 0; i < kExportCount; i++) g_fn[i] = (void*)GetProcAddress(d3d9, kExports[i]);
    swprintf_s(path, L"%s\\sc2dragfix.ini", dir);
    if (GetPrivateProfileIntW(L"sc2dragfix", L"log", 0, path))
    {
        swprintf_s(path, L"%s\\sc2dragfix.log", dir);
        g_log = _wfsopen(path, L"a", _SH_DENYNO);
    }
    CloseHandle(CreateThread(NULL, 0, Run, module, 0, NULL));
    return TRUE;
}
