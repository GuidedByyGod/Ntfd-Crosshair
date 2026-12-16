// Ntfd Crosshair — janela principal, páginas e interação.

#include "app.h"

#include <dwmapi.h>
#include <shobjidl.h>
#include <windowsx.h>
#include <winternl.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")

namespace {

// ---------------------------------------------------------------- constantes

constexpr int kSidebarW = 245;
constexpr int kPageX = 277;
constexpr int kPageW = 668;

enum : int {
    ID_NAV_MIRA = 100,
    ID_NAV_BANNER,
    ID_NAV_RESET,
    ID_NAV_SOBRE,
    ID_PROFILES = 110,
    ID_MINIMIZE,
    ID_CLOSE,

    ID_TOGGLE_ENABLED = 130,
    ID_TOGGLE_HIDE_AIM,
    ID_TYPE_DOT,
    ID_TYPE_CROSS,
    ID_TYPE_IMAGE,
    ID_IMPORT_IMAGE,
    ID_REMOVE_IMAGE,

    ID_PALETTE_BUTTON = 150,
    ID_PALETTE_PANEL = 151,
    ID_PALETTE_BORDER_BUTTON = 152,
    ID_SWATCH_FIRST = 300,  // + índice (células da paleta)
    ID_SWATCH_LAST = ID_SWATCH_FIRST + 40,
    ID_OUTLINE_TOGGLE = 180,

    ID_IMPORT_WALLPAPER = 210,
    ID_REMOVE_WALLPAPER,
    ID_RESET_DEFAULTS,
    ID_OPEN_REPO = 214,
    ID_CHECK_UPDATES,
    ID_INSTALL_UPDATE,

    ID_SLIDER_FIRST = 240,  // + campo
    ID_VALUE_FIRST = 260,   // + campo
};

enum Field : int {
    F_SIZE = 0,
    F_WIDTH,
    F_HEIGHT,
    F_BORDER,
    F_OPACITY,
    F_OFFSET_X,
    F_OFFSET_Y,
    F_COUNT,
};

struct ColorChoice {
    unsigned rgb;
    const wchar_t* name;
};

const ColorChoice kPaletteColors[] = {
    {0xFFFFFF, L"Branco"},      {0xD9DEE6, L"Prata"},
    {0xAAB1BC, L"Cinza claro"}, {0x6B717A, L"Cinza"},
    {0x3A404A, L"Grafite"},     {0x1A1D22, L"Quase preto"},
    {0x000000, L"Preto"},       {0x8B5E3C, L"Marrom"},
    {0xFF5A5F, L"Vermelho"},    {0xE63946, L"Vermelho escuro"},
    {0xC1121F, L"Carmim"},      {0xFF7A45, L"Coral"},
    {0xFF9F1C, L"Laranja"},     {0xF4A261, L"Areia"},
    {0xE9C46A, L"Dourado"},     {0xF4D35E, L"Amarelo"},
    {0xE9FF70, L"Limão"},       {0xA7C957, L"Verde claro"},
    {0x7BD389, L"Verde suave"}, {0x3DDC84, L"Verde"},
    {0x06D6A0, L"Esmeralda"},   {0x2EC4B6, L"Turquesa"},
    {0x00C2FF, L"Ciano"},       {0x22D3EE, L"Azul-claro"},
    {0x3D9BF2, L"Azul"},        {0x4F7CFF, L"Azul royal"},
    {0x5B6CFF, L"Indigo"},      {0x2563EB, L"Azul forte"},
    {0x1D4ED8, L"Azul escuro"}, {0x7C3AED, L"Violeta"},
    {0xA75CF5, L"Roxo"},        {0xB388FF, L"Lilás"},
    {0xD946EF, L"Magenta"},     {0xF472B6, L"Rosa"},
    {0xFF6BB5, L"Pink"},        {0xFF8FAB, L"Rosa claro"},
    {0xFFB3C1, L"Pêssego"},     {0xFDE2E4, L"Rosado"},
    {0x00A896, L"Verde-água"},  {0x028090, L"Petróleo"},
};
constexpr int kPaletteColorCount = static_cast<int>(sizeof(kPaletteColors) /
                                                    sizeof(kPaletteColors[0]));
constexpr int kPaletteColumns = 8;

enum class PaletteTarget { Crosshair, Outline };

struct Hotspot {
    int id;
    Gdiplus::RectF rect;
};

struct RowGeom {
    float labelX;
    float trackX;
    float trackW;
    float boxX;
    float boxW;
};

std::vector<Hotspot> g_hotspots;
Gdiplus::RectF g_trackRects[F_COUNT];
Gdiplus::RectF g_valueRects[F_COUNT];

int g_hover = 0;
int g_pressed = 0;
int g_dragField = -1;
ULONGLONG g_lastSliderUpdate = 0;

ULONGLONG NowMs() {
    using namespace std::chrono;
    return static_cast<ULONGLONG>(
        duration_cast<milliseconds>(steady_clock::now().time_since_epoch())
            .count());
}
bool g_trackingLeave = false;
bool g_paletteOpen = false;
PaletteTarget g_paletteTarget = PaletteTarget::Crosshair;

HWND g_valueEdit = nullptr;
int g_editField = -1;
WNDPROC g_oldEditProc = nullptr;
bool g_committingEdit = false;
HFONT g_editFont = nullptr;
HBRUSH g_editBrush = nullptr;

std::wstring g_toast;
ULONGLONG g_toastUntil = 0;

const wchar_t* const kPageTitles[] = {L"Mira", L"Banner", L"Resetar",
                                      L"Sobre"};
const wchar_t* const kPageSubs[] = {
    L"Personalize a mira exibida no centro da tela.",
    L"Personalize o fundo do aplicativo com uma imagem.",
    L"Restaure os valores padrão.",
    L"Versão, atualizações e links.",
};
const wchar_t* const kNavLabels[] = {L"Mira", L"Banner", L"Resetar", L"Sobre"};

const RowGeom kRowsLeft = {301.0f, 380.0f, 135.0f, 527.0f, 54.0f};
const RowGeom kRowsRight = {641.0f, 720.0f, 135.0f, 867.0f, 54.0f};

// ---------------------------------------------------------------- hotspots

void AddHotspot(int id, const Gdiplus::RectF& r) {
    g_hotspots.push_back({id, r});
}

int HitTest(float x, float y) {
    for (auto it = g_hotspots.rbegin(); it != g_hotspots.rend(); ++it) {
        if (x >= it->rect.X && y >= it->rect.Y &&
            x < it->rect.X + it->rect.Width && y < it->rect.Y + it->rect.Height) {
            return it->id;
        }
    }
    return 0;
}

bool Hot(int id) { return id != 0 && (g_hover == id || g_pressed == id); }

// ---------------------------------------------------------------- valores

float ValueOf(Field f) {
    switch (f) {
        case F_SIZE: return g_settings.size;
        case F_WIDTH: return g_settings.width;
        case F_HEIGHT: return g_settings.height;
        case F_BORDER: return static_cast<float>(g_settings.border);
        case F_OPACITY: return static_cast<float>(g_settings.opacity);
        case F_OFFSET_X: return static_cast<float>(g_settings.offsetX);
        case F_OFFSET_Y: return static_cast<float>(g_settings.offsetY);
        default: return 0.0f;
    }
}

void SetValue(Field f, float value) {
    switch (f) {
        case F_SIZE:
            g_settings.size = ClampF(std::round(value * 100.0f) / 100.0f, 0.5f, 2.0f);
            break;
        case F_WIDTH:
            g_settings.width = ClampF(std::round(value * 100.0f) / 100.0f, 0.5f, 2.0f);
            break;
        case F_HEIGHT:
            g_settings.height = ClampF(std::round(value * 100.0f) / 100.0f, 0.5f, 2.0f);
            break;
        case F_BORDER:
            g_settings.border = ClampI(static_cast<int>(std::lround(value)), 0, 6);
            break;
        case F_OPACITY:
            g_settings.opacity = ClampI(static_cast<int>(std::lround(value)), 10, 100);
            break;
        case F_OFFSET_X:
            g_settings.offsetX = ClampI(static_cast<int>(std::lround(value)), -300, 300);
            break;
        case F_OFFSET_Y:
            g_settings.offsetY = ClampI(static_cast<int>(std::lround(value)), -300, 300);
            break;
        default: break;
    }
}

float MinOf(Field f) {
    switch (f) {
        case F_BORDER: return 0.0f;
        case F_OPACITY: return 10.0f;
        case F_OFFSET_X:
        case F_OFFSET_Y: return -300.0f;
        default: return 0.5f;
    }
}

float MaxOf(Field f) {
    switch (f) {
        case F_BORDER: return 6.0f;
        case F_OPACITY: return 100.0f;
        case F_OFFSET_X:
        case F_OFFSET_Y: return 300.0f;
        default: return 2.0f;
    }
}

std::wstring ValueLabel(Field f) {
    wchar_t buffer[64] = {};
    switch (f) {
        case F_SIZE:
        case F_WIDTH:
        case F_HEIGHT:
            swprintf_s(buffer, L"%.2f", ValueOf(f));
            break;
        case F_BORDER:
            swprintf_s(buffer, L"%dpx", g_settings.border);
            break;
        case F_OPACITY:
            swprintf_s(buffer, L"%d%%", g_settings.opacity);
            break;
        case F_OFFSET_X:
            swprintf_s(buffer, L"%d", g_settings.offsetX);
            break;
        case F_OFFSET_Y:
            swprintf_s(buffer, L"%d", g_settings.offsetY);
            break;
        default:
            break;
    }
    return buffer;
}

std::wstring ValueRaw(Field f) {
    wchar_t buffer[64] = {};
    switch (f) {
        case F_BORDER:
            swprintf_s(buffer, L"%d", g_settings.border);
            break;
        case F_OPACITY:
            swprintf_s(buffer, L"%d", g_settings.opacity);
            break;
        case F_OFFSET_X:
            swprintf_s(buffer, L"%d", g_settings.offsetX);
            break;
        case F_OFFSET_Y:
            swprintf_s(buffer, L"%d", g_settings.offsetY);
            break;
        default:
            swprintf_s(buffer, L"%.2f", ValueOf(f));
            break;
    }
    return buffer;
}

std::wstring FieldName(Field f) {
    switch (f) {
        case F_SIZE: return L"Tamanho";
        case F_WIDTH: return L"Largura";
        case F_HEIGHT: return L"Altura";
        case F_BORDER: return L"Borda";
        case F_OPACITY: return L"Opacidade";
        case F_OFFSET_X: return L"Horizontal";
        case F_OFFSET_Y: return L"Vertical";
        default: return L"";
    }
}

// ---------------------------------------------------------------- desenho base

Gdiplus::Color CardColor() { return Hex(Rgb::kCard); }

void DrawCard(Gdiplus::Graphics& g, const Gdiplus::RectF& r, float radius = 16.0f) {
    FillRound(g, r, radius, CardColor());
    StrokeRound(g, Gdiplus::RectF(r.X, r.Y, r.Width, r.Height), radius,
                Hex(Rgb::kBorder), 1.0f);
}

void DrawToggle(Gdiplus::Graphics& g, int id, float x, float y, bool on) {
    const Gdiplus::RectF track(x, y, 44.0f, 24.0f);
    AddHotspot(id, track);
    const bool hot = Hot(id);

    // Switch monocromático: trilho escuro, borda prateada quando ligado.
    Gdiplus::Color trackColor = on ? Hex(0x1A1E24) : Hex(0x14171C);
    Gdiplus::Color borderColor = on ? Hex(0xB8BFC9) : Hex(0x353B44);
    if (hot) {
        trackColor = on ? Hex(0x22262D) : Hex(0x1A1E24);
        borderColor = on ? Hex(0xFFFFFF) : Hex(0x4A505A);
    }
    FillRound(g, track, 8.0f, trackColor);
    StrokeRound(g, track, 8.0f, borderColor, 1.0f);

    const float knobSize = 14.0f;
    const float knobX = on ? x + 44.0f - knobSize - 5.0f : x + 5.0f;
    Gdiplus::Color knobColor = on ? Hex(0xFFFFFF) : Hex(0x6B717A);
    if (hot && !on) knobColor = Hex(0x9AA1AB);
    FillRound(g, Gdiplus::RectF(knobX, y + 5.0f, knobSize, knobSize), 5.0f,
              knobColor);
}

void DrawButton(Gdiplus::Graphics& g, int id, const Gdiplus::RectF& r,
                const std::wstring& label, bool primary = false,
                bool danger = false) {
    AddHotspot(id, r);
    const bool hot = Hot(id);

    Gdiplus::Color fill = primary ? Hex(Rgb::kAccent) : Hex(0x14171C);
    Gdiplus::Color border = primary ? Hex(Rgb::kAccent) : Hex(0x353B44);
    Gdiplus::Color text = primary ? Hex(0x0A0B0D) : Hex(0xE3E7EC);

    if (hot) {
        if (primary) {
            fill = Hex(0xFFFFFF);
            border = Hex(0xFFFFFF);
            text = Hex(0x0A0B0D);
        } else if (danger) {
            fill = Hex(0x2A2F37);
            border = Hex(0x8F96A1);
            text = Hex(0xFFFFFF);
        } else {
            fill = Hex(0x1C2026);
            border = Hex(0x4A505A);
        }
    }

    FillRound(g, r, 10.0f, fill);
    StrokeRound(g, r, 10.0f, border, 1.0f);
    DrawTextUi(g, label, *g_fonts.captionStrong, r, text,
             kTextCenter | kTextVCenter);
}

void DrawSmallButton(Gdiplus::Graphics& g, int id, const Gdiplus::RectF& r,
                     const std::wstring& label, bool danger = false) {
    DrawButton(g, id, r, label, false, danger);
}

void DrawSegment(Gdiplus::Graphics& g, int id, const Gdiplus::RectF& r,
                 const std::wstring& label, bool selected) {
    AddHotspot(id, r);
    const bool hot = Hot(id);
    Gdiplus::Color fill = selected ? Hex(0x262A31) : Gdiplus::Color(0, 0, 0, 0);
    Gdiplus::Color border =
        selected ? Hex(0x7F8794) : Gdiplus::Color(0, 0, 0, 0);
    Gdiplus::Color text = selected ? Hex(Rgb::kText) : Hex(0xAAB1BC);
    if (hot && !selected) {
        fill = Hex(0x1C2026);
        border = Hex(0x353B44);
        text = Hex(0xC9CED6);
    }
    if (fill.GetA() > 0) FillRound(g, r, 10.0f, fill);
    if (border.GetA() > 0) StrokeRound(g, r, 10.0f, border, 1.0f);
    DrawTextUi(g, label, *g_fonts.captionStrong, r, text,
             kTextCenter | kTextVCenter);
}

void DrawChip(Gdiplus::Graphics& g, const Gdiplus::RectF& r,
              const std::wstring& text) {
    FillRound(g, r, 8.0f, Hex(0x0F1114));
    StrokeRound(g, r, 8.0f, Hex(0x2A2F37), 1.0f);
    DrawTextUi(g, text, *g_fonts.caption, r, Hex(0xE3E7EC),
             kTextCenter | kTextVCenter);
}

void DrawPaletteButton(Gdiplus::Graphics& g, int id,
                       const Gdiplus::RectF& button, PaletteTarget target,
                       bool withLabel) {
    AddHotspot(id, button);
    const bool active = g_paletteOpen && g_paletteTarget == target;
    const bool hot = Hot(id) || active;

    const float radius = button.Width >= 36.0f ? 10.0f : 7.0f;
    FillRound(g, button, radius, Hex(0x14171C));
    StrokeRound(g, button, radius, hot ? Hex(0xFFFFFF) : Hex(0x353B44), 1.0f);

    static const int mini[9] = {0, 8, 12, 19, 22, 24, 30, 33, 6};
    const float pad = button.Width * 0.11f;
    const float gap = button.Width * 0.045f;
    const float cellSize = (button.Width - pad * 2.0f - gap * 2.0f) / 3.0f;
    for (int row = 0; row < 3; ++row) {
        for (int col = 0; col < 3; ++col) {
            const Gdiplus::RectF cell(
                button.X + pad + col * (cellSize + gap),
                button.Y + pad + row * (cellSize + gap), cellSize, cellSize);
            const unsigned rgb = kPaletteColors[mini[row * 3 + col]].rgb;
            FillRound(g, cell, cellSize * 0.28f, Hex(rgb));
            const int luma = static_cast<int>(((rgb >> 16) & 0xFF) * 299 +
                                              ((rgb >> 8) & 0xFF) * 587 +
                                              (rgb & 0xFF) * 114) /
                             1000;
            StrokeRound(g, cell, cellSize * 0.28f,
                        luma < 50 ? Hex(0xFFFFFF, 45) : Hex(0x000000, 45), 1.0f);
        }
    }

    if (withLabel) {
        DrawTextUi(g, L"Paleta", *g_fonts.caption,
                   Gdiplus::RectF(button.X + button.Width + 10.0f,
                                  button.Y + (button.Height - 22.0f) / 2.0f,
                                  90, 22),
                   hot ? Hex(0xFFFFFF) : Hex(0x8F96A1), kTextVCenter);
    }
}

void DrawPalettePopover(Gdiplus::Graphics& g) {
    if (!g_paletteOpen || g_page != kPageCrosshair ||
        g_settings.type == kTypeImage) {
        return;
    }

    const bool outline = g_paletteTarget == PaletteTarget::Outline;
    const Gdiplus::RectF panel =
        outline ? Gdiplus::RectF(720, 350, 203, 134)
                : Gdiplus::RectF(355, 268, 203, 134);
    for (int i = 3; i >= 1; --i) {
        FillRound(g, Gdiplus::RectF(panel.X - i * 2.0f,
                                    panel.Y - i * 2.0f + 3.0f,
                                    panel.Width + i * 4.0f,
                                    panel.Height + i * 4.0f),
                  12.0f + i, Hex(0x000000, 24));
    }
    FillRound(g, panel, 12.0f, Hex(0x14171C));
    StrokeRound(g, panel, 12.0f, Hex(0x3A404A), 1.0f);
    AddHotspot(ID_PALETTE_PANEL, panel);

    const float gridX = panel.X + 12.0f;
    const float gridY = panel.Y + 12.0f;
    const Gdiplus::Color chosen =
        outline ? g_settings.outlineColor : g_settings.color;
    const int selectedR = chosen.GetR();
    const int selectedG = chosen.GetG();
    const int selectedB = chosen.GetB();

    for (int i = 0; i < kPaletteColorCount; ++i) {
        const int col = i % kPaletteColumns;
        const int row = i / kPaletteColumns;
        const Gdiplus::RectF cell(gridX + col * 23.0f, gridY + row * 23.0f,
                                  18.0f, 18.0f);
        AddHotspot(ID_SWATCH_FIRST + i,
                   Gdiplus::RectF(cell.X - 2, cell.Y - 2, 22, 22));

        const unsigned rgb = kPaletteColors[i].rgb;
        const int r = static_cast<int>((rgb >> 16) & 0xFF);
        const int gC = static_cast<int>((rgb >> 8) & 0xFF);
        const int b = static_cast<int>(rgb & 0xFF);
        const int luma = (r * 299 + gC * 587 + b * 114) / 1000;
        const bool selected = r == selectedR && gC == selectedG && b == selectedB;

        FillRound(g, cell, 4.0f, Hex(rgb));
        StrokeRound(g, cell, 4.0f,
                    luma < 50 ? Hex(0xFFFFFF, 60) : Hex(0x000000, 55), 1.0f);

        if (selected) {
            StrokeRound(g, Gdiplus::RectF(cell.X - 3, cell.Y - 3, 24, 24), 6.0f,
                        Hex(0xFFFFFF), 2.0f);
            const Gdiplus::Color check =
                luma < 128 ? Hex(0xFFFFFF) : Hex(0x000000);
            Gdiplus::Pen tick(check, 2.0f);
            tick.SetLineCap(Gdiplus::LineCapRound, Gdiplus::LineCapRound,
                            Gdiplus::DashCapRound);
            const Gdiplus::PointF points[] = {
                Gdiplus::PointF(cell.X + 4.5f, cell.Y + 9.0f),
                Gdiplus::PointF(cell.X + 7.5f, cell.Y + 12.0f),
                Gdiplus::PointF(cell.X + 13.5f, cell.Y + 5.5f)};
            g.DrawLines(&tick, points, 3);
        } else if (Hot(ID_SWATCH_FIRST + i)) {
            StrokeRound(g, cell, 4.0f, Hex(0xFFFFFF), 1.0f);
        }
    }
}

void DrawNavIcon(Gdiplus::Graphics& g, int kind, const Gdiplus::RectF& r,
                 const Gdiplus::Color& color) {
    Gdiplus::Pen pen(color, 1.5f);
    pen.SetLineCap(Gdiplus::LineCapRound, Gdiplus::LineCapRound,
                   Gdiplus::DashCapRound);
    const float cx = r.X + r.Width / 2.0f;
    const float cy = r.Y + r.Height / 2.0f;

    if (kind == 0) {  // mira
        g.DrawEllipse(&pen, cx - 6.5f, cy - 6.5f, 13.0f, 13.0f);
        g.DrawLine(&pen, cx, r.Y + 1, cx, r.Y + 4.5f);
        g.DrawLine(&pen, cx, r.Y + r.Height - 4.5f, cx, r.Y + r.Height - 1);
        g.DrawLine(&pen, r.X + 1, cy, r.X + 4.5f, cy);
        g.DrawLine(&pen, r.X + r.Width - 4.5f, cy, r.X + r.Width - 1, cy);
        Gdiplus::SolidBrush fill(color);
        g.FillEllipse(&fill, cx - 1.5f, cy - 1.5f, 3.0f, 3.0f);
    } else if (kind == 1) {  // imagem
        Gdiplus::GraphicsPath frame;
        const float d = 4.0f;
        frame.AddArc(r.X + 2, r.Y + 3, d, d, 180, 90);
        frame.AddArc(r.X + 16 - d, r.Y + 3, d, d, 270, 90);
        frame.AddArc(r.X + 16 - d, r.Y + 15 - d, d, d, 0, 90);
        frame.AddArc(r.X + 2, r.Y + 15 - d, d, d, 90, 90);
        frame.CloseFigure();
        g.DrawPath(&pen, &frame);
        Gdiplus::SolidBrush fill(color);
        g.FillEllipse(&fill, r.X + 5.0f, r.Y + 6.0f, 2.2f, 2.2f);
        Gdiplus::PointF mountain[] = {Gdiplus::PointF(r.X + 4, r.Y + 14),
                                      Gdiplus::PointF(r.X + 8, r.Y + 9),
                                      Gdiplus::PointF(r.X + 11, r.Y + 12),
                                      Gdiplus::PointF(r.X + 12.5f, r.Y + 10.5f),
                                      Gdiplus::PointF(r.X + 15, r.Y + 14)};
        g.DrawLines(&pen, mountain, 5);
    } else if (kind == 2) {  // resetar
        g.DrawArc(&pen, cx - 6.5f, cy - 6.5f, 13.0f, 13.0f, -45.0f, 300.0f);
        Gdiplus::PointF arrow[] = {Gdiplus::PointF(cx + 3.5f, cy - 8.5f),
                                   Gdiplus::PointF(cx + 8.5f, cy - 6.5f),
                                   Gdiplus::PointF(cx + 4.0f, cy - 3.0f)};
        Gdiplus::SolidBrush arrowBrush(color);
        g.FillPolygon(&arrowBrush, arrow, 3);
    } else {  // sobre
        g.DrawEllipse(&pen, cx - 6.5f, cy - 6.5f, 13.0f, 13.0f);
        g.DrawLine(&pen, cx, cy - 1.5f, cx, cy + 4.5f);
        Gdiplus::SolidBrush dot(color);
        g.FillEllipse(&dot, cx - 1.2f, cy - 5.4f, 2.4f, 2.4f);
    }
}

void DrawBookmarkIcon(Gdiplus::Graphics& g, const Gdiplus::RectF& r,
                      const Gdiplus::Color& color) {
    Gdiplus::Pen pen(color, 1.5f);
    Gdiplus::GraphicsPath path;
    path.AddLine(r.X + 3, r.Y + 1, r.X + 13, r.Y + 1);
    path.AddLine(r.X + 13, r.Y + 1, r.X + 13, r.Y + 16);
    path.AddLine(r.X + 13, r.Y + 16, r.X + 8, r.Y + 12);
    path.AddLine(r.X + 8, r.Y + 12, r.X + 3, r.Y + 16);
    path.CloseFigure();
    g.DrawPath(&pen, &path);
}

void DrawHeader(Gdiplus::Graphics& g) {
    DrawTextUi(g, kPageTitles[g_page], *g_fonts.title,
             Gdiplus::RectF(kPageX, 45, 480, 38), Hex(Rgb::kText),
             kTextVCenter);
    DrawTextUi(g, kPageSubs[g_page], *g_fonts.caption,
             Gdiplus::RectF(kPageX, 88, 520, 18), Hex(Rgb::kMuted),
             kTextVCenter);

    const Gdiplus::RectF profiles(781, 50, 92, 30);
    AddHotspot(ID_PROFILES, profiles);
    {
        Gdiplus::Color fill = Hot(ID_PROFILES) ? Hex(0x1C2026) : Hex(0x14171C);
        Gdiplus::Color border = Hot(ID_PROFILES) ? Hex(0x4A505A) : Hex(0x353B44);
        FillRound(g, profiles, 10.0f, fill);
        StrokeRound(g, profiles, 10.0f, border, 1.0f);
        DrawBookmarkIcon(g, Gdiplus::RectF(profiles.X + 12, profiles.Y + 8, 16, 16),
                         Hex(0xC9CED6));
        DrawTextUi(g, L"Perfis", *g_fonts.caption,
                 Gdiplus::RectF(profiles.X + 34, profiles.Y, 52, profiles.Height),
                 Hex(0xF2F4F7), kTextLeft | kTextVCenter);
    }

    const Gdiplus::RectF minButton(913, 50, 30, 30);
    AddHotspot(ID_MINIMIZE, minButton);
    if (Hot(ID_MINIMIZE)) FillRound(g, minButton, 10.0f, Hex(0x1C2026));
    {
        Gdiplus::Pen pen(Hex(Hot(ID_MINIMIZE) ? 0xE3E7EC : 0xA6ADB8), 1.6f);
        g.DrawLine(&pen, minButton.X + 10, minButton.Y + 15,
                   minButton.X + 20, minButton.Y + 15);
    }

    const Gdiplus::RectF closeButton(951, 50, 30, 30);
    AddHotspot(ID_CLOSE, closeButton);
    if (Hot(ID_CLOSE)) FillRound(g, closeButton, 10.0f, Hex(0x2A2F37));
    {
        const Gdiplus::Color c = Hex(Hot(ID_CLOSE) ? 0xFFFFFF : 0xA6ADB8);
        Gdiplus::Pen pen(c, 1.6f);
        g.DrawLine(&pen, closeButton.X + 10, closeButton.Y + 10,
                   closeButton.X + 20, closeButton.Y + 20);
        g.DrawLine(&pen, closeButton.X + 20, closeButton.Y + 10,
                   closeButton.X + 10, closeButton.Y + 20);
    }
}

void DrawSidebar(Gdiplus::Graphics& g) {
    DrawBrandLogo(g, Gdiplus::RectF(16, 40, 44, 44), 1.0f, 1.0f);
    DrawTextUi(g, L"Ntfd Crosshair", *g_fonts.logoTitle,
             Gdiplus::RectF(66, 47, 170, 20), Hex(0xF2F4F7), kTextVCenter);
    DrawTextUi(g, L"by: Not Found Community", *g_fonts.logoSub,
             Gdiplus::RectF(66, 67, 175, 14), Hex(0x737A85), kTextVCenter);

    for (int i = 0; i < 4; ++i) {
        const Gdiplus::RectF item(8, 122.0f + i * 45.0f, 215, 38);
        const int id = ID_NAV_MIRA + i;
        AddHotspot(id, item);
        const bool active = g_page == i;
        const bool hot = Hot(id);

        if (active) {
            FillRound(g, item, 12.0f, Hex(Rgb::kNavActive));
            StrokeRound(g, item, 12.0f, Hex(Rgb::kNavBorder), 1.25f);
        } else if (hot) {
            FillRound(g, item, 12.0f, Hex(0x171A1F));
        }

        const Gdiplus::Color iconColor =
            active ? Hex(0xF2F4F7) : Hex(0x8F96A1);
        DrawNavIcon(g, i, Gdiplus::RectF(item.X + 14, item.Y + 10, 18, 18),
                    iconColor);
        DrawTextUi(g, kNavLabels[i], *g_fonts.nav,
                 Gdiplus::RectF(item.X + 50, item.Y, item.Width - 58, item.Height),
                 active ? Hex(0xFFFFFF) : Hex(0xC9CED6), kTextVCenter);
    }
}

// ---------------------------------------------------------------- controles

void DrawToggleRow(Gdiplus::Graphics& g, int id, float x, float y,
                   const std::wstring& title, const std::wstring& desc,
                   bool on, float textWidth) {
    AddHotspot(id, Gdiplus::RectF(x, y - 4, 56 + textWidth, 44));
    DrawToggle(g, id, x, y, on);
    DrawTextUi(g, title, *g_fonts.bodyStrong,
             Gdiplus::RectF(x + 58, y - 4, textWidth, 18), Hex(0xF2F4F7),
             kTextVCenter);
    DrawTextUi(g, desc, *g_fonts.caption,
             Gdiplus::RectF(x + 58, y + 14, textWidth, 16), Hex(0x8F96A1),
             kTextVCenter);
}

void DrawSectionTitle(Gdiplus::Graphics& g, float x, float y,
                      const std::wstring& text) {
    DrawTextUi(g, text, *g_fonts.bodyStrong, Gdiplus::RectF(x, y, 400, 20),
             Hex(0xE3E7EC), kTextVCenter);
}

void DrawSliderRow(Gdiplus::Graphics& g, Field f, const RowGeom& geom,
                   float y) {
    const float t = (ValueOf(f) - MinOf(f)) / (MaxOf(f) - MinOf(f));

    DrawTextUi(g, FieldName(f), *g_fonts.caption,
             Gdiplus::RectF(geom.labelX, y - 9, geom.trackX - geom.labelX - 10, 18),
             Hex(0xAAB1BC), kTextVCenter);

    g_trackRects[f] = Gdiplus::RectF(geom.trackX, y - 3, geom.trackW, 6);
    AddHotspot(ID_SLIDER_FIRST + static_cast<int>(f),
               Gdiplus::RectF(geom.trackX - 8, y - 14, geom.trackW + 16, 28));

    FillRound(g, Gdiplus::RectF(geom.trackX, y - 3, geom.trackW, 6), 3.0f,
              Hex(0x24282F));
    if (t > 0.0f) {
        FillRound(g, Gdiplus::RectF(geom.trackX, y - 3, geom.trackW * t, 6),
                  3.0f, Hex(Rgb::kAccent));
    }

    const float knobX = geom.trackX + geom.trackW * ClampF(t, 0.0f, 1.0f);
    const bool knobHot =
        Hot(ID_SLIDER_FIRST + static_cast<int>(f)) || g_dragField == f;
    const float thumbSize = knobHot ? 18.0f : 16.0f;
    const Gdiplus::RectF thumb(knobX - thumbSize / 2.0f,
                               y - thumbSize / 2.0f, thumbSize, thumbSize);

    Gdiplus::SolidBrush shadow(Hex(0x000000, knobHot ? 80 : 50));
    g.FillEllipse(&shadow, thumb.X - 1.0f, thumb.Y + 1.0f, thumb.Width + 2.0f,
                  thumb.Height + 2.0f);
    FillRound(g, thumb, 5.0f, Hex(0xF2F4F7));
    StrokeRound(g, thumb, 5.0f, Hex(0x0A0B0D, 150), 1.0f);

    g_valueRects[f] = Gdiplus::RectF(geom.boxX, y - 11, geom.boxW, 22);
    AddHotspot(ID_VALUE_FIRST + static_cast<int>(f), g_valueRects[f]);
    FillRound(g, g_valueRects[f], 7.0f, Hex(0x0F1114));
    StrokeRound(g, g_valueRects[f], 7.0f,
                Hot(ID_VALUE_FIRST + static_cast<int>(f)) ? Hex(0x4A505A) : Hex(0x2A2F37), 1.0f);
    DrawTextUi(g, ValueLabel(f), *g_fonts.value, g_valueRects[f],
             Hex(0xE3E7EC), kTextCenter | kTextVCenter);
}

void DrawMiraPage(Gdiplus::Graphics& g) {
    const Gdiplus::RectF card(kPageX, 124, kPageW, 208);
    DrawCard(g, card);

    DrawToggleRow(g, ID_TOGGLE_ENABLED, 301, 152, L"Mira personalizada",
                  g_settings.showOnlyWithFiveM
                      ? L"Mostra a mira somente dentro do FiveM."
                      : L"Mostra a mira também fora do FiveM.",
                  g_settings.enabled, 360);

    // Prévia
    DrawTextUi(g, L"Prévia", *g_fonts.captionStrong,
             Gdiplus::RectF(789, 138, 140, 16), Hex(0xB0B7C1), kTextVCenter);
    const Gdiplus::RectF preview(789, 158, 140, 120);
    FillRound(g, preview, 12.0f, Hex(0x070809));
    StrokeRound(g, preview, 12.0f, Hex(0x262B33), 1.0f);
    {
        Gdiplus::GraphicsState state = g.Save();
        Gdiplus::GraphicsPath clip;
        clip.AddRectangle(preview);
        g.SetClip(&clip);
        DrawCrosshair(g, Gdiplus::PointF(preview.X + preview.Width / 2.0f,
                                         preview.Y + preview.Height / 2.0f),
                      g_settings, 1.0f, 1.8f);
        g.Restore(state);
    }
    if (!g_settings.enabled) {
        DrawTextUi(g, L"desativada", *g_fonts.tiny,
                 Gdiplus::RectF(preview.X, preview.Y + 96, preview.Width, 16),
                 Hex(0x737A85), kTextCenter | kTextVCenter);
    } else if (g_settings.type == kTypeImage && !GetCrosshairImage()) {
        DrawTextUi(g, L"importe uma imagem", *g_fonts.tiny,
                 Gdiplus::RectF(preview.X, preview.Y + 96, preview.Width, 16),
                 Hex(0x737A85), kTextCenter | kTextVCenter);
    }

    // Tipo
    DrawTextUi(g, L"Tipo", *g_fonts.caption,
             Gdiplus::RectF(301, 199, 50, 30), Hex(0xB8BFC9), kTextVCenter);
    DrawSegment(g, ID_TYPE_DOT, Gdiplus::RectF(333, 201, 64, 30), L"Ponto",
                g_settings.type == kTypeDot);
    DrawSegment(g, ID_TYPE_CROSS, Gdiplus::RectF(401, 201, 64, 30), L"Cruz",
                g_settings.type == kTypeCross);
    DrawSegment(g, ID_TYPE_IMAGE, Gdiplus::RectF(469, 201, 76, 30), L"Imagem",
                g_settings.type == kTypeImage);

    if (g_settings.type == kTypeImage) {
        DrawTextUi(g, L"Imagem da mira", *g_fonts.caption,
                 Gdiplus::RectF(301, 240, 120, 22), Hex(0xB8BFC9),
                 kTextVCenter);
        DrawSmallButton(g, ID_IMPORT_IMAGE, Gdiplus::RectF(301, 268, 128, 30),
                        L"Importar imagem");
        DrawSmallButton(g, ID_REMOVE_IMAGE, Gdiplus::RectF(437, 268, 94, 30),
                        L"Remover", true);
        DrawTextUi(g,
                 g_settings.imagePath.empty()
                     ? L"Nenhuma imagem selecionada."
                     : FileNameOf(g_settings.imagePath),
                 *g_fonts.tiny, Gdiplus::RectF(543, 270, 260, 26),
                 Hex(0x8F96A1), kTextVCenter | kTextEllipsis);
    } else {
        // Cor da mira / borda
        DrawTextUi(g, L"Cor da mira", *g_fonts.caption,
                 Gdiplus::RectF(301, 240, 72, 22), Hex(0xB8BFC9),
                 kTextVCenter);
        wchar_t hex[16] = {};
        swprintf_s(hex, L"#%02X%02X%02X", g_settings.color.GetR(),
                   g_settings.color.GetG(), g_settings.color.GetB());
        DrawChip(g, Gdiplus::RectF(372, 239, 66, 22), hex);
        DrawTextUi(g, L"Borda", *g_fonts.caption,
                 Gdiplus::RectF(452, 240, 44, 22), Hex(0xB8BFC9),
                 kTextVCenter);
        AddHotspot(ID_OUTLINE_TOGGLE, Gdiplus::RectF(518, 234, 54, 32));
        DrawToggle(g, ID_OUTLINE_TOGGLE, 522, 238, g_settings.outline);

        DrawPaletteButton(g, ID_PALETTE_BUTTON,
                          Gdiplus::RectF(301, 268, 44, 44),
                          PaletteTarget::Crosshair, true);
    }

    // Tamanho e posição
    DrawSectionTitle(g, kPageX, 344, L"Tamanho e posição");

    const Gdiplus::RectF left(kPageX, 368, 328, 156);
    const Gdiplus::RectF right(617, 368, 328, 156);
    DrawCard(g, left, 16.0f);
    DrawCard(g, right, 16.0f);

    DrawTextUi(g, L"DIMENSÕES", *g_fonts.tinyStrong,
             Gdiplus::RectF(301, 380, 250, 14), Hex(0x858C96), kTextVCenter);
    DrawTextUi(g, L"APARÊNCIA E POSIÇÃO", *g_fonts.tinyStrong,
             Gdiplus::RectF(641, 380, 250, 14), Hex(0x858C96), kTextVCenter);

    DrawSliderRow(g, F_SIZE, kRowsLeft, 412);
    DrawSliderRow(g, F_WIDTH, kRowsLeft, 444);
    DrawSliderRow(g, F_HEIGHT, kRowsLeft, 476);
    DrawSliderRow(g, F_BORDER, kRowsLeft, 508);

    DrawSliderRow(g, F_OPACITY, kRowsRight, 412);
    DrawSliderRow(g, F_OFFSET_X, kRowsRight, 444);
    DrawSliderRow(g, F_OFFSET_Y, kRowsRight, 476);

    DrawTextUi(g, L"Cor da borda", *g_fonts.caption,
             Gdiplus::RectF(641, 494, 74, 28), Hex(0xAAB1BC), kTextVCenter);
    if (g_settings.type != kTypeImage) {
        DrawPaletteButton(g, ID_PALETTE_BORDER_BUTTON,
                          Gdiplus::RectF(720, 493, 28, 28),
                          PaletteTarget::Outline, true);
    }

    // Comportamento: esconder ao mirar/atirar (opcional).
    DrawSectionTitle(g, kPageX, 540, L"Comportamento");
    const Gdiplus::RectF behaviorCard(kPageX, 564, kPageW, 66);
    DrawCard(g, behaviorCard);
    DrawToggleRow(g, ID_TOGGLE_HIDE_AIM, 301, 586,
                  L"Ocultar ao mirar/atirar",
                  L"Some enquanto M1 (atirar) ou M2 (mirar) estiver pressionado.",
                  g_settings.hideWhenAiming, 540);
}

void DrawBannerPage(Gdiplus::Graphics& g) {
    const Gdiplus::RectF card(kPageX, 124, kPageW, 200);
    DrawCard(g, card);

    DrawTextUi(g, L"Fundo do aplicativo", *g_fonts.h2,
             Gdiplus::RectF(301, 142, 400, 20), Hex(0xF2F4F7), kTextVCenter);
    DrawTextUi(g, L"Importe uma imagem de wallpaper para o fundo do aplicativo.",
             *g_fonts.caption, Gdiplus::RectF(301, 164, 460, 18),
             Hex(0x8F96A1), kTextVCenter);

    DrawButton(g, ID_IMPORT_WALLPAPER, Gdiplus::RectF(301, 198, 140, 32),
               L"Importar wallpaper");
    DrawButton(g, ID_REMOVE_WALLPAPER, Gdiplus::RectF(453, 198, 122, 32),
               L"Remover imagem", false, true);

    const std::wstring status =
        g_settings.wallpaperPath.empty()
            ? L"Sem imagem — usando o fundo padrão."
            : L"Imagem atual: " + FileNameOf(g_settings.wallpaperPath);
    DrawTextUi(g, status, *g_fonts.caption,
             Gdiplus::RectF(301, 246, 470, 20), Hex(0x9AA1AB),
             kTextVCenter | kTextEllipsis);
}

void DrawResetPage(Gdiplus::Graphics& g) {
    const Gdiplus::RectF card(kPageX, 124, kPageW, 150);
    DrawCard(g, card);

    DrawTextUi(g, L"Restaurar configurações", *g_fonts.h2,
             Gdiplus::RectF(301, 142, 400, 20), Hex(0xF2F4F7), kTextVCenter);
    DrawTextUi(g, L"Volta todas as opções da mira e do fundo para o padrão.",
             *g_fonts.caption, Gdiplus::RectF(301, 164, 470, 18),
             Hex(0x8F96A1), kTextVCenter);

    DrawButton(g, ID_RESET_DEFAULTS, Gdiplus::RectF(301, 198, 126, 32),
               L"Restaurar padrões", false, true);
}

void DrawAboutPage(Gdiplus::Graphics& g) {
    const UpdateInfo info = GetUpdateInfo();

    const Gdiplus::RectF infoCard(kPageX, 124, kPageW, 142);
    DrawCard(g, infoCard);
    DrawTextUi(g, L"Ntfd Crosshair", *g_fonts.h2,
               Gdiplus::RectF(301, 142, 400, 22), Hex(0xF2F4F7), kTextVCenter);
    DrawTextUi(g, L"Overlay de mira fixa para FiveM em janela ou borderless.",
               *g_fonts.caption, Gdiplus::RectF(301, 168, 520, 18),
               Hex(0x8F96A1), kTextVCenter);
    const std::wstring versionText = std::wstring(L"Versão v") + kAppVersion;
    DrawChip(g, Gdiplus::RectF(301, 198, 128, 26), versionText);
    DrawButton(g, ID_OPEN_REPO, Gdiplus::RectF(301, 232, 176, 30),
               L"Abrir repositório", false, false);
    AddHotspot(ID_OPEN_REPO, Gdiplus::RectF(493, 232, 420, 30));
    DrawTextUi(g, kRepoUrl, *g_fonts.caption,
               Gdiplus::RectF(493, 232, 420, 30), Hex(0x7AB8FF),
               kTextLeft | kTextVCenter | kTextEllipsis);

    const Gdiplus::RectF updateCard(kPageX, 280, kPageW, 210);
    DrawCard(g, updateCard);
    DrawTextUi(g, L"Atualizações", *g_fonts.h2,
               Gdiplus::RectF(301, 298, 400, 22), Hex(0xF2F4F7), kTextVCenter);

    std::wstring status;
    Gdiplus::Color statusColor = Hex(0xE3E7EC);
    std::wstring detail;
    switch (info.status) {
        case UpdateStatus::Idle:
        case UpdateStatus::Checking:
            status = L"Verificando atualizações...";
            statusColor = Hex(0xAAB1BC);
            detail = L"A verificação acontece automaticamente ao abrir o app.";
            break;
        case UpdateStatus::UpToDate:
            status = std::wstring(L"Você está na versão mais recente (v") +
                     kAppVersion + L").";
            detail = L"O Ntfd Crosshair está atualizado.";
            break;
        case UpdateStatus::Available:
            status = std::wstring(L"Nova versão v") + info.version +
                     L" disponível.";
            statusColor = Hex(0x7AB8FF);
            detail = L"Baixe a nova versão para continuar recebendo melhorias.";
            break;
        case UpdateStatus::Downloading:
            status = std::wstring(L"Baixando atualização v") + info.version +
                     L"...";
            statusColor = Hex(0xAAB1BC);
            detail =
                L"Aguarde enquanto o instalador é baixado e verificado.";
            break;
        case UpdateStatus::Ready:
            status = std::wstring(L"Atualização v") + info.version +
                     L" pronta para instalar.";
            detail =
                L"O instalador foi baixado e verificado (SHA-256). Ao instalar, o app será fechado.";
            break;
        case UpdateStatus::Error:
            status = info.error.empty()
                         ? L"Não foi possível verificar atualizações."
                         : info.error;
            statusColor = Hex(0xFF8A8A);
            detail =
                L"Tente novamente mais tarde. O app continua funcionando normalmente.";
            break;
        default:
            status = L"Verificando atualizações...";
            break;
    }
    DrawTextUi(g, status, *g_fonts.body, Gdiplus::RectF(301, 330, 600, 24),
               statusColor, kTextVCenter);
    DrawTextUi(g, detail, *g_fonts.caption,
               Gdiplus::RectF(301, 360, 600, 38), Hex(0x8F96A1),
               kTextVCenter | kTextWrap);

    DrawButton(g, ID_CHECK_UPDATES, Gdiplus::RectF(301, 414, 174, 32),
               L"Verificar novamente", false, false);
    if (info.status == UpdateStatus::Ready) {
        DrawButton(g, ID_INSTALL_UPDATE, Gdiplus::RectF(489, 414, 174, 32),
                   L"Instalar atualização", true, false);
    } else if (info.status == UpdateStatus::Available) {
        DrawButton(g, ID_INSTALL_UPDATE, Gdiplus::RectF(489, 414, 174, 32),
                   L"Baixar atualização", true, false);
    }
}

void DrawToast(Gdiplus::Graphics& g) {
    if (g_toast.empty() || GetTickCount64() >= g_toastUntil) return;

    Gdiplus::RectF measure;
    Gdiplus::StringFormat format;
    format.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
    g.MeasureString(g_toast.c_str(), static_cast<INT>(g_toast.size()),
                    g_fonts.caption.get(), Gdiplus::RectF(0, 0, 600, 40), &format,
                    &measure);

    const float width = measure.Width + 34.0f;
    const Gdiplus::RectF box((kWinW - width) / 2.0f, kWinH - 38.0f, width, 30);
    FillRound(g, box, 10.0f, Hex(0x1A1D22));
    StrokeRound(g, box, 10.0f, Hex(0x4A505A), 1.0f);
    DrawTextUi(g, g_toast, *g_fonts.caption, box, Hex(0xE3E7EC),
             kTextCenter | kTextVCenter);
}

// ---------------------------------------------------------------- fundo

void DrawCoverImage(Gdiplus::Graphics& g, Gdiplus::Image* image,
                    const Gdiplus::RectF& area) {
    if (!image) return;
    const float scale = std::max(area.Width / image->GetWidth(),
                                 area.Height / image->GetHeight());
    const float w = image->GetWidth() * scale;
    const float h = image->GetHeight() * scale;
    g.DrawImage(image, Gdiplus::RectF(area.X + (area.Width - w) / 2.0f,
                                      area.Y + (area.Height - h) / 2.0f, w, h));
}

void DrawBackground(Gdiplus::Graphics& g) {
    Gdiplus::SolidBrush baseBrush(Hex(Rgb::kContent));
    g.FillRectangle(&baseBrush, Gdiplus::RectF(-4, -4, kWinW + 8, kWinH + 8));

    Gdiplus::Image* wallpaper = GetWallpaper();
    if (wallpaper) {
        DrawCoverImage(g, wallpaper, Gdiplus::RectF(0, 0, kWinW, kWinH));
        Gdiplus::SolidBrush dim(Hex(0x08090B, 168));
        g.FillRectangle(&dim, Gdiplus::RectF(0, 0, kWinW, kWinH));
    }

    // Sidebar
    Gdiplus::SolidBrush sidebar(Hex(Rgb::kSidebar, wallpaper ? 210 : 255));
    g.FillRectangle(&sidebar, Gdiplus::RectF(0, 0, kSidebarW, kWinH));

    // Conteúdo: gradiente sutil.
    const Gdiplus::RectF content(kSidebarW, 0, kWinW - kSidebarW, kWinH);
    if (wallpaper) {
        Gdiplus::SolidBrush contentOverlay(Hex(Rgb::kContent, 190));
        g.FillRectangle(&contentOverlay, content);
    } else {
        Gdiplus::LinearGradientBrush gradient(
            content, Hex(0x15181D), Hex(0x0E1013),
            Gdiplus::LinearGradientModeVertical);
        g.FillRectangle(&gradient, content);
    }

    Gdiplus::Pen divider(Hex(0x262B33), 1.0f);
    g.DrawLine(&divider, static_cast<Gdiplus::REAL>(kSidebarW) + 0.5f, 0.0f,
               static_cast<Gdiplus::REAL>(kSidebarW) + 0.5f,
               static_cast<Gdiplus::REAL>(kWinH));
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
    for (auto& rect : g_valueRects) rect = Gdiplus::RectF();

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

        switch (g_page) {
            case kPageCrosshair: DrawMiraPage(g); break;
            case kPageBanner: DrawBannerPage(g); break;
            case kPageReset: DrawResetPage(g); break;
            case kPageAbout: DrawAboutPage(g); break;
            default: break;
        }

        DrawPalettePopover(g);
        DrawToast(g);
    }

    BitBlt(screen, 0, 0, width, height, mem, 0, 0, SRCCOPY);

    SelectObject(mem, oldBitmap);
    DeleteObject(dib);
    DeleteDC(mem);
    ReleaseDC(hwnd, screen);
}

// ---------------------------------------------------------------- edição inline

void CommitValueEdit(bool apply);

LRESULT CALLBACK ValueEditProc(HWND hwnd, UINT message, WPARAM wParam,
                               LPARAM lParam) {
    switch (message) {
        case WM_KEYDOWN:
            if (wParam == VK_RETURN) {
                CommitValueEdit(true);
                return 0;
            }
            if (wParam == VK_ESCAPE) {
                CommitValueEdit(false);
                return 0;
            }
            break;
        case WM_KILLFOCUS:
            CommitValueEdit(true);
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

void EnsureEditResources() {
    if (!g_editBrush) {
        g_editBrush = CreateSolidBrush(RGB(15, 17, 20));
    }
    if (!g_editFont) {
        const int dpi = GetDpiForWindow(g_main);
        g_editFont = CreateFontW(-MulDiv(11, dpi, 96), 0, 0, 0, FW_NORMAL, FALSE,
                                 FALSE, FALSE, DEFAULT_CHARSET,
                                 OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                 CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE,
                                 L"Segoe UI");
    }
}

void BeginValueEdit(Field field) {
    if (g_valueEdit) CommitValueEdit(true);
    if (field < 0 || field >= F_COUNT) return;
    const Gdiplus::RectF logical = g_valueRects[field];
    if (logical.Width <= 0) return;

    EnsureEditResources();
    const int x = static_cast<int>(std::lround(logical.X * g_scale)) + 3;
    const int y = static_cast<int>(std::lround(logical.Y * g_scale)) + 3;
    const int w = static_cast<int>(std::lround(logical.Width * g_scale)) - 6;
    const int h = static_cast<int>(std::lround(logical.Height * g_scale)) - 6;

    g_editField = field;
    g_valueEdit = CreateWindowExW(
        0, L"EDIT", ValueRaw(field).c_str(),
        WS_CHILD | WS_VISIBLE | ES_CENTER | ES_AUTOHSCROLL, x, y, w, h, g_main,
        nullptr, g_hInst, nullptr);
    if (!g_valueEdit) return;
    SendMessageW(g_valueEdit, WM_SETFONT, reinterpret_cast<WPARAM>(g_editFont),
                 TRUE);
    SendMessageW(g_valueEdit, EM_LIMITTEXT, 12, 0);
    g_oldEditProc = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(
        g_valueEdit, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(ValueEditProc)));
    SetFocus(g_valueEdit);
    SendMessageW(g_valueEdit, EM_SETSEL, 0, -1);
}

void CommitValueEdit(bool apply) {
    if (!g_valueEdit || g_committingEdit) return;
    g_committingEdit = true;

    wchar_t buffer[64] = {};
    GetWindowTextW(g_valueEdit, buffer, 64);
    std::wstring text(buffer);
    for (wchar_t& ch : text) {
        if (ch == L',') ch = L'.';
    }

    if (apply && !text.empty() && g_editField >= 0) {
        wchar_t* end = nullptr;
        const double parsed = wcstod(text.c_str(), &end);
        if (end != text.c_str()) {
            SetValue(static_cast<Field>(g_editField),
                     static_cast<float>(parsed));
            ApplySettings(true);
        }
    }

    HWND edit = g_valueEdit;
    g_valueEdit = nullptr;
    g_editField = -1;
    DestroyWindow(edit);
    g_committingEdit = false;
    SetFocus(g_main);
    InvalidateRect(g_main, nullptr, FALSE);
}

// ---------------------------------------------------------------- ações

void ShowToastImpl(const std::wstring& text) {
    g_toast = text;
    g_toastUntil = GetTickCount64() + 2800;
    InvalidateRect(g_main, nullptr, FALSE);
}

bool PickImageFile(std::wstring& outPath) {
    IFileOpenDialog* dialog = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_FileOpenDialog, nullptr,
                                  CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog));
    if (FAILED(hr) || !dialog) return false;

    DWORD options = 0;
    dialog->GetOptions(&options);
    dialog->SetOptions(options | FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST |
                       FOS_PATHMUSTEXIST);
    const COMDLG_FILTERSPEC filters[] = {
        {L"Imagens", L"*.png;*.jpg;*.jpeg;*.bmp;*.gif"},
        {L"Todos os arquivos", L"*.*"}};
    dialog->SetFileTypes(2, filters);
    dialog->SetTitle(L"Escolher imagem");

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
    ApplySettings(false);
    if (!GetWallpaper()) {
        g_settings.wallpaperPath = previous;
        ApplySettings(true);
        ShowToastImpl(L"Não foi possível abrir essa imagem.");
        return;
    }
    SaveSettings();
    ShowToastImpl(L"Wallpaper atualizado.");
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
        ShowToastImpl(L"Não foi possível abrir essa imagem.");
        return;
    }
    g_settings.type = kTypeImage;
    ApplySettings(true);
    ShowToastImpl(L"Imagem da mira atualizada.");
}

void Activate(int id) {
    if (id >= ID_NAV_MIRA && id <= ID_NAV_SOBRE) {
        g_paletteOpen = false;
        g_page = id - ID_NAV_MIRA;
        InvalidateRect(g_main, nullptr, FALSE);
        return;
    }
    if (id >= ID_SWATCH_FIRST && id < ID_SWATCH_LAST) {
        const int index = id - ID_SWATCH_FIRST;
        if (index >= 0 && index < kPaletteColorCount) {
            if (g_paletteTarget == PaletteTarget::Outline) {
                g_settings.outlineColor = Hex(kPaletteColors[index].rgb);
            } else {
                g_settings.color = Hex(kPaletteColors[index].rgb);
            }
            g_paletteOpen = false;
            ApplySettings(true);
        }
        return;
    }
    if (id >= ID_SLIDER_FIRST && id < ID_SLIDER_FIRST + static_cast<int>(F_COUNT)) {
        return;
    }
    if (id >= ID_VALUE_FIRST && id < ID_VALUE_FIRST + static_cast<int>(F_COUNT)) {
        BeginValueEdit(static_cast<Field>(id - ID_VALUE_FIRST));
        return;
    }

    switch (id) {
        case ID_PROFILES:
            ShowProfilesDialog();
            break;
        case ID_MINIMIZE:
            ShowWindow(g_main, SW_MINIMIZE);
            break;
        case ID_CLOSE:
            PostMessageW(g_main, WM_CLOSE, 0, 0);
            break;
        case ID_PALETTE_BUTTON:
            if (g_paletteOpen && g_paletteTarget == PaletteTarget::Crosshair) {
                g_paletteOpen = false;
            } else {
                g_paletteOpen = true;
                g_paletteTarget = PaletteTarget::Crosshair;
            }
            InvalidateRect(g_main, nullptr, FALSE);
            break;
        case ID_PALETTE_BORDER_BUTTON:
            if (g_paletteOpen && g_paletteTarget == PaletteTarget::Outline) {
                g_paletteOpen = false;
            } else {
                g_paletteOpen = true;
                g_paletteTarget = PaletteTarget::Outline;
            }
            InvalidateRect(g_main, nullptr, FALSE);
            break;
        case ID_PALETTE_PANEL:
            break;
        case ID_TOGGLE_ENABLED:
            g_settings.enabled = !g_settings.enabled;
            ApplySettings(true);
            break;
        case ID_TOGGLE_HIDE_AIM:
            g_settings.hideWhenAiming = !g_settings.hideWhenAiming;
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
            g_settings.type = kTypeImage;
            ApplySettings(true);
            break;
        case ID_OUTLINE_TOGGLE:
            g_settings.outline = !g_settings.outline;
            ApplySettings(true);
            break;
        case ID_IMPORT_IMAGE:
            g_paletteOpen = false;
            ImportCrosshairImage();
            break;
        case ID_REMOVE_IMAGE:
            g_paletteOpen = false;
            g_settings.imagePath.clear();
            if (g_settings.type == kTypeImage) g_settings.type = kTypeCross;
            ApplySettings(true);
            ShowToastImpl(L"Imagem da mira removida.");
            break;
        case ID_IMPORT_WALLPAPER:
            ImportWallpaper();
            break;
        case ID_REMOVE_WALLPAPER:
            g_settings.wallpaperPath.clear();
            ApplySettings(true);
            ShowToastImpl(L"Wallpaper removido.");
            break;
        case ID_RESET_DEFAULTS:
            g_paletteOpen = false;
            ResetAllSettings();
            ShowToastImpl(L"Configurações restauradas.");
            break;
        case ID_OPEN_REPO:
            OpenRepository();
            break;
        case ID_CHECK_UPDATES:
            StartUpdateCheck();
            break;
        case ID_INSTALL_UPDATE:
            InstallDownloadedUpdate();
            break;
        default:
            break;
    }
}

// ---------------------------------------------------------------- mouse

void SliderFromMouse(Field field, float x) {
    const Gdiplus::RectF& track = g_trackRects[field];
    if (track.Width <= 0) return;
    const float t = ClampF((x - track.X) / track.Width, 0.0f, 1.0f);
    SetValue(field, MinOf(field) + (MaxOf(field) - MinOf(field)) * t);
    ApplySettings(false);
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

    if (g_dragField >= 0) {
        // 120 Hz: o slider e a previa continuam acompanhando o mouse, mas
        // sem refazer o overlay/painel a cada evento de mouse de 1000 Hz.
        const ULONGLONG now = NowMs();
        if (now - g_lastSliderUpdate < 8) return;
        g_lastSliderUpdate = now;
        SliderFromMouse(static_cast<Field>(g_dragField), x);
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
        const bool inside =
            hit == ID_PALETTE_BUTTON || hit == ID_PALETTE_BORDER_BUTTON ||
            hit == ID_PALETTE_PANEL ||
            (hit >= ID_SWATCH_FIRST && hit < ID_SWATCH_LAST);
        if (!inside) {
            g_paletteOpen = false;
            InvalidateRect(hwnd, nullptr, FALSE);
            return;
        }
    }

    if (hit >= ID_VALUE_FIRST && hit < ID_VALUE_FIRST + static_cast<int>(F_COUNT)) {
        BeginValueEdit(static_cast<Field>(hit - ID_VALUE_FIRST));
        return;
    }
    if (hit >= ID_SLIDER_FIRST && hit < ID_SLIDER_FIRST + static_cast<int>(F_COUNT)) {
        g_dragField = hit - ID_SLIDER_FIRST;
        g_lastSliderUpdate = 0;
        SetCapture(hwnd);
        SliderFromMouse(static_cast<Field>(g_dragField), x);
        return;
    }
    g_pressed = hit;
    InvalidateRect(hwnd, nullptr, FALSE);
}

void OnMouseUp(HWND hwnd, int px, int py) {
    if (g_dragField >= 0) {
        const Field field = static_cast<Field>(g_dragField);
        g_dragField = -1;
        if (GetCapture() == hwnd) ReleaseCapture();
        // Garante que a ultima posicao do mouse seja aplicada mesmo se o
        // ultimo WM_MOUSEMOVE caiu no intervalo do throttle.
        SliderFromMouse(field, px / g_scale);
        SaveSettings();
        InvalidateRect(hwnd, nullptr, FALSE);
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

    const COLORREF border = RGB(42, 47, 55);
    DwmSetWindowAttribute(hwnd, DWMWA_BORDER_COLOR_LOCAL, &border,
                          sizeof(border));

    const DWORD build = [] {
        DWORD version = 0;
        HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
        if (ntdll) {
            auto rtlGetVersion = reinterpret_cast<LONG(WINAPI*)(PRTL_OSVERSIONINFOW)>(
                GetProcAddress(ntdll, "RtlGetVersion"));
            RTL_OSVERSIONINFOW info{};
            info.dwOSVersionInfoSize = sizeof(info);
            if (rtlGetVersion && rtlGetVersion(&info) == 0) {
                version = info.dwBuildNumber;
            }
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
            if (y >= 0 && y < 92 && HitTest(x, y) == 0) return HTCAPTION;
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

        case WM_CAPTURECHANGED:
            if (g_dragField >= 0) {
                g_dragField = -1;
                SaveSettings();
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;

        case WM_CTLCOLOREDIT: {
            EnsureEditResources();
            HDC dc = reinterpret_cast<HDC>(wParam);
            SetTextColor(dc, RGB(227, 231, 236));
            SetBkColor(dc, RGB(15, 17, 20));
            return reinterpret_cast<LRESULT>(g_editBrush);
        }

        case kMsgUpdateChanged:
            if (!g_animating) InvalidateRect(hwnd, nullptr, FALSE);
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

        case WM_DPICHANGED: {
            if (g_valueEdit) CommitValueEdit(true);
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
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }

        case WM_CLOSE:
            SaveSettings();
            DestroyWindow(hwnd);
            return 0;

        case WM_DESTROY:
            KillTimer(hwnd, kTimerWorld);
            KillTimer(hwnd, kTimerMouse);
            if (g_valueEdit) {
                g_valueEdit = nullptr;
            }
            if (g_editFont) {
                DeleteObject(g_editFont);
                g_editFont = nullptr;
            }
            if (g_editBrush) {
                DeleteObject(g_editBrush);
                g_editBrush = nullptr;
            }
            CloseProfilesDialog();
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

    g_main = CreateWindowExW(WS_EX_APPWINDOW, kMainClass, kAppName, WS_POPUP,
                             0, 0, width, height, nullptr, nullptr, g_hInst,
                             nullptr);
    if (!g_main) return;
    EnsureWindowSizeForDpi(g_main);
    CenterMainWindow(g_main);
}
