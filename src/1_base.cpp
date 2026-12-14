// Grundlagen: Einstellungen und Hilfen.

#include <windows.h>
#include <windowsx.h>
#include <objidl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlwapi.h>
#include <uiautomation.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

using std::max;
using std::min;
#include <gdiplus.h>

using ull = unsigned long long;
using u32 = unsigned int;
using std::string;
using std::vector;
using std::wstring;

// ───────────────────────────── Einstellungen ─────────────────────────────

struct SettingDef {
    PCWSTR key;
    bool isInt;
    int defInt;
    PCWSTR defStr, name, nameEn;
};
static const SettingDef kSettings[] = {
//@@SETTINGS_CPP@@
};

static std::atomic<bool> g_english{PRIMARYLANGID(GetUserDefaultUILanguage()) != LANG_GERMAN};
static PCWSTR T(PCWSTR de, PCWSTR en) { return g_english ? en : de; }

static std::mutex g_setMx;
static std::map<wstring, wstring> g_set;

static wstring IniPath() {
    WCHAR p[MAX_PATH];
    GetModuleFileNameW(nullptr, p, MAX_PATH);
    wstring s = p;
    return s.substr(0, s.rfind(L'\\') + 1) + L"NeonUsage.ini";
}
static void WriteDefaultIni() {
    wstring path = IniPath();
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    wstring t = wstring(L"\xFEFF") + T(L"; Neon Usage. Speichern genügt, Änderungen gelten sofort.", L"; Neon Usage. Just save, changes apply immediately.") + L"\r\n[NeonUsage]\r\n";
    for (auto& d : kSettings)
        t += wstring(L"; ") + T(d.name, d.nameEn) + L"\r\n" + d.key + L"=" + (d.isInt ? std::to_wstring(d.defInt) : wstring(d.defStr)) + L"\r\n";
    DWORD n;
    WriteFile(h, t.data(), (DWORD)(t.size() * 2), &n, nullptr);
    CloseHandle(h);
}
static wstring ReadSetting(const SettingDef& d) {
    WCHAR buf[1024];
    wstring def = d.isInt ? std::to_wstring(d.defInt) : wstring(d.defStr);
    GetPrivateProfileStringW(L"NeonUsage", d.key, def.c_str(), buf, 1024, IniPath().c_str());
    return buf;
}
static void StoreSetting(const SettingDef& d, const wstring& v) {
    WritePrivateProfileStringW(L"NeonUsage", d.key, v.c_str(), IniPath().c_str());
}

static void LoadSettings() {
    std::map<wstring, wstring> m;
    for (auto& d : kSettings) m[d.key] = ReadSetting(d);
    const wstring& lang = m[L"language"];
    g_english = lang == L"en" || (lang != L"de" && PRIMARYLANGID(GetUserDefaultUILanguage()) != LANG_GERMAN);
    std::lock_guard<std::mutex> l(g_setMx);
    g_set = std::move(m);
}
static wstring S(PCWSTR k) {
    std::lock_guard<std::mutex> l(g_setMx);
    return g_set[k];
}
static int I(PCWSTR k) { return _wtoi(S(k).c_str()); }
static void SetSetting(PCWSTR k, const wstring& v) {
    for (auto& d : kSettings)
        if (!wcscmp(d.key, k)) StoreSetting(d, v);
    LoadSettings();
}

// ───────────────────────────── Hilfen ─────────────────────────────

static std::atomic<bool> g_stop{false};

static ull FtMs(FILETIME f) { return (((ull)f.dwHighDateTime << 32 | f.dwLowDateTime) - 116444736000000000ULL) / 10000; }
static ull EpochMs() {
    FILETIME f;
    GetSystemTimeAsFileTime(&f);
    return FtMs(f);
}
static wstring Lower(wstring s) {
    for (auto& c : s) c = towlower(c);
    return s;
}
static bool Ends(const wstring& s, const wstring& e) {
    return s.size() >= e.size() && !s.compare(s.size() - e.size(), e.size(), e);
}
static wstring Home() {
    static wstring h = [] {
        WCHAR b[MAX_PATH] = L"";
        GetEnvironmentVariableW(L"USERPROFILE", b, MAX_PATH);
        return wstring(b);
    }();
    return h;
}

static wstring ClaudeDir() {  // wie Claude Code selbst: CLAUDE_CONFIG_DIR geht vor
    static wstring d = [] {
        WCHAR b[MAX_PATH] = L"";
        DWORD n = GetEnvironmentVariableW(L"CLAUDE_CONFIG_DIR", b, MAX_PATH);
        return n && n < MAX_PATH ? wstring(b) : Home() + L"\\.claude";
    }();
    return d;
}

struct FileInfo {
    bool ok = false;
    ull size = 0, mtime = 0;
};
static FileInfo Stat(const wstring& p) {
    WIN32_FILE_ATTRIBUTE_DATA d;
    FileInfo f;
    if (!GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &d)) return f;
    f.ok = true;
    f.size = (ull)d.nFileSizeHigh << 32 | d.nFileSizeLow;
    f.mtime = FtMs(d.ftLastWriteTime);
    return f;
}
static string ReadRange(const wstring& p, ull off, size_t len) {
    HANDLE h = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return "";
    LARGE_INTEGER li;
    li.QuadPart = (LONGLONG)off;
    SetFilePointerEx(h, li, nullptr, FILE_BEGIN);
    string r(len, 0);
    DWORD n = 0;
    if (!ReadFile(h, r.data(), (DWORD)len, &n, nullptr)) n = 0;
    CloseHandle(h);
    r.resize(n);
    return r;
}
static vector<std::pair<wstring, bool>> ListDir(const wstring& dir) {
    vector<std::pair<wstring, bool>> r;
    WIN32_FIND_DATAW f;
    HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &f);
    if (h == INVALID_HANDLE_VALUE) return r;
    do {
        if (wcscmp(f.cFileName, L".") && wcscmp(f.cFileName, L".."))
            r.push_back({f.cFileName, (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0});
    } while (FindNextFileW(h, &f));
    FindClose(h);
    return r;
}

// ───────────────────────────── JSON ─────────────────────────────

struct J {
    enum T { Null, Bool, Num, Str, Arr, Obj } t = Null;
    double n = 0;
    string s;
    vector<J> a;
    vector<std::pair<string, J>> o;
    const J& operator[](const char* k) const {
        static const J none;
        for (auto& kv : o)
            if (kv.first == k) return kv.second;
        return none;
    }
    bool is(const char* v) const { return t == Str && s == v; }
    bool truthy() const { return t == Bool && n != 0; }
};
struct JsonParser {
    const char *p, *e;
    bool bad = false, strict = false;  // strict: zum Zurückschreiben, nichts Unklares schlucken
    void ws() {
        while (p < e && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')) p++;
    }
    static void put(string& o, u32 c) {
        if (c < 0x80) o += (char)c;
        else if (c < 0x800) o += (char)(0xC0 | c >> 6), o += (char)(0x80 | (c & 63));
        else if (c < 0x10000) o += (char)(0xE0 | c >> 12), o += (char)(0x80 | (c >> 6 & 63)), o += (char)(0x80 | (c & 63));
        else o += (char)(0xF0 | c >> 18), o += (char)(0x80 | (c >> 12 & 63)), o += (char)(0x80 | (c >> 6 & 63)), o += (char)(0x80 | (c & 63));
    }
    u32 hex4() {
        u32 v = 0;
        for (int i = 0; i < 4; i++) {
            if (p >= e) { bad = true; return 0; }
            char c = *p++;
            v = v * 16 + (c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : 0);
        }
        return v;
    }
    string str() {
        string o;
        p++;
        while (p < e && *p != '"') {
            if (*p != '\\') { o += *p++; continue; }
            if (++p >= e) break;
            char c = *p++;
            switch (c) {
                case 'n': o += '\n'; break;
                case 't': o += '\t'; break;
                case 'r': o += '\r'; break;
                case 'b': o += '\b'; break;
                case 'f': o += '\f'; break;
                case 'u': {
                    u32 v = hex4();
                    if (v >= 0xD800 && v < 0xDC00 && p + 6 <= e && p[0] == '\\' && p[1] == 'u') {
                        p += 2;
                        v = 0x10000 + ((v - 0xD800) << 10) + ((hex4() - 0xDC00) & 0x3FF);
                    }
                    if (strict && v >= 0xD800 && v < 0xE000) bad = true;
                    put(o, v);
                    break;
                }
                default: o += c;
            }
        }
        if (p >= e) bad = true; else p++;
        return o;
    }
    J val(int depth) {
        J v;
        ws();
        if (p >= e || depth > 100) { bad = true; return v; }
        if (*p == '"') { v.t = J::Str; v.s = str(); }
        else if (*p == '{' || *p == '[') {
            bool obj = *p == '{';
            char close = obj ? '}' : ']';
            v.t = obj ? J::Obj : J::Arr;
            p++; ws();
            if (p < e && *p == close) { p++; return v; }
            while (!bad) {
                string k;
                if (obj) {
                    ws();
                    if (p >= e || *p != '"') { bad = true; break; }
                    k = str(); ws();
                    if (p >= e || *p != ':') { bad = true; break; }
                    p++;
                }
                J c = val(depth + 1);
                if (obj) v.o.emplace_back(std::move(k), std::move(c)); else v.a.push_back(std::move(c));
                ws();
                if (p >= e) { bad = true; break; }
                if (*p == ',') { p++; continue; }
                if (*p == close) { p++; break; }
                bad = true;
            }
        } else if (*p == 't' || *p == 'f' || *p == 'n') {
            v.t = *p == 'n' ? J::Null : J::Bool;
            v.n = *p == 't';
            const char* w = p;
            while (p < e && *p >= 'a' && *p <= 'z') p++;
            string lit(w, p);
            if (strict && lit != "true" && lit != "false" && lit != "null") bad = true;
        } else {
            char b[48]; int i = 0;
            while (p < e && i < 47 && (isdigit((unsigned char)*p) || (*p && strchr("+-.eE", *p)))) b[i++] = *p++;
            b[i] = 0;
            if (!i) bad = true;
            v.t = J::Num; v.n = strtod(b, nullptr); v.s = b;
        }
        return v;
    }
};
static bool ParseJson(const string& s, J& out) {
    JsonParser p{s.data(), s.data() + s.size()};
    out = p.val(0);
    return !p.bad;
}
