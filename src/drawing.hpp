#pragma once
#include "core.hpp"
#include "deepseek.hpp"

namespace aqb {

struct GlassPalette {
    Color deep, mid, surface, card, ink, secondary, muted, border, hover, active, accent, warn, danger, thumb;
    COLORREF inputBrush() const { return RGB(deep.GetR(), deep.GetG(), deep.GetB()); }
};

const GlassPalette &glassPalette(bool dark);

enum class BackdropMode { Solid, Acrylic, Blur };
BackdropMode configureBackdrop(HWND window, bool dark);
void paintBackdrop(Graphics &g, const GlassPalette &colors, BackdropMode mode);

struct Surface {
    int width = 1, height = 1;
    HDC dc = nullptr;
    HBITMAP dib = nullptr;
    HGDIOBJ old = nullptr;
    BYTE *pixels = nullptr;
    std::unique_ptr<Bitmap> bitmap;
    Surface(int w, int h);
    ~Surface();
    Surface(const Surface &) = delete;
    void present(HWND window, int x, int y, bool move = true);
    void savePng(const fs::path &file);
};

void roundPath(GraphicsPath &path, RectF area, float radius);
void fillRound(Graphics &g, RectF area, float radius, Color c);
void drawPanel(Graphics &g, RectF bounds, float radius, Color fill, Color edge);
float measureUiText(Graphics &g, const std::wstring &text, float size, bool bold = false);
void drawUiText(Graphics &g, const std::wstring &text, RectF area, float size, Color c,
                bool bold = false, bool centered = false, bool rightAlign = false);
void drawGlyphText(Graphics &g, const std::wstring &text, RectF area, float size, Color c, bool bold = true);

// Official embedded brand icons (lightBg selects dark-ink Codex icon on light backgrounds)
void drawAgyGlyph(Graphics &g, RectF bounds, bool active = true, bool lightBg = false);
void drawCodexGlyph(Graphics &g, RectF bounds, bool active = true, bool lightBg = false);
void drawDeepSeekGlyph(Graphics &g, RectF bounds, bool active = true, bool lightBg = false);
void releaseBrandIcons();

// Taskbar widget layout & rendering
struct WidgetLayout {
    int width = 1;
    int height = 1;
};

WidgetLayout measureBarWidget(BarKind kind, const Settings &s, const AgyState &agy,
                              const CodexState &cdx, const DeepSeekState &dsh,
                              int dpi, int taskbarHeight);

void paintBarWidget(Surface &surf, BarKind kind, const Settings &s,
                    const AgyState &agy, const CodexState &cdx, const DeepSeekState &dsh,
                    const SlotAnim &anim, int64_t nowMs, int dpi, bool hover, bool previewMode = false);

// Interactive Acrylic Flyout Card hit-test rects
struct FlyoutHitMap {
    RECT chipAgy{}, chipCdx{}, chipDsh{};
    RECT mergeSplitBtn{};
    RECT dshDetailBtn{};
    RECT dshScrollArea{};
    RECT refreshBtn{};
    int dshMaxScroll = 0;
};

struct FlyoutMetrics {
    int width = 390;
    int height = 300;
};

FlyoutMetrics measureFlyout(BarKind focusedKind, const Settings &s,
                            const AgyState &agy, const CodexState &cdx, const DeepSeekState &dsh,
                            bool showGuardToast, int dpi);

void paintFlyout(Surface &surf, BackdropMode backdrop, BarKind focusedKind, const Settings &s,
                 const AgyState &agy, const CodexState &cdx, const DeepSeekState &dsh,
                 bool showGuardToast, int dshScroll, int hoverTarget, int dpi, FlyoutHitMap &hits);

} // namespace aqb
