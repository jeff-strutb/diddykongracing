/* host_windows.c: the Windows host: a window, the keyboard, the game controllers and sound
 * out. host/win32 under it supplies time, threads and files.
 *
 * The game has a thread of its own and the main thread keeps the window: host_poll_event
 * drains its message queue. Pictures are drawn by the Direct3D renderer into the window
 * (host_window_handle) on the display's thread, also while the window is being moved or
 * resized, when Windows keeps the main thread to itself.
 *
 *   keys      the message's virtual key; the number pad's are told from the arrows and
 *             the keys above them whether or not NumLock is on
 *   sound     WASAPI, shared mode, 32-bit float, on its own thread
 *   pads      every game controller SDL 3 knows (host/sdl/sdl_pads.c, SDL for the
 *             controllers alone, read on a thread of its own)
 *   F11, Alt+Enter   full screen: the window without its frame over its monitor
 *
 * The window takes any size and shape. Its pixels are the monitor's own, whatever the
 * desktop's scale (per monitor DPI awareness, version 2: game.manifest); taken to a monitor
 * of another scale it keeps the size it seems to have.
 *
 * icon.ico beside the exe is the window's icon when it is there. */
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#define CINTERFACE
#include <windows.h>
#include <initguid.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <shlobj.h>
#include <cpuid.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "host.h"
#include "sdl_pads.h"
#include "../desktop/savedir.h"

#define APP_NAME "Diddy Kong Racing"
#define APP_CLASS "DiddyKongRacing"

static HWND s_win;

/* ---- process -------------------------------------------------------------------- */
static const char *exe_dir(void)
{
    static char here[1024];
    char *s;
    if (!here[0]) {
        GetModuleFileNameA(NULL, here, sizeof here);
        if ((s = strrchr(here, '\\')) != NULL)
            *s = 0;
    }
    return here;
}

const char *host_save_dir(void)
{
    char own[1024], app[MAX_PATH * 3];
    const char *e = getenv("DKR_HOMEDIR");
    if (e && e[0])
        snprintf(own, sizeof own, "%s", e);
    else if (SHGetFolderPathA(NULL, CSIDL_APPDATA, NULL, 0, app) == S_OK)      /* (where they were up to 1.4) */
        snprintf(own, sizeof own, "%s\\%s", app, APP_NAME);
    else
        snprintf(own, sizeof own, "%s\\own", exe_dir());
    return desktop_save_dir(exe_dir(), own);
}

const char *host_resource_dir(void)
{
    const char *e = getenv("DKR_RESDIR");
    return e ? e : exe_dir();
}

/* A windowed exe has no console, so what the game and the platform report goes to log.txt
 * in the save folder (new each run), with what this machine is. DKR_LOGFILE names another
 * file; 0 keeps stderr. */
static void log_open(void)
{
    char path[1040], cpu[49];
    const char *e = getenv("DKR_LOGFILE");
    unsigned r[4];
    int i;
    OSVERSIONINFOW v;
    LONG (WINAPI *rtl)(OSVERSIONINFOW *);
    LONG (WINAPI *ntres)(ULONG *, ULONG *, ULONG *);
    ULONG lo = 0, hi = 0, cur = 0;
    if (e && e[0] == '0')
        return;
    if (e)
        snprintf(path, sizeof path, "%s", e);
    else
        snprintf(path, sizeof path, "%s\\log.txt", host_save_dir());
    if (!freopen(path, "w", stderr))
        return;
    setvbuf(stderr, NULL, _IONBF, 0);
    memset(cpu, 0, sizeof cpu);
    for (i = 0; i < 3; i++) {
        __cpuid(0x80000002 + i, r[0], r[1], r[2], r[3]);
        memcpy(cpu + 16 * i, r, 16);
    }
    memset(&v, 0, sizeof v);
    v.dwOSVersionInfoSize = sizeof v;
    rtl = (LONG (WINAPI *)(OSVERSIONINFOW *))(void *)GetProcAddress(GetModuleHandleA("ntdll.dll"), "RtlGetVersion");
    if (rtl)
        rtl(&v);
    ntres = (LONG (WINAPI *)(ULONG *, ULONG *, ULONG *))(void *)GetProcAddress(GetModuleHandleA("ntdll.dll"), "NtQueryTimerResolution");
    if (ntres)
        ntres(&lo, &hi, &cur);
    fprintf(stderr, "host: %s on Windows %lu.%lu.%lu, %lu logical processors, timer %.1f ms (finest %.1f)\n", cpu,
            v.dwMajorVersion, v.dwMinorVersion, v.dwBuildNumber, (unsigned long)GetActiveProcessorCount(ALL_PROCESSOR_GROUPS),
            cur / 1e4, hi / 1e4);
}

void host_init(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    log_open();
    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    sdl_pads_init(1);
}

/* ---- the event queue the window fills and host_poll_event drains ------------------- */
#define QMAX 256
static host_event s_q[QMAX];
static int s_qh, s_qt;
static uint8_t s_held[256];          /* by virtual key: held */

static void qpush(int type, int vk, int down)
{
    int n = (s_qt + 1) % QMAX;
    if (n != s_qh) {
        s_q[s_qt].type = type;
        s_q[s_qt].vk = vk;
        s_q[s_qt].down = down;
        s_qt = n;
    }
}

static volatile LONG s_cursor;       /* the mouse's arrow is shown: only then is anybody told of it */

static void point_event(LPARAM lp, int pressed)
{
    int n = (s_qt + 1) % QMAX;
    if (n != s_qh && s_cursor) {
        s_q[s_qt].x = (float)(short)LOWORD(lp);
        s_q[s_qt].y = (float)(short)HIWORD(lp);
        qpush(HOST_EV_POINT, 0, pressed);
    }
}

static void key_event(WPARAM wp, LPARAM lp, int down)
{
    int vk = (int)(wp & 0xFF);
    if (!(lp & (1 << 24))) {
        /* the number pad with NumLock off, or Shift held, sends the arrows' and their
           neighbours' keys, but not as extended ones: its own, by the scan code */
        static const uint8_t k_numpad[] = { VK_NUMPAD7, VK_NUMPAD8, VK_NUMPAD9, 0, VK_NUMPAD4, VK_NUMPAD5, VK_NUMPAD6, 0,
                                            VK_NUMPAD1, VK_NUMPAD2, VK_NUMPAD3, VK_NUMPAD0, VK_DECIMAL };
        int scan = (int)(lp >> 16 & 0xFF);
        if (scan >= 0x47 && scan <= 0x53 && k_numpad[scan - 0x47])
            vk = k_numpad[scan - 0x47];
    }
    if (s_held[vk] == down)
        return;                       /* auto-repeat */
    s_held[vk] = (uint8_t)down;
    qpush(HOST_EV_KEY, vk, down);
}

/* ---- the window ----------------------------------------------------------------- */
/* a window's DPI and its frame's size there. Before Windows 10 1607 there is one DPI for
 * the whole desktop, and these two are not in user32.dll. */
static UINT window_dpi(HWND h)
{
    static UINT (WINAPI *fn)(HWND);
    static int looked;
    UINT dpi = 0;
    if (!looked) {
        fn = (UINT (WINAPI *)(HWND))(void *)GetProcAddress(GetModuleHandleA("user32.dll"), "GetDpiForWindow");
        looked = 1;
    }
    if (fn)
        dpi = fn(h);
    if (!dpi) {
        HDC dc = GetDC(NULL);
        dpi = (UINT)GetDeviceCaps(dc, LOGPIXELSX);
        ReleaseDC(NULL, dc);
    }
    return dpi ? dpi : 96;
}

static void frame_size(DWORD style, UINT dpi, int *fw, int *fh)
{
    static BOOL (WINAPI *fn)(RECT *, DWORD, BOOL, DWORD, UINT);
    static int looked;
    RECT r = { 0, 0, 0, 0 };
    if (!looked) {
        fn = (BOOL (WINAPI *)(RECT *, DWORD, BOOL, DWORD, UINT))(void *)GetProcAddress(GetModuleHandleA("user32.dll"),
                                                                                       "AdjustWindowRectExForDpi");
        looked = 1;
    }
    if (!fn || !fn(&r, style, FALSE, 0, dpi))
        AdjustWindowRect(&r, style, FALSE);
    *fw = r.right - r.left;
    *fh = r.bottom - r.top;
}

/* F11, Alt+Enter: the window without its frame over the whole of its monitor, and
 * back to where it was. The renderers follow the window's size, so the game is not told. */
static volatile LONG s_full;
static LONG_PTR s_full_style;
static WINDOWPLACEMENT s_full_place;

/* over the whole of the monitor it is on, now or again when that has changed */
static void full_fit(void)
{
    MONITORINFO mi;
    mi.cbSize = sizeof mi;
    if (GetMonitorInfoA(MonitorFromWindow(s_win, MONITOR_DEFAULTTONEAREST), &mi))
        SetWindowPos(s_win, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right - mi.rcMonitor.left,
                     mi.rcMonitor.bottom - mi.rcMonitor.top, SWP_NOOWNERZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}

static void fullscreen_toggle(void)
{
    if (!s_full) {
        s_full_place.length = sizeof s_full_place;
        if (!GetWindowPlacement(s_win, &s_full_place))
            return;
        s_full_style = GetWindowLongPtrA(s_win, GWL_STYLE);
        s_full = 1;
        SetWindowLongPtrA(s_win, GWL_STYLE, (s_full_style & ~(LONG_PTR)WS_OVERLAPPEDWINDOW) | WS_POPUP);
        full_fit();
    } else {
        s_full = 0;
        SetWindowLongPtrA(s_win, GWL_STYLE, s_full_style);
        SetWindowPlacement(s_win, &s_full_place);
        SetWindowPos(s_win, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    }
}

/* what other threads ask of the window's */
#define WM_FULL (WM_APP + 1)            /* wp: full screen or not */
#define WM_ARROW (WM_APP + 2)           /* the arrow comes or goes */

static LRESULT CALLBACK wnd_proc(HWND h, UINT m, WPARAM wp, LPARAM lp)
{
    switch (m) {
    case WM_FULL:
        if (s_full != (LONG)wp)
            fullscreen_toggle();
        return 0;
    case WM_ARROW: {
        POINT at;
        if (GetCursorPos(&at) && WindowFromPoint(at) == h && SendMessageA(h, WM_NCHITTEST, 0, MAKELPARAM(at.x, at.y)) == HTCLIENT)
            SetCursor(s_cursor ? LoadCursor(NULL, IDC_ARROW) : NULL);
        return 0;
    }
    case WM_MOUSEMOVE:
        point_event(lp, 0);
        return 0;
    case WM_LBUTTONDOWN:
        point_event(lp, 1);
        return 0;
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
        if (wp == VK_F11 || (m == WM_SYSKEYDOWN && wp == VK_RETURN)) {   /* full screen: not the game's key */
            if (!(lp & (1 << 30)))                                       /* (not held down: auto-repeat) */
                fullscreen_toggle();
            return 0;
        }
        if (m == WM_SYSKEYDOWN && wp == VK_F4)
            break;                    /* Alt+F4: the window's close */
        key_event(wp, lp, 1);
        return 0;                     /* (Alt alone must not open the window menu) */
    case WM_KEYUP:
    case WM_SYSKEYUP:
        key_event(wp, lp, 0);
        return 0;
    case WM_SYSCOMMAND:
        if ((wp & 0xFFF0) == SC_KEYMENU || (wp & 0xFFF0) == SC_SCREENSAVE || (wp & 0xFFF0) == SC_MONITORPOWER)
            return 0;                 /* (a player with a game controller touches no key) */
        break;
    case WM_SETFOCUS:
        qpush(HOST_EV_FOCUS, 0, 1);
        return 0;
    case WM_KILLFOCUS:
        memset(s_held, 0, sizeof s_held);        /* keys held when the focus leaves go up elsewhere */
        qpush(HOST_EV_FOCUS, 0, 0);
        return 0;
    case WM_GETMINMAXINFO: {          /* no largest size (Windows' own is the desktop's) */
        MINMAXINFO *mm = (MINMAXINFO *)lp;
        DefWindowProcA(h, m, wp, lp);
        mm->ptMaxTrackSize.x = mm->ptMaxTrackSize.y = 32767;
        return 0;
    }
    case WM_DPICHANGED:               /* on a monitor of another scale */
        if (s_full) {
            full_fit();
        } else {
            const RECT *to = (const RECT *)lp;
            SetWindowPos(h, NULL, to->left, to->top, to->right - to->left, to->bottom - to->top,
                         SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_NOACTIVATE);
        }
        return 0;
    case WM_DISPLAYCHANGE:            /* the monitor's size changed, or it went */
        if (s_full)
            full_fit();
        break;
    case WM_CLOSE:
        qpush(HOST_EV_CLOSE, 0, 0);
        return 0;                     /* host_shutdown closes it, when the run has ended */
    case WM_ERASEBKGND:
        return 1;
    case WM_SETCURSOR:
        if (LOWORD(lp) == HTCLIENT) { /* the game has no use for it, but a menu may have */
            SetCursor(s_cursor ? LoadCursor(NULL, IDC_ARROW) : NULL);
            return TRUE;
        }
        break;
    }
    return DefWindowProcA(h, m, wp, lp);
}

static int env_is_1(const char *name)
{
    const char *e = getenv(name);
    return e && e[0] == '1';
}

int host_full_screen(void) { return (int)s_full; }

void host_set_full_screen(int on)
{
    if (s_win)
        PostMessageA(s_win, WM_FULL, (WPARAM)(on != 0), 0);
    else
        s_full = on != 0;               /* (host_window_open sees to it) */
}

void host_cursor(int on)
{
    s_cursor = on;
    if (s_win)
        PostMessageA(s_win, WM_ARROW, 0, 0);
}

int host_window_open(int width, int height, const char *title)
{
    int full = env_is_1("DKR_FULLSCREEN") || s_full;
    WNDCLASSA wc;
    MONITORINFO mi;
    DWORD style = WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN | WS_CLIPSIBLINGS;
    char ico[MAX_PATH + 16];
    HANDLE icon;
    double k;
    UINT dpi;
    int fw, fh;
    if (s_win)
        return 1;
    s_full = 0;
    memset(&wc, 0, sizeof wc);
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = GetModuleHandleA(NULL);
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    wc.lpszClassName = APP_CLASS;
    RegisterClassA(&wc);
    s_win = CreateWindowA(APP_CLASS, title ? title : APP_NAME, style, CW_USEDEFAULT, CW_USEDEFAULT,
                          width, height, NULL, NULL, wc.hInstance, NULL);
    if (!s_win)
        return 0;
    /* its size at its monitor's scale, or as large as there is room for, in the middle */
    dpi = window_dpi(s_win);
    frame_size(style, dpi, &fw, &fh);
    k = dpi / 96.0;
    mi.cbSize = sizeof mi;
    if (GetMonitorInfoA(MonitorFromWindow(s_win, MONITOR_DEFAULTTOPRIMARY), &mi)) {
        const RECT *room = &mi.rcWork;
        int rw = room->right - room->left, rh = room->bottom - room->top, w, h;
        if (k * height > rh - fh)
            k = (double)(rh - fh) / height;
        if (k * width > rw - fw)
            k = (double)(rw - fw) / width;
        w = (int)(width * k + 0.5) + fw;
        h = (int)(height * k + 0.5) + fh;
        SetWindowPos(s_win, NULL, room->left + (rw - w) / 2, room->top + (rh - h) / 2, w, h,
                     SWP_NOZORDER | SWP_NOACTIVATE);
    }
    snprintf(ico, sizeof ico, "%s\\icon.ico", host_resource_dir());
    icon = LoadImageA(NULL, ico, IMAGE_ICON, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_LOADFROMFILE);
    if (!icon)                                      /* (the program's own: game.rc) */
        icon = LoadImageA(GetModuleHandleA(NULL), MAKEINTRESOURCEA(1), IMAGE_ICON, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), 0);
    if (icon)
        SendMessageA(s_win, WM_SETICON, ICON_BIG, (LPARAM)icon);
    icon = LoadImageA(NULL, ico, IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_LOADFROMFILE);
    if (!icon)                                      /* (the program's own: game.rc) */
        icon = LoadImageA(GetModuleHandleA(NULL), MAKEINTRESOURCEA(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0);
    if (icon)
        SendMessageA(s_win, WM_SETICON, ICON_SMALL, (LPARAM)icon);
    ShowWindow(s_win, env_is_1("DKR_NOACTIVATE") ? SW_SHOWNOACTIVATE : SW_SHOW);
    if (full)
        fullscreen_toggle();
    if (!env_is_1("DKR_NOACTIVATE"))
        SetForegroundWindow(s_win);
    /* (a player with a game controller touches no key: the screen stays on) */
    SetThreadExecutionState(ES_CONTINUOUS | ES_DISPLAY_REQUIRED);
    return 1;
}

void host_window_close(void)
{
    if (s_win) {
        SetThreadExecutionState(ES_CONTINUOUS);
        DestroyWindow(s_win);
        s_win = NULL;
    }
}

void *host_window_handle(void) { return s_win; }

void host_window_pixels(int *w, int *h)
{
    RECT r;
    *w = *h = 0;
    if (s_win && GetClientRect(s_win, &r)) {
        *w = r.right;
        *h = r.bottom;
    }
}

int host_window_shown(void) { return s_win && IsWindowVisible(s_win) && !IsIconic(s_win); }

int host_poll_event(host_event *ev, uint32_t wait_ms)
{
    MSG m;
    while (s_qh == s_qt) {
        if (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) {
            DispatchMessageA(&m);
            continue;
        }
        if (wait_ms == 0 ||
            MsgWaitForMultipleObjects(0, NULL, FALSE, wait_ms == 0xFFFFFFFFu ? INFINITE : wait_ms, QS_ALLINPUT) == WAIT_TIMEOUT)
            return 0;
        wait_ms = 0;
    }
    *ev = s_q[s_qh];
    s_qh = (s_qh + 1) % QMAX;
    return 1;
}

void host_message_box(const char *text, const char *caption)
{
    MessageBoxA(s_win, text ? text : "", caption ? caption : APP_NAME, MB_OK | MB_ICONERROR);
}

/* ---- sound out: WASAPI ------------------------------------------------------------ */
/* KSDATAFORMAT_SUBTYPE_IEEE_FLOAT (ksmedia.h), spelled here */
static const GUID k_subtype_float = { 0x00000003, 0x0000, 0x0010, { 0x80, 0x00, 0x00, 0xAA, 0x00, 0x38, 0x9B, 0x71 } };
static IAudioClient        *s_ac;
static IAudioRenderClient  *s_rc;
static HANDLE               s_aev, s_athread;
static volatile LONG        s_astop;
static host_audio_fn        s_afn;
static void                *s_auser;
static UINT32               s_abuf;
static int                  s_ach, s_arate;

/* the default device's stream, made and started; 0: there is none */
static int audio_begin(void)
{
    IMMDeviceEnumerator *en = NULL;
    IMMDevice *dev = NULL;
    WAVEFORMATEXTENSIBLE wf;
    WAVEFORMATEX *mix = NULL;
    if (FAILED(CoCreateInstance(&CLSID_MMDeviceEnumerator, NULL, CLSCTX_ALL, &IID_IMMDeviceEnumerator, (void **)&en)))
        return 0;
    if (FAILED(IMMDeviceEnumerator_GetDefaultAudioEndpoint(en, eRender, eConsole, &dev))) {
        IMMDeviceEnumerator_Release(en);
        return 0;
    }
    IMMDeviceEnumerator_Release(en);
    if (FAILED(IMMDevice_Activate(dev, &IID_IAudioClient, CLSCTX_ALL, NULL, (void **)&s_ac))) {
        IMMDevice_Release(dev);
        return 0;
    }
    IMMDevice_Release(dev);
    IAudioClient_GetMixFormat(s_ac, &mix);
    /* float at the mixer's rate; the shared-mode engine converts */
    memset(&wf, 0, sizeof wf);
    wf.Format.wFormatTag = WAVE_FORMAT_EXTENSIBLE;
    wf.Format.nChannels = (WORD)(mix && mix->nChannels ? mix->nChannels : 2);
    wf.Format.nSamplesPerSec = (DWORD)s_arate;
    wf.Format.wBitsPerSample = 32;
    wf.Format.nBlockAlign = (WORD)(wf.Format.nChannels * 4);
    wf.Format.nAvgBytesPerSec = wf.Format.nSamplesPerSec * wf.Format.nBlockAlign;
    wf.Format.cbSize = 22;
    wf.Samples.wValidBitsPerSample = 32;
    wf.dwChannelMask = wf.Format.nChannels == 2 ? (SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT)
                       : mix && mix->wFormatTag == WAVE_FORMAT_EXTENSIBLE ? ((WAVEFORMATEXTENSIBLE *)mix)->dwChannelMask : 0;
    wf.SubFormat = k_subtype_float;
    if (mix)
        CoTaskMemFree(mix);
    s_ach = wf.Format.nChannels;
    if (FAILED(IAudioClient_Initialize(s_ac, AUDCLNT_SHAREMODE_SHARED,
                                       AUDCLNT_STREAMFLAGS_EVENTCALLBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM |
                                       AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY,
                                       500000, 0, (WAVEFORMATEX *)&wf, NULL)) ||
        FAILED(IAudioClient_GetBufferSize(s_ac, &s_abuf)) ||
        FAILED(IAudioClient_GetService(s_ac, &IID_IAudioRenderClient, (void **)&s_rc))) {
        IAudioClient_Release(s_ac);
        s_ac = NULL;
        return 0;
    }
    IAudioClient_SetEventHandle(s_ac, s_aev);
    IAudioClient_Start(s_ac);
    return 1;
}

static void audio_end(void)
{
    IAudioClient_Stop(s_ac);
    IAudioRenderClient_Release(s_rc);
    IAudioClient_Release(s_ac);
    s_ac = NULL;
    s_rc = NULL;
}

static DWORD WINAPI audio_main(LPVOID p)
{
    float tmp[2 * 4096];
    (void)p;
    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    while (!s_astop) {
        UINT32 pad = 0, n, k;
        BYTE *buf;
        HRESULT hr;
        if (!s_ac && !audio_begin()) {
            WaitForSingleObject(s_aev, 1000);
            continue;
        }
        WaitForSingleObject(s_aev, 100);
        hr = IAudioClient_GetCurrentPadding(s_ac, &pad);
        if (hr == AUDCLNT_E_DEVICE_INVALIDATED || hr == AUDCLNT_E_RESOURCES_INVALIDATED ||
            hr == AUDCLNT_E_SERVICE_NOT_RUNNING)
            audio_end();                              /* (the device went: on with the one there is now) */
        if (FAILED(hr))
            continue;
        n = s_abuf - pad;
        while (n > 0) {
            UINT32 m = n > 4096 ? 4096 : n;
            if (FAILED(IAudioRenderClient_GetBuffer(s_rc, m, &buf)))
                break;
            s_afn(tmp, (int)m, s_auser);
            /* the mixer is stereo; the device may have more channels */
            for (k = 0; k < m; k++) {
                float *o = (float *)buf + (size_t)k * (size_t)s_ach;
                int c;
                o[0] = tmp[2 * k];
                if (s_ach > 1)
                    o[1] = tmp[2 * k + 1];
                for (c = 2; c < s_ach; c++)
                    o[c] = 0;
            }
            IAudioRenderClient_ReleaseBuffer(s_rc, m, 0);
            n -= m;
        }
    }
    return 0;
}

int host_audio_open(int rate, host_audio_fn fn, void *user)
{
    if (s_athread)
        return 1;
    s_arate = rate;
    s_aev = CreateEventA(NULL, FALSE, FALSE, NULL);
    if (!audio_begin()) {
        CloseHandle(s_aev);
        return 0;
    }
    s_afn = fn;
    s_auser = user;
    s_astop = 0;
    s_athread = CreateThread(NULL, 0, audio_main, NULL, 0, NULL);
    return 1;
}

void host_audio_close(void)
{
    if (!s_athread)
        return;
    InterlockedExchange(&s_astop, 1);
    SetEvent(s_aev);
    WaitForSingleObject(s_athread, INFINITE);
    CloseHandle(s_athread);
    s_athread = NULL;
    if (s_ac)
        audio_end();
    CloseHandle(s_aev);
}

/* ---- game controllers: SDL's gamepads (host/sdl/sdl_pads.c) ------------------------ */
int host_pad_there(int i) { return sdl_pads_there(i); }
int host_pad_read(int i, host_pad *o) { return sdl_pads_read(i, o); }
int host_pad_name(int i, char *buf, int n) { return sdl_pads_name(i, buf, n); }
int host_pad_rumble(int i, int on) { return sdl_pads_rumble(i, on); }

/* ---- the end ------------------------------------------------------------------------ */
void host_shutdown(void)
{
    host_audio_close();
    sdl_pads_quit();
    host_window_close();
}
