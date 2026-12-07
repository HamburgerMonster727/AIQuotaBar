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

static void drawTightNumber(Graphics &g, const std::wstring &text, RectF area, float size, Color c,
                            bool bold, bool centered) {
    FontFamily en(L"Segoe UI");
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    SolidBrush br(c);
    StringFormat fmt(StringFormat::GenericTypographic());
    fmt.SetFormatFlags(StringFormatFlagsNoWrap | StringFormatFlagsMeasureTrailingSpaces);
    fmt.SetLineAlignment(StringAlignmentCenter);
    fmt.SetAlignment(centered ? StringAlignmentCenter : StringAlignmentNear);
    fmt.SetTrimming(StringTrimmingNone);
    for (float sz = size; sz >= 7.f; sz -= 0.5f) {
        Font font(&en, sz, bold ? FontStyleBold : FontStyleRegular, UnitPixel);
        RectF m;
        g.MeasureString(text.c_str(), -1, &font, PointF(0, 0), &fmt, &m);
        if (m.Width <= area.Width || sz <= 7.5f) {
            g.DrawString(text.c_str(), -1, &font, area, &fmt, &br);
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

// ============================================================================
// Taskbar 7-Style Renderer & 3-in-1 Merged Capsule
// ============================================================================

static Color slotAccentColor(const std::string &hex, bool is5h, const std::optional<WindowQuota> &q,
                             bool warnColoring, bool stale) {
    if (stale) return Color(255, 130, 136, 148);
    if (warnColoring && q) {
        if (q->remaining <= 10.0) return Color(255, 239, 68, 68);
        if (is5h && q->remaining <= 20.0) return Color(255, 251, 146, 60);
    }
    return parseColor(hex, Color(255, 96, 165, 250));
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
};

static int styleCellWidth(const std::string &style, bool percent) {
    if (style == "gauges") return percent ? 67 : 55;
    if (style == "badges") return percent ? 68 : 56;
    if (style == "outlined") return 34;
    if (style == "ticks") return percent ? 66 : 54;
    if (style == "side") return percent ? 48 : 38;
    return percent ? 46 : 36; // underline, plain
}

static void drawQuotaSlots(Graphics &g, RectF area, const std::vector<QuotaSlot> &slots,
                           const Settings &s, bool light, bool stale) {
    if (slots.empty()) return;
    float sc = area.Height / 30.f;
    float cellW = area.Width / float(slots.size());
    const auto &pref = s.pref();
    Color track = light ? Color(255, 190, 198, 210) : Color(255, 76, 84, 100);
    Color ink = light ? Color(255, 28, 30, 36) : Color(255, 245, 246, 250);

    for (size_t i = 0; i < slots.size(); ++i) {
        const auto &sl = slots[i];
        double fill = sl.q ? (pref.remaining ? sl.q->remaining : 100.0) * (pref.animate ? sl.progress : 1.0) : 0.0;
        RectF cell(area.X + cellW * float(i) + 1.5f * sc, area.Y + 1.f * sc,
                   cellW - 3.f * sc, area.Height - 2.f * sc);
        RectF txt = cell;
        Color acc = sl.accent;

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
            drawTightNumber(g, numberLabel(sl.q, pref.percent), txt, 13.5f * sc, stale ? acc : ink, true, false);
            continue;
        }
        if (s.style == "outlined") {
            float d = std::max(1.f, std::min(cell.Width, cell.Height) - 2.f * sc);
            RectF ring(cell.X + (cell.Width - d) * 0.5f, cell.Y + (cell.Height - d) * 0.5f, d, d);
            Pen base(track, 2.f * sc), pen(acc, 2.f * sc);
            g.DrawEllipse(&base, ring);
            if (fill > 0) g.DrawArc(&pen, ring, -90.f, float(fill * 3.6));
            drawGlyphText(g, numberLabel(sl.q, pref.percent),
                          RectF(ring.X + 2.5f * sc, ring.Y + 2.5f * sc, ring.Width - 5 * sc, ring.Height - 5 * sc),
                          10.5f * sc, stale ? acc : ink, true);
            continue;
        }
        if (s.style == "badges" || s.style == "ticks") {
            float tagH = 16.f * sc;
            float tagY = cell.Y + (cell.Height - (s.style == "ticks" ? 4.f * sc : 0.f) - tagH) * 0.5f;
            float tagW = (s.style == "badges" ? 20.5f : 19.f) * sc;
            RectF tag(cell.X + 0.5f * sc, tagY, tagW, tagH);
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
            txt = RectF(bar.GetRight() + 4.f * sc, cell.Y, cell.GetRight() - bar.GetRight() - 4.f * sc, cell.Height);
        }

        double numProg = (s.style == "plain" && pref.animate) ? sl.progress : 1.0;
        Color numCol = (stale || s.style == "plain") ? acc : ink;
        drawTightNumber(g, numberLabel(sl.q, pref.percent, numProg), txt, 13.5f * sc, numCol, true,
                        s.style == "underline" || s.style == "plain");
    }
}

static int measurePieceWidth(BarKind piece, const Settings &s, const AgyState & /*agy*/,
                             const CodexState &cdx, const DeepSeekState &dsh, double scale) {
    if (piece == BarKind::DeepSeek) {
        int iconW = (s.showBrandIcons && s.dshShowIcon) ? int(std::lround(22 * scale)) : 0;
        auto cur = dsh.currency();
        auto bcur = dsh.billingCurrency();
        std::wstring v1 = moneyLabel(dsh.primaryBalance(), cur);
        std::wstring v2 = moneyLabel(dsh.todayCost(bcur), bcur);
        int labelColW = int(std::lround(38 * scale));
        int valColW = int(std::lround(std::max(v1.size(), v2.size()) * 8.2 * scale)) + int(std::lround(10 * scale));
        return iconW + labelColW + std::max(int(std::lround(52 * scale)), valColW);
    }
    int slots = 0;
    if (piece == BarKind::Agy) slots = int(s.agyShow5h) + int(s.agyShow7d);
    else if (piece == BarKind::Codex) slots = int(s.cdxHourVisible(cdx)) + int(s.cdxWeekVisible(cdx));
    if (slots == 0) slots = 1;
    int iconW = s.showBrandIcons ? int(std::lround(22 * scale)) : 0;
    int cellW = int(std::lround(styleCellWidth(s.style, s.pref().percent) * scale));
    return iconW + slots * cellW;
}

WidgetLayout measureBarWidget(BarKind kind, const Settings &s, const AgyState &agy,
                              const CodexState &cdx, const DeepSeekState &dsh,
                              int dpi, int taskbarHeight) {
    double scale = s.scale * dpi / 96.0;
    int maxH = std::max(24, taskbarHeight - 6);
    int h = std::min(maxH, std::max(26, int(std::lround(32.0 * scale))));
    double effScale = double(h) / 32.0;
    int padX = int(std::lround(16.0 * effScale));
    int divW = int(std::lround(16.0 * effScale));

    if (kind != BarKind::Merged) {
        int w = padX + measurePieceWidth(kind, s, agy, cdx, dsh, effScale);
        return {std::max(36, w), h};
    }

    std::vector<BarKind> active;
    if (s.agyEnabled) active.push_back(BarKind::Agy);
    if (s.cdxEnabled) active.push_back(BarKind::Codex);
    if (s.dshEnabled) active.push_back(BarKind::DeepSeek);
    if (active.empty()) active.push_back(BarKind::Agy);

    int totalW = padX;
    for (size_t i = 0; i < active.size(); ++i) {
        if (i > 0) totalW += divW;
        totalW += measurePieceWidth(active[i], s, agy, cdx, dsh, effScale);
    }
    return {std::max(44, totalW), h};
}

static void drawSinglePiece(Graphics &g, BarKind piece, RectF area, const Settings &s,
                            const AgyState &agy, const CodexState &cdx, const DeepSeekState &dsh,
                            const SlotAnim &anim, int64_t nowMs, bool light) {
    float sc = area.Height / 30.f;
    float x = area.X;

    if (piece == BarKind::DeepSeek) {
        if (s.showBrandIcons && s.dshShowIcon) {
            float gs = 16.f * sc;
            drawDeepSeekGlyph(g, RectF(x, area.Y + (area.Height - gs) * 0.5f, gs, gs), true, light);
            x += gs + 6.f * sc;
        }
        auto cur = dsh.currency();
        auto bcur = dsh.billingCurrency();
        std::wstring valTop = moneyLabel(dsh.primaryBalance(), cur);
        std::wstring valBot = moneyLabel(dsh.todayCost(bcur), bcur);
        Color ink = light ? Color(255, 18, 22, 30) : Color(255, 250, 252, 255);
        Color sub = light ? Color(255, 58, 66, 82) : Color(255, 212, 218, 232);
        float fontSz = 12.4f * sc;
        float rowH = area.Height * 0.50f;
        float measuredLbl = std::max(measureUiText(g, L"余额", fontSz, true), measureUiText(g, L"今日", fontSz, true));
        float labelW = std::ceil(measuredLbl) + 8.f * sc;
        float valX = x + labelW + 2.f * sc;
        float valW = std::max(1.f, area.GetRight() - valX);
        // Same larger bold font for both rows + dynamically measured label column (never truncates)
        drawUiText(g, L"余额", RectF(x, area.Y, labelW, rowH), fontSz, ink, true, false);
        drawUiText(g, valTop, RectF(valX, area.Y, valW, rowH), fontSz, ink, true, false);
        drawUiText(g, L"今日", RectF(x, area.Y + rowH, labelW, rowH), fontSz, sub, true, false);
        drawUiText(g, valBot, RectF(valX, area.Y + rowH, valW, rowH), fontSz, sub, true, false);
        return;
    }

    if (s.showBrandIcons) {
        float gs = 16.f * sc;
        RectF gr(x, area.Y + (area.Height - gs) * 0.5f, gs, gs);
        if (piece == BarKind::Agy) drawAgyGlyph(g, gr, true, light);
        else drawCodexGlyph(g, gr, true, light);
        x += gs + 6.f * sc;
    }

    std::vector<QuotaSlot> slots;
    bool stale = false;
    if (piece == BarKind::Agy) {
        stale = agy.stale(s.agyInterval);
        if (s.agyShow5h)
            slots.push_back({true, agy.gemini5h, slotAccentColor(s.agy5hColor, true, agy.gemini5h, s.warnColoring, stale),
                             anim.progress(anim.agy5hStart, nowMs)});
        if (s.agyShow7d)
            slots.push_back({false, agy.gemini7d, slotAccentColor(s.agy7dColor, false, agy.gemini7d, s.warnColoring, stale),
                             anim.progress(anim.agy7dStart, nowMs)});
    } else {
        stale = cdx.stale(s.cdxInterval);
        if (s.cdxHourVisible(cdx))
            slots.push_back({true, cdx.hour, slotAccentColor(s.cdx5hColor, true, cdx.hour, s.warnColoring, stale),
                             anim.progress(anim.cdx5hStart, nowMs)});
        if (s.cdxWeekVisible(cdx))
            slots.push_back({false, cdx.week, slotAccentColor(s.cdx7dColor, false, cdx.week, s.warnColoring, stale),
                             anim.progress(anim.cdx7dStart, nowMs)});
    }
    drawQuotaSlots(g, RectF(x, area.Y, std::max(1.f, area.GetRight() - x), area.Height), slots, s, light, stale);
}

void paintBarWidget(Surface &surf, BarKind kind, const Settings &s,
                    const AgyState &agy, const CodexState &cdx, const DeepSeekState &dsh,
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
        double effScale = double(surf.height) / 32.0;
        float pad = float(8.0 * effScale);
        float divW = float(16.0 * effScale);
        float innerH = float(surf.height) - 2.f;

        if (kind != BarKind::Merged) {
            drawSinglePiece(tg, kind, RectF(pad, 1.f, float(surf.width) - 2 * pad, innerH),
                            s, agy, cdx, dsh, anim, nowMs, lightInk);
            return;
        }
        std::vector<BarKind> active;
        if (s.agyEnabled) active.push_back(BarKind::Agy);
        if (s.cdxEnabled) active.push_back(BarKind::Codex);
        if (s.dshEnabled) active.push_back(BarKind::DeepSeek);
        if (active.empty()) active.push_back(BarKind::Agy);

        float cx = pad;
        Pen divPen(lightInk ? Color(55, 30, 41, 59) : Color(55, 255, 255, 255), 1.f);
        for (size_t i = 0; i < active.size(); ++i) {
            if (i > 0) {
                float dx = cx + divW * 0.5f;
                tg.DrawLine(&divPen, dx, float(surf.height) * 0.22f, dx, float(surf.height) * 0.78f);
                cx += divW;
            }
            float pw = float(measurePieceWidth(active[i], s, agy, cdx, dsh, effScale));
            drawSinglePiece(tg, active[i], RectF(cx, 1.f, pw, innerH), s, agy, cdx, dsh, anim, nowMs, lightInk);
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

FlyoutMetrics measureFlyout(BarKind focusedKind, const Settings &s,
                            const AgyState &agy, const CodexState &cdx, const DeepSeekState &dsh,
                            bool showGuardToast, int dpi) {
    double fScale = std::clamp(s.flyoutScale, 0.7, 1.4) * dpi / 96.0;
    auto px = [&](double v) { return int(std::lround(v * fScale)); };
    bool showAll = (focusedKind == BarKind::Merged);
    bool showAgy = showAll ? s.agyEnabled : (focusedKind == BarKind::Agy);
    bool showCdx = showAll ? s.cdxEnabled : (focusedKind == BarKind::Codex);
    bool showDsh = showAll ? s.dshEnabled : (focusedKind == BarKind::DeepSeek);

    int h = px(14 + 34 + 10); // top padding + quick-control strip + divider
    if (showGuardToast) h += px(28);

    if (showAgy) {
        bool hasClaude = agy.claude5h.has_value() || agy.claude7d.has_value();
        int rows = s.flyoutGrid ? (hasClaude ? 2 : 1) : (int(agy.gemini5h.has_value()) + int(agy.gemini7d.has_value()) + int(agy.claude5h.has_value()) + int(agy.claude7d.has_value()));
        rows = std::max(1, rows);
        h += px(34 + rows * (s.flyoutGrid ? 48 : 34) + 12);
    }
    if (showCdx) {
        bool hasResetRow = s.cdxShowResetCards && cdx.resetCards.availableCount > 0 && cdx.resetCards.hasExpiryField && cdx.resetCards.nearestExpiresAt > 0;
        h += px(34 + 48 + (hasResetRow ? 24 : 0) + 12);
    }
    if (showDsh) {
        bool expanded = (!showAll) || s.dshDetailOpen;
        int modelArea = expanded ? px(std::min<int>(108, std::max<int>(44, int(dsh.models.size()) * 36))) : 0;
        h += px(34 + 30 + 12) + modelArea;
    }
    h += px(28 + 10); // footer + bottom padding
    return {px(396), std::clamp(h, px(160), px(620))};
}

void paintFlyout(Surface &surf, BackdropMode backdrop, BarKind focusedKind, const Settings &s,
                 const AgyState &agy, const CodexState &cdx, const DeepSeekState &dsh,
                 bool showGuardToast, int dshScroll, int hoverTarget, int dpi, FlyoutHitMap &hits) {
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

    auto drawChip = [&](BarKind k, const std::wstring &lbl, bool on, Color accent, int hId, RECT &outRect) {
        bool locked = on && singleLeft;
        float cw = px(locked ? 68 : 58);
        RectF r(cx, y, cw, chipH);
        Color fill = on ? Color(55, accent.GetR(), accent.GetG(), accent.GetB())
                        : (hoverTarget == hId ? pal.hover : pal.card);
        Color edge = on ? Color(135, accent.GetR(), accent.GetG(), accent.GetB()) : pal.border;
        drawPanel(g, r, px(6), fill, edge);

        RectF gr(r.X + px(6), r.Y + (r.Height - px(14)) * 0.5f, px(14), px(14));
        if (k == BarKind::Agy) drawAgyGlyph(g, gr, on, !dark);
        else if (k == BarKind::Codex) drawCodexGlyph(g, gr, on, !dark);
        else drawDeepSeekGlyph(g, gr, on, !dark);

        std::wstring text = lbl + (locked ? L" *" : L"");
        drawUiText(g, text, RectF(gr.GetRight() + px(4), r.Y, r.GetRight() - gr.GetRight() - px(6), r.Height),
                   px(11.5), on ? pal.ink : pal.muted, on, false);
        outRect = {LONG(r.X), LONG(r.Y), LONG(r.GetRight()), LONG(r.GetBottom())};
        cx += cw + px(6);
    };

    drawChip(BarKind::Agy, L"AGY", s.agyEnabled, Color(255, 96, 165, 250), 1, hits.chipAgy);
    drawChip(BarKind::Codex, L"CDX", s.cdxEnabled, Color(255, 52, 211, 153), 2, hits.chipCdx);
    drawChip(BarKind::DeepSeek, L"DSH", s.dshEnabled, Color(255, 56, 189, 248), 3, hits.chipDsh);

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

    bool showAll = (focusedKind == BarKind::Merged);
    bool showAgy = showAll ? s.agyEnabled : (focusedKind == BarKind::Agy);
    bool showCdx = showAll ? s.cdxEnabled : (focusedKind == BarKind::Codex);
    bool showDsh = showAll ? s.dshEnabled : (focusedKind == BarKind::DeepSeek);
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

    // =========================================================================
    // 2. Antigravity Block (Gemini 5h/7d + Claude 5h/7d + AI Credits)
    // =========================================================================
    if (showAgy) {
        bool hasClaude = agy.claude5h.has_value() || agy.claude7d.has_value();
        int rows = s.flyoutGrid ? (hasClaude ? 2 : 1) : std::max(1, int(agy.gemini5h.has_value()) + int(agy.gemini7d.has_value()) + int(agy.claude5h.has_value()) + int(agy.claude7d.has_value()));
        float cardH = px(32 + rows * (s.flyoutGrid ? 48 : 34) + 6);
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
        // Right side: AI Credits pill matching Codex Reset Cards style & following Antigravity plan color
        if (s.agyShowCredits && agy.aiCredits) {
            int64_t val = std::llround(*agy.aiCredits);
            std::wstring pill = L"Credits " + std::to_wstring(val);
            float pw = std::max(px(74), measureUiText(g, pill, px(10.5), true) + px(18));
            RectF pr(card.GetRight() - px(10) - pw, iy, pw, px(17));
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
        y += cardH + px(8);
    }

    // =========================================================================
    // 3. Codex Block (5h & 7d + Reset Card Count & Nearest Expiry)
    // =========================================================================
    if (showCdx) {
        bool hasCards = s.cdxShowResetCards && cdx.resetCards.availableCount > 0;
        bool hasExpiry = hasCards && cdx.resetCards.hasExpiryField && cdx.resetCards.nearestExpiresAt > 0;
        float cardH = px(32 + 48 + (hasExpiry ? 24 : 0) + 6);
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
        if (hasCards) {
            std::wstring pill = L"↻ 重置卡 ×" + std::to_wstring(cdx.resetCards.availableCount);
            float pw = px(82);
            RectF pr(card.GetRight() - px(10) - pw, iy, pw, px(17));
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
        y += cardH + px(8);
    }

    // =========================================================================
    // 4. DeepSeek (DSH) Block (Balance + Today + 24h Bars + Scrollable Models)
    // =========================================================================
    if (showDsh) {
        bool expanded = (!showAll) || s.dshDetailOpen;
        int modelAreaH = expanded ? int(px(std::min<int>(108, std::max<int>(44, int(dsh.models.size()) * 36)))) : 0;
        float cardH = px(34 + 28) + float(modelAreaH) + px(6);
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
        if (!dsh.balanceError.empty() && !dsh.balanceAt) {
            drawUiText(g, dsh.balanceError, RectF(card.X + px(10), iy, card.Width - px(20), px(22)), px(11), pal.warn, false, false);
        } else {
            // 24-hour spend mini bar chart
            RectF chartR(card.X + px(10), iy, card.Width - px(20), px(22));
            std::array<int64_t, 24> hrs{};
            if (auto it = dsh.hourly.find(bcur); it != dsh.hourly.end()) hrs = it->second;
            int64_t peak = 1;
            for (auto v : hrs) peak = std::max(peak, v);
            float bw = (chartR.Width - 23.f * 2.f) / 24.f;
            for (int i = 0; i < 24; ++i) {
                float bh = std::max(px(2.5), chartR.Height * float(double(hrs[i]) / double(peak)));
                Color bc = hrs[i] > 0 ? (dark ? Color(200, 56, 189, 248) : Color(220, 2, 132, 199))
                                      : (dark ? Color(36, 255, 255, 255) : Color(42, 15, 23, 42));
                fillRound(g, RectF(chartR.X + i * (bw + 2.f), chartR.GetBottom() - bh, bw, bh), 1.5f, bc);
            }
        }

        if (expanded && modelAreaH > 0) {
            iy += px(28);
            g.DrawLine(&sepPen, card.X + px(10), iy, card.GetRight() - px(10), iy);
            iy += px(5);
            RectF listR(card.X + px(10), iy, card.Width - px(20), float(modelAreaH) - px(6));
            hits.dshScrollArea = {LONG(listR.X), LONG(listR.Y), LONG(listR.GetRight()), LONG(listR.GetBottom())};

            if (dsh.models.empty()) {
                drawUiText(g, L"今日暂无模型消耗明细", listR, px(11), pal.muted, false, true);
            } else {
                auto saved = g.Save();
                g.SetClip(listR);
                float rowH = px(34);
                int totalContent = int(std::ceil(dsh.models.size() * rowH));
                hits.dshMaxScroll = std::max(0, totalContent - int(listR.Height));
                int clampedScroll = std::clamp(dshScroll, 0, hits.dshMaxScroll);
                float ry = listR.Y - float(clampedScroll);
                for (const auto &m : dsh.models) {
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

    // Footer: [↻ 刷新] on far left + timestamp + settings hint on far right
    g.DrawLine(&sepPen, pad, H - px(30), W - pad, H - px(30));
    float rfW = px(52);
    RectF rfR(pad, H - px(25.5), rfW, px(17));
    drawPanel(g, rfR, px(4), hoverTarget == 6 ? pal.active : (dark ? pal.hover : pal.card), pal.border);
    drawUiText(g, L"↻ 刷新", rfR, px(10.5), hoverTarget == 6 ? pal.ink : pal.secondary, hoverTarget == 6, true);
    hits.refreshBtn = {LONG(rfR.X), LONG(rfR.Y), LONG(rfR.GetRight()), LONG(rfR.GetBottom())};

    int64_t latestTs = std::max({agy.updatedAt, cdx.updatedAt, dsh.balanceAt});
    std::wstring upd = latestTs > 0 ? L"更新 " + formatLocalTime(latestTs, false) : L"等待数据刷新";
    float updX = rfR.GetRight() + px(8);
    float rightHintW = px(82);
    drawUiText(g, upd, RectF(updX, H - px(26), std::max(1.f, W - pad - rightHintW - updX), px(18)),
               px(10.5), pal.muted, false, false);
    drawUiText(g, L"右键打开设置", RectF(W - pad - rightHintW, H - px(26), rightHintW, px(18)),
               px(10.5), pal.muted, false, false, true);
}

} // namespace aqb
