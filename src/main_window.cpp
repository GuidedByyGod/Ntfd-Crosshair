// Ntfd Crosshair - interface principal (Win32 + GDI+).
// Layout novo: sidebar, cabeçalho com idioma/perfis, páginas e popovers.

#include "app.h"

#include <commctrl.h>
#include <dwmapi.h>
#include <shobjidl.h>
#include <windowsx.h>
#include <winternl.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cwchar>
#include <cwctype>
#include <string>
#include <vector>

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "gdiplus.lib")

namespace {

// ---------------------------------------------------------------- layout

constexpr int kSidebarW = 204;
constexpr int kMainX = 228;
constexpr int kMainW = kWinW - kMainX - 22;  // 650
constexpr int kMainRight = kMainX + kMainW;  // 878
constexpr int kPageTop = 92;
constexpr int kMainBottom = kWinH - 24;  // 556
constexpr int kViewH = kMainBottom - kPageTop;  // 464

constexpr unsigned kColBg = 0x0B0C0E;
constexpr unsigned kColSide = 0x0E0F12;
constexpr unsigned kColCard = 0x14161B;
constexpr unsigned kColCard2 = 0x0C0D10;
constexpr unsigned kColText = 0xF2F3F5;
constexpr unsigned kColMuted = 0x8A909C;
constexpr unsigned kColDim = 0x5D626C;
constexpr unsigned kColLine = 0xFFFFFF;  // usar com alpha
constexpr unsigned kColPop = 0x121317;
constexpr unsigned kColLink = 0x7AB2FF;

enum : int {
    ID_NAV_FIRST = 100,  // + página (0..3)
    ID_LANG_BUTTON = 110,
    ID_LANG_OPTION_FIRST = 120,  // + idioma (0..6)
    ID_PROFILES_BUTTON = 130,
    ID_PROFILE_OPTION_FIRST = 140,  // + perfil (0..7)
    ID_PROFILE_CREATE = 150,
    ID_MINIMIZE = 160,
    ID_CLOSE = 161,
    ID_TOGGLE_ENABLED = 170,
    ID_TYPE_DOT = 171,
    ID_TYPE_CROSS = 172,
    ID_TYPE_IMAGE = 173,
    ID_HEX_FIELD = 174,
    ID_OUTLINE_TOGGLE = 175,
    ID_PALETTE_COLOR = 176,
    ID_PALETTE_OUTLINE = 177,
    ID_IMPORT_IMAGE = 178,
    ID_REMOVE_IMAGE = 179,
    ID_TOGGLE_HIDE_AIM = 180,
    ID_IMPORT_WALLPAPER = 181,
    ID_REMOVE_WALLPAPER = 182,
    ID_RESET_DEFAULTS = 183,
    ID_OPEN_REPO = 184,
    ID_SCROLLBAR = 185,
    ID_PALETTE_HEX_FIELD = 186,
    ID_TOGGLE_FIVEM_ONLY = 187,
    ID_PROFILE_DELETE_FIRST = 190,  // + perfil (0..7)
    ID_PICKER_WHEEL = 300,
    ID_PICKER_HUE = 301,
    ID_PICKER_VALUE = 302,
    ID_PICKER_ALPHA = 303,
    ID_PALETTE_COPY = 304,
    ID_SLIDER_FIRST = 500,  // + Field
    ID_VALUE_FIRST = 520,   // + Field
};

enum Field : int {
    F_SIZE = 0,
    F_WIDTH,
    F_HEIGHT,
    F_BORDER,
    F_OPACITY,
    F_OFFSET_X,
    F_OFFSET_Y,
    F_DIM,
    F_BLUR,
    F_COUNT,
};

struct Hotspot {
    int id;
    Gdiplus::RectF rect;
};

struct LangDef {
    const wchar_t* code;
    const wchar_t* label;
    const wchar_t* shortLabel;
    const wchar_t* flag;
};

const LangDef kLangs[] = {
    {L"pt-BR", L"Português (BR)", L"PT", L"br"},
    {L"en-US", L"English (US)", L"EN", L"us"},
    {L"es", L"Español", L"ES", L"es"},
    {L"fr", L"Français", L"FR", L"fr"},
    {L"pt-PT", L"Português (PT)", L"PT", L"pt"},
    {L"zh", L"中文 (简体)", L"中文", L"cn"},
    {L"ja", L"日本語", L"日本語", L"jp"},
};
constexpr int kLangCount = static_cast<int>(sizeof(kLangs) / sizeof(kLangs[0]));

const wchar_t* const kPageTitleKeys[] = {L"Mira", L"Banner", L"Resetar",
                                         L"Sobre"};
const wchar_t* const kPageSubKeys[] = {
    L"Personalize a mira exibida no centro da tela.",
    L"Personalize o fundo do aplicativo com uma imagem.",
    L"Restaure os valores padrão.",
    L"Versão e links.",
};
const wchar_t* const kNavKeys[] = {L"Mira", L"Banner", L"Resetar", L"Sobre"};

// ---------------------------------------------------------------- estado

std::vector<Hotspot> g_hotspots;
float g_originX = 0.0f;
float g_originY = 0.0f;
int g_clipTop = -100000;
int g_clipBottom = 100000;

int g_hover = 0;
int g_pressed = 0;
int g_dragField = -1;
bool g_trackingLeave = false;
ULONGLONG g_lastSliderUpdate = 0;

Gdiplus::RectF g_trackRects[F_COUNT];
Gdiplus::RectF g_valueRects[F_COUNT];
Gdiplus::RectF g_hexFieldRect;
Gdiplus::RectF g_paletteAnchor[2];
Gdiplus::RectF g_pickerHueRect;
Gdiplus::RectF g_pickerValueRect;
Gdiplus::RectF g_pickerAlphaRect;
Gdiplus::RectF g_pickerCopyRect;
float g_pickerWheelCx = 0.0f;
float g_pickerWheelCy = 0.0f;
float g_pickerWheelR = 1.0f;
float g_pickH = 0.0f;
float g_pickS = 0.0f;
float g_pickV = 1.0f;
float g_pickA = 1.0f;

enum class PickerDrag : int { None, Wheel, Hue, Value, Alpha };
PickerDrag g_pickerDrag = PickerDrag::None;

Gdiplus::RectF g_langPillRect;
Gdiplus::RectF g_profilesPillRect;
Gdiplus::RectF g_langMenuRect;
Gdiplus::RectF g_profilesMenuRect;
Gdiplus::RectF g_palettePopupRect;
Gdiplus::RectF g_paletteHexRect;
Gdiplus::RectF g_scrollThumbRect;

bool g_langMenuOpen = false;
bool g_profilesMenuOpen = false;
bool g_paletteOpen = false;
int g_paletteTarget = 0;  // 0 = mira, 1 = borda
bool g_scrollbarDrag = false;
float g_scrollbarGrab = 0.0f;
int g_scrollY = 0;
int g_scrollMax = 0;

std::wstring g_toast;
ULONGLONG g_toastUntil = 0;

// Edição inline (campos numéricos / hex)
enum class EditMode : int { None, Field, MainColor, PaletteColor };
HWND g_edit = nullptr;
EditMode g_editMode = EditMode::None;
int g_editField = -1;
WNDPROC g_oldEditProc = nullptr;
bool g_committingEdit = false;
HFONT g_editFont = nullptr;
HBRUSH g_editBrush = nullptr;

HWND g_profileEdit = nullptr;
WNDPROC g_oldProfileProc = nullptr;

constexpr UINT kMsgProfileCreate = WM_APP + 10;
constexpr UINT kMsgProfileEsc = WM_APP + 11;

std::unique_ptr<Gdiplus::Bitmap> g_blurBitmap;
std::wstring g_blurKeyPath;
int g_blurKey = -1;
std::unique_ptr<Gdiplus::Bitmap> g_wheelBitmap;
int g_wheelBitmapSize = 0;

// ---------------------------------------------------------------- util

ULONGLONG NowMs() {
    using namespace std::chrono;
    return static_cast<ULONGLONG>(
        duration_cast<milliseconds>(steady_clock::now().time_since_epoch())
            .count());
}

Gdiplus::RectF ShiftRect(const Gdiplus::RectF& r) {
    return Gdiplus::RectF(r.X + g_originX, r.Y + g_originY, r.Width,
                          r.Height);
}

void AddHotspot(int id, const Gdiplus::RectF& local) {
    Gdiplus::RectF r = ShiftRect(local);
    if (r.Y < static_cast<float>(g_clipTop)) {
        const float cut = static_cast<float>(g_clipTop) - r.Y;
        r.Y += cut;
        r.Height -= cut;
    }
    if (r.Y + r.Height > static_cast<float>(g_clipBottom)) {
        r.Height = static_cast<float>(g_clipBottom) - r.Y;
    }
    if (r.Width <= 0.0f || r.Height <= 0.0f) return;
    g_hotspots.push_back({id, r});
}

bool Contains(const Gdiplus::RectF& r, float x, float y) {
    return x >= r.X && y >= r.Y && x < r.X + r.Width && y < r.Y + r.Height;
}

int HitTest(float x, float y) {
    for (auto it = g_hotspots.rbegin(); it != g_hotspots.rend(); ++it) {
        if (Contains(it->rect, x, y)) return it->id;
    }
    return 0;
}

bool Hot(int id) { return id != 0 && (g_hover == id || g_pressed == id); }

void AddRoundRectPath(Gdiplus::GraphicsPath& path, const Gdiplus::RectF& r,
                      float radius) {
    float d = radius * 2.0f;
    if (d > r.Width) d = r.Width;
    if (d > r.Height) d = r.Height;
    if (d < 0.01f) {
        path.AddRectangle(r);
        return;
    }
    path.AddArc(r.X, r.Y, d, d, 180.0f, 90.0f);
    path.AddArc(r.X + r.Width - d, r.Y, d, d, 270.0f, 90.0f);
    path.AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0.0f, 90.0f);
    path.AddArc(r.X, r.Y + r.Height - d, d, d, 90.0f, 90.0f);
    path.CloseFigure();
}

float MeasureText(Gdiplus::Graphics& g, const std::wstring& text,
                  const Gdiplus::Font& font) {
    Gdiplus::StringFormat fmt(Gdiplus::StringFormat::GenericTypographic());
    Gdiplus::RectF layout;
    g.MeasureString(text.c_str(), static_cast<INT>(text.size()), &font,
                    Gdiplus::PointF(0.0f, 0.0f), &fmt, &layout);
    return layout.Width;
}

int GetLangIndex() {
    for (int i = 0; i < kLangCount; ++i) {
        if (_wcsicmp(kLangs[i].code, g_settings.language.c_str()) == 0)
            return i;
    }
    return 0;
}

std::wstring ColorHex6(const Gdiplus::Color& c) {
    wchar_t buf[16] = {};
    swprintf_s(buf, L"#%02X%02X%02X", c.GetR(), c.GetG(), c.GetB());
    return buf;
}

std::wstring ColorHex8(const Gdiplus::Color& c) {
    wchar_t buf[16] = {};
    swprintf_s(buf, L"#%02X%02X%02X%02X", c.GetR(), c.GetG(), c.GetB(),
               c.GetA());
    return buf;
}

bool ParseHexColor(const std::wstring& input, Gdiplus::Color& out,
                   int* digits = nullptr) {
    std::wstring h = input;
    while (!h.empty() && (h.front() == L' ' || h.front() == L'\t'))
        h.erase(h.begin());
    while (!h.empty() && (h.back() == L' ' || h.back() == L'\t'))
        h.pop_back();
    if (!h.empty() && h[0] == L'#') h.erase(0, 1);
    if (h.size() != 6 && h.size() != 8) return false;
    for (wchar_t ch : h) {
        if (!iswxdigit(ch)) return false;
    }
    const unsigned long value = wcstoul(h.substr(0, 6).c_str(), nullptr, 16);
    BYTE alpha = 255;
    if (h.size() == 8) {
        alpha = static_cast<BYTE>(wcstoul(h.substr(6, 2).c_str(), nullptr, 16));
    }
    if (digits) *digits = static_cast<int>(h.size());
    out = Gdiplus::Color(alpha, static_cast<BYTE>((value >> 16) & 0xFF),
                         static_cast<BYTE>((value >> 8) & 0xFF),
                         static_cast<BYTE>(value & 0xFF));
    return true;
}

Gdiplus::Color HsvColor(float h, float s, float v, float a = 1.0f) {
    h = fmodf(h, 360.0f);
    if (h < 0.0f) h += 360.0f;
    s = ClampF(s, 0.0f, 1.0f);
    v = ClampF(v, 0.0f, 1.0f);
    a = ClampF(a, 0.0f, 1.0f);
    const float c = v * s;
    const float hp = h / 60.0f;
    const float x = c * (1.0f - fabsf(fmodf(hp, 2.0f) - 1.0f));
    float r = 0.0f, g = 0.0f, b = 0.0f;
    switch (static_cast<int>(hp) % 6) {
        case 0: r = c; g = x; break;
        case 1: r = x; g = c; break;
        case 2: g = c; b = x; break;
        case 3: g = x; b = c; break;
        case 4: r = x; b = c; break;
        default: r = c; b = x; break;
    }
    const float m = v - c;
    return Gdiplus::Color(
        static_cast<BYTE>(std::lround(a * 255.0f)),
        static_cast<BYTE>(std::lround((r + m) * 255.0f)),
        static_cast<BYTE>(std::lround((g + m) * 255.0f)),
        static_cast<BYTE>(std::lround((b + m) * 255.0f)));
}

void RgbToHsv(const Gdiplus::Color& color, float& h, float& s, float& v,
              float& a) {
    const float r = color.GetR() / 255.0f;
    const float g = color.GetG() / 255.0f;
    const float b = color.GetB() / 255.0f;
    a = color.GetA() / 255.0f;
    const float mx = std::max(r, std::max(g, b));
    const float mn = std::min(r, std::min(g, b));
    const float d = mx - mn;
    v = mx;
    s = mx > 0.0f ? d / mx : 0.0f;
    if (d <= 0.00001f) {
        h = 0.0f;
        return;
    }
    if (mx == r) {
        h = 60.0f * fmodf((g - b) / d + 6.0f, 6.0f);
    } else if (mx == g) {
        h = 60.0f * ((b - r) / d + 2.0f);
    } else {
        h = 60.0f * ((r - g) / d + 4.0f);
    }
    if (h < 0.0f) h += 360.0f;
}

// ---------------------------------------------------------------- campos

const wchar_t* FieldKey(Field f) {
    switch (f) {
        case F_SIZE: return L"Tamanho";
        case F_WIDTH: return L"Largura";
        case F_HEIGHT: return L"Altura";
        case F_BORDER: return L"Borda";
        case F_OPACITY: return L"Opacidade";
        case F_OFFSET_X: return L"Horizontal";
        case F_OFFSET_Y: return L"Vertical";
        case F_DIM: return L"Escurecer";
        case F_BLUR: return L"Blur";
        default: return L"";
    }
}

float FieldMin(Field f) {
    switch (f) {
        case F_SIZE:
        case F_WIDTH:
        case F_HEIGHT: return 0.0f;
        case F_BORDER: return 0.0f;
        case F_OPACITY: return 0.0f;
        case F_OFFSET_X:
        case F_OFFSET_Y: return -100.0f;
        case F_DIM: return 0.0f;
        case F_BLUR: return 0.0f;
        default: return 0.0f;
    }
}

float FieldMax(Field f) {
    switch (f) {
        case F_SIZE:
        case F_WIDTH:
        case F_HEIGHT: return 2.0f;
        case F_BORDER: return 10.0f;
        case F_OPACITY: return 100.0f;
        case F_OFFSET_X:
        case F_OFFSET_Y: return 100.0f;
        case F_DIM: return 90.0f;
        case F_BLUR: return 24.0f;
        default: return 100.0f;
    }
}

bool FieldIsFloat(Field f) {
    return f == F_SIZE || f == F_WIDTH || f == F_HEIGHT;
}

float ValueOf(Field f) {
    switch (f) {
        case F_SIZE: return g_settings.size;
        case F_WIDTH: return g_settings.width;
        case F_HEIGHT: return g_settings.height;
        case F_BORDER: return static_cast<float>(g_settings.border);
        case F_OPACITY: return static_cast<float>(g_settings.opacity);
        case F_OFFSET_X: return static_cast<float>(g_settings.offsetX);
        case F_OFFSET_Y: return static_cast<float>(g_settings.offsetY);
        case F_DIM: return static_cast<float>(g_settings.dim);
        case F_BLUR: return static_cast<float>(g_settings.blur);
        default: return 0.0f;
    }
}

void SetFieldValue(Field f, float value) {
    const float v = ClampF(value, FieldMin(f), FieldMax(f));
    switch (f) {
        case F_SIZE: g_settings.size = std::round(v * 100.0f) / 100.0f; break;
        case F_WIDTH: g_settings.width = std::round(v * 100.0f) / 100.0f; break;
        case F_HEIGHT: g_settings.height = std::round(v * 100.0f) / 100.0f; break;
        case F_BORDER: g_settings.border = ClampI(static_cast<int>(std::lround(v)), 0, 10); break;
        case F_OPACITY: g_settings.opacity = ClampI(static_cast<int>(std::lround(v)), 0, 100); break;
        case F_OFFSET_X: g_settings.offsetX = ClampI(static_cast<int>(std::lround(v)), -100, 100); break;
        case F_OFFSET_Y: g_settings.offsetY = ClampI(static_cast<int>(std::lround(v)), -100, 100); break;
        case F_DIM: g_settings.dim = ClampI(static_cast<int>(std::lround(v)), 0, 90); break;
        case F_BLUR: g_settings.blur = ClampI(static_cast<int>(std::lround(v)), 0, 24); break;
        default: break;
    }
}

std::wstring FieldRaw(Field f) {
    wchar_t buf[32] = {};
    if (FieldIsFloat(f)) {
        swprintf_s(buf, L"%.2f", ValueOf(f));
    } else {
        swprintf_s(buf, L"%d", static_cast<int>(std::lround(ValueOf(f))));
    }
    return buf;
}

std::wstring FieldDisplay(Field f) {
    wchar_t buf[32] = {};
    switch (f) {
        case F_SIZE:
        case F_WIDTH:
        case F_HEIGHT:
            swprintf_s(buf, L"%.2f", ValueOf(f));
            break;
        case F_BORDER:
        case F_BLUR:
            swprintf_s(buf, L"%dpx", static_cast<int>(std::lround(ValueOf(f))));
            break;
        case F_OPACITY:
        case F_DIM:
            swprintf_s(buf, L"%d%%", static_cast<int>(std::lround(ValueOf(f))));
            break;
        default:
            swprintf_s(buf, L"%d", static_cast<int>(std::lround(ValueOf(f))));
            break;
    }
    return buf;
}

// ---------------------------------------------------------------- desenho base

void DrawCard(Gdiplus::Graphics& g, const Gdiplus::RectF& r) {
    FillRound(g, r, 18.0f, Hex(kColCard, 199));
    StrokeRound(g, r, 18.0f, Hex(kColLine, 23), 1.0f);
}

void DrawToggle(Gdiplus::Graphics& g, int id, float x, float y, bool on) {
    const Gdiplus::RectF r(x, y, 50.0f, 28.0f);
    AddHotspot(id, r);
    const bool hot = Hot(id);
    if (on) {
        FillRound(g, r, 14.0f, Hex(0xFFFFFF));
        StrokeRound(g, r, 14.0f, hot ? Hex(0xFFFFFF) : Hex(kColLine, 41),
                    1.0f);
        const Gdiplus::RectF knob(x + 27.0f, y + 4.0f, 20.0f, 20.0f);
        Gdiplus::SolidBrush b(Hex(0x000000));
        g.FillEllipse(&b, knob.X, knob.Y, knob.Width, knob.Height);
    } else {
        FillRound(g, r, 14.0f, Hex(0xFFFFFF, 15));
        StrokeRound(g, r, 14.0f, hot ? Hex(kColLine, 102) : Hex(kColLine, 41),
                    1.0f);
        const Gdiplus::RectF knob(x + 3.0f, y + 4.0f, 20.0f, 20.0f);
        Gdiplus::SolidBrush b(Hex(0x8B909A));
        g.FillEllipse(&b, knob.X, knob.Y, knob.Width, knob.Height);
    }
}

float ButtonWidth(Gdiplus::Graphics& g, const std::wstring& label) {
    return std::max(96.0f, MeasureText(g, label, *g_fonts.captionStrong) + 36.0f);
}

void DrawButton(Gdiplus::Graphics& g, int id, const Gdiplus::RectF& r,
                const std::wstring& label, bool primary = false) {
    AddHotspot(id, r);
    const bool hot = Hot(id);
    Gdiplus::Color fill = hot ? Hex(0xFFFFFF)
                              : Hex(primary ? 0xFFFFFF : kColCard2, 180);
    Gdiplus::Color border = hot ? Hex(0xFFFFFF)
                                : Hex(kColLine, primary ? 60 : 41);
    Gdiplus::Color text = hot ? Hex(0x000000)
                              : Hex(primary ? 0x000000 : kColText);
    FillRound(g, r, 12.0f, fill);
    StrokeRound(g, r, 12.0f, border, 1.0f);
    DrawTextUi(g, label, *g_fonts.captionStrong, r, text,
               kTextCenter | kTextVCenter);
}

void DrawLinkButton(Gdiplus::Graphics& g, int id, const Gdiplus::RectF& r,
                    const std::wstring& label) {
    AddHotspot(id, r);
    DrawTextUi(g, label, *g_fonts.caption,
               r, Hex(Hot(id) ? 0xFFFFFF : kColLink),
               kTextLeft | kTextVCenter);
}

void DrawSectionTitle(Gdiplus::Graphics& g, const std::wstring& text, float y) {
    DrawTextUi(g, text, *g_fonts.h2,
               Gdiplus::RectF(kMainX, y, static_cast<float>(kMainW), 18.0f),
               Hex(kColText), kTextVCenter | kTextEllipsis);
}

void DrawCaps(Gdiplus::Graphics& g, const std::wstring& text, float x, float y) {
    DrawTextUi(g, text, *g_fonts.tinyStrong, Gdiplus::RectF(x, y, 280.0f, 14.0f),
               Hex(kColMuted), kTextVCenter);
}

// ---------------------------------------------------------------- ícones

void DrawIcon(Gdiplus::Graphics& g, int kind, const Gdiplus::RectF& r,
              const Gdiplus::Color& color) {
    const float sx = r.Width / 24.0f;
    const float sy = r.Height / 24.0f;
    auto px = [&](float v) { return r.X + v * sx; };
    auto py = [&](float v) { return r.Y + v * sy; };
    Gdiplus::Pen pen(color, std::max(1.25f, 1.8f * sx));
    pen.SetLineCap(Gdiplus::LineCapRound, Gdiplus::LineCapRound,
                   Gdiplus::DashCapRound);
    pen.SetLineJoin(Gdiplus::LineJoinRound);

    if (kind == 0) {  // mira
        g.DrawEllipse(&pen, px(4.0f), py(4.0f), 16.0f * sx, 16.0f * sy);
        g.DrawLine(&pen, px(12.0f), py(2.0f), px(12.0f), py(7.0f));
        g.DrawLine(&pen, px(12.0f), py(17.0f), px(12.0f), py(22.0f));
        g.DrawLine(&pen, px(2.0f), py(12.0f), px(7.0f), py(12.0f));
        g.DrawLine(&pen, px(17.0f), py(12.0f), px(22.0f), py(12.0f));
    } else if (kind == 1) {  // banner
        Gdiplus::GraphicsPath frame;
        AddRoundRectPath(frame, Gdiplus::RectF(px(3.0f), py(4.0f), 18.0f * sx, 16.0f * sy),
                         3.0f * sx);
        g.DrawPath(&pen, &frame);
        Gdiplus::SolidBrush dot(color);
        g.FillEllipse(&dot, px(7.4f), py(8.4f), 3.2f * sx, 3.2f * sy);
        const Gdiplus::PointF lines[] = {
            Gdiplus::PointF(px(4.0f), py(18.0f)),
            Gdiplus::PointF(px(9.0f), py(13.0f)),
            Gdiplus::PointF(px(13.0f), py(17.0f)),
            Gdiplus::PointF(px(16.0f), py(14.0f)),
            Gdiplus::PointF(px(20.0f), py(18.0f))};
        g.DrawLines(&pen, lines, 5);
    } else if (kind == 2) {  // resetar
        g.DrawArc(&pen, px(4.0f), py(4.0f), 16.0f * sx, 16.0f * sy, -40.0f,
                  305.0f);
        const Gdiplus::PointF arrow[] = {
            Gdiplus::PointF(px(4.2f), py(3.6f)),
            Gdiplus::PointF(px(4.0f), py(9.4f)),
            Gdiplus::PointF(px(9.6f), py(9.2f))};
        g.DrawLines(&pen, arrow, 3);
    } else if (kind == 3) {  // sobre / info
        g.DrawEllipse(&pen, px(3.0f), py(3.0f), 18.0f * sx, 18.0f * sy);
        g.DrawLine(&pen, px(12.0f), py(11.0f), px(12.0f), py(17.0f));
        Gdiplus::SolidBrush dot(color);
        g.FillEllipse(&dot, px(11.0f), py(7.0f), 2.0f * sx, 2.0f * sy);
    } else if (kind == 4) {  // bookmark
        Gdiplus::GraphicsPath path;
        const Gdiplus::PointF pts[] = {
            Gdiplus::PointF(px(6.0f), py(3.0f)),
            Gdiplus::PointF(px(18.0f), py(3.0f)),
            Gdiplus::PointF(px(18.0f), py(21.0f)),
            Gdiplus::PointF(px(12.0f), py(17.0f)),
            Gdiplus::PointF(px(6.0f), py(21.0f))};
        path.AddPolygon(pts, 5);
        g.DrawPath(&pen, &path);
    } else if (kind == 5) {  // chevron
        const Gdiplus::PointF pts[] = {
            Gdiplus::PointF(px(6.0f), py(9.0f)),
            Gdiplus::PointF(px(12.0f), py(15.0f)),
            Gdiplus::PointF(px(18.0f), py(9.0f))};
        g.DrawLines(&pen, pts, 3);
    } else if (kind == 6) {  // minimizar
        g.DrawLine(&pen, px(4.0f), py(12.0f), px(20.0f), py(12.0f));
    } else if (kind == 7) {  // fechar
        g.DrawLine(&pen, px(5.0f), py(5.0f), px(19.0f), py(19.0f));
        g.DrawLine(&pen, px(19.0f), py(5.0f), px(5.0f), py(19.0f));
    }
}

void DrawFlagSafe(Gdiplus::Graphics& g, const wchar_t* flag,
                  const Gdiplus::RectF& r) {
    const Gdiplus::GraphicsState state = g.Save();
    Gdiplus::GraphicsPath clip;
    AddRoundRectPath(clip, r, 3.0f);
    g.SetClip(&clip);
    const float sx = r.Width / 20.0f;
    const float sy = r.Height / 14.0f;
    auto fill = [&](unsigned rgb, float x, float y, float w, float h) {
        Gdiplus::SolidBrush b(Hex(rgb));
        g.FillRectangle(&b, r.X + x * sx, r.Y + y * sy, w * sx, h * sy);
    };
    if (wcscmp(flag, L"br") == 0) {
        fill(0x229E45, 0, 0, 20, 14);
        const Gdiplus::PointF diamond[] = {
            Gdiplus::PointF(r.X + 10 * sx, r.Y + 1.5f * sy),
            Gdiplus::PointF(r.X + 18 * sx, r.Y + 7 * sy),
            Gdiplus::PointF(r.X + 10 * sx, r.Y + 12.5f * sy),
            Gdiplus::PointF(r.X + 2 * sx, r.Y + 7 * sy)};
        Gdiplus::SolidBrush yellow(Hex(0xF8E509));
        g.FillPolygon(&yellow, diamond, 4);
        Gdiplus::SolidBrush blue(Hex(0x2B3990));
        g.FillEllipse(&blue, r.X + 7 * sx, r.Y + 4 * sy, 6 * sx, 6 * sy);
    } else if (wcscmp(flag, L"us") == 0) {
        fill(0xB22234, 0, 0, 20, 14);
        Gdiplus::Pen white(Hex(0xFFFFFF), 1.4f * sy);
        for (int i = 0; i < 5; ++i) {
            const float y = 1.5f + i * 2.8f;
            g.DrawLine(&white, r.X, r.Y + y * sy, r.X + r.Width, r.Y + y * sy);
        }
        fill(0x3C3B6E, 0, 0, 9, 7.5f);
    } else if (wcscmp(flag, L"es") == 0) {
        fill(0xC60B1E, 0, 0, 20, 14);
        fill(0xFFC400, 0, 3.5f, 20, 7);
    } else if (wcscmp(flag, L"fr") == 0) {
        fill(0xFFFFFF, 0, 0, 20, 14);
        fill(0x0055A4, 0, 0, 6.7f, 14);
        fill(0xEF4135, 13.3f, 0, 6.7f, 14);
    } else if (wcscmp(flag, L"pt") == 0) {
        fill(0xFF0000, 0, 0, 20, 14);
        fill(0x006600, 0, 0, 8, 14);
        Gdiplus::SolidBrush yellow(Hex(0xFFE000));
        g.FillEllipse(&yellow, r.X + 5.5f * sx, r.Y + 4.5f * sy, 5 * sx, 5 * sy);
    } else if (wcscmp(flag, L"cn") == 0) {
        fill(0xDE2910, 0, 0, 20, 14);
        const Gdiplus::PointF star[] = {
            Gdiplus::PointF(r.X + 4 * sx, r.Y + 2 * sy),
            Gdiplus::PointF(r.X + 4.6f * sx, r.Y + 3.6f * sy),
            Gdiplus::PointF(r.X + 6.3f * sx, r.Y + 3.7f * sy),
            Gdiplus::PointF(r.X + 5.0f * sx, r.Y + 4.7f * sy),
            Gdiplus::PointF(r.X + 5.4f * sx, r.Y + 6.3f * sy),
            Gdiplus::PointF(r.X + 4.0f * sx, r.Y + 5.4f * sy),
            Gdiplus::PointF(r.X + 2.6f * sx, r.Y + 6.3f * sy),
            Gdiplus::PointF(r.X + 3.0f * sx, r.Y + 4.7f * sy),
            Gdiplus::PointF(r.X + 1.7f * sx, r.Y + 3.7f * sy),
            Gdiplus::PointF(r.X + 3.4f * sx, r.Y + 3.6f * sy)};
        Gdiplus::SolidBrush yellow(Hex(0xFFDE00));
        g.FillPolygon(&yellow, star, 10);
    } else {
        fill(0xFFFFFF, 0, 0, 20, 14);
        Gdiplus::SolidBrush red(Hex(0xBC002D));
        g.FillEllipse(&red, r.X + 6 * sx, r.Y + 3 * sy, 8 * sx, 8 * sy);
    }
    g.Restore(state);
}

// ---------------------------------------------------------------- controles

void DrawSlider(Gdiplus::Graphics& g, Field field, float x, float y,
                float width) {
    const std::wstring label = UiText(FieldKey(field));
    DrawTextUi(g, label, *g_fonts.caption, Gdiplus::RectF(x, y, 78.0f, 30.0f),
               Hex(kColMuted), kTextLeft | kTextVCenter);

    const float trackX = x + 92.0f;
    const float trackW = width - 92.0f - 14.0f - 62.0f;
    const Gdiplus::RectF track(trackX, y + 12.0f, trackW, 6.0f);
    const float minV = FieldMin(field);
    const float maxV = FieldMax(field);
    const float val = ValueOf(field);
    const float p = ClampF((val - minV) / (maxV - minV), 0.0f, 1.0f);

    FillRound(g, track, 4.0f, Hex(0xFFFFFF, 30));
    if (p > 0.0f) {
        FillRound(g, Gdiplus::RectF(track.X, track.Y, trackW * p, track.Height),
                  4.0f, Hex(0xFFFFFF));
    }

    const float thumbX = track.X + trackW * p;
    FillRound(g, Gdiplus::RectF(thumbX - 10.0f, y + 5.0f, 20.0f, 20.0f),
              7.0f, Hex(0x000000, 90));
    FillRound(g, Gdiplus::RectF(thumbX - 8.0f, y + 7.0f, 16.0f, 16.0f),
              5.0f, Hex(0xFFFFFF));

    const Gdiplus::RectF fieldRect(x + width - 62.0f, y, 62.0f, 30.0f);
    FillRound(g, fieldRect, 9.0f, Hex(kColCard2, 180));
    StrokeRound(g, fieldRect, 9.0f, Hex(kColLine, 23), 1.0f);
    DrawTextUi(g, FieldDisplay(field), *g_fonts.value, fieldRect,
               Hex(0xE8EBF0), kTextCenter | kTextVCenter);

    AddHotspot(ID_SLIDER_FIRST + static_cast<int>(field),
               Gdiplus::RectF(trackX - 8.0f, y + 1.0f, trackW + 16.0f, 28.0f));
    AddHotspot(ID_VALUE_FIRST + static_cast<int>(field), fieldRect);
    g_trackRects[field] = ShiftRect(Gdiplus::RectF(trackX, y, trackW, 30.0f));
    g_valueRects[field] = ShiftRect(fieldRect);
}

void DrawPillBase(Gdiplus::Graphics& g, const Gdiplus::RectF& r, bool hot) {
    FillRound(g, r, 12.0f, Hex(kColCard2, 179));
    StrokeRound(g, r, 12.0f, hot ? Hex(kColLine, 102) : Hex(kColLine, 41),
                1.0f);
}

// ---------------------------------------------------------------- header/sidebar

void DrawSidebar(Gdiplus::Graphics& g) {
    Gdiplus::SolidBrush sideBrush(Hex(kColSide, 209));
    g.FillRectangle(&sideBrush, 0.0f, 0.0f, static_cast<float>(kSidebarW),
                    static_cast<float>(kWinH));
    Gdiplus::SolidBrush line(Hex(kColLine, 23));
    g.FillRectangle(&line, static_cast<float>(kSidebarW) - 1.0f, 0.0f, 1.0f,
                    static_cast<float>(kWinH));

    DrawBrandLogo(g, Gdiplus::RectF(20, 22, 38, 38), 1.0f, 1.0f);
    DrawTextUi(g, L"Ntfd Crosshair", *g_fonts.logoTitle,
               Gdiplus::RectF(69, 21, 130, 40), Hex(kColText),
               kTextLeft | kTextVCenter | kTextEllipsis);

    for (int i = 0; i < 4; ++i) {
        const Gdiplus::RectF item(12.0f, 90.0f + i * 50.0f,
                                  static_cast<float>(kSidebarW) - 24.0f, 42.0f);
        const int id = ID_NAV_FIRST + i;
        AddHotspot(id, item);
        const bool active = (g_page == i);
        const bool hot = Hot(id);
        if (active) {
            FillRound(g, item, 12.0f, Hex(0x000000));
            StrokeRound(g, item, 12.0f, Hex(kColLine, 41), 1.0f);
        } else if (hot) {
            FillRound(g, item, 12.0f, Hex(0xFFFFFF, 18));
        }
        const Gdiplus::Color fg =
            active ? Hex(0xFFFFFF) : Hex(hot ? kColText : kColMuted);
        DrawIcon(g, i, Gdiplus::RectF(item.X + 15.0f, item.Y + 12.5f, 17.0f,
                                      17.0f),
                 fg);
        DrawTextUi(g, UiText(kNavKeys[i]), *g_fonts.nav,
                   Gdiplus::RectF(item.X + 44.0f, item.Y, item.Width - 52.0f,
                                  item.Height),
                   fg, kTextLeft | kTextVCenter | kTextEllipsis);
    }
}

void DrawHeader(Gdiplus::Graphics& g) {
    // Botões minimizar / fechar
    const Gdiplus::RectF closeR(kWinW - 30.0f - 30.0f, 28.0f, 30.0f, 30.0f);
    const Gdiplus::RectF minR(closeR.X - 8.0f - 30.0f, 28.0f, 30.0f, 30.0f);
    AddHotspot(ID_CLOSE, closeR);
    AddHotspot(ID_MINIMIZE, minR);
    if (Hot(ID_CLOSE)) FillRound(g, closeR, 8.0f, Hex(0xE5484D));
    else if (Hot(ID_MINIMIZE)) FillRound(g, minR, 8.0f, Hex(0xFFFFFF, 20));
    DrawIcon(g, 7, Gdiplus::RectF(closeR.X + 8.0f, closeR.Y + 8.0f, 14.0f,
                                  14.0f),
             Hex(kColText));
    DrawIcon(g, 6, Gdiplus::RectF(minR.X + 8.0f, minR.Y + 8.0f, 14.0f, 14.0f),
             Hex(kColText));

    const int langIdx = GetLangIndex();
    const std::wstring langShort = kLangs[langIdx].shortLabel;
    const float langTextW = MeasureText(g, langShort, *g_fonts.captionStrong);
    float langW = std::max(78.0f, 12.0f + 20.0f + 8.0f + langTextW + 8.0f + 10.0f + 12.0f);

    const std::wstring profLabel =
        g_currentProfile.empty() ? UiText(L"Perfis") : g_currentProfile;
    const float profTextW =
        MeasureText(g, profLabel, *g_fonts.captionStrong);
    float profW = std::max(100.0f, 14.0f + 15.0f + 8.0f + profTextW + 28.0f);
    profW = std::min(profW, 170.0f);

    const float profRight = minR.X - 10.0f;
    const Gdiplus::RectF profR(profRight - profW, 26.0f, profW, 34.0f);
    const float langRight = profR.X - 10.0f;
    const Gdiplus::RectF langR(langRight - langW, 26.0f, langW, 34.0f);
    g_langPillRect = langR;
    g_profilesPillRect = profR;

    AddHotspot(ID_LANG_BUTTON, langR);
    DrawPillBase(g, langR, Hot(ID_LANG_BUTTON) || g_langMenuOpen);
    DrawFlagSafe(g, kLangs[langIdx].flag,
                 Gdiplus::RectF(langR.X + 12.0f, langR.Y + 10.0f, 20.0f, 14.0f));
    DrawTextUi(g, kLangs[langIdx].shortLabel, *g_fonts.captionStrong,
               Gdiplus::RectF(langR.X + 40.0f, langR.Y, langTextW + 8.0f,
                              langR.Height),
               Hex(kColText), kTextLeft | kTextVCenter);
    DrawIcon(g, 5,
             Gdiplus::RectF(langR.X + langR.Width - 22.0f, langR.Y + 11.0f,
                            10.0f, 10.0f),
             Hex(kColMuted));

    AddHotspot(ID_PROFILES_BUTTON, profR);
    DrawPillBase(g, profR, Hot(ID_PROFILES_BUTTON) || g_profilesMenuOpen);
    DrawIcon(g, 4,
             Gdiplus::RectF(profR.X + 14.0f, profR.Y + 9.5f, 15.0f, 15.0f),
             Hex(kColMuted));
    DrawTextUi(g, profLabel, *g_fonts.captionStrong,
               Gdiplus::RectF(profR.X + 37.0f, profR.Y, profR.Width - 47.0f,
                              profR.Height),
               Hex(kColText), kTextLeft | kTextVCenter | kTextEllipsis);

    // Título e subtítulo usam a largura livre até a pílula de idioma.
    const float titleW = std::max(120.0f, langR.X - kMainX - 16.0f);
    const std::wstring title = UiText(kPageTitleKeys[g_page]);
    const std::wstring sub = UiText(kPageSubKeys[g_page]);
    DrawTextUi(g, title, *g_fonts.title,
               Gdiplus::RectF(kMainX, 20, titleW, 38.0f), Hex(kColText),
               kTextLeft | kTextVCenter | kTextEllipsis);
    DrawTextUi(g, sub, *g_fonts.caption,
               Gdiplus::RectF(kMainX, 58, titleW, 18.0f), Hex(kColMuted),
               kTextLeft | kTextVCenter | kTextEllipsis);
}

// ---------------------------------------------------------------- páginas

float DrawPreview(Gdiplus::Graphics& g, const Gdiplus::RectF& area) {
    const Gdiplus::GraphicsState previewState = g.Save();
    Gdiplus::GraphicsPath clip;
    AddRoundRectPath(clip, area, 14.0f);
    g.SetClip(&clip, Gdiplus::CombineModeIntersect);
    Gdiplus::SolidBrush bg(Hex(0x07080A));
    g.FillRectangle(&bg, area);

    const Gdiplus::PointF center(area.X + area.Width / 2.0f,
                                 area.Y + area.Height / 2.0f);
    if (!g_settings.imagePath.empty() && g_settings.type == kTypeImage) {
        EnsureImages();
    }
    DrawCrosshair(g, center, g_settings, 1.0f, 1.45f);
    g.Restore(previewState);

    StrokeRound(g, area, 14.0f, Hex(kColLine, 23), 1.0f);
    std::wstring state;
    if (!g_settings.enabled) state = UiText(L"desativada");
    else if (g_settings.hideWhenAiming) state = UiText(L"oculta ao mirar/atirar");
    if (!state.empty()) {
        DrawTextUi(g, state, *g_fonts.tiny,
                   Gdiplus::RectF(area.X + 4.0f, area.Y + area.Height - 22.0f,
                                  area.Width - 8.0f, 16.0f),
                   Hex(kColDim), kTextCenter | kTextVCenter);
    }
    return area.Y + area.Height;
}

int PageHeight(int page) {
    switch (page) {
        case kPageCrosshair: return 648;
        case kPageBanner: return 336;
        case kPageReset: return 150;
        case kPageAbout: return 186;
        default: return kViewH;
    }
}

void DrawMiraPage(Gdiplus::Graphics& g) {
    const float x0 = static_cast<float>(kMainX) + 20.0f;
    const float rightPad = static_cast<float>(kMainRight) - 20.0f;
    const float previewW = 150.0f;
    const float previewX = rightPad - previewW;

    // Card superior: mira + prévia
    const Gdiplus::RectF top(kMainX, 0.0f, kMainW, 200.0f);
    DrawCard(g, top);

    // Linha 1: ligar/desligar mira personalizada
    DrawToggle(g, ID_TOGGLE_ENABLED, x0, 12.0f, g_settings.enabled);
    const float row1X = x0 + 62.0f;
    const float row1W = previewX - row1X - 14.0f;
    DrawTextUi(g, UiText(L"Mira personalizada"), *g_fonts.h2,
               Gdiplus::RectF(row1X, 5.0f, row1W, 20.0f), Hex(kColText),
               kTextLeft | kTextVCenter | kTextEllipsis);
    DrawTextUi(g, UiText(g_settings.showOnlyWithFiveM
                             ? L"Mostra a mira somente dentro do FiveM."
                             : L"Mostra a mira também fora do FiveM."),
               *g_fonts.caption, Gdiplus::RectF(row1X, 24.0f, row1W, 18.0f),
               Hex(kColMuted), kTextLeft | kTextVCenter | kTextEllipsis);

    // Linha 2: tipo
    DrawTextUi(g, UiText(L"Tipo"), *g_fonts.caption,
               Gdiplus::RectF(x0, 56.0f, 40.0f, 38.0f), Hex(kColMuted),
               kTextLeft | kTextVCenter);
    const std::wstring typeLabels[3] = {UiText(L"Ponto"), UiText(L"Cruz"),
                                        UiText(L"Imagem")};
    float segW[3];
    const float segTextW[3] = {
        MeasureText(g, typeLabels[0], *g_fonts.captionStrong),
        MeasureText(g, typeLabels[1], *g_fonts.captionStrong),
        MeasureText(g, typeLabels[2], *g_fonts.captionStrong)};
    for (int i = 0; i < 3; ++i) segW[i] = std::max(56.0f, segTextW[i] + 36.0f);
    const float segX = x0 + 54.0f;
    const float segY = 54.0f;
    const float segWTotal = 8.0f + segW[0] + segW[1] + segW[2] + 8.0f;
    FillRound(g, Gdiplus::RectF(segX, segY, segWTotal, 38.0f), 14.0f,
              Hex(0x000000, 90));
    StrokeRound(g, Gdiplus::RectF(segX, segY, segWTotal, 38.0f), 14.0f,
                Hex(kColLine, 23), 1.0f);
    const int typeIds[3] = {ID_TYPE_DOT, ID_TYPE_CROSS, ID_TYPE_IMAGE};
    const int typeVals[3] = {kTypeDot, kTypeCross, kTypeImage};
    float bx = segX + 4.0f;
    for (int i = 0; i < 3; ++i) {
        const Gdiplus::RectF br(bx, segY + 4.0f, segW[i], 30.0f);
        AddHotspot(typeIds[i], br);
        const bool active = (g_settings.type == typeVals[i]);
        const bool hot = Hot(typeIds[i]);
        if (active) {
            FillRound(g, br, 10.0f, Hex(0x000000));
            StrokeRound(g, br, 10.0f, Hex(kColLine, 41), 1.0f);
        } else if (hot) {
            FillRound(g, br, 10.0f, Hex(0xFFFFFF, 18));
        }
        DrawTextUi(g, typeLabels[i], *g_fonts.captionStrong, br,
                   active ? Hex(0xFFFFFF) : Hex(hot ? kColText : kColMuted),
                   kTextCenter | kTextVCenter);
        bx += segW[i];
    }

    // Linha 3: cor da mira, campo hex e borda
    const std::wstring colorLabel = UiText(L"Cor da mira");
    const float colorLabelW =
        MeasureText(g, colorLabel, *g_fonts.caption);
    DrawTextUi(g, colorLabel, *g_fonts.caption,
               Gdiplus::RectF(x0, 104.0f, colorLabelW + 8.0f, 30.0f),
               Hex(kColMuted), kTextLeft | kTextVCenter);
    const float hexX = x0 + colorLabelW + 14.0f;
    const Gdiplus::RectF hexR(hexX, 102.0f, 76.0f, 30.0f);
    g_hexFieldRect = hexR;  // ajustado com origem ao registrar o hotspot
    AddHotspot(ID_HEX_FIELD, hexR);
    FillRound(g, hexR, 9.0f, Hex(kColCard2, 180));
    StrokeRound(g, hexR, 9.0f, Hot(ID_HEX_FIELD) ? Hex(kColLine, 70)
                                                 : Hex(kColLine, 23),
                1.0f);
    DrawTextUi(g, ColorHex6(g_settings.color), *g_fonts.value, hexR,
               Hex(0xE8EBF0), kTextCenter | kTextVCenter);
    // guardar retângulo em coordenadas de janela para abrir o edit
    g_hexFieldRect = ShiftRect(hexR);

    const std::wstring outlineLabel = UiText(L"Borda");
    const float outlineLabelW =
        MeasureText(g, outlineLabel, *g_fonts.caption);
    const float outlineX = hexR.X + hexR.Width + 18.0f;
    DrawTextUi(g, outlineLabel, *g_fonts.caption,
               Gdiplus::RectF(outlineX, 104.0f, outlineLabelW + 8.0f, 30.0f),
               Hex(kColMuted), kTextLeft | kTextVCenter);
    DrawToggle(g, ID_OUTLINE_TOGGLE, outlineX + outlineLabelW + 10.0f, 103.0f,
               g_settings.outline);

    // Linha 4: paleta + ações de imagem
    const Gdiplus::RectF sw1(x0, 138.0f, 44.0f, 44.0f);
    g_paletteAnchor[0] = ShiftRect(sw1);
    AddHotspot(ID_PALETTE_COLOR, sw1);
    FillRound(g, sw1, 12.0f, Hex(kColCard2, 180));
    StrokeRound(g, sw1, 12.0f, Hot(ID_PALETTE_COLOR) ? Hex(0xFFFFFF)
                                                     : Hex(kColLine, 41),
                1.0f);
    FillRound(g, Gdiplus::RectF(sw1.X + 9.0f, sw1.Y + 9.0f, 26.0f, 26.0f),
              6.0f, g_settings.color);
    DrawTextUi(g, UiText(L"Paleta"), *g_fonts.caption,
               Gdiplus::RectF(x0 + 56.0f, 138.0f, 70.0f, 44.0f), Hex(kColMuted),
               kTextLeft | kTextVCenter);

    if (g_settings.type == kTypeImage) {
        const std::wstring alter = UiText(L"Alterar imagem");
        const float aw = MeasureText(g, alter, *g_fonts.caption);
        const Gdiplus::RectF ar(x0 + 144.0f, 150.0f, aw + 4.0f, 20.0f);
        DrawLinkButton(g, ID_IMPORT_IMAGE, ar, alter);
        const std::wstring rem = UiText(L"Remover");
        const float rw = MeasureText(g, rem, *g_fonts.caption);
        const Gdiplus::RectF rr(ar.X + ar.Width + 14.0f, 150.0f, rw + 4.0f,
                                20.0f);
        DrawLinkButton(g, ID_REMOVE_IMAGE, rr, rem);
    }

    // Prévia
    DrawTextUi(g, UiText(L"Prévia"), *g_fonts.tiny,
               Gdiplus::RectF(previewX, 12.0f, previewW, 16.0f), Hex(kColMuted),
               kTextLeft | kTextVCenter);
    DrawPreview(g, Gdiplus::RectF(previewX, 34.0f, previewW, 118.0f));

    // Tamanho e posição
    DrawSectionTitle(g, UiText(L"Tamanho e posição"), 212.0f);
    const float cardY = 240.0f;
    const float cardW = (static_cast<float>(kMainW) - 14.0f) / 2.0f;
    const float cardH = 222.0f;
    const Gdiplus::RectF dimCard(kMainX, cardY, cardW, cardH);
    const Gdiplus::RectF appCard(kMainX + cardW + 14.0f, cardY, cardW, cardH);
    DrawCard(g, dimCard);
    DrawCard(g, appCard);

    DrawCaps(g, UiText(L"DIMENSÕES"), dimCard.X + 20.0f, dimCard.Y + 18.0f);
    const float innerX = dimCard.X + 20.0f;
    const float innerW = cardW - 40.0f;
    DrawSlider(g, F_SIZE, innerX, cardY + 42.0f, innerW);
    DrawSlider(g, F_WIDTH, innerX, cardY + 84.0f, innerW);
    DrawSlider(g, F_HEIGHT, innerX, cardY + 126.0f, innerW);
    DrawSlider(g, F_BORDER, innerX, cardY + 168.0f, innerW);

    DrawCaps(g, UiText(L"APARÊNCIA E POSIÇÃO"), appCard.X + 20.0f,
             appCard.Y + 18.0f);
    const float appX = appCard.X + 20.0f;
    DrawSlider(g, F_OPACITY, appX, cardY + 42.0f, innerW);
    DrawSlider(g, F_OFFSET_X, appX, cardY + 84.0f, innerW);
    DrawSlider(g, F_OFFSET_Y, appX, cardY + 126.0f, innerW);
    const std::wstring outlineColorLabel = UiText(L"Cor da borda");
    const float outlineColorW =
        MeasureText(g, outlineColorLabel, *g_fonts.caption);
    DrawTextUi(g, outlineColorLabel, *g_fonts.caption,
               Gdiplus::RectF(appX, cardY + 168.0f, outlineColorW + 8.0f,
                              44.0f),
               Hex(kColMuted), kTextLeft | kTextVCenter);
    const Gdiplus::RectF sw2(appX + outlineColorW + 14.0f, cardY + 168.0f,
                             44.0f, 44.0f);
    g_paletteAnchor[1] = ShiftRect(sw2);
    AddHotspot(ID_PALETTE_OUTLINE, sw2);
    FillRound(g, sw2, 12.0f, Hex(kColCard2, 180));
    StrokeRound(g, sw2, 12.0f, Hot(ID_PALETTE_OUTLINE) ? Hex(0xFFFFFF)
                                                       : Hex(kColLine, 41),
                1.0f);
    FillRound(g, Gdiplus::RectF(sw2.X + 9.0f, sw2.Y + 9.0f, 26.0f, 26.0f),
              6.0f, g_settings.outlineColor);
    DrawTextUi(g, UiText(L"Paleta"), *g_fonts.caption,
               Gdiplus::RectF(sw2.X + 56.0f, sw2.Y, 70.0f, 44.0f),
               Hex(kColMuted), kTextLeft | kTextVCenter);

    // Comportamento
    DrawSectionTitle(g, UiText(L"Comportamento"), 476.0f);
    const Gdiplus::RectF behCard(kMainX, 502.0f, kMainW, 130.0f);
    DrawCard(g, behCard);
    const float behTextX = x0 + 62.0f;
    const float behTextW = rightPad - behTextX;
    DrawToggle(g, ID_TOGGLE_HIDE_AIM, x0, 518.0f, g_settings.hideWhenAiming);
    DrawTextUi(g, UiText(L"Ocultar ao mirar/atirar"), *g_fonts.h2,
               Gdiplus::RectF(behTextX, 510.0f, behTextW, 20.0f), Hex(kColText),
               kTextLeft | kTextVCenter | kTextEllipsis);
    DrawTextUi(g, UiText(L"Some enquanto M1 (atirar) ou M2 (mirar) estiver pressionado."),
               *g_fonts.caption, Gdiplus::RectF(behTextX, 530.0f, behTextW, 18.0f),
               Hex(kColMuted), kTextLeft | kTextVCenter | kTextEllipsis);
    {
        Gdiplus::Pen divider(Hex(kColLine, 23), 1.0f);
        g.DrawLine(&divider, x0, 563.0f, rightPad, 563.0f);
    }
    DrawToggle(g, ID_TOGGLE_FIVEM_ONLY, x0, 578.0f,
               g_settings.showOnlyWithFiveM);
    DrawTextUi(g, UiText(L"Mostrar somente no FiveM"), *g_fonts.h2,
               Gdiplus::RectF(behTextX, 570.0f, behTextW, 20.0f), Hex(kColText),
               kTextLeft | kTextVCenter | kTextEllipsis);
    DrawTextUi(g, UiText(L"Quando desligado, a mira aparece também fora do FiveM."),
               *g_fonts.caption, Gdiplus::RectF(behTextX, 590.0f, behTextW, 18.0f),
               Hex(kColMuted), kTextLeft | kTextVCenter | kTextEllipsis);
}

void DrawBannerPage(Gdiplus::Graphics& g) {
    const float x0 = static_cast<float>(kMainX) + 20.0f;
    const float contentW = static_cast<float>(kMainW) - 40.0f;
    const Gdiplus::RectF c1(kMainX, 0.0f, kMainW, 156.0f);
    DrawCard(g, c1);
    DrawTextUi(g, UiText(L"Fundo do aplicativo"), *g_fonts.h2,
               Gdiplus::RectF(x0, 18.0f, contentW, 20.0f), Hex(kColText),
               kTextLeft | kTextVCenter | kTextEllipsis);
    DrawTextUi(g, UiText(L"Importe uma imagem de wallpaper para o fundo do aplicativo."),
               *g_fonts.caption, Gdiplus::RectF(x0, 40.0f, contentW, 18.0f),
               Hex(kColMuted), kTextLeft | kTextVCenter | kTextEllipsis);

    const std::wstring imp = UiText(L"Importar wallpaper");
    const std::wstring rem = UiText(L"Remover imagem");
    const float impW = ButtonWidth(g, imp);
    const float remW = ButtonWidth(g, rem);
    DrawButton(g, ID_IMPORT_WALLPAPER, Gdiplus::RectF(x0, 70.0f, impW, 36.0f),
               imp);
    DrawButton(g, ID_REMOVE_WALLPAPER,
               Gdiplus::RectF(x0 + impW + 12.0f, 70.0f, remW, 36.0f), rem);

    std::wstring current = UiText(L"Imagem atual: ");
    current += g_settings.wallpaperPath.empty()
                   ? UiText(L"nenhuma")
                   : FileNameOf(g_settings.wallpaperPath);
    DrawTextUi(g, current, *g_fonts.caption,
               Gdiplus::RectF(x0, 118.0f, contentW, 18.0f), Hex(kColMuted),
               kTextLeft | kTextVCenter | kTextEllipsis);

    DrawSectionTitle(g, UiText(L"Fundo"), 176.0f);
    const Gdiplus::RectF c2(kMainX, 204.0f, kMainW, 112.0f);
    DrawCard(g, c2);
    DrawSlider(g, F_DIM, x0, 222.0f, contentW);
    DrawSlider(g, F_BLUR, x0, 264.0f, contentW);
}

void DrawResetPage(Gdiplus::Graphics& g) {
    const float x0 = static_cast<float>(kMainX) + 20.0f;
    const float contentW = static_cast<float>(kMainW) - 40.0f;
    const Gdiplus::RectF c(kMainX, 0.0f, kMainW, 130.0f);
    DrawCard(g, c);
    DrawTextUi(g, UiText(L"Restaurar configurações"), *g_fonts.h2,
               Gdiplus::RectF(x0, 18.0f, contentW, 20.0f), Hex(kColText),
               kTextLeft | kTextVCenter | kTextEllipsis);
    DrawTextUi(g, UiText(L"Volta todas as opções da mira e do fundo para o padrão."),
               *g_fonts.caption, Gdiplus::RectF(x0, 40.0f, contentW, 18.0f),
               Hex(kColMuted), kTextLeft | kTextVCenter | kTextEllipsis);
    const std::wstring label = UiText(L"Restaurar padrões");
    const float w = ButtonWidth(g, label);
    DrawButton(g, ID_RESET_DEFAULTS, Gdiplus::RectF(x0, 74.0f, w, 36.0f),
               label);
}

void DrawAboutPage(Gdiplus::Graphics& g) {
    const float x0 = static_cast<float>(kMainX) + 20.0f;
    const float contentW = static_cast<float>(kMainW) - 40.0f;
    const Gdiplus::RectF c(kMainX, 0.0f, kMainW, 166.0f);
    DrawCard(g, c);
    DrawTextUi(g, L"Ntfd Crosshair", *g_fonts.h2,
               Gdiplus::RectF(x0, 18.0f, contentW, 22.0f), Hex(kColText),
               kTextLeft | kTextVCenter | kTextEllipsis);
    DrawTextUi(g, UiText(L"Overlay de mira fixa para FiveM em janela ou borderless."),
               *g_fonts.caption, Gdiplus::RectF(x0, 42.0f, contentW, 18.0f),
               Hex(kColMuted), kTextLeft | kTextVCenter | kTextEllipsis);

    const std::wstring version =
        std::wstring(UiText(L"Versão")) + L" v" + kAppVersion;
    const float vw = MeasureText(g, version, *g_fonts.captionStrong) + 28.0f;
    const Gdiplus::RectF vtag(x0, 72.0f, vw, 30.0f);
    FillRound(g, vtag, 10.0f, Hex(0x000000));
    StrokeRound(g, vtag, 10.0f, Hex(kColLine, 41), 1.0f);
    DrawTextUi(g, version, *g_fonts.captionStrong, vtag, Hex(0xFFFFFF),
               kTextCenter | kTextVCenter);

    const std::wstring repoLabel = UiText(L"Abrir repositório");
    const float bw = ButtonWidth(g, repoLabel);
    DrawButton(g, ID_OPEN_REPO, Gdiplus::RectF(x0, 114.0f, bw, 36.0f),
               repoLabel);
    const float urlX = x0 + bw + 14.0f;
    const float urlW = static_cast<float>(kMainRight) - 20.0f - urlX;
    AddHotspot(ID_OPEN_REPO, Gdiplus::RectF(urlX, 114.0f, urlW, 36.0f));
    DrawTextUi(g, kRepoUrl, *g_fonts.caption,
               Gdiplus::RectF(urlX, 114.0f, urlW, 36.0f),
               Hex(Hot(ID_OPEN_REPO) ? 0xFFFFFF : kColLink),
               kTextLeft | kTextVCenter | kTextEllipsis);
}

// ---------------------------------------------------------------- editores

void UpdateTargetColor(const Gdiplus::Color& color) {
    if (g_paletteTarget == 1)
        g_settings.outlineColor = color;
    else
        g_settings.color = color;
}

Gdiplus::Color TargetColor() {
    return g_paletteTarget == 1 ? g_settings.outlineColor : g_settings.color;
}

void ShowToastImpl(const std::wstring& text);

void SyncPickerFromTarget() {
    RgbToHsv(TargetColor(), g_pickH, g_pickS, g_pickV, g_pickA);
}

Gdiplus::Color PickerColor() {
    return HsvColor(g_pickH, g_pickS, g_pickV, g_pickA);
}

struct PaletteLayout {
    Gdiplus::RectF popup;
    Gdiplus::RectF wheel;
    Gdiplus::PointF center;
    float radius = 1.0f;
    Gdiplus::RectF hue;
    Gdiplus::RectF value;
    Gdiplus::RectF alpha;
    Gdiplus::RectF hex;
    Gdiplus::RectF copy;
};

PaletteLayout ComputePaletteLayout() {
    PaletteLayout L;
    const float width = 360.0f;
    const float height = 338.0f;
    const Gdiplus::RectF anchor = g_paletteAnchor[g_paletteTarget];
    const float minX = static_cast<float>(kMainX);
    const float maxX = static_cast<float>(kMainRight) - width;
    const float maxY = static_cast<float>(kWinH) - height - 10.0f;
    const auto clampX = [&](float v) { return ClampF(v, minX, maxX); };
    const auto clampY = [&](float v) { return ClampF(v, 10.0f, maxY); };

    float x = clampX(anchor.X);
    float y = clampY(anchor.Y + anchor.Height + 8.0f);
    if (anchor.X + anchor.Width + 8.0f + width <=
        static_cast<float>(kMainRight)) {
        x = anchor.X + anchor.Width + 8.0f;
        y = clampY(anchor.Y - 16.0f);
    } else if (anchor.Y + anchor.Height + 8.0f + height >
               static_cast<float>(kWinH - 10)) {
        if (anchor.Y - height - 8.0f >= 10.0f) {
            x = clampX(anchor.X);
            y = anchor.Y - height - 8.0f;
        } else {
            x = clampX(anchor.X);
            y = clampY(anchor.Y - height - 8.0f);
        }
    }
    L.popup = Gdiplus::RectF(x, y, width, height);
    const float wheelD = 188.0f;
    L.wheel = Gdiplus::RectF(x + (width - wheelD) / 2.0f, y + 14.0f, wheelD,
                             wheelD);
    L.center = Gdiplus::PointF(L.wheel.X + wheelD / 2.0f,
                               L.wheel.Y + wheelD / 2.0f);
    L.radius = wheelD / 2.0f;
    L.hue = Gdiplus::RectF(x + 16.0f, y + 214.0f, width - 32.0f, 12.0f);
    L.value = Gdiplus::RectF(x + 16.0f, y + 238.0f, width - 32.0f, 12.0f);
    L.alpha = Gdiplus::RectF(x + 16.0f, y + 262.0f, width - 32.0f, 12.0f);
    L.copy = Gdiplus::RectF(x + width - 16.0f - 32.0f, y + 292.0f, 32.0f,
                            32.0f);
    L.hex = Gdiplus::RectF(x + 16.0f, y + 292.0f,
                           width - 16.0f - 8.0f - 32.0f - 16.0f, 32.0f);
    return L;
}

void UpdatePickerFromMouse(float x, float y) {
    bool changed = false;
    if (g_pickerDrag == PickerDrag::Wheel) {
        const float dx = x - g_pickerWheelCx;
        const float dy = y - g_pickerWheelCy;
        float ang = atan2f(-dy, dx) * 180.0f / 3.14159265f;
        if (ang < 0.0f) ang += 360.0f;
        g_pickH = ang;
        g_pickS = ClampF(sqrtf(dx * dx + dy * dy) / g_pickerWheelR, 0.0f,
                         1.0f);
        changed = true;
    } else if (g_pickerDrag == PickerDrag::Hue) {
        const float t = ClampF((x - g_pickerHueRect.X) / g_pickerHueRect.Width,
                               0.0f, 1.0f);
        g_pickH = t * 360.0f;
        changed = true;
    } else if (g_pickerDrag == PickerDrag::Value) {
        const float t =
            ClampF((x - g_pickerValueRect.X) / g_pickerValueRect.Width, 0.0f,
                   1.0f);
        g_pickV = t;
        changed = true;
    } else if (g_pickerDrag == PickerDrag::Alpha) {
        const float t =
            ClampF((x - g_pickerAlphaRect.X) / g_pickerAlphaRect.Width, 0.0f,
                   1.0f);
        g_pickA = t;
        changed = true;
    }
    if (!changed) return;
    UpdateTargetColor(PickerColor());
    ApplySettings(false);
}

bool CopyTextToClipboard(const std::wstring& text) {
    if (!OpenClipboard(g_main)) return false;
    EmptyClipboard();
    const size_t bytes = (text.size() + 1) * sizeof(wchar_t);
    HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (!mem) {
        CloseClipboard();
        return false;
    }
    void* dst = GlobalLock(mem);
    if (!dst) {
        GlobalFree(mem);
        CloseClipboard();
        return false;
    }
    memcpy(dst, text.c_str(), bytes);
    GlobalUnlock(mem);
    if (!SetClipboardData(CF_UNICODETEXT, mem)) {
        GlobalFree(mem);
        CloseClipboard();
        return false;
    }
    CloseClipboard();
    return true;
}

void CopyTargetColorHex() {
    if (CopyTextToClipboard(ColorHex8(TargetColor()))) {
        ShowToastImpl(UiText(L"Cor copiada"));
    } else {
        ShowToastImpl(UiText(L"Não foi possível copiar"));
    }
}

void EnsureWheelBitmap(int size) {
    if (g_wheelBitmap && g_wheelBitmapSize == size) return;
    auto bmp = std::make_unique<Gdiplus::Bitmap>(size, size,
                                                 PixelFormat32bppARGB);
    if (bmp->GetLastStatus() != Gdiplus::Ok) return;
    Gdiplus::Rect rect(0, 0, size, size);
    Gdiplus::BitmapData data{};
    if (bmp->LockBits(&rect, Gdiplus::ImageLockModeWrite,
                      PixelFormat32bppARGB, &data) != Gdiplus::Ok) {
        return;
    }
    const float half = size / 2.0f;
    for (int py = 0; py < size; ++py) {
        BYTE* row = static_cast<BYTE*>(data.Scan0) +
                    static_cast<ptrdiff_t>(py) * data.Stride;
        for (int px = 0; px < size; ++px) {
            BYTE* p = row + px * 4;
            const float dx = (px + 0.5f - half) / half;
            const float dy = (py + 0.5f - half) / half;
            const float dist = sqrtf(dx * dx + dy * dy);
            const float coverage =
                ClampF((1.0f - dist) * half + 0.5f, 0.0f, 1.0f);
            if (coverage <= 0.0f) {
                p[0] = p[1] = p[2] = p[3] = 0;
                continue;
            }
            float ang = atan2f(-dy, dx) * 180.0f / 3.14159265f;
            if (ang < 0.0f) ang += 360.0f;
            const float sat = ClampF(dist, 0.0f, 1.0f);
            const float hp = ang / 60.0f;
            const float xcol = sat * (1.0f - fabsf(fmodf(hp, 2.0f) - 1.0f));
            float r = 0.0f, g = 0.0f, b = 0.0f;
            switch (static_cast<int>(hp) % 6) {
                case 0: r = sat; g = xcol; break;
                case 1: r = xcol; g = sat; break;
                case 2: g = sat; b = xcol; break;
                case 3: g = xcol; b = sat; break;
                case 4: r = xcol; b = sat; break;
                default: r = sat; b = xcol; break;
            }
            const float m = 1.0f - sat;
            p[0] = static_cast<BYTE>(std::lround((b + m) * 255.0f));
            p[1] = static_cast<BYTE>(std::lround((g + m) * 255.0f));
            p[2] = static_cast<BYTE>(std::lround((r + m) * 255.0f));
            p[3] = static_cast<BYTE>(std::lround(coverage * 255.0f));
        }
    }
    bmp->UnlockBits(&data);
    g_wheelBitmap = std::move(bmp);
    g_wheelBitmapSize = size;
}

void EnsureEditResources() {
    if (!g_editBrush) g_editBrush = CreateSolidBrush(RGB(12, 13, 16));
    if (!g_editFont) {
        const int dpi = GetDpiForWindow(g_main);
        g_editFont = CreateFontW(-MulDiv(12, dpi, 96), 0, 0, 0, FW_NORMAL, FALSE,
                                 FALSE, FALSE, DEFAULT_CHARSET,
                                 OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                 CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE,
                                 L"Segoe UI");
    }
}

void CommitEdit(bool apply);
LRESULT CALLBACK ValueEditProc(HWND hwnd, UINT message, WPARAM wParam,
                               LPARAM lParam) {
    switch (message) {
        case WM_KEYDOWN:
            if (wParam == VK_RETURN) {
                CommitEdit(true);
                return 0;
            }
            if (wParam == VK_ESCAPE) {
                CommitEdit(false);
                return 0;
            }
            break;
        case WM_KILLFOCUS:
            CommitEdit(true);
            return 0;
        case WM_GETDLGCODE:
            return DLGC_WANTALLKEYS;
        case WM_CHAR:
            if (wParam == VK_RETURN || wParam == VK_ESCAPE) return 0;
            break;
        default:
            break;
    }
    return CallWindowProcW(g_oldEditProc, hwnd, message, wParam, lParam);
}

void BeginEdit(const Gdiplus::RectF& logical, const std::wstring& text,
               EditMode mode, int field = -1) {
    if (g_edit) CommitEdit(true);
    EnsureEditResources();
    const int x = static_cast<int>(std::lround(logical.X * g_scale)) + 3;
    const int y = static_cast<int>(std::lround(logical.Y * g_scale)) + 3;
    const int w = static_cast<int>(std::lround(logical.Width * g_scale)) - 6;
    const int h = static_cast<int>(std::lround(logical.Height * g_scale)) - 6;
    if (w <= 0 || h <= 0) return;

    g_editMode = mode;
    g_editField = field;
    g_edit = CreateWindowExW(
        0, L"EDIT", text.c_str(),
        WS_CHILD | WS_VISIBLE | ES_CENTER | ES_AUTOHSCROLL, x, y, w, h, g_main,
        nullptr, g_hInst, nullptr);
    if (!g_edit) {
        g_editMode = EditMode::None;
        return;
    }
    SendMessageW(g_edit, WM_SETFONT, reinterpret_cast<WPARAM>(g_editFont),
                 TRUE);
    SendMessageW(g_edit, EM_LIMITTEXT, 16, 0);
    g_oldEditProc = reinterpret_cast<WNDPROC>(
        SetWindowLongPtrW(g_edit, GWLP_WNDPROC,
                          reinterpret_cast<LONG_PTR>(ValueEditProc)));
    SetFocus(g_edit);
    SendMessageW(g_edit, EM_SETSEL, 0, -1);
}

void CommitEdit(bool apply) {
    if (!g_edit || g_committingEdit) return;
    g_committingEdit = true;

    wchar_t buffer[96] = {};
    GetWindowTextW(g_edit, buffer, 96);
    std::wstring text = buffer;

    if (apply && g_editMode != EditMode::None) {
        if (g_editMode == EditMode::Field && g_editField >= 0) {
            for (wchar_t& ch : text) {
                if (ch == L',') ch = L'.';
            }
            wchar_t* end = nullptr;
            const double parsed = wcstod(text.c_str(), &end);
            if (end != text.c_str()) {
                SetFieldValue(static_cast<Field>(g_editField),
                              static_cast<float>(parsed));
                ApplySettings(true);
            }
        } else if (g_editMode == EditMode::MainColor ||
                   g_editMode == EditMode::PaletteColor) {
            Gdiplus::Color parsed;
            int digits = 0;
            if (ParseHexColor(text, parsed, &digits)) {
                if (digits == 6) {
                    const Gdiplus::Color prev =
                        (g_editMode == EditMode::MainColor)
                            ? g_settings.color
                            : TargetColor();
                    parsed = Gdiplus::Color(prev.GetA(), parsed.GetR(),
                                            parsed.GetG(), parsed.GetB());
                }
                if (g_editMode == EditMode::MainColor) {
                    g_settings.color = parsed;
                } else {
                    UpdateTargetColor(parsed);
                    SyncPickerFromTarget();
                }
                ApplySettings(true);
            }
        }
    }

    HWND edit = g_edit;
    g_edit = nullptr;
    g_editMode = EditMode::None;
    g_editField = -1;
    DestroyWindow(edit);
    g_committingEdit = false;
    SetFocus(g_main);
    InvalidateRect(g_main, nullptr, FALSE);
}

void BeginFieldEdit(Field field) {
    const Gdiplus::RectF r = g_valueRects[field];
    if (r.Width <= 0.0f) return;
    BeginEdit(r, FieldRaw(field), EditMode::Field, static_cast<int>(field));
}

void BeginMainColorEdit() {
    BeginEdit(g_hexFieldRect, ColorHex6(g_settings.color),
              EditMode::MainColor);
}

void BeginPaletteHexEdit() {
    BeginEdit(g_paletteHexRect, ColorHex8(TargetColor()),
              EditMode::PaletteColor);
}

// ---------------------------------------------------------------- perfis

struct ProfilesMenuMetrics {
    Gdiplus::RectF menu;
    Gdiplus::RectF edit;
    Gdiplus::RectF create;
    std::vector<std::wstring> profiles;
};

ProfilesMenuMetrics ComputeProfilesMenu() {
    ProfilesMenuMetrics m;
    m.profiles = ListProfiles();
    const float width = 226.0f;
    const float x = std::max(10.0f, std::min(g_profilesPillRect.X +
                                                 g_profilesPillRect.Width - width,
                                             static_cast<float>(kWinW) - width - 10.0f));
    const float y = 66.0f;
    const float rowsTop = y + 6.0f;
    const float n = static_cast<float>(m.profiles.size());
    const float dividerY = rowsTop + n * 34.0f + 4.0f;
    m.edit = Gdiplus::RectF(x + 12.0f, dividerY + 26.0f, width - 24.0f, 32.0f);
    m.create = Gdiplus::RectF(x + 12.0f, m.edit.Y + 40.0f, width - 24.0f, 32.0f);
    const float height = m.create.Y + m.create.Height + 8.0f - y;
    m.menu = Gdiplus::RectF(x, y, width, height);
    return m;
}

LRESULT CALLBACK ProfileEditProc(HWND hwnd, UINT message, WPARAM wParam,
                                 LPARAM lParam);

void EnsureProfileEdit() {
    if (g_profileEdit) return;
    const ProfilesMenuMetrics m = ComputeProfilesMenu();
    EnsureEditResources();
    const Gdiplus::RectF r = m.edit;
    const int x = static_cast<int>(std::lround(r.X * g_scale)) + 2;
    const int y = static_cast<int>(std::lround(r.Y * g_scale)) + 2;
    const int w = static_cast<int>(std::lround(r.Width * g_scale)) - 4;
    const int h = static_cast<int>(std::lround(r.Height * g_scale)) - 4;
    g_profileEdit = CreateWindowExW(0, L"EDIT", L"",
                                    WS_CHILD | WS_VISIBLE | ES_LEFT |
                                        ES_AUTOHSCROLL,
                                    x, y, w, h, g_main, nullptr, g_hInst,
                                    nullptr);
    if (!g_profileEdit) return;
    SendMessageW(g_profileEdit, WM_SETFONT,
                 reinterpret_cast<WPARAM>(g_editFont), TRUE);
    SendMessageW(g_profileEdit, EM_LIMITTEXT, 40, 0);
    SendMessageW(g_profileEdit, EM_SETCUEBANNER, TRUE,
                 reinterpret_cast<LPARAM>(UiText(L"Nome do perfil")));
    g_oldProfileProc = reinterpret_cast<WNDPROC>(
        SetWindowLongPtrW(g_profileEdit, GWLP_WNDPROC,
                          reinterpret_cast<LONG_PTR>(ProfileEditProc)));
}

LRESULT CALLBACK ProfileEditProc(HWND hwnd, UINT message, WPARAM wParam,
                                 LPARAM lParam) {
    if (message == WM_KEYDOWN) {
        if (wParam == VK_RETURN) {
            PostMessageW(g_main, kMsgProfileCreate, 0, 0);
            return 0;
        }
        if (wParam == VK_ESCAPE) {
            PostMessageW(g_main, kMsgProfileEsc, 0, 0);
            return 0;
        }
    }
    return CallWindowProcW(g_oldProfileProc, hwnd, message, wParam, lParam);
}

void CloseProfilesMenu() {
    g_profilesMenuOpen = false;
    if (g_profileEdit) {
        DestroyWindow(g_profileEdit);
        g_profileEdit = nullptr;
        g_oldProfileProc = nullptr;
    }
}

void OpenProfilesMenu() {
    g_langMenuOpen = false;
    g_paletteOpen = false;
    g_profilesMenuOpen = true;
    EnsureProfileEdit();
}

void CloseAllPopovers() {
    g_langMenuOpen = false;
    g_paletteOpen = false;
    CloseProfilesMenu();
}

void ShowToastImpl(const std::wstring& text) {
    g_toast = text;
    g_toastUntil = GetTickCount64() + 1700;
    InvalidateRect(g_main, nullptr, FALSE);
}

void CreateProfileFromEdit() {
    if (!g_profilesMenuOpen) return;
    std::wstring name;
    if (g_profileEdit) {
        wchar_t buf[128] = {};
        GetWindowTextW(g_profileEdit, buf, 128);
        name = buf;
    }
    size_t a = name.find_first_not_of(L" \t");
    size_t b = name.find_last_not_of(L" \t");
    name = (a == std::wstring::npos) ? L"" : name.substr(a, b - a + 1);

    const std::vector<std::wstring> profiles = ListProfiles();
    if (profiles.size() >= 8) {
        ShowToastImpl(UiText(L"Limite de 8 perfis"));
        return;
    }
    if (name.empty()) {
        name = std::wstring(UiText(L"Perfil ")) +
               std::to_wstring(profiles.size() + 1);
    }
    for (wchar_t& ch : name) {
        if (ch == L'<' || ch == L'>' || ch == L':' || ch == L'"' ||
            ch == L'/' || ch == L'\\' || ch == L'|' || ch == L'?' ||
            ch == L'*' || ch < 32)
            ch = L'_';
    }
    if (name.size() > 40) name.resize(40);

    g_currentProfile = name;
    CloseProfilesMenu();
    ResetAllSettings();
    ShowToastImpl(std::wstring(UiText(L"Perfil criado: ")) + name);
    InvalidateRect(g_main, nullptr, FALSE);
}

void LoadProfileByName(const std::wstring& name) {
    Settings loaded;
    if (!LoadProfile(name, loaded)) return;
    loaded.language = g_settings.language;
    g_settings = loaded;
    g_currentProfile = name;
    CloseProfilesMenu();
    ApplySettings(true);
    ShowToastImpl(name + UiText(L" carregado"));
    InvalidateRect(g_main, nullptr, FALSE);
}

// ---------------------------------------------------------------- popovers

void DrawPopups(Gdiplus::Graphics& g) {
    g_originX = 0.0f;
    g_originY = 0.0f;
    g_clipTop = -100000;
    g_clipBottom = 100000;

    if (g_langMenuOpen) {
        const float width = 210.0f;
        const float x = std::max(10.0f, std::min(g_langPillRect.X +
                                                     g_langPillRect.Width - width,
                                                 static_cast<float>(kWinW) - width - 10.0f));
        const float y = 66.0f;
        const float rowH = 34.0f;
        const float height = 12.0f + kLangCount * rowH;
        g_langMenuRect = Gdiplus::RectF(x, y, width, height);
        FillRound(g, g_langMenuRect, 14.0f, Hex(kColPop, 248));
        StrokeRound(g, g_langMenuRect, 14.0f, Hex(kColLine, 41), 1.0f);
        for (int i = 0; i < kLangCount; ++i) {
            const Gdiplus::RectF row(x + 6.0f, y + 6.0f + i * rowH, width - 12.0f,
                                     rowH);
            const int id = ID_LANG_OPTION_FIRST + i;
            AddHotspot(id, row);
            const bool active = (i == GetLangIndex());
            const bool hot = Hot(id);
            if (active || hot) FillRound(g, row, 9.0f, Hex(0x000000));
            DrawFlagSafe(g, kLangs[i].flag,
                         Gdiplus::RectF(row.X + 12.0f, row.Y + 10.0f, 20.0f,
                                        14.0f));
            DrawTextUi(g, kLangs[i].label, *g_fonts.caption,
                       Gdiplus::RectF(row.X + 42.0f, row.Y, row.Width - 48.0f,
                                      row.Height),
                       Hex(active || hot ? 0xFFFFFF : kColMuted),
                       kTextLeft | kTextVCenter);
        }
    }

    if (g_profilesMenuOpen) {
        const ProfilesMenuMetrics m = ComputeProfilesMenu();
        g_profilesMenuRect = m.menu;
        FillRound(g, m.menu, 14.0f, Hex(kColPop, 248));
        StrokeRound(g, m.menu, 14.0f, Hex(kColLine, 41), 1.0f);
        for (size_t i = 0; i < m.profiles.size() && i < 8; ++i) {
            const Gdiplus::RectF row(m.menu.X + 6.0f,
                                     m.menu.Y + 6.0f + i * 34.0f,
                                     m.menu.Width - 12.0f, 34.0f);
            const int id = ID_PROFILE_OPTION_FIRST + static_cast<int>(i);
            AddHotspot(id, row);
            const int delId = ID_PROFILE_DELETE_FIRST + static_cast<int>(i);
            const Gdiplus::RectF delRect(row.X + row.Width - 30.0f,
                                         row.Y + 7.0f, 22.0f, 20.0f);
            AddHotspot(delId, delRect);
            const bool active = (m.profiles[i] == g_currentProfile);
            const bool hot = Hot(id);
            if (active || hot) FillRound(g, row, 9.0f, Hex(0x000000));
            DrawTextUi(g, m.profiles[i], *g_fonts.caption,
                       Gdiplus::RectF(row.X + 12.0f, row.Y, row.Width - 48.0f,
                                      row.Height),
                       Hex(active || hot ? 0xFFFFFF : kColMuted),
                       kTextLeft | kTextVCenter | kTextEllipsis);
            const bool delHot = Hot(delId);
            if (delHot) FillRound(g, delRect, 6.0f, Hex(0xE5484D));
            DrawIcon(g, 7,
                     Gdiplus::RectF(delRect.X + 5.0f, delRect.Y + 4.0f, 12.0f,
                                    12.0f),
                     Hex(delHot ? 0xFFFFFF : kColDim));
        }
        const float dividerY =
            m.menu.Y + 6.0f + static_cast<float>(m.profiles.size()) * 34.0f + 4.0f;
        Gdiplus::Pen div(Hex(kColLine, 23), 1.0f);
        g.DrawLine(&div, m.menu.X + 10.0f, dividerY,
                   m.menu.X + m.menu.Width - 10.0f, dividerY);
        DrawTextUi(g, UiText(L"Nome do perfil"), *g_fonts.tiny,
                   Gdiplus::RectF(m.edit.X, dividerY + 8.0f, m.edit.Width, 14.0f),
                   Hex(kColMuted), kTextLeft | kTextVCenter | kTextEllipsis);
        FillRound(g, m.edit, 9.0f, Hex(kColCard2, 200));
        StrokeRound(g, m.edit, 9.0f, Hex(kColLine, 41), 1.0f);
        AddHotspot(ID_PROFILE_CREATE, m.create);
        FillRound(g, m.create, 9.0f, Hex(Hot(ID_PROFILE_CREATE) ? 0xDCDCDC : 0xFFFFFF));
        DrawTextUi(g, UiText(L"+ Criar perfil"), *g_fonts.captionStrong,
                   m.create, Hex(0x000000), kTextCenter | kTextVCenter);
    }

    if (g_paletteOpen) {
        const PaletteLayout L = ComputePaletteLayout();
        g_palettePopupRect = L.popup;
        g_pickerWheelCx = L.center.X;
        g_pickerWheelCy = L.center.Y;
        g_pickerWheelR = L.radius;
        g_pickerHueRect = L.hue;
        g_pickerValueRect = L.value;
        g_pickerAlphaRect = L.alpha;
        g_paletteHexRect = L.hex;
        g_pickerCopyRect = L.copy;

        FillRound(g, L.popup, 16.0f, Hex(kColPop, 249));
        StrokeRound(g, L.popup, 16.0f, Hex(kColLine, 41), 1.0f);

        // Roda de cores (matiz pelo angulo, saturacao pelo raio; sempre no
        // brilho maximo; o brilho e a opacidade ficam nos sliders abaixo).
        const float wx = L.wheel.X;
        const float wy = L.wheel.Y;
        const float wd = L.wheel.Width;
        const int wheelPx = std::max(
            96, std::min(512, static_cast<int>(std::lround(wd * g_scale))));
        EnsureWheelBitmap(wheelPx);
        if (g_wheelBitmap) {
            g.SetInterpolationMode(
                Gdiplus::InterpolationModeHighQualityBicubic);
            g.DrawImage(g_wheelBitmap.get(), wx, wy, wd, wd);
        }
        {
            Gdiplus::Pen ring(Hex(0xFFFFFF, 26), 1.0f);
            g.DrawEllipse(&ring, wx, wy, wd, wd);
        }
        {
            const float rad = g_pickH * 3.14159265f / 180.0f;
            const float kx = L.center.X + cosf(rad) * g_pickS * L.radius;
            const float ky = L.center.Y - sinf(rad) * g_pickS * L.radius;
            Gdiplus::SolidBrush knobFill(Hex(0xFFFFFF));
            Gdiplus::Pen knobEdge(Gdiplus::Color(170, 0, 0, 0), 1.6f);
            g.FillEllipse(&knobFill, kx - 7.0f, ky - 7.0f, 14.0f, 14.0f);
            g.DrawEllipse(&knobEdge, kx - 7.0f, ky - 7.0f, 14.0f, 14.0f);
        }
        AddHotspot(ID_PICKER_WHEEL, L.wheel);

        auto drawThumb = [&](const Gdiplus::RectF& bar, float t) {
            const float tx = bar.X + bar.Width * ClampF(t, 0.0f, 1.0f);
            const float ty = bar.Y + bar.Height / 2.0f;
            Gdiplus::SolidBrush knobFill(Hex(0xFFFFFF));
            Gdiplus::Pen knobEdge(Gdiplus::Color(150, 0, 0, 0), 1.4f);
            g.FillEllipse(&knobFill, tx - 8.0f, ty - 8.0f, 16.0f, 16.0f);
            g.DrawEllipse(&knobEdge, tx - 8.0f, ty - 8.0f, 16.0f, 16.0f);
        };

        // Slider de matiz
        {
            Gdiplus::GraphicsPath bar;
            AddRoundRectPath(bar, L.hue, 6.0f);
            const Gdiplus::Color cols[7] = {
                HsvColor(0.0f, 1.0f, 1.0f), HsvColor(60.0f, 1.0f, 1.0f),
                HsvColor(120.0f, 1.0f, 1.0f), HsvColor(180.0f, 1.0f, 1.0f),
                HsvColor(240.0f, 1.0f, 1.0f), HsvColor(300.0f, 1.0f, 1.0f),
                HsvColor(360.0f, 1.0f, 1.0f)};
            Gdiplus::REAL pos[7] = {0.0f, 1.0f / 6.0f, 2.0f / 6.0f,
                                    3.0f / 6.0f, 4.0f / 6.0f, 5.0f / 6.0f,
                                    1.0f};
            Gdiplus::LinearGradientBrush grad(
                Gdiplus::PointF(L.hue.X, L.hue.Y),
                Gdiplus::PointF(L.hue.X + L.hue.Width, L.hue.Y),
                HsvColor(0.0f, 1.0f, 1.0f), HsvColor(60.0f, 1.0f, 1.0f));
            grad.SetInterpolationColors(cols, pos, 7);
            g.FillPath(&grad, &bar);
            drawThumb(L.hue, g_pickH / 360.0f);
            AddHotspot(ID_PICKER_HUE,
                       Gdiplus::RectF(L.hue.X - 6.0f, L.hue.Y - 8.0f,
                                      L.hue.Width + 12.0f, 28.0f));
        }

        // Slider de brilho (preto -> cor atual com brilho maximo)
        {
            Gdiplus::GraphicsPath bar;
            AddRoundRectPath(bar, L.value, 6.0f);
            Gdiplus::LinearGradientBrush grad(
                Gdiplus::PointF(L.value.X, L.value.Y),
                Gdiplus::PointF(L.value.X + L.value.Width, L.value.Y),
                Gdiplus::Color(255, 0, 0, 0),
                HsvColor(g_pickH, g_pickS, 1.0f));
            g.FillPath(&grad, &bar);
            drawThumb(L.value, g_pickV);
            AddHotspot(ID_PICKER_VALUE,
                       Gdiplus::RectF(L.value.X - 6.0f, L.value.Y - 8.0f,
                                      L.value.Width + 12.0f, 28.0f));
        }

        // Slider de opacidade (xadrez + transparente -> cor opaca)
        {
            Gdiplus::GraphicsPath bar;
            AddRoundRectPath(bar, L.alpha, 6.0f);
            const Gdiplus::GraphicsState alphaState = g.Save();
            g.SetClip(&bar, Gdiplus::CombineModeIntersect);
            const float sq = 8.0f;
            for (int row = 0; row * sq < L.alpha.Height + 1.0f; ++row) {
                for (int col = 0; col * sq < L.alpha.Width + 1.0f; ++col) {
                    const unsigned rgb =
                        ((row + col) % 2 == 0) ? 0x4A4A4A : 0x2E2E2E;
                    Gdiplus::SolidBrush cb(Hex(rgb));
                    const float cx =
                        L.alpha.X + static_cast<float>(col) * sq;
                    const float cy =
                        L.alpha.Y + static_cast<float>(row) * sq;
                    g.FillRectangle(
                        &cb, cx, cy,
                        std::min(sq, L.alpha.X + L.alpha.Width - cx),
                        std::min(sq, L.alpha.Y + L.alpha.Height - cy));
                }
            }
            const Gdiplus::Color opaque =
                HsvColor(g_pickH, g_pickS, g_pickV, 1.0f);
            const Gdiplus::Color clear(opaque.GetR(), opaque.GetG(),
                                       opaque.GetB(), 0);
            Gdiplus::LinearGradientBrush grad(
                Gdiplus::PointF(L.alpha.X, L.alpha.Y),
                Gdiplus::PointF(L.alpha.X + L.alpha.Width, L.alpha.Y), clear,
                opaque);
            g.FillRectangle(&grad, L.alpha);
            g.Restore(alphaState);
            drawThumb(L.alpha, g_pickA);
            AddHotspot(ID_PICKER_ALPHA,
                       Gdiplus::RectF(L.alpha.X - 6.0f, L.alpha.Y - 8.0f,
                                      L.alpha.Width + 12.0f, 28.0f));
        }

        // Campo hex (RRGGBBAA) + botao copiar
        AddHotspot(ID_PALETTE_HEX_FIELD, L.hex);
        FillRound(g, L.hex, 9.0f, Hex(kColCard2, 200));
        StrokeRound(g, L.hex, 9.0f,
                    Hot(ID_PALETTE_HEX_FIELD) ? Hex(kColLine, 70)
                                              : Hex(kColLine, 23),
                    1.0f);
        DrawTextUi(g, ColorHex8(PickerColor()), *g_fonts.value, L.hex,
                   Hex(0xE8EBF0), kTextCenter | kTextVCenter);

        AddHotspot(ID_PALETTE_COPY, L.copy);
        FillRound(g, L.copy, 9.0f,
                  Hot(ID_PALETTE_COPY) ? Hex(kColLine, 30)
                                       : Hex(kColCard2, 200));
        StrokeRound(g, L.copy, 9.0f,
                    Hot(ID_PALETTE_COPY) ? Hex(kColLine, 70)
                                         : Hex(kColLine, 23),
                    1.0f);
        {
            const Gdiplus::Color ic =
                Hot(ID_PALETTE_COPY) ? Hex(0xFFFFFF) : Hex(0xE8EBF0);
            Gdiplus::Pen pen(ic, 1.5f);
            pen.SetLineJoin(Gdiplus::LineJoinRound);
            Gdiplus::GraphicsPath back;
            AddRoundRectPath(back,
                             Gdiplus::RectF(L.copy.X + 8.0f, L.copy.Y + 7.0f,
                                            11.0f, 13.0f), 2.5f);
            Gdiplus::GraphicsPath front;
            AddRoundRectPath(front,
                             Gdiplus::RectF(L.copy.X + 13.0f, L.copy.Y + 12.0f,
                                            11.0f, 13.0f), 2.5f);
            g.DrawPath(&pen, &back);
            g.DrawPath(&pen, &front);
        }
    }
}

// ---------------------------------------------------------------- scrollbar

void DrawScrollbar(Gdiplus::Graphics& g) {
    if (g_scrollMax <= 0) return;
    const float trackX = kWinW - 18.0f;
    const float trackY = static_cast<float>(kPageTop);
    const float trackH = static_cast<float>(kViewH);
    const int contentH = PageHeight(g_page);
    const float thumbH =
        std::max(42.0f, trackH * static_cast<float>(kViewH) /
                            static_cast<float>(std::max(contentH, 1)));
    const float range = trackH - thumbH;
    const float thumbY =
        trackY + (g_scrollMax > 0
                      ? range * static_cast<float>(g_scrollY) /
                            static_cast<float>(g_scrollMax)
                      : 0.0f);
    g_scrollThumbRect = Gdiplus::RectF(trackX, thumbY, 4.0f, thumbH);
    FillRound(g, Gdiplus::RectF(trackX, trackY, 4.0f, trackH), 2.0f,
              Hex(0xFFFFFF, 18));
    FillRound(g, g_scrollThumbRect, 2.0f, Hex(0xFFFFFF, 72));
    AddHotspot(ID_SCROLLBAR,
               Gdiplus::RectF(trackX - 8.0f, trackY, 20.0f, trackH));
}

// ---------------------------------------------------------------- toast

void DrawToast(Gdiplus::Graphics& g) {
    if (g_toast.empty() || GetTickCount64() >= g_toastUntil) return;
    const float textW = MeasureText(g, g_toast, *g_fonts.captionStrong);
    const float width = textW + 32.0f;
    const Gdiplus::RectF box((kWinW - width) / 2.0f, kWinH - 54.0f, width,
                             36.0f);
    FillRound(g, box, 12.0f, Hex(0xFFFFFF));
    DrawTextUi(g, g_toast, *g_fonts.captionStrong, box, Hex(0x000000),
               kTextCenter | kTextVCenter);
}

// ---------------------------------------------------------------- fundo

void DrawBackground(Gdiplus::Graphics& g) {
    const Gdiplus::RectF full(0.0f, 0.0f, static_cast<float>(kWinW),
                              static_cast<float>(kWinH));
    Gdiplus::Image* wp = GetWallpaper();
    if (wp) {
        const float iw = static_cast<float>(wp->GetWidth());
        const float ih = static_cast<float>(wp->GetHeight());
        const float scale = std::max(kWinW / iw, kWinH / ih);
        const float dw = iw * scale;
        const float dh = ih * scale;
        const Gdiplus::RectF dst((kWinW - dw) / 2.0f, (kWinH - dh) / 2.0f, dw,
                                 dh);
        if (g_settings.blur > 0) {
            const float factor =
                std::max(0.12f, 1.0f - g_settings.blur * 0.035f);
            const int sw = std::max(1, static_cast<int>(iw * factor));
            const int sh = std::max(1, static_cast<int>(ih * factor));
            if (!g_blurBitmap || g_blurKeyPath != g_settings.wallpaperPath ||
                g_blurKey != g_settings.blur) {
                g_blurBitmap = std::make_unique<Gdiplus::Bitmap>(
                    sw, sh, PixelFormat32bppARGB);
                Gdiplus::Graphics gs(g_blurBitmap.get());
                gs.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
                gs.DrawImage(wp, 0, 0, sw, sh);
                g_blurKeyPath = g_settings.wallpaperPath;
                g_blurKey = g_settings.blur;
            }
            g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
            g.DrawImage(g_blurBitmap.get(), dst);
        } else {
            g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
            g.DrawImage(wp, dst);
        }
        Gdiplus::SolidBrush dim(Hex(0x08090B,
                                    static_cast<BYTE>(g_settings.dim * 255 / 100)));
        g.FillRectangle(&dim, full);
    } else {
        Gdiplus::SolidBrush base(Hex(0x0C0D10));
        g.FillRectangle(&base, full);
        Gdiplus::GraphicsPath glow;
        glow.AddEllipse(160.0f, -260.0f, 1000.0f, 760.0f);
        Gdiplus::PathGradientBrush pgb(&glow);
        pgb.SetCenterColor(Hex(0x2A2C31));
        Gdiplus::Color surround[1] = {Hex(0x0C0D10)};
        int count = 1;
        pgb.SetSurroundColors(surround, &count);
        g.FillPath(&pgb, &glow);
        Gdiplus::SolidBrush dim(Hex(0x08090B,
                                    static_cast<BYTE>(g_settings.dim * 255 / 100)));
        g.FillRectangle(&dim, full);
    }
}

// ---------------------------------------------------------------- paint

void PaintMain(HWND hwnd) {
    RECT client{};
    GetClientRect(hwnd, &client);
    const int width = client.right - client.left;
    const int height = client.bottom - client.top;
    if (width <= 0 || height <= 0) return;

    HDC screen = GetDC(hwnd);
    HDC mem = CreateCompatibleDC(screen);
    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = width;
    bmi.bmiHeader.biHeight = -height;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    HBITMAP dib = CreateDIBSection(screen, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!dib) {
        DeleteDC(mem);
        ReleaseDC(hwnd, screen);
        return;
    }
    HGDIOBJ oldBitmap = SelectObject(mem, dib);

    g_hotspots.clear();
    g_originX = 0.0f;
    g_originY = 0.0f;
    g_clipTop = -100000;
    g_clipBottom = 100000;
    for (auto& rect : g_trackRects) rect = Gdiplus::RectF();
    for (auto& rect : g_valueRects) rect = Gdiplus::RectF();

    g_scrollMax = std::max(0, PageHeight(g_page) - kViewH);
    g_scrollY = ClampI(g_scrollY, 0, g_scrollMax);

    {
        Gdiplus::Graphics g(mem);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.SetTextRenderingHint(Gdiplus::TextRenderingHintClearTypeGridFit);
        g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
        g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
        g.ScaleTransform(g_scale, g_scale);

        DrawBackground(g);
        DrawSidebar(g);
        DrawHeader(g);

        const int clipTop = kPageTop;
        const int clipBottom = kMainBottom;
        const Gdiplus::GraphicsState pageState = g.Save();
        g.TranslateTransform(0.0f, static_cast<float>(kPageTop - g_scrollY));
        g.SetClip(Gdiplus::RectF(0.0f, static_cast<float>(g_scrollY),
                                 static_cast<float>(kWinW),
                                 static_cast<float>(kViewH)));
        g_originX = 0.0f;
        g_originY = static_cast<float>(kPageTop - g_scrollY);
        g_clipTop = clipTop;
        g_clipBottom = clipBottom;
        switch (g_page) {
            case kPageCrosshair: DrawMiraPage(g); break;
            case kPageBanner: DrawBannerPage(g); break;
            case kPageReset: DrawResetPage(g); break;
            case kPageAbout: DrawAboutPage(g); break;
            default: break;
        }
        g_originX = 0.0f;
        g_originY = 0.0f;
        g_clipTop = -100000;
        g_clipBottom = 100000;
        g.Restore(pageState);

        DrawScrollbar(g);
        DrawPopups(g);
        DrawToast(g);
    }

    BitBlt(screen, 0, 0, width, height, mem, 0, 0, SRCCOPY);
    SelectObject(mem, oldBitmap);
    DeleteObject(dib);
    DeleteDC(mem);
    ReleaseDC(hwnd, screen);
}

// ---------------------------------------------------------------- imagens/arquivos

bool PickImageFile(std::wstring& outPath) {
    IFileOpenDialog* dialog = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_FileOpenDialog, nullptr,
                                  CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog));
    if (FAILED(hr) || !dialog) return false;
    DWORD options = 0;
    dialog->GetOptions(&options);
    dialog->SetOptions(options | FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST |
                       FOS_PATHMUSTEXIST);
    const std::wstring filterName = UiText(L"Imagens");
    const std::wstring allName = UiText(L"Todos os arquivos");
    const COMDLG_FILTERSPEC filters[] = {
        {filterName.c_str(), L"*.png;*.jpg;*.jpeg;*.bmp;*.gif"},
        {allName.c_str(), L"*.*"}};
    dialog->SetFileTypes(2, filters);
    dialog->SetTitle(UiText(L"Escolher imagem"));
    bool picked = false;
    if (SUCCEEDED(dialog->Show(g_main))) {
        IShellItem* item = nullptr;
        if (SUCCEEDED(dialog->GetResult(&item)) && item) {
            PWSTR raw = nullptr;
            if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &raw)) && raw) {
                outPath = raw;
                CoTaskMemFree(raw);
                picked = true;
            }
            item->Release();
        }
    }
    dialog->Release();
    return picked;
}

void ImportWallpaper() {
    std::wstring path;
    if (!PickImageFile(path)) return;
    const std::wstring previous = g_settings.wallpaperPath;
    g_settings.wallpaperPath = path;
    g_blurKeyPath.clear();
    g_blurKey = -1;
    g_blurBitmap.reset();
    ApplySettings(false);
    if (!GetWallpaper()) {
        g_settings.wallpaperPath = previous;
        ApplySettings(true);
        ShowToastImpl(UiText(L"Não foi possível abrir essa imagem."));
        return;
    }
    ApplySettings(true);
    ShowToastImpl(UiText(L"Wallpaper importado"));
}

void ImportCrosshairImage() {
    std::wstring path;
    if (!PickImageFile(path)) return;
    const std::wstring previous = g_settings.imagePath;
    g_settings.imagePath = path;
    ApplySettings(false);
    if (!GetCrosshairImage()) {
        g_settings.imagePath = previous;
        ApplySettings(true);
        ShowToastImpl(UiText(L"Não foi possível abrir essa imagem."));
        return;
    }
    g_settings.type = kTypeImage;
    ApplySettings(true);
    ShowToastImpl(UiText(L"Imagem da mira atualizada."));
}

// ---------------------------------------------------------------- ações

void Activate(int id) {
    if (id >= ID_NAV_FIRST && id < ID_NAV_FIRST + 4) {
        g_page = id - ID_NAV_FIRST;
        g_scrollY = 0;
        g_paletteOpen = false;
        g_langMenuOpen = false;
        CloseProfilesMenu();
        InvalidateRect(g_main, nullptr, FALSE);
        return;
    }
    if (id >= ID_LANG_OPTION_FIRST &&
        id < ID_LANG_OPTION_FIRST + static_cast<int>(kLangCount)) {
        const int idx = id - ID_LANG_OPTION_FIRST;
        g_settings.language = kLangs[idx].code;
        g_langMenuOpen = false;
        g_scrollY = 0;
        SaveSettings();
        ShowToastImpl(std::wstring(UiText(L"Idioma: ")) + kLangs[idx].label);
        InvalidateRect(g_main, nullptr, FALSE);
        return;
    }
    if (id >= ID_PROFILE_OPTION_FIRST &&
        id < ID_PROFILE_OPTION_FIRST + static_cast<int>(8)) {
        const std::vector<std::wstring> profiles = ListProfiles();
        const int idx = id - ID_PROFILE_OPTION_FIRST;
        if (idx >= 0 && idx < static_cast<int>(profiles.size())) {
            LoadProfileByName(profiles[idx]);
        }
        return;
    }
    if (id >= ID_PROFILE_DELETE_FIRST &&
        id < ID_PROFILE_DELETE_FIRST + static_cast<int>(8)) {
        const std::vector<std::wstring> profiles = ListProfiles();
        const int idx = id - ID_PROFILE_DELETE_FIRST;
        if (idx >= 0 && idx < static_cast<int>(profiles.size())) {
            const std::wstring name = profiles[idx];
            if (DeleteProfile(name)) {
                if (_wcsicmp(g_currentProfile.c_str(), name.c_str()) == 0) {
                    g_currentProfile.clear();
                }
                CloseProfilesMenu();
                ShowToastImpl(std::wstring(UiText(L"Perfil excluído: ")) +
                              name);
                InvalidateRect(g_main, nullptr, FALSE);
            }
        }
        return;
    }
    switch (id) {
        case ID_LANG_BUTTON:
            g_langMenuOpen = !g_langMenuOpen;
            g_paletteOpen = false;
            CloseProfilesMenu();
            InvalidateRect(g_main, nullptr, FALSE);
            break;
        case ID_PROFILES_BUTTON:
            if (g_profilesMenuOpen) CloseProfilesMenu();
            else OpenProfilesMenu();
            InvalidateRect(g_main, nullptr, FALSE);
            break;
        case ID_PROFILE_CREATE:
            CreateProfileFromEdit();
            break;
        case ID_MINIMIZE:
            ShowWindow(g_main, SW_MINIMIZE);
            break;
        case ID_CLOSE:
            PostMessageW(g_main, WM_CLOSE, 0, 0);
            break;
        case ID_TOGGLE_ENABLED:
            g_settings.enabled = !g_settings.enabled;
            ApplySettings(true);
            break;
        case ID_TYPE_DOT:
            g_paletteOpen = false;
            g_settings.type = kTypeDot;
            ApplySettings(true);
            break;
        case ID_TYPE_CROSS:
            g_paletteOpen = false;
            g_settings.type = kTypeCross;
            ApplySettings(true);
            break;
        case ID_TYPE_IMAGE:
            g_paletteOpen = false;
            if (g_settings.imagePath.empty() || !GetCrosshairImage()) {
                ImportCrosshairImage();
            } else {
                g_settings.type = kTypeImage;
                ApplySettings(true);
            }
            break;
        case ID_OUTLINE_TOGGLE:
            g_settings.outline = !g_settings.outline;
            ApplySettings(true);
            break;
        case ID_PALETTE_COLOR:
            if (g_paletteOpen && g_paletteTarget == 0) {
                g_paletteOpen = false;
            } else {
                g_paletteOpen = true;
                g_paletteTarget = 0;
                SyncPickerFromTarget();
            }
            InvalidateRect(g_main, nullptr, FALSE);
            break;
        case ID_PALETTE_OUTLINE:
            if (g_paletteOpen && g_paletteTarget == 1) {
                g_paletteOpen = false;
            } else {
                g_paletteOpen = true;
                g_paletteTarget = 1;
                SyncPickerFromTarget();
            }
            InvalidateRect(g_main, nullptr, FALSE);
            break;
        case ID_IMPORT_IMAGE:
            g_paletteOpen = false;
            ImportCrosshairImage();
            break;
        case ID_REMOVE_IMAGE:
            g_paletteOpen = false;
            g_settings.imagePath.clear();
            if (g_settings.type == kTypeImage) g_settings.type = kTypeCross;
            g_crosshairImage.reset();
            ApplySettings(true);
            ShowToastImpl(UiText(L"Imagem da mira removida."));
            break;
        case ID_TOGGLE_HIDE_AIM:
            g_settings.hideWhenAiming = !g_settings.hideWhenAiming;
            ApplySettings(true);
            break;
        case ID_TOGGLE_FIVEM_ONLY:
            g_settings.showOnlyWithFiveM = !g_settings.showOnlyWithFiveM;
            ApplySettings(true);
            break;
        case ID_IMPORT_WALLPAPER:
            ImportWallpaper();
            break;
        case ID_REMOVE_WALLPAPER:
            g_settings.wallpaperPath.clear();
            g_blurKeyPath.clear();
            g_blurKey = -1;
            g_blurBitmap.reset();
            ApplySettings(true);
            ShowToastImpl(UiText(L"Imagem removida"));
            break;
        case ID_RESET_DEFAULTS:
            g_paletteOpen = false;
            ResetAllSettings();
            g_scrollY = 0;
            ShowToastImpl(UiText(L"Padrões restaurados"));
            break;
        case ID_OPEN_REPO:
            OpenRepository();
            break;
        default:
            break;
    }
}

// ---------------------------------------------------------------- mouse

void SliderFromMouse(Field field, float x) {
    const Gdiplus::RectF& track = g_trackRects[field];
    if (track.Width <= 0.0f) return;
    const float t = ClampF((x - track.X) / track.Width, 0.0f, 1.0f);
    SetFieldValue(field, FieldMin(field) + (FieldMax(field) - FieldMin(field)) * t);
    ApplySettings(false);
}

void ScrollbarFromMouse(float y) {
    if (g_scrollMax <= 0 || g_scrollThumbRect.Height <= 0.0f) return;
    const float trackTop = static_cast<float>(kPageTop);
    const float trackH = static_cast<float>(kViewH);
    const float range = trackH - g_scrollThumbRect.Height;
    const float thumbY = ClampF(y - g_scrollbarGrab, trackTop,
                                trackTop + range);
    const float t = range > 0.0f ? (thumbY - trackTop) / range : 0.0f;
    g_scrollY = ClampI(static_cast<int>(std::lround(t * g_scrollMax)), 0,
                       g_scrollMax);
    InvalidateRect(g_main, nullptr, FALSE);
}

void OnMouseMove(HWND hwnd, int px, int py, WPARAM /*buttons*/) {
    if (!g_trackingLeave) {
        TRACKMOUSEEVENT track{};
        track.cbSize = sizeof(track);
        track.dwFlags = TME_LEAVE;
        track.hwndTrack = hwnd;
        TrackMouseEvent(&track);
        g_trackingLeave = true;
    }
    const float x = px / g_scale;
    const float y = py / g_scale;

    if (g_pickerDrag != PickerDrag::None) {
        const ULONGLONG now = NowMs();
        if (now - g_lastSliderUpdate < 8) return;
        g_lastSliderUpdate = now;
        UpdatePickerFromMouse(x, y);
        return;
    }
    if (g_dragField >= 0) {
        const ULONGLONG now = NowMs();
        if (now - g_lastSliderUpdate < 8) return;
        g_lastSliderUpdate = now;
        SliderFromMouse(static_cast<Field>(g_dragField), x);
        return;
    }
    if (g_scrollbarDrag) {
        ScrollbarFromMouse(y);
        return;
    }

    const int hit = HitTest(x, y);
    if (hit != g_hover) {
        g_hover = hit;
        InvalidateRect(hwnd, nullptr, FALSE);
    }
    SetCursor(LoadCursorW(nullptr, hit ? IDC_HAND : IDC_ARROW));
}

void OnMouseDown(HWND hwnd, int px, int py) {
    const float x = px / g_scale;
    const float y = py / g_scale;
    const int hit = HitTest(x, y);

    if (g_paletteOpen) {
        const bool inside = Contains(g_palettePopupRect, x, y) ||
                            hit == ID_PALETTE_COLOR || hit == ID_PALETTE_OUTLINE;
        if (!inside) {
            g_paletteOpen = false;
            InvalidateRect(hwnd, nullptr, FALSE);
            return;
        }
    }
    if (g_langMenuOpen) {
        if (!Contains(g_langMenuRect, x, y) && hit != ID_LANG_BUTTON) {
            g_langMenuOpen = false;
            InvalidateRect(hwnd, nullptr, FALSE);
            return;
        }
    }
    if (g_profilesMenuOpen) {
        if (!Contains(g_profilesMenuRect, x, y) && hit != ID_PROFILES_BUTTON) {
            CloseProfilesMenu();
            InvalidateRect(hwnd, nullptr, FALSE);
            return;
        }
    }

    auto startPicker = [&](PickerDrag drag) {
        g_pickerDrag = drag;
        if (g_edit) CommitEdit(true);
        SetCapture(hwnd);
        UpdatePickerFromMouse(x, y);
    };
    if (hit == ID_PICKER_WHEEL) {
        const float dx = x - g_pickerWheelCx;
        const float dy = y - g_pickerWheelCy;
        if (dx * dx + dy * dy <=
            (g_pickerWheelR + 2.0f) * (g_pickerWheelR + 2.0f)) {
            startPicker(PickerDrag::Wheel);
        }
        return;
    }
    if (hit == ID_PICKER_HUE) {
        startPicker(PickerDrag::Hue);
        return;
    }
    if (hit == ID_PICKER_VALUE) {
        startPicker(PickerDrag::Value);
        return;
    }
    if (hit == ID_PICKER_ALPHA) {
        startPicker(PickerDrag::Alpha);
        return;
    }
    if (hit == ID_PALETTE_COPY) {
        CopyTargetColorHex();
        InvalidateRect(hwnd, nullptr, FALSE);
        return;
    }
    if (hit == ID_HEX_FIELD) {
        BeginMainColorEdit();
        return;
    }
    if (hit == ID_PALETTE_HEX_FIELD) {
        BeginPaletteHexEdit();
        return;
    }
    if (hit >= ID_VALUE_FIRST &&
        hit < ID_VALUE_FIRST + static_cast<int>(F_COUNT)) {
        BeginFieldEdit(static_cast<Field>(hit - ID_VALUE_FIRST));
        return;
    }
    if (hit >= ID_SLIDER_FIRST &&
        hit < ID_SLIDER_FIRST + static_cast<int>(F_COUNT)) {
        g_dragField = hit - ID_SLIDER_FIRST;
        g_lastSliderUpdate = 0;
        SetCapture(hwnd);
        SliderFromMouse(static_cast<Field>(g_dragField), x);
        return;
    }
    if (hit == ID_SCROLLBAR) {
        g_scrollbarDrag = true;
        g_scrollbarGrab = y - g_scrollThumbRect.Y;
        if (g_scrollbarGrab < 0.0f || g_scrollbarGrab > g_scrollThumbRect.Height)
            g_scrollbarGrab = g_scrollThumbRect.Height / 2.0f;
        SetCapture(hwnd);
        ScrollbarFromMouse(y);
        return;
    }
    if (hit == 0 && g_langMenuOpen) g_langMenuOpen = false;
    if (hit == 0 && g_profilesMenuOpen) CloseProfilesMenu();
    if (hit == 0 && g_paletteOpen) g_paletteOpen = false;

    if (g_edit) CommitEdit(true);
    g_pressed = hit;
    InvalidateRect(hwnd, nullptr, FALSE);
}

void OnMouseUp(HWND hwnd, int px, int py) {
    if (g_pickerDrag != PickerDrag::None) {
        g_pickerDrag = PickerDrag::None;
        if (GetCapture() == hwnd) ReleaseCapture();
        SaveSettings();
        InvalidateRect(hwnd, nullptr, FALSE);
        return;
    }
    if (g_dragField >= 0) {
        const Field field = static_cast<Field>(g_dragField);
        g_dragField = -1;
        if (GetCapture() == hwnd) ReleaseCapture();
        SliderFromMouse(field, px / g_scale);
        SaveSettings();
        InvalidateRect(hwnd, nullptr, FALSE);
        return;
    }
    if (g_scrollbarDrag) {
        g_scrollbarDrag = false;
        if (GetCapture() == hwnd) ReleaseCapture();
        return;
    }
    const int hit = HitTest(px / g_scale, py / g_scale);
    if (g_pressed && hit == g_pressed) {
        const int activated = g_pressed;
        g_pressed = 0;
        Activate(activated);
    } else {
        g_pressed = 0;
    }
    InvalidateRect(hwnd, nullptr, FALSE);
}

// ---------------------------------------------------------------- janela

void CenterMainWindow(HWND hwnd) {
    RECT work{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    RECT rc{};
    GetWindowRect(hwnd, &rc);
    const int w = rc.right - rc.left;
    const int h = rc.bottom - rc.top;
    const int x = work.left + ((work.right - work.left) - w) / 2;
    const int y = work.top + ((work.bottom - work.top) - h) / 2;
    SetWindowPos(hwnd, nullptr, x, y, 0, 0,
                 SWP_NOZORDER | SWP_NOSIZE | SWP_NOACTIVATE);
}

void ApplyRoundedCorners(HWND hwnd) {
    enum {
        DWMWA_USE_IMMERSIVE_DARK_MODE_LOCAL = 20,
        DWMWA_WINDOW_CORNER_PREFERENCE_LOCAL = 33,
        DWMWA_BORDER_COLOR_LOCAL = 34,
    };
    const BOOL dark = TRUE;
    DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE_LOCAL, &dark,
                          sizeof(dark));
    // Sem borda branca: DWMWA_COLOR_NONE remove a linha do contorno da janela.
    const COLORREF border = 0xFFFFFFFE;  // DWMWA_COLOR_NONE
    DwmSetWindowAttribute(hwnd, DWMWA_BORDER_COLOR_LOCAL, &border,
                          sizeof(border));
    const DWORD build = [] {
        DWORD version = 0;
        HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
        if (ntdll) {
            auto rtlGetVersion =
                reinterpret_cast<LONG(WINAPI*)(PRTL_OSVERSIONINFOW)>(
                    GetProcAddress(ntdll, "RtlGetVersion"));
            RTL_OSVERSIONINFOW info{};
            info.dwOSVersionInfoSize = sizeof(info);
            if (rtlGetVersion && rtlGetVersion(&info) == 0)
                version = info.dwBuildNumber;
        }
        return version;
    }();
    if (build >= 22000) {
        const int preference = 2;  // DWMWCP_ROUND
        DwmSetWindowAttribute(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE_LOCAL,
                              &preference, sizeof(preference));
    }
}

void EnsureWindowSizeForDpi(HWND hwnd) {
    const UINT dpi = GetDpiForWindow(hwnd);
    g_scale = dpi / 96.0f;
    const int width = static_cast<int>(std::lround(kWinW * g_scale));
    const int height = static_cast<int>(std::lround(kWinH * g_scale));
    RECT rc{};
    GetWindowRect(hwnd, &rc);
    if (rc.right - rc.left != width || rc.bottom - rc.top != height) {
        SetWindowPos(hwnd, nullptr, 0, 0, width, height,
                     SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
}

LRESULT CALLBACK MainWindowProcedure(HWND hwnd, UINT message, WPARAM wParam,
                                     LPARAM lParam) {
    switch (message) {
        case WM_CREATE:
            g_scale = GetDpiForWindow(hwnd) / 96.0f;
            ApplyRoundedCorners(hwnd);
            SetTimer(hwnd, kTimerWorld, 500, nullptr);
            SetTimer(hwnd, kTimerMouse, 16, nullptr);
            return 0;
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            BeginPaint(hwnd, &ps);
            PaintMain(hwnd);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_NCHITTEST: {
            POINT p{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            ScreenToClient(hwnd, &p);
            const float x = p.x / g_scale;
            const float y = p.y / g_scale;
            if (y >= 0 && y < 88 && HitTest(x, y) == 0) return HTCAPTION;
            return HTCLIENT;
        }
        case WM_MOUSEMOVE:
            OnMouseMove(hwnd, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), wParam);
            return 0;
        case WM_MOUSELEAVE:
            g_trackingLeave = false;
            if (g_hover != 0) {
                g_hover = 0;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        case WM_LBUTTONDOWN:
            SetFocus(hwnd);
            OnMouseDown(hwnd, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
            return 0;
        case WM_LBUTTONUP:
            OnMouseUp(hwnd, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
            return 0;
        case WM_MOUSEWHEEL: {
            const int delta = GET_WHEEL_DELTA_WPARAM(wParam);
            if (g_scrollMax > 0) {
                g_scrollY = ClampI(g_scrollY - (delta / WHEEL_DELTA) * 54,
                                   0, g_scrollMax);
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }
        case WM_CAPTURECHANGED:
            if (g_pickerDrag != PickerDrag::None) {
                g_pickerDrag = PickerDrag::None;
                SaveSettings();
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            if (g_dragField >= 0) {
                g_dragField = -1;
                SaveSettings();
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            g_scrollbarDrag = false;
            return 0;
        case WM_CTLCOLOREDIT: {
            EnsureEditResources();
            HDC dc = reinterpret_cast<HDC>(wParam);
            SetTextColor(dc, RGB(242, 243, 245));
            SetBkColor(dc, RGB(12, 13, 16));
            return reinterpret_cast<LRESULT>(g_editBrush);
        }
        case kMsgProfileCreate:
            CreateProfileFromEdit();
            return 0;
        case kMsgProfileEsc:
            CloseProfilesMenu();
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        case WM_TIMER:
            if (wParam == kTimerMouse) {
                if (!g_animating) RefreshOverlayVisibility();
                return 0;
            }
            if (wParam == kTimerWorld) {
                if (!g_animating) {
                    const bool running = IsFiveMRunning();
                    if (running != g_fiveMRunning) {
                        g_fiveMRunning = running;
                        InvalidateRect(hwnd, nullptr, FALSE);
                    }
                    RefreshOverlayVisibility();
                    if (!g_toast.empty() && GetTickCount64() >= g_toastUntil) {
                        g_toast.clear();
                        InvalidateRect(hwnd, nullptr, FALSE);
                    }
                }
            }
            return 0;
        case WM_DISPLAYCHANGE:
            // Troca de resolucao/modo (fullscreen exclusivo): recentraliza a
            // mira imediatamente; o overlay tambem faz a checagem periodica.
            UpdateOverlayNow();
            return 0;
        case WM_DPICHANGED: {
            if (g_edit) CommitEdit(true);
            g_scale = HIWORD(wParam) / 96.0f;
            const RECT* suggested = reinterpret_cast<const RECT*>(lParam);
            SetWindowPos(hwnd, nullptr, suggested->left, suggested->top,
                         suggested->right - suggested->left,
                         suggested->bottom - suggested->top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
            if (g_editFont) {
                DeleteObject(g_editFont);
                g_editFont = nullptr;
            }
            if (g_editBrush) {
                DeleteObject(g_editBrush);
                g_editBrush = nullptr;
            }
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_CLOSE:
            if (g_edit) CommitEdit(false);
            SaveSettings();
            DestroyWindow(hwnd);
            return 0;
        case WM_DESTROY:
            KillTimer(hwnd, kTimerWorld);
            KillTimer(hwnd, kTimerMouse);
            if (g_edit) {
                DestroyWindow(g_edit);
                g_edit = nullptr;
            }
            CloseProfilesMenu();
            if (g_editFont) {
                DeleteObject(g_editFont);
                g_editFont = nullptr;
            }
            if (g_editBrush) {
                DeleteObject(g_editBrush);
                g_editBrush = nullptr;
            }
            DestroyOverlayWindow();
            PostQuitMessage(0);
            return 0;
        default:
            return DefWindowProcW(hwnd, message, wParam, lParam);
    }
}

}  // namespace

void ShowToast(const std::wstring& text) { ShowToastImpl(text); }

void CreateMainWindow() {
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = MainWindowProcedure;
    wc.hInstance = g_hInst;
    wc.hIcon = LoadIconW(g_hInst, MAKEINTRESOURCEW(1));
    wc.hIconSm = LoadIconW(g_hInst, MAKEINTRESOURCEW(1));
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = kMainClass;
    RegisterClassExW(&wc);

    const UINT dpi = GetDpiForSystem();
    g_scale = dpi / 96.0f;
    const int width = static_cast<int>(std::lround(kWinW * g_scale));
    const int height = static_cast<int>(std::lround(kWinH * g_scale));
    g_main = CreateWindowExW(WS_EX_APPWINDOW, kMainClass, kAppName, WS_POPUP, 0,
                             0, width, height, nullptr, nullptr, g_hInst,
                             nullptr);
    if (!g_main) return;
    EnsureWindowSizeForDpi(g_main);
    CenterMainWindow(g_main);
}
