// ───────────────────────────── Designs ─────────────────────────────
//
// Jedes Design zeichnet in Kunstpixeln auf eine feste Fläche (w x h). Danach wird sie auf die
// Höhe der Taskleiste gebracht. Neues Design: Funktion schreiben und unten in kDesigns eintragen.

struct View {  // was ein Design zum Zeichnen braucht, [0] = 5 Stunden, [1] = 7 Tage
    bool known[2];
    double pct[2];  // 0, solange unbekannt
    u32 col[2];
    wstring text[2], reset[2];
    int t, glow;  // Bildnummer, Stärke des Lichts in %
    u32 ink, bg;  // Zahlenfarbe, Deckkraft des Hintergrunds als Alpha
};
static constexpr double kPi = 3.14159265358979;
static constexpr u32 kOff = 0xFF2A2850, kDark = 0xFF070612, kMetal = 0xFF8A92B8, kWhite = 0xFFFFFFFF;

static u32 Bg(const View& v, u32 c) { return Alpha(c, (int)v.bg); }
static PCWSTR Label(int i) { return i ? T(L"7T", L"7d") : L"5h"; }
static int TextW(const wstring& s) { return MaskText(s).w; }
static void Text(Fb& f, int x, int y, const wstring& s, u32 col) {
    const TextMask& t = MaskText(s);
    for (int j = 0; j < t.h; j++)
        for (int i = 0; i < t.w; i++)
            if (t.m[(size_t)(j * t.w + i)]) f.put(x + i, y + j, col);
}
static void TextMid(Fb& f, double cx, int y, const wstring& s, u32 col) { Text(f, (int)lround(cx - TextW(s) / 2.0), y, s, col); }
static void TextEnd(Fb& f, int x, int y, const wstring& s, u32 col) { Text(f, x - TextW(s), y, s, col); }
static void Glow(Fb& f, const View& v, double cx, double cy, double rx, double ry, u32 c, double a) { f.glow(cx, cy, rx, ry, c, (int)(a * v.glow / 100)); }
static int Part(int n, double pct) { return pct <= 0 ? 0 : max(1, min(n, (int)(n * pct / 100 + 0.5))); }
static u32 Rnd(u32 a, u32 b) { u32 v = a * 374761393u + b * 668265263u; v = (v ^ (v >> 13)) * 1274126177u; return v ^ (v >> 16); }

static void Panel(Fb& f, const View& v) {
    for (int y = 0; y < f.h; y++) f.rect(0, y, f.w, 1, Bg(v, Mix(0xFF1A1838, 0xFF0C0A1C, (double)y / f.h)));
    for (int y = 2; y < f.h; y += 3) f.rect(1, y, f.w - 2, 1, Bg(v, 0xFF1C1A3A));
}

static void DrawSmall(Fb& f, const View& v) {  // zwei Säulen
    Panel(f, v);
    int bh = f.h - 6;
    for (int i = 0; i < 2; i++) {
        int x = 3 + i * 5, n = Part(bh, v.pct[i]);
        f.rect(x, 3, 4, bh, kDark);
        f.rect(x, 3 + bh, 4, 1, v.col[i]);
        for (int k = 0; k < n; k++) f.rect(x, 2 + bh - k, 4, 1, k % 3 == 2 ? Shade(v.col[i], 0.55) : v.col[i]);
        if (n) Glow(f, v, x + 2, 3 + bh - n / 2.0, 5, n / 2.0 + 3, v.col[i], 70);
    }
}
static void DrawRows(Fb& f, const View& v) {  // Medium und Large: Balken aus Segmenten
    Panel(f, v);
    int row = f.h / 2 - 3, n = (f.w - 8) / 3;
    for (int i = 0; i < 2; i++) {
        int y = 2 + i * (row + 1), by = y + row - 5, on = Part(n, v.pct[i]);
        Text(f, 4, y, Label(i), v.col[i]);
        Text(f, 20, y, v.text[i], v.ink);
        if (f.w > 60) TextEnd(f, f.w - 3, y, v.reset[i], 0xFF7C86B8);
        for (int k = 0; k < n; k++) f.rect(4 + k * 3, by, 2, 4, k < on ? v.col[i] : kOff);
        if (on) Glow(f, v, 4 + on * 1.5, by + 2, on * 1.5 + 4, 7, v.col[i], 60);
    }
}
static void DrawRings(Fb& f, const View& v) {
    Panel(f, v);
    for (int i = 0; i < 2; i++) {
        double cx = 21.5 + i * 41, cy = 21.5;
        u32 c = v.col[i];
        for (int y = 0; y < f.h; y++)
            for (int x = 0; x < f.w; x++) {
                double dx = x - cx, dy = y - cy, r = hypot(dx, dy);
                if (r < 15.6 || r >= 19.6) continue;
                double a = atan2(dx, -dy) / (2 * kPi);
                if (a < 0) a += 1;
                bool on = a * 100 < v.pct[i], gap = fmod(a * 24, 1) > 0.86;
                f.put(x, y, on ? (gap ? Shade(c, 0.45) : r < 16.6 ? Shade(c, 0.7) : c) : gap ? 0xFF15132C : kOff);
            }
        if (v.pct[i] > 0) {
            double a = v.pct[i] / 100 * 2 * kPi;
            Glow(f, v, cx + sin(a) * 17.5, cy - cos(a) * 17.5, 7, 7, kWhite, 90 + 50 * sin(v.t / 4.0));
            Glow(f, v, cx, cy, 22, 22, c, 45);
        }
        TextMid(f, cx + 1, 10, Label(i), c);
        TextMid(f, cx + 1, 20, v.text[i], v.ink);
    }
}
static void DrawTubes(Fb& f, const View& v) {  // Glasröhren mit leuchtender Flüssigkeit
    Panel(f, v);
    for (int i = 0; i < 2; i++) {
        int x = 5 + i * 39, top = 5, h = 34, w = 11;
        double n = h * v.pct[i] / 100;
        u32 c = v.col[i], light = Mix(c, kWhite, 0.7);
        f.rect(x - 1, top - 2, w + 2, 2, kMetal);
        f.rect(x - 1, top + h, w + 2, 2, kMetal);
        f.rect(x, top, w, h, kDark);
        if (n > 0) {
            for (int k = 0; k < w; k++) {
                double s = top + h - max(1.0, n) + (v.pct[i] > 3 && v.pct[i] < 97 ? sin(v.t / 5.0 + k * 0.7 + i * 2) * 1.1 : 0);
                for (int y = max(top, (int)lround(s)); y < top + h; y++)
                    f.put(x + k, y, y < s + 1 ? Mix(c, kWhite, 0.55) : Shade(c, 0.5 + 0.4 * (top + h - y) / h + (k == 2 ? 0.25 : 0)));
            }
            for (int b = 0; b < 4; b++) {
                double q = fmod(v.t * (0.4 + b * 0.13) + b * 17, 34);
                if (q < n - 2) f.put(x + 3 + (b * 5 + i) % 7, (int)(top + h - 1 - q), light);
            }
            Glow(f, v, x + w / 2.0, top + h - n / 2, w, n / 2 + 5, c, 75);
        }
        for (int y = top + 1; y < top + h - 1; y++) f.put(x + 1, y, Alpha(kWhite, 60));
        Text(f, x + 15, 10, Label(i), c);
        Text(f, x + 15, 22, v.text[i], v.ink);
    }
}

// Stadt: feste Häuser, die Fenster gehen von unten nach oben an.
struct City {
    struct House { int x, w, h; };
    struct Win { int x, y; double key; };
    vector<House> houses;
    vector<Win> wins;
    City(u32 i) {
        static const int ws[] = {8, 6, 10, 8, 6};
        for (int x = 0, k = 0; x < 38; k++) {
            int w = min(ws[k % 5], 42 - x), h = 12 + (int)(Rnd((u32)k + 1, i + 5) % 13);
            if (w < 4) break;
            houses.push_back({x, w, h});
            for (int y = 2; y < h - 1; y += 3)
                for (int q = 1; q < w - 1; q += 2) wins.push_back({x + q, y, Rnd((u32)(x + q), (u32)y + i * 9) + y * 9e7});
            x += w + 1;
        }
        std::sort(wins.begin(), wins.end(), [](const Win& a, const Win& b) { return a.key < b.key; });
    }
};
static void DrawCity(Fb& f, const View& v) {
    static const City cities[] = {City(0), City(1)};
    for (int y = 0; y < f.h; y++) f.rect(0, y, f.w, 1, Bg(v, Mix(0xFF0F0D24, 0xFF3A1F55, pow((double)y / f.h, 2))));
    for (int s = 0; s < 14; s++)
        if ((v.t / 9 + s * 3) % 11) f.put((int)(Rnd((u32)s, 3) % (u32)f.w), 12 + (int)(Rnd((u32)s, 4) % 10), 0xFF6A6AA0);
    for (int i = 0; i < 2; i++) {
        int x = 3 + i * 45, g = f.h - 2;
        const City& c = cities[i];
        int on = Part((int)c.wins.size(), v.pct[i]);
        Glow(f, v, x + 20, g - 8, 26, 20, v.col[i], 20 + v.pct[i] * 0.5);
        for (auto& b : c.houses) {
            f.rect(x + b.x, g - b.h, b.w, b.h, 0xFF100C22);
            f.rect(x + b.x, g - b.h, b.w, 1, Shade(v.col[i], 0.5));
        }
        for (int k = 0; k < (int)c.wins.size(); k++)
            f.rect(x + c.wins[(size_t)k].x, g - 1 - c.wins[(size_t)k].y, 1, 2, k >= on ? 0xFF262046 : (v.t / 7 + k * 5) % 97 ? v.col[i] : Shade(v.col[i], 0.4));
        Text(f, x, 1, Label(i), v.col[i]);
        TextEnd(f, x + 41, 1, v.text[i], v.ink);
    }
    f.rect(0, f.h - 2, f.w, 2, 0xFF0A0816);
}
static void DrawBatteries(Fb& f, const View& v) {  // zeigt, was noch übrig ist
    Panel(f, v);
    for (int i = 0; i < 2; i++) {
        int x = 17, y = 4 + i * 20, w = 35, h = 15, W1 = w - 4;
        int rest = 100 - (int)lround(v.pct[i]), n = v.known[i] ? Part(W1, rest) : 0;
        u32 c = v.col[i];
        bool blink = rest <= 10 && (v.t / 6) % 2;
        Text(f, 3, y + 2, Label(i), c);
        f.rect(x, y, w, h, kMetal);
        f.rect(x + 1, y + 1, w - 2, h - 2, kDark);
        f.rect(x + w, y + 4, 2, h - 8, kMetal);
        for (int k = 0; k < W1; k++)
            if (k % 6 != 5)
                for (int q = 0; q < h - 4; q++) f.put(x + 2 + k, y + 2 + q, k >= n || blink ? 0xFF17142E : q ? Shade(c, 1 - q * 0.045) : Mix(c, kWhite, 0.5));
        if (n) {
            Glow(f, v, x + 2 + n / 2.0, y + h / 2.0, n / 2.0 + 6, 11, c, 55);
            int p = (int)fmod(v.t * 0.7, 50);
            if (p < n) f.rect(x + 2 + p, y + 2, 1, h - 4, Mix(c, kWhite, 0.6));
        }
        Text(f, x + w + 5, y + 2, v.known[i] ? std::to_wstring(rest) + L"%" : L"--", v.ink);
    }
}
static void Digit(Fb& f, int x, int y, int n, u32 c) {  // Siebensegment, 8 x 20; n: 0-9, -1 = aus, -2 = Strich
    static const char* const seg[] = {"abcdef", "bc", "abged", "abgcd", "fgbc", "afgcd", "afgedc", "abc", "abcdefg", "abcdfg"};
    static const struct { char s; int x, y, w, h; } part[] = {{'a', 1, 0, 6, 2}, {'g', 1, 9, 6, 2}, {'d', 1, 18, 6, 2}, {'f', 0, 1, 2, 9}, {'b', 6, 1, 2, 9}, {'e', 0, 10, 2, 9}, {'c', 6, 10, 2, 9}};
    const char* on = n == -2 ? "g" : n < 0 ? "" : seg[n];
    for (int lit = 0; lit < 2; lit++)
        for (auto& p : part) if ((strchr(on, p.s) != nullptr) == (lit == 1)) f.rect(x + p.x, y + p.y, p.w, p.h, lit ? c : 0xFF1D1A38);
}
static void DrawDigital(Fb& f, const View& v) {
    Panel(f, v);
    for (int i = 0; i < 2; i++) {
        int x = 4 + i * 44, p = (int)lround(v.pct[i]);
        u32 c = v.col[i];
        f.rect(x - 1, 2, 41, 40, Bg(v, 0xFF0A0818));
        Text(f, x + 1, 3, Label(i), c);
        int d[] = {p >= 100 ? 1 : -1, p >= 10 ? p / 10 % 10 : -1, p % 10};
        if (!v.known[i]) d[1] = d[2] = -2;
        for (int k = 0; k < 3; k++) Digit(f, x + 1 + k * 10, 16, d[k], c);
        Text(f, x + 31, 26, L"%", Shade(c, 0.75));
        Glow(f, v, x + 19, 26, 24, 17, c, 45);
        f.rect(x, 39, 39, 2, kOff);
        f.rect(x, 39, Part(39, v.pct[i]), 2, c);
    }
}

struct Design { PCWSTR key, de, en; int w, h; void (*draw)(Fb&, const View&); };
static const Design kDesigns[] = {
    {L"small", L"Small: zwei Säulen", L"Small: two columns", 15, 22, DrawSmall},
    {L"medium", L"Medium: zwei Balken", L"Medium: two bars", 50, 44, DrawRows},
    {L"large", L"Large: Balken und Reset-Zeit", L"Large: bars and reset time", 72, 44, DrawRows},
    {L"rings", L"Ringe", L"Rings", 84, 44, DrawRings},
    {L"tubes", L"Röhren", L"Tubes", 79, 44, DrawTubes},
    {L"city", L"Stadt", L"City", 92, 44, DrawCity},
    {L"batteries", L"Batterien: was übrig ist", L"Batteries: what is left", 79, 44, DrawBatteries},
    {L"digital", L"Digital", L"Digital", 91, 44, DrawDigital},
};
static const Design& CurrentDesign() {
    wstring k = S(L"design");
    for (auto& d : kDesigns) if (k == d.key) return d;
    return kDesigns[1];
}
static bool LightTaskbar() {  // dort wären weiße Zahlen ohne Hintergrund unlesbar
    DWORD v = 0, n = sizeof v;
    return SHGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"SystemUsesLightTheme", nullptr, &v, &n) == ERROR_SUCCESS && v;
}
static int Backdrop() {  // Deckkraft in %
    wstring s = S(L"backdrop");
    return s.empty() || !iswdigit(s[0]) ? (LightTaskbar() ? 100 : 0) : min(100, _wtoi(s.c_str()));
}
static View MakeView(const Usage& u, int t) {
    View v{};
    bool stale = UsageStale(u);
    const Limit* ls[] = {&u.five, &u.week};
    for (int i = 0; i < 2; i++) {
        const Limit& l = *ls[i];
        v.known[i] = LimitKnown(l);
        v.pct[i] = v.known[i] ? l.pct : 0;
        v.text[i] = v.known[i] ? std::to_wstring((int)lround(l.pct)) + L"%" : L"--";
        v.reset[i] = LimitLeft(l, true);
        v.col[i] = LimitColor(l, stale, i);
        if (v.known[i] && !stale && Alert(l) && (t / 5) % 2) v.col[i] = Mix(v.col[i], 0xFF0D0A1A, 0.45);
    }
    v.t = t;
    v.glow = max(0, min(200, I(L"glow")));
    v.bg = (u32)max(1, Backdrop() * 255 / 100);  // ganz durchsichtig wäre nicht mehr anklickbar
    v.ink = stale ? 0xFF8A92B8 : 0xFFE6EAFF;
    return v;
}
static void Paint(Fb& f, const Design& d, const View& v) {
    f.init(d.w, d.h);
    d.draw(f, v);
    if (g_busy && (v.t / 2) % 2) f.put(f.w - 3, 2, kWhite);
}

// Auf Bildschirmgröße bringen. Ganze Vielfache bleiben pixelgenau, dazwischen mischen nur die Ränder.
static void Scale(const Fb& f, u32* dst, int dw, int dh, int radius) {
    struct Span { int a; double w; };  // Anteil von Pixel a, der Rest gehört a + 1
    auto spans = [](int s, int d) {
        vector<Span> r((size_t)d);
        double k = (double)s / d;
        for (int i = 0; i < d; i++) {
            int a = min(s - 1, (int)(i * k + 1e-9));
            r[(size_t)i] = {a, a + 1 >= s ? 1 : max(0.0, min(1.0, (a + 1 - i * k) / k))};
        }
        return r;
    };
    vector<Span> X = spans(f.w, dw), Y = spans(f.h, dh);
    for (int y = 0; y < dh; y++)
        for (int x = 0; x < dw; x++) {
            Span h = X[(size_t)x], v = Y[(size_t)y];
            int a1 = min(f.w - 1, h.a + 1), b1 = min(f.h - 1, v.a + 1);
            u32 p[] = {f.p[(size_t)(v.a * f.w + h.a)], f.p[(size_t)(v.a * f.w + a1)], f.p[(size_t)(b1 * f.w + h.a)], f.p[(size_t)(b1 * f.w + a1)]};
            double q[] = {h.w * v.w, (1 - h.w) * v.w, h.w * (1 - v.w), (1 - h.w) * (1 - v.w)};
            u32 r = 0;
            for (int s = 0; s < 32; s += 8) {
                double c = 0;
                for (int k = 0; k < 4; k++) c += (p[k] >> s & 255) * q[k];
                r |= (u32)(c + 0.5) << s;
            }
            dst[y * dw + x] = r;
        }
    radius = max(0, min(radius, min(dw, dh) / 2));
    for (int y = 0; y < radius; y++)
        for (int x = 0; x < radius; x++) {
            double d = radius - hypot(radius - x - 0.5, radius - y - 0.5) + 0.5;
            if (d >= 1) continue;
            int a = d <= 0 ? 0 : (int)(d * 255);
            for (int k = 0; k < 4; k++) {
                u32& p = dst[(k & 1 ? dh - 1 - y : y) * dw + (k & 2 ? dw - 1 - x : x)];
                u32 r = 0;
                for (int s = 0; s < 32; s += 8) r |= (p >> s & 255) * (u32)a / 255 << s;
                p = r;
            }
        }
}
