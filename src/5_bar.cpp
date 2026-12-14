// ───────────────────────────── Platz in der Taskleiste ─────────────────────────────

struct BarInfo {  // freie Bereiche, relativ zum linken Rand der Taskleiste
    bool ok = false;
    HWND bar = nullptr;
    int leftEnd = 0, appsL = 0, appsR = 0, rightEnd = 0, trayL = 0;
};
static std::mutex g_barMx;
static BarInfo g_bar;

static HWND FindBar(int monitor) {
    HWND main = FindWindowW(L"Shell_TrayWnd", nullptr);
    for (HWND h = nullptr; monitor > 1 && (h = FindWindowExW(nullptr, h, L"Shell_SecondaryTrayWnd", nullptr));)
        if (--monitor == 1) return h;
    return main;
}

// Fragt über UI Automation ab, wo Symbole, Media Player und Infobereich liegen.
static BarInfo Measure(IUIAutomation* ui, HWND bar) {
    BarInfo b;
    b.bar = bar;
    RECT rc;
    if (!bar || !GetWindowRect(bar, &rc)) return b;
    int W0 = rc.right - rc.left;
    b.appsL = b.appsR = b.trayL = W0;
    if (HWND tray = FindWindowExW(bar, nullptr, L"TrayNotifyWnd", nullptr)) {
        RECT t;
        if (GetWindowRect(tray, &t) && t.right > t.left) b.trayL = t.left - rc.left;
    }
    if (!ui) return b;
    IUIAutomationElement* root = nullptr;
    IUIAutomationCondition* cond = nullptr;
    IUIAutomationCacheRequest* cr = nullptr;
    IUIAutomationElementArray* arr = nullptr;
    VARIANT v;
    v.vt = VT_I4;
    v.lVal = UIA_ButtonControlTypeId;
    struct E { int l, r; wstring id, cls; };
    vector<E> es;
    if (SUCCEEDED(ui->ElementFromHandle(bar, &root)) && root && SUCCEEDED(ui->CreatePropertyCondition(UIA_ControlTypePropertyId, v, &cond)) &&
        SUCCEEDED(ui->CreateCacheRequest(&cr))) {
        cr->AddProperty(UIA_BoundingRectanglePropertyId);
        cr->AddProperty(UIA_AutomationIdPropertyId);
        cr->AddProperty(UIA_ClassNamePropertyId);
        if (SUCCEEDED(root->FindAllBuildCache(TreeScope_Descendants, cond, cr, &arr)) && arr) {
            int n = 0;
            arr->get_Length(&n);
            for (int i = 0; i < n; i++) {
                IUIAutomationElement* e = nullptr;
                if (FAILED(arr->GetElement(i, &e)) || !e) continue;
                RECT r{};
                BSTR id = nullptr, cls = nullptr;
                e->get_CachedBoundingRectangle(&r);
                e->get_CachedAutomationId(&id);
                e->get_CachedClassName(&cls);
                if (r.right > r.left) es.push_back({(int)(r.left - rc.left), (int)(r.right - rc.left), id ? id : L"", cls ? cls : L""});
                SysFreeString(id);
                SysFreeString(cls);
                e->Release();
            }
        }
    }
    if (arr) arr->Release();
    if (cr) cr->Release();
    if (cond) cond->Release();
    if (root) root->Release();
    if (es.empty()) return b;
    auto isApp = [](const E& e) {
        return e.id == L"StartButton" || e.id == L"SearchButton" || e.id == L"TaskViewButton" || e.cls.rfind(L"Taskbar.TaskListButton", 0) == 0;
    };
    auto isTray = [](const E& e) { return e.cls.rfind(L"SystemTray.", 0) == 0; };
    int l = W0, r = 0;
    for (auto& e : es) {
        if (isApp(e)) l = min(l, e.l), r = max(r, e.r);
        if (isTray(e)) b.trayL = min(b.trayL, e.l);
    }
    if (r == 0) return b;
    b.appsL = l;
    b.appsR = r;
    b.rightEnd = r;
    for (auto& e : es) {
        if (isApp(e) || isTray(e)) continue;
        if (e.l < l) b.leftEnd = max(b.leftEnd, min(e.r, l));
        else if (e.l >= r && e.l < b.trayL) b.rightEnd = max(b.rightEnd, min(e.r, b.trayL));
    }
    b.ok = true;
    return b;
}
static void BarThread() {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    static const CLSID clsid = {0xff48dba4, 0x60ef, 0x4201, {0xaa, 0x87, 0x54, 0x10, 0x3e, 0xef, 0x59, 0x4e}};
    static const IID iid = {0x30cbe57d, 0xd9d0, 0x452a, {0xab, 0x13, 0x7a, 0xc5, 0xac, 0x48, 0x25, 0xee}};
    IUIAutomation* ui = nullptr;
    CoCreateInstance(clsid, nullptr, CLSCTX_INPROC_SERVER, iid, (void**)&ui);
    while (!g_stop) {
        HWND bar = FindBar(I(L"monitor"));
        BarInfo b = Measure(ui, bar);
        {
            std::lock_guard<std::mutex> l(g_barMx);
            // Ein einzelner Fehlversuch soll das Feld nicht springen lassen.
            if (b.ok || g_bar.bar != bar) g_bar = b;
        }
        for (int i = 0; i < 10 && !g_stop; i++) Sleep(100);
    }
    if (ui) ui->Release();
    CoUninitialize();
}

static HWND g_wnd, g_card;

static void Present(HWND h, int x, int y, int w, int ht, const u32* px) {
    HDC dc = CreateCompatibleDC(nullptr);
    BITMAPINFO bi{};
    bi.bmiHeader = {sizeof(BITMAPINFOHEADER), w, -ht, 1, 32, BI_RGB, 0, 0, 0, 0, 0};
    void* bits = nullptr;
    HBITMAP bm = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (bm) {
        memcpy(bits, px, (size_t)(w * ht) * 4);
        HGDIOBJ old = SelectObject(dc, bm);
        POINT d{x, y}, s{0, 0};
        SIZE z{w, ht};
        BLENDFUNCTION bf{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
        UpdateLayeredWindow(h, nullptr, &d, &z, dc, &s, 0, &bf, ULW_ALPHA);
        SelectObject(dc, old);
        DeleteObject(bm);
    }
    DeleteDC(dc);
}

static bool FullscreenOn(HMONITOR mon) {
    HWND fg = GetForegroundWindow();
    if (!fg || fg == g_wnd || MonitorFromWindow(fg, MONITOR_DEFAULTTONULL) != mon) return false;
    WCHAR c[64] = L"";
    GetClassNameW(fg, c, 64);
    for (PCWSTR n : {L"Progman", L"WorkerW", L"Shell_TrayWnd", L"Shell_SecondaryTrayWnd", L"XamlExplorerHostIslandWindow", L"Windows.UI.Core.CoreWindow"})
        if (!wcscmp(c, n)) return false;
    MONITORINFO mi{sizeof mi};
    RECT r;
    if (!GetMonitorInfoW(mon, &mi) || !GetWindowRect(fg, &r)) return false;
    // Maximierte Fenster mit Titelleiste ragen bei automatisch ausgeblendeter Leiste auch über alles.
    if ((GetWindowLongW(fg, GWL_STYLE) & WS_CAPTION) == WS_CAPTION && IsZoomed(fg)) return false;
    return r.left <= mi.rcMonitor.left && r.top <= mi.rcMonitor.top && r.right >= mi.rcMonitor.right && r.bottom >= mi.rcMonitor.bottom;
}
static void RaiseOne(HWND wnd) {  // über der Taskleiste bleiben, ohne unnötig umzusortieren
    HWND bar = FindBar(I(L"monitor"));
    for (HWND h = GetTopWindow(nullptr); h; h = GetWindow(h, GW_HWNDNEXT)) {
        if (h == wnd) return;
        if (h == bar) break;
    }
    SetWindowPos(wnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
}
static void Raise() {
    if (g_wnd && IsWindowVisible(g_wnd)) RaiseOne(g_wnd);
}

