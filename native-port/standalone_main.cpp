#include "standalone_api.h"
#include <shellapi.h>
#include <shlobj.h>
#include <commctrl.h>
#include <uxtheme.h>
#include <dwmapi.h>
#include <windowsx.h>
#include <array>
#include <algorithm>
#include <cstdlib>
#include <vector>
#include <string>

BOOL WhTool_ModInit();
void WhTool_ModSettingsChanged();
void WhTool_ModUninit();

namespace {
constexpr wchar_t kHostClass[] = L"DinamikAda.StandaloneHost";
constexpr UINT kSettingsSaveCommand = 1101;
constexpr UINT kSettingsCancelCommand = 1102;
constexpr UINT kSettingsNavCommandBase = 1200;
constexpr UINT kSettingsDropdownCommandBase = 4000;
constexpr UINT kSettingsScrollBarCommand = 4200;
constexpr int kSettingsCategoryCount = 10;
constexpr UINT_PTR kSettingsWatchTimer = 21;
constexpr UINT kSettingsLayoutMessage = WM_APP + 0x53;
constexpr wchar_t kSettingsClass[] = L"DinamikAda.SettingsWindow";
HWND g_host{};
HWND g_settingsWindow{};
HWND g_settingsViewport{};
bool g_settingsStartOnSecondary{};
std::array<HWND, kSettingsCategoryCount> g_settingsNavButtons{};
HWND g_settingsDescription{};
HWND g_settingsScrollBar{};
HWND g_saveButton{};
HWND g_closeButton{};
FILETIME g_lastSettingsWrite{};
FILETIME g_pendingSettingsWrite{};
DWORD g_lastSettingsSize{};
DWORD g_pendingSettingsSize{};
ULONGLONG g_pendingSettingsSince{};
void ReadSettingsStamp(FILETIME& writeTime, DWORD& size);

struct SettingDef {
    int page;
    const wchar_t* section;
    const wchar_t* key;
    const wchar_t* label;
    const wchar_t* fallback;
    const wchar_t* options;
};

struct SettingControl {
    HWND input{};
    HWND dropdownButton{};
    HWND label{};
    HWND sectionLabel{};
    int y{};
    int sectionY{};
    int height{48};
    bool section{};
    bool checked{};
};

const std::vector<SettingDef>& SettingsDefinitions() {
    static const std::vector<SettingDef> settings = {
        {0,L"Appearance",L"Position",L"Ada konumu",L"top-center",L"top-center=Üst orta|top-left=Üst sol|top-right=Üst sağ|bottom-center=Alt orta|bottom-left=Alt sol|bottom-right=Alt sağ"},
        {0,L"Appearance",L"TargetMonitor",L"Hedef ekran",L"primary",L"primary=Ana ekran|follow-mouse=Fareyi izle|all=Tüm ekranlar"},
        {0,L"Appearance",L"SizeScale",L"Ada boyutu (0.7–1.6)",L"1.0",nullptr},
        {0,L"Appearance",L"ShapeStyle",L"Ada biçimi",L"default",L"default=Varsayılan|pill=Kapsül|notch=Çentik|win11=Windows 11"},
        {0,L"Appearance",L"StripMode",L"Şerit görünümünü kullan",L"0",nullptr},
        {0,L"Appearance",L"StripSensitivity",L"Şerit duyarlılığı",L"medium",L"low=Düşük|medium=Orta|high=Yüksek"},
        {0,L"Appearance",L"ProgressStyle",L"İlerleme çubuğu",L"slim",L"slim=İnce|wave=Dalga|squiggle=Kıvrımlı"},
        {0,L"Appearance",L"SpectrumStyle",L"Ses görselleştiricisi",L"bars",L"bars=Çubuklar|orb=Küre|plasma=Plazma|matrix=Matris"},
        {0,L"Appearance",L"AutoDpiScale",L"Ekran ölçeğine uyarla",L"1",nullptr},
        {0,L"Appearance",L"OffsetX",L"Yatay konum (piksel)",L"0",nullptr},
        {0,L"Appearance",L"OffsetY",L"Dikey konum (piksel)",L"0",nullptr},
        {0,L"Appearance",L"SeparateExpandedOffsetY",L"Açık görünüm için ayrı dikey konum",L"0",nullptr},
        {0,L"Appearance",L"OffsetYExpanded",L"Açık görünüm dikey konumu",L"0",nullptr},
        {0,L"Appearance",L"BorderMergedMode",L"Birleşik kenarlık",L"0",nullptr},
        {1,L"Behavior",L"AlwaysOnTop",L"Her zaman üstte göster",L"1",nullptr},
        {1,L"Behavior",L"AutoStart",L"Windows açıldığında Dinamik Ada'yı başlat",L"1",nullptr},
        {1,L"Behavior",L"ExpandOnHover",L"Üzerine gelince genişlet",L"1",nullptr},
        {1,L"Behavior",L"AutoHideIdleSeconds",L"Boştayken gizleme (saniye, 0=kapalı)",L"0",nullptr},
        {1,L"Behavior",L"AutoHideFullscreen",L"Tam ekranda gizle",L"1",nullptr},
        {1,L"Behavior",L"UnhideOnHover",L"Üzerine gelince göster",L"1",nullptr},
        {2,L"Animations",L"TargetFPS",L"Hedef yenileme hızı",L"auto",L"auto=Otomatik|60=60 FPS|120=120 FPS|144=144 FPS|240=240 FPS|360=360 FPS"},
        {2,L"Animations",L"AnimationStyle",L"Animasyon biçimi",L"default",L"smooth=Yumuşak|default=Varsayılan|bouncy=Esnek|snappy=Çevik"},
        {2,L"Animations",L"AnimationSpeed",L"Animasyon hızı",L"normal",L"slow=Yavaş|normal=Normal|fast=Hızlı"},
        {2,L"Animations",L"ExpandedMediaTransitions",L"Medya geçişlerini canlandır",L"0",nullptr},
        {2,L"Animations",L"PillCoverSpin",L"Kapak değişimini döndür",L"0",nullptr},
        {3,L"Themes",L"ThemePreset",L"Tema",L"obsidian",L"obsidian=Obsidyen|graphite=Grafit|slate=Arduvaz|nord=Nord|evergreen=Herdemyeşil|espresso=Espresso|plum=Erik|porcelain=Porselen"},
        {3,L"Themes",L"PillOpacity",L"Ada saydamlığı (0–100)",L"96",nullptr},
        {3,L"Themes",L"TintIntensity",L"Arka plan tonu (0–100)",L"72",nullptr},
        {3,L"Themes",L"BackdropMaterial",L"Arka plan malzemesi",L"none",L"none=Kapalı|mica=Mika|acrylic=Akrilik|blur=Bulanık"},
        {3,L"Themes",L"BackdropFillOpacity",L"Arka plan dolgu opaklığı",L"45",nullptr},
        {3,L"Themes",L"BackdropTint",L"Akrilik renk tonu",L"55",nullptr},
        {3,L"Themes",L"MaterialDepth",L"Derinlik gölgelendirmesi",L"1",nullptr},
        {3,L"Themes",L"DropShadow",L"Yumuşak gölge",L"1",nullptr},
        {3,L"Themes",L"AccentBloom",L"Vurgu parıltısı (0–200)",L"100",nullptr},
        {3,L"Themes",L"TextScale",L"Yazı boyutu (70–160)",L"100",nullptr},
        {3,L"Themes",L"AccentColorMode",L"Vurgu rengi kaynağı",L"system",L"auto=Kapak görselinden|system=Windows rengi|custom=Özel"},
        {3,L"Themes",L"CustomAccentHex",L"Özel vurgu rengi (#RRGGBB)",L"#4cc9f0",nullptr},
        {3,L"Themes",L"CalendarAccent",L"Takvim vurgu rengi",L"red",L"red=Kırmızı|blue=Mavi|green=Yeşil|purple=Mor|orange=Turuncu"},
        {3,L"Themes",L"ClockAccentGlow",L"Saat çevresinde ışık göster",L"1",nullptr},
        {3,L"Themes",L"FontFamily",L"Yazı tipi (boş=varsayılan)",L"",nullptr},
        {3,L"Themes",L"ContourBorderMode",L"Kenar çizgisi",L"default",L"default=Varsayılan|auto=Kapaktan al|borderless=Çizgisiz|custom=Özel"},
        {3,L"Themes",L"ContourBorderHex",L"Kenar çizgisi rengi (#RRGGBB)",L"#1E1E22",nullptr},
        {3,L"Themes",L"PillBgColor",L"Ada arka plan rengi",L"#08080A",nullptr},
        {3,L"Themes",L"TextPrimaryColor",L"Ana yazı rengi",L"#FFFFFF",nullptr},
        {3,L"Themes",L"TextSecondaryColor",L"İkincil yazı rengi",L"#9B9BA5",nullptr},
        {5,L"Indicators",L"PrivacyDots",L"Mikrofon ve kamera göstergeleri",L"1",nullptr},
        {5,L"Indicators",L"PrivacyDotsMic",L"Mikrofon göstergesi",L"1",nullptr},
        {5,L"Indicators",L"PrivacyDotsMicHex",L"Mikrofon nokta rengi",L"#FF9500",nullptr},
        {5,L"Indicators",L"PrivacyDotsCam",L"Kamera göstergesi",L"1",nullptr},
        {5,L"Indicators",L"PrivacyDotsCamHex",L"Kamera nokta rengi",L"#34C759",nullptr},
        {5,L"Modules",L"Media",L"Medya bilgisi ve kontrolleri",L"1",nullptr},
        {5,L"Modules",L"MediaAutoExpand",L"Parça değişince tam paneli otomatik aç",L"0",nullptr},
        {5,L"Modules",L"MediaPillClock",L"Küçük medya hapında saati göster",L"0",nullptr},
        {5,L"Modules",L"Volume",L"Ses göstergesi",L"1",nullptr},
        {5,L"Modules",L"Brightness",L"Parlaklık göstergesi",L"1",nullptr},
        {5,L"Modules",L"CapsLock",L"Caps Lock / Num Lock uyarısı",L"1",nullptr},
        {5,L"Modules",L"Battery",L"Pil uyarıları",L"1",nullptr},
        {5,L"Modules",L"BluetoothIndicator",L"Bluetooth bağlantı uyarıları",L"1",nullptr},
        {5,L"Modules",L"BluetoothShowBattery",L"Bluetooth pil düzeyini göster",L"1",nullptr},
        {5,L"Modules",L"Progress",L"İlerleme bildirimleri",L"1",nullptr},
        {5,L"Modules",L"TimerModule",L"Odak sayacı",L"1",nullptr},
        {5,L"Modules",L"Clipboard",L"Pano önizlemesi",L"1",nullptr},
        {6,L"Modules",L"StatusCountdownProgress",L"Durum kartında geri sayım çubuğu",L"0",nullptr},
        {6,L"Modules",L"DoNotDisturbIndicator",L"Rahatsız Etme bildirimi",L"1",nullptr},
        {6,L"Modules",L"NotificationRespectDnD",L"Bildirimlerde Rahatsız Etme'ye uy",L"1",nullptr},
        {6,L"Modules",L"HardwareMonitorModule",L"Donanım monitörü",L"1",nullptr},
        {6,L"Modules",L"GameOverlay",L"Oyun modu",L"0",nullptr},
        {6,L"Modules",L"ShowMetricText",L"Oyun ölçümlerinde etiket göster",L"0",nullptr},
        {6,L"Modules",L"Weather",L"Hava durumu",L"1",nullptr},
        {6,L"Modules",L"WeatherCity",L"Hava durumu şehri (örn. İstanbul; boş=otomatik, wttr.in)",L"",nullptr},
        {6,L"Modules",L"WeatherFahrenheit",L"Fahrenheit kullan",L"0",nullptr},
        {6,L"Modules",L"MediaTabLyrics",L"Medya görünümünde söz düğmesi",L"0",nullptr},
        {7,L"Modules",L"Lyrics",L"Şarkı sözlerini getir",L"1",nullptr},
        {7,L"Modules",L"LyricsVisualizer",L"Söz görünümünde görselleştirici",L"1",nullptr},
        {7,L"Modules",L"KaraokeLyrics",L"Karaoke vurgusu",L"1",nullptr},
        {7,L"Modules",L"KaraokeLetterGlow",L"Karaoke harf parıltısı",L"1",nullptr},
        {7,L"Modules",L"LyricsOffsetMs",L"Söz zamanlaması (hoparlör, ms)",L"0",nullptr},
        {7,L"Modules",L"LyricsOffsetBluetoothMs",L"Söz zamanlaması (Bluetooth, ms)",L"0",nullptr},
        {7,L"Modules",L"LyricsNeighborLinesVisible",L"Komşu söz satırlarını belirginleştir",L"0",nullptr},
        {7,L"Modules",L"LyricsCache",L"Sözleri yerel önbelleğe al",L"1",nullptr},
        {7,L"Modules",L"LyricsCacheMaxMB",L"Söz önbelleği sınırı (MB)",L"25",nullptr},
        {7,L"Modules",L"Language",L"Uygulama dili",L"tr",L"tr=Türkçe|auto=Otomatik"},
        {8,L"Modules",L"ClockFormat",L"Saat biçimi",L"system",L"system=Windows ayarı|12h=12 saat|24h=24 saat"},
        {8,L"Modules",L"ShowSeconds",L"Saatte saniyeleri göster",L"0",nullptr},
        {8,L"Modules",L"DateFormat",L"Özel tarih biçimi (boş=varsayılan)",L"",nullptr},
        {8,L"Modules",L"DateFirst",L"Saati üstte, tarihi altta göster",L"0",nullptr},
        {8,L"Modules",L"FirstDayOfWeek",L"Haftanın ilk günü",L"auto",L"auto=Otomatik|monday=Pazartesi|sunday=Pazar"},
        {8,L"Modules",L"QuickLookup",L"Hızlı arama",L"0",nullptr},
        {8,L"Modules",L"FileTrayModule",L"Dosya tepsisi",L"0",nullptr},
        {8,L"Modules",L"FileTrayMaxItems",L"Dosya tepsisi öğe sınırı",L"10",nullptr},
        {8,L"Modules",L"FileTrayNavigation",L"Dosya tepsisi gezinmesi",L"pager",L"pager=Sayfalama|scroll=Kaydırma"},
        {8,L"Modules",L"FileTrayPersist",L"Dosya tepsisini hatırla",L"1",nullptr},
        {8,L"Modules",L"MediaExpandBlocklist",L"Yoksayılacak medya uygulamaları",L"",nullptr},
        {9,L"Modules",L"GameOverlayShowCpu",L"Oyun modunda işlemci",L"1",nullptr},
        {9,L"Modules",L"GameOverlayShowGpu",L"Oyun modunda ekran kartı",L"1",nullptr},
        {9,L"Modules",L"GameOverlayShowRam",L"Oyun modunda bellek",L"1",nullptr},
        {9,L"Modules",L"GameOverlayCompact",L"Oyun modunu daralt",L"0",nullptr},
        {9,L"Modules",L"SongRecognition",L"Şarkı tanıma",L"1",nullptr},
        {9,L"Modules",L"SongRecognitionSource",L"Şarkı tanıma ses kaynağı",L"system",L"system=Sistem sesi|microphone=Mikrofon"},
        {9,L"Modules",L"SongRecognitionSeconds",L"Dinleme süresi (saniye)",L"8",nullptr},
        {10,L"Shortcuts",L"HideShowHotkeyEnabled",L"Göster/gizle kısayolu açık",L"1",nullptr},
        {10,L"Shortcuts",L"HideShowModifiers",L"Göster/gizle değiştiricileri",L"ctrl_alt",L"ctrl_alt=Ctrl + Alt|ctrl_shift=Ctrl + Shift|alt_shift=Alt + Shift|win_alt=Win + Alt|ctrl_alt_shift=Ctrl + Alt + Shift"},
        {10,L"Shortcuts",L"HideShowKey",L"Göster/gizle tuşu",L"D",nullptr},
        {10,L"Shortcuts",L"LookupModifiers",L"Hızlı arama değiştiricileri",L"ctrl_alt",L"ctrl_alt=Ctrl + Alt|ctrl_shift=Ctrl + Shift|alt_shift=Alt + Shift|win_alt=Win + Alt|ctrl_alt_shift=Ctrl + Alt + Shift"},
        {10,L"Shortcuts",L"LookupKey",L"Hızlı arama tuşu",L"Space",nullptr},
        {10,L"Shortcuts",L"SongIdModifiers",L"Şarkı tanıma değiştiricileri",L"ctrl_alt",L"ctrl_alt=Ctrl + Alt|ctrl_shift=Ctrl + Shift|alt_shift=Alt + Shift|win_alt=Win + Alt|ctrl_alt_shift=Ctrl + Alt + Shift"},
        {10,L"Shortcuts",L"SongIdKey",L"Şarkı tanıma tuşu",L"R",nullptr},
    };
    return settings;
}

constexpr std::array<const wchar_t*, kSettingsCategoryCount> kSettingsPageNames = {
    L"Konum ve görünüm", L"Davranış", L"Animasyon ve performans", L"Temalar ve renkler",
    L"Gizlilik ve medya", L"Sistem, hava ve bildirim", L"Şarkı sözleri ve dil",
    L"Saat ve araçlar", L"Oyun ve tanıma", L"Kısayollar"
};
constexpr std::array<const wchar_t*, kSettingsCategoryCount> kSettingsPageDescriptions = {
    L"Adanın ekrandaki yerini, boyutunu ve görünüşünü ayarlayın.",
    L"Başlangıç, görünürlük ve kullanım davranışlarını yönetin.",
    L"Geçişlerin görünümünü ve yenileme hızını belirleyin.",
    L"Renk temasını ve görsel ayrıntıları özelleştirin.",
    L"Medya denetimlerini ve gizlilik göstergelerini düzenleyin.",
    L"Windows, hava durumu ve bildirim seçeneklerini yönetin.",
    L"Şarkı sözü sağlayıcısını, görünümünü ve dilini ayarlayın.",
    L"Saat, sayaç ve yardımcı araç seçeneklerini düzenleyin.",
    L"Oyun kartı ve şarkı tanıma seçeneklerini belirleyin.",
    L"Klavye kısayollarını görüntüleyin ve düzenleyin."
};

std::vector<SettingControl> g_settingControls;
int g_settingsScroll{};
int g_selectedSettingsCategory{};
bool g_settingsLayoutQueued{};
bool g_settingsSaving{};
int g_settingsContentHeight{};
int g_settingsBodyBottom{};
std::array<int, kSettingsCategoryCount> g_settingsCategoryHeights{};
bool g_settingsScrollDragging{};
int g_settingsScrollDragOffset{};
HBRUSH g_settingsBackgroundBrush{};
HBRUSH g_settingsInputBrush{};
HBRUSH g_settingsComboBrush{};

void ApplyDarkSettingsControlTheme(HWND control) {
    if (control) SetWindowTheme(control, L"DarkMode_Explorer", nullptr);
}

std::wstring ReadSettingValue(const SettingDef& setting) {
    return StandaloneRead(setting.section, setting.key, setting.fallback);
}

bool IsBooleanSetting(const SettingDef& setting) {
    static constexpr const wchar_t* keys[] = {
        L"StripMode", L"AutoDpiScale", L"SeparateExpandedOffsetY", L"BorderMergedMode",
        L"AlwaysOnTop", L"AutoStart", L"ExpandOnHover", L"AutoHideFullscreen", L"UnhideOnHover",
        L"ExpandedMediaTransitions", L"PillCoverSpin", L"MaterialDepth", L"DropShadow", L"ClockAccentGlow",
        L"PrivacyDots", L"PrivacyDotsMic", L"PrivacyDotsCam", L"Media", L"MediaAutoExpand",
        L"MediaPillClock", L"Volume", L"Brightness", L"CapsLock", L"Battery", L"BluetoothIndicator",
        L"BluetoothShowBattery", L"Progress", L"TimerModule", L"Clipboard", L"StatusCountdownProgress",
        L"DoNotDisturbIndicator", L"NotificationRespectDnD", L"HardwareMonitorModule", L"GameOverlay",
        L"ShowMetricText", L"Weather", L"WeatherFahrenheit", L"MediaTabLyrics", L"Lyrics",
        L"LyricsVisualizer", L"KaraokeLyrics", L"KaraokeLetterGlow", L"LyricsNeighborLinesVisible",
        L"LyricsCache", L"ShowSeconds", L"DateFirst", L"QuickLookup", L"FileTrayModule", L"FileTrayPersist",
        L"GameOverlayShowCpu", L"GameOverlayShowGpu", L"GameOverlayShowRam",
        L"GameOverlayCompact", L"SongRecognition", L"HideShowHotkeyEnabled"
    };
    for (const auto* key : keys) if (_wcsicmp(setting.key, key) == 0) return true;
    return false;
}

int SettingsCategory(int page) {
    if (page == 4) return 3;
    return page >= 5 ? page - 1 : page;
}

// DeferWindowPos requires all windows in a batch to share the same parent.
// Keep one batch for the frame and one for the viewport.
struct SettingsPlacement {
    HWND window;
    int x, y, width, height;
    bool visible;
};
void ApplySettingsPlacements(const std::vector<SettingsPlacement>& placements) {
    HDWP batch = BeginDeferWindowPos(static_cast<int>(placements.size()));
    auto flags = [](bool visible) -> UINT {
        return SWP_NOZORDER | SWP_NOACTIVATE | (visible ? SWP_SHOWWINDOW : SWP_HIDEWINDOW);
    };
    for (const auto& p : placements) {
        if (!batch) break;
        batch = DeferWindowPos(batch, p.window, nullptr, p.x, p.y, p.width, p.height, flags(p.visible));
    }
    if (batch && EndDeferWindowPos(batch)) return;
    // A failed DeferWindowPos invalidates the batch. Apply the complete list.
    for (const auto& p : placements)
        SetWindowPos(p.window, nullptr, p.x, p.y, p.width, p.height, flags(p.visible));
}

void LayoutSettingsControls(HWND hwnd) {
    RECT client{}; GetClientRect(hwnd, &client);
    constexpr int contentX = 230, contentTop = 82;
    g_settingsBodyBottom = std::max(140, static_cast<int>(client.bottom) - 76);
    g_settingsContentHeight = g_settingsCategoryHeights[g_selectedSettingsCategory];
    const int pageHeight = std::max(1, g_settingsBodyBottom - contentTop);
    g_settingsScroll = std::clamp(g_settingsScroll, 0, std::max(0, g_settingsContentHeight - pageHeight));
    // The viewport has its own scrollbar. Do not create a non-client
    // scrollbar on the settings window as a side effect of SetScrollInfo.

    std::vector<SettingsPlacement> frame, content;
    auto placeFrame = [&](HWND window, int x, int y, int width, int height, bool visible) {
        if (window) frame.push_back({window, x, y, width, height, visible});
    };
    auto placeContent = [&](HWND window, int x, int y, int width, int height, bool visible) {
        if (window) content.push_back({window, x, y, width, height, visible});
    };
    const int viewportWidth = std::max(200, static_cast<int>(client.right) - contentX - 22);
    const int fieldWidth = std::max(150, viewportWidth - 48);
    placeFrame(g_settingsViewport, contentX, contentTop, viewportWidth, pageHeight, true);
    placeFrame(g_settingsScrollBar, static_cast<int>(client.right) - 18, contentTop,
               14, pageHeight, g_settingsContentHeight > pageHeight);
    for (int category = 0; category < kSettingsCategoryCount; ++category)
        placeFrame(g_settingsNavButtons[category], 18, 84 + category * 42, 196, 36, true);
    placeFrame(g_saveButton, static_cast<int>(client.right) - 250, static_cast<int>(client.bottom) - 54, 142, 34, true);
    placeFrame(g_closeButton, static_cast<int>(client.right) - 98, static_cast<int>(client.bottom) - 54, 78, 34, true);

    const auto& defs = SettingsDefinitions();
    const int scrollBottom = g_settingsScroll + pageHeight;
    for (size_t i = 0; i < g_settingControls.size(); ++i) {
        const auto& c = g_settingControls[i];
        const bool categoryVisible = SettingsCategory(defs[i].page) == g_selectedSettingsCategory;
        const bool rowNearViewport = categoryVisible && c.y + c.height > g_settingsScroll && c.y < scrollBottom;
        const bool sectionNearViewport = categoryVisible && c.sectionY + 30 > g_settingsScroll && c.sectionY < scrollBottom;
        const bool boolean = !c.section && IsBooleanSetting(defs[i]);
        const int y = c.y - g_settingsScroll;
        if (!rowNearViewport && c.input && defs[i].options &&
            SendMessageW(c.input, CB_GETDROPPEDSTATE, 0, 0))
            SendMessageW(c.input, CB_SHOWDROPDOWN, FALSE, 0);
        placeContent(c.sectionLabel, 24, c.sectionY - g_settingsScroll, fieldWidth, 30, sectionNearViewport);
        placeContent(c.label, 24, y, fieldWidth, 22, rowNearViewport);
        // Preserve the native combo's drop-list height for its popup.
        const int inputHeight = boolean ? 32 : (defs[i].options ? 180 : 28);
        const int inputY = y + (boolean ? 2 : 27);
        placeContent(c.input, 24, inputY, fieldWidth, inputHeight, rowNearViewport);
    }
    if (g_settingsDescription) {
        SetWindowTextW(g_settingsDescription, kSettingsPageDescriptions[g_selectedSettingsCategory]);
        placeContent(g_settingsDescription, 24, 44 - g_settingsScroll, fieldWidth, 28,
                     g_settingsScroll < 72);
    }
    ApplySettingsPlacements(frame);
    ApplySettingsPlacements(content);
    if (g_settingsScrollBar) InvalidateRect(g_settingsScrollBar, nullptr, FALSE);
    RedrawWindow(g_settingsViewport, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
    InvalidateRect(hwnd, nullptr, TRUE);
}

void QueueSettingsLayout(HWND hwnd) {
    if (g_settingsLayoutQueued) return;
    g_settingsLayoutQueued = true;
    if (!PostMessageW(hwnd, kSettingsLayoutMessage, 0, 0))
        g_settingsLayoutQueued = false;
}

void UpdateSettingsScrollFromTrack(HWND control, int y) {
    RECT rc{}; GetClientRect(control, &rc);
    const int trackHeight = std::max(1, static_cast<int>(rc.bottom));
    const int page = std::max(1, g_settingsBodyBottom - 82);
    const int maxScroll = std::max(0, g_settingsContentHeight - page);
    const int thumbHeight = std::clamp(trackHeight * page / std::max(1, g_settingsContentHeight),
                                       std::min(24, trackHeight), trackHeight);
    const int trackTravel = std::max(1, trackHeight - thumbHeight);
    const int thumbTop = maxScroll ? g_settingsScroll * trackTravel / maxScroll : 0;
    if (y < thumbTop) {
        g_settingsScroll = std::max(0, g_settingsScroll - page);
    } else if (y >= thumbTop + thumbHeight) {
        g_settingsScroll = std::min(maxScroll, g_settingsScroll + page);
    } else {
        g_settingsScrollDragging = true;
        g_settingsScrollDragOffset = y - thumbTop;
        SetCapture(control);
    }
    QueueSettingsLayout(g_settingsWindow);
}

LRESULT CALLBACK SettingsScrollBarSubclassProc(HWND control, UINT message, WPARAM wParam,
                                                LPARAM lParam, UINT_PTR, DWORD_PTR pageRef) {
    if (message == WM_LBUTTONDOWN) {
        UpdateSettingsScrollFromTrack(control, GET_Y_LPARAM(lParam));
        return 0;
    }
    if (message == WM_MOUSEMOVE && g_settingsScrollDragging && GetCapture() == control) {
        RECT rc{}; GetClientRect(control, &rc);
        const int trackHeight = std::max(1, static_cast<int>(rc.bottom));
        const int page = std::max(1, g_settingsBodyBottom - 82);
        const int maxScroll = std::max(0, g_settingsContentHeight - page);
        const int thumbHeight = std::clamp(trackHeight * page / std::max(1, g_settingsContentHeight),
                                           std::min(24, trackHeight), trackHeight);
        const int travel = std::max(1, trackHeight - thumbHeight);
        const int top = std::clamp(GET_Y_LPARAM(lParam) - g_settingsScrollDragOffset, 0, travel);
        g_settingsScroll = top * maxScroll / travel;
        QueueSettingsLayout(reinterpret_cast<HWND>(pageRef));
        return 0;
    }
    if (message == WM_LBUTTONUP) {
        g_settingsScrollDragging = false;
        if (GetCapture() == control) ReleaseCapture();
        return 0;
    }
    if (message == WM_CAPTURECHANGED) {
        g_settingsScrollDragging = false;
    }
    return DefSubclassProc(control, message, wParam, lParam);
}

void UpdateSettingsSlider(HWND control, int x, HWND parent) {
    RECT rc{}; GetClientRect(control, &rc);
    const int left = 10;
    const int right = std::max(left + 1, static_cast<int>(rc.right) - 10);
    const int minValue = static_cast<int>(SendMessageW(control, TBM_GETRANGEMIN, 0, 0));
    const int maxValue = static_cast<int>(SendMessageW(control, TBM_GETRANGEMAX, 0, 0));
    const int value = minValue + std::clamp(x - left, 0, right - left) * (maxValue - minValue) / (right - left);
    SendMessageW(control, TBM_SETPOS, TRUE, value);
    SendMessageW(parent, WM_HSCROLL, MAKEWPARAM(TB_THUMBTRACK, value), reinterpret_cast<LPARAM>(control));
    InvalidateRect(control, nullptr, FALSE);
}

LRESULT CALLBACK SettingsSliderSubclassProc(HWND control, UINT message, WPARAM wParam,
                                             LPARAM lParam, UINT_PTR, DWORD_PTR pageRef) {
    if (message == WM_ERASEBKGND) return 1;
    if (message == WM_PAINT) {
        PAINTSTRUCT paint{};
        HDC dc = BeginPaint(control, &paint);
        RECT rc{}; GetClientRect(control, &rc);
        HBRUSH background = CreateSolidBrush(RGB(17, 18, 21));
        FillRect(dc, &rc, background);
        DeleteObject(background);
        const int left = 10;
        const int right = std::max(left + 1, static_cast<int>(rc.right) - 10);
        const int center = static_cast<int>(rc.bottom) / 2;
        const int minValue = static_cast<int>(SendMessageW(control, TBM_GETRANGEMIN, 0, 0));
        const int maxValue = static_cast<int>(SendMessageW(control, TBM_GETRANGEMAX, 0, 0));
        const int value = static_cast<int>(SendMessageW(control, TBM_GETPOS, 0, 0));
        const int thumbX = left + (maxValue > minValue ? (value - minValue) * (right - left) / (maxValue - minValue) : 0);
        RECT rail{left, center - 2, right, center + 2};
        HBRUSH railBrush = CreateSolidBrush(RGB(42, 44, 49));
        FillRect(dc, &rail, railBrush);
        DeleteObject(railBrush);
        RECT active{left, center - 2, std::max(left, thumbX), center + 2};
        HBRUSH activeBrush = CreateSolidBrush(RGB(80, 116, 160));
        FillRect(dc, &active, activeBrush);
        DeleteObject(activeBrush);
        RECT thumb{thumbX - 7, center - 12, thumbX + 8, center + 13};
        HBRUSH thumbBrush = CreateSolidBrush(RGB(185, 190, 199));
        FillRect(dc, &thumb, thumbBrush);
        DeleteObject(thumbBrush);
        HPEN pen = CreatePen(PS_SOLID, 1, RGB(72, 77, 86));
        HGDIOBJ oldPen = SelectObject(dc, pen);
        HGDIOBJ oldBrush = SelectObject(dc, GetStockObject(HOLLOW_BRUSH));
        Rectangle(dc, thumb.left, thumb.top, thumb.right, thumb.bottom);
        SelectObject(dc, oldBrush); SelectObject(dc, oldPen); DeleteObject(pen);
        EndPaint(control, &paint);
        return 0;
    }
    if (message == WM_LBUTTONDOWN) {
        SetFocus(control); SetCapture(control);
        UpdateSettingsSlider(control, GET_X_LPARAM(lParam), reinterpret_cast<HWND>(pageRef));
        return 0;
    }
    if (message == WM_MOUSEMOVE && GetCapture() == control && (wParam & MK_LBUTTON)) {
        UpdateSettingsSlider(control, GET_X_LPARAM(lParam), reinterpret_cast<HWND>(pageRef));
        return 0;
    }
    if (message == WM_LBUTTONUP) {
        if (GetCapture() == control) ReleaseCapture();
        return 0;
    }
    return DefSubclassProc(control, message, wParam, lParam);
}

LRESULT CALLBACK SettingsInputSubclassProc(HWND control, UINT message, WPARAM wParam,
                                           LPARAM lParam, UINT_PTR, DWORD_PTR pageRef) {
    if (message == WM_MOUSEWHEEL) {
        // Combo boxes otherwise consume the wheel to change their selected
        // option. Route it to the page so the settings list keeps scrolling.
        PostMessageW(reinterpret_cast<HWND>(pageRef), WM_MOUSEWHEEL, wParam, lParam);
        return 0;
    }
    if (control == g_settingsViewport && message == WM_ERASEBKGND) return 1;
    if (control == g_settingsViewport && message == WM_PAINT) {
        PAINTSTRUCT paint{};
        HDC dc = BeginPaint(control, &paint);
        if (!g_settingsInputBrush) g_settingsInputBrush = CreateSolidBrush(RGB(17, 18, 21));
        FillRect(dc, &paint.rcPaint, g_settingsInputBrush);
        EndPaint(control, &paint);
        return 0;
    }
    if (control == g_settingsViewport &&
        (message == WM_DRAWITEM || message == WM_MEASUREITEM ||
         message == WM_CTLCOLORSTATIC || message == WM_CTLCOLORBTN ||
         message == WM_CTLCOLOREDIT || message == WM_CTLCOLORLISTBOX || message == WM_COMMAND)) {
        return SendMessageW(GetParent(control), message, wParam, lParam);
    }
    return DefSubclassProc(control, message, wParam, lParam);
}

// Paint the closed combo and its arrow as one control. The native
// owner-drawn popup still provides selection and keyboard navigation.
void PaintSettingsCombo(HWND control, HDC dc) {
    RECT rc{}; GetClientRect(control, &rc);
    HBRUSH background = CreateSolidBrush(RGB(18, 19, 23));
    FillRect(dc, &rc, background);
    DeleteObject(background);
    HBRUSH border = CreateSolidBrush(GetFocus() == control ? RGB(93, 177, 255) : RGB(55, 58, 65));
    FrameRect(dc, &rc, border);
    DeleteObject(border);
    RECT arrow{rc.right - 27, rc.top + 1, rc.right - 1, rc.bottom - 1};
    HBRUSH arrowBg = CreateSolidBrush(RGB(27, 29, 34));
    FillRect(dc, &arrow, arrowBg);
    DeleteObject(arrowBg);
    const int x = (arrow.left + arrow.right) / 2, y = (arrow.top + arrow.bottom) / 2;
    POINT triangle[3]{{x - 4, y - 2}, {x + 4, y - 2}, {x, y + 2}};
    HBRUSH ink = CreateSolidBrush(RGB(190, 197, 207));
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(190, 197, 207));
    HGDIOBJ oldBrush = SelectObject(dc, ink), oldPen = SelectObject(dc, pen);
    Polygon(dc, triangle, 3);
    SelectObject(dc, oldPen); SelectObject(dc, oldBrush);
    DeleteObject(pen); DeleteObject(ink);
    const LRESULT selected = SendMessageW(control, CB_GETCURSEL, 0, 0);
    if (selected == CB_ERR) return;
    const LRESULT length = SendMessageW(control, CB_GETLBTEXTLEN, selected, 0);
    if (length == CB_ERR || length < 0) return;
    std::vector<wchar_t> text(static_cast<size_t>(length) + 1);
    SendMessageW(control, CB_GETLBTEXT, selected, reinterpret_cast<LPARAM>(text.data()));
    RECT textRect = rc; textRect.left += 9; textRect.right -= 30;
    SetBkMode(dc, TRANSPARENT); SetTextColor(dc, RGB(235, 237, 241));
    HGDIOBJ oldFont = SelectObject(dc, reinterpret_cast<HFONT>(SendMessageW(control, WM_GETFONT, 0, 0)));
    DrawTextW(dc, text.data(), -1, &textRect, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
    if (oldFont) SelectObject(dc, oldFont);
}

LRESULT CALLBACK SettingsComboSubclassProc(HWND control, UINT message, WPARAM wParam,
                                             LPARAM lParam, UINT_PTR, DWORD_PTR) {
    if (message == WM_ERASEBKGND || message == WM_NCPAINT) return 1;
    if (message == WM_PAINT) {
        PAINTSTRUCT paint{}; HDC dc = BeginPaint(control, &paint);
        PaintSettingsCombo(control, dc);
        EndPaint(control, &paint);
        return 0;
    }
    if (message == WM_PRINTCLIENT) {
        PaintSettingsCombo(control, reinterpret_cast<HDC>(wParam));
        return 0;
    }
    if (message == WM_LBUTTONDOWN) {
        SetFocus(control);
        const bool open = SendMessageW(control, CB_GETDROPPEDSTATE, 0, 0) != 0;
        SendMessageW(control, CB_SHOWDROPDOWN, !open, 0);
        InvalidateRect(control, nullptr, FALSE);
        return 0;
    }
    if (message == WM_LBUTTONUP) return 0;
    const LRESULT result = DefSubclassProc(control, message, wParam, lParam);
    if (message == CB_SETCURSEL || message == WM_SETFOCUS || message == WM_KILLFOCUS ||
        message == WM_KEYUP || message == CB_SHOWDROPDOWN)
        InvalidateRect(control, nullptr, FALSE);
    return result;
}

void UpdateSizeScaleLabel() {
    const auto& defs = SettingsDefinitions();
    for (size_t i = 0; i < defs.size() && i < g_settingControls.size(); ++i) {
        if (_wcsicmp(defs[i].key, L"SizeScale") != 0 || !g_settingControls[i].input || !g_settingControls[i].label) continue;
        wchar_t label[96]{};
        swprintf_s(label, ARRAYSIZE(label), L"Ada boyutu (0,70–1,60)  •  %.2f×",
            static_cast<double>(SendMessageW(g_settingControls[i].input, TBM_GETPOS, 0, 0)) / 100.0);
        SetWindowTextW(g_settingControls[i].label, label);
        return;
    }
}

bool ApplyAutoStart(bool enabled) {
    HKEY key{};
    const LONG opened = RegCreateKeyExW(HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, nullptr, 0,
        KEY_SET_VALUE, nullptr, &key, nullptr);
    if (opened != ERROR_SUCCESS) return false;
    LONG result = ERROR_SUCCESS;
    if (enabled) {
        wchar_t path[MAX_PATH]{};
        if (!GetModuleFileNameW(nullptr, path, ARRAYSIZE(path))) result = GetLastError();
        else {
            std::wstring command = L"\"" + std::wstring(path) + L"\"";
            result = RegSetValueExW(key, L"Dinamik Ada", 0, REG_SZ,
                reinterpret_cast<const BYTE*>(command.c_str()),
                static_cast<DWORD>((command.size() + 1) * sizeof(wchar_t)));
        }
    } else {
        result = RegDeleteValueW(key, L"Dinamik Ada");
        if (result == ERROR_FILE_NOT_FOUND) result = ERROR_SUCCESS;
    }
    RegCloseKey(key);
    return result == ERROR_SUCCESS;
}

bool IsInstalledApplication() {
    wchar_t local[MAX_PATH]{};
    wchar_t actual[MAX_PATH]{};
    if (!GetEnvironmentVariableW(L"LOCALAPPDATA", local, ARRAYSIZE(local)) ||
        !GetModuleFileNameW(nullptr, actual, ARRAYSIZE(actual))) return false;
    const std::wstring expected = std::wstring(local) + L"\\Programs\\Dinamik Ada\\DinamikAda.exe";
    return _wcsicmp(actual, expected.c_str()) == 0;
}

void BuildSettingsWindow(HWND hwnd) {
    INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_BAR_CLASSES};
    InitCommonControlsEx(&controls);
    g_settingsViewport = CreateWindowExW(0, L"STATIC", L"",
        WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
        230, 82, 1, 1, hwnd, nullptr, GetModuleHandleW(nullptr), nullptr);
    SetWindowSubclass(g_settingsViewport, SettingsInputSubclassProc, 2, reinterpret_cast<DWORD_PTR>(hwnd));
    g_settingsScrollBar = CreateWindowExW(0, L"BUTTON", L"",
        WS_CHILD | BS_OWNERDRAW,
        0, 0, 14, 100, hwnd, reinterpret_cast<HMENU>(kSettingsScrollBarCommand),
        GetModuleHandleW(nullptr), nullptr);
    SetWindowSubclass(g_settingsScrollBar, SettingsScrollBarSubclassProc, 4, reinterpret_cast<DWORD_PTR>(hwnd));
    g_settingsDescription = CreateWindowExW(0, L"STATIC", L"",
        WS_CHILD | SS_LEFT, 24, 44, 700, 28, g_settingsViewport, nullptr,
        GetModuleHandleW(nullptr), nullptr);
    SendMessageW(g_settingsDescription, WM_SETFONT,
                 reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)), TRUE);
    for (int category = 0; category < kSettingsCategoryCount; ++category) {
        g_settingsNavButtons[category] = CreateWindowExW(0, L"BUTTON", kSettingsPageNames[category],
            WS_CHILD | WS_TABSTOP | BS_OWNERDRAW,
            18, 84 + category * 42, 196, 36, hwnd,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(kSettingsNavCommandBase + category)),
            GetModuleHandleW(nullptr), nullptr);
        SendMessageW(g_settingsNavButtons[category], WM_SETFONT,
                     reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)), TRUE);
    }
    const auto& defs = SettingsDefinitions();
    g_settingControls.assign(defs.size(), {});
    std::array<int, kSettingsCategoryCount> categoryY{};
    categoryY.fill(84);
    std::array<bool, kSettingsCategoryCount> headingCreated{};
    for (size_t i = 0; i < defs.size(); ++i) {
        const int category = SettingsCategory(defs[i].page);
        int& y = categoryY[category];
        if (!headingCreated[category]) {
            auto& heading = g_settingControls[i];
            heading.sectionY = 12;
            heading.sectionLabel = CreateWindowExW(0, L"STATIC", kSettingsPageNames[category], WS_CHILD | SS_LEFT,
                24, heading.sectionY, 700, 30, g_settingsViewport, nullptr, GetModuleHandleW(nullptr), nullptr);
            SendMessageW(heading.sectionLabel, WM_SETFONT,
                         reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)), TRUE);
            headingCreated[category] = true;
        }
        const int id = 3000 + static_cast<int>(i);
        const bool isBool = IsBooleanSetting(defs[i]);
        auto& item = g_settingControls[i];
        item.y = y; item.height = isBool ? 42 : 72;
        if (isBool) {
            item.input = CreateWindowExW(0, L"BUTTON", defs[i].label,
                WS_CHILD | BS_OWNERDRAW | WS_TABSTOP,
                24, y + 2, 700, 32, g_settingsViewport, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                GetModuleHandleW(nullptr), nullptr);
            SendMessageW(item.input, WM_SETFONT,
                         reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)), TRUE);
            item.checked = ReadSettingValue(defs[i]) != L"0";
        } else {
            item.label = CreateWindowExW(0, L"STATIC", defs[i].label,
                WS_CHILD | SS_LEFT, 24, y, 700, 18, g_settingsViewport, nullptr, GetModuleHandleW(nullptr), nullptr);
            SendMessageW(item.label, WM_SETFONT,
                         reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)), TRUE);
            if (_wcsicmp(defs[i].key, L"SizeScale") == 0) {
                HWND slider = CreateWindowExW(0, TRACKBAR_CLASSW, L"", WS_CHILD | WS_TABSTOP | TBS_NOTICKS,
                    24, y + 27, 700, 28, g_settingsViewport, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
                item.input = slider;
                SendMessageW(slider, TBM_SETRANGE, TRUE, MAKELPARAM(70, 160));
                SendMessageW(slider, TBM_SETPOS, TRUE, static_cast<LPARAM>(_wtof(ReadSettingValue(defs[i]).c_str()) * 100.0));
            } else if (defs[i].options) {
                HWND combo = CreateWindowExW(0, WC_COMBOBOXW, L"",
                    WS_CHILD | WS_TABSTOP | CBS_DROPDOWNLIST | CBS_HASSTRINGS |
                    CBS_OWNERDRAWFIXED | CBS_NOINTEGRALHEIGHT | WS_VSCROLL,
                    24, y + 27, 700, 180, g_settingsViewport, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                    GetModuleHandleW(nullptr), nullptr);
                item.input = combo;
                std::wstring options(defs[i].options);
                size_t begin = 0; int selected = 0; int itemIndex = 0;
                const std::wstring current = ReadSettingValue(defs[i]);
                while (begin < options.size()) {
                    size_t end = options.find(L'|', begin);
                    if (end == std::wstring::npos) end = options.size();
                    const std::wstring pair = options.substr(begin, end - begin);
                    const size_t eq = pair.find(L'=');
                    if (eq != std::wstring::npos) {
                        const std::wstring value = pair.substr(0, eq);
                        const std::wstring label = pair.substr(eq + 1);
                        SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label.c_str()));
                        SendMessageW(combo, CB_SETITEMDATA, itemIndex, itemIndex);
                        if (value == current) selected = itemIndex;
                        ++itemIndex;
                    }
                    begin = end + 1;
                }
                SendMessageW(combo, CB_SETCURSEL, selected, 0);
            } else {
                HWND edit = CreateWindowExW(0, L"EDIT", L"",
                    WS_CHILD | WS_TABSTOP | ES_AUTOHSCROLL,
                    24, y + 27, 700, 26, g_settingsViewport, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                    GetModuleHandleW(nullptr), nullptr);
                item.input = edit;
                const std::wstring current = ReadSettingValue(defs[i]);
                SetWindowTextW(edit, current.c_str());
            }
            if (item.input && _wcsicmp(defs[i].key, L"SizeScale") != 0)
                SendMessageW(item.input, WM_SETFONT, reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)), TRUE);
        }
        if (item.input && _wcsicmp(defs[i].key, L"SizeScale") == 0)
            SetWindowSubclass(item.input, SettingsSliderSubclassProc, 3, reinterpret_cast<DWORD_PTR>(hwnd));
        else if (item.input) {
            SetWindowSubclass(item.input, SettingsInputSubclassProc, 1, reinterpret_cast<DWORD_PTR>(hwnd));
            if (defs[i].options) {
                SetWindowTheme(item.input, L"", L"");
                SetWindowSubclass(item.input, SettingsComboSubclassProc, 5, 0);
            }
        }
        y += item.height;
    }
    for (int category = 0; category < kSettingsCategoryCount; ++category)
        g_settingsCategoryHeights[category] = categoryY[category] + 12;
    HWND heading = CreateWindowExW(0, L"STATIC", L"DİNAMİK ADA   /   AYARLAR", WS_CHILD | WS_VISIBLE | SS_LEFT,
        24, 18, 700, 30, hwnd, nullptr, GetModuleHandleW(nullptr), nullptr);
    SendMessageW(heading, WM_SETFONT, reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)), TRUE);
    g_saveButton = CreateWindowExW(0, L"BUTTON", L"Kaydet ve uygula",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW | BS_DEFPUSHBUTTON,
        0, 0, 142, 34, hwnd, reinterpret_cast<HMENU>(kSettingsSaveCommand), GetModuleHandleW(nullptr), nullptr);
    g_closeButton = CreateWindowExW(0, L"BUTTON", L"Kapat",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
        0, 0, 78, 34, hwnd, reinterpret_cast<HMENU>(kSettingsCancelCommand), GetModuleHandleW(nullptr), nullptr);
    SendMessageW(g_saveButton, WM_SETFONT, reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)), TRUE);
    SendMessageW(g_closeButton, WM_SETFONT, reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)), TRUE);
    ApplyDarkSettingsControlTheme(hwnd);
    ApplyDarkSettingsControlTheme(g_settingsViewport);
    ApplyDarkSettingsControlTheme(g_settingsDescription);
    ApplyDarkSettingsControlTheme(g_saveButton);
    ApplyDarkSettingsControlTheme(g_closeButton);
    for (const auto button : g_settingsNavButtons) ApplyDarkSettingsControlTheme(button);
    for (const auto& item : g_settingControls) {
        ApplyDarkSettingsControlTheme(item.label);
        ApplyDarkSettingsControlTheme(item.input);
        ApplyDarkSettingsControlTheme(item.dropdownButton);
        ApplyDarkSettingsControlTheme(item.sectionLabel);
    }
    ApplyDarkSettingsControlTheme(g_settingsScrollBar);
    for (const auto& item : g_settingControls) {
        for (HWND child : {item.sectionLabel, item.label, item.input, item.dropdownButton}) {
            if (child) SetWindowLongPtrW(child, GWL_STYLE, GetWindowLongPtrW(child, GWL_STYLE) | WS_CLIPSIBLINGS);
        }
    }
    UpdateSizeScaleLabel();
    LayoutSettingsControls(hwnd);
}

bool SaveSettings(HWND hwnd) {
    // The watcher runs on this thread. Acknowledge our writes even if a save
    // fails partway through, so it cannot reload an intermediate file.
    struct SaveGuard {
        SaveGuard() { g_settingsSaving = true; }
        ~SaveGuard() {
            ReadSettingsStamp(g_lastSettingsWrite, g_lastSettingsSize);
            g_pendingSettingsWrite = g_lastSettingsWrite;
            g_pendingSettingsSince = 0;
            g_settingsSaving = false;
        }
    } saveGuard;
    const auto& defs = SettingsDefinitions();
    for (size_t i = 0; i < defs.size(); ++i) {
        const HWND control = g_settingControls[i].input;
        if (!control) continue;
        std::wstring value;
        if (IsBooleanSetting(defs[i])) {
            value = g_settingControls[i].checked ? L"1" : L"0";
        } else if (defs[i].options) {
            const LRESULT selected = SendMessageW(control, CB_GETCURSEL, 0, 0);
            if (selected < 0) continue;
            const int optionIndex = static_cast<int>(SendMessageW(control, CB_GETITEMDATA, selected, 0));
            std::wstring options(defs[i].options);
            size_t begin = 0; int currentIndex = 0;
            while (begin < options.size()) {
                size_t end = options.find(L'|', begin);
                if (end == std::wstring::npos) end = options.size();
                const std::wstring pair = options.substr(begin, end - begin);
                const size_t eq = pair.find(L'=');
                if (eq != std::wstring::npos) {
                    if (currentIndex == optionIndex) { value = pair.substr(0, eq); break; }
                    ++currentIndex;
                }
                begin = end + 1;
            }
        } else if (_wcsicmp(defs[i].key, L"SizeScale") == 0) {
            wchar_t buffer[16]{};
            swprintf_s(buffer, ARRAYSIZE(buffer), L"%.2f", static_cast<double>(SendMessageW(control, TBM_GETPOS, 0, 0)) / 100.0);
            value = buffer;
        } else {
            wchar_t buffer[1024]{};
            GetWindowTextW(control, buffer, ARRAYSIZE(buffer));
            value = buffer;
        }
        if (!WritePrivateProfileStringW(defs[i].section, defs[i].key, value.c_str(), StandaloneConfigPath().c_str())) {
            MessageBoxW(hwnd, L"Ayarlar kaydedilemedi. Dosya erişimini kontrol edin.", L"Dinamik Ada", MB_ICONERROR);
            return false;
        }
    }
    if (!ApplyAutoStart(StandaloneRead(L"Behavior", L"AutoStart", L"0") == L"1")) {
        MessageBoxW(hwnd, L"Otomatik başlatma ayarı uygulanamadı.", L"Dinamik Ada", MB_ICONERROR);
        return false;
    }
    WhTool_ModSettingsChanged();
    ReadSettingsStamp(g_lastSettingsWrite, g_lastSettingsSize);
    g_pendingSettingsWrite = g_lastSettingsWrite;
    g_pendingSettingsSince = 0;
    return true;
}

LRESULT CALLBACK SettingsProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_CREATE) { BuildSettingsWindow(hwnd); return 0; }
    if (message == WM_MEASUREITEM) {
        auto* measure = reinterpret_cast<MEASUREITEMSTRUCT*>(lParam);
        if (measure && measure->CtlType == ODT_COMBOBOX) {
            measure->itemHeight = 28;
            return TRUE;
        }
    }
    if (message == WM_DRAWITEM) {
        auto* draw = reinterpret_cast<DRAWITEMSTRUCT*>(lParam);
        if (draw && draw->CtlType == ODT_BUTTON &&
            draw->CtlID >= kSettingsNavCommandBase &&
            draw->CtlID < kSettingsNavCommandBase + kSettingsCategoryCount) {
            const int category = static_cast<int>(draw->CtlID - kSettingsNavCommandBase);
            const bool active = category == g_selectedSettingsCategory;
            const COLORREF background = active ? RGB(28, 31, 37) :
                ((draw->itemState & ODS_HOTLIGHT) ? RGB(24, 26, 31) : RGB(15, 16, 19));
            HBRUSH brush = CreateSolidBrush(background);
            FillRect(draw->hDC, &draw->rcItem, brush);
            DeleteObject(brush);
            if (active) {
                RECT accent{draw->rcItem.left, draw->rcItem.top + 7,
                            draw->rcItem.left + 3, draw->rcItem.bottom - 7};
                HBRUSH accentBrush = CreateSolidBrush(RGB(93, 177, 255));
                FillRect(draw->hDC, &accent, accentBrush);
                DeleteObject(accentBrush);
            }
            SetBkMode(draw->hDC, TRANSPARENT);
            SetTextColor(draw->hDC, active ? RGB(242, 247, 255) : RGB(183, 195, 211));
            RECT textRect = draw->rcItem;
            textRect.left += 14;
            textRect.right -= 8;
            DrawTextW(draw->hDC, kSettingsPageNames[category], -1, &textRect,
                      DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
            return TRUE;
        }
        if (draw && draw->CtlType == ODT_BUTTON &&
            (draw->CtlID == kSettingsSaveCommand || draw->CtlID == kSettingsCancelCommand)) {
            const bool save = draw->CtlID == kSettingsSaveCommand;
            const bool hot = (draw->itemState & ODS_HOTLIGHT) != 0;
            const COLORREF background = save ? (hot ? RGB(37, 43, 52) : RGB(27, 31, 38)) :
                (hot ? RGB(28, 30, 35) : RGB(18, 19, 23));
            HBRUSH brush = CreateSolidBrush(background);
            FillRect(draw->hDC, &draw->rcItem, brush);
            DeleteObject(brush);
            HPEN pen = CreatePen(PS_SOLID, 1, RGB(54, 58, 66));
            HGDIOBJ oldPen = SelectObject(draw->hDC, pen);
            HGDIOBJ oldBrush = SelectObject(draw->hDC, GetStockObject(HOLLOW_BRUSH));
            Rectangle(draw->hDC, draw->rcItem.left, draw->rcItem.top,
                      draw->rcItem.right, draw->rcItem.bottom);
            SelectObject(draw->hDC, oldBrush);
            SelectObject(draw->hDC, oldPen);
            DeleteObject(pen);
            SetBkMode(draw->hDC, TRANSPARENT);
            SetTextColor(draw->hDC, save ? RGB(238, 241, 245) : RGB(199, 204, 212));
            DrawTextW(draw->hDC, save ? L"Kaydet ve uygula" : L"Kapat", -1,
                      &draw->rcItem, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
            if (draw->itemState & ODS_FOCUS) {
                RECT focus = draw->rcItem;
                InflateRect(&focus, -4, -4);
                DrawFocusRect(draw->hDC, &focus);
            }
            return TRUE;
        }
        if (draw && draw->CtlType == ODT_BUTTON && draw->CtlID >= kSettingsDropdownCommandBase &&
            draw->CtlID < kSettingsDropdownCommandBase + SettingsDefinitions().size()) {
            const bool hot = (draw->itemState & ODS_HOTLIGHT) != 0;
            HBRUSH brush = CreateSolidBrush(hot ? RGB(38, 41, 47) : RGB(27, 29, 34));
            FillRect(draw->hDC, &draw->rcItem, brush);
            DeleteObject(brush);
            HPEN pen = CreatePen(PS_SOLID, 1, RGB(58, 61, 68));
            HGDIOBJ oldPen = SelectObject(draw->hDC, pen);
            HGDIOBJ oldBrush = SelectObject(draw->hDC, GetStockObject(HOLLOW_BRUSH));
            Rectangle(draw->hDC, draw->rcItem.left, draw->rcItem.top,
                      draw->rcItem.right, draw->rcItem.bottom);
            SelectObject(draw->hDC, oldBrush); SelectObject(draw->hDC, oldPen); DeleteObject(pen);
            const int cx = (draw->rcItem.left + draw->rcItem.right) / 2;
            const int cy = (draw->rcItem.top + draw->rcItem.bottom) / 2;
            POINT arrow[3]{{cx - 4, cy - 2}, {cx + 4, cy - 2}, {cx, cy + 2}};
            HBRUSH arrowBrush = CreateSolidBrush(RGB(190, 197, 207));
            HPEN arrowPen = CreatePen(PS_SOLID, 1, RGB(190, 197, 207));
            HGDIOBJ oldArrowBrush = SelectObject(draw->hDC, arrowBrush);
            HGDIOBJ oldArrowPen = SelectObject(draw->hDC, arrowPen);
            Polygon(draw->hDC, arrow, ARRAYSIZE(arrow));
            SelectObject(draw->hDC, oldArrowPen); SelectObject(draw->hDC, oldArrowBrush);
            DeleteObject(arrowPen); DeleteObject(arrowBrush);
            return TRUE;
        }
        if (draw && draw->CtlType == ODT_BUTTON && draw->CtlID == kSettingsScrollBarCommand) {
            RECT rc = draw->rcItem;
            HBRUSH background = CreateSolidBrush(RGB(10, 11, 13));
            FillRect(draw->hDC, &rc, background); DeleteObject(background);
            const int page = std::max(1, g_settingsBodyBottom - 82);
            const int content = std::max(1, g_settingsContentHeight);
            const int trackHeight = std::max(1, static_cast<int>(rc.bottom - rc.top));
            const int thumbHeight = std::clamp(trackHeight * page / content,
                                               std::min(28, trackHeight), trackHeight);
            const int travel = std::max(0, trackHeight - thumbHeight);
            const int maxScroll = std::max(0, content - page);
            const int top = maxScroll ? travel * g_settingsScroll / maxScroll : 0;
            RECT thumb{rc.left + 3, rc.top + top, rc.right - 3, rc.top + top + thumbHeight};
            HBRUSH thumbBrush = CreateSolidBrush((draw->itemState & ODS_HOTLIGHT) ? RGB(91, 96, 106) : RGB(62, 66, 74));
            FillRect(draw->hDC, &thumb, thumbBrush); DeleteObject(thumbBrush);
            return TRUE;
        }
        if (draw && draw->CtlType == ODT_BUTTON && draw->CtlID >= 3000 &&
            draw->CtlID < 3000 + SettingsDefinitions().size()) {
            const size_t index = draw->CtlID - 3000;
            if (index >= g_settingControls.size()) return TRUE;
            const bool checked = g_settingControls[index].checked;
            const bool hot = (draw->itemState & ODS_HOTLIGHT) != 0;
            HBRUSH background = CreateSolidBrush(hot ? RGB(24, 26, 31) : RGB(17, 18, 21));
            FillRect(draw->hDC, &draw->rcItem, background); DeleteObject(background);
            RECT box{draw->rcItem.left + 5, draw->rcItem.top + 7,
                     draw->rcItem.left + 22, draw->rcItem.top + 24};
            HBRUSH boxBrush = CreateSolidBrush(checked ? RGB(42, 82, 125) : RGB(23, 25, 29));
            FillRect(draw->hDC, &box, boxBrush); DeleteObject(boxBrush);
            HPEN boxPen = CreatePen(PS_SOLID, 1, checked ? RGB(94, 168, 232) : RGB(78, 82, 90));
            HGDIOBJ oldPen = SelectObject(draw->hDC, boxPen);
            HGDIOBJ oldBrush = SelectObject(draw->hDC, GetStockObject(HOLLOW_BRUSH));
            Rectangle(draw->hDC, box.left, box.top, box.right, box.bottom);
            SelectObject(draw->hDC, oldBrush); SelectObject(draw->hDC, oldPen); DeleteObject(boxPen);
            if (checked) {
                HPEN checkPen = CreatePen(PS_SOLID, 2, RGB(236, 242, 250));
                oldPen = SelectObject(draw->hDC, checkPen);
                MoveToEx(draw->hDC, box.left + 3, box.top + 8, nullptr);
                LineTo(draw->hDC, box.left + 7, box.top + 12);
                LineTo(draw->hDC, box.left + 14, box.top + 4);
                SelectObject(draw->hDC, oldPen); DeleteObject(checkPen);
            }
            SetBkMode(draw->hDC, TRANSPARENT);
            SetTextColor(draw->hDC, RGB(231, 236, 245));
            RECT text = draw->rcItem; text.left += 30;
            DrawTextW(draw->hDC, SettingsDefinitions()[index].label, -1, &text,
                      DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
            return TRUE;
        }
        if (draw && draw->CtlType == ODT_COMBOBOX && draw->hwndItem) {
            int item = static_cast<int>(draw->itemID);
            if (item < 0) item = static_cast<int>(SendMessageW(draw->hwndItem, CB_GETCURSEL, 0, 0));
            const bool highlighted = (draw->itemState & ODS_SELECTED) != 0;
            const COLORREF background = highlighted ? RGB(45, 49, 57) : RGB(18, 19, 23);
            HBRUSH brush = CreateSolidBrush(background);
            FillRect(draw->hDC, &draw->rcItem, brush);
            DeleteObject(brush);
            SetBkMode(draw->hDC, TRANSPARENT);
            SetTextColor(draw->hDC, RGB(235, 237, 241));
            if (item >= 0) {
                wchar_t text[256]{};
                SendMessageW(draw->hwndItem, CB_GETLBTEXT, item, reinterpret_cast<LPARAM>(text));
                RECT textRect = draw->rcItem;
                textRect.left += 9;
                textRect.right -= 6;
                DrawTextW(draw->hDC, text, -1, &textRect,
                          DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
            }
            return TRUE;
        }
    }
    if (message == WM_ERASEBKGND) {
        RECT rc{}; GetClientRect(hwnd, &rc);
        HDC dc = reinterpret_cast<HDC>(wParam);
        if (!g_settingsBackgroundBrush) g_settingsBackgroundBrush = CreateSolidBrush(RGB(10, 11, 13));
        if (!g_settingsInputBrush) g_settingsInputBrush = CreateSolidBrush(RGB(17, 18, 21));
        FillRect(dc, &rc, g_settingsBackgroundBrush);
        RECT header{0, 0, rc.right, 62}; FillRect(dc, &header, g_settingsInputBrush);
        RECT footer{0, rc.bottom - 68, rc.right, rc.bottom}; FillRect(dc, &footer, g_settingsInputBrush);
        return 1;
    }
    if (message == WM_CTLCOLORSTATIC || message == WM_CTLCOLORBTN || message == WM_CTLCOLOREDIT || message == WM_CTLCOLORLISTBOX) {
        HDC dc = reinterpret_cast<HDC>(wParam);
        HWND child = reinterpret_cast<HWND>(lParam);
        SetBkMode(dc, TRANSPARENT);
        wchar_t className[32]{}; GetClassNameW(child, className, ARRAYSIZE(className));
        if (_wcsicmp(className, WC_COMBOBOXW) == 0 || message == WM_CTLCOLORLISTBOX) {
            SetBkMode(dc, OPAQUE); SetBkColor(dc, RGB(18, 19, 23)); SetTextColor(dc, RGB(235, 237, 241));
            if (!g_settingsComboBrush) g_settingsComboBrush = CreateSolidBrush(RGB(18, 19, 23));
            return reinterpret_cast<INT_PTR>(g_settingsComboBrush);
        }
        if (child == g_settingsDescription) SetTextColor(dc, RGB(150, 164, 184));
        bool section = false;
        for (const auto& control : g_settingControls) if (control.sectionLabel == child) { section = true; break; }
        if (child != g_settingsDescription)
            SetTextColor(dc, section ? RGB(127, 191, 248) : RGB(231, 236, 245));
        if (!g_settingsInputBrush) g_settingsInputBrush = CreateSolidBrush(RGB(17, 18, 21));
        return reinterpret_cast<INT_PTR>(g_settingsInputBrush);
    }
    if (message == WM_SIZE) { QueueSettingsLayout(hwnd); return 0; }
    if (message == WM_DPICHANGED) {
        const RECT* suggested = reinterpret_cast<const RECT*>(lParam);
        if (suggested) SetWindowPos(hwnd, nullptr, suggested->left, suggested->top,
            suggested->right - suggested->left, suggested->bottom - suggested->top,
            SWP_NOZORDER | SWP_NOACTIVATE);
        QueueSettingsLayout(hwnd);
        return 0;
    }
    if (message == WM_HSCROLL) { UpdateSizeScaleLabel(); return 0; }
    if (message == WM_VSCROLL) {
        const int page = std::max(1, g_settingsBodyBottom - 82);
        int pos = g_settingsScroll;
        switch (LOWORD(wParam)) {
            case SB_LINEUP: pos -= 36; break;
            case SB_LINEDOWN: pos += 36; break;
            case SB_PAGEUP: pos -= page; break;
            case SB_PAGEDOWN: pos += page; break;
            case SB_THUMBTRACK: pos = HIWORD(wParam); break;
        }
        g_settingsScroll = std::clamp(pos, 0, std::max(0, g_settingsContentHeight - page));
        QueueSettingsLayout(hwnd); return 0;
    }
    if (message == WM_MOUSEWHEEL) {
        const int wheelDelta = GET_WHEEL_DELTA_WPARAM(wParam);
        const int scrollAmount = std::max(1, std::abs(wheelDelta) * 48 / WHEEL_DELTA);
        g_settingsScroll = std::clamp(g_settingsScroll - (wheelDelta > 0 ? scrollAmount : -scrollAmount),
            0, std::max(0, g_settingsContentHeight - (g_settingsBodyBottom - 82)));
        QueueSettingsLayout(hwnd); return 0;
    }
    if (message == kSettingsLayoutMessage) {
        g_settingsLayoutQueued = false;
        LayoutSettingsControls(hwnd);
        return 0;
    }
    if (message == WM_COMMAND) {
        const UINT command = LOWORD(wParam);
        if (command >= kSettingsNavCommandBase &&
            command < kSettingsNavCommandBase + kSettingsCategoryCount) {
            const int previous = g_selectedSettingsCategory;
            g_selectedSettingsCategory = static_cast<int>(command - kSettingsNavCommandBase);
            g_settingsScroll = 0;
            if (g_settingsNavButtons[previous]) InvalidateRect(g_settingsNavButtons[previous], nullptr, FALSE);
            if (g_settingsNavButtons[g_selectedSettingsCategory])
                InvalidateRect(g_settingsNavButtons[g_selectedSettingsCategory], nullptr, FALSE);
            LayoutSettingsControls(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (command >= kSettingsDropdownCommandBase &&
            command < kSettingsDropdownCommandBase + SettingsDefinitions().size()) {
            const size_t index = command - kSettingsDropdownCommandBase;
            if (index < g_settingControls.size() && g_settingControls[index].input)
                SendMessageW(g_settingControls[index].input, CB_SHOWDROPDOWN, TRUE, 0);
            return 0;
        }
        if (command >= 3000 && command < 3000 + SettingsDefinitions().size()) {
            const size_t index = command - 3000;
            if (index < g_settingControls.size() && IsBooleanSetting(SettingsDefinitions()[index])) {
                g_settingControls[index].checked = !g_settingControls[index].checked;
                InvalidateRect(g_settingControls[index].input, nullptr, TRUE);
            }
            return 0;
        }
        if (LOWORD(wParam) == kSettingsSaveCommand) { SaveSettings(hwnd); return 0; }
        if (LOWORD(wParam) == kSettingsCancelCommand) { DestroyWindow(hwnd); return 0; }
    }
    if (message == WM_CLOSE) { DestroyWindow(hwnd); return 0; }
    if (message == WM_DESTROY) {
        g_settingsWindow = nullptr; g_settingsViewport = nullptr; g_settingsDescription = nullptr;
        g_settingsNavButtons.fill(nullptr); g_settingControls.clear(); g_settingsScroll = 0;
        g_settingsContentHeight = 0; g_settingsCategoryHeights.fill(0); g_selectedSettingsCategory = 0;
        g_settingsLayoutQueued = false; return 0;
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}

void EnsureConfig() {
    const auto config = StandaloneConfigPath();
    const auto slash = config.find_last_of(L"\\/");
    if (slash == std::wstring::npos) return;
    const auto dir = config.substr(0, slash);
    CreateDirectoryW(dir.c_str(), nullptr);
    if (GetFileAttributesW(config.c_str()) != INVALID_FILE_ATTRIBUTES) return;
    wchar_t exe[MAX_PATH]{};
    GetModuleFileNameW(nullptr, exe, ARRAYSIZE(exe));
    std::wstring defaults(exe);
    defaults.resize(defaults.find_last_of(L"\\/") + 1);
    defaults += L"ayarlar-varsayilan.ini";
    CopyFileW(defaults.c_str(), config.c_str(), TRUE);
}

void OpenIsland() {
    HWND island = FindWindowW(L"Windhawk.DynamicIslandForWindows", nullptr);
    if (island) { ShowWindow(island, SW_SHOWNOACTIVATE); SetForegroundWindow(island); }
}

BOOL CALLBACK FindSecondarySettingsMonitor(HMONITOR monitor, HDC, LPRECT, LPARAM context) {
    auto* info = reinterpret_cast<MONITORINFO*>(context);
    MONITORINFO candidate{sizeof(candidate)};
    if (GetMonitorInfoW(monitor, &candidate) && !(candidate.dwFlags & MONITORINFOF_PRIMARY)) {
        *info = candidate;
        return FALSE;
    }
    return TRUE;
}

void OpenSettingsWindow() {
    if (g_settingsWindow && IsWindow(g_settingsWindow)) {
        ShowWindow(g_settingsWindow, SW_RESTORE);
        SetForegroundWindow(g_settingsWindow);
        return;
    }
    WNDCLASSEXW wc{sizeof(wc)};
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpfnWndProc = SettingsProc;
    wc.lpszClassName = kSettingsClass;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(101));
    wc.hIconSm = static_cast<HICON>(LoadImageW(wc.hInstance, MAKEINTRESOURCEW(101), IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED));
    RegisterClassExW(&wc);
    int windowX = CW_USEDEFAULT;
    int windowY = CW_USEDEFAULT;
    if (g_settingsStartOnSecondary) {
        MONITORINFO monitor{sizeof(monitor)};
        EnumDisplayMonitors(nullptr, nullptr, FindSecondarySettingsMonitor,
                            reinterpret_cast<LPARAM>(&monitor));
        if (monitor.rcWork.right > monitor.rcWork.left && monitor.rcWork.bottom > monitor.rcWork.top) {
            windowX = monitor.rcWork.left + (monitor.rcWork.right - monitor.rcWork.left - 900) / 2;
            windowY = monitor.rcWork.top + (monitor.rcWork.bottom - monitor.rcWork.top - 820) / 2;
        }
    }
    g_settingsWindow = CreateWindowExW(WS_EX_APPWINDOW, kSettingsClass, L"Dinamik Ada — Ayarlar",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
        windowX, windowY, 900, 820, nullptr, nullptr,
        GetModuleHandleW(nullptr), nullptr);
    if (!g_settingsWindow) {
        MessageBoxW(g_host, L"Ayar penceresi açılamadı.", L"Dinamik Ada", MB_ICONERROR);
        return;
    }
    if (g_hotkeyConflictFlags.load()) SetWindowTextW(g_settingsWindow, L"Dinamik Ada — Ayarlar — Kısayol çakıştı");
    const BOOL darkTitleBar = TRUE;
    if (FAILED(DwmSetWindowAttribute(g_settingsWindow, 20, &darkTitleBar, sizeof(darkTitleBar))))
        DwmSetWindowAttribute(g_settingsWindow, 19, &darkTitleBar, sizeof(darkTitleBar));
    ApplyDarkSettingsControlTheme(g_settingsWindow);
    ShowWindow(g_settingsWindow, SW_SHOW);
    UpdateWindow(g_settingsWindow);
}

void ReadSettingsStamp(FILETIME& writeTime, DWORD& size) {
    WIN32_FILE_ATTRIBUTE_DATA data{};
    const auto path = StandaloneConfigPath();
    if (GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &data)) {
        writeTime = data.ftLastWriteTime;
        size = data.nFileSizeLow;
    }
}

void CheckSettingsFile() {
    if (g_settingsSaving) return;
    FILETIME writeTime{}; DWORD size{};
    ReadSettingsStamp(writeTime, size);
    if (CompareFileTime(&writeTime, &g_lastSettingsWrite) == 0 && size == g_lastSettingsSize) {
        g_pendingSettingsSince = 0;
        return;
    }
    const ULONGLONG now = GetTickCount64();
    if (!g_pendingSettingsSince || CompareFileTime(&writeTime, &g_pendingSettingsWrite) != 0 ||
        size != g_pendingSettingsSize) {
        g_pendingSettingsWrite = writeTime;
        g_pendingSettingsSize = size;
        g_pendingSettingsSince = now;
        return;
    }
    if (now - g_pendingSettingsSince < 400) return;
    g_pendingSettingsSince = 0;
    Wh_Log(L"Reloading settings after file save.");
    WhTool_ModSettingsChanged();
    // Include writes made by settings migration in the acknowledged stamp.
    ReadSettingsStamp(g_lastSettingsWrite, g_lastSettingsSize);
    g_pendingSettingsWrite = g_lastSettingsWrite;
}

LRESULT CALLBACK HostProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == kHotkeyStatusChangedMessage) {
        if (g_settingsWindow) SetWindowTextW(g_settingsWindow, g_hotkeyConflictFlags.load()
            ? L"Dinamik Ada — Ayarlar — Kısayol çakıştı" : L"Dinamik Ada — Ayarlar");
        return 0;
    }
    if (message == kStandaloneSettingsRequestMessage) {
        OpenSettingsWindow();
        return 0;
    }
    if (message == kStandaloneCloseRequestMessage) {
        PostMessageW(hwnd, WM_CLOSE, 0, 0);
        return 0;
    }
    if (message == WM_TIMER && wParam == kSettingsWatchTimer) {
        CheckSettingsFile();
        return 0;
    }
    if (message == WM_CLOSE) {
        WhTool_ModUninit();
        DestroyWindow(hwnd);
        return 0;
    }
    if (message == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}
}

// Exercise the real child-window visibility and placement without showing
// or saving the settings window.
int TestSettingsLayout(HINSTANCE instance) {
    WNDCLASSEXW wc{sizeof(wc)};
    wc.hInstance = instance;
    wc.lpfnWndProc = SettingsProc;
    wc.lpszClassName = kSettingsClass;
    if (!RegisterClassExW(&wc)) return 10;
    HWND window = CreateWindowExW(0, kSettingsClass, L"Layout test",
        WS_OVERLAPPED | WS_CAPTION | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
        0, 0, 900, 820, nullptr, nullptr, instance, nullptr);
    if (!window) return 11;
    int result = 0;
    for (int pass = 0; pass < 5 && !result; ++pass) {
        for (int category = 0; category < kSettingsCategoryCount && !result; ++category) {
            SendMessageW(window, WM_COMMAND, MAKEWPARAM(kSettingsNavCommandBase + category, BN_CLICKED), 0);
            if (g_selectedSettingsCategory != category || g_settingsScroll != 0) { result = 12; break; }
            const auto& defs = SettingsDefinitions();
            for (size_t i = 0; i < g_settingControls.size(); ++i) {
                const auto& c = g_settingControls[i];
                if (SettingsCategory(defs[i].page) != category) {
                    for (HWND child : {c.sectionLabel, c.label, c.input, c.dropdownButton})
                        if (child && (GetWindowLongPtrW(child, GWL_STYLE) & WS_VISIBLE)) result = 13;
                }
                // Check the actual closed control against the next visible row.
                if (c.input && (GetWindowLongPtrW(c.input, GWL_STYLE) & WS_VISIBLE)) {
                    RECT current{}; GetWindowRect(c.input, &current);
                    // A combo's window rectangle can include its hidden
                    // dropdown. Compare the closed field and button instead.
                    if (defs[i].options) {
                        COMBOBOXINFO info{sizeof(info)};
                        if (GetComboBoxInfo(c.input, &info)) {
                            current = info.rcItem;
                            current.bottom = std::max(current.bottom, info.rcButton.bottom);
                            MapWindowPoints(c.input, nullptr, reinterpret_cast<POINT*>(&current), 2);
                        }
                    }
                    for (size_t j = i + 1; j < g_settingControls.size(); ++j) {
                        if (SettingsCategory(defs[j].page) != category) continue;
                        const auto& next = g_settingControls[j];
                        HWND first = next.label ? next.label : next.input;
                        if (!first || !(GetWindowLongPtrW(first, GWL_STYLE) & WS_VISIBLE)) continue;
                        RECT following{}; GetWindowRect(first, &following);
                        if (following.top < current.bottom + 4 && !result) {
                            wchar_t path[32768]{};
                            if (GetEnvironmentVariableW(L"DINAMIKADA_LAYOUT_REPORT", path, ARRAYSIZE(path))) {
                                wchar_t report[1024]{};
                                swprintf_s(report, ARRAYSIZE(report), L"%s -> %s: current=(%ld,%ld,%ld,%ld) next=(%ld,%ld,%ld,%ld)\\n",
                                    defs[i].key, defs[j].key, current.left, current.top, current.right, current.bottom,
                                    following.left, following.top, following.right, following.bottom);
                                HANDLE file = CreateFileW(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
                                if (file != INVALID_HANDLE_VALUE) {
                                    DWORD written; WriteFile(file, report, static_cast<DWORD>(wcslen(report) * sizeof(wchar_t)), &written, nullptr);
                                    CloseHandle(file);
                                }
                            }
                            result = 15;
                        }
                        break;
                    }
                }
                if (c.dropdownButton && (GetWindowLongPtrW(c.dropdownButton, GWL_STYLE) & WS_VISIBLE)) {
                    RECT arrow{}, input{};
                    GetWindowRect(c.dropdownButton, &arrow);
                    GetWindowRect(c.input, &input);
                    if (arrow.left < input.left || arrow.right > input.right ||
                        arrow.top < input.top || arrow.bottom > input.bottom) result = 14;
                }
            }
            g_settingsScroll = 200;
            LayoutSettingsControls(window);
        }
    }
    DestroyWindow(window);
    UnregisterClassW(kSettingsClass, instance);
    return result;
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR commandLine, int) {
    if (commandLine && std::wstring(commandLine) == L"--test-settings-layout")
        return TestSettingsLayout(instance);
    HANDLE instanceMutex = CreateMutexW(nullptr, FALSE, L"Local\\DinamikAdaStandalone_v1");
    if (!instanceMutex || GetLastError() == ERROR_ALREADY_EXISTS) {
        if (commandLine && std::wstring(commandLine).find(L"--settings") != std::wstring::npos) {
            HWND existingHost = FindStandaloneHostWindow();
            if (existingHost) PostMessageW(existingHost, kStandaloneSettingsRequestMessage, 0, 0);
        }
        if (instanceMutex) CloseHandle(instanceMutex);
        return 0;
    }
    EnsureConfig();
    g_settingsStartOnSecondary = commandLine &&
        std::wstring(commandLine).find(L"--settings-second") != std::wstring::npos;
    if (IsInstalledApplication() &&
        !ApplyAutoStart(StandaloneRead(L"Behavior", L"AutoStart", L"1") == L"1")) {
        Wh_Log(L"Failed to update Windows startup registration.");
    }
    WNDCLASSEXW wc{sizeof(wc)};
    wc.hInstance = instance;
    wc.lpfnWndProc = HostProc;
    wc.lpszClassName = kHostClass;
    wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(101));
    wc.hIconSm = static_cast<HICON>(LoadImageW(instance, MAKEINTRESOURCEW(101), IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED));
    if (!RegisterClassExW(&wc)) return 1;
    g_host = CreateWindowExW(0, kHostClass, L"Dinamik Ada", 0, 0, 0, 0, 0,
                             nullptr, nullptr, instance, nullptr);
    if (!g_host) return 2;
    if (!WhTool_ModInit()) {
        Wh_Log(L"Application initialization failed.");
        DestroyWindow(g_host);
        CloseHandle(instanceMutex);
        return 3;
    }
    ReadSettingsStamp(g_lastSettingsWrite, g_lastSettingsSize);
    g_pendingSettingsWrite = g_lastSettingsWrite;
    SetTimer(g_host, kSettingsWatchTimer, 100, nullptr);
    if (commandLine && std::wstring(commandLine).find(L"--settings") != std::wstring::npos) {
        OpenSettingsWindow();
    }
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    CloseHandle(instanceMutex);
    return static_cast<int>(msg.wParam);
}
