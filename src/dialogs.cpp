// Ntfd Crosshair — splash de abertura e janela de perfis.

#include "app.h"

#include <dwmapi.h>
#include <windowsx.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")

namespace {

// ---------------------------------------------------------------- splash

ULONGLONG g_splashStart = 0;
bool g_splashDone = false;

void ApplyDwmCorners(HWND hwnd) {
    enum {
        DWMWA_USE_IMMERSIVE_DARK_MODE_LOCAL = 20,
        DWMWA_WINDOW_CORNER_PREFERENCE_LOCAL = 33,
        DWMWA_BORDER_COLOR_LOCAL = 34,
    };
    const BOOL dark = TRUE;
    DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE_LOCAL, &dark,
                          sizeof(dark));
    const COLORREF border = RGB(42, 47, 55);
    DwmSetWindowAttribute(hwnd, DWMWA_BORDER_COLOR_LOCAL, &border,
                          sizeof(border));
    const int preference = 2;  // DWMWCP_ROUND
    DwmSetWindowAttribute(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE_LOCAL,
                          &preference, sizeof(preference));
}

void RenderSplashFrame(HWND hwnd, ULONGLONG elapsed) {
    RECT rc{};
    GetClientRect(hwnd, &rc);
    const int width = rc.right - rc.left;
    const int height = rc.bottom - rc.top;
    if (width <= 0 || height <= 0) return;

    const float fadeIn = ClampF(static_cast<float>(elapsed) / 260.0f, 0.0f, 1.0f);
    const float fadeOut = ClampF(
        static_cast<float>(2000 - static_cast<int>(elapsed)) / 320.0f, 0.0f,
        1.0f);
    const float windowAlpha = std::min(fadeIn, fadeOut);
    if (windowAlpha <= 0.0f) return;

    const float titleFade =
        ClampF((static_cast<float>(elapsed) - 220.0f) / 520.0f, 0.0f, 1.0f);
    const float markProgress =
        ClampF((static_cast<float>(elapsed) - 60.0f) / 680.0f, 0.0f, 1.0f);

    Gdiplus::Bitmap canvas(width, height, PixelFormat32bppARGB);
    {
        Gdiplus::Graphics g(&canvas);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.SetTextRenderingHint(Gdiplus::TextRenderingHintClearTypeGridFit);
        g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
        g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
        g.Clear(Gdiplus::Color(0, 0, 0, 0));

        const float scale = GetDpiForWindow(hwnd) / 96.0f;
        g.ScaleTransform(scale, scale);

        const float w = width / scale;
        const float h = height / scale;
        const Gdiplus::RectF card(9, 9, w - 18, h - 18);

        // Sombra suave.
        for (int i = 7; i >= 1; --i) {
            const Gdiplus::RectF shadow(card.X - i, card.Y - i + 4,
                                        card.Width + i * 2, card.Height + i * 2);
            FillRound(g, shadow, 20.0f + i, Hex(0x000000, 7));
        }

        Gdiplus::LinearGradientBrush background(
            card, Hex(0x15181D), Hex(0x090A0C),
            Gdiplus::LinearGradientModeVertical);
        FillRound(g, card, 20.0f, Hex(0x121519));
        Gdiplus::GraphicsPath cardPath;
        {
            const float d = 40.0f;
            cardPath.AddArc(card.X, card.Y, d, d, 180, 90);
            cardPath.AddArc(card.X + card.Width - d, card.Y, d, d, 270, 90);
            cardPath.AddArc(card.X + card.Width - d,
                            card.Y + card.Height - d, d, d, 0, 90);
            cardPath.AddArc(card.X, card.Y + card.Height - d, d, d, 90, 90);
            cardPath.CloseFigure();
        }
        g.FillPath(&background, &cardPath);
        StrokeRound(g, card, 20.0f, Hex(0x30353D), 1.0f);

        const float cx = w / 2.0f;

        DrawBrandLogo(g, Gdiplus::RectF(cx - 60.0f, 46, 120, 120), fadeIn,
                      markProgress);

        DrawTextUi(g, L"Ntfd Crosshair", *g_fonts.splashTitle,
                   Gdiplus::RectF(0, 172, w, 34),
                   Hex(0xF4F7FF, static_cast<BYTE>(255 * titleFade)),
                   kTextCenter | kTextVCenter);
        DrawTextUi(g, L"by: Not Found Community", *g_fonts.splashSub,
                   Gdiplus::RectF(0, 206, w, 20),
                   Hex(0x8F96A1, static_cast<BYTE>(255 * titleFade)),
                   kTextCenter | kTextVCenter);

        {
            const BYTE lineAlpha = static_cast<BYTE>(255 * titleFade);
            Gdiplus::Pen line(Hex(0xE8EBF0, lineAlpha), 1.5f);
            g.DrawLine(&line, cx - 28.0f, 238.0f, cx + 28.0f, 238.0f);
        }

        DrawTextUi(g, std::wstring(L"mira & overlay para FiveM · v") + kAppVersion,
                   *g_fonts.value, Gdiplus::RectF(0, h - 46, w, 20),
                   Hex(0x8F96A1, static_cast<BYTE>(255 * titleFade)),
                   kTextCenter | kTextVCenter);
    }

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = width;
    bmi.bmiHeader.biHeight = -height;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    HDC screen = GetDC(nullptr);
    HDC mem = CreateCompatibleDC(screen);
    void* bits = nullptr;
    HBITMAP dib = CreateDIBSection(screen, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!dib || !bits) {
        if (dib) DeleteObject(dib);
        DeleteDC(mem);
        ReleaseDC(nullptr, screen);
        return;
    }
    HGDIOBJ old = SelectObject(mem, dib);

    Gdiplus::Rect lockRect(0, 0, width, height);
    Gdiplus::BitmapData data{};
    if (canvas.LockBits(&lockRect, Gdiplus::ImageLockModeRead,
                        PixelFormat32bppARGB, &data) == Gdiplus::Ok) {
        auto* src = static_cast<const unsigned char*>(data.Scan0);
        auto* dst = static_cast<unsigned char*>(bits);
        for (int y = 0; y < height; ++y) {
            const unsigned char* row =
                src + static_cast<ptrdiff_t>(y) * data.Stride;
            unsigned char* out = dst + y * width * 4;
            for (int x = 0; x < width; ++x) {
                const unsigned char a = row[x * 4 + 3];
                out[x * 4 + 0] =
                    static_cast<unsigned char>(row[x * 4 + 0] * a / 255);
                out[x * 4 + 1] =
                    static_cast<unsigned char>(row[x * 4 + 1] * a / 255);
                out[x * 4 + 2] =
                    static_cast<unsigned char>(row[x * 4 + 2] * a / 255);
                out[x * 4 + 3] = a;
            }
        }
        canvas.UnlockBits(&data);
    }

    RECT windowRect{};
    GetWindowRect(hwnd, &windowRect);
    POINT dstPoint{windowRect.left, windowRect.top};
    SIZE size{width, height};
    POINT srcPoint{0, 0};
    BLENDFUNCTION blend{};
    blend.BlendOp = AC_SRC_OVER;
    blend.SourceConstantAlpha = static_cast<BYTE>(255 * windowAlpha);
    blend.AlphaFormat = AC_SRC_ALPHA;
    UpdateLayeredWindow(hwnd, screen, &dstPoint, &size, mem, &srcPoint, 0,
                        &blend, ULW_ALPHA);

    SelectObject(mem, old);
    DeleteObject(dib);
    DeleteDC(mem);
    ReleaseDC(nullptr, screen);
}

void FinishIntro() {
    if (!g_splash || g_splashDone) return;
    g_splashDone = true;
    KillTimer(g_splash, kTimerSplash);
    HWND splash = g_splash;
    g_splash = nullptr;
    DestroyWindow(splash);

    g_animating = false;
    if (g_main) {
        ShowWindow(g_main, SW_SHOW);
        ShowWindow(g_main, SW_RESTORE);
        SetForegroundWindow(g_main);
        InvalidateRect(g_main, nullptr, FALSE);
    }
    UpdateOverlayNow();
}

LRESULT CALLBACK SplashProcedure(HWND hwnd, UINT message, WPARAM wParam,
                                 LPARAM lParam) {
    switch (message) {
        case WM_CREATE:
            g_splashDone = false;
            g_splashStart = GetTickCount64();
            SetTimer(hwnd, kTimerSplash, 16, nullptr);
            return 0;
        case WM_TIMER:
            if (wParam == kTimerSplash) {
                const ULONGLONG elapsed = GetTickCount64() - g_splashStart;
                if (elapsed >= 2000) {
                    FinishIntro();
                } else {
                    RenderSplashFrame(hwnd, elapsed);
                }
            }
            return 0;
        case WM_LBUTTONDOWN:
            FinishIntro();
            return 0;
        case WM_KEYDOWN:
            if (wParam == VK_ESCAPE || wParam == VK_RETURN) FinishIntro();
            return 0;
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            BeginPaint(hwnd, &ps);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_CLOSE:
            FinishIntro();
            return 0;
        default:
            return DefWindowProcW(hwnd, message, wParam, lParam);
    }
}

// ---------------------------------------------------------------- perfis

struct ProfileHotspot {
    int id;
    Gdiplus::RectF rect;
};

enum : int {
    PID_CLOSE = 1,
    PID_SAVE,
    PID_LOAD,
    PID_DELETE,
    PID_CLOSE_BOTTOM,
    PID_ROW_FIRST = 100,
};

std::vector<std::wstring> g_profileNames;
std::vector<std::wstring> g_profileSummaries;
int g_profileSelected = -1;
int g_profileScroll = 0;
int g_profileHover = 0;
int g_profilePressed = 0;
std::vector<ProfileHotspot> g_profileHotspots;
HWND g_profileEdit = nullptr;
WNDPROC g_profileOldEditProc = nullptr;
HFONT g_profileFont = nullptr;
HBRUSH g_profileBrush = nullptr;
float g_profileScale = 1.0f;
std::wstring g_profileToast;
ULONGLONG g_profileToastUntil = 0;
bool g_profileToastOk = false;
bool g_profileTrackingLeave = false;

std::wstring TrimText(std::wstring text) {
    while (!text.empty() && (text.front() == L' ' || text.front() == L'\t')) {
        text.erase(text.begin());
    }
    while (!text.empty() && (text.back() == L' ' || text.back() == L'\t')) {
        text.pop_back();
    }
    return text;
}

std::wstring MakeProfileSummary(const Settings& s) {
    const wchar_t* type = s.type == kTypeDot ? L"Ponto"
                         : s.type == kTypeCross ? L"Cruz"
                                                : L"Imagem";
    wchar_t buffer[160] = {};
    swprintf_s(buffer, L"%s · #%02X%02X%02X · %d%% · banner: %s", type,
               s.color.GetR(), s.color.GetG(), s.color.GetB(), s.opacity,
               s.wallpaperPath.empty() ? L"não" : L"sim");
    return buffer;
}

void ProfileToast(const std::wstring& text, bool ok = false) {
    g_profileToast = text;
    g_profileToastOk = ok;
    g_profileToastUntil = GetTickCount64() + 3200;
    if (g_profiles) InvalidateRect(g_profiles, nullptr, FALSE);
}

void RefreshProfiles() {
    g_profileNames = ListProfiles();
    g_profileSummaries.clear();
    for (const auto& name : g_profileNames) {
        Settings s;
        if (LoadProfile(name, s)) {
            g_profileSummaries.push_back(MakeProfileSummary(s));
        } else {
            g_profileSummaries.push_back(L"perfil indisponível");
        }
    }
    if (g_profileSelected >= static_cast<int>(g_profileNames.size())) {
        g_profileSelected = static_cast<int>(g_profileNames.size()) - 1;
    }
    const int maxScroll =
        std::max(0, static_cast<int>(g_profileNames.size()) - 4);
    g_profileScroll = ClampI(g_profileScroll, 0, maxScroll);
}

void EnsureProfileEditResources(HWND base) {
    if (!g_profileBrush) g_profileBrush = CreateSolidBrush(RGB(15, 17, 20));
    if (!g_profileFont && base) {
        const int dpi = GetDpiForWindow(base);
        g_profileFont =
            CreateFontW(-MulDiv(11, dpi, 96), 0, 0, 0, FW_NORMAL, FALSE, FALSE,
                        FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                        CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                        DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    }
}

void SaveProfileFromEdit() {
    if (!g_profileEdit) return;
    wchar_t buffer[128] = {};
    GetWindowTextW(g_profileEdit, buffer, 128);
    const std::wstring name = TrimText(buffer);
    if (name.empty()) {
        ProfileToast(L"Digite um nome para o perfil.");
        return;
    }
    if (!SaveProfile(name, g_settings)) {
        ProfileToast(L"Não foi possível salvar o perfil.");
        return;
    }

    RefreshProfiles();
    int found = -1;
    for (int i = 0; i < static_cast<int>(g_profileNames.size()); ++i) {
        if (_wcsicmp(g_profileNames[i].c_str(), name.c_str()) == 0) {
            found = i;
            break;
        }
    }
    if (found >= 0) {
        g_profileSelected = found;
        if (found < g_profileScroll) g_profileScroll = found;
        if (found >= g_profileScroll + 4) g_profileScroll = found - 3;
    }
    g_profileScroll = ClampI(
        g_profileScroll, 0,
        std::max(0, static_cast<int>(g_profileNames.size()) - 4));
    ProfileToast(L"Perfil \"" + name + L"\" salvo.", true);
    InvalidateRect(g_profiles, nullptr, FALSE);
}

void LoadSelectedProfile() {
    if (g_profileSelected < 0 ||
        g_profileSelected >= static_cast<int>(g_profileNames.size())) {
        ProfileToast(L"Selecione um perfil na lista.");
        return;
    }
    const std::wstring name = g_profileNames[g_profileSelected];
    Settings loaded;
    if (!LoadProfile(name, loaded)) {
        ProfileToast(L"Não foi possível carregar o perfil.");
        return;
    }
    g_settings = loaded;
    ApplySettings(true);
    CloseProfilesDialog();
    ShowToast(L"Perfil \"" + name + L"\" carregado.");
}

void DeleteSelectedProfile() {
    if (g_profileSelected < 0 ||
        g_profileSelected >= static_cast<int>(g_profileNames.size())) {
        ProfileToast(L"Selecione um perfil na lista.");
        return;
    }
    const std::wstring name = g_profileNames[g_profileSelected];
    if (!DeleteProfile(name)) {
        ProfileToast(L"Não foi possível excluir o perfil.");
        return;
    }
    RefreshProfiles();
    if (g_profileSelected >= static_cast<int>(g_profileNames.size())) {
        g_profileSelected = static_cast<int>(g_profileNames.size()) - 1;
    }
    ProfileToast(L"Perfil \"" + name + L"\" excluído.", true);
    InvalidateRect(g_profiles, nullptr, FALSE);
}

int ProfileHitTest(float x, float y) {
    for (auto it = g_profileHotspots.rbegin(); it != g_profileHotspots.rend();
         ++it) {
        if (x >= it->rect.X && y >= it->rect.Y &&
            x < it->rect.X + it->rect.Width &&
            y < it->rect.Y + it->rect.Height) {
            return it->id;
        }
    }
    return 0;
}

bool ProfileHot(int id) {
    return id != 0 && (g_profileHover == id || g_profilePressed == id);
}

void AddProfileHotspot(int id, const Gdiplus::RectF& r) {
    g_profileHotspots.push_back({id, r});
}

void DrawDialogButton(Gdiplus::Graphics& g, int id, const Gdiplus::RectF& r,
                      const std::wstring& label, int style, bool enabled = true) {
    AddProfileHotspot(id, r);
    const bool hot = enabled && ProfileHot(id);

    Gdiplus::Color fill = Hex(0x14171C);
    Gdiplus::Color border = Hex(0x353B44);
    Gdiplus::Color text = Hex(0xE3E7EC);

    if (style == 1) {  // primário
        fill = hot ? Hex(0xFFFFFF) : Hex(0xE8EBF0);
        border = fill;
        text = Hex(0x0A0B0D);
    } else if (style == 2) {  // perigo
        border = hot ? Hex(0x8F96A1) : Hex(0x3A404A);
        fill = hot ? Hex(0x2A2F37) : Hex(0x17191D);
        text = Hex(0xE3E7EC);
    } else if (style == 3) {  // fantasma
        fill = hot ? Hex(0x1C2026) : Gdiplus::Color(0, 0, 0, 0);
        border = Gdiplus::Color(0, 0, 0, 0);
        text = Hex(0xAAB1BC);
    } else if (hot) {
        fill = Hex(0x1C2026);
        border = Hex(0x4A505A);
    }

    if (!enabled) {
        fill = Gdiplus::Color(45, 20, 22, 26);
        border = Gdiplus::Color(80, 58, 64, 74);
        text = Hex(0x666C75);
    }

    if (fill.GetA() > 0) FillRound(g, r, 10.0f, fill);
    if (border.GetA() > 0) StrokeRound(g, r, 10.0f, border, 1.0f);
    DrawTextUi(g, label, *g_fonts.captionStrong, r, text,
               kTextCenter | kTextVCenter);
}

void DrawProfileRow(Gdiplus::Graphics& g, const Gdiplus::RectF& row, int index,
                    bool selected) {
    const bool hover = ProfileHot(PID_ROW_FIRST + index);
    Gdiplus::Color fill = Hex(0x14171C);
    Gdiplus::Color border = Hex(0x262B33);
    if (selected) {
        fill = Hex(0x1F232A);
        border = Hex(0x7F8794);
    } else if (hover) {
        fill = Hex(0x191D23);
        border = Hex(0x353B44);
    }
    FillRound(g, row, 10.0f, fill);
    StrokeRound(g, row, 10.0f, border, 1.0f);

    DrawTextUi(g, g_profileNames[index], *g_fonts.bodyStrong,
               Gdiplus::RectF(row.X + 14, row.Y + 4, row.Width - 28, 17),
               Hex(0xF2F4F7), kTextVCenter | kTextEllipsis);
    DrawTextUi(g, g_profileSummaries[index], *g_fonts.tiny,
               Gdiplus::RectF(row.X + 14, row.Y + 21, row.Width - 28, 14),
               Hex(0x8F96A1), kTextVCenter | kTextEllipsis);
}

void PaintProfiles(HWND hwnd) {
    RECT rc{};
    GetClientRect(hwnd, &rc);
    const int width = rc.right;
    const int height = rc.bottom;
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
    HGDIOBJ old = SelectObject(mem, dib);

    g_profileHotspots.clear();
    {
        Gdiplus::Graphics g(mem);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        // Texto pequeno em fundo escuro: AA em tons de cinza evita o
        // franjado colorido do ClearType nas bordas.
        g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);
        g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
        g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
        g.ScaleTransform(g_profileScale, g_profileScale);

        Gdiplus::SolidBrush dialogBg(Hex(0x0C0E11));
        g.FillRectangle(&dialogBg, Gdiplus::RectF(0, 0, 460, 430));
        Gdiplus::Pen dialogBorder(Hex(0x2A2F37), 1.0f);
        g.DrawRectangle(&dialogBorder, Gdiplus::RectF(0.5f, 0.5f, 459, 429));
        DrawTextUi(g, L"Perfis", *g_fonts.dialogTitle,
                   Gdiplus::RectF(24, 18, 340, 28), Hex(0xF2F4F7),
                   kTextVCenter);
        DrawTextUi(g, L"Salve e carregue combinações de mira e banner.",
                   *g_fonts.caption, Gdiplus::RectF(24, 48, 380, 18),
                   Hex(0x8F96A1), kTextVCenter);

        const Gdiplus::RectF close(414, 16, 26, 26);
        AddProfileHotspot(PID_CLOSE, close);
        if (ProfileHot(PID_CLOSE)) FillRound(g, close, 8.0f, Hex(0x2A2F37));
        {
            const Gdiplus::Color color =
                Hex(ProfileHot(PID_CLOSE) ? 0xFFFFFF : 0xA6ADB8);
            Gdiplus::Pen pen(color, 1.5f);
            g.DrawLine(&pen, close.X + 8, close.Y + 8, close.X + 18,
                       close.Y + 18);
            g.DrawLine(&pen, close.X + 18, close.Y + 8, close.X + 8,
                       close.Y + 18);
        }

        // Lista
        if (g_profileNames.empty()) {
            Gdiplus::Pen pen(Hex(0x4A505A), 1.4f);
            const Gdiplus::RectF icon(214, 132, 32, 38);
            g.DrawRectangle(&pen, icon.X, icon.Y, icon.Width, icon.Height);
            g.DrawLine(&pen, icon.X, icon.Y + 11, icon.X + icon.Width,
                       icon.Y + 11);
            DrawTextUi(g, L"Nenhum perfil salvo ainda.", *g_fonts.caption,
                       Gdiplus::RectF(24, 192, 412, 20), Hex(0xA6ADB8),
                       kTextCenter | kTextVCenter);
            DrawTextUi(g, L"Dê um nome abaixo e salve a configuração atual.",
                       *g_fonts.tiny, Gdiplus::RectF(24, 212, 412, 18),
                       Hex(0x737A85), kTextCenter | kTextVCenter);
        } else {
            for (int i = 0; i < 4; ++i) {
                const int index = g_profileScroll + i;
                if (index >= static_cast<int>(g_profileNames.size())) break;
                const Gdiplus::RectF row(24, 84.0f + i * 46.0f, 412, 42);
                AddProfileHotspot(PID_ROW_FIRST + index, row);
                DrawProfileRow(g, row, index, index == g_profileSelected);
            }

            if (g_profileNames.size() > 4) {
                const Gdiplus::RectF track(440, 84, 3, 184);
                FillRound(g, track, 1.5f, Hex(0x262B33));
                const int maxScroll =
                    static_cast<int>(g_profileNames.size()) - 4;
                const float thumbH =
                    184.0f * 4.0f / static_cast<float>(g_profileNames.size());
                const float thumbY =
                    84.0f + (184.0f - thumbH) *
                                (g_profileScroll / static_cast<float>(maxScroll));
                FillRound(g, Gdiplus::RectF(440, thumbY, 3, thumbH), 1.5f,
                          Hex(0x7F8794));
            }
        }

        // Nome do perfil
        DrawTextUi(g, L"Nome do perfil", *g_fonts.caption,
                   Gdiplus::RectF(24, 296, 250, 18), Hex(0xAAB1BC),
                   kTextVCenter);
        const Gdiplus::RectF nameBox(24, 316, 250, 36);
        FillRound(g, nameBox, 10.0f, Hex(0x0F1114));
        StrokeRound(g, nameBox, 10.0f, Hex(0x2A2F37), 1.0f);
        DrawDialogButton(g, PID_SAVE, Gdiplus::RectF(286, 316, 150, 36),
                         L"Salvar atual", 1);

        const bool hasSelection = g_profileSelected >= 0;
        DrawDialogButton(g, PID_LOAD, Gdiplus::RectF(24, 368, 110, 34),
                         L"Carregar", 0, hasSelection);
        DrawDialogButton(g, PID_DELETE, Gdiplus::RectF(142, 368, 96, 34),
                         L"Excluir", 2, hasSelection);
        DrawDialogButton(g, PID_CLOSE_BOTTOM, Gdiplus::RectF(364, 368, 72, 34),
                         L"Fechar", 3);

        if (!g_profileToast.empty() &&
            GetTickCount64() < g_profileToastUntil) {
            Gdiplus::RectF measure;
            Gdiplus::StringFormat format;
            format.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
            g.MeasureString(g_profileToast.c_str(),
                            static_cast<INT>(g_profileToast.size()),
                            g_fonts.caption.get(), Gdiplus::RectF(0, 0, 420, 30),
                            &format, &measure);

            const float toastW = std::min(measure.Width + 46.0f, 412.0f);
            const Gdiplus::RectF toast((460 - toastW) / 2.0f, 404, toastW, 24);

            const Gdiplus::Color fill =
                g_profileToastOk ? Hex(0x14201A) : Hex(0x211517);
            const Gdiplus::Color border =
                g_profileToastOk ? Hex(0x2F5F45) : Hex(0x5F3038);
            const Gdiplus::Color accent =
                g_profileToastOk ? Hex(0x5BD08A) : Hex(0xE06C75);

            FillRound(g, Gdiplus::RectF(toast.X, toast.Y + 2, toast.Width,
                                        toast.Height),
                      12.0f, Hex(0x000000, 70));
            FillRound(g, toast, 12.0f, fill);
            StrokeRound(g, toast, 12.0f, border, 1.0f);

            const float iconSize = 14.0f;
            const Gdiplus::RectF icon(
                toast.X + 9.0f, toast.Y + (toast.Height - iconSize) / 2.0f,
                iconSize, iconSize);
            Gdiplus::SolidBrush iconBrush(accent);
            g.FillEllipse(&iconBrush, icon);

            Gdiplus::Pen glyph(Hex(0x0B0D10), 1.8f);
            glyph.SetLineCap(Gdiplus::LineCapRound, Gdiplus::LineCapRound,
                             Gdiplus::DashCapRound);
            if (g_profileToastOk) {
                const Gdiplus::PointF check[] = {
                    Gdiplus::PointF(icon.X + 3.6f, icon.Y + 7.4f),
                    Gdiplus::PointF(icon.X + 6.0f, icon.Y + 9.8f),
                    Gdiplus::PointF(icon.X + 10.4f, icon.Y + 4.6f)};
                g.DrawLines(&glyph, check, 3);
            } else {
                g.DrawLine(&glyph, icon.X + iconSize / 2.0f,
                           icon.Y + 3.4f, icon.X + iconSize / 2.0f,
                           icon.Y + 8.4f);
                Gdiplus::SolidBrush dot(Hex(0x0B0D10));
                g.FillEllipse(&dot, icon.X + iconSize / 2.0f - 0.9f,
                              icon.Y + 10.2f, 1.8f, 1.8f);
            }

            DrawTextUi(
                g, g_profileToast, *g_fonts.caption,
                Gdiplus::RectF(icon.X + iconSize + 7.0f, toast.Y,
                               toast.Width - (iconSize + 25.0f), toast.Height),
                Hex(0xF4F6F8), kTextLeft | kTextVCenter | kTextEllipsis);
        }
    }

    BitBlt(screen, 0, 0, width, height, mem, 0, 0, SRCCOPY);
    SelectObject(mem, old);
    DeleteObject(dib);
    DeleteDC(mem);
    ReleaseDC(hwnd, screen);
}

LRESULT CALLBACK ProfileEditProc(HWND hwnd, UINT message, WPARAM wParam,
                                 LPARAM lParam) {
    if (message == WM_KEYDOWN) {
        if (wParam == VK_RETURN) {
            SaveProfileFromEdit();
            SendMessageW(hwnd, EM_SETSEL, 0, -1);
            return 0;
        }
        if (wParam == VK_ESCAPE) {
            CloseProfilesDialog();
            return 0;
        }
    }
    if (message == WM_MOUSEWHEEL) {
        SendMessageW(GetParent(hwnd), WM_MOUSEWHEEL, wParam, lParam);
        return 0;
    }
    return CallWindowProcW(g_profileOldEditProc, hwnd, message, wParam, lParam);
}

void CreateProfileEdit(HWND parent) {
    EnsureProfileEditResources(parent);
    g_profileEdit = CreateWindowExW(
        0, L"EDIT", L"Meu perfil",
        WS_CHILD | WS_VISIBLE | ES_LEFT | ES_AUTOHSCROLL,
        static_cast<int>(26 * g_profileScale),
        static_cast<int>(328 * g_profileScale),
        static_cast<int>(246 * g_profileScale),
        static_cast<int>(16 * g_profileScale), parent, nullptr, g_hInst,
        nullptr);
    if (!g_profileEdit) return;
    SendMessageW(g_profileEdit, WM_SETFONT,
                 reinterpret_cast<WPARAM>(g_profileFont), TRUE);
    SendMessageW(g_profileEdit, EM_LIMITTEXT, 40, 0);
    g_profileOldEditProc = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(
        g_profileEdit, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(ProfileEditProc)));
}

LRESULT CALLBACK ProfilesProcedure(HWND hwnd, UINT message, WPARAM wParam,
                                  LPARAM lParam) {
    switch (message) {
        case WM_CREATE:
            g_profileScale = GetDpiForWindow(hwnd) / 96.0f;
            ApplyDwmCorners(hwnd);
            RefreshProfiles();
            if (!g_profileNames.empty() && g_profileSelected < 0) {
                g_profileSelected = 0;
            }
            CreateProfileEdit(hwnd);
            SetTimer(hwnd, 1, 500, nullptr);
            return 0;

        case WM_PAINT: {
            PAINTSTRUCT ps{};
            BeginPaint(hwnd, &ps);
            PaintProfiles(hwnd);
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_ERASEBKGND:
            return 1;

        case WM_NCHITTEST: {
            POINT p{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            ScreenToClient(hwnd, &p);
            const float x = p.x / g_profileScale;
            const float y = p.y / g_profileScale;
            if (y >= 0 && y < 72 && ProfileHitTest(x, y) == 0) return HTCAPTION;
            return HTCLIENT;
        }

        case WM_MOUSEMOVE: {
            if (!g_profileTrackingLeave) {
                TRACKMOUSEEVENT track{};
                track.cbSize = sizeof(track);
                track.dwFlags = TME_LEAVE;
                track.hwndTrack = hwnd;
                TrackMouseEvent(&track);
                g_profileTrackingLeave = true;
            }
            const float x = GET_X_LPARAM(lParam) / g_profileScale;
            const float y = GET_Y_LPARAM(lParam) / g_profileScale;
            const int hit = ProfileHitTest(x, y);
            if (hit != g_profileHover) {
                g_profileHover = hit;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            SetCursor(LoadCursorW(nullptr, hit ? IDC_HAND : IDC_ARROW));
            return 0;
        }

        case WM_MOUSELEAVE:
            g_profileTrackingLeave = false;
            if (g_profileHover) {
                g_profileHover = 0;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;

        case WM_LBUTTONDOWN: {
            SetFocus(hwnd);
            const float x = GET_X_LPARAM(lParam) / g_profileScale;
            const float y = GET_Y_LPARAM(lParam) / g_profileScale;
            const int hit = ProfileHitTest(x, y);
            g_profilePressed = hit;
            if (hit >= PID_ROW_FIRST) {
                const int index = hit - PID_ROW_FIRST;
                if (index >= 0 &&
                    index < static_cast<int>(g_profileNames.size())) {
                    g_profileSelected = index;
                }
            }
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }

        case WM_LBUTTONUP: {
            const int hit = ProfileHitTest(
                GET_X_LPARAM(lParam) / g_profileScale,
                GET_Y_LPARAM(lParam) / g_profileScale);
            const int pressed = g_profilePressed;
            g_profilePressed = 0;
            if (hit == pressed) {
                if (hit == PID_CLOSE || hit == PID_CLOSE_BOTTOM) {
                    CloseProfilesDialog();
                    return 0;
                }
                if (hit == PID_SAVE) {
                    SaveProfileFromEdit();
                } else if (hit == PID_LOAD) {
                    LoadSelectedProfile();
                } else if (hit == PID_DELETE) {
                    DeleteSelectedProfile();
                } else if (hit >= PID_ROW_FIRST) {
                    const int index = hit - PID_ROW_FIRST;
                    if (index >= 0 &&
                        index < static_cast<int>(g_profileNames.size())) {
                        g_profileSelected = index;
                    }
                }
            }
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }

        case WM_LBUTTONDBLCLK: {
            const int hit = ProfileHitTest(
                GET_X_LPARAM(lParam) / g_profileScale,
                GET_Y_LPARAM(lParam) / g_profileScale);
            if (hit >= PID_ROW_FIRST) {
                const int index = hit - PID_ROW_FIRST;
                if (index >= 0 &&
                    index < static_cast<int>(g_profileNames.size())) {
                    g_profileSelected = index;
                    LoadSelectedProfile();
                }
            }
            return 0;
        }

        case WM_MOUSEWHEEL: {
            const int delta = GET_WHEEL_DELTA_WPARAM(wParam);
            const int maxScroll =
                std::max(0, static_cast<int>(g_profileNames.size()) - 4);
            g_profileScroll = ClampI(
                g_profileScroll - (delta > 0 ? 1 : -1), 0, maxScroll);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }

        case WM_CTLCOLOREDIT: {
            EnsureProfileEditResources(hwnd);
            HDC dc = reinterpret_cast<HDC>(wParam);
            SetTextColor(dc, RGB(227, 231, 236));
            SetBkColor(dc, RGB(15, 17, 20));
            return reinterpret_cast<LRESULT>(g_profileBrush);
        }

        case WM_TIMER:
            if (wParam == 1 && !g_profileToast.empty() &&
                GetTickCount64() >= g_profileToastUntil) {
                g_profileToast.clear();
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;

        case WM_KEYDOWN:
            if (wParam == VK_ESCAPE) {
                CloseProfilesDialog();
                return 0;
            }
            return 0;

        case WM_CLOSE:
            CloseProfilesDialog();
            return 0;

        case WM_DESTROY:
            KillTimer(hwnd, 1);
            g_profileEdit = nullptr;
            if (g_profileFont) {
                DeleteObject(g_profileFont);
                g_profileFont = nullptr;
            }
            if (g_profileBrush) {
                DeleteObject(g_profileBrush);
                g_profileBrush = nullptr;
            }
            return 0;

        default:
            return DefWindowProcW(hwnd, message, wParam, lParam);
    }
}

bool g_profileClassRegistered = false;

}  // namespace

// ---------------------------------------------------------------- API

void PlayIntro() {
    if (g_splash || !g_main) return;

    static bool classRegistered = false;
    if (!classRegistered) {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = SplashProcedure;
        wc.hInstance = g_hInst;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = kSplashClass;
        RegisterClassExW(&wc);
        classRegistered = true;
    }

    g_animating = true;
    if (IsWindowVisible(g_main)) ShowWindow(g_main, SW_HIDE);
    if (g_overlay) ShowWindow(g_overlay, SW_HIDE);

    const float scale = GetDpiForWindow(g_main) / 96.0f;
    const int width = static_cast<int>(std::lround(580 * scale));
    const int height = static_cast<int>(std::lround(390 * scale));

    MONITORINFO monitor{};
    monitor.cbSize = sizeof(monitor);
    GetMonitorInfoW(MonitorFromWindow(g_main, MONITOR_DEFAULTTONEAREST),
                    &monitor);
    const RECT& work = monitor.rcWork;
    const int x = work.left + ((work.right - work.left) - width) / 2;
    const int y = work.top + ((work.bottom - work.top) - height) / 2;

    g_splashDone = false;
    g_splash = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST,
                               kSplashClass, kAppName, WS_POPUP, x, y, width,
                               height, nullptr, nullptr, g_hInst, nullptr);
    if (!g_splash) {
        g_animating = false;
        ShowWindow(g_main, SW_SHOW);
        return;
    }
    ShowWindow(g_splash, SW_SHOWNA);
    UpdateWindow(g_splash);
}

void ShowProfilesDialog() {
    if (g_profiles) {
        SetForegroundWindow(g_profiles);
        return;
    }
    if (g_splash || !g_main) return;

    if (!g_profileClassRegistered) {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = ProfilesProcedure;
        wc.hInstance = g_hInst;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = kProfilesClass;
        RegisterClassExW(&wc);
        g_profileClassRegistered = true;
    }

    const float scale = GetDpiForWindow(g_main) / 96.0f;
    const int width = static_cast<int>(std::lround(460 * scale));
    const int height = static_cast<int>(std::lround(430 * scale));
    RECT mainRect{};
    GetWindowRect(g_main, &mainRect);
    const int x = mainRect.left + ((mainRect.right - mainRect.left) - width) / 2;
    const int y = mainRect.top + ((mainRect.bottom - mainRect.top) - height) / 2;

    g_profileSelected = -1;
    g_profileScroll = 0;
    g_profileToast.clear();
    g_profileHover = 0;
    g_profilePressed = 0;

    g_profiles = CreateWindowExW(WS_EX_TOOLWINDOW, kProfilesClass, L"Perfis",
                                 WS_POPUP, x, y, width, height, g_main, nullptr,
                                 g_hInst, nullptr);
    if (!g_profiles) return;

    ShowWindow(g_profiles, SW_SHOW);
    UpdateWindow(g_profiles);
    EnableWindow(g_main, FALSE);
    if (g_profileEdit) {
        SetFocus(g_profileEdit);
        SendMessageW(g_profileEdit, EM_SETSEL, 0, -1);
    } else {
        SetFocus(g_profiles);
    }
}

void CloseProfilesDialog() {
    if (!g_profiles) return;
    HWND hwnd = g_profiles;
    g_profiles = nullptr;
    if (g_main && IsWindow(g_main)) EnableWindow(g_main, TRUE);
    DestroyWindow(hwnd);
    if (g_main && IsWindow(g_main)) {
        SetActiveWindow(g_main);
        SetForegroundWindow(g_main);
    }
}
