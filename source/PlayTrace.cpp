#include "session.h"
#include <windowsx.h>
#include <psapi.h>
#include <cwchar>
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "pdh.lib")
#pragma comment(lib, "uuid.lib")
constexpr int W = 590, H = 464;
enum Control { START = 101, RATE, OPEN, FOLDER, HIDE, SHOW, EXITAPP, MARK };
// Numeric IDs for dialog controls, tray events and keyboard commands.
constexpr UINT TRAY = WM_APP + 1;
constexpr COLORREF bg = RGB(11, 16, 23), panel = RGB(19, 29, 41), light = RGB(242, 246, 252),
                   dim = RGB(164, 182, 204), teal = RGB(100, 227, 193), violet = RGB(181, 157, 255),
                   lineColor = RGB(40, 55, 73), gold = RGB(255, 197, 112);
Session run;
HWND wnd, buttons[5]{};
HFONT fonts[5]{};
NOTIFYICONDATAW ni{};
bool tray = false, hot = false, test = false, quitting = false;
unsigned period = 2, taskbar, testSamples = 10;
int dpi = 96;
int px(int n) {
    return MulDiv(n, dpi, 96);
}
wstring num(double n, const wchar_t* suffix = L"", int digits = 0) {
    if (n < 0)
        return L"\u2014";
    wchar_t b[64];
    swprintf_s(b, L"%.*f%s", digits, n, suffix);
    return b;
}
wstring uptime() {
    unsigned s = unsigned(run.last.sec);
    wchar_t a[64];
    swprintf_s(a, L"%02u:%02u:%02u", s / 3600, s / 60 % 60, s % 60);
    return a;
}
void box(HDC dc, RECT rc, COLORREF color, int rad = 0) {
    auto b = CreateSolidBrush(color);
    auto ob = SelectObject(dc, b);
    auto op = SelectObject(dc, GetStockObject(NULL_PEN));
    if (rad)
        RoundRect(dc, rc.left, rc.top, rc.right + 1, rc.bottom + 1, rad, rad);
    else
        FillRect(dc, &rc, b);
    SelectObject(dc, op);
    SelectObject(dc, ob);
    DeleteObject(b);
}
void label(HDC dc, int x, int y, int w, int ht, const wstring& text, int font = 0, COLORREF color = dim,
           UINT align = DT_LEFT) {
    RECT rc{px(x), px(y), px(x + w), px(y + ht)};
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color);
    auto old = SelectObject(dc, fonts[font]);
    DrawTextW(dc, text.c_str(), -1, &rc,
              DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS | align);
    SelectObject(dc, old);
}
void stroke(HDC dc, COLORREF c, int x, int y, int endx, int endy, int weight = 1) {
    auto pen = CreatePen(PS_SOLID, px(weight), c);
    auto old = SelectObject(dc, pen);
    MoveToEx(dc, px(x), px(y), nullptr);
    LineTo(dc, px(endx), px(endy));
    SelectObject(dc, old);
    DeleteObject(pen);
}
void graph(HDC dc, bool gpu) {
    COLORREF color = gpu ? violet : teal;
    auto pen = CreatePen(PS_SOLID, px(2), color);
    auto old = SelectObject(dc, pen);
    bool have = false;
    unsigned first = run.count > HISTORY ? run.count - HISTORY : 0;
    for (unsigned i = first; i < run.count; i++) {
        auto& r = run.history[i % HISTORY];
        double n = gpu ? r.gpu : r.cpu;
        if (n < 0) {
            have = false;
            continue;
        }
        int x = px(64 + MulDiv(i - first, 468, HISTORY - 1)), y = px(299) - (int)round(px(90) * n / 100);
        if (have)
            LineTo(dc, x, y);
        else {
            MoveToEx(dc, x, y, nullptr);
            LineTo(dc, x + px(2), y);
        }
        have = true;
    }
    SelectObject(dc, old);
    DeleteObject(pen);
}
void draw(HDC dc) {
    RECT r{0, 0, px(W), px(H)};
    box(dc, r, bg);
    auto& p = run.last;
    label(dc, 24, 12, 182, 38, L"PlayTrace", 3, light);
    bool active = run.log != nullptr;
    label(dc, 218, 18, 348, 28,
          (active      ? L"●   Recording     "
           : run.count ? L"Session ended     "
                       : L"Ready     ") +
              uptime(),
          1, active ? teal : dim, DT_RIGHT);
    for (int i = 0; i < 2; i++) {
        int x = 24 + i * 277;
        COLORREF col = i ? violet : teal;
        box(dc, {px(x), px(62), px(x + 265), px(165)}, panel, px(18));
        label(dc, x + 16, 72, 112, 21, i ? L"GPU" : L"CPU", 1, col);
        if (!run.count) {
            label(dc, x + 14, 92, 231, 34, active ? L"Measuring…" : L"Awaiting session", 3, light);
            label(dc, x + 16, 132, 236, 22,
                  i ? L"Load, clock, power and VRAM" : L"Load, clock and busiest thread", 0);
            continue;
        }
        label(dc, x + 100, 72, 149, 21, i ? num(p.gt, L" °C") : num(p.ct, L" °C", 1), 1, light,
              DT_RIGHT);
        label(dc, x + 14, 91, 120, 42, num(i ? p.gpu : p.cpu, L"%"), 2, light);
        label(dc, x + 118, 97, 131, 36, num(i ? p.clk : p.mhz, L" MHz"), 1, light, DT_RIGHT);
        label(dc, x + 16, 132, 236, 22,
              i ? num(p.watts, L" W", 1) + L"    /    " + num(p.vram, L" MiB VRAM")
                : L"Busiest thread   " + num(p.busy, L"%"),
              0);
    }
    label(dc, 24, 172, 215, 28, L"Utilization", 1, light);
    label(dc, 233, 172, 331, 28, L"Last 120 samples    /    " + num(period) + L" s interval", 0, dim,
          DT_RIGHT);
    for (int i = 0; i < 3; i++) {
        label(dc, 24, 199 + i * 45, 38, 20, num(100 - i * 50), 4);
        stroke(dc, lineColor, 64, 209 + i * 45, 542, 209 + i * 45);
    }
    auto first = run.count > HISTORY ? run.count - HISTORY : 0;
    for (unsigned i = first; i < run.count; i++)
        if (run.history[i % HISTORY].mark >= 0) {
            int x = 64 + MulDiv(i - first, 468, HISTORY - 1);
            stroke(dc, gold, x, 209, x, 299);
        }
    graph(dc, false);
    graph(dc, true);
    if (!run.count)
        label(dc, 67, 218, 470, 20,
              active ? L"Waiting for the first reading…" : L"CPU and GPU load will appear here", 0, dim,
              DT_CENTER);
    label(dc, 24, 313, 157, 24, L"Markers   " + num(run.marks), 1, gold);
    label(dc, 180, 313, 267, 24, L"Busy at ≤310 MHz   " + num(run.low), 1, run.low ? gold : light);
    label(dc, 448, 313, 118, 24,
          p.ac < 0 ? L""
          : p.ac   ? L"Plugged in"
                   : L"Battery",
          0, p.ac == 0 ? gold : dim, DT_RIGHT);
    wstring hint;
    if (active)
        hint = hot ? L"Ctrl + Shift + F8 marks a stutter. Minimize to record in the tray."
                   : L"Marker shortcut in use. Right-click the tray icon to add a marker.";
    else if (run.failed)
        hint = L"Write failed. Check the CSV and available disk space.";
    else if (run.count)
        hint = run.ready ? L"Session saved. Open the report to review your timeline and markers."
                         : L"CSV saved. Could not create the report.";
    else
        hint = L"Start a session, then minimize to the system tray before playing.";
    label(dc, 24, 341, 543, 24, hint, 0, run.failed ? gold : light);
    wstring note = L"Optional CPU temperature requires GPU-Z with sensor refresh enabled.";
    if (active && run.count && p.gpu < 0 && p.clk < 0)
        note = L"NVIDIA readings unavailable. Check the driver and restart the session.";
    else if (p.ct >= 0)
        note = L"CPU temperature from GPU-Z. CPU frequency is an estimate.";
    label(dc, 24, 364, 545, 22, note, 4, dim);
}
void paint() {
    PAINTSTRUCT ps{};
    auto dc = BeginPaint(wnd, &ps);
    auto mem = CreateCompatibleDC(dc);
    auto bitmap = CreateCompatibleBitmap(dc, px(W), px(H));
    auto old = SelectObject(mem, bitmap);
    draw(mem);
    BitBlt(dc, 0, 0, px(W), px(H), mem, 0, 0, SRCCOPY);
    SelectObject(mem, old);
    DeleteObject(bitmap);
    DeleteDC(mem);
    EndPaint(wnd, &ps);
}
void syncButtons() {
    SetWindowTextW(buttons[0], run.log ? L"Stop && save" : L"Start session");
    SetWindowTextW(buttons[1], (num(period) + L" sec").c_str());
    EnableWindow(buttons[1], !run.log);
    EnableWindow(buttons[2], run.ready);
    for (auto b : buttons)
        InvalidateRect(b, nullptr, TRUE);
    InvalidateRect(wnd, nullptr, FALSE);
}
void layout() {
    int sizes[] = {14, 15, 33, 25, 13};
    for (int i = 0; i < 5; i++) {
        if (fonts[i])
            DeleteObject(fonts[i]);
        fonts[i] = CreateFontW(-px(sizes[i]), 0, 0, 0, (i == 0 || i == 4) ? 400 : 600, FALSE, FALSE,
                               FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                               CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    }
    int left[] = {24, 173, 255, 364, 478}, width[] = {140, 73, 100, 105, 88};
    for (int i = 0; i < 5; i++)
        MoveWindow(buttons[i], px(left[i]), px(403), px(width[i]), px(40), TRUE);
    syncButtons();
}
void drawButton(DRAWITEMSTRUCT* d) {
    wchar_t name[64];
    GetWindowTextW(d->hwndItem, name, 64);
    bool main = d->CtlID == START, dis = d->itemState & ODS_DISABLED;
    auto dc = d->hDC;
    auto rc = d->rcItem;
    box(dc, rc, bg);
    box(dc, rc,
        d->itemState & ODS_SELECTED ? dim
        : main                      ? (run.log ? gold : teal)
        : dis                       ? panel
                                    : lineColor,
        px(14));
    auto f = SelectObject(dc, fonts[1]);
    SetTextColor(dc, main ? bg : dis ? RGB(118, 136, 157) : light);
    SetBkMode(dc, TRANSPARENT);
    DrawTextW(dc, name, -1, &rc, DT_SINGLELINE | DT_CENTER | DT_VCENTER);
    if (d->itemState & ODS_FOCUS) {
        InflateRect(&rc, -4, -4);
        DrawFocusRect(dc, &rc);
    }
    SelectObject(dc, f);
}
void tip(bool add = false) {
    if (test)
        return;
    wstring txt = L"PlayTrace";
    if (run.log) {
        auto& p = run.last;
        txt += L"  " + uptime() + L"\nCPU  " + num(p.cpu, L"%") + L"    GPU  " + num(p.gpu, L"%") +
               L"   " + num(p.gt, L" °C") + L"\n" + num(p.clk, L" MHz") + L"     Markers  " +
               num(run.marks);
    } else
        txt += L"  •  " + wstring(run.failed ? L"Write error" : run.count ? L"Saved" : L"Ready");
    wcsncpy_s(ni.szTip, txt.c_str(), _TRUNCATE);
    tray = Shell_NotifyIconW(add ? NIM_ADD : NIM_MODIFY, &ni) != FALSE;
    if (!tray && !add)
        tip(true);
    if (!tray && !IsWindowVisible(wnd))
        ShowWindow(wnd, SW_RESTORE);
}
void restore() {
    ShowWindow(wnd, SW_RESTORE);
    SetForegroundWindow(wnd);
}
void hide() {
    if (test)
        return;
    if (!tray)
        tip(true);
    if (tray)
        ShowWindow(wnd, SW_HIDE);
    else
        ShowWindow(wnd, SW_RESTORE);
}
void error(const wchar_t* msg) {
    if (!test) {
        restore();
        MessageBoxW(wnd, msg, L"PlayTrace", MB_ICONWARNING);
    }
}
void finish() {
    if (!run.log)
        return;
    KillTimer(wnd, 1);
    if (hot)
        UnregisterHotKey(wnd, 1);
    hot = false;
    run.end();
    syncButtons();
    tip();
    if (run.failed && !quitting)
        error(L"Recording stopped because the CSV could not be written. Check your free disk space.");
}
void start() {
    if (!run.begin(test)) {
        error(L"Cannot create the session file. Check the permissions and disk space in Local AppData.");
        return;
    }
    if (!test)
        hot = RegisterHotKey(wnd, 1, MOD_CONTROL | MOD_SHIFT | MOD_NOREPEAT, VK_F8) != FALSE;
    if (!SetTimer(wnd, 1, period * 1000, nullptr)) {
        finish();
        error(L"Could not start the sample timer.");
        return;
    }
    syncButtons();
    tip();
}
void menu() {
    HMENU m = CreatePopupMenu();
    AppendMenuW(m, MF_STRING, SHOW, L"Show PlayTrace");
    AppendMenuW(m, MF_STRING, START, run.log ? L"Stop and save" : L"Start session");
    if (run.log)
        AppendMenuW(m, MF_STRING, MARK, L"Mark stutter");
    if (run.ready)
        AppendMenuW(m, MF_STRING, OPEN, L"Open report");
    AppendMenuW(m, MF_STRING, FOLDER, L"Open sessions folder");
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING, EXITAPP, run.log ? L"Save and exit" : L"Exit");
    POINT pt;
    GetCursorPos(&pt);
    SetForegroundWindow(wnd);
    int choice =
        TrackPopupMenu(m, TPM_RIGHTBUTTON | TPM_RETURNCMD | TPM_NONOTIFY, pt.x, pt.y, 0, wnd, nullptr);
    DestroyMenu(m);
    PostMessageW(wnd, WM_NULL, 0, 0);
    if (choice)
        PostMessageW(wnd, WM_COMMAND, choice, 0);
}
void openPath(const wstring& path) {
    if ((INT_PTR)ShellExecuteW(wnd, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL) <= 32)
        error(L"Windows could not open this path. Check your default browser or folder settings.");
}
RECT frame() {
    RECT rc{0, 0, px(W), px(H)};
    AdjustWindowRectExForDpi(&rc, WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, FALSE, 0, dpi);
    return rc;
}
LRESULT CALLBACK events(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == taskbar && taskbar) {
        tip(true);
        return 0;
    }
    switch (msg) {
    case WM_CREATE: {
        wnd = h;
        dpi = GetDpiForWindow(h);
        const wchar_t* names[] = {L"Start session", L"2 sec", L"Report", L"Folder", L"Tray"};
        for (int i = 0; i < 5; i++)
            buttons[i] =
                CreateWindowW(L"BUTTON", names[i], WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW, 0,
                              0, 0, 0, h, (HMENU)(INT_PTR)(START + i), nullptr, nullptr);
        ni.cbSize = sizeof(ni);
        ni.hWnd = h;
        ni.uID = 1;
        ni.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
        ni.uCallbackMessage = TRAY;
        ni.hIcon = (HICON)GetClassLongPtrW(h, GCLP_HICON);
        layout();
        tip(true);
        return 0;
    }
    case WM_DPICHANGED: {
        dpi = HIWORD(wp);
        auto r = (RECT*)lp;
        auto s = frame();
        SetWindowPos(h, nullptr, r->left, r->top, s.right - s.left, s.bottom - s.top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        layout();
        return 0;
    }
    case WM_PAINT:
        paint();
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_DRAWITEM:
        drawButton((DRAWITEMSTRUCT*)lp);
        return TRUE;
    case WM_SYSCOMMAND:
        if ((wp & 0xfff0) == SC_MINIMIZE) {
            hide();
            return 0;
        }
        break;
    case TRAY:
        if (lp == WM_LBUTTONUP)
            restore();
        else if (lp == WM_RBUTTONUP)
            menu();
        return 0;
    case WM_HOTKEY:
        if (wp == 1) {
            run.mark();
            tip();
        }
        return 0;
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case START:
            if (run.log)
                finish();
            else
                start();
            break;
        case RATE:
            if (!run.log) {
                period = period == 2 ? 5 : period == 5 ? 1 : 2;
                syncButtons();
            }
            break;
        case OPEN:
            if (run.ready)
                openPath(run.report);
            break;
        case FOLDER:
            if (run.setup(test))
                openPath(run.folder);
            else
                error(L"Could not open the sessions folder.");
            break;
        case HIDE:
            hide();
            break;
        case SHOW:
            restore();
            break;
        case EXITAPP:
            SendMessageW(h, WM_CLOSE, 0, 0);
            break;
        case MARK:
            run.mark();
            tip();
            break;
        }
        return 0;
    case WM_TIMER:
        if (wp == 1 && run.log) {
            if (!run.sample()) {
                finish();
                if (test)
                    DestroyWindow(h);
                return 0;
            }
            if (IsWindowVisible(h))
                InvalidateRect(h, nullptr, FALSE);
            if (run.count == 1 || (run.count % std::max(1u, 5 / period)) == 0)
                tip();
            if (test && run.count == 2)
                run.mark();
            if (test && run.count == testSamples) {
                finish();
                DestroyWindow(h);
            }
        }
        return 0;
    case WM_ENDSESSION:
        if (wp) {
            quitting = true;
            finish();
        }
        return 0;
    case WM_CLOSE:
        quitting = true;
        finish();
        DestroyWindow(h);
        return 0;
    case WM_DESTROY:
        if (tray)
            Shell_NotifyIconW(NIM_DELETE, &ni);
        for (auto f : fonts)
            if (f)
                DeleteObject(f);
        PostQuitMessage(test && (!run.ready || run.marks != 1 || run.count != testSamples) ? 2 : 0);
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}
int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, LPWSTR args, int) {
    test = !wcscmp(args, L"--smoke") || !wcscmp(args, L"--benchmark");
    if (!wcscmp(args, L"--benchmark"))
        testSamples = 30;
    if (!test) {
        auto previous = FindWindowW(L"PlayTraceWin_1", L"PlayTrace");
        if (previous) {
            ShowWindow(previous, SW_RESTORE);
            SetForegroundWindow(previous);
            return 0;
        }
    }
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    SetPriorityClass(GetCurrentProcess(), BELOW_NORMAL_PRIORITY_CLASS);
    dpi = GetDpiForSystem();
    taskbar = RegisterWindowMessageW(L"TaskbarCreated");
    WNDCLASSW wc{};
    wc.lpfnWndProc = events;
    wc.hInstance = instance;
    wc.lpszClassName = test ? L"PlayTraceSmoke_1" : L"PlayTraceWin_1";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(1));
    if (!wc.hIcon)
        wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    if (!RegisterClassW(&wc))
        return 1;
    auto rc = frame();
    wnd = CreateWindowW(wc.lpszClassName, L"PlayTrace", WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
                        CW_USEDEFAULT, CW_USEDEFAULT, rc.right - rc.left, rc.bottom - rc.top, nullptr,
                        nullptr, instance, nullptr);
    if (!wnd)
        return 1;
    if (test) {
        start();
        if (!run.log)
            return 3;
    } else {
        ShowWindow(wnd, SW_SHOWNORMAL);
        UpdateWindow(wnd);
        SetFocus(buttons[0]);
    }
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_RETURN && GetParent(msg.hwnd) == wnd) {
            SendMessageW(msg.hwnd, BM_CLICK, 0, 0);
            continue;
        }
        if (!IsDialogMessageW(wnd, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    return (int)msg.wParam;
}
