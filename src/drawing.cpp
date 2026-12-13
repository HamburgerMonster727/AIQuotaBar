#include "drawing.hpp"
#include <shlwapi.h>

namespace aqb {

const GlassPalette &glassPalette(bool dark) {
    static const GlassPalette night{
        Color(255, 24, 26, 32),   // deep
        Color(255, 30, 32, 39),   // mid
        Color(255, 44, 47, 56),   // surface
        Color(22, 255, 255, 255), // card
        Color(255, 244, 245, 248),// ink
        Color(255, 186, 190, 200),// secondary
        Color(255, 134, 140, 154),// muted
        Color(32, 255, 255, 255), // border
        Color(24, 255, 255, 255), // hover
        Color(36, 255, 255, 255), // active
        Color(255, 96, 165, 250), // accent
        Color(255, 251, 191, 36), // warn
        Color(255, 239, 68, 68),  // danger
        Color(255, 108, 112, 124) // thumb
    };
    static const GlassPalette light{
        Color(255, 240, 243, 248),// deep
        Color(255, 248, 250, 253),// mid
        Color(255, 255, 255, 255),// surface
        Color(196, 255, 255, 255),// card (crisp bright frosted white)
        Color(255, 16, 20, 28),   // ink (near-black, maximum contrast)
        Color(255, 48, 56, 72),   // secondary
        Color(255, 76, 86, 104),  // muted (crisp slate gray, clearly readable)
        Color(38, 15, 23, 42),    // border
        Color(20, 15, 23, 42),    // hover
        Color(36, 15, 23, 42),    // active
        Color(255, 37, 99, 235),  // accent
        Color(255, 180, 83, 9),   // warn
        Color(255, 185, 28, 28),  // danger
        Color(255, 164, 174, 190) // thumb
    };
    return dark ? night : light;
}

BackdropMode configureBackdrop(HWND window, bool dark) {
    BOOL night = dark ? TRUE : FALSE;
    DwmSetWindowAttribute(window, 20, &night, sizeof(night));
    COLORREF automatic = 0xffffffff;
    DwmSetWindowAttribute(window, 35, &automatic, sizeof(automatic));
    int corners = 2; // DWMWCP_ROUND
    DwmSetWindowAttribute(window, 33, &corners, sizeof(corners));

    BOOL comp = FALSE;
    HIGHCONTRASTW hc{sizeof(hc)};
    SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(hc), &hc, 0);
    SYSTEM_POWER_STATUS pwr{};
    bool batterySaver = GetSystemPowerStatus(&pwr) && (pwr.SystemStatusFlag != 0);
    bool avail = SUCCEEDED(DwmIsCompositionEnabled(&comp)) && comp && !(hc.dwFlags & HCF_HIGHCONTRASTON) && !batterySaver;
    bool transient = (GetWindowLongPtrW(window, GWL_EXSTYLE) & WS_EX_NOACTIVATE) != 0;

    int type = (avail && !transient) ? 3 : 1; // DWMSBT_TRANSIENTWINDOW (3)
    HRESULT sys = DwmSetWindowAttribute(window, 38, &type, sizeof(type));
    MARGINS margins = avail ? MARGINS{-1, -1, -1, -1} : MARGINS{};
    HRESULT frm = DwmExtendFrameIntoClientArea(window, &margins);
    if (avail && !transient && SUCCEEDED(sys) && SUCCEEDED(frm)) return BackdropMode::Acrylic;

    struct Accent { int state; int flags; DWORD color; int anim; }
        accent{avail ? (transient ? 4 : 3) : 0, 0, transient ? (dark ? 0xcc1c1e26u : 0xdcf8fafcu) : 0, 0};
    struct Attr { int attr; void *data; size_t size; } attr{19, &accent, sizeof(accent)};
    using SetComp = BOOL(WINAPI *)(HWND, Attr *);
    static auto fn = reinterpret_cast<SetComp>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetWindowCompositionAttribute"));
    if (fn && fn(window, &attr) && avail && SUCCEEDED(frm))
        return transient ? BackdropMode::Acrylic : BackdropMode::Blur;

    margins = {};
    DwmExtendFrameIntoClientArea(window, &margins);
    return BackdropMode::Solid;
}

void paintBackdrop(Graphics &g, const GlassPalette &colors, BackdropMode mode) {
    bool isLight = colors.mid.GetR() > 160;
    BYTE alpha = mode == BackdropMode::Solid ? 255
               : (mode == BackdropMode::Blur ? (isLight ? 220 : 185)
                                             : (isLight ? 190 : 0));
    g.Clear(Color(alpha, colors.mid.GetR(), colors.mid.GetG(), colors.mid.GetB()));
}

Surface::Surface(int w, int h) : width(std::max(1, w)), height(std::max(1, h)) {
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    dc = CreateCompatibleDC(nullptr);
    void *data = nullptr;
    dib = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &data, nullptr, 0);
    if (!dc || !dib) throw std::runtime_error("Cannot create drawing surface");
    pixels = static_cast<BYTE *>(data);
    old = SelectObject(dc, dib);
    bitmap = std::make_unique<Bitmap>(width, height, width * 4, PixelFormat32bppPARGB, pixels);
}

Surface::~Surface() {
    bitmap.reset();
    if (dc && old) SelectObject(dc, old);
    if (dib) DeleteObject(dib);
    if (dc) DeleteDC(dc);
}

void Surface::present(HWND window, int x, int y, bool move) {
    POINT dst{x, y}, src{0, 0};
    SIZE sz{width, height};
    BLENDFUNCTION bf{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    UpdateLayeredWindow(window, nullptr, move ? &dst : nullptr, &sz, dc, &src, 0, &bf, ULW_ALPHA);
}

void Surface::savePng(const fs::path &file) {
    CLSID png{0x557cf406, 0x1a04, 0x11d3, {0x9a, 0x73, 0x00, 0x00, 0xf8, 0x1e, 0xf3, 0x2e}};
    bitmap->Save(file.c_str(), &png, nullptr);
}

void roundPath(GraphicsPath &p, RectF r, float radius) {
    if (r.Width <= 0 || r.Height <= 0) return;
    float d = std::min({radius * 2.f, r.Width, r.Height});
    if (d <= 0.5f) { p.AddRectangle(r); return; }
    p.AddArc(r.X, r.Y, d, d, 180, 90);
    p.AddArc(r.GetRight() - d, r.Y, d, d, 270, 90);
    p.AddArc(r.GetRight() - d, r.GetBottom() - d, d, d, 0, 90);
    p.AddArc(r.X, r.GetBottom() - d, d, d, 90, 90);
    p.CloseFigure();
}

void fillRound(Graphics &g, RectF r, float radius, Color c) {
    GraphicsPath p;
    roundPath(p, r, radius);
    SolidBrush br(c);
    g.FillPath(&br, &p);
}

void drawPanel(Graphics &g, RectF bounds, float radius, Color fill, Color edge) {
    GraphicsPath p;
    roundPath(p, bounds, radius);
    SolidBrush br(fill);
    Pen pen(edge, 1.f);
    g.FillPath(&br, &p);
    g.DrawPath(&pen, &p);
}

static bool hasCjk(const std::wstring &t) {
    for (wchar_t c : t) if (c > 0x2FFF) return true;
    return false;
}

float measureUiText(Graphics &g, const std::wstring &text, float size, bool bold) {
    Font font(hasCjk(text) ? L"Microsoft YaHei UI" : L"Segoe UI", size,
              bold ? FontStyleBold : FontStyleRegular, UnitPixel);
    RectF b;
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    g.MeasureString(text.c_str(), -1, &font, PointF(0, 0), StringFormat::GenericTypographic(), &b);
    return b.Width;
}

void drawUiText(Graphics &g, const std::wstring &text, RectF area, float size, Color c,
                bool bold, bool centered, bool rightAlign) {
    FontFamily en(L"Segoe UI"), zh(L"Microsoft YaHei UI");
    FontFamily *f = (hasCjk(text) && zh.IsAvailable()) ? &zh : &en;
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    SolidBrush br(c);
    StringFormat fmt;
    fmt.SetFormatFlags(StringFormatFlagsNoWrap);
    fmt.SetLineAlignment(StringAlignmentCenter);
    fmt.SetAlignment(centered ? StringAlignmentCenter : (rightAlign ? StringAlignmentFar : StringAlignmentNear));
    fmt.SetTrimming(StringTrimmingEllipsisCharacter);
    for (float sz = size; sz >= 7.f; sz -= 0.5f) {
        Font font(f, sz, bold ? FontStyleBold : FontStyleRegular, UnitPixel);
        RectF m;
        g.MeasureString(text.c_str(), -1, &font, PointF(0, 0), &m);
        if (m.Width <= area.Width || sz <= 7.5f) {
            g.DrawString(text.c_str(), -1, &font, area, &fmt, &br);
            return;
        }
    }
}

static float measureTightText(Graphics &g, const std::wstring &text, float size, bool bold, bool cjk) {
    FontFamily en(L"Segoe UI"), zh(L"Microsoft YaHei UI");
    Font font(cjk ? &zh : &en, size, bold ? FontStyleBold : FontStyleRegular, UnitPixel);
    StringFormat fmt(StringFormat::GenericTypographic());
    fmt.SetFormatFlags(StringFormatFlagsNoWrap | StringFormatFlagsMeasureTrailingSpaces);
    RectF m;
    g.MeasureString(text.c_str(), -1, &font, PointF(0, 0), &fmt, &m);
    return m.Width;
}

static float glyphInkCenterY(const FontFamily &fam, float sizePx, bool bold, const wchar_t *sample) {
    GraphicsPath gp;
    gp.AddString(sample, -1, &fam, bold ? FontStyleBold : FontStyleRegular, sizePx,
                 PointF(0, 0), StringFormat::GenericTypographic());
    RectF ink;
    gp.GetBounds(&ink);
    return (ink.Height > 0.5f) ? (ink.Y + ink.Height * 0.5f) : (sizePx * 0.55f);
}

static void drawTightNumber(Graphics &g, const std::wstring &text, RectF area, float size, Color c,
                            bool bold, bool centered, bool cjk = false) {
    FontFamily en(L"Segoe UI"), zh(L"Microsoft YaHei UI");
    const FontFamily &fam = cjk ? zh : en;
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    SolidBrush br(c);
    StringFormat fmt(StringFormat::GenericTypographic());
    fmt.SetFormatFlags(StringFormatFlagsNoWrap | StringFormatFlagsMeasureTrailingSpaces);
    fmt.SetLineAlignment(StringAlignmentNear);
    fmt.SetAlignment(centered ? StringAlignmentCenter : StringAlignmentNear);
    fmt.SetTrimming(StringTrimmingNone);
    float centerY = area.Y + area.Height * 0.5f;
    for (float sz = size; sz >= 7.f; sz -= 0.5f) {
        Font font(&fam, sz, bold ? FontStyleBold : FontStyleRegular, UnitPixel);
        RectF m;
        g.MeasureString(text.c_str(), -1, &font, PointF(0, 0), &fmt, &m);
        if (m.Width <= area.Width + 0.5f || sz <= 7.5f) {
            float inkMid = glyphInkCenterY(fam, sz, bold, cjk ? L"余额今日" : L"0123456789%hd");
            g.DrawString(text.c_str(), -1, &font, RectF(area.X, centerY - inkMid, std::max(1.f, area.Width), sz * 2.f), &fmt, &br);
            return;
        }
    }
}

void drawGlyphText(Graphics &g, const std::wstring &text, RectF area, float size, Color c, bool bold) {
    FontFamily f(L"Segoe UI");
    SolidBrush br(c);
    GraphicsPath path;
    RectF ink;
    for (float sz = size; sz >= 5.f; sz -= 0.5f) {
        path.Reset();
        path.AddString(text.c_str(), -1, &f, bold ? FontStyleBold : FontStyleRegular, sz,
                       PointF(0, 0), StringFormat::GenericTypographic());
        path.GetBounds(&ink);
        if ((ink.Width <= area.Width && ink.Height <= area.Height) || sz <= 5.5f) break;
    }
    Matrix m;
    m.Translate(area.X + area.Width * 0.5f - ink.X - ink.Width * 0.5f,
                area.Y + area.Height * 0.5f - ink.Y - ink.Height * 0.5f);
    path.Transform(&m);
    g.FillPath(&br, &path);
}

// ============================================================================
// Official Embedded Brand Icons (Antigravity, Codex/OpenAI, DeepSeek)
// ============================================================================

namespace {
struct BrandIconCache {
    Bitmap *agy = nullptr;
    Bitmap *codexDark = nullptr;
    Bitmap *codexLight = nullptr;
    Bitmap *deepseek = nullptr;
    Bitmap *mimo = nullptr;
    Bitmap *minimax = nullptr;
    Bitmap *scratchBmp = nullptr;
    Graphics *scratchGr = nullptr;
    bool loaded = false;
};
BrandIconCache gBrandIcons;

Bitmap *loadEmbeddedPng(UINT resId) {
    HMODULE mod = GetModuleHandleW(nullptr);
    HRSRC hr = FindResourceW(mod, MAKEINTRESOURCEW(resId), RT_RCDATA);
    if (!hr) return nullptr;
    DWORD sz = SizeofResource(mod, hr);
    HGLOBAL hg = LoadResource(mod, hr);
    if (!hg || sz == 0) return nullptr;
    const BYTE *data = static_cast<const BYTE *>(LockResource(hg));
    if (!data) return nullptr;
    IStream *stm = SHCreateMemStream(data, sz);
    if (!stm) return nullptr;
    std::unique_ptr<Bitmap> decoded(Bitmap::FromStream(stm));
    stm->Release();
    if (!decoded || decoded->GetLastStatus() != Ok) return nullptr;
    UINT w = decoded->GetWidth(), h = decoded->GetHeight();
    if (!w || !h) return nullptr;
    auto *copy = new Bitmap(int(w), int(h), PixelFormat32bppPARGB);
    Graphics cg(copy);
    cg.Clear(Color(0, 0, 0, 0));
    cg.SetInterpolationMode(InterpolationModeHighQualityBicubic);
    cg.DrawImage(decoded.get(), 0, 0, int(w), int(h));
    return copy;
}

void ensureBrandIcons() {
    if (gBrandIcons.loaded) return;
    gBrandIcons.loaded = true;
    gBrandIcons.agy = loadEmbeddedPng(101);
    gBrandIcons.codexDark = loadEmbeddedPng(102);
    gBrandIcons.codexLight = loadEmbeddedPng(103);
    gBrandIcons.deepseek = loadEmbeddedPng(104);
    gBrandIcons.mimo = loadEmbeddedPng(105);
    gBrandIcons.minimax = loadEmbeddedPng(106);
}

void drawCachedIcon(Graphics &g, Bitmap *bmp, RectF b, bool active) {
    if (!bmp) return;
    auto prevInterp = g.GetInterpolationMode();
    auto prevOffset = g.GetPixelOffsetMode();
    g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
    g.SetPixelOffsetMode(PixelOffsetModeHighQuality);
    if (active) {
        g.DrawImage(bmp, b);
    } else {
        ColorMatrix cm{{{1,0,0,0,0}, {0,1,0,0,0}, {0,0,1,0,0}, {0,0,0,0.36f,0}, {0,0,0,0,1}}};
        ImageAttributes ia;
        ia.SetColorMatrix(&cm);
        g.DrawImage(bmp, b, 0, 0, float(bmp->GetWidth()), float(bmp->GetHeight()), UnitPixel, &ia);
    }
    g.SetInterpolationMode(prevInterp);
    g.SetPixelOffsetMode(prevOffset);
}
} // namespace

void releaseBrandIcons() {
    delete gBrandIcons.agy; gBrandIcons.agy = nullptr;
    delete gBrandIcons.codexDark; gBrandIcons.codexDark = nullptr;
    delete gBrandIcons.codexLight; gBrandIcons.codexLight = nullptr;
    delete gBrandIcons.deepseek; gBrandIcons.deepseek = nullptr;
    delete gBrandIcons.mimo; gBrandIcons.mimo = nullptr;
    delete gBrandIcons.minimax; gBrandIcons.minimax = nullptr;
    delete gBrandIcons.scratchGr; gBrandIcons.scratchGr = nullptr;
    delete gBrandIcons.scratchBmp; gBrandIcons.scratchBmp = nullptr;
    gBrandIcons.loaded = false;
}

void drawAgyGlyph(Graphics &g, RectF b, bool active, bool /*lightBg*/) {
    ensureBrandIcons();
    drawCachedIcon(g, gBrandIcons.agy, b, active);
}

void drawCodexGlyph(Graphics &g, RectF b, bool active, bool lightBg) {
    ensureBrandIcons();
    drawCachedIcon(g, lightBg ? gBrandIcons.codexLight : gBrandIcons.codexDark, b, active);
}

void drawDeepSeekGlyph(Graphics &g, RectF b, bool active, bool /*lightBg*/) {
    ensureBrandIcons();
    drawCachedIcon(g, gBrandIcons.deepseek, b, active);
}

void drawMiMoGlyph(Graphics &g, RectF b, bool active, bool /*lightBg*/) {
    ensureBrandIcons();
    drawCachedIcon(g, gBrandIcons.mimo, b, active);
}

void drawMiniMaxGlyph(Graphics &g, RectF b, bool active, bool /*lightBg*/) {
    ensureBrandIcons();
    drawCachedIcon(g, gBrandIcons.minimax, b, active);
}

// ============================================================================
// Taskbar 7-Style Renderer & 3-in-1 Merged Capsule
// ============================================================================

static Color slotAccentColor(const std::string &hex, bool /*is5h*/, const std::optional<WindowQuota> & /*q*/,
                             bool /*warnColoring*/, bool stale) {
    if (stale) return Color(255, 130, 136, 148);
    return parseColor(hex, Color(255, 96, 165, 250));
}

static Color warnAlertColor(bool critical, bool light) {
    if (critical) return light ? Color(255, 220, 38, 38) : Color(255, 248, 113, 113); // #DC2626 / #F87171
    return light ? Color(255, 217, 119, 6) : Color(255, 251, 191, 36);               // #D97706 / #FBBF24
}

static std::optional<Color> thresholdValueColor(double val, double threshold, bool warnColoring, bool light) {
    if (!warnColoring) return std::nullopt;
    if (val <= 0.0001) return warnAlertColor(true, light);
    if (val <= threshold + 0.0001) return warnAlertColor(false, light);
    return std::nullopt;
}

static void drawProgressOutline(Graphics &g, GraphicsPath &path, Color track, Color accent, float width, double fill) {
    Pen base(track, width);
    base.SetLineJoin(LineJoinRound);
    g.DrawPath(&base, &path);
    if (fill <= 0) return;
    path.Flatten(nullptr, 0.1f);
    int cnt = path.GetPointCount();
    if (cnt < 2) return;
    std::vector<PointF> pts(cnt);
    path.GetPathPoints(pts.data(), cnt);
    pts.push_back(pts.front());
    auto dist = [](PointF a, PointF b) { return std::hypot(b.X - a.X, b.Y - a.Y); };
    float total = 0;
    for (size_t i = 1; i < pts.size(); ++i) total += dist(pts[i - 1], pts[i]);
    float left = total * float(std::clamp(fill, 0.0, 100.0) / 100.0);
    Pen pen(accent, width);
    pen.SetStartCap(LineCapRound);
    pen.SetEndCap(LineCapRound);
    for (size_t i = 1; i < pts.size() && left > 0; ++i) {
        float seg = dist(pts[i - 1], pts[i]);
        if (seg < 0.001f) continue;
        float t = std::min(1.f, left / seg);
        g.DrawLine(&pen, pts[i - 1], PointF(pts[i - 1].X + (pts[i].X - pts[i - 1].X) * t,
                                            pts[i - 1].Y + (pts[i].Y - pts[i - 1].Y) * t));
        left -= seg;
    }
}

struct QuotaSlot {
    bool is5h = true;
    std::optional<WindowQuota> q;
    Color accent;
    double progress = 1.0;
    double lowThreshold = 20.0;
};

static Graphics &measureScratchGraphics() {
    if (!gBrandIcons.scratchBmp) {
        gBrandIcons.scratchBmp = new Bitmap(4, 4, PixelFormat32bppPARGB);
        gBrandIcons.scratchGr = new Graphics(gBrandIcons.scratchBmp);
        gBrandIcons.scratchGr->SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    }
    return *gBrandIcons.scratchGr;
}

static float measureSlotActualWidth(Graphics &g, const std::string &style, const std::wstring &numStr, float sc) {
    if (style == "outlined") return 28.f * sc;
    float numW = std::ceil(measureTightText(g, numStr, 13.5f * sc, true, false)) + 1.5f * sc;
    if (style == "badges") return 20.5f * sc + 4.5f * sc + numW;
    if (style == "ticks") return 19.f * sc + 3.5f * sc + numW;
    if (style == "gauges") return 19.5f * sc + 4.5f * sc + numW;
    if (style == "side") return 3.f * sc + 4.f * sc + numW;
    return std::max(24.f * sc, numW); // underline, plain
}

static void drawQuotaSlots(Graphics &g, RectF area, const std::vector<QuotaSlot> &slots,
                           const Settings &s, bool light, bool stale) {
    if (slots.empty()) return;
    float sc = area.Height / 30.f;
    float slotGap = 7.f * sc;
    const auto &pref = s.pref();
    Color track = light ? Color(255, 190, 198, 210) : Color(255, 76, 84, 100);
    Color ink = light ? Color(255, 28, 30, 36) : Color(255, 245, 246, 250);

    float curX = area.X;
    for (size_t i = 0; i < slots.size(); ++i) {
        if (i > 0) curX += slotGap;
        const auto &sl = slots[i];
        double numProg = (s.style == "plain" && pref.animate) ? sl.progress : 1.0;
        std::wstring numStr = numberLabel(sl.q, pref.percent, numProg);
        float w = measureSlotActualWidth(g, s.style, numStr, sc);
        double fill = sl.q ? (pref.remaining ? sl.q->remaining : 100.0) * (pref.animate ? sl.progress : 1.0) : 0.0;
        RectF cell(curX, area.Y + 1.f * sc, w, area.Height - 2.f * sc);
        RectF txt = cell;
        Color acc = sl.accent;
        std::optional<Color> warnInk = (!stale && sl.q)
            ? thresholdValueColor(sl.q->remaining, sl.lowThreshold, s.warnColoring, light)
            : std::nullopt;
        Color numInk = stale ? acc : warnInk.value_or(ink);
        curX += w;

        if (s.style == "gauges") {
            float d = 19.5f * sc;
            RectF ring(cell.X, cell.Y + (cell.Height - d) * 0.5f, d, d);
            Pen base(track, 2.3f * sc), pen(acc, 2.3f * sc);
            pen.SetStartCap(LineCapRound); pen.SetEndCap(LineCapRound);
            g.DrawEllipse(&base, ring);
            if (fill > 0) g.DrawArc(&pen, ring, -90.f, float(fill * 3.6));
            if (s.letters)
                drawGlyphText(g, sl.is5h ? L"H" : L"W",
                              RectF(ring.X + 3 * sc, ring.Y + 3 * sc, ring.Width - 6 * sc, ring.Height - 6 * sc),
                              9.5f * sc, stale ? acc : ink, true);
            txt = RectF(ring.GetRight() + 4.5f * sc, cell.Y, std::max(1.f, cell.GetRight() - ring.GetRight() - 4.5f * sc), cell.Height);
            drawTightNumber(g, numStr, txt, 13.5f * sc, numInk, true, false);
            continue;
        }
        if (s.style == "outlined") {
            float d = std::max(1.f, std::min(cell.Width, cell.Height) - 2.f * sc);
            RectF ring(cell.X + (cell.Width - d) * 0.5f, cell.Y + (cell.Height - d) * 0.5f, d, d);
            Pen base(track, 2.f * sc), pen(acc, 2.f * sc);
            g.DrawEllipse(&base, ring);
            if (fill > 0) g.DrawArc(&pen, ring, -90.f, float(fill * 3.6));
            drawGlyphText(g, numStr,
                          RectF(ring.X + 2.5f * sc, ring.Y + 2.5f * sc, ring.Width - 5 * sc, ring.Height - 5 * sc),
                          10.5f * sc, numInk, true);
            continue;
        }
        if (s.style == "badges" || s.style == "ticks") {
            float tagH = 16.f * sc;
            float tagY = cell.Y + (cell.Height - (s.style == "ticks" ? 4.f * sc : 0.f) - tagH) * 0.5f;
            float tagW = (s.style == "badges" ? 20.5f : 19.f) * sc;
            RectF tag(cell.X, tagY, tagW, tagH);
            if (s.style == "badges") {
                GraphicsPath gp;
                roundPath(gp, tag, 3.5f * sc);
                drawProgressOutline(g, gp, track, acc, 1.8f * sc, fill);
            }
            drawTightNumber(g, sl.is5h ? L"5h" : L"7d", tag, 10.f * sc, acc, true, true);
            float gapX = (s.style == "badges" ? 4.5f : 3.5f) * sc;
            txt = RectF(tag.GetRight() + gapX, cell.Y, std::max(1.f, cell.GetRight() - tag.GetRight() - gapX), cell.Height);
        }
        if (s.style == "underline" || s.style == "ticks") {
            RectF line(cell.X, cell.GetBottom() - 3.f * sc, cell.Width, 2.6f * sc);
            fillRound(g, line, 1.3f * sc, track);
            if (fill > 0)
                fillRound(g, RectF(line.X, line.Y, std::max(2.f * sc, line.Width * float(fill / 100.0)), line.Height), 1.3f * sc, acc);
            txt.Height -= 4.f * sc;
        }
        if (s.style == "side") {
            RectF bar(cell.X, cell.Y + 3.f * sc, 3.f * sc, cell.Height - 6.f * sc);
            fillRound(g, bar, 1.5f * sc, track);
            if (fill > 0) {
                float fh = std::max(2.f * sc, bar.Height * float(fill / 100.0));
                fillRound(g, RectF(bar.X, bar.GetBottom() - fh, bar.Width, fh), 1.5f * sc, acc);
            }
            txt = RectF(bar.GetRight() + 4.f * sc, cell.Y, std::max(1.f, cell.GetRight() - bar.GetRight() - 4.f * sc), cell.Height);
        }

        Color numCol = stale ? acc : (warnInk ? *warnInk : (s.style == "plain" ? acc : ink));
        drawTightNumber(g, numStr, txt, 13.5f * sc, numCol, true,
                        s.style == "underline" || s.style == "plain");
    }
}

static float measurePieceWidthF(Graphics &g, BarKind piece, const Settings &s, const AgyState &agy,
                                const CodexState &cdx, const MiniMaxState &mmx, const DeepSeekState &dsh, const MiMoState &mimo, float sc) {
    if (piece == BarKind::DeepSeek || piece == BarKind::MiMo) {
        bool showIc = s.showBrandIcons;
        float iconW = showIc ? (16.f + 6.f) * sc : 0.f;
        std::wstring v1, v2;
        if (piece == BarKind::DeepSeek) {
            auto cur = dsh.currency();
            auto bcur = dsh.billingCurrency();
            v1 = moneyLabel(dsh.primaryBalance(), cur);
            v2 = moneyLabel(dsh.todayCost(bcur), bcur);
        } else {
            auto cur = mimo.displayCurrency();
            v1 = moneyLabel(mimo.totalAvailable, cur);
            v2 = moneyLabel(mimo.todayCost, cur);
        }
        float valFontSz = 12.4f * sc;
        float lblFontSz = 10.6f * sc; // CJK em-square fills ~100% vs Latin digits ~80%, visually matches 12.4px digits
        float lblW = std::ceil(std::max(measureTightText(g, L"余额", lblFontSz, true, true),
                                        measureTightText(g, L"今日", lblFontSz, true, true)));
        float valW = std::ceil(std::max(measureTightText(g, v1, valFontSz, true, false),
                                        measureTightText(g, v2, valFontSz, true, false))) + 1.5f * sc;
        return iconW + lblW + 4.f * sc + valW;
    }

    float iconW = s.showBrandIcons ? (16.f + 6.f) * sc : 0.f;
    bool pct = s.pref().percent;
    std::vector<std::wstring> nums;
    if (piece == BarKind::Agy) {
        if (s.agyShow5h) nums.push_back(numberLabel(agy.gemini5h, pct));
        if (s.agyShow7d) nums.push_back(numberLabel(agy.gemini7d, pct));
        if (nums.empty()) nums.push_back(numberLabel(agy.gemini5h, pct));
    } else if (piece == BarKind::MiniMax) {
        if (s.mmxShow5h && !mmx.weekOnlyPlan()) nums.push_back(numberLabel(mmx.hour, pct));
        if (s.mmxShow7d) nums.push_back(numberLabel(mmx.week, pct));
        if (nums.empty()) nums.push_back(numberLabel(mmx.week ? mmx.week : mmx.hour, pct));
    } else {
        if (s.cdxHourVisible(cdx)) nums.push_back(numberLabel(cdx.hour, pct));
        if (s.cdxWeekVisible(cdx)) nums.push_back(numberLabel(cdx.week, pct));
        if (nums.empty()) nums.push_back(numberLabel(cdx.week, pct));
    }
    float total = iconW;
    for (size_t i = 0; i < nums.size(); ++i) {
        if (i > 0) total += 7.f * sc;
        total += measureSlotActualWidth(g, s.style, nums[i], sc);
    }
    return total;
}

WidgetLayout measureBarWidget(BarKind kind, const Settings &s, const AgyState &agy,
                              const CodexState &cdx, const MiniMaxState &mmx, const DeepSeekState &dsh, const MiMoState &mimo,
                              int dpi, int taskbarHeight) {
    double scale = s.scale * dpi / 96.0;
    int maxH = std::max(24, taskbarHeight - 6);
    int h = std::min(maxH, std::max(26, int(std::lround(32.0 * scale))));
    float sc = float(h - 2) / 30.f;
    float padX = 16.f * sc;  // 8px left + 8px right symmetric outer padding
    float divW = 19.f * sc;  // 9px left + 1px divider + 9px right symmetric inter-module gap
    Graphics &mg = measureScratchGraphics();

    if (kind != BarKind::Merged) {
        int w = int(std::ceil(padX + measurePieceWidthF(mg, kind, s, agy, cdx, mmx, dsh, mimo, sc)));
        return {std::max(36, w), h};
    }

    auto active = s.orderedActiveBars();

    float totalW = padX;
    for (size_t i = 0; i < active.size(); ++i) {
        if (i > 0) totalW += divW;
        totalW += measurePieceWidthF(mg, active[i], s, agy, cdx, mmx, dsh, mimo, sc);
    }
    return {std::max(44, int(std::ceil(totalW))), h};
}

static void drawInkAlignedText(Graphics &g, const std::wstring &text, float x, float centerY, float maxW,
                               const FontFamily &fam, float sizePx, Color c, bool bold, float inkMidY) {
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    Font font(&fam, sizePx, bold ? FontStyleBold : FontStyleRegular, UnitPixel);
    SolidBrush br(c);
    StringFormat fmt(StringFormat::GenericTypographic());
    fmt.SetFormatFlags(StringFormatFlagsNoWrap | StringFormatFlagsMeasureTrailingSpaces);
    fmt.SetAlignment(StringAlignmentNear);
    fmt.SetLineAlignment(StringAlignmentNear);
    fmt.SetTrimming(StringTrimmingNone);
    g.DrawString(text.c_str(), -1, &font, RectF(x, centerY - inkMidY, std::max(1.f, maxW), sizePx * 2.f), &fmt, &br);
}

static void drawDualMoneyBlock(Graphics &g, float x, RectF area, float sc, bool light,
                               const std::wstring &valTop, const std::wstring &valBot,
                               std::optional<Color> topValColor = std::nullopt) {
    Color ink = light ? Color(255, 18, 22, 30) : Color(255, 250, 252, 255);
    Color sub = light ? Color(255, 58, 66, 82) : Color(255, 212, 218, 232);
    Color topValInk = topValColor.value_or(ink);
    float valFontSz = 12.4f * sc;
    float lblFontSz = 10.6f * sc;
    FontFamily zh(L"Microsoft YaHei UI"), en(L"Segoe UI");
    float lblMid = glyphInkCenterY(zh, lblFontSz, true, L"余额今日");
    float valMid = glyphInkCenterY(en, valFontSz, true, L"¥0123456789.");

    float row1Cy = area.Y + area.Height * 0.27f;
    float row2Cy = area.Y + area.Height * 0.73f;
    float labelW = std::ceil(std::max(measureTightText(g, L"余额", lblFontSz, true, true),
                                      measureTightText(g, L"今日", lblFontSz, true, true)));
    float valX = x + labelW + 4.f * sc;
    float valW = std::max(1.f, area.GetRight() - valX);

    drawInkAlignedText(g, L"余额", x, row1Cy, labelW + 2.f, zh, lblFontSz, ink, true, lblMid);
    drawInkAlignedText(g, valTop, valX, row1Cy, valW + 2.f, en, valFontSz, topValInk, true, valMid);
    drawInkAlignedText(g, L"今日", x, row2Cy, labelW + 2.f, zh, lblFontSz, sub, true, lblMid);
    drawInkAlignedText(g, valBot, valX, row2Cy, valW + 2.f, en, valFontSz, sub, true, valMid);
}

static void drawSinglePiece(Graphics &g, BarKind piece, RectF area, const Settings &s,
                            const AgyState &agy, const CodexState &cdx, const MiniMaxState &mmx, const DeepSeekState &dsh, const MiMoState &mimo,
                            const SlotAnim &anim, int64_t nowMs, bool light) {
    float sc = area.Height / 30.f;
    float x = area.X;

    if (piece == BarKind::DeepSeek) {
        if (s.showBrandIcons) {
            float gs = 16.f * sc;
            drawDeepSeekGlyph(g, RectF(x, area.Y + (area.Height - gs) * 0.5f, gs, gs), true, light);
            x += gs + 6.f * sc;
        }
        auto cur = dsh.currency();
        auto bcur = dsh.billingCurrency();
        auto bal = dsh.primaryBalance();
        std::optional<Color> balColor = bal
            ? thresholdValueColor(double(*bal) / double(MoneyScale), s.notifyDshLowThreshold, s.warnColoring, light)
            : std::nullopt;
        drawDualMoneyBlock(g, x, area, sc, light, moneyLabel(bal, cur), moneyLabel(dsh.todayCost(bcur), bcur), balColor);
        return;
    }

    if (piece == BarKind::MiMo) {
        if (s.showBrandIcons) {
            float gs = 16.f * sc;
            drawMiMoGlyph(g, RectF(x, area.Y + (area.Height - gs) * 0.5f, gs, gs), true, light);
            x += gs + 6.f * sc;
        }
        auto cur = mimo.displayCurrency();
        std::optional<Color> balColor = mimo.totalAvailable
            ? thresholdValueColor(double(*mimo.totalAvailable) / double(MoneyScale), s.notifyMimoLowThreshold, s.warnColoring, light)
            : std::nullopt;
        drawDualMoneyBlock(g, x, area, sc, light, moneyLabel(mimo.totalAvailable, cur), moneyLabel(mimo.todayCost, cur), balColor);
        return;
    }

    if (s.showBrandIcons) {
        float gs = 16.f * sc;
        RectF gr(x, area.Y + (area.Height - gs) * 0.5f, gs, gs);
        if (piece == BarKind::Agy) drawAgyGlyph(g, gr, true, light);
        else if (piece == BarKind::MiniMax) drawMiniMaxGlyph(g, gr, true, light);
        else drawCodexGlyph(g, gr, true, light);
        x += gs + 6.f * sc;
    }

    std::vector<QuotaSlot> slots;
    bool stale = false;
    if (piece == BarKind::Agy) {
        stale = agy.stale(s.agyInterval);
        if (s.agyShow5h)
            slots.push_back({true, agy.gemini5h, slotAccentColor(s.agy5hColor, true, agy.gemini5h, s.warnColoring, stale),
                             anim.progress(anim.agy5hStart, nowMs), double(s.notifyAgyLow5hThreshold)});
        if (s.agyShow7d)
            slots.push_back({false, agy.gemini7d, slotAccentColor(s.agy7dColor, false, agy.gemini7d, s.warnColoring, stale),
                             anim.progress(anim.agy7dStart, nowMs), double(s.notifyAgyLow7dThreshold)});
    } else if (piece == BarKind::MiniMax) {
        stale = mmx.stale(s.mmxInterval);
        if (s.mmxShow5h && !mmx.weekOnlyPlan())
            slots.push_back({true, mmx.hour, slotAccentColor(s.mmx5hColor, true, mmx.hour, s.warnColoring, stale),
                             anim.progress(anim.mmx5hStart, nowMs), double(s.notifyMmxLow5hThreshold)});
        if (s.mmxShow7d)
            slots.push_back({false, mmx.week, slotAccentColor(s.mmx7dColor, false, mmx.week, s.warnColoring, stale),
                             anim.progress(anim.mmx7dStart, nowMs), double(s.notifyMmxLow7dThreshold)});
        if (slots.empty())
            slots.push_back({false, mmx.week ? mmx.week : mmx.hour, slotAccentColor(s.mmx7dColor, false, mmx.week, s.warnColoring, stale),
                             anim.progress(anim.mmx7dStart, nowMs), double(s.notifyMmxLow7dThreshold)});
    } else {
        stale = cdx.stale(s.cdxInterval);
        if (s.cdxHourVisible(cdx))
            slots.push_back({true, cdx.hour, slotAccentColor(s.cdx5hColor, true, cdx.hour, s.warnColoring, stale),
                             anim.progress(anim.cdx5hStart, nowMs), double(s.notifyCdxLow5hThreshold)});
        if (s.cdxWeekVisible(cdx))
            slots.push_back({false, cdx.week, slotAccentColor(s.cdx7dColor, false, cdx.week, s.warnColoring, stale),
                             anim.progress(anim.cdx7dStart, nowMs), double(s.notifyCdxLow7dThreshold)});
    }
    drawQuotaSlots(g, RectF(x, area.Y, std::max(1.f, area.GetRight() - x), area.Height), slots, s, light, stale);
}

void paintBarWidget(Surface &surf, BarKind kind, const Settings &s,
                    const AgyState &agy, const CodexState &cdx, const MiniMaxState &mmx, const DeepSeekState &dsh, const MiMoState &mimo,
                    const SlotAnim &anim, int64_t nowMs, int /*dpi*/, bool hover, bool previewMode) {
    Graphics g(surf.bitmap.get());
    g.Clear(Color(1, 0, 0, 0)); // alpha=1 ensures Win32 hit-testing across full widget rect
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);

    bool sysLight = previewMode ? !s.effectiveDark() : systemLightTheme();
    bool lightInk = (s.backgroundOpacity >= 52) ? !s.effectiveDark() : sysLight;

    int bgAlpha = (255 * s.backgroundOpacity + 50) / 100;
    if (hover) bgAlpha = std::max(bgAlpha, lightInk ? 96 : 68);
    if (bgAlpha > 0) {
        Color tint = glassPalette(s.effectiveDark()).surface;
        RectF r(0.5f, 0.5f, float(surf.width) - 1.f, float(surf.height) - 1.f);
        fillRound(g, r, std::min(7.f, r.Height * 0.22f), Color(BYTE(bgAlpha), tint.GetR(), tint.GetG(), tint.GetB()));
        if (hover) {
            Pen rim(Color(42, 255, 255, 255), 1.f);
            GraphicsPath gp; roundPath(gp, r, std::min(7.f, r.Height * 0.22f));
            g.DrawPath(&rim, &gp);
        }
    }

    auto renderContent = [&](Graphics &tg) {
        float innerH = float(surf.height) - 2.f;
        float sc = innerH / 30.f;
        float pad = 8.f * sc;
        float divW = 19.f * sc; // 9px left + 1px divider + 9px right symmetric spacing

        if (kind != BarKind::Merged) {
            drawSinglePiece(tg, kind, RectF(pad, 1.f, float(surf.width) - 2.f * pad, innerH),
                            s, agy, cdx, mmx, dsh, mimo, anim, nowMs, lightInk);
            return;
        }
        auto active = s.orderedActiveBars();

        float cx = pad;
        Pen divPen(lightInk ? Color(55, 30, 41, 59) : Color(55, 255, 255, 255), 1.f);
        for (size_t i = 0; i < active.size(); ++i) {
            if (i > 0) {
                float dx = cx + divW * 0.5f;
                tg.DrawLine(&divPen, dx, float(surf.height) * 0.22f, dx, float(surf.height) * 0.78f);
                cx += divW;
            }
            float pw = measurePieceWidthF(tg, active[i], s, agy, cdx, mmx, dsh, mimo, sc);
            drawSinglePiece(tg, active[i], RectF(cx, 1.f, pw, innerH), s, agy, cdx, mmx, dsh, mimo, anim, nowMs, lightInk);
            cx += pw;
        }
    };

    if (s.iconOpacity >= 100) {
        renderContent(g);
    } else {
        Surface layer(surf.width, surf.height);
        {
            Graphics lg(layer.bitmap.get());
            lg.Clear(Color(0, 0, 0, 0));
            lg.SetSmoothingMode(SmoothingModeAntiAlias);
            renderContent(lg);
        }
        ColorMatrix cm{{{1,0,0,0,0},{0,1,0,0,0},{0,0,1,0,0},{0,0,0, s.iconOpacity / 100.f, 0},{0,0,0,0,1}}};
        ImageAttributes ia;
        ia.SetColorMatrix(&cm);
        g.DrawImage(layer.bitmap.get(), RectF(0, 0, float(surf.width), float(surf.height)),
                    0, 0, float(surf.width), float(surf.height), UnitPixel, &ia);
    }
}

// ============================================================================
// Interactive Acrylic Flyout Card (Quick Controls + 3 Platforms + DSH Scroll)
// ============================================================================

static Color readableAccent(Color c, bool dark) {
    if (dark) return c;
    double lum = (0.299 * c.GetR() + 0.587 * c.GetG() + 0.114 * c.GetB()) / 255.0;
    if (lum <= 0.46) return c;
    double f = 0.46 / lum;
    return Color(c.GetA(),
                 BYTE(std::clamp(int(std::lround(c.GetR() * f)), 0, 255)),
                 BYTE(std::clamp(int(std::lround(c.GetG() * f)), 0, 255)),
                 BYTE(std::clamp(int(std::lround(c.GetB() * f)), 0, 255)));
}

static void drawProgressBar(Graphics &g, RectF r, double pct, Color track, Color fill) {
    fillRound(g, r, r.Height * 0.5f, track);
    if (pct > 0) {
        float w = std::max(r.Height, r.Width * float(std::clamp(pct, 0.0, 100.0) / 100.0));
        fillRound(g, RectF(r.X, r.Y, std::min(r.Width, w), r.Height), r.Height * 0.5f, fill);
    }
}

static std::wstring fmtQuotaDelta(double v) {
    int iv = int(std::lround(v));
    return iv > 0 ? (L"-" + std::to_wstring(iv) + L"%") : L"0%";
}

static std::wstring fmtDayQuotaDetailPrefix(const std::wstring &dayLabel) {
    if (!dayLabel.empty() && dayLabel.back() < 128) return dayLabel + L" 额度明细";
    return dayLabel + L"额度明细";
}

static int localDetailAreaHeight(bool expanded, bool isTokens, const LocalPlatformStats &stats, int selectedDay,
                                 bool isAgy, double fScale) {
    if (!expanded) return 0;
    auto px = [&](double v) { return int(std::lround(v * fScale)); };
    if (!isTokens) {
        // Quota% mode: 2 unified 3-slot cards for AGY (Gemini/Claude), 1 card for Codex/MiniMax
        return px(16 + (isAgy ? 80 : 44));
    }
    const auto &models = (selectedDay >= 0 && selectedDay < 7)
        ? stats.days30[size_t(23 + selectedDay)].models
        : stats.models7;
    return px(16 + std::min<int>(108, std::max<int>(38, int(models.size()) * 36)));
}

FlyoutMetrics measureFlyout(BarKind focusedKind, const Settings &s,
                            const AgyState &agy, const CodexState &cdx, const MiniMaxState & /*mmx*/,
                            const DeepSeekState &dsh, const MiMoState &mimo,
                            const LocalPlatformStats &agyStats, const LocalPlatformStats &cdxStats,
                            const LocalPlatformStats &mmxStats,
                            const FlyoutViewState &vs, int dpi, int maxWorkHeight) {
    double fScale = std::clamp(s.flyoutScale, 0.7, 1.4) * dpi / 96.0;
    auto px = [&](double v) { return int(std::lround(v * fScale)); };
    bool showAll = (focusedKind == BarKind::Merged);
    bool showAgy = showAll ? s.agyEnabled : (focusedKind == BarKind::Agy);
    bool showCdx = showAll ? s.cdxEnabled : (focusedKind == BarKind::Codex);
    bool showMmx = showAll ? s.mmxEnabled : (focusedKind == BarKind::MiniMax);
    bool showDsh = showAll ? s.dshEnabled : (focusedKind == BarKind::DeepSeek);
    bool showMimo = showAll ? s.mimoEnabled : (focusedKind == BarKind::MiMo);

    int h = px(14 + 34 + 10); // top padding + quick-control strip + divider
    if (vs.showGuardToast) h += px(28);

    if (showAgy) {
        bool hasClaude = agy.claude5h.has_value() || agy.claude7d.has_value();
        int rows = s.flyoutGrid ? (hasClaude ? 2 : 1) : (int(agy.gemini5h.has_value()) + int(agy.gemini7d.has_value()) + int(agy.claude5h.has_value()) + int(agy.claude7d.has_value()));
        rows = std::max(1, rows);
        int baseH = px(34 + rows * (s.flyoutGrid ? 48 : 34) + 12);
        if (s.agyShowStats) {
            bool expanded = (!showAll) || s.agyDetailOpen;
            bool isTok = (s.agyStatsMetric != "pct");
            baseH += px(72) + localDetailAreaHeight(expanded, isTok, agyStats, vs.agySelectedDay, true, fScale);
        }
        h += baseH;
    }
    if (showCdx) {
        bool hasResetRow = s.cdxShowResetCards && cdx.resetCards.availableCount > 0 && cdx.resetCards.hasExpiryField && cdx.resetCards.nearestExpiresAt > 0;
        int baseH = px(34 + 48 + (hasResetRow ? 24 : 0) + 12);
        if (s.cdxShowStats) {
            bool expanded = (!showAll) || s.cdxDetailOpen;
            bool isTok = (s.cdxStatsMetric != "pct");
            baseH += px(72) + localDetailAreaHeight(expanded, isTok, cdxStats, vs.cdxSelectedDay, false, fScale);
        }
        h += baseH;
    }
    if (showMmx) {
        int baseH = px(34 + 48 + 12);
        if (s.mmxShowStats) {
            bool expanded = (!showAll) || s.mmxDetailOpen;
            baseH += px(72) + localDetailAreaHeight(expanded, false, mmxStats, vs.mmxSelectedDay, false, fScale);
        }
        h += baseH;
    }
    if (showDsh) {
        bool expanded = (!showAll) || s.dshDetailOpen;
        const auto &rows = (vs.dshSelectedDay >= 0 && vs.dshSelectedDay < 7) ? dsh.modelsByDay[size_t(vs.dshSelectedDay)] : dsh.models;
        int modelArea = expanded ? px(16 + std::min<int>(108, std::max<int>(38, int(rows.size()) * 36))) : 0;
        h += px(34 + 48 + 12) + modelArea;
    }
    if (showMimo) {
        bool expanded = (!showAll) || s.mimoDetailOpen;
        const auto &rows = (vs.mimoSelectedDay >= 0 && vs.mimoSelectedDay < 7) ? mimo.modelsByDay[size_t(vs.mimoSelectedDay)] : mimo.models;
        int modelArea = expanded ? px(16 + std::min<int>(108, std::max<int>(38, int(rows.size()) * 36))) : 0;
        h += px(34 + 48 + 12) + modelArea;
    }
    h += px(28 + 10); // footer + bottom padding
    int maxH = px(900);
    if (maxWorkHeight > px(240)) maxH = std::min(maxH, maxWorkHeight);
    return {px(426), std::clamp(h, px(160), maxH)};
}

void paintFlyout(Surface &surf, BackdropMode backdrop, BarKind focusedKind, const Settings &s,
                 const AgyState &agy, const CodexState &cdx, const MiniMaxState &mmx,
                 const DeepSeekState &dsh, const MiMoState &mimo,
                 const LocalPlatformStats &agyStats, const LocalPlatformStats &cdxStats,
                 const LocalPlatformStats &mmxStats,
                 const FlyoutViewState &vs, int dpi, FlyoutHitMap &hits) {
    bool showGuardToast = vs.showGuardToast;
    int dshScroll = vs.dshScroll, mimoScroll = vs.mimoScroll;
    int dshSelectedDay = vs.dshSelectedDay, mimoSelectedDay = vs.mimoSelectedDay;
    int hoverTarget = vs.hoverTarget;
    hits = {};
    Graphics g(surf.bitmap.get());
    bool dark = s.effectiveDark();
    const auto &pal = glassPalette(dark);
    paintBackdrop(g, pal, backdrop);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);

    double fScale = std::clamp(s.flyoutScale, 0.7, 1.4) * dpi / 96.0;
    auto px = [&](double v) { return float(v * fScale); };
    float W = float(surf.width), H = float(surf.height);
    float pad = px(13);
    float y = pad;

    // Subtle outer border
    {
        GraphicsPath gp; roundPath(gp, RectF(0.5f, 0.5f, W - 1.f, H - 1.f), px(10));
        Pen rim(pal.border, 1.f);
        g.DrawPath(&rim, &gp);
    }

    // =========================================================================
    // 1. Top Quick Control Strip: [AGY] [CDX] [DSH]  |  [◫ 拆分条 / ⧉ 合并为一条]
    // =========================================================================
    int activeCnt = s.enabledCount();
    bool singleLeft = activeCnt <= 1;
    float chipH = px(25);
    float cx = pad;

    auto drawChip = [&](BarKind k, const std::wstring &lbl, bool on, Color accent, int hId, RECT &outRect, double baseW = 58.0) {
        bool locked = on && singleLeft;
        float cw = px(locked ? (baseW + 8.0) : baseW);
        RectF r(cx, y, cw, chipH);
        Color fill = on ? Color(55, accent.GetR(), accent.GetG(), accent.GetB())
                        : (hoverTarget == hId ? pal.hover : pal.card);
        Color edge = on ? Color(135, accent.GetR(), accent.GetG(), accent.GetB()) : pal.border;
        drawPanel(g, r, px(6), fill, edge);

        RectF gr(r.X + px(5), r.Y + (r.Height - px(13.5)) * 0.5f, px(13.5), px(13.5));
        if (k == BarKind::Agy) drawAgyGlyph(g, gr, on, !dark);
        else if (k == BarKind::Codex) drawCodexGlyph(g, gr, on, !dark);
        else if (k == BarKind::MiniMax) drawMiniMaxGlyph(g, gr, on, !dark);
        else if (k == BarKind::DeepSeek) drawDeepSeekGlyph(g, gr, on, !dark);
        else drawMiMoGlyph(g, gr, on, !dark);

        std::wstring text = lbl + (locked ? L" *" : L"");
        drawUiText(g, text, RectF(gr.GetRight() + px(3.5), r.Y, r.GetRight() - gr.GetRight() - px(4), r.Height),
                   px(11.0), on ? pal.ink : pal.muted, on, false);
        outRect = {LONG(r.X), LONG(r.Y), LONG(r.GetRight()), LONG(r.GetBottom())};
        cx += cw + px(4);
    };

    drawChip(BarKind::Agy, L"AGY", s.agyEnabled, Color(255, 96, 165, 250), 1, hits.chipAgy, 53.0);
    drawChip(BarKind::Codex, L"CDX", s.cdxEnabled, Color(255, 52, 211, 153), 2, hits.chipCdx, 53.0);
    drawChip(BarKind::MiniMax, L"MMX", s.mmxEnabled, Color(255, 244, 63, 94), 9, hits.chipMmx, 56.0);
    drawChip(BarKind::DeepSeek, L"DSH", s.dshEnabled, Color(255, 56, 189, 248), 3, hits.chipDsh, 53.0);
    drawChip(BarKind::MiMo, L"MiMo", s.mimoEnabled, Color(255, 255, 105, 0), 7, hits.chipMimo, 60.0);

    // Merge / Split button on right with crisp GDI+ vector icon
    bool canSplit = activeCnt >= 2;
    std::wstring msLabel = !canSplit ? L"拆分" : (s.merged ? L"拆分" : L"合并");
    float msW = px(canSplit ? 68 : 50);
    RectF msR(W - pad - msW, y, msW, chipH);
    Color msFill = !canSplit ? (dark ? Color(12, 255, 255, 255) : Color(12, 15, 23, 42))
                             : (hoverTarget == 4 ? pal.active : (dark ? pal.hover : pal.card));
    drawPanel(g, msR, px(6), msFill, pal.border);
    Color msInk = canSplit ? pal.ink : pal.muted;
    if (canSplit) {
        float iconW = px(13), iconH = px(10);
        float textW = measureUiText(g, msLabel, px(11.5), true);
        float gap = px(5);
        float totalW = iconW + gap + textW;
        float startX = msR.X + std::max(px(6), (msR.Width - totalW) * 0.5f);
        float iy0 = msR.Y + (msR.Height - iconH) * 0.5f;
        Pen icPen(msInk, std::max(1.2f, px(1.35)));
        icPen.SetLineJoin(LineJoinRound);
        if (s.merged) {
            // Split icon: two crisp separate rounded pills side-by-side
            float pw = px(5.2), sp = px(2.6);
            GraphicsPath p1, p2;
            roundPath(p1, RectF(startX, iy0, pw, iconH), px(1.8));
            roundPath(p2, RectF(startX + pw + sp, iy0, pw, iconH), px(1.8));
            g.DrawPath(&icPen, &p1);
            g.DrawPath(&icPen, &p2);
        } else {
            // Merge icon: single unified rounded capsule bar with subtle center tick
            GraphicsPath pm;
            roundPath(pm, RectF(startX, iy0 + px(1), iconW, iconH - px(2)), px(3));
            g.DrawPath(&icPen, &pm);
            Pen midPen(Color(150, msInk.GetR(), msInk.GetG(), msInk.GetB()), std::max(1.f, px(1.1)));
            g.DrawLine(&midPen, startX + iconW * 0.5f, iy0 + px(2.8), startX + iconW * 0.5f, iy0 + iconH - px(2.8));
        }
        drawUiText(g, msLabel, RectF(startX + iconW + gap, msR.Y, msR.GetRight() - (startX + iconW + gap) - px(4), msR.Height),
                   px(11.5), msInk, true, false);
    } else {
        drawUiText(g, msLabel, msR, px(11.5), msInk, false, true);
    }
    hits.mergeSplitBtn = {LONG(msR.X), LONG(msR.Y), LONG(msR.GetRight()), LONG(msR.GetBottom())};

    y += chipH + px(8);
    Pen sepPen(pal.border, 1.f);
    g.DrawLine(&sepPen, pad, y, W - pad, y);
    y += px(8);

    // Guard toast if user clicked last locked chip
    if (showGuardToast) {
        RectF tr(pad, y, W - 2 * pad, px(22));
        drawPanel(g, tr, px(5), Color(48, 245, 158, 11), Color(110, 251, 191, 36));
        drawUiText(g, L"至少保留 1 项显示；如需全部隐藏请从系统托盘关闭",
                   RectF(tr.X + px(8), tr.Y, tr.Width - px(16), tr.Height), px(11), pal.warn, false, false);
        y += px(28);
    }

    // Clip card body cleanly above the footer divider so cards never overlap footer on small screens
    auto bodyClip = g.Save();
    g.SetClip(RectF(0.f, y - px(2), W, std::max(1.f, (H - px(31)) - (y - px(2)))));

    bool showAll = (focusedKind == BarKind::Merged);
    bool showAgy = showAll ? s.agyEnabled : (focusedKind == BarKind::Agy);
    bool showCdx = showAll ? s.cdxEnabled : (focusedKind == BarKind::Codex);
    bool showMmx = showAll ? s.mmxEnabled : (focusedKind == BarKind::MiniMax);
    bool showDsh = showAll ? s.dshEnabled : (focusedKind == BarKind::DeepSeek);
    bool showMimo = showAll ? s.mimoEnabled : (focusedKind == BarKind::MiMo);
    Color trackCol = dark ? Color(44, 255, 255, 255) : Color(36, 15, 23, 42);
    int64_t now = utcNow();

    auto drawQuotaCell = [&](RectF box, const std::wstring &label, const std::optional<WindowQuota> &q,
                             Color accent, bool precise = false) {
        drawUiText(g, label, RectF(box.X, box.Y, box.Width * 0.56f, px(16)), px(11.5), pal.secondary, false, false);
        std::wstring pctStr = precise ? percentPrecise(q) : numberLabel(q, true);
        drawUiText(g, pctStr, RectF(box.X + box.Width * 0.50f, box.Y, box.Width * 0.50f, px(16)),
                   px(12), accent, true, false, true);
        drawProgressBar(g, RectF(box.X, box.Y + px(19), box.Width, px(4.5)), q ? q->remaining : 0.0, trackCol, accent);
        std::wstring rst = !q ? L"--" : (q->resetsAt > 0 ? L"重置 " + formatLocalTime(q->resetsAt, true) : L"满额待用");
        drawUiText(g, rst, RectF(box.X, box.Y + px(26), box.Width, px(14)), px(10.5), pal.muted, false, false);
    };

    // Helper for Antigravity & Codex interactive dual-metric 7-day bar chart + detail drawer
    auto drawLocalStatsSection = [&](RectF card, float startY, bool isAgy, bool isTok, bool expanded,
                                     const LocalPlatformStats &stats, int selectedDay, int scrollVal,
                                     int tokBtnId, int pctBtnId, int barBaseId,
                                     RECT &outTokBtn, RECT &outPctBtn, std::array<RECT, 7> &outBars,
                                     RECT &outScrollArea, int &outMaxScroll) {
        float iy = startY;
        g.DrawLine(&sepPen, card.X + px(10), iy, card.GetRight() - px(10), iy);
        iy += px(5);

        // Caption + right-aligned [Token | 额度%] segmented toggle
        float segW = px(92), segH = px(17);
        RectF segR(card.GetRight() - px(10) - segW, iy, segW, segH);
        RectF tokR(segR.X, segR.Y, segW * 0.5f, segH);
        RectF pctR(segR.X + segW * 0.5f, segR.Y, segW * 0.5f, segH);
        outTokBtn = {LONG(tokR.X), LONG(tokR.Y), LONG(tokR.GetRight()), LONG(tokR.GetBottom())};
        outPctBtn = {LONG(pctR.X), LONG(pctR.Y), LONG(pctR.GetRight()), LONG(pctR.GetBottom())};

        Color primaryA = isAgy
            ? (dark ? Color(240, 56, 189, 248) : Color(235, 37, 99, 235))
            : (isTok ? (dark ? Color(240, 52, 211, 153) : Color(235, 5, 150, 105))
                     : (dark ? Color(240, 56, 189, 248) : Color(235, 2, 132, 199)));
        Color primaryB = dark ? Color(240, 251, 191, 36) : Color(235, 234, 88, 12);
        Color accentTxt = isAgy
            ? (dark ? Color(255, 125, 211, 252) : Color(255, 29, 78, 216))
            : (isTok ? (dark ? Color(255, 110, 231, 183) : Color(255, 4, 120, 87))
                     : (dark ? Color(255, 125, 211, 252) : Color(255, 3, 105, 161)));
        Color claudeTxt = dark ? Color(255, 252, 211, 77) : Color(255, 194, 65, 12);

        std::wstring capStr = isAgy
            ? (isTok ? L"近 7 日 Token（蓝=Gemini · 橙=Claude）" : L"近 7 日额度消耗（蓝=Gemini · 橙=Claude）")
            : (isTok ? L"近 7 日 Token（本地会话日志）" : L"近 7 日额度消耗（日志 + 本地采样）");
        drawUiText(g, capStr, RectF(card.X + px(10), iy, segR.X - card.X - px(14), segH),
                   px(9.6), pal.muted, false, false);

        drawPanel(g, segR, px(4), dark ? Color(28, 255, 255, 255) : Color(16, 15, 23, 42), pal.border);
        Color segActiveFill(dark ? 82 : 220, primaryA.GetR(), primaryA.GetG(), primaryA.GetB());
        Color segActiveTxt = dark ? pal.ink : Color(255, 255, 255, 255);
        if (isTok) fillRound(g, tokR, px(3.5), segActiveFill);
        else if (hoverTarget == tokBtnId) fillRound(g, tokR, px(3.5), pal.hover);
        if (!isTok) fillRound(g, pctR, px(3.5), segActiveFill);
        else if (hoverTarget == pctBtnId) fillRound(g, pctR, px(3.5), pal.hover);
        drawUiText(g, L"Token", tokR, px(9.5), isTok ? segActiveTxt : pal.secondary, isTok, true);
        drawUiText(g, L"额度%", pctR, px(9.5), !isTok ? segActiveTxt : pal.secondary, !isTok, true);

        iy += px(21);

        // 7-day bar chart (indices 23..29 in days30)
        RectF area(card.X + px(10), iy, card.Width - px(20), px(45));
        double peak = 0.0001;
        for (int i = 0; i < 7; ++i) {
            const auto &b = stats.days30[size_t(23 + i)];
            double tot = isTok ? double(b.totalTokens) : (b.quota7dA + b.quota7dB);
            peak = std::max(peak, tot);
        }
        float topPad = px(12), botPad = px(13);
        RectF barR(area.X, area.Y + topPad, area.Width, std::max(px(12), area.Height - topPad - botPad));
        float gap = px(5);
        float bw = (barR.Width - gap * 6.f) / 7.f;
        Color idleCol = dark ? Color(36, 255, 255, 255) : Color(42, 15, 23, 42);
        Color pastA(dark ? 168 : 175, primaryA.GetR(), primaryA.GetG(), primaryA.GetB());
        Color pastB(dark ? 175 : 185, primaryB.GetR(), primaryB.GetG(), primaryB.GetB());

        for (int i = 0; i < 7; ++i) {
            const auto &b = stats.days30[size_t(23 + i)];
            double valA = isTok ? double(b.groupATokens) : b.quota7dA;
            double valB = isTok ? double(b.groupBTokens) : b.quota7dB;
            double tot = valA + valB;
            bool isToday = (i == 6);
            bool isSel = (selectedDay == i);
            bool isHov = (hoverTarget == barBaseId + i);
            float bx = barR.X + float(i) * (bw + gap);
            RectF colBox(bx - px(2), area.Y - px(1), bw + px(4), area.Height + px(2));
            outBars[size_t(i)] = {LONG(colBox.X), LONG(colBox.Y), LONG(colBox.GetRight()), LONG(colBox.GetBottom())};

            if (isSel) {
                Color selBg(dark ? 38 : 26, primaryA.GetR(), primaryA.GetG(), primaryA.GetB());
                Color selBd(dark ? 135 : 145, primaryA.GetR(), primaryA.GetG(), primaryA.GetB());
                drawPanel(g, colBox, px(4), selBg, selBd);
            } else if (isHov) {
                fillRound(g, colBox, px(4), pal.hover);
            }

            float bh = (tot > 0.05)
                ? std::max(px(3.5), barR.Height * float(tot / peak))
                : px(2.5);
            float by = barR.GetBottom() - bh;
            if (tot <= 0.05) {
                fillRound(g, RectF(bx, by, bw, bh), 2.f, idleCol);
            } else if (isAgy && valB > 0.05 && valA > 0.05) {
                float hB = std::max(px(2.5), bh * float(valB / tot));
                float hA = std::max(px(2.5), bh - hB);
                fillRound(g, RectF(bx, barR.GetBottom() - hA, bw, hA), 1.5f, (isToday || isSel) ? primaryA : pastA);
                fillRound(g, RectF(bx, barR.GetBottom() - hA - hB, bw, hB), 2.f, (isToday || isSel) ? primaryB : pastB);
            } else if (isAgy && valB > 0.05) {
                fillRound(g, RectF(bx, by, bw, bh), 2.f, (isToday || isSel) ? primaryB : pastB);
            } else {
                fillRound(g, RectF(bx, by, bw, bh), 2.f, (isToday || isSel) ? primaryA : pastA);
            }

            if (tot > 0.05) {
                std::wstring topLbl = isTok ? formatTokensCompact(int64_t(std::llround(tot))) : formatQuotaPctCompact(tot);
                if (!topLbl.empty()) {
                    drawUiText(g, topLbl, RectF(bx - px(4), by - px(12), bw + px(8), px(11)),
                               px(9.0), (isToday || isSel) ? accentTxt : pal.secondary, (isToday || isSel), true);
                }
            }
            drawUiText(g, b.label, RectF(bx - px(2), barR.GetBottom() + px(2), bw + px(4), px(11)),
                       px(9), (isToday || isSel) ? accentTxt : pal.muted, (isToday || isSel), true);
        }

        if (!expanded) return;

        int detailAreaH = localDetailAreaHeight(true, isTok, stats, selectedDay, isAgy, fScale);
        if (detailAreaH <= 0) return;

        iy += px(47);
        g.DrawLine(&sepPen, card.X + px(10), iy, card.GetRight() - px(10), iy);
        iy += px(4);

        const LocalDayBucket *selBucket = (selectedDay >= 0 && selectedDay < 7)
            ? &stats.days30[size_t(23 + selectedDay)] : nullptr;
        std::wstring capTxt;
        if (selBucket) {
            if (isTok) {
                double qSum = selBucket->quota7dA + selBucket->quota7dB;
                capTxt = selBucket->label + L" Token 明细 · 周额度 " + fmtQuotaDelta(qSum) + L"（再点同柱返回 7 日汇总）";
            } else {
                capTxt = fmtDayQuotaDetailPrefix(selBucket->label) + L" · Token " +
                         formatTokensCompact(selBucket->totalTokens) + L"（再点同柱返回 7 日汇总）";
            }
        } else {
            capTxt = isTok ? L"近 7 日 Token 汇总（点击上方柱子查看单日）"
                           : L"近 7 日额度消耗汇总（点击上方柱子查看单日）";
        }
        drawUiText(g, capTxt, RectF(card.X + px(10), iy, card.Width - px(20), px(13)),
                   px(9.6), selBucket ? accentTxt : pal.muted, selBucket != nullptr, false);
        iy += px(15);

        RectF listR(card.X + px(10), iy, card.Width - px(20), std::max(px(24), float(detailAreaH) - px(20)));
        outScrollArea = {LONG(listR.X), LONG(listR.Y), LONG(listR.GetRight()), LONG(listR.GetBottom())};

        if (!isTok) {
            // Quota% breakdown rows — unified 3-slot card (top-left name, top-right primary quota, bottom-left 5h + count)
            double g7 = 0, c7 = 0, g5 = 0, c5 = 0;
            int64_t sess = 0, gemReq = 0, claReq = 0;
            if (selBucket) {
                g7 = selBucket->quota7dA; c7 = selBucket->quota7dB;
                g5 = selBucket->quota5hA; c5 = selBucket->quota5hB;
                sess = selBucket->count;
                for (const auto &m : selBucket->models) {
                    if (m.isClaudeGroup) claReq += m.count;
                    else gemReq += m.count;
                }
            } else {
                for (int i = 23; i < 30; ++i) {
                    g7 += stats.days30[size_t(i)].quota7dA;
                    c7 += stats.days30[size_t(i)].quota7dB;
                    g5 += stats.days30[size_t(i)].quota5hA;
                    c5 += stats.days30[size_t(i)].quota5hB;
                    sess += stats.days30[size_t(i)].count;
                }
                for (const auto &m : stats.models7) {
                    if (m.isClaudeGroup) claReq += m.count;
                    else gemReq += m.count;
                }
            }
            auto drawQuota3Slot = [&](RectF r, const std::wstring &name, Color nameCol,
                                      const std::wstring &rightMain, const std::wstring &subLeft) {
                fillRound(g, r, px(5), dark ? Color(48, 0, 0, 0) : Color(18, 15, 23, 42));
                drawUiText(g, name, RectF(r.X + px(6), r.Y + px(2), r.Width * 0.56f, px(15)), px(10.8), nameCol, true, false);
                drawUiText(g, rightMain, RectF(r.X + r.Width * 0.52f, r.Y + px(2), r.Width * 0.48f - px(6), px(15)),
                           px(10.3), pal.ink, false, false, true);
                drawUiText(g, subLeft, RectF(r.X + px(6), r.Y + px(18), r.Width - px(12), px(14)), px(10), pal.muted, false, false);
            };
            if (isAgy) {
                RectF r1(listR.X, listR.Y, listR.Width, px(34));
                RectF r2(listR.X, listR.Y + px(38), listR.Width, px(34));
                drawQuota3Slot(r1, L"Gemini 组", accentTxt, L"周额度 " + fmtQuotaDelta(g7),
                               L"5h 累计 " + fmtQuotaDelta(g5) + L" · " + std::to_wstring(gemReq) + L" 次请求");
                drawQuota3Slot(r2, L"Claude / GPT 组", claudeTxt, L"周额度 " + fmtQuotaDelta(c7),
                               L"5h 累计 " + fmtQuotaDelta(c5) + L" · " + std::to_wstring(claReq) + L" 次请求");
            } else {
                RectF r1(listR.X, listR.Y, listR.Width, px(36));
                drawQuota3Slot(r1, L"Codex", accentTxt, L"周额度 " + fmtQuotaDelta(g7),
                               L"5h 累计 " + fmtQuotaDelta(g5) + L" · " + std::to_wstring(sess) + L" 次会话");
            }
            return;
        }

        const auto &activeModels = selBucket ? selBucket->models : stats.models7;
        if (activeModels.empty()) {
            std::wstring emptyMsg = selBucket ? (selBucket->label + L" 当日无本地会话记录") : L"近 7 日暂无本地 Token 记录";
            drawUiText(g, emptyMsg, listR, px(11), pal.muted, false, true);
            return;
        }

        auto saved = g.Save();
        g.SetClip(listR);
        float rowH = px(34);
        int totalContent = int(std::ceil(activeModels.size() * rowH));
        outMaxScroll = std::max(0, totalContent - int(listR.Height));
        int clampedScroll = std::clamp(scrollVal, 0, outMaxScroll);
        float ry = listR.Y - float(clampedScroll);
        for (const auto &m : activeModels) {
            if (ry + rowH >= listR.Y && ry <= listR.GetBottom()) {
                RectF mr(listR.X, ry, listR.Width, rowH - px(4));
                fillRound(g, mr, px(5), dark ? Color(48, 0, 0, 0) : Color(18, 15, 23, 42));
                Color nameCol = (isAgy && m.isClaudeGroup) ? claudeTxt : accentTxt;
                drawUiText(g, wide(m.name), RectF(mr.X + px(6), mr.Y + px(2), mr.Width * 0.58f, px(14)),
                           px(10.8), nameCol, true, false);
                std::wstring rightStat = formatTokensCompact(m.total) + L" · " + std::to_wstring(m.count) +
                                         (isAgy ? L" 次请求" : L" 次会话");
                drawUiText(g, rightStat, RectF(mr.X + mr.Width * 0.54f, mr.Y + px(2), mr.Width * 0.46f - px(6), px(14)),
                           px(10.3), pal.ink, false, false, true);
                std::wstring subRow = L"新输入 " + formatTokensCompact(m.freshInput) +
                                      L" / 缓存 " + formatTokensCompact(m.cacheRead) +
                                      L" / 输出 " + formatTokensCompact(m.output);
                drawUiText(g, subRow, RectF(mr.X + px(6), mr.Y + px(16), mr.Width - px(12), px(13)),
                           px(9.8), pal.muted, false, false);
            }
            ry += rowH;
        }
        g.Restore(saved);
    };

    // =========================================================================
    // 2. Antigravity Block (Gemini 5h/7d + Claude 5h/7d + AI Credits + Optional 7d Stats)
    // =========================================================================
    if (showAgy) {
        bool hasClaude = agy.claude5h.has_value() || agy.claude7d.has_value();
        int rows = s.flyoutGrid ? (hasClaude ? 2 : 1) : std::max(1, int(agy.gemini5h.has_value()) + int(agy.gemini7d.has_value()) + int(agy.claude5h.has_value()) + int(agy.claude7d.has_value()));
        bool agyExpanded = s.agyShowStats && ((!showAll) || s.agyDetailOpen);
        bool agyIsTok = (s.agyStatsMetric != "pct");
        int agyDetailH = s.agyShowStats ? localDetailAreaHeight(agyExpanded, agyIsTok, agyStats, vs.agySelectedDay, true, fScale) : 0;
        float baseH = px(32 + rows * (s.flyoutGrid ? 48 : 34) + 6);
        float cardH = baseH + (s.agyShowStats ? (px(72) + float(agyDetailH)) : 0.f);
        RectF card(pad, y, W - 2 * pad, cardH);
        drawPanel(g, card, px(8), pal.card, pal.border);

        float iy = card.Y + px(8);
        drawAgyGlyph(g, RectF(card.X + px(10), iy + px(0.5), px(15), px(15)), true, !dark);
        drawUiText(g, L"Antigravity", RectF(card.X + px(29), iy, px(86), px(17)), px(12.5), pal.ink, true, false);
        std::string agyPlan = (s.agyPlanBadge == "none") ? std::string()
                            : (s.agyPlanBadge == "auto" ? agy.plan : s.agyPlanBadge);
        std::string lp = lowerA(agyPlan);
        bool isUltra = (lp == "ultra");
        bool isPlus = (lp == "plus");
        Color bFill = isUltra ? (dark ? Color(52, 139, 92, 246) : Color(36, 124, 58, 237))
                    : (isPlus ? (dark ? Color(48, 16, 185, 129) : Color(36, 16, 185, 129))
                              : (dark ? Color(48, 59, 130, 246) : Color(32, 37, 99, 235)));
        Color bEdge = isUltra ? (dark ? Color(105, 167, 139, 250) : Color(120, 124, 58, 237))
                    : (isPlus ? (dark ? Color(95, 52, 211, 153) : Color(115, 16, 185, 129))
                              : (dark ? Color(90, 96, 165, 250) : Color(110, 37, 99, 235)));
        Color bTxt  = isUltra ? (dark ? Color(255, 221, 214, 254) : Color(255, 109, 40, 217))
                    : (isPlus ? (dark ? Color(255, 167, 243, 208) : Color(255, 6, 95, 70))
                              : (dark ? Color(255, 191, 219, 254) : Color(255, 29, 78, 216)));
        if (!agyPlan.empty()) {
            RectF badge(card.X + px(112), iy + px(1), px(46), px(16));
            drawPanel(g, badge, px(4), bFill, bEdge);
            drawUiText(g, wide(agyPlan), badge, px(10.5), bTxt, true, true);
        }

        float rightEdge = card.GetRight() - px(10);
        if (s.agyShowStats && showAll) {
            float btnW = px(52);
            RectF br(rightEdge - btnW, iy, btnW, px(17));
            Color dFill = hoverTarget == 30 ? pal.active : (dark ? pal.hover : Color(28, 37, 99, 235));
            Color dEdge = dark ? pal.border : Color(95, 37, 99, 235);
            drawPanel(g, br, px(4), dFill, dEdge);
            drawUiText(g, s.agyDetailOpen ? L"收起 ▴" : L"明细 ▾", br, px(10.5),
                       dark ? Color(255, 125, 211, 252) : Color(255, 29, 78, 216), true, true);
            hits.agyDetailBtn = {LONG(br.X), LONG(br.Y), LONG(br.GetRight()), LONG(br.GetBottom())};
            rightEdge = br.X - px(6);
        }
        // AI Credits pill matching Codex Reset Cards style & following Antigravity plan color
        if (s.agyShowCredits && agy.aiCredits) {
            int64_t val = std::llround(*agy.aiCredits);
            std::wstring pill = L"Credits " + std::to_wstring(val);
            float pw = std::max(px(68), measureUiText(g, pill, px(10.5), true) + px(16));
            RectF pr(rightEdge - pw, iy, pw, px(17));
            drawPanel(g, pr, px(4), bFill, bEdge);
            drawUiText(g, pill, pr, px(10.5), bTxt, true, true);
        }

        iy += px(24);
        if (!agy.error.empty() && !agy.gemini5h && !agy.gemini7d) {
            drawUiText(g, agy.error, RectF(card.X + px(10), iy, card.Width - px(20), px(34)), px(11.5), pal.warn, false, false);
        } else {
            float colW = (card.Width - px(32)) * 0.5f;
            float col2X = card.X + px(10) + colW + px(12);
            Color cG5 = readableAccent(slotAccentColor(s.agy5hColor, true, agy.gemini5h, s.warnColoring, false), dark);
            Color cG7 = readableAccent(slotAccentColor(s.agy7dColor, false, agy.gemini7d, s.warnColoring, false), dark);
            Color cC5 = readableAccent(slotAccentColor("#FBBF24", true, agy.claude5h, s.warnColoring, false), dark);
            Color cC7 = readableAccent(slotAccentColor("#FB923C", false, agy.claude7d, s.warnColoring, false), dark);

            if (s.flyoutGrid) {
                drawQuotaCell(RectF(card.X + px(10), iy, colW, px(42)), L"Gemini 5h", agy.gemini5h, cG5);
                drawQuotaCell(RectF(col2X, iy, colW, px(42)), L"Gemini 7d", agy.gemini7d, cG7);
                if (hasClaude) {
                    iy += px(46);
                    drawQuotaCell(RectF(card.X + px(10), iy, colW, px(42)), L"Claude 5h", agy.claude5h, cC5);
                    drawQuotaCell(RectF(col2X, iy, colW, px(42)), L"Claude 7d", agy.claude7d, cC7);
                }
            } else {
                auto drawRow = [&](const std::wstring &nm, const std::optional<WindowQuota> &q, Color col) {
                    if (!q) return;
                    drawUiText(g, nm, RectF(card.X + px(10), iy, px(120), px(15)), px(11.5), pal.ink, false, false);
                    std::wstring rt = q->resetsAt > 0 ? formatLocalTime(q->resetsAt, true) : L"满额待用";
                    drawUiText(g, rt + L"  " + percentPrecise(q), RectF(card.X + px(130), iy, card.Width - px(140), px(15)),
                               px(11), col, true, false, true);
                    drawProgressBar(g, RectF(card.X + px(10), iy + px(19), card.Width - px(20), px(4.5)), q->remaining, trackCol, col);
                    iy += px(32);
                };
                drawRow(L"Gemini · 5 小时", agy.gemini5h, cG5);
                drawRow(L"Gemini · 每周", agy.gemini7d, cG7);
                drawRow(L"Claude · 5 小时", agy.claude5h, cC5);
                drawRow(L"Claude · 每周", agy.claude7d, cC7);
            }
        }
        if (s.agyShowStats) {
            drawLocalStatsSection(card, card.Y + baseH - px(2), true, agyIsTok, agyExpanded,
                                  agyStats, vs.agySelectedDay, vs.agyScroll, 31, 32, 40,
                                  hits.agyMetricTokBtn, hits.agyMetricPctBtn, hits.agyBars,
                                  hits.agyScrollArea, hits.agyMaxScroll);
        }
        y += cardH + px(8);
    }

    // =========================================================================
    // 3. Codex Block (5h & 7d + Reset Card Count & Nearest Expiry + Optional 7d Stats)
    // =========================================================================
    if (showCdx) {
        bool hasCards = s.cdxShowResetCards && cdx.resetCards.availableCount > 0;
        bool hasExpiry = hasCards && cdx.resetCards.hasExpiryField && cdx.resetCards.nearestExpiresAt > 0;
        bool cdxExpanded = s.cdxShowStats && ((!showAll) || s.cdxDetailOpen);
        bool cdxIsTok = (s.cdxStatsMetric != "pct");
        int cdxDetailH = s.cdxShowStats ? localDetailAreaHeight(cdxExpanded, cdxIsTok, cdxStats, vs.cdxSelectedDay, false, fScale) : 0;
        float baseH = px(32 + 48 + (hasExpiry ? 24 : 0) + 6);
        float cardH = baseH + (s.cdxShowStats ? (px(72) + float(cdxDetailH)) : 0.f);
        RectF card(pad, y, W - 2 * pad, cardH);
        drawPanel(g, card, px(8), pal.card, pal.border);

        float iy = card.Y + px(8);
        drawCodexGlyph(g, RectF(card.X + px(10), iy + px(0.5), px(15), px(15)), true, !dark);
        drawUiText(g, L"Codex", RectF(card.X + px(29), iy, px(54), px(17)), px(12.5), pal.ink, true, false);
        if (!cdx.plan.empty()) {
            RectF badge(card.X + px(82), iy + px(1), px(46), px(16));
            drawPanel(g, badge, px(4), dark ? Color(42, 16, 185, 129) : Color(36, 16, 185, 129),
                      dark ? Color(85, 52, 211, 153) : Color(110, 16, 185, 129));
            drawUiText(g, cdx.planLabel(), badge, px(10.5),
                       dark ? Color(255, 167, 243, 208) : Color(255, 6, 95, 70), true, true);
        }
        float rightEdge = card.GetRight() - px(10);
        if (s.cdxShowStats && showAll) {
            float btnW = px(52);
            RectF br(rightEdge - btnW, iy, btnW, px(17));
            Color dFill = hoverTarget == 50 ? pal.active : (dark ? pal.hover : Color(28, 16, 185, 129));
            Color dEdge = dark ? pal.border : Color(95, 16, 185, 129);
            drawPanel(g, br, px(4), dFill, dEdge);
            drawUiText(g, s.cdxDetailOpen ? L"收起 ▴" : L"明细 ▾", br, px(10.5),
                       dark ? Color(255, 110, 231, 183) : Color(255, 4, 120, 87), true, true);
            hits.cdxDetailBtn = {LONG(br.X), LONG(br.Y), LONG(br.GetRight()), LONG(br.GetBottom())};
            rightEdge = br.X - px(6);
        }
        if (hasCards) {
            std::wstring pill = L"↻ 重置卡 ×" + std::to_wstring(cdx.resetCards.availableCount);
            float pw = px(82);
            RectF pr(rightEdge - pw, iy, pw, px(17));
            drawPanel(g, pr, px(4), dark ? Color(38, 16, 185, 129) : Color(36, 16, 185, 129),
                      dark ? Color(85, 52, 211, 153) : Color(115, 16, 185, 129));
            drawUiText(g, pill, pr, px(10.5),
                       dark ? Color(255, 110, 231, 183) : Color(255, 4, 120, 87), true, true);
        }

        iy += px(24);
        if (!cdx.error.empty() && !cdx.hour && !cdx.week) {
            drawUiText(g, cdx.error, RectF(card.X + px(10), iy, card.Width - px(20), px(34)), px(11.5), pal.warn, false, false);
        } else {
            float colW = (card.Width - px(32)) * 0.5f;
            float col2X = card.X + px(10) + colW + px(12);
            Color c5 = readableAccent(slotAccentColor(s.cdx5hColor, true, cdx.hour, s.warnColoring, false), dark);
            Color c7 = readableAccent(slotAccentColor(s.cdx7dColor, false, cdx.week, s.warnColoring, false), dark);
            drawQuotaCell(RectF(card.X + px(10), iy, colW, px(42)), L"5 小时", cdx.hour, c5, !showAll);
            drawQuotaCell(RectF(col2X, iy, colW, px(42)), L"每周", cdx.week, c7, !showAll);

            if (hasExpiry) {
                iy += px(46);
                g.DrawLine(&sepPen, card.X + px(10), iy, card.GetRight() - px(10), iy);
                iy += px(4);
                int daysLeft = calendarDayDiffLocal(now, cdx.resetCards.nearestExpiresAt);
                bool urgent = daysLeft <= 3;
                std::wstring expStr = formatLocalTime(cdx.resetCards.nearestExpiresAt, true);
                if (daysLeft == 0) expStr += L"（今天到期）";
                else if (daysLeft == 1) expStr += L"（明天到期）";
                else if (daysLeft > 1) expStr += L"（剩 " + std::to_wstring(daysLeft) + L" 天）";
                drawUiText(g, L"最近重置卡过期", RectF(card.X + px(10), iy, px(110), px(16)), px(11), pal.muted, false, false);
                drawUiText(g, expStr, RectF(card.X + px(120), iy, card.Width - px(130), px(16)),
                           px(11), urgent ? pal.warn : pal.secondary, urgent, false, true);
            }
        }
        if (s.cdxShowStats) {
            drawLocalStatsSection(card, card.Y + baseH - px(2), false, cdxIsTok, cdxExpanded,
                                  cdxStats, vs.cdxSelectedDay, vs.cdxScroll, 51, 52, 60,
                                  hits.cdxMetricTokBtn, hits.cdxMetricPctBtn, hits.cdxBars,
                                  hits.cdxScrollArea, hits.cdxMaxScroll);
        }
        y += cardH + px(8);
    }

    // =========================================================================
    // 3b. MiniMax (M Plan) Block (Mirrors Codex: 5h & 7d + Reset Cards + 7d Stats)
    // =========================================================================
    if (showMmx) {
        bool mmxExpanded = s.mmxShowStats && ((!showAll) || s.mmxDetailOpen);
        int mmxDetailH = s.mmxShowStats ? localDetailAreaHeight(mmxExpanded, false, mmxStats, vs.mmxSelectedDay, false, fScale) : 0;
        float baseH = px(32 + 48 + 6);
        float cardH = baseH + (s.mmxShowStats ? (px(72) + float(mmxDetailH)) : 0.f);
        RectF card(pad, y, W - 2 * pad, cardH);
        drawPanel(g, card, px(8), pal.card, pal.border);

        float iy = card.Y + px(8);
        drawMiniMaxGlyph(g, RectF(card.X + px(10), iy + px(0.5), px(15), px(15)), true, !dark);
        drawUiText(g, L"MiniMax", RectF(card.X + px(29), iy, px(64), px(17)), px(12.5), pal.ink, true, false);
        std::string mmxPlanStr = (s.mmxPlanBadge == "none") ? std::string()
                               : (s.mmxPlanBadge == "auto" ? mmx.plan : s.mmxPlanBadge);
        if (!mmxPlanStr.empty()) {
            std::wstring mmxPlan = wide(mmxPlanStr);
            float bw = std::max(px(42), measureUiText(g, mmxPlan, px(10.5), true) + px(14));
            RectF badge(card.X + px(92), iy + px(1), bw, px(16));
            drawPanel(g, badge, px(4), dark ? Color(42, 244, 63, 94) : Color(32, 225, 29, 72),
                      dark ? Color(85, 251, 113, 133) : Color(110, 225, 29, 72));
            drawUiText(g, mmxPlan, badge, px(10.5),
                       dark ? Color(255, 254, 205, 211) : Color(255, 159, 18, 57), true, true);
        }
        float rightEdge = card.GetRight() - px(10);
        if (s.mmxShowStats && showAll) {
            float btnW = px(52);
            RectF br(rightEdge - btnW, iy, btnW, px(17));
            Color dFill = hoverTarget == 70 ? pal.active : (dark ? pal.hover : Color(28, 225, 29, 72));
            Color dEdge = dark ? pal.border : Color(95, 225, 29, 72);
            drawPanel(g, br, px(4), dFill, dEdge);
            drawUiText(g, s.mmxDetailOpen ? L"收起 ▴" : L"明细 ▾", br, px(10.5),
                       dark ? Color(255, 253, 164, 175) : Color(255, 190, 18, 60), true, true);
            hits.mmxDetailBtn = {LONG(br.X), LONG(br.Y), LONG(br.GetRight()), LONG(br.GetBottom())};
        }

        iy += px(24);
        if (!mmx.error.empty() && !mmx.hour && !mmx.week) {
            drawUiText(g, mmx.error, RectF(card.X + px(10), iy, card.Width - px(20), px(34)), px(11.5), pal.warn, false, false);
        } else {
            Color c5 = readableAccent(slotAccentColor(s.mmx5hColor, true, mmx.hour, s.warnColoring, false), dark);
            Color c7 = readableAccent(slotAccentColor(s.mmx7dColor, false, mmx.week, s.warnColoring, false), dark);
            if (mmx.weekOnlyPlan()) {
                drawQuotaCell(RectF(card.X + px(10), iy, card.Width - px(20), px(42)), L"每周", mmx.week, c7, !showAll);
            } else {
                float colW = (card.Width - px(32)) * 0.5f;
                float col2X = card.X + px(10) + colW + px(12);
                drawQuotaCell(RectF(card.X + px(10), iy, colW, px(42)), L"5 小时", mmx.hour, c5, !showAll);
                drawQuotaCell(RectF(col2X, iy, colW, px(42)), L"每周", mmx.week, c7, !showAll);
            }
        }
        if (s.mmxShowStats) {
            float sy = card.Y + baseH - px(2);
            g.DrawLine(&sepPen, card.X + px(10), sy, card.GetRight() - px(10), sy);
            sy += px(5);

            Color primaryA = dark ? Color(240, 244, 63, 94) : Color(235, 225, 29, 72);
            Color pastA(dark ? 168 : 175, primaryA.GetR(), primaryA.GetG(), primaryA.GetB());
            Color accentTxt = dark ? Color(255, 253, 164, 175) : Color(255, 190, 18, 60);
            drawUiText(g, L"近 7 日额度消耗（套餐额度采样）", RectF(card.X + px(10), sy, card.Width - px(20), px(17)),
                       px(9.6), pal.muted, false, false);

            sy += px(21);

            RectF area(card.X + px(10), sy, card.Width - px(20), px(45));
            double peak = 0.0001;
            for (int i = 0; i < 7; ++i) peak = std::max(peak, mmxStats.days30[size_t(23 + i)].quota7dA);
            float topPad = px(12), botPad = px(13);
            RectF barR(area.X, area.Y + topPad, area.Width, std::max(px(12), area.Height - topPad - botPad));
            float gap = px(5);
            float bw = (barR.Width - gap * 6.f) / 7.f;
            Color idleCol = dark ? Color(36, 255, 255, 255) : Color(42, 15, 23, 42);
            for (int i = 0; i < 7; ++i) {
                const auto &b = mmxStats.days30[size_t(23 + i)];
                double tot = b.quota7dA;
                bool isToday = (i == 6);
                bool isSel = (vs.mmxSelectedDay == i);
                bool isHov = (hoverTarget == 80 + i);
                float bx = barR.X + float(i) * (bw + gap);
                RectF colBox(bx - px(2), area.Y - px(1), bw + px(4), area.Height + px(2));
                hits.mmxBars[size_t(i)] = {LONG(colBox.X), LONG(colBox.Y), LONG(colBox.GetRight()), LONG(colBox.GetBottom())};
                if (isSel) {
                    drawPanel(g, colBox, px(4), Color(dark ? 38 : 26, primaryA.GetR(), primaryA.GetG(), primaryA.GetB()),
                              Color(dark ? 135 : 145, primaryA.GetR(), primaryA.GetG(), primaryA.GetB()));
                } else if (isHov) {
                    fillRound(g, colBox, px(4), pal.hover);
                }
                float bh = (tot > 0.05) ? std::max(px(3.5), barR.Height * float(tot / peak)) : px(2.5);
                float by = barR.GetBottom() - bh;
                fillRound(g, RectF(bx, by, bw, bh), 2.f, tot > 0.05 ? ((isToday || isSel) ? primaryA : pastA) : idleCol);
                if (tot > 0.05) {
                    std::wstring topLbl = formatQuotaPctCompact(tot);
                    if (!topLbl.empty())
                        drawUiText(g, topLbl, RectF(bx - px(4), by - px(12), bw + px(8), px(11)),
                                   px(9.0), (isToday || isSel) ? accentTxt : pal.secondary, (isToday || isSel), true);
                }
                drawUiText(g, b.label, RectF(bx - px(2), barR.GetBottom() + px(2), bw + px(4), px(11)),
                           px(9), (isToday || isSel) ? accentTxt : pal.muted, (isToday || isSel), true);
            }

            if (mmxExpanded && mmxDetailH > 0) {
                sy += px(47);
                g.DrawLine(&sepPen, card.X + px(10), sy, card.GetRight() - px(10), sy);
                sy += px(4);
                const LocalDayBucket *selB = (vs.mmxSelectedDay >= 0 && vs.mmxSelectedDay < 7)
                    ? &mmxStats.days30[size_t(23 + vs.mmxSelectedDay)] : nullptr;
                std::wstring capTxt = selB
                    ? (fmtDayQuotaDetailPrefix(selB->label) + L"（再点同柱返回 7 日汇总）")
                    : L"近 7 日额度消耗汇总（点击上方柱子查看单日）";
                drawUiText(g, capTxt, RectF(card.X + px(10), sy, card.Width - px(20), px(13)),
                           px(9.6), selB ? accentTxt : pal.muted, selB != nullptr, false);
                sy += px(15);

                double q7 = 0, q5 = 0;
                if (selB) { q7 = selB->quota7dA; q5 = selB->quota5hA; }
                else {
                    for (int i = 23; i < 30; ++i) {
                        q7 += mmxStats.days30[size_t(i)].quota7dA;
                        q5 += mmxStats.days30[size_t(i)].quota5hA;
                    }
                }
                RectF r1(card.X + px(10), sy, card.Width - px(20), px(36));
                hits.mmxScrollArea = {LONG(r1.X), LONG(r1.Y), LONG(r1.GetRight()), LONG(r1.GetBottom())};
                fillRound(g, r1, px(5), dark ? Color(48, 0, 0, 0) : Color(18, 15, 23, 42));
                drawUiText(g, L"MiniMax", RectF(r1.X + px(6), r1.Y + px(2), r1.Width * 0.56f, px(15)), px(10.8), accentTxt, true, false);
                drawUiText(g, L"周额度 " + fmtQuotaDelta(q7),
                           RectF(r1.X + r1.Width * 0.52f, r1.Y + px(2), r1.Width * 0.48f - px(6), px(15)), px(10.3), pal.ink, false, false, true);
                drawUiText(g, L"5h 累计 " + fmtQuotaDelta(q5),
                           RectF(r1.X + px(6), r1.Y + px(18), r1.Width - px(12), px(14)), px(10), pal.muted, false, false);
            }
        }
        y += cardH + px(8);
    }

    // Shared interactive 7-day weekly spend bar chart helper (clickable bars + hover + bar-top amount; 0 hidden)
    struct BarPoint { std::wstring label; int64_t consumed = 0; };
    auto drawWeeklyBars = [&](RectF area, const std::vector<BarPoint> &pts, const std::string &cur,
                              Color barToday, Color barPast, Color txtToday,
                              int selectedDay, int hoverBaseId, std::array<RECT, 7> &outHits) {
        int nBars = std::max(1, int(pts.size()));
        int64_t peak = 1;
        for (const auto &pt : pts) peak = std::max(peak, pt.consumed);
        float topPad = px(12);
        float botPad = px(13);
        RectF barR(area.X, area.Y + topPad, area.Width, std::max(px(12), area.Height - topPad - botPad));
        float gap = px(5);
        float bw = (barR.Width - gap * float(nBars - 1)) / float(nBars);
        Color idleCol = dark ? Color(36, 255, 255, 255) : Color(42, 15, 23, 42);
        for (int i = 0; i < int(pts.size()) && i < 7; ++i) {
            const auto &pt = pts[i];
            bool isToday = (i == int(pts.size()) - 1);
            bool isSel = (selectedDay == i);
            bool isHov = (hoverTarget == hoverBaseId + i);
            float bx = barR.X + float(i) * (bw + gap);
            RectF colBox(bx - px(2), area.Y - px(1), bw + px(4), area.Height + px(2));
            outHits[size_t(i)] = {LONG(colBox.X), LONG(colBox.Y), LONG(colBox.GetRight()), LONG(colBox.GetBottom())};

            if (isSel) {
                Color selBg(dark ? 38 : 28, barToday.GetR(), barToday.GetG(), barToday.GetB());
                Color selBd(dark ? 130 : 140, barToday.GetR(), barToday.GetG(), barToday.GetB());
                drawPanel(g, colBox, px(4), selBg, selBd);
            } else if (isHov) {
                fillRound(g, colBox, px(4), pal.hover);
            }

            float bh = pt.consumed > 0
                ? std::max(px(3.5), barR.Height * float(double(pt.consumed) / double(peak)))
                : px(2.5);
            Color bc = pt.consumed > 0 ? ((isToday || isSel) ? barToday : barPast) : idleCol;
            float by = barR.GetBottom() - bh;
            fillRound(g, RectF(bx, by, bw, bh), 2.f, bc);
            if (pt.consumed > 0) {
                std::wstring amt = moneyLabel(pt.consumed, cur);
                drawUiText(g, amt, RectF(bx - px(4), by - px(12), bw + px(8), px(11)),
                           px(9.2), (isToday || isSel) ? txtToday : pal.secondary, (isToday || isSel), true);
            }
            drawUiText(g, pt.label, RectF(bx - px(2), barR.GetBottom() + px(2), bw + px(4), px(11)),
                       px(9), (isToday || isSel) ? txtToday : pal.muted, (isToday || isSel), true);
        }
    };

    // =========================================================================
    // 4. DeepSeek (DSH) Block (Balance + Today + 7-Day Clickable Bars + Models)
    // =========================================================================
    if (showDsh) {
        bool expanded = (!showAll) || s.dshDetailOpen;
        const auto &activeModels = (dshSelectedDay >= 0 && dshSelectedDay < 7)
            ? dsh.modelsByDay[size_t(dshSelectedDay)] : dsh.models;
        int modelAreaH = expanded ? int(px(16 + std::min<int>(108, std::max<int>(38, int(activeModels.size()) * 36)))) : 0;
        float cardH = px(34 + 46) + float(modelAreaH) + px(6);
        RectF card(pad, y, W - 2 * pad, cardH);
        drawPanel(g, card, px(8), pal.card, pal.border);

        float iy = card.Y + px(8);
        drawDeepSeekGlyph(g, RectF(card.X + px(10), iy + px(0.5), px(15), px(15)), true, !dark);
        drawUiText(g, L"DeepSeek", RectF(card.X + px(29), iy, px(76), px(17)), px(12.5), pal.ink, true, false);

        float rightEdge = card.GetRight() - px(10);
        if (showAll) {
            float btnW = px(52);
            RectF br(rightEdge - btnW, iy, btnW, px(17));
            Color bFill = hoverTarget == 5 ? pal.active : (dark ? pal.hover : Color(28, 14, 165, 233));
            Color bEdge = dark ? pal.border : Color(95, 14, 165, 233);
            drawPanel(g, br, px(4), bFill, bEdge);
            drawUiText(g, s.dshDetailOpen ? L"收起 ▴" : L"明细 ▾", br, px(10.5),
                       dark ? Color(255, 125, 211, 252) : Color(255, 3, 105, 161), true, true);
            hits.dshDetailBtn = {LONG(br.X), LONG(br.Y), LONG(br.GetRight()), LONG(br.GetBottom())};
            rightEdge = br.X - px(8);
        }

        auto cur = dsh.currency();
        auto bcur = dsh.billingCurrency();
        std::wstring balStr = L"余额 " + moneyLabel(dsh.primaryBalance(), cur) +
                              L"  今日 " + moneyLabel(dsh.todayCost(bcur), bcur);
        drawUiText(g, balStr, RectF(card.X + px(104), iy, std::max(1.f, rightEdge - (card.X + px(104))), px(17)),
                   px(11), pal.ink, true, false, true);

        iy += px(23);
        std::vector<BarPoint> dshPts;
        if (auto it = dsh.daily7.find(bcur); it != dsh.daily7.end() && !it->second.empty()) {
            for (const auto &d : it->second) dshPts.push_back({d.label, d.consumed});
        } else {
            int64_t bjDay = beijingDay(utcNow());
            for (int i = 6; i >= 0; --i) {
                int64_t bjSec = bjDay - int64_t(i) * 86400 + 28800;
                time_t tt = static_cast<time_t>(bjSec);
                struct tm ut{}; gmtime_s(&ut, &tt);
                wchar_t lb[16]{};
                if (i == 0) wcscpy_s(lb, L"今日");
                else swprintf_s(lb, L"%02d/%02d", ut.tm_mon + 1, ut.tm_mday);
                dshPts.push_back({lb, i == 0 ? dsh.todayCost(bcur).value_or(0) : 0});
            }
        }
        Color dshAccentTxt = dark ? Color(255, 125, 211, 252) : Color(255, 3, 105, 161);
        if (!dsh.balanceError.empty() && !dsh.balanceAt) {
            drawUiText(g, dsh.balanceError, RectF(card.X + px(10), iy, card.Width - px(20), px(36)), px(11), pal.warn, false, false);
        } else {
            drawWeeklyBars(RectF(card.X + px(10), iy, card.Width - px(20), px(45)), dshPts, bcur,
                           dark ? Color(240, 56, 189, 248) : Color(235, 2, 132, 199),
                           dark ? Color(165, 56, 189, 248) : Color(165, 2, 132, 199),
                           dshAccentTxt, dshSelectedDay, 10, hits.dshBars);
        }

        if (expanded && modelAreaH > 0) {
            iy += px(47);
            g.DrawLine(&sepPen, card.X + px(10), iy, card.GetRight() - px(10), iy);
            iy += px(4);
            std::wstring selLabel = (dshSelectedDay >= 0 && dshSelectedDay < int(dshPts.size())) ? dshPts[size_t(dshSelectedDay)].label : L"";
            std::wstring capTxt = !selLabel.empty()
                ? (selLabel + L" 用量明细（再点同柱返回 7 日汇总）")
                : L"近 7 日汇总（点击上方柱子查看单日）";
            drawUiText(g, capTxt, RectF(card.X + px(10), iy, card.Width - px(20), px(13)),
                       px(9.8), !selLabel.empty() ? dshAccentTxt : pal.muted, !selLabel.empty(), false);
            iy += px(15);

            RectF listR(card.X + px(10), iy, card.Width - px(20), std::max(px(24), float(modelAreaH) - px(20)));
            hits.dshScrollArea = {LONG(listR.X), LONG(listR.Y), LONG(listR.GetRight()), LONG(listR.GetBottom())};

            if (activeModels.empty()) {
                std::wstring emptyMsg = !selLabel.empty() ? (selLabel + L" 当日无消耗记录") : L"近 7 日暂无模型消耗明细";
                drawUiText(g, emptyMsg, listR, px(11), pal.muted, false, true);
            } else {
                auto saved = g.Save();
                g.SetClip(listR);
                float rowH = px(34);
                int totalContent = int(std::ceil(activeModels.size() * rowH));
                hits.dshMaxScroll = std::max(0, totalContent - int(listR.Height));
                int clampedScroll = std::clamp(dshScroll, 0, hits.dshMaxScroll);
                float ry = listR.Y - float(clampedScroll);
                for (const auto &m : activeModels) {
                    if (ry + rowH >= listR.Y && ry <= listR.GetBottom()) {
                        RectF mr(listR.X, ry, listR.Width, rowH - px(4));
                        fillRound(g, mr, px(5), dark ? Color(48, 0, 0, 0) : Color(18, 15, 23, 42));
                        drawUiText(g, wide(m.name), RectF(mr.X + px(6), mr.Y + px(2), mr.Width * 0.58f, px(14)),
                                   px(11), dark ? Color(255, 186, 230, 253) : Color(255, 3, 105, 161), true, false);
                        auto mcIt = m.costs.find(bcur);
                        std::optional<int64_t> mCost = (mcIt != m.costs.end()) ? std::optional<int64_t>(mcIt->second) : std::nullopt;
                        std::wstring rightStat = moneyLabel(mCost, bcur) + L" · " + std::to_wstring(m.requests) + L" 次";
                        drawUiText(g, rightStat, RectF(mr.X + mr.Width * 0.52f, mr.Y + px(2), mr.Width * 0.48f - px(6), px(14)),
                                   px(10.5), pal.ink, false, false, true);
                        std::wstring tok = L"命中 " + compactCount(m.hit) + L" / 未命中 " + compactCount(m.miss) +
                                           L" · 输出 " + compactCount(m.output);
                        drawUiText(g, tok, RectF(mr.X + px(6), mr.Y + px(16), mr.Width - px(12), px(13)),
                                   px(10), pal.muted, false, false);
                    }
                    ry += rowH;
                }
                g.Restore(saved);
            }
        }
        y += cardH + px(8);
    }

    // =========================================================================
    // 5. Xiaomi MiMo Block (Balance + Today + 7-Day Clickable Bars + Models)
    // =========================================================================
    if (showMimo) {
        bool expanded = (!showAll) || s.mimoDetailOpen;
        const auto &activeModels = (mimoSelectedDay >= 0 && mimoSelectedDay < 7)
            ? mimo.modelsByDay[size_t(mimoSelectedDay)] : mimo.models;
        int modelAreaH = expanded ? int(px(16 + std::min<int>(108, std::max<int>(38, int(activeModels.size()) * 36)))) : 0;
        float cardH = px(34 + 46) + float(modelAreaH) + px(6);
        RectF card(pad, y, W - 2 * pad, cardH);
        drawPanel(g, card, px(8), pal.card, pal.border);

        float iy = card.Y + px(8);
        drawMiMoGlyph(g, RectF(card.X + px(10), iy + px(0.5), px(15), px(15)), true, !dark);
        drawUiText(g, L"MiMo", RectF(card.X + px(29), iy, px(54), px(17)), px(12.5), pal.ink, true, false);

        float rightEdge = card.GetRight() - px(10);
        if (showAll) {
            float btnW = px(52);
            RectF br(rightEdge - btnW, iy, btnW, px(17));
            Color bFill = hoverTarget == 8 ? pal.active : (dark ? Color(36, 255, 105, 0) : Color(28, 255, 105, 0));
            Color bEdge = dark ? Color(95, 251, 146, 60) : Color(115, 234, 88, 12);
            drawPanel(g, br, px(4), bFill, bEdge);
            drawUiText(g, s.mimoDetailOpen ? L"收起 ▴" : L"明细 ▾", br, px(10.5),
                       dark ? Color(255, 253, 186, 116) : Color(255, 194, 65, 12), true, true);
            hits.mimoDetailBtn = {LONG(br.X), LONG(br.Y), LONG(br.GetRight()), LONG(br.GetBottom())};
            rightEdge = br.X - px(8);
        }

        auto cur = mimo.displayCurrency();
        std::wstring balStr = L"余额 " + moneyLabel(mimo.totalAvailable, cur) +
                              L"  今日 " + moneyLabel(mimo.todayCost, cur);
        drawUiText(g, balStr, RectF(card.X + px(82), iy, std::max(1.f, rightEdge - (card.X + px(82))), px(17)),
                   px(11), pal.ink, true, false, true);

        iy += px(23);
        std::vector<BarPoint> mimoPts;
        for (const auto &pt : mimo.daily7) mimoPts.push_back({pt.label, pt.consumed});
        Color mimoAccentTxt = dark ? Color(255, 253, 186, 116) : Color(255, 194, 65, 12);
        if (!mimo.balanceError.empty() && !mimo.balanceAt) {
            drawUiText(g, mimo.balanceError, RectF(card.X + px(10), iy, card.Width - px(20), px(36)), px(11), pal.warn, false, false);
        } else {
            drawWeeklyBars(RectF(card.X + px(10), iy, card.Width - px(20), px(45)), mimoPts, cur,
                           Color(245, 255, 105, 0),
                           dark ? Color(175, 251, 146, 60) : Color(175, 234, 88, 12),
                           mimoAccentTxt, mimoSelectedDay, 20, hits.mimoBars);
        }

        if (expanded && modelAreaH > 0) {
            iy += px(47);
            g.DrawLine(&sepPen, card.X + px(10), iy, card.GetRight() - px(10), iy);
            iy += px(4);
            std::wstring selLabel = (mimoSelectedDay >= 0 && mimoSelectedDay < int(mimoPts.size())) ? mimoPts[size_t(mimoSelectedDay)].label : L"";
            std::wstring capTxt = !selLabel.empty()
                ? (selLabel + L" 用量明细（再点同柱返回 7 日汇总）")
                : L"近 7 日汇总（点击上方柱子查看单日）";
            drawUiText(g, capTxt, RectF(card.X + px(10), iy, card.Width - px(20), px(13)),
                       px(9.8), !selLabel.empty() ? mimoAccentTxt : pal.muted, !selLabel.empty(), false);
            iy += px(15);

            RectF listR(card.X + px(10), iy, card.Width - px(20), std::max(px(24), float(modelAreaH) - px(20)));
            hits.mimoScrollArea = {LONG(listR.X), LONG(listR.Y), LONG(listR.GetRight()), LONG(listR.GetBottom())};

            if (activeModels.empty()) {
                std::wstring emptyMsg = !selLabel.empty() ? (selLabel + L" 当日无消耗记录") : L"近 7 日暂无模型消耗明细";
                drawUiText(g, emptyMsg, listR, px(11), pal.muted, false, true);
            } else {
                auto saved = g.Save();
                g.SetClip(listR);
                float rowH = px(34);
                int totalContent = int(std::ceil(activeModels.size() * rowH));
                hits.mimoMaxScroll = std::max(0, totalContent - int(listR.Height));
                int clampedScroll = std::clamp(mimoScroll, 0, hits.mimoMaxScroll);
                float ry = listR.Y - float(clampedScroll);
                for (const auto &m : activeModels) {
                    if (ry + rowH >= listR.Y && ry <= listR.GetBottom()) {
                        RectF mr(listR.X, ry, listR.Width, rowH - px(4));
                        fillRound(g, mr, px(5), dark ? Color(48, 0, 0, 0) : Color(18, 15, 23, 42));
                        drawUiText(g, wide(m.name), RectF(mr.X + px(6), mr.Y + px(2), mr.Width * 0.58f, px(14)),
                                   px(11), dark ? Color(255, 254, 215, 170) : Color(255, 194, 65, 12), true, false);
                        std::string mcur = m.currency.empty() ? cur : m.currency;
                        std::wstring rightStat = moneyLabel(m.consumed, mcur) + L" · " + std::to_wstring(m.requests) + L" 次";
                        drawUiText(g, rightStat, RectF(mr.X + mr.Width * 0.52f, mr.Y + px(2), mr.Width * 0.48f - px(6), px(14)),
                                   px(10.5), pal.ink, false, false, true);
                        std::wstring subRow = (m.resourceType == "plugin")
                            ? L"插件调用"
                            : (L"缓存命中 " + moneyLabel(m.cacheHit, mcur) + L" / 未命中 " + moneyLabel(m.cacheMiss, mcur));
                        drawUiText(g, subRow, RectF(mr.X + px(6), mr.Y + px(16), mr.Width - px(12), px(13)),
                                   px(10), pal.muted, false, false);
                    }
                    ry += rowH;
                }
                g.Restore(saved);
            }
        }
        y += cardH + px(8);
    }

    g.Restore(bodyClip);

    // Footer: [↻ 刷新] on far left + timestamp + settings hint on far right
    g.DrawLine(&sepPen, pad, H - px(30), W - pad, H - px(30));
    float rfW = px(52);
    RectF rfR(pad, H - px(25.5), rfW, px(17));
    drawPanel(g, rfR, px(4), hoverTarget == 6 ? pal.active : (dark ? pal.hover : pal.card), pal.border);
    drawUiText(g, L"↻ 刷新", rfR, px(10.5), hoverTarget == 6 ? pal.ink : pal.secondary, hoverTarget == 6, true);
    hits.refreshBtn = {LONG(rfR.X), LONG(rfR.Y), LONG(rfR.GetRight()), LONG(rfR.GetBottom())};

    int64_t latestTs = std::max({agy.updatedAt, cdx.updatedAt, mmx.updatedAt, dsh.balanceAt, mimo.balanceAt});
    std::wstring upd = latestTs > 0 ? L"更新 " + formatLocalTime(latestTs, false) : L"等待数据刷新";
    float updX = rfR.GetRight() + px(8);
    float rightHintW = px(82);
    drawUiText(g, upd, RectF(updX, H - px(26), std::max(1.f, W - pad - rightHintW - updX), px(18)),
               px(10.5), pal.muted, false, false);
    drawUiText(g, L"右键打开设置", RectF(W - pad - rightHintW, H - px(26), rightHintW, px(18)),
               px(10.5), pal.muted, false, false, true);
}

} // namespace aqb
