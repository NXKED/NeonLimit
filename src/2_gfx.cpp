// ───────────────────────────── Grafik ─────────────────────────────

static u32 Alpha(u32 c, int a) { return (c & 0xFFFFFF) | (u32)a << 24; }

// Bild in Kunstpixeln, vormultipliziertes ARGB.
struct Fb {
    int w = 0, h = 0, cx0 = 0, cx1 = 0;
    vector<u32> p;
    void init(int W, int H) { w = W; h = H; cx0 = 0; cx1 = W; p.assign((size_t)(W * H), 0); }
    void clip(int a, int b) { cx0 = max(0, a); cx1 = min(w, b); }
    void put(int x, int y, u32 c) {  // c: nicht vormultipliziert
        if (x < cx0 || x >= cx1 || y < 0 || y >= h) return;
        u32 a = c >> 24;
        if (!a) return;
        u32& d = p[(size_t)(y * w + x)];
        if (a == 255) { d = c; return; }
        u32 r = 0, ia = 255 - a;
        for (int s = 0; s < 24; s += 8) r |= min<u32>(255, ((c >> s & 255) * a + (d >> s & 255) * ia) / 255) << s;
        d = r | min<u32>(255, a + (d >> 24) * ia / 255) << 24;
    }
    void add(int x, int y, u32 c, int a) {  // Licht aufaddieren, auf durchsichtigem Grund als Schein
        if (x < cx0 || x >= cx1 || y < 0 || y >= h || a <= 0) return;
        u32& d = p[(size_t)(y * w + x)];
        u32 da = d >> 24;
        da += (u32)min(a, 255) * (255 - da) / 255;
        u32 o = da << 24;
        for (int s = 0; s < 24; s += 8) o |= min<u32>(da, (d >> s & 255) + (c >> s & 255) * (u32)a / 255) << s;
        d = o;
    }
    void glow(double cx, double cy, double rx, double ry, u32 c, int a) {
        for (int y = (int)(cy - ry); y <= cy + ry; y++)
            for (int x = (int)(cx - rx); x <= cx + rx; x++) {
                double d = hypot((x - cx) / rx, (y - cy) / ry);
                if (d < 1) add(x, y, c, (int)(a * (1 - d) * (1 - d)));
            }
    }
    void rect(int x, int y, int W, int H, u32 c) {
        for (int j = y; j < y + H; j++)
            for (int i = x; i < x + W; i++) put(i, j, c);
    }
};
static u32 Shade(u32 c, double f) {
    u32 r = c & 0xFF000000;
    for (int s = 0; s < 24; s += 8) r |= (u32)min(255.0, max(0.0, (c >> s & 255) * f)) << s;
    return r;
}
static u32 Mix(u32 a, u32 b, double t) {
    u32 r = 0xFF000000;
    for (int s = 0; s < 24; s += 8) r |= (u32)((a >> s & 255) * (1 - t) + (b >> s & 255) * t) << s;
    return r;
}

// Text in Kunstpixeln. "Small Fonts" ist eine echte Windows-Pixelschrift.
struct TextMask { int w = 0, h = 0; vector<BYTE> m; };
static const TextMask& MaskText(const wstring& s) {
    static std::map<wstring, TextMask> cache;
    auto it = cache.find(s);
    if (it != cache.end()) return it->second;
    if (cache.size() > 400) cache.clear();
    TextMask t;
    HDC dc = CreateCompatibleDC(nullptr);
    HFONT font = CreateFontW(-8, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, NONANTIALIASED_QUALITY, 0, L"Small Fonts");
    HGDIOBJ of = SelectObject(dc, font);
    SIZE z{};
    GetTextExtentPoint32W(dc, s.c_str(), (int)s.size(), &z);
    t.w = max(1L, z.cx); t.h = max(1L, z.cy);
    BITMAPINFO bi{};
    bi.bmiHeader = {sizeof(BITMAPINFOHEADER), t.w, -t.h, 1, 32, BI_RGB, 0, 0, 0, 0, 0};
    void* bits = nullptr;
    HBITMAP bm = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    t.m.resize((size_t)(t.w * t.h));
    if (bm) {
        HGDIOBJ ob = SelectObject(dc, bm);
        SetTextColor(dc, 0xFFFFFF);
        SetBkColor(dc, 0);
        TextOutW(dc, 0, 0, s.c_str(), (int)s.size());
        GdiFlush();
        for (size_t i = 0; i < t.m.size(); i++) t.m[i] = (((u32*)bits)[i] & 0xFF) > 127;
        SelectObject(dc, ob);
        DeleteObject(bm);
    }
    SelectObject(dc, of);
    DeleteObject(font);
    DeleteDC(dc);
    return cache[s] = t;
}
