// Ntfd Crosshair — entrada do aplicativo.

#include "app.h"

#include <commctrl.h>
#include <shellapi.h>
#include <shlobj.h>

#include <objbase.h>

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "user32.lib")

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    SetCurrentProcessExplicitAppUserModelID(L"NotFound.NtfdCrosshair");

    HANDLE mutex = CreateMutexW(nullptr, TRUE, L"Local\\NtfdCrosshair.Instance");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND existing = FindWindowW(kMainClass, nullptr);
        if (existing) {
            ShowWindow(existing, SW_RESTORE);
            SetForegroundWindow(existing);
        }
        return 0;
    }

    g_hInst = instance;
    HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    Gdiplus::GdiplusStartupInput gdiplusInput;
    ULONG_PTR gdiplusToken = 0;
    if (Gdiplus::GdiplusStartup(&gdiplusToken, &gdiplusInput, nullptr) !=
        Gdiplus::Ok) {
        if (SUCCEEDED(com)) CoUninitialize();
        return 1;
    }

    LoadSettings();
    CreateFonts();
    LoadBrandAssets();
    CreateMainWindow();
    if (!g_main) {
        ReleaseFonts();
        Gdiplus::GdiplusShutdown(gdiplusToken);
        if (SUCCEEDED(com)) CoUninitialize();
        return 1;
    }

    CreateOverlayWindow();
    StartUpdateCheck();

    if (g_settings.introAnimation) {
        PlayIntro();
    } else {
        ShowWindow(g_main, SW_SHOW);
        ShowWindow(g_main, SW_RESTORE);
        UpdateWindow(g_main);
        SetForegroundWindow(g_main);
        UpdateOverlayNow();
    }

    MSG message{};
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }

    ReleaseFonts();
    Gdiplus::GdiplusShutdown(gdiplusToken);
    if (SUCCEEDED(com)) CoUninitialize();
    if (mutex) {
        ReleaseMutex(mutex);
        CloseHandle(mutex);
    }
    return static_cast<int>(message.wParam);
}
