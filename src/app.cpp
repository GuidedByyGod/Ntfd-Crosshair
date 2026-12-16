// Ntfd Crosshair — implementação de utilidades, desenho base, configuração,
// perfis e detecção do FiveM.

#include "app.h"

#include <shlobj.h>
#include <shlwapi.h>
#include <tlhelp32.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "shlwapi.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")

namespace {

std::wstring g_wallpaperLoadedPath;
std::wstring g_crosshairLoadedPath;



std::wstring FormatFloat(float value) {
    wchar_t buffer[32] = {};
    swprintf_s(buffer, L"%.2f", value);
    return buffer;
}

std::wstring ColorToHex(const Gdiplus::Color& color) {
    wchar_t buffer[16] = {};
    swprintf_s(buffer, L"#%02X%02X%02X", color.GetR(), color.GetG(), color.GetB());
    return buffer;
}

Gdiplus::Color ParseColor(const std::wstring& text,
                          const Gdiplus::Color& fallback) {
    if (text.size() < 7 || text[0] != L'#') return fallback;
    const wchar_t* p = text.c_str() + 1;
    wchar_t* end = nullptr;
    const unsigned long value = wcstoul(p, &end, 16);
    if (end == p) return fallback;
    return Gdiplus::Color(255, static_cast<BYTE>((value >> 16) & 0xFF),
                          static_cast<BYTE>((value >> 8) & 0xFF),
                          static_cast<BYTE>(value & 0xFF));
}

float ReadFloat(const wchar_t* section, const wchar_t* key, float fallback,
                const std::wstring& file) {
    wchar_t buffer[64] = {};
    GetPrivateProfileStringW(section, key, L"", buffer, 64, file.c_str());
    if (!buffer[0]) return fallback;
    wchar_t* end = nullptr;
    const float value = wcstof(buffer, &end);
    return end == buffer ? fallback : value;
}

std::wstring ReadString(const wchar_t* section, const wchar_t* key,
                        const std::wstring& fallback,
                        const std::wstring& file) {
    wchar_t buffer[1024] = {};
    GetPrivateProfileStringW(section, key, fallback.c_str(), buffer, 1024,
                             file.c_str());
    return buffer;
}

void WriteSettingsTo(const std::wstring& file, const Settings& s) {
    const wchar_t* f = file.c_str();

    WritePrivateProfileStringW(L"General", L"ShowOnlyWithFiveM",
                               s.showOnlyWithFiveM ? L"1" : L"0", f);
    WritePrivateProfileStringW(L"General", L"IntroAnimation",
                               s.introAnimation ? L"1" : L"0", f);
    WritePrivateProfileStringW(L"General", L"HideWhenAiming",
                               s.hideWhenAiming ? L"1" : L"0", f);

    WritePrivateProfileStringW(L"Crosshair", L"Enabled",
                               s.enabled ? L"1" : L"0", f);
    const std::wstring type = std::to_wstring(s.type);
    WritePrivateProfileStringW(L"Crosshair", L"Type", type.c_str(), f);
    const std::wstring color = ColorToHex(s.color);
    WritePrivateProfileStringW(L"Crosshair", L"Color", color.c_str(), f);
    WritePrivateProfileStringW(L"Crosshair", L"Outline",
                               s.outline ? L"1" : L"0", f);
    const std::wstring outlineColor = ColorToHex(s.outlineColor);
    WritePrivateProfileStringW(L"Crosshair", L"OutlineColor",
                               outlineColor.c_str(), f);
    WritePrivateProfileStringW(L"Crosshair", L"Size", FormatFloat(s.size).c_str(), f);
    WritePrivateProfileStringW(L"Crosshair", L"Width", FormatFloat(s.width).c_str(), f);
    WritePrivateProfileStringW(L"Crosshair", L"Height", FormatFloat(s.height).c_str(), f);
    const std::wstring border = std::to_wstring(s.border);
    WritePrivateProfileStringW(L"Crosshair", L"Border", border.c_str(), f);
    const std::wstring opacity = std::to_wstring(s.opacity);
    WritePrivateProfileStringW(L"Crosshair", L"Opacity", opacity.c_str(), f);
    const std::wstring offsetX = std::to_wstring(s.offsetX);
    WritePrivateProfileStringW(L"Crosshair", L"OffsetX", offsetX.c_str(), f);
    const std::wstring offsetY = std::to_wstring(s.offsetY);
    WritePrivateProfileStringW(L"Crosshair", L"OffsetY", offsetY.c_str(), f);
    WritePrivateProfileStringW(L"Crosshair", L"ImagePath", s.imagePath.c_str(), f);

    WritePrivateProfileStringW(L"Banner", L"Wallpaper",
                               s.wallpaperPath.c_str(), f);
}

void ReadSettingsFrom(const std::wstring& file, Settings& s) {
    const wchar_t* f = file.c_str();
    const wchar_t* g = L"General";
    const wchar_t* c = L"Crosshair";

    s.showOnlyWithFiveM =
        GetPrivateProfileIntW(g, L"ShowOnlyWithFiveM", 1, f) != 0;
    s.introAnimation = GetPrivateProfileIntW(g, L"IntroAnimation", 1, f) != 0;
    s.hideWhenAiming = GetPrivateProfileIntW(g, L"HideWhenAiming", 0, f) != 0;

    s.enabled = GetPrivateProfileIntW(c, L"Enabled", 1, f) != 0;
    s.type = ClampI(GetPrivateProfileIntW(c, L"Type", kTypeCross, f), 0, 2);
    s.color = ParseColor(ReadString(c, L"Color", L"#FFFFFF", file),
                         Gdiplus::Color(255, 255, 255, 255));
    s.outline = GetPrivateProfileIntW(c, L"Outline", 1, f) != 0;
    s.outlineColor = ParseColor(ReadString(c, L"OutlineColor", L"#000000", file),
                                Gdiplus::Color(255, 0, 0, 0));
    s.size = ClampF(ReadFloat(c, L"Size", 1.0f, file), 0.5f, 2.0f);
    s.width = ClampF(ReadFloat(c, L"Width", 1.0f, file), 0.5f, 2.0f);
    s.height = ClampF(ReadFloat(c, L"Height", 1.0f, file), 0.5f, 2.0f);
    s.border = ClampI(GetPrivateProfileIntW(c, L"Border", 1, f), 0, 6);
    s.opacity = ClampI(GetPrivateProfileIntW(c, L"Opacity", 100, f), 10, 100);
    s.offsetX = ClampI(GetPrivateProfileIntW(c, L"OffsetX", 0, f), -300, 300);
    s.offsetY = ClampI(GetPrivateProfileIntW(c, L"OffsetY", 0, f), -300, 300);
    s.imagePath = ReadString(c, L"ImagePath", L"", file);
    s.wallpaperPath = ReadString(L"Banner", L"Wallpaper", L"", file);
}

std::wstring SanitizeProfileName(const std::wstring& name) {
    std::wstring out;
    for (wchar_t ch : name) {
        if (wcschr(L"<>:\"/\\|?*", ch) || ch < 32) continue;
        out.push_back(ch);
    }
    while (!out.empty() && out.back() == L' ') out.pop_back();
    while (!out.empty() && out.front() == L' ') out.erase(out.begin());
    if (out.size() > 40) out.resize(40);
    return out;
}

std::wstring ProfileFileFor(const std::wstring& name) {
    return ProfilesDir() + L"\\" + SanitizeProfileName(name) + L".ini";
}

std::wstring FindProfilePath(const std::wstring& name) {
    const std::wstring wanted = SanitizeProfileName(name);
    if (wanted.empty()) return L"";

    WIN32_FIND_DATAW data{};
    HANDLE find = FindFirstFileW((ProfilesDir() + L"\\*.ini").c_str(), &data);
    if (find == INVALID_HANDLE_VALUE) return L"";

    std::wstring found;
    do {
        if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        std::wstring file = data.cFileName;
        const size_t dot = file.find_last_of(L'.');
        if (dot != std::wstring::npos) file.resize(dot);
        if (_wcsicmp(file.c_str(), wanted.c_str()) == 0) {
            found = ProfilesDir() + L"\\" + data.cFileName;
            break;
        }
    } while (FindNextFileW(find, &data));
    FindClose(find);
    return found;
}

}  // namespace

// ---------------------------------------------------------------- estado

HINSTANCE g_hInst = nullptr;
HWND g_main = nullptr;
HWND g_overlay = nullptr;
HWND g_splash = nullptr;
HWND g_profiles = nullptr;
Settings g_settings;
Fonts g_fonts;
int g_page = kPageCrosshair;
bool g_fiveMRunning = false;
bool g_animating = false;
bool g_overlayVisible = false;
float g_scale = 1.0f;

std::unique_ptr<Gdiplus::Image> g_wallpaper;
std::unique_ptr<Gdiplus::Image> g_crosshairImage;
std::unique_ptr<Gdiplus::Image> g_logoImage;

// ---------------------------------------------------------------- util

Gdiplus::Color Hex(unsigned rgb, BYTE alpha) {
    return Gdiplus::Color(alpha, static_cast<BYTE>((rgb >> 16) & 0xFF),
                          static_cast<BYTE>((rgb >> 8) & 0xFF),
                          static_cast<BYTE>(rgb & 0xFF));
}

Gdiplus::RectF RectF(float x, float y, float w, float h) {
    return Gdiplus::RectF(x, y, w, h);
}

float ClampF(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

int ClampI(int v, int lo, int hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

void FillRound(Gdiplus::Graphics& g, const Gdiplus::RectF& r, float radius,
               const Gdiplus::Color& color) {
    if (r.Width <= 0 || r.Height <= 0 || color.GetA() == 0) return;

    // O raio nunca pode passar de metade do menor lado; igualar (em vez de
    // trocar por AddEllipse) mantem a capsula/retangulo arredondado correto
    // em barras finas e pills.
    float d = radius * 2.0f;
    if (d > r.Width) d = r.Width;
    if (d > r.Height) d = r.Height;
    if (d <= 0.0f) return;

    Gdiplus::GraphicsPath path;
    path.AddArc(r.X, r.Y, d, d, 180.0f, 90.0f);
    path.AddArc(r.X + r.Width - d, r.Y, d, d, 270.0f, 90.0f);
    path.AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0.0f, 90.0f);
    path.AddArc(r.X, r.Y + r.Height - d, d, d, 90.0f, 90.0f);
    path.CloseFigure();
    Gdiplus::SolidBrush brush(color);
    g.FillPath(&brush, &path);
}

void StrokeRound(Gdiplus::Graphics& g, const Gdiplus::RectF& r, float radius,
                 const Gdiplus::Color& color, float width) {
    if (r.Width <= 0 || r.Height <= 0 || color.GetA() == 0) return;

    float d = radius * 2.0f;
    if (d > r.Width) d = r.Width;
    if (d > r.Height) d = r.Height;
    if (d <= 0.0f) return;

    Gdiplus::GraphicsPath path;
    path.AddArc(r.X, r.Y, d, d, 180.0f, 90.0f);
    path.AddArc(r.X + r.Width - d, r.Y, d, d, 270.0f, 90.0f);
    path.AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0.0f, 90.0f);
    path.AddArc(r.X, r.Y + r.Height - d, d, d, 90.0f, 90.0f);
    path.CloseFigure();
    Gdiplus::Pen pen(color, width);
    g.DrawPath(&pen, &path);
}

void DrawTextUi(Gdiplus::Graphics& g, const std::wstring& text,
              const Gdiplus::Font& font, const Gdiplus::RectF& box,
              const Gdiplus::Color& color, unsigned flags) {
    if (text.empty()) return;

    Gdiplus::StringFormat format;
    format.SetFormatFlags(
        Gdiplus::StringFormatFlagsNoClip |
        ((flags & kTextWrap) ? 0 : Gdiplus::StringFormatFlagsNoWrap));
    if (flags & kTextCenter) {
        format.SetAlignment(Gdiplus::StringAlignmentCenter);
    } else if (flags & kTextRight) {
        format.SetAlignment(Gdiplus::StringAlignmentFar);
    } else {
        format.SetAlignment(Gdiplus::StringAlignmentNear);
    }
    format.SetLineAlignment((flags & kTextVCenter)
                                ? Gdiplus::StringAlignmentCenter
                                : Gdiplus::StringAlignmentNear);
    if (flags & kTextEllipsis) {
        format.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
    }

    Gdiplus::SolidBrush brush(color);
    g.DrawString(text.c_str(), static_cast<INT>(text.size()), &font, box,
                 &format, &brush);
}

// ---------------------------------------------------------------- marca

void DrawMark(Gdiplus::Graphics& g, const Gdiplus::RectF& box,
              const Gdiplus::Color& color, float alpha, float progress) {
    if (alpha <= 0.0f || progress <= 0.0f) return;

    const float scale = std::min(box.Width, box.Height) / 256.0f;
    const float grow = 0.90f + 0.10f * progress;

    Gdiplus::GraphicsState state = g.Save();
    g.TranslateTransform(box.X + box.Width / 2.0f, box.Y + box.Height / 2.0f);
    g.ScaleTransform(scale * grow, scale * grow);
    g.TranslateTransform(-128.0f, -128.0f);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);

    const BYTE baseAlpha = static_cast<BYTE>(ClampF(alpha, 0.0f, 1.0f) * 255.0f);
    Gdiplus::Color ringColor(static_cast<BYTE>(baseAlpha * 0.32f), color.GetR(),
                             color.GetG(), color.GetB());
    Gdiplus::Pen ring(ringColor, 2.6f);
    const float sweep = 62.0f * progress;
    g.DrawArc(&ring, Gdiplus::RectF(18, 18, 220, 220), 118.0f, sweep);
    g.DrawArc(&ring, Gdiplus::RectF(18, 18, 220, 220), 298.0f, sweep);

    Gdiplus::SolidBrush brush(
        Gdiplus::Color(baseAlpha, color.GetR(), color.GetG(), color.GetB()));

    const Gdiplus::PointF top[] = {
        Gdiplus::PointF(128, 27), Gdiplus::PointF(159, 103),
        Gdiplus::PointF(128, 121), Gdiplus::PointF(97, 103)};
    const Gdiplus::PointF right[] = {
        Gdiplus::PointF(229, 128), Gdiplus::PointF(153, 159),
        Gdiplus::PointF(135, 128), Gdiplus::PointF(153, 97)};
    const Gdiplus::PointF bottom[] = {
        Gdiplus::PointF(128, 229), Gdiplus::PointF(97, 153),
        Gdiplus::PointF(128, 135), Gdiplus::PointF(159, 153)};
    const Gdiplus::PointF left[] = {
        Gdiplus::PointF(27, 128), Gdiplus::PointF(103, 97),
        Gdiplus::PointF(121, 128), Gdiplus::PointF(103, 159)};
    const Gdiplus::PointF dot[] = {
        Gdiplus::PointF(128, 120), Gdiplus::PointF(136, 128),
        Gdiplus::PointF(128, 136), Gdiplus::PointF(120, 128)};

    for (const auto* poly : {top, right, bottom, left}) {
        g.FillPolygon(&brush, poly, 4);
    }
    g.FillPolygon(&brush, dot, 4);

    g.Restore(state);
}

void DrawBrandLogo(Gdiplus::Graphics& g, const Gdiplus::RectF& box,
                   float alpha, float progress) {
    if (!g_logoImage || g_logoImage->GetLastStatus() != Gdiplus::Ok) {
        DrawMark(g, box, Hex(0xF4F7FF), alpha, progress);
        return;
    }

    const float grow = 0.94f + 0.06f * ClampF(progress, 0.0f, 1.0f);
    const float side = std::min(box.Width, box.Height) * grow;
    const Gdiplus::RectF dest(box.X + (box.Width - side) / 2.0f,
                              box.Y + (box.Height - side) / 2.0f, side, side);

    Gdiplus::ImageAttributes attrs;
    Gdiplus::ColorMatrix matrix = {};
    matrix.m[0][0] = 1.0f;
    matrix.m[1][1] = 1.0f;
    matrix.m[2][2] = 1.0f;
    matrix.m[3][3] = ClampF(alpha, 0.0f, 1.0f);
    matrix.m[4][4] = 1.0f;
    attrs.SetColorMatrix(&matrix, Gdiplus::ColorMatrixFlagsDefault,
                         Gdiplus::ColorAdjustTypeBitmap);

    g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
    g.DrawImage(g_logoImage.get(), dest, 0.0f, 0.0f,
                static_cast<Gdiplus::REAL>(g_logoImage->GetWidth()),
                static_cast<Gdiplus::REAL>(g_logoImage->GetHeight()),
                Gdiplus::UnitPixel, &attrs);
}

void LoadBrandAssets() {
    if (g_logoImage) return;

    HRSRC resource = FindResourceW(g_hInst, MAKEINTRESOURCEW(100), RT_RCDATA);
    if (!resource) return;
    const DWORD size = SizeofResource(g_hInst, resource);
    if (size == 0) return;
    HGLOBAL handle = LoadResource(g_hInst, resource);
    if (!handle) return;
    const void* data = LockResource(handle);
    if (!data) return;

    IStream* stream =
        SHCreateMemStream(static_cast<const BYTE*>(data), size);
    if (!stream) return;
    auto image = std::make_unique<Gdiplus::Image>(stream, FALSE);
    stream->Release();
    if (image->GetLastStatus() == Gdiplus::Ok && image->GetWidth() > 0) {
        g_logoImage = std::move(image);
    }
}

void DrawCrosshair(Gdiplus::Graphics& g, const Gdiplus::PointF& center,
                   const Settings& s, float alphaMul, float previewScale) {
    if (!s.enabled) return;

    const float alpha = ClampF(s.opacity / 100.0f * alphaMul, 0.0f, 1.0f);
    if (alpha <= 0.0f) return;

    const BYTE a = static_cast<BYTE>(alpha * 255.0f);
    const Gdiplus::Color main(a, s.color.GetR(), s.color.GetG(),
                              s.color.GetB());
    const Gdiplus::Color outline(
        static_cast<BYTE>(alpha * 255.0f), s.outlineColor.GetR(),
        s.outlineColor.GetG(), s.outlineColor.GetB());

    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    const float border = static_cast<float>(s.border) * previewScale;

    if (s.type == kTypeDot) {
        const float r = 4.6f * s.size * previewScale;
        const float rx = r * s.width;
        const float ry = r * s.height;
        if (s.outline && border > 0.0f) {
            Gdiplus::Pen pen(outline, border * 2.0f);
            g.DrawEllipse(&pen, center.X - rx, center.Y - ry, rx * 2.0f,
                          ry * 2.0f);
        }
        Gdiplus::SolidBrush brush(main);
        g.FillEllipse(&brush, center.X - rx, center.Y - ry, rx * 2.0f,
                      ry * 2.0f);
        return;
    }

    if (s.type == kTypeCross) {
        const float hx = 17.0f * s.size * s.width * previewScale;
        const float vy = 17.0f * s.size * s.height * previewScale;
        const float t = std::max(1.0f, 1.7f * s.size * previewScale);
        const float h = t / 2.0f;

        Gdiplus::GraphicsPath plus;
        const Gdiplus::PointF points[] = {
            Gdiplus::PointF(center.X - hx, center.Y - h),
            Gdiplus::PointF(center.X - h, center.Y - h),
            Gdiplus::PointF(center.X - h, center.Y - vy),
            Gdiplus::PointF(center.X + h, center.Y - vy),
            Gdiplus::PointF(center.X + h, center.Y - h),
            Gdiplus::PointF(center.X + hx, center.Y - h),
            Gdiplus::PointF(center.X + hx, center.Y + h),
            Gdiplus::PointF(center.X + h, center.Y + h),
            Gdiplus::PointF(center.X + h, center.Y + vy),
            Gdiplus::PointF(center.X - h, center.Y + vy),
            Gdiplus::PointF(center.X - h, center.Y + h),
            Gdiplus::PointF(center.X - hx, center.Y + h)};
        plus.AddPolygon(points, 12);

        if (s.outline && border > 0.0f) {
            Gdiplus::Pen pen(outline, border * 2.0f);
            pen.SetLineJoin(Gdiplus::LineJoinMiter);
            g.DrawPath(&pen, &plus);
        }
        Gdiplus::SolidBrush brush(main);
        g.FillPath(&brush, &plus);
        return;
    }

    // Imagem personalizada.
    if (!g_crosshairImage) return;
    const float iw = static_cast<float>(g_crosshairImage->GetWidth()) * s.size *
                     s.width * previewScale;
    const float ih = static_cast<float>(g_crosshairImage->GetHeight()) * s.size *
                     s.height * previewScale;
    if (iw < 1.0f || ih < 1.0f) return;

    Gdiplus::ImageAttributes attrs;
    Gdiplus::ColorMatrix matrix = {};
    matrix.m[0][0] = 1.0f;
    matrix.m[1][1] = 1.0f;
    matrix.m[2][2] = 1.0f;
    matrix.m[3][3] = alpha;
    matrix.m[4][4] = 1.0f;
    attrs.SetColorMatrix(&matrix, Gdiplus::ColorMatrixFlagsDefault,
                         Gdiplus::ColorAdjustTypeBitmap);
    g.DrawImage(g_crosshairImage.get(),
                Gdiplus::RectF(center.X - iw / 2.0f, center.Y - ih / 2.0f, iw, ih),
                0.0f, 0.0f,
                static_cast<float>(g_crosshairImage->GetWidth()),
                static_cast<float>(g_crosshairImage->GetHeight()),
                Gdiplus::UnitPixel, &attrs);
}

// ---------------------------------------------------------------- paths

std::wstring ExeDir() {
    wchar_t path[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    std::wstring full(path);
    const size_t slash = full.find_last_of(L"\\/");
    return slash == std::wstring::npos ? L"." : full.substr(0, slash);
}

std::wstring AppDataDir() {
    PWSTR raw = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &raw)) &&
        raw) {
        std::wstring dir(raw);
        CoTaskMemFree(raw);
        return dir;
    }
    wchar_t buffer[MAX_PATH] = {};
    const DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", buffer, MAX_PATH);
    return n > 0 ? std::wstring(buffer) : ExeDir();
}

std::wstring SettingsPath() {
    const std::wstring dir = AppDataDir() + L"\\NotFound\\NtfdCrosshair";
    CreateDirectoryW((AppDataDir() + L"\\NotFound").c_str(), nullptr);
    CreateDirectoryW(dir.c_str(), nullptr);
    return dir + L"\\settings.ini";
}

std::wstring ProfilesDir() {
    const std::wstring dir = AppDataDir() + L"\\NotFound\\NtfdCrosshair\\profiles";
    CreateDirectoryW((AppDataDir() + L"\\NotFound").c_str(), nullptr);
    CreateDirectoryW((AppDataDir() + L"\\NotFound\\NtfdCrosshair").c_str(),
                     nullptr);
    CreateDirectoryW(dir.c_str(), nullptr);
    return dir;
}

bool FileExists(const std::wstring& path) {
    if (path.empty()) return false;
    const DWORD attrs = GetFileAttributesW(path.c_str());
    return attrs != INVALID_FILE_ATTRIBUTES &&
           !(attrs & FILE_ATTRIBUTE_DIRECTORY);
}

std::wstring FileNameOf(const std::wstring& path) {
    const size_t slash = path.find_last_of(L"\\/");
    return slash == std::wstring::npos ? path : path.substr(slash + 1);
}

// ---------------------------------------------------------------- fontes

namespace {

std::unique_ptr<Gdiplus::Font> MakeFont(const wchar_t* family, float px,
                                        int style) {
    auto font = std::make_unique<Gdiplus::Font>(family, px, style,
                                                Gdiplus::UnitPixel);
    return font->GetLastStatus() == Gdiplus::Ok ? std::move(font) : nullptr;
}

}  // namespace

void CreateFonts() {
    ReleaseFonts();
    const wchar_t* ui = L"Segoe UI";
    const wchar_t* display = L"Segoe UI";

    g_fonts.title = MakeFont(display, 27.0f, Gdiplus::FontStyleBold);
    g_fonts.logoTitle = MakeFont(display, 14.5f, Gdiplus::FontStyleBold);
    g_fonts.logoSub = MakeFont(ui, 9.0f, Gdiplus::FontStyleRegular);
    g_fonts.nav = MakeFont(ui, 12.0f, Gdiplus::FontStyleRegular);
    g_fonts.h2 = MakeFont(display, 13.0f, Gdiplus::FontStyleBold);
    g_fonts.body = MakeFont(ui, 11.5f, Gdiplus::FontStyleRegular);
    g_fonts.bodyStrong = MakeFont(ui, 11.5f, Gdiplus::FontStyleBold);
    g_fonts.caption = MakeFont(ui, 10.0f, Gdiplus::FontStyleRegular);
    g_fonts.captionStrong = MakeFont(ui, 10.0f, Gdiplus::FontStyleBold);
    g_fonts.tiny = MakeFont(ui, 8.5f, Gdiplus::FontStyleRegular);
    g_fonts.tinyStrong = MakeFont(ui, 8.5f, Gdiplus::FontStyleBold);
    g_fonts.value = MakeFont(ui, 10.5f, Gdiplus::FontStyleRegular);
    g_fonts.splashTitle = MakeFont(display, 25.0f, Gdiplus::FontStyleBold);
    g_fonts.splashSub = MakeFont(ui, 10.0f, Gdiplus::FontStyleRegular);
    g_fonts.dialogTitle = MakeFont(display, 19.0f, Gdiplus::FontStyleBold);
}

void ReleaseFonts() {
    g_fonts.title.reset();
    g_fonts.logoTitle.reset();
    g_fonts.logoSub.reset();
    g_fonts.nav.reset();
    g_fonts.h2.reset();
    g_fonts.body.reset();
    g_fonts.bodyStrong.reset();
    g_fonts.caption.reset();
    g_fonts.captionStrong.reset();
    g_fonts.tiny.reset();
    g_fonts.tinyStrong.reset();
    g_fonts.value.reset();
    g_fonts.splashTitle.reset();
    g_fonts.splashSub.reset();
    g_fonts.dialogTitle.reset();
}

// ---------------------------------------------------------------- config

void LoadSettings() {
    const std::wstring path = SettingsPath();
    if (!FileExists(path)) {
        g_settings = Settings{};
        SaveSettings();
        return;
    }
    ReadSettingsFrom(path, g_settings);
}

void SaveSettings() {
    WriteSettingsTo(SettingsPath(), g_settings);
}

void ResetAllSettings() {
    g_settings = Settings{};
    g_wallpaper.reset();
    g_crosshairImage.reset();
    g_wallpaperLoadedPath.clear();
    g_crosshairLoadedPath.clear();
    SaveSettings();
    UpdateOverlayNow();
    InvalidateRect(g_main, nullptr, FALSE);
}

void EnsureImages() {
    if (g_settings.wallpaperPath != g_wallpaperLoadedPath) {
        g_wallpaper.reset();
        g_wallpaperLoadedPath = g_settings.wallpaperPath;
        if (FileExists(g_wallpaperLoadedPath)) {
            auto image = std::make_unique<Gdiplus::Image>(
                g_wallpaperLoadedPath.c_str(), FALSE);
            if (image->GetLastStatus() == Gdiplus::Ok) {
                g_wallpaper = std::move(image);
            }
        }
    }

    if (g_settings.imagePath != g_crosshairLoadedPath) {
        g_crosshairImage.reset();
        g_crosshairLoadedPath = g_settings.imagePath;
        if (FileExists(g_crosshairLoadedPath)) {
            auto image = std::make_unique<Gdiplus::Image>(
                g_crosshairLoadedPath.c_str(), FALSE);
            if (image->GetLastStatus() == Gdiplus::Ok) {
                g_crosshairImage = std::move(image);
            }
        }
    }
}

Gdiplus::Image* GetWallpaper() {
    EnsureImages();
    return g_wallpaper.get();
}

Gdiplus::Image* GetCrosshairImage() {
    EnsureImages();
    return g_crosshairImage.get();
}

void ApplySettings(bool save) {
    EnsureImages();
    UpdateOverlayNow();
    InvalidateRect(g_main, nullptr, FALSE);
    if (save) SaveSettings();
}

// ---------------------------------------------------------------- perfis

std::vector<std::wstring> ListProfiles() {
    std::vector<std::wstring> names;
    WIN32_FIND_DATAW data{};
    HANDLE find = FindFirstFileW((ProfilesDir() + L"\\*.ini").c_str(), &data);
    if (find == INVALID_HANDLE_VALUE) return names;

    do {
        if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        std::wstring name = data.cFileName;
        const size_t dot = name.find_last_of(L'.');
        if (dot != std::wstring::npos) name.resize(dot);
        if (!name.empty()) names.push_back(name);
    } while (FindNextFileW(find, &data));
    FindClose(find);

    std::sort(names.begin(), names.end(),
              [](const std::wstring& a, const std::wstring& b) {
                  return _wcsicmp(a.c_str(), b.c_str()) < 0;
              });
    return names;
}

bool SaveProfile(const std::wstring& name, const Settings& s) {
    const std::wstring clean = SanitizeProfileName(name);
    if (clean.empty()) return false;
    const std::wstring file = ProfileFileFor(clean);
    WriteSettingsTo(file, s);
    return FileExists(file);
}

bool LoadProfile(const std::wstring& name, Settings& out) {
    const std::wstring file = FindProfilePath(name);
    if (file.empty()) return false;
    out = Settings{};
    ReadSettingsFrom(file, out);
    return true;
}

bool DeleteProfile(const std::wstring& name) {
    const std::wstring file = FindProfilePath(name);
    if (file.empty()) return false;
    return DeleteFileW(file.c_str()) != FALSE;
}

// ---------------------------------------------------------------- FiveM

bool IsFiveMRunning() {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return false;

    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    bool found = false;
    if (Process32FirstW(snap, &entry)) {
        do {
            wchar_t lower[MAX_PATH] = {};
            wcsncpy_s(lower, entry.szExeFile, _TRUNCATE);
            CharLowerBuffW(lower, static_cast<DWORD>(wcslen(lower)));
            if (wcsstr(lower, L"fivem")) {
                found = true;
                break;
            }
        } while (Process32NextW(snap, &entry));
    }
    CloseHandle(snap);
    return found;
}
