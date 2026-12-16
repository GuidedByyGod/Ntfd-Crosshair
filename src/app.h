// Ntfd Crosshair — app nativo Win32 + GDI+.
//
// Recriação independente da experiência de um overlay de mira com painel de
// configurações. Sem injeção, sem hook, sem leitura de memória: é uma janela em
// camadas desenhada por cima do desktop (funciona em janela/borderless).
// A única conexão de rede é a verificação automática de atualizações via HTTPS.
//
// Este arquivo concentra tipos e declarações compartilhadas.

#pragma once

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX

#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>

#include <memory>
#include <string>
#include <vector>

// ---------------------------------------------------------------- constantes

constexpr wchar_t kAppName[] = L"Ntfd Crosshair";
constexpr wchar_t kAppVersion[] = L"1.1.0";
constexpr wchar_t kRepoUrl[] =
    L"https://github.com/GuidedByyGod/Ntfd-Crosshair";
constexpr wchar_t kUpdateManifestUrl[] =
    L"https://raw.githubusercontent.com/GuidedByyGod/Ntfd-Crosshair-Releases/main/version.json";
constexpr wchar_t kMainClass[] = L"NtfdCrosshair.Main";
constexpr wchar_t kSplashClass[] = L"NtfdCrosshair.Splash";
constexpr wchar_t kProfilesClass[] = L"NtfdCrosshair.Profiles";

constexpr int kWinW = 1010;
constexpr int kWinH = 648;

constexpr UINT kTimerWorld = 1;
constexpr UINT kTimerSplash = 2;
constexpr UINT kTimerMouse = 3;
constexpr UINT kMsgSplashDone = WM_APP + 1;
constexpr UINT kMsgUpdateChanged = WM_APP + 2;

enum CrosshairType : int {
    kTypeDot = 0,
    kTypeCross = 1,
    kTypeImage = 2,
};

enum Page : int {
    kPageCrosshair = 0,
    kPageBanner = 1,
    kPageReset = 2,
    kPageAbout = 3,
};

enum class UpdateStatus : int {
    Idle = 0,
    Checking,
    UpToDate,
    Available,
    Downloading,
    Ready,
    Error,
};

struct UpdateInfo {
    UpdateStatus status = UpdateStatus::Idle;
    std::wstring version;
    std::wstring notes;
    std::wstring downloadUrl;
    std::wstring installerPath;
    std::wstring error;
};

// Cores fixas do tema (RGB sem alpha).
namespace Rgb {
constexpr unsigned kSidebar = 0x090A0C;
constexpr unsigned kContent = 0x101216;
constexpr unsigned kCard = 0x15181D;
constexpr unsigned kCardRaised = 0x1A1E24;
constexpr unsigned kBorder = 0x2A2F37;
constexpr unsigned kBorderSoft = 0x22262D;
constexpr unsigned kText = 0xF2F4F7;
constexpr unsigned kMuted = 0x8F96A1;
constexpr unsigned kMutedDim = 0x6B717A;
constexpr unsigned kAccent = 0xE8EBF0;
constexpr unsigned kAccentSoft = 0xFFFFFF;
constexpr unsigned kNavActive = 0x1A1D22;
constexpr unsigned kNavBorder = 0x7F8794;
constexpr unsigned kGreen = 0xE8EBF0;
constexpr unsigned kRed = 0xE8EBF0;
}  // namespace Rgb

struct Settings {
    // Comportamento / visuais
    bool showOnlyWithFiveM = true;
    bool introAnimation = true;
    // Se true, some enquanto M1 (atirar) ou M2 (mirar) estiver pressionado.
    // Default false: fica visivel o tempo todo.
    bool hideWhenAiming = false;

    // Mira
    bool enabled = true;
    int type = kTypeCross;
    Gdiplus::Color color = Gdiplus::Color(255, 255, 255, 255);
    bool outline = true;
    Gdiplus::Color outlineColor = Gdiplus::Color(255, 0, 0, 0);
    float size = 1.0f;
    float width = 1.0f;
    float height = 1.0f;
    int border = 1;
    int opacity = 100;
    int offsetX = 0;
    int offsetY = 0;
    std::wstring imagePath;

    // Banner
    std::wstring wallpaperPath;
};

// Fontes por papel. Tamanhos em px lógicos; o desenho aplica o scale do DPI.
struct Fonts {
    std::unique_ptr<Gdiplus::Font> title;        // título da página
    std::unique_ptr<Gdiplus::Font> logoTitle;    // nome no sidebar
    std::unique_ptr<Gdiplus::Font> logoSub;      // subtítulo do sidebar
    std::unique_ptr<Gdiplus::Font> nav;          // itens de navegação
    std::unique_ptr<Gdiplus::Font> h2;           // cabeçalho de card
    std::unique_ptr<Gdiplus::Font> body;         // corpo
    std::unique_ptr<Gdiplus::Font> bodyStrong;   // corpo em destaque
    std::unique_ptr<Gdiplus::Font> caption;        // apoio
    std::unique_ptr<Gdiplus::Font> captionStrong;  // apoio em destaque
    std::unique_ptr<Gdiplus::Font> tiny;         // micro-rótulos
    std::unique_ptr<Gdiplus::Font> tinyStrong;   // micro-rótulos em destaque
    std::unique_ptr<Gdiplus::Font> value;        // caixas numéricas
    std::unique_ptr<Gdiplus::Font> splashTitle;
    std::unique_ptr<Gdiplus::Font> splashSub;
    std::unique_ptr<Gdiplus::Font> dialogTitle;
};

// ---------------------------------------------------------------- estado

extern HINSTANCE g_hInst;
extern HWND g_main;
extern HWND g_overlay;
extern HWND g_splash;
extern HWND g_profiles;
extern Settings g_settings;
extern Fonts g_fonts;
extern int g_page;
extern bool g_fiveMRunning;
extern bool g_animating;
extern bool g_overlayVisible;
extern float g_scale;  // dpi / 96 da janela principal

extern std::unique_ptr<Gdiplus::Image> g_wallpaper;
extern std::unique_ptr<Gdiplus::Image> g_crosshairImage;
extern std::unique_ptr<Gdiplus::Image> g_logoImage;

// ---------------------------------------------------------------- util / draw

Gdiplus::Color Hex(unsigned rgb, BYTE alpha = 255);
Gdiplus::RectF RectF(float x, float y, float w, float h);
float ClampF(float v, float lo, float hi);
int ClampI(int v, int lo, int hi);

void FillRound(Gdiplus::Graphics& g, const Gdiplus::RectF& r, float radius,
               const Gdiplus::Color& color);
void StrokeRound(Gdiplus::Graphics& g, const Gdiplus::RectF& r, float radius,
                 const Gdiplus::Color& color, float width);

enum TextFlags : unsigned {
    kTextLeft = 0,
    kTextCenter = 1u << 0,
    kTextRight = 1u << 1,
    kTextVCenter = 1u << 2,
    kTextWrap = 1u << 3,
    kTextEllipsis = 1u << 4,
};

void DrawTextUi(Gdiplus::Graphics& g, const std::wstring& text,
              const Gdiplus::Font& font, const Gdiplus::RectF& box,
              const Gdiplus::Color& color, unsigned flags = kTextLeft);

void DrawMark(Gdiplus::Graphics& g, const Gdiplus::RectF& box,
              const Gdiplus::Color& color, float alpha = 1.0f,
              float progress = 1.0f);
void DrawBrandLogo(Gdiplus::Graphics& g, const Gdiplus::RectF& box,
                   float alpha = 1.0f, float progress = 1.0f);
void LoadBrandAssets();
void DrawCrosshair(Gdiplus::Graphics& g, const Gdiplus::PointF& center,
                   const Settings& s, float alphaMul = 1.0f,
                   float previewScale = 1.0f);

std::wstring ExeDir();
std::wstring AppDataDir();
std::wstring SettingsPath();
std::wstring ProfilesDir();
bool FileExists(const std::wstring& path);
std::wstring FileNameOf(const std::wstring& path);

void CreateFonts();
void ReleaseFonts();

// ---------------------------------------------------------------- config

void LoadSettings();
void SaveSettings();
void ResetAllSettings();

void EnsureImages();
Gdiplus::Image* GetWallpaper();
Gdiplus::Image* GetCrosshairImage();

// Aplica mudanças em memória: imagens, overlay e repaint. `save` grava no INI.
void ApplySettings(bool save);

std::vector<std::wstring> ListProfiles();
bool SaveProfile(const std::wstring& name, const Settings& s);
bool LoadProfile(const std::wstring& name, Settings& out);
bool DeleteProfile(const std::wstring& name);

// ---------------------------------------------------------------- sistema

bool IsFiveMRunning();

// ---------------------------------------------------------------- atualizações

void StartUpdateCheck();
UpdateInfo GetUpdateInfo();
void InstallDownloadedUpdate();
void OpenRepository();

// ---------------------------------------------------------------- overlay

void ShowToast(const std::wstring& text);

void CreateOverlayWindow();
void DestroyOverlayWindow();
void UpdateOverlayNow();          // reconstrói o bitmap e posiciona
void RefreshOverlayVisibility();  // chamado pelo timer do app

// ---------------------------------------------------------------- janelas

void CreateMainWindow();
void PlayIntro();
void ShowProfilesDialog();
void CloseProfilesDialog();
