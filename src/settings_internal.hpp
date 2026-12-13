#pragma once
#include "settings_window.hpp"
#include "settings_stats.hpp"

namespace aqb::settings_ui {

constexpr int NavBase = 100; // 100..109
constexpr int BtnCancel = 200;
constexpr int BtnSave = 201;

// Appearance IDs
constexpr int IdTheme = 301;
constexpr int IdCombo = 302;
constexpr int IdStyle = 303;
constexpr int IdScaleSlider = 304;
constexpr int IdFlyoutScaleSlider = 319;
constexpr int IdColAgy5h = 305;
constexpr int IdColAgy7d = 306;
constexpr int IdColCdx5h = 307;
constexpr int IdColCdx7d = 308;
constexpr int IdColReset = 309;
constexpr int IdWarnColor = 310;
constexpr int IdBgOpSlider = 311;
constexpr int IdFgOpSlider = 312;
constexpr int IdPreviewAnim = 313;
constexpr int IdShowIcons = 314;
constexpr int IdLetters = 315;
constexpr int IdShowRemaining = 316;
constexpr int IdShowPercent = 317;
constexpr int IdAnimate = 318;
constexpr int IdOrderUpBase = 320;    // 320..324
constexpr int IdOrderDownBase = 325;  // 325..329
constexpr int IdOrderReset = 330;
constexpr int IdColMmx5h = 331;
constexpr int IdColMmx7d = 332;
constexpr int IdAppSubTabBase = 335;  // 335..337
constexpr int IdPreviewWarnSim = 339;
constexpr int IdStylePillBase = 340;  // 340..346 (7 styles)

// General IDs
constexpr int IdDisplayMode = 401;
constexpr int IdStartup = 402;
constexpr int IdFlyoutLayout = 403;
constexpr int IdAvoidIcons = 404;
constexpr int IdHideFullscreen = 405;

// Notification IDs
constexpr int IdTestToast = 500;
constexpr int IdNotifyMaster = 501;
constexpr int IdNotifyGemReset = 502;
constexpr int IdNotifyClaReset = 503;
constexpr int IdNotifyCdxReset = 504;
constexpr int IdNotifyOnlyUsed = 505;
constexpr int IdNotifyLow5h = 506;
constexpr int IdNotifyLow7d = 507;
constexpr int IdNotifyCardAdd = 508;
constexpr int IdNotifyCardTmr = 509;
constexpr int IdNotifyCard1h = 510;
constexpr int IdNotifyDshLow = 511;
constexpr int IdNotifyMimoLow = 512;
constexpr int IdNotifyAgy5h = 513;
constexpr int IdNotifyAgy7d = 514;
constexpr int IdNotifyCdx5h = 515;
constexpr int IdNotifyCdx7d = 516;
constexpr int IdNotifyMuteFs = 517;
constexpr int IdNotifyQuiet = 518;
constexpr int IdNotifyQuietStart = 519;
constexpr int IdNotifyDshPresetBase = 520;   // 520..523
constexpr int IdNotifyMimoPresetBase = 525;  // 525..528
constexpr int IdNotifyAgy5hPresetBase = 530; // 530..533
constexpr int IdNotifyAgy7dPresetBase = 535; // 535..538
constexpr int IdNotifyCdx5hPresetBase = 540; // 540..543
constexpr int IdNotifyCdx7dPresetBase = 545; // 545..548
constexpr int IdNotifyQuietEnd = 550;
constexpr int IdNotifyQuietAllowZero = 551;
constexpr int IdNotifySubTabBase = 555; // 555..557
constexpr int IdNotifyMmxReset = 560;
constexpr int IdNotifyMmx5h = 561;
constexpr int IdNotifyMmx7d = 562;
constexpr int IdNotifyMmx5hPresetBase = 570; // 570..573
constexpr int IdNotifyMmx7dPresetBase = 575; // 575..578

// Data Statistics (Page 3) IDs
constexpr int IdStatsOverview = 649;
constexpr int IdStatsPlatBase = 650; // 650..654 indexed by Platform (0..4)
constexpr int IdStatsRange7 = 655;
constexpr int IdStatsRange30 = 656;
constexpr int IdStatsMetricTok = 657;
constexpr int IdStatsMetricPct = 658;
constexpr int IdStatsRefresh = 659;
constexpr int IdStatsOvCost = 690;
constexpr int IdStatsOvTok = 691;
constexpr int IdStatsBarBase = 660;  // 660..689

// AGY IDs
constexpr int IdAgyEnable = 701;
constexpr int IdAgyFollow = 702;
constexpr int IdAgy5h = 703;
constexpr int IdAgy7d = 704;
constexpr int IdAgyCredits = 705;
constexpr int IdAgyBrowse = 706;
constexpr int IdAgyClearPath = 707;
constexpr int IdAgyInstall = 708;
constexpr int IdAgyStatusLine = 709;
constexpr int IdAgyInterval = 710;
constexpr int IdAgyPlan = 711;
constexpr int IdAgyShowStats = 712;
constexpr int IdAgyStatsMetric = 713;

// Codex IDs
constexpr int IdCdxEnable = 801;
constexpr int IdCdxFollow = 802;
constexpr int IdCdx5h = 803;
constexpr int IdCdx7d = 804;
constexpr int IdCdxPlanDef = 805;
constexpr int IdCdxResetCards = 806;
constexpr int IdCdxBrowse = 807;
constexpr int IdCdxClearPath = 808;
constexpr int IdCdxInterval = 809;
constexpr int IdCdxShowStats = 810;
constexpr int IdCdxStatsMetric = 811;

// MiniMax (M Plan) IDs
constexpr int IdMmxEnable = 851;
constexpr int IdMmx5h = 852;
constexpr int IdMmx7d = 853;
constexpr int IdMmxShowStats = 855;
constexpr int IdMmxRegion = 856;
constexpr int IdMmxInterval = 857;
constexpr int IdMmxTest = 858;
constexpr int IdMmxClearApi = 859;
constexpr int IdMmxPlan = 863;

// DeepSeek IDs
constexpr int IdDshEnable = 901;
constexpr int IdDshFollow = 902;
constexpr int IdDshIcon = 903;
constexpr int IdDshAcquire = 904;
constexpr int IdDshClearCred = 905;
constexpr int IdDshInterval = 906;

// MiMo IDs
constexpr int IdMimoEnable = 951;
constexpr int IdMimoIcon = 952;
constexpr int IdMimoTest = 953;
constexpr int IdMimoClearCred = 954;
constexpr int IdMimoInterval = 955;

// Advanced IDs
constexpr int IdAdvRefresh = 1001;
constexpr int IdAdvOpenDir = 1002;
constexpr int IdAdvOpenData = 1003;
constexpr int IdAdvUninstall = 1004;
constexpr int IdAdvExit = 1005;

constexpr UINT MsgTokenDone = WM_APP + 50;
constexpr UINT MsgMiMoTestDone = WM_APP + 51;
constexpr UINT MsgMiniMaxTestDone = WM_APP + 52;

inline const wchar_t *NavLabels[10] = {
    L"外观", L"常规", L"通知", L"数据统计", L"Antigravity", L"Codex", L"MiniMax", L"DeepSeek", L"MiMo", L"高级"
};

struct MiniMaxTestResult {
    std::string apiKey;
    MiniMaxState state;
};

struct SettingsTheme {
    bool dark = true;
    const GlassPalette &pal;
};

void readEditText(HWND edit, std::wstring &out);
std::string readEditTextUtf8(HWND edit);

void addHit(SettingsWindow &sw, int id, RectF r, int type, const RectF &viewR);
void drawSwitch(Graphics &g, RectF r, bool on, Color accent, bool dark);
void drawSliderCtrl(Graphics &g, RectF r, double frac, Color accent, bool dark);
void drawRowTitle(const SettingsWindow &sw, Graphics &g, const GlassPalette &pal, float cx, float y, float cw,
                  const std::wstring &t, const std::wstring &sub);
void drawToggleRow(SettingsWindow &sw, Graphics &g, const GlassPalette &pal, bool dark, const RectF &viewR,
                   float cx, float cw, float &y, int id, const std::wstring &t, const std::wstring &sub, bool on);
void drawDropdownRow(SettingsWindow &sw, Graphics &g, const GlassPalette &pal, const RectF &viewR,
                     float cx, float cw, float &y, int id, const std::wstring &t, const std::wstring &sub, const std::wstring &val);
void drawActionRow(SettingsWindow &sw, Graphics &g, const GlassPalette &pal, bool dark, const RectF &viewR,
                   float cx, float cw, float &y, int id, const std::wstring &t, const std::wstring &sub,
                   const std::wstring &btnTxt, bool danger = false);
void drawSliderRow(SettingsWindow &sw, Graphics &g, const GlassPalette &pal, bool dark, const RectF &viewR,
                   float cx, float cw, float &y, int id, const std::wstring &t, const std::wstring &sub,
                   double frac, const std::wstring &valTxt);
void drawPageHeader(const SettingsWindow &sw, Graphics &g, const GlassPalette &pal,
                    float cx, float cw, float &y, const std::wstring &title, const std::wstring &desc);
int showChoiceMenu(HWND owner, POINT screenPt, const std::vector<std::wstring> &items, int current);

} // namespace aqb::settings_ui
