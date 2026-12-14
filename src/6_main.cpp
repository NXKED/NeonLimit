// ───────────────────────────── Fenster und Bedienung ─────────────────────────────

static bool g_drag = false, g_hover = false, g_menu = false;
static int g_dragX = 0, g_dragOff = 0, g_frame = 0;
static double g_curX = -1;
static ull g_iniMs = 0, g_last = 0;

static void HideCard() { g_hover = false; if (g_card && IsWindowVisible(g_card)) ShowWindow(g_card, SW_HIDE); }

static void Frame(double dt) {
    static vector<u32> buf, shown;
    static RECT at;
    HWND bar = FindBar(I(L"monitor"));
    RECT rc;
    BarInfo b;
    { std::lock_guard<std::mutex> l(g_barMx); b = g_bar; }
    if (!bar || b.bar != bar || !IsWindowVisible(bar) || !GetWindowRect(bar, &rc) ||
        (I(L"hideFullscreen") && FullscreenOn(MonitorFromWindow(bar, MONITOR_DEFAULTTONEAREST)))) {
        HideCard();
        if (IsWindowVisible(g_wnd)) ShowWindow(g_wnd, SW_HIDE);
        return;
    }
    int dpi = (int)GetDpiForWindow(bar), barW = rc.right - rc.left, barH = rc.bottom - rc.top;
    auto px = [&](int v) { return MulDiv(v, dpi, 96); };
    wstring anchor = S(L"anchor");
    int sp = px(I(L"spacing")), L = b.leftEnd + sp, R = b.appsL - sp, L2 = b.rightEnd + sp, R2 = b.trayL - sp, off = g_drag ? g_dragOff : px(I(L"offsetX"));
    bool fromRight = anchor == L"before_tray" || anchor == L"before_start";
    if (anchor == L"left_edge") L = sp;
    if (anchor == L"after_apps" || anchor == L"before_tray") { L = L2; R = R2; }
    else if (b.ok && R - L < px(30)) { L = L2; R = R2; fromRight = false; }
    int h = max(16, barH - 2 * px(I(L"margin")));
    const Design* d = &CurrentDesign();
    auto width = [&] { return max(1, MulDiv(d->w, h, d->h)); };
    if (I(L"autoShrink") && width() > R - L) d = &kDesigns[0];
    int w = width();
    Fb f;
    Paint(f, *d, MakeView(GetUsage(), g_frame));
    buf.resize((size_t)(w * h));
    Scale(f, buf.data(), w, h, px(I(L"corner")));
    int tx = max(0, min((fromRight ? R - w : L) + off, barW - w));
    // Sanft nachrücken, wenn Nachbarn ihre Breite ändern.
    if (g_curX < 0 || g_drag || fabs(g_curX - tx) < 1) g_curX = tx;
    else g_curX += (tx - g_curX) * min(1.0, dt * 9);
    int x = rc.left + (int)lround(g_curX), y = rc.top + (barH - h) / 2 + px(I(L"offsetY"));
    RECT now{x, y, x + w, y + h};
    if (!EqualRect(&now, &at) || buf != shown) { Present(g_wnd, x, y, w, h, buf.data()); at = now; shown = buf; }  // nur bei Änderung
    if (!IsWindowVisible(g_wnd)) ShowWindow(g_wnd, SW_SHOWNOACTIVATE);
    Raise();
}

// ── Infokarte ──

static wstring Ago(ull ms) {
    ull s = (EpochMs() - min(EpochMs(), ms)) / 1000;
    if (s < 60) return std::to_wstring(s) + L" s";
    if (s < 3600) return std::to_wstring(s / 60) + L" min";
    return std::to_wstring(s / 3600) + L" h " + std::to_wstring(s / 60 % 60) + L" min";
}
static void DrawCard(const Usage& u, double k, vector<u32>& px, int& w, int& h) {
    auto d = [&](double v) { return (int)lround(v * k); };
    w = d(310);
    h = d(154);
    px.assign((size_t)(w * h), 0);
    using namespace Gdiplus;
    Bitmap bmp(w, h, w * 4, PixelFormat32bppPARGB, (BYTE*)px.data());
    Graphics g(&bmp);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    GraphicsPath p;
    REAL r = (REAL)d(16), W1 = (REAL)w - 1, H1 = (REAL)h - 1;
    p.AddArc(0.f, 0.f, r, r, 180, 90); p.AddArc(W1 - r, 0.f, r, r, 270, 90);
    p.AddArc(W1 - r, H1 - r, r, r, 0, 90); p.AddArc(0.f, H1 - r, r, r, 90, 90); p.CloseFigure();
    u32 neon = OwnColor(0);
    SolidBrush bg(Color(250, 14, 12, 32)), scan(Color(16, 140, 160, 255)), line(Color((ARGB)Alpha(neon, 110)));
    Pen pen(Color((ARGB)neon), (REAL)(1.5 * k)), soft(Color((ARGB)Alpha(neon, 60)), (REAL)(4 * k));
    g.FillPath(&bg, &p);
    for (int sy = d(6); sy < h - d(6); sy += max(2, d(3))) g.FillRectangle(&scan, d(3), sy, w - d(6), max(1, d(1)));
    g.DrawPath(&soft, &p);
    g.DrawPath(&pen, &p);
    g.FillRectangle(&line, d(12), d(28), w - d(24), max(1, d(1)));
    Font bold(L"Segoe UI", (REAL)(12.5 * k), FontStyleBold, UnitPixel), norm(L"Segoe UI", (REAL)(12 * k), FontStyleRegular, UnitPixel);
    StringFormat sf(StringFormatFlagsNoWrap);
    sf.SetTrimming(StringTrimmingEllipsisCharacter);
    auto text = [&](const wstring& s, Font& f, u32 c, int x, int y, int tw) {
        SolidBrush b((Color((ARGB)c)));
        g.DrawString(s.c_str(), -1, &f, RectF((REAL)d(x), (REAL)d(y), (REAL)d(tw), (REAL)d(18)), &sf, &b);
    };
    text(T(L"Claude-Nutzungslimits", L"Claude usage limits"), bold, Mix(neon, 0xFFFFFFFF, 0.35), 12, 8, 286);
    bool stale = UsageStale(u);
    int y = 36;
    for (int i = 0; i < 2; i++, y += 46) {
        const Limit& l = i ? u.week : u.five;
        bool known = LimitKnown(l);
        u32 c = LimitColor(l, stale, i);
        text(i ? T(L"7 Tage", L"7 days") : T(L"5 Stunden", L"5 hours"), bold, 0xFFF2F4FA, 12, y - 1, 90);
        text(known ? std::to_wstring((int)lround(l.pct)) + T(L" % verbraucht", L"% used") : T(L"noch unbekannt", L"not known yet"), norm, known ? c : 0xFF868C9E, 100, y - 1, 200);
        SolidBrush b1(Color(255, 42, 40, 80)), b2((Color((ARGB)c)));
        int fill = known ? Part(35, l.pct) : 0;
        for (int q = 0; q < 35; q++) g.FillRectangle(q < fill ? &b2 : &b1, d(13 + q * 8), d(y + 17), d(6), d(6));
        if (!known || !l.resetMs) continue;
        ULARGE_INTEGER v;
        v.QuadPart = l.resetMs * 10000 + 116444736000000000ull + 300000000ull;  // auf die Minute gerundet
        FILETIME ft{v.LowPart, v.HighPart}, lf;
        SYSTEMTIME st;
        WCHAR tb[40] = L"", db[40] = L"";
        FileTimeToLocalFileTime(&ft, &lf);
        FileTimeToSystemTime(&lf, &st);
        GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT, TIME_NOSECONDS, &st, nullptr, tb, 40);
        if (l.resetMs > EpochMs() + 20 * 3600000ull) GetDateFormatEx(g_english ? L"en-US" : L"de-DE", 0, &st, g_english ? L"ddd, MMM d, " : L"ddd, d. MMM, ", db, 40, nullptr);
        text(T(L"Reset in ", L"Resets in ") + LimitLeft(l, false) + L" (" + db + tb + L")", norm, 0xFFB8BCC8, 12, y + 25, 286);
    }
    text(g_busy ? T(L"Wird aktualisiert…", L"Updating…") : g_noClaude ? T(L"Claude Code nicht gefunden, siehe claudePath.", L"Claude Code not found, see claudePath.")
         : !u.atMs ? T(L"Noch keine Werte. Klick aktualisiert.", L"No values yet. Click to refresh.")
         : T(L"Stand: vor ", L"Updated ") + Ago(u.atMs) + T(L" · Klick aktualisiert", L" ago · click to refresh"), norm, stale || g_noClaude ? 0xFFFFB84D : 0xFF868C9E, 12, y, 286);
}
static void ShowCard() {
    if (!I(L"infoCard") || g_menu || g_drag) return;
    g_hover = true;
    RECT wr;
    GetWindowRect(g_wnd, &wr);
    double k = GetDpiForWindow(g_wnd) / 96.0;
    vector<u32> px;
    int w, h;
    DrawCard(GetUsage(), k, px, w, h);
    MONITORINFO mi{sizeof mi};
    GetMonitorInfoW(MonitorFromWindow(g_wnd, MONITOR_DEFAULTTONEAREST), &mi);
    int gap = (int)lround(8 * k), x = max((int)mi.rcMonitor.left + gap, min((int)(wr.left + wr.right - w) / 2, (int)mi.rcMonitor.right - w - gap)), y = wr.top - h - gap;
    if (y < mi.rcMonitor.top) y = wr.bottom + gap;
    Present(g_card, x, y, w, h, px.data());
    SetWindowPos(g_card, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

// ── Menü ──

static const struct { u32 c; PCWSTR de, en; } kColors[] = {
    {0x22E6FF, L"Cyan", L"Cyan"}, {0xA46BFF, L"Violett", L"Violet"}, {0xFF3FA4, L"Pink", L"Pink"}, {0xFF4A5E, L"Rot", L"Red"}, {0xFF7A2F, L"Orange", L"Orange"},
    {0xFFD23F, L"Gelb", L"Yellow"}, {0x53FF9A, L"Grün", L"Green"}, {0x4D8DFF, L"Blau", L"Blue"}, {0xFFFFFF, L"Weiß", L"White"}};
static wstring Hex(u32 c) { WCHAR b[8]; wsprintfW(b, L"%06X", c & 0xFFFFFF); return b; }

static HBITMAP Swatch(u32 c, int s) {  // farbiges Kästchen fürs Menü
    BITMAPINFO bi{};
    bi.bmiHeader = {sizeof(BITMAPINFOHEADER), s, -s, 1, 32, BI_RGB, 0, 0, 0, 0, 0};
    void* bits = nullptr;
    HBITMAP bm = CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (bm) for (int i = 0; i < s * s; i++) ((u32*)bits)[i] = 0xFF000000 | c;
    return bm;
}
static void PickColor(int i) {
    static COLORREF own[16];
    u32 c = OwnColor(i);
    CHOOSECOLORW cc{sizeof cc};
    cc.hwndOwner = g_wnd;
    cc.rgbResult = RGB(c >> 16 & 255, c >> 8 & 255, c & 255);
    cc.lpCustColors = own;
    cc.Flags = CC_RGBINIT | CC_FULLOPEN;
    if (ChooseColorW(&cc)) SetSetting(i ? L"color7d" : L"color5h", Hex((u32)GetRValue(cc.rgbResult) << 16 | (u32)GetGValue(cc.rgbResult) << 8 | GetBValue(cc.rgbResult)));
}
static void Menu() {
    if (g_menu) return;
    HideCard();
    g_menu = true;
    HMENU m = CreatePopupMenu(), ds = CreatePopupMenu(), col[2] = {CreatePopupMenu(), CreatePopupMenu()}, an = CreatePopupMenu(), lg = CreatePopupMenu(), bk = CreatePopupMenu();
    vector<HBITMAP> bmps;
    int box = GetSystemMetricsForDpi(SM_CXMENUCHECK, GetDpiForWindow(g_wnd));
    auto add = [](HMENU h, int id, const wstring& t, bool on = false) { AppendMenuW(h, MF_STRING | (on ? MF_CHECKED : 0u), (UINT_PTR)id, t.c_str()); };
    auto paint = [&](HMENU h, UINT pos, u32 c) {
        MENUITEMINFOW mi{sizeof mi};
        mi.fMask = MIIM_BITMAP;
        bmps.push_back(mi.hbmpItem = Swatch(c, box));
        SetMenuItemInfoW(h, pos, TRUE, &mi);
    };
    auto sub = [&](HMENU s, PCWSTR t) { AppendMenuW(m, MF_POPUP, (UINT_PTR)s, t); };
    auto sep = [](HMENU h) { AppendMenuW(h, MF_SEPARATOR, 0, nullptr); };
    using Opt = std::pair<PCWSTR, PCWSTR>;
    const Opt anchors[] = {{L"after_left", T(L"Rechts neben Widgets / Media Player", L"Right of widgets / media player")}, {L"left_edge", T(L"Ganz links", L"Far left")},
        {L"before_start", T(L"Links neben dem Startknopf", L"Left of the Start button")}, {L"after_apps", T(L"Rechts neben den App-Symbolen", L"Right of the app icons")},
        {L"before_tray", T(L"Links neben dem Infobereich", L"Left of the system tray")}};
    const Opt langs[] = {{L"auto", T(L"Automatisch", L"Automatic")}, {L"de", L"Deutsch"}, {L"en", L"English"}};
    int id = 100;
    for (auto& d : kDesigns) {
        if (id == 103) sep(ds);
        add(ds, id++, T(d.de, d.en), &CurrentDesign() == &d);
    }
    for (int i = 0; i < 2; i++) {
        u32 cur = OwnColor(i) & 0xFFFFFF;
        bool listed = false;
        UINT n = 0;
        for (auto& c : kColors) {
            listed |= cur == c.c;
            add(col[i], 200 + i * 50 + (int)n, wstring(T(c.de, c.en)) + (cur == c.c ? L"  ✓" : L""));
            paint(col[i], n++, c.c);
        }
        sep(col[i]);
        add(col[i], 249 + i * 50, wstring(T(L"Eigene Farbe…", L"Custom color…")) + (listed ? L"" : L"  ✓"));
        if (!listed) paint(col[i], n + 1, cur);
    }
    const Opt backs[] = {{L"auto", T(L"Automatisch", L"Automatic")}, {L"100", T(L"Dunkel", L"Dark")}, {L"0", T(L"Durchsichtig", L"Transparent")}};
    id = 500;
    for (auto& b : backs) add(bk, id++, b.second, S(L"backdrop") == b.first);
    id = 300;
    for (auto& a : anchors) add(an, id++, a.second, S(L"anchor") == a.first);
    sep(an);
    add(an, 350, T(L"Versatz zurücksetzen", L"Reset offset"));
    id = 400;
    for (auto& l : langs) add(lg, id++, l.second, S(L"language") == l.first);
    sub(ds, L"Design");
    sub(col[0], T(L"Farbe: 5 Stunden", L"Color: 5 hours"));
    paint(m, 1, OwnColor(0) & 0xFFFFFF);
    sub(col[1], T(L"Farbe: 7 Tage", L"Color: 7 days"));
    paint(m, 2, OwnColor(1) & 0xFFFFFF);
    add(m, 5, T(L"Standardfarben", L"Default colors"));
    wstring at = L" (" + std::to_wstring(I(L"warnAt")) + L" / " + std::to_wstring(I(L"alertAt")) + L" %)";
    add(m, 6, T(L"Warnfarben orange und rot", L"Warning colors orange and red") + at, I(L"warn") != 0);
    sub(bk, T(L"Hintergrund", L"Background"));
    sep(m);
    sub(an, L"Position");
    sub(lg, T(L"Sprache", L"Language"));
    add(m, 3, T(L"Alle Einstellungen (NeonUsage.ini)…", L"All settings (NeonUsage.ini)…"));
    sep(m);
    add(m, 7, T(L"Jetzt aktualisieren", L"Refresh now"));
    add(m, 4, T(L"Beenden", L"Quit"));
    POINT p;
    GetCursorPos(&p);
    SetForegroundWindow(g_wnd);
    int c = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, p.x, p.y, 0, g_wnd, nullptr);
    DestroyMenu(m);
    for (HBITMAP b : bmps) DeleteObject(b);
    if (c == 3) ShellExecuteW(nullptr, L"open", L"notepad.exe", (L"\"" + IniPath() + L"\"").c_str(), nullptr, SW_SHOWNORMAL);
    else if (c == 4) PostQuitMessage(0);
    else if (c == 5) { SetSetting(L"color5h", L"22E6FF"); SetSetting(L"color7d", L"A46BFF"); }
    else if (c == 6) SetSetting(L"warn", I(L"warn") ? L"0" : L"1");
    else if (c == 7) g_refresh = true;
    else if (c >= 100 && c < 100 + (int)std::size(kDesigns)) SetSetting(L"design", kDesigns[c - 100].key);
    else if (c == 249 || c == 299) PickColor(c == 299);
    else if (c >= 200 && c < 300) SetSetting(c >= 250 ? L"color7d" : L"color5h", Hex(kColors[(c - 200) % 50].c));
    else if (c >= 300 && c < 305) { SetSetting(L"anchor", anchors[c - 300].first); SetSetting(L"offsetX", L"0"); }
    else if (c == 350) { SetSetting(L"offsetX", L"0"); SetSetting(L"offsetY", L"0"); }
    else if (c >= 400 && c < 403) SetSetting(L"language", langs[c - 400].first);
    else if (c >= 500 && c < 503) SetSetting(L"backdrop", backs[c - 500].first);
    g_menu = false;
}

static int Interval() { return 1000 / min(30, max(2, I(L"fps"))); }
static void Tick() {
    ull t = GetTickCount64(), im = Stat(IniPath()).mtime;
    if (im != g_iniMs) {
        if (g_iniMs) LoadSettings();
        g_iniMs = im;
        SetTimer(g_wnd, 1, (UINT)Interval(), nullptr);
    }
    g_frame = (int)(t / 83 % 1000000);  // gleiches Tempo bei jeder Bildrate
    if (!g_drag) Frame(g_last ? min(0.5, (double)(t - g_last) / 1000) : 0);
    g_last = t;
    static ull card = 0;
    if (g_hover && t > card + 500) { card = t; ShowCard(); }
}
static LRESULT CALLBACK WndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    POINT p;
    if (h == g_card) return DefWindowProcW(h, msg, wp, lp);
    switch (msg) {
        case WM_TIMER: Tick(); return 0;
        case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
        case WM_SETCURSOR: SetCursor(LoadCursor(nullptr, IDC_HAND)); return TRUE;
        case WM_MOUSEMOVE: {
            TRACKMOUSEEVENT tm{sizeof tm, TME_LEAVE | (g_hover ? 0u : TME_HOVER), h, 350};
            TrackMouseEvent(&tm);
            if (g_drag) {
                GetCursorPos(&p);
                g_dragOff += p.x - g_dragX;
                g_dragX = p.x;
                Frame(0);
            }
            return 0;
        }
        case WM_MOUSEHOVER: ShowCard(); return 0;
        case WM_MOUSELEAVE: HideCard(); return 0;
        case WM_LBUTTONDOWN:
            if (GetKeyState(VK_CONTROL) < 0) {
                HideCard();
                GetCursorPos(&p);
                g_dragX = p.x;
                g_dragOff = MulDiv(I(L"offsetX"), (int)GetDpiForWindow(h), 96);
                g_drag = true;
                SetCapture(h);
            } else { g_refresh = true; ShowCard(); }
            return 0;
        case WM_LBUTTONUP:
            if (g_drag) {
                SetSetting(L"offsetX", std::to_wstring(MulDiv(g_dragOff, 96, (int)GetDpiForWindow(h))));
                ReleaseCapture();
            }
            return 0;
        case WM_CAPTURECHANGED: g_drag = false; return 0;
        case WM_RBUTTONUP: Menu(); return 0;
        case WM_CLOSE: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}
static void CALLBACK OnForeground(HWINEVENTHOOK, DWORD, HWND, LONG, LONG, DWORD, DWORD) { Raise(); }

static void RunWindow() {
    SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if (HMODULE ux = LoadLibraryExW(L"uxtheme.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32)) {  // dunkles Menü
        auto setMode = (int(WINAPI*)(int))(void*)GetProcAddress(ux, MAKEINTRESOURCEA(135));
        auto flush = (void(WINAPI*)())(void*)GetProcAddress(ux, MAKEINTRESOURCEA(136));
        if (setMode && flush) { setMode(2); flush(); }
    }
    HINSTANCE inst = GetModuleHandleW(nullptr);
    WNDCLASSW wc{};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = inst;
    wc.lpszClassName = L"TaskbarNeonUsage";
    RegisterClassW(&wc);
    DWORD ex = WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TOPMOST;
    g_wnd = CreateWindowExW(ex, wc.lpszClassName, L"Neon Usage", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, inst, nullptr);
    g_card = CreateWindowExW(ex | WS_EX_TRANSPARENT, wc.lpszClassName, L"Neon Usage Info", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, inst, nullptr);
    HWINEVENTHOOK h1 = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, nullptr, OnForeground, 0, 0, WINEVENT_OUTOFCONTEXT);
    HWINEVENTHOOK h2 = SetWinEventHook(EVENT_OBJECT_REORDER, EVENT_OBJECT_REORDER, nullptr, OnForeground, 0, 0, WINEVENT_OUTOFCONTEXT);
    SetTimer(g_wnd, 1, (UINT)Interval(), nullptr);
    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    UnhookWinEvent(h1);
    UnhookWinEvent(h2);
    DestroyWindow(g_card);
    DestroyWindow(g_wnd);
}

// --shots <Ordner> <5h %> <7T %> [Bilder] [Höhe]: rendert jedes Design und die Infokarte in Dateien.
// Negative Prozentwerte = unbekannt. Für die Bilder der README und zum Prüfen der Grafik.
static int Shots(const wstring& dir, double p5, double p7, int frames, int height) {
    CLSID png;
    CLSIDFromString(L"{557CF406-1A04-11D3-9A73-0000F81EF32E}", &png);
    ull now = EpochMs();
    Usage u{{p5 >= 0, p5, now + 8040000}, {p7 >= 0, p7, now + 3 * 86400000ull + 3600000}, now - 20000};
    auto save = [&](const wstring& name, vector<u32>& px, int w, int h) {
        Gdiplus::Bitmap b(w, h, w * 4, PixelFormat32bppPARGB, (BYTE*)px.data());
        return b.Save((dir + L"\\" + name + L".png").c_str(), &png, nullptr) == Gdiplus::Ok;
    };
    bool ok = true;
    vector<u32> px;
    int w, h;
    for (auto& d : kDesigns)
        for (int i = 0; i < max(1, frames); i++) {
            Fb f;
            Paint(f, d, MakeView(u, i));
            h = height ? height : d.h;
            w = MulDiv(d.w, h, d.h);
            px.assign((size_t)(w * h), 0);
            Scale(f, px.data(), w, h, 0);
            WCHAR num[8] = L"";
            if (frames > 1) wsprintfW(num, L"%03d", i);
            ok &= save(wstring(d.key) + num, px, w, h);
        }
    DrawCard(u, 2, px, w, h);
    return ok && save(L"card", px, w, h) ? 0 : 4;
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, LPWSTR, int) {
    int n;
    LPWSTR* v = CommandLineToArgvW(GetCommandLineW(), &n);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    Gdiplus::GdiplusStartupInput gi;
    ULONG_PTR gt;
    Gdiplus::GdiplusStartup(&gt, &gi, nullptr);
    if (n >= 5 && !wcscmp(v[1], L"--shots")) {
        LoadSettings();
        return Shots(v[2], _wtof(v[3]), _wtof(v[4]), n > 5 ? _wtoi(v[5]) : 1, n > 6 ? _wtoi(v[6]) : 0);
    }
    HANDLE mx = CreateMutexW(nullptr, TRUE, L"TaskbarNeonUsage.Single");
    if (GetLastError() == ERROR_ALREADY_EXISTS) return 1;
    WriteDefaultIni();
    LoadSettings();
    g_stopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    std::thread bar(BarThread), usage(UsageThread);
    RunWindow();
    g_stop = true;
    SetEvent(g_stopEvent);
    bar.join();
    usage.join();
    CloseHandle(mx);
    return 0;
}
