// ───────────────────────────── Nutzungslimits ─────────────────────────────
//
// Claude Code merkt sich die Limits (5 Stunden, 7 Tage) in .claude.json, frischt sie aber
// nur selten auf. Deshalb ruft das Programm gelegentlich "claude -p /usage" auf: Das ist Claudes
// eigener Befehl, er schickt keine Anfrage an ein Modell und kostet keine Tokens. Anmeldedaten
// fasst das Programm nicht an, aus der Datei liest es nur Prozent und Reset-Zeit.

struct Limit { bool ok = false; double pct = 0; ull resetMs = 0; };
struct Usage { Limit five, week; ull atMs = 0; };
static std::mutex g_usageMx;
static Usage g_usage;
static std::atomic<bool> g_busy{false}, g_refresh{false}, g_noClaude{false};
static HANDLE g_stopEvent;

static Usage GetUsage() { std::lock_guard<std::mutex> l(g_usageMx); return g_usage; }

static ull IsoMs(const string& s) {  // 2026-12-14T22:00:00.49+00:00
    int y, mo, d, h, mi, se;
    if (sscanf(s.c_str(), "%d-%d-%dT%d:%d:%d", &y, &mo, &d, &h, &mi, &se) != 6) return 0;
    SYSTEMTIME t{(WORD)y, (WORD)mo, 0, (WORD)d, (WORD)h, (WORD)mi, (WORD)se, 0};
    FILETIME f;
    if (!SystemTimeToFileTime(&t, &f)) return 0;
    long long ms = (long long)FtMs(f);
    size_t z = s.find_first_of("+-", 19);
    int oh = 0, om = 0;
    if (z != string::npos && sscanf(s.c_str() + z + 1, "%d:%d", &oh, &om) >= 1) ms -= (s[z] == '-' ? -1 : 1) * (oh * 60 + om) * 60000LL;
    return ms > 0 ? (ull)ms : 0;
}
static wstring UsageFile() {
    WCHAR b[MAX_PATH];
    DWORD n = GetEnvironmentVariableW(L"CLAUDE_CONFIG_DIR", b, MAX_PATH);
    return (n && n < MAX_PATH ? wstring(b) : Home()) + L"\\.claude.json";
}
static void ReadUsage() {
    wstring p = UsageFile();
    FileInfo fi = Stat(p);
    if (!fi.ok || fi.size > (32u << 20)) return;
    J j;
    if (!ParseJson(ReadRange(p, 0, (size_t)fi.size), j)) return;  // gerade im Schreiben: alte Werte behalten
    const J& c = j["cachedUsageUtilization"];
    if (c.t != J::Obj) return;
    auto limit = [&](const char* k) {
        Limit l;
        const J& w = c["utilization"][k];
        if (w["utilization"].t != J::Num) return l;
        l.ok = true;
        l.pct = min(100.0, max(0.0, w["utilization"].n));
        l.resetMs = IsoMs(w["resets_at"].s);
        return l;
    };
    Usage u;
    u.five = limit("five_hour");
    u.week = limit("seven_day");
    u.atMs = (ull)max(0.0, c["fetchedAtMs"].n);
    std::lock_guard<std::mutex> l(g_usageMx);
    g_usage = u;
}

// Pfade der laufenden Claude-Code-Sitzungen, aus Claudes eigener Liste.
static vector<wstring> RunningClaude() {
    vector<wstring> r;
    wstring dir = ClaudeDir() + L"\\sessions";
    for (auto& f : ListDir(dir)) {
        if (f.second || !Ends(f.first, L".json")) continue;
        J j;
        if (!ParseJson(ReadRange(dir + L"\\" + f.first, 0, 1 << 16), j) || j["pid"].n <= 0) continue;
        HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, (DWORD)j["pid"].n);
        if (!h) continue;
        WCHAR b[2048];
        DWORD n = 2048, code = 0;
        if (GetExitCodeProcess(h, &code) && code == STILL_ACTIVE && QueryFullProcessImageNameW(h, 0, b, &n) && Ends(Lower(b), L"\\claude.exe")) r.push_back(b);
        CloseHandle(h);
    }
    return r;
}
static wstring ClaudeExe(const vector<wstring>& running) {
    static wstring known;
    if (wstring p = S(L"claudePath"); !p.empty()) return Stat(p).ok ? p : L"";
    if (!running.empty()) return known = running[0];
    if (!known.empty() && Stat(known).ok) return known;
    WCHAR b[MAX_PATH] = L"";
    GetEnvironmentVariableW(L"APPDATA", b, MAX_PATH);
    for (auto& p : {Home() + L"\\.local\\bin\\claude.exe", wstring(b) + L"\\npm\\node_modules\\@anthropic-ai\\claude-code\\bin\\claude.exe"})
        if (Stat(p).ok) return p;
    WCHAR path[32768];  // nur PATH durchsuchen, nicht den aktuellen Ordner
    DWORD n = GetEnvironmentVariableW(L"PATH", path, 32768);
    return n && n < 32768 && SearchPathW(path, L"claude.exe", nullptr, MAX_PATH, b, nullptr) ? wstring(b) : L"";
}
static void FetchUsage(const wstring& exe) {
    WCHAR tmp[MAX_PATH];
    DWORD tn = GetTempPathW(MAX_PATH, tmp);
    if (!tn || tn >= MAX_PATH) return;
    wstring cwd = wstring(tmp) + L"taskbar-neon-office-usage";  // diesen Ordner blendet auch Neon Office aus
    CreateDirectoryW(cwd.c_str(), nullptr);
    // Umgebung ohne die Merkmale einer Claude-Sitzung, falls das Programm aus einer heraus gestartet wurde
    wstring env;
    if (LPWCH e = GetEnvironmentStringsW()) {
        for (LPWCH p = e; *p; p += wcslen(p) + 1) {
            wstring v = p;
            if (v.rfind(L"CLAUDECODE=", 0) == 0 || v.rfind(L"CLAUDE_CODE_ENTRYPOINT=", 0) == 0 || v.rfind(L"CLAUDE_CODE_SESSION", 0) == 0) continue;
            env += v;
            env += L'\0';
        }
        FreeEnvironmentStringsW(e);
    }
    env += L'\0';
    SECURITY_ATTRIBUTES sa{sizeof sa, nullptr, TRUE};
    HANDLE nul = CreateFileW(L"NUL", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, nullptr);
    if (nul == INVALID_HANDLE_VALUE) return;
    STARTUPINFOW si{sizeof si};
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = si.hStdOutput = si.hStdError = nul;
    PROCESS_INFORMATION pi{};
    // Ohne Nutzereinstellungen: so laufen dabei weder Hooks noch MCP-Server.
    wstring cmd = L"\"" + exe + L"\" -p /usage --output-format json --no-session-persistence --strict-mcp-config --setting-sources \"\"";
    g_busy = true;
    if (CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT | BELOW_NORMAL_PRIORITY_CLASS,
                       env.data(), cwd.c_str(), &si, &pi)) {
        HANDLE hs[] = {pi.hProcess, g_stopEvent};
        if (WaitForMultipleObjects(2, hs, FALSE, 45000) != WAIT_OBJECT_0) TerminateProcess(pi.hProcess, 1);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
    CloseHandle(nul);
    g_busy = false;
}
static void UsageThread() {
    ull mtime = 0, tryMs = 0, startMs = EpochMs();
    while (!g_stop) {
        ull m = Stat(UsageFile()).mtime, now = EpochMs();
        if (m != mtime) { mtime = m; ReadUsage(); }
        ull every = (ull)max(0, I(L"minutes")) * 60000, age = now - min(now, GetUsage().atMs);
        bool asked = g_refresh.exchange(false) && now > tryMs + 10000;
        if (asked || (every && age > every && now > tryMs + every && now > startMs + 3000)) {
            vector<wstring> run = RunningClaude();
            // Ohne laufende Sitzung ändert sich wenig: dann höchstens alle 30 Minuten fragen.
            if (asked || !run.empty() || (age > 30 * 60000 && now > tryMs + 30 * 60000)) {
                tryMs = now;
                wstring exe = ClaudeExe(run);
                g_noClaude = exe.empty();
                if (!exe.empty()) { FetchUsage(exe); ReadUsage(); }
            }
        }
        WaitForSingleObject(g_stopEvent, 1000);
    }
}

// Was gerade gilt: Nach dem Reset sind alte Prozentwerte hinfällig, alte Stände werden grau.
static bool UsageStale(const Usage& u) { return EpochMs() > u.atMs + max<ull>(40, (ull)max(0, I(L"minutes")) * 3) * 60000; }
static bool LimitKnown(const Limit& l) { return l.ok && (!l.resetMs || l.resetMs > EpochMs()); }
static u32 OwnColor(int i) {  // 0 = 5 Stunden, 1 = 7 Tage
    wstring s = S(i ? L"color7d" : L"color5h");
    if (!s.empty() && s[0] == L'#') s.erase(0, 1);
    WCHAR* e = nullptr;
    u32 v = (u32)wcstoul(s.c_str(), &e, 16);
    return s.size() == 6 && !*e ? 0xFF000000 | v : i ? 0xFFA46BFF : 0xFF22E6FF;
}
static bool Alert(const Limit& l) { return I(L"warn") && l.pct >= I(L"alertAt"); }
static u32 LimitColor(const Limit& l, bool stale, int i) {
    if (stale || !LimitKnown(l)) return 0xFF6A7298;
    return Alert(l) ? 0xFFFF4A5E : I(L"warn") && l.pct >= I(L"warnAt") ? 0xFFFFB020 : OwnColor(i);
}
static wstring LimitLeft(const Limit& l, bool brief) {
    if (!l.resetMs || l.resetMs <= EpochMs()) return L"";
    ull m = (l.resetMs - EpochMs() + 59999) / 60000;
    if (m >= 2880) return std::to_wstring(m / 1440) + T(brief ? L"T" : L" Tagen", brief ? L"d" : L" days");
    if (m >= 60) return std::to_wstring(m / 60) + (brief ? L"h" : L" h") + (brief && m >= 600 ? L"" : (brief ? (m % 60 < 10 ? L"0" : L"") : L" ") + std::to_wstring(m % 60) + (brief ? L"" : L" min"));
    return std::to_wstring(m) + (brief ? L"m" : L" min");
}
