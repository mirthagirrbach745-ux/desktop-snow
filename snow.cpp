// 桌面飘雪：雪积在任务栏上，可以滚雪球、堆雪人；还能换成雨、雷、风、晴、夜、云、雾，每种天气有自己的玩法。
// 这个文件只管窗口、托盘菜单和读天气，玩法都在 src/ 里。编译见 build.ps1。
#include "src/play.h"

static HWND wnd, taskbar; static bool clickable, hiddenFs, quitting, follow; static UINT msgTaskbar;
static bool trial;                                         // --scene N：只看这个天气，不改设置
static HCURSOR handOpen, handClosed; static NOTIFYICONDATAW nid; static HANDLE quitEvent, reader; static double nextRead = 0, readSince = 0, clockNow = 0, playUntil = 0; static std::wstring weather;
static const wchar_t *KEY = L"Software\\DesktopSnow", *RUN = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", *RUNNAME = L"DesktopSnow";

// ───────────────────────── 设置 ─────────────────────────
static int loadInt(const wchar_t *n, int def) { DWORD v, c = 4; return RegGetValueW(HKEY_CURRENT_USER, KEY, n, RRF_RT_REG_DWORD, 0, &v, &c) ? def : int(v); }
static void saveInt(const wchar_t *n, DWORD v) { if (!trial) RegSetKeyValueW(HKEY_CURRENT_USER, KEY, n, REG_DWORD, &v, 4); }
static bool loadText(const wchar_t *n, std::wstring &t) { wchar_t buf[2048]; DWORD cb = sizeof buf; if (RegGetValueW(HKEY_CURRENT_USER, KEY, n, RRF_RT_REG_SZ, 0, buf, &cb)) return false; t = buf; return true; }
static void saveText(const wchar_t *n, const std::wstring &t) { if (!trial) RegSetKeyValueW(HKEY_CURRENT_USER, KEY, n, REG_SZ, t.c_str(), DWORD(t.size() * 2 + 2)); }
static void saveScene() { std::string s = saveBodies(); saveText(L"Bodies", std::wstring(s.begin(), s.end())); saveInt(L"Snow", DWORD(snowMean / S * 10)); saveInt(L"Water", DWORD(level / S * 10)); }

// ───────────────────────── 真实天气 ─────────────────────────
// 天气就是任务栏小组件按钮上的那行字（例如“小组件 23°C 局部晴朗”），不联网，也不需要位置。
// 由一个读完就退出的子进程（--weather）来读，主程序不用常驻那些组件，省内存。
// MinGW 的头文件里没有 UI Automation 接口，按 Windows SDK 里的虚表序号直接调用。
template <class... A> static HRESULT call(IUnknown *o, int index, A... a) { return (*reinterpret_cast<HRESULT(WINAPI ***)(IUnknown *, A...)>(o))[index](o, a...); }
static int readWeather() {
    static const GUID CLSID_Uia = {0xff48dba4, 0x60ef, 0x4201, {0xaa, 0x87, 0x54, 0x10, 0x3e, 0xef, 0x59, 0x4e}}, IID_Uia = {0x30cbe57d, 0xd9d0, 0x452a, {0xab, 0x13, 0x7a, 0xc5, 0xac, 0x48, 0x25, 0xee}};
    IUnknown *ua = nullptr, *bar = nullptr, *cond = nullptr, *button = nullptr; BSTR name = nullptr; VARIANT id; id.vt = VT_BSTR; id.bstrVal = SysAllocString(L"WidgetsButton");
    HWND tray = FindWindowW(L"Shell_TrayWnd", nullptr); std::wstring text;
    if (tray && SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)) && SUCCEEDED(CoCreateInstance(CLSID_Uia, nullptr, CLSCTX_INPROC_SERVER, IID_Uia, (void **)&ua))
        && SUCCEEDED(call(ua, 6 /* ElementFromHandle */, tray, &bar)) && bar && SUCCEEDED(call(ua, 23 /* CreatePropertyCondition */, 30011 /* AutomationId */, id, &cond))
        && SUCCEEDED(call(bar, 5 /* FindFirst */, 4 /* 所有后代 */, cond, &button)) && button && SUCCEEDED(call(button, 23 /* get_CurrentName */, &name)) && name) text = name;
    size_t cut = text.find_first_of(L"-0123456789"); if (cut != std::wstring::npos) text = text.substr(cut);     // 去掉前面的“小组件”
    for (wchar_t &c : text) if (c == L'\r' || c == L'\n') c = L' ';
    if (parseWeather(text, false) < 0) return 1;
    saveText(L"Weather", text.substr(0, 60)); return 0;
}
static bool isNight() {                                     // 按日期估算日出日落
    SYSTEMTIME t; GetLocalTime(&t); float half = 6 + .9f * std::sin(((t.wMonth - 1) * 30.4f + t.wDay - 80) * 6.2832f / 365), h = t.wHour + t.wMinute / 60.f; return h < 12.2f - half || h > 12.2f + half;
}
static void showTip() {
    std::wstring t = std::wstring(L"桌面飘雪 · ") + SCENE_NAME[scene] + (follow ? L"（" + (weather.empty() ? std::wstring(L"暂时读不到天气") : weather) + L"）" : L"") + L"\n" + SCENE_HINT[scene];
    if (t.substr(0, 127) == nid.szTip) return;
    wcsncpy(nid.szTip, t.c_str(), 127); nid.szTip[127] = 0; if (nid.hWnd) Shell_NotifyIconW(NIM_MODIFY, &nid);
}
static void enter(Scene s) { setScene(s); if (s != SNOW) company(); showTip(); }
static void applyWeather() { int s = parseWeather(weather, isNight()); strength = rainPower(weather); if (s >= 0 && s != scene) enter(Scene(s)); else showTip(); }
static void watchWeather() {                                // 每 5 分钟读一次；昼夜每次都重新判断
    if (!follow) return;
    if (reader) {
        if (WaitForSingleObject(reader, 0) == WAIT_TIMEOUT) { if (clockNow - readSince > 10) TerminateProcess(reader, 1); return; }
        DWORD code = 1; GetExitCodeProcess(reader, &code); CloseHandle(reader); reader = nullptr; nextRead = clockNow + (code ? 60 : 300);
        if (!code) loadText(L"Weather", weather);
        applyWeather();
    } else if (clockNow >= nextRead) {
        wchar_t path[MAX_PATH]; GetModuleFileNameW(nullptr, path, MAX_PATH); std::wstring cmd = L"\"" + std::wstring(path) + L"\" --weather"; STARTUPINFOW si{}; si.cb = sizeof si; PROCESS_INFORMATION pi{};
        if (CreateProcessW(path, &cmd[0], nullptr, nullptr, FALSE, IDLE_PRIORITY_CLASS, nullptr, nullptr, &si, &pi)) { CloseHandle(pi.hThread); reader = pi.hProcess; readSince = clockNow; } else nextRead = clockNow + 300;
    }
}

// ───────────────────────── 窗口 ─────────────────────────
static HCURSOR makeHand(bool closed) {
    static const char *open[] = {
        "......##........","..##.#oo###.....",".#oo##oo#oo#....",".#oo##oo#oo#.#..","..#oo#oo#oo##o#.","..#oo#oo#oo#oo#.",
        ".##.#ooooooooo#.","#oo##oooooooo#..","#ooo#oooooooo#..",".#oooooooooo#...","..#ooooooooo#...","..#ooooooooo#...",
        "...#ooooooo#....","....#oooooo#....","....#oooooo#....","................"};
    static const char *fist[] = {
        "................","................","................","....##.##.##....","...#oo#oo#oo##..","...#oooooooo#o#.",
        "....#ooooooooo#.","...##ooooooooo#.","..#ooooooooooo#.","..#oooooooooo#..","..#oooooooooo#..","...#ooooooooo#..",
        "....#ooooooo#...",".....#ooooo#....",".....#ooooo#....","................"};
    int k = max(1, GetSystemMetrics(SM_CXCURSOR) / 32), n = 16 * k; const char **m = closed ? fist : open; vector<uint32_t> px(n * n);
    for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) { char c = m[y / k][x / k]; px[y * n + x] = c == '#' ? 0xFF000000 : c == 'o' ? 0xFFFFFFFF : 0; }
    vector<uint8_t> zero(n * n / 8 + n * 2, 0); ICONINFO ii{FALSE, DWORD(n / 2), DWORD(n / 2), CreateBitmap(n, n, 1, 1, zero.data()), CreateBitmap(n, n, 1, 32, px.data())};
    HCURSOR c = (HCURSOR)CreateIconIndirect(&ii); DeleteObject(ii.hbmMask); DeleteObject(ii.hbmColor); return c;
}

// 画面从屏幕顶到任务栏上沿；任务栏自动隐藏、换分辨率时跟着变
static void measure(int &w, int &h) {
    w = GetSystemMetrics(SM_CXSCREEN); int sh = GetSystemMetrics(SM_CYSCREEN); h = sh - 1; RECT r;
    if (!IsWindow(taskbar)) taskbar = FindWindowW(L"Shell_TrayWnd", nullptr);
    if (taskbar && GetWindowRect(taskbar, &r) && r.top > sh / 2 && r.top < sh) h = r.top;
}
static bool fullscreenApp() {
    HWND f = GetForegroundWindow(); RECT r; wchar_t c[64] = L"";
    if (!f || !GetWindowRect(f, &r) || r.left > 0 || r.top > 0 || r.right < GetSystemMetrics(SM_CXSCREEN) || r.bottom < GetSystemMetrics(SM_CYSCREEN)) return false;
    GetClassNameW(f, c, 64);
    for (auto s : {L"Progman", L"WorkerW", L"Shell_TrayWnd", L"XamlExplorerHostIslandWindow", L"ForegroundStaging", L"Windows.UI.Core.CoreWindow"}) if (!wcscmp(c, s)) return false;
    return true;
}
// 平时鼠标完全穿透，只有指在能玩的东西上才接住点击
static void setClickable(bool on) {
    if (on == clickable) return;
    clickable = on; LONG ex = GetWindowLongW(wnd, GWL_EXSTYLE);
    SetWindowLongW(wnd, GWL_EXSTYLE, on ? ex & ~WS_EX_TRANSPARENT : ex | WS_EX_TRANSPARENT);
}

// 天上的东西下面是桌面吗？刚选了天气、正在玩的一分钟里都算是
static int skyClear(float x, float y) {
    if (clockNow < playUntil) return 1;
    if (clickable) return -1;                               // 这时候最上面的窗口就是自己，看不到下面
    HWND under = WindowFromPoint({LONG(x), LONG(y)}); wchar_t c[32] = L""; if (under) GetClassNameW(GetAncestor(under, GA_ROOT), c, 32);
    return !wcscmp(c, L"Progman") || !wcscmp(c, L"WorkerW");
}

static int frame() {                                        // 返回多少毫秒后再来
    static LARGE_INTEGER fq, t0, last; static double slow = 0; static float hover = 0; LARGE_INTEGER t; QueryPerformanceCounter(&t);
    if (!fq.QuadPart) { QueryPerformanceFrequency(&fq); t0 = last = t; }
    float dt = float(t.QuadPart - last.QuadPart) / fq.QuadPart; last = t; slow += dt; clockNow = double(t.QuadPart - t0.QuadPart) / fq.QuadPart;
    if (slow > .5) {
        slow = 0; watchWeather(); bool fs = fullscreenApp();
        if (fs != hiddenFs) { hiddenFs = fs; if (fs) release(); ShowWindow(wnd, fs ? SW_HIDE : SW_SHOWNOACTIVATE); }
    }
    if (hiddenFs) return 500;
    int w, h; measure(w, h); if (w != W || h != H) { SetWindowPos(wnd, HWND_TOPMOST, 0, 0, w, h, SWP_NOACTIVATE); resizeScene(w, h); }
    POINT p; GetCursorPos(&p); curX = float(p.x); curY = float(p.y);
    // 雨伞要停一下才能点；天上的东西压在别的窗口上时不接点击；别的程序正在拖动时，绝不插进去抢鼠标
    static int clear = 0; int over = touch(curX, curY); bool down = GetAsyncKeyState(VK_LBUTTON) < 0;
    if (over == 3 && !clickable) clear = skyClear(curX, curY);
    hover = over == 2 || (over == 3 && clear) ? hover + dt : 0;
    setClickable(holding() || ((over == 1 || hover > .22f) && (clickable || !down)));
    int wait = tick(clampf(dt, .001f, .05f), float(std::fmod(clockNow, 14400)));                     // 四小时绕回一次，开几天也不丢精度
    if (dirtyScene) { dc->Commit(); dirtyScene = false; }
    return wait;
}

static void menu() {
    enum { M_FOLLOW = 1, M_SMALL, M_MID, M_BIG, M_AUTO, M_AGAIN, M_QUIT, M_SCENE = 20 };
    static const wchar_t *play[SCENES] = {L"滚雪球，堆雪人", L"放纸船，拿走雨伞", L"点乌云，劈闪电", L"放风筝，甩鼠标变风向", L"拖太阳，种花", L"连星座，下流星雨", L"挤云下雨，合成雷云", L"擦开雾，找兔子"};
    int d = loadInt(L"Density", 100); bool autorun = !RegGetValueW(HKEY_CURRENT_USER, RUN, RUNNAME, RRF_RT_REG_SZ, 0, 0, 0);
    HMENU m = CreatePopupMenu(), sky = CreatePopupMenu(), s = CreatePopupMenu();
    std::wstring real = L"跟随真实天气"; if (follow) real += L"\t" + (weather.empty() ? std::wstring(L"暂时读不到") : weather);
    AppendMenuW(sky, follow ? MF_CHECKED : 0, M_FOLLOW, real.c_str()); AppendMenuW(sky, MF_SEPARATOR, 0, 0);
    for (int i = 0; i < SCENES; i++) AppendMenuW(sky, 0, M_SCENE + i, (std::wstring(SCENE_NAME[i]) + L"\t" + play[i]).c_str());
    CheckMenuRadioItem(sky, M_SCENE, M_SCENE + SCENES - 1, M_SCENE + scene, MF_BYCOMMAND);
    AppendMenuW(s, 0, M_SMALL, L"小雪"); AppendMenuW(s, 0, M_MID, L"适中"); AppendMenuW(s, 0, M_BIG, L"大雪"); CheckMenuRadioItem(s, M_SMALL, M_BIG, d < 80 ? M_SMALL : d > 150 ? M_BIG : M_MID, MF_BYCOMMAND);
    AppendMenuW(m, MF_POPUP, (UINT_PTR)sky, L"天气"); AppendMenuW(m, MF_POPUP, (UINT_PTR)s, L"雪量"); AppendMenuW(m, MF_SEPARATOR, 0, 0);
    AppendMenuW(m, 0, M_AGAIN, L"重新开始"); AppendMenuW(m, autorun ? MF_CHECKED : 0, M_AUTO, L"开机自动启动"); AppendMenuW(m, MF_SEPARATOR, 0, 0); AppendMenuW(m, 0, M_QUIT, L"退出");
    POINT p; GetCursorPos(&p); SetForegroundWindow(wnd); SetTimer(wnd, 1, 33, nullptr);         // 菜单开着时画面继续动
    int r = TrackPopupMenu(m, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON, p.x, p.y, 0, wnd, 0); KillTimer(wnd, 1); DestroyMenu(m);
    if (r >= M_SCENE) { follow = false; strength = pace = 1; enter(Scene(r - M_SCENE)); playUntil = clockNow + 60; saveInt(L"Scene", scene); saveInt(L"Follow", 0); }
    else if (r == M_FOLLOW) { follow = !follow; nextRead = 0; pace = follow ? 1 / 60.f : 1; playUntil = clockNow + 60; saveInt(L"Follow", follow); if (!follow) { strength = 1; saveInt(L"Scene", scene); } showTip(); }
    else if (r >= M_SMALL && r <= M_BIG) { int v = r == M_SMALL ? 50 : r == M_MID ? 100 : 250; density = v / 100.f; makeGoal(); saveInt(L"Density", v); }
    else if (r == M_AUTO) {
        if (autorun) RegDeleteKeyValueW(HKEY_CURRENT_USER, RUN, RUNNAME);
        else { wchar_t path[MAX_PATH]; GetModuleFileNameW(0, path, MAX_PATH); std::wstring q = L"\"" + std::wstring(path) + L"\""; RegSetKeyValueW(HKEY_CURRENT_USER, RUN, RUNNAME, REG_SZ, q.c_str(), DWORD(q.size() * 2 + 2)); }
    }
    else if (r == M_AGAIN) restart();
    else if (r == M_QUIT) quitting = true;
}

static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (h != wnd) return DefWindowProcW(h, m, w, l);
    if (m == msgTaskbar) { Shell_NotifyIconW(NIM_ADD, &nid); taskbar = nullptr; return 0; }
    switch (m) {
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_SETCURSOR: SetCursor(holding() ? handClosed : handOpen); return TRUE;
    case WM_LBUTTONDOWN: { POINT p; GetCursorPos(&p); press(float(p.x), float(p.y)); playUntil = clockNow + 60; if (holding()) { SetCapture(h); SetCursor(handClosed); } return 0; }
    case WM_LBUTTONUP: release(); ReleaseCapture(); return 0;
    case WM_CAPTURECHANGED: release(); return 0;
    case WM_TIMER: frame(); return 0;
    case WM_ENDSESSION: if (w) saveScene(); return 0;
    case WM_APP: if (LOWORD(l) == WM_RBUTTONUP || LOWORD(l) == WM_LBUTTONUP) menu(); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, LPWSTR args, int) {
    if (wcsstr(args, L"--weather")) return readWeather();
    quitEvent = CreateEventW(nullptr, FALSE, FALSE, L"Local\\DesktopSnow.Quit");
    if (GetLastError() == ERROR_ALREADY_EXISTS) { SetEvent(quitEvent); return 0; }              // 再次双击 = 关闭
    auto aware = (BOOL(WINAPI *)(HANDLE))(void *)GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetProcessDpiAwarenessContext"); if (aware) aware((HANDLE)-4);      // 每显示器 DPI 感知 V2
    HDC sc = GetDC(nullptr); S = GetDeviceCaps(sc, LOGPIXELSX) / 96.f; fastest = 1000 / min(max(GetDeviceCaps(sc, VREFRESH), 60), 120); ReleaseDC(nullptr, sc);
    rngState ^= GetTickCount(); msgTaskbar = RegisterWindowMessageW(L"TaskbarCreated"); handOpen = makeHand(false); handClosed = makeHand(true);
    WNDCLASSW wc{}; wc.lpfnWndProc = proc; wc.hInstance = inst; wc.lpszClassName = L"DesktopSnow"; RegisterClassW(&wc);
    int w, h; measure(w, h);
    wnd = CreateWindowExW(WS_EX_NOREDIRECTIONBITMAP | WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, wc.lpszClassName, L"桌面飘雪", WS_POPUP, 0, 0, w, h, 0, 0, inst, 0);
    SetLayeredWindowAttributes(wnd, 0, 255, LWA_ALPHA);
    if (!initComposition(wnd)) { MessageBoxW(nullptr, L"无法初始化系统合成器，桌面飘雪不能运行。", L"桌面飘雪", MB_ICONERROR); return 1; }

    follow = loadInt(L"Follow", 0) != 0; scene = Scene(min(max(loadInt(L"Scene", SNOW), 0), SCENES - 1)); skyOpen = skyClear;
    if (follow) { pace = 1 / 60.f; loadText(L"Weather", weather); int s = parseWeather(weather, isNight()); if (s >= 0) scene = Scene(s); strength = rainPower(weather); }
    if (const wchar_t *k = wcsstr(args, L"--scene ")) { trial = true; follow = false; scene = Scene(min(max(_wtoi(k + 8), 0), SCENES - 1)); if (wcsstr(args, L"--play")) playUntil = 1e9; }
    env = PRESET[scene]; density = loadInt(L"Density", 100) / 100.f; initArt(); resizeScene(w, h);
    int had = loadInt(L"Snow", -1); float full = 0; for (float g : goal) full += g / goal.size();       // 接着上次的积雪和积水
    if (had >= 0) for (size_t i = 0; i < snow.size(); i++) snow[i] = goal[i] * min(1.2f, had * S / 10 / full);
    level = clampf(loadInt(L"Water", 0) * S / 10, 0, 9 * S); if (scene != SNOW) std::fill(wet.begin(), wet.end(), .7f); else ice = level > 0;
    std::wstring who; if (loadText(L"Bodies", who)) parseBodies(std::string(who.begin(), who.end()));
    if (bodies.empty() || scene != SNOW) company();

    nid.cbSize = sizeof nid; nid.uID = 1; nid.uFlags = NIF_ICON | NIF_TIP | NIF_MESSAGE; nid.uCallbackMessage = WM_APP; showTip(); nid.hWnd = wnd;
    nid.hIcon = (HICON)LoadImageW(inst, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0); Shell_NotifyIconW(NIM_ADD, &nid);
    ShowWindow(wnd, SW_SHOWNOACTIVATE);

    HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, 2 /* 高精度 */, TIMER_ALL_ACCESS), waits[2] = {quitEvent, timer};
    if (!timer) waits[1] = timer = CreateWaitableTimerW(nullptr, FALSE, nullptr);
    POINT p; GetCursorPos(&p); curX = prevX = float(p.x); curY = prevY = float(p.y);
    LARGE_INTEGER due; due.QuadPart = -1; SetWaitableTimer(timer, &due, 0, 0, 0, FALSE);
    while (!quitting) {
        DWORD r = MsgWaitForMultipleObjectsEx(2, waits, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        if (r == WAIT_OBJECT_0) break;
        MSG m; while (PeekMessageW(&m, 0, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); }
        if (r != WAIT_OBJECT_0 + 1) continue;
        due.QuadPart = -10000LL * frame(); SetWaitableTimer(timer, &due, 0, 0, 0, FALSE);
    }
    saveScene(); Shell_NotifyIconW(NIM_DELETE, &nid); return 0;
}
