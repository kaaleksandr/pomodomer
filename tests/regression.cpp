/**
 * @file regression.cpp
 * @brief Win32 regression checks for timer behavior, persistence, and rendering.
 */
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define UNICODE
#define _UNICODE

#include <windows.h>
#include <shellapi.h>
#include <cassert>
#include <iostream>
#include <set>
#include <cstring>

/// @brief Records tray operations and sound requests issued by the application under test.
namespace Test
{
    NOTIFYICONDATAW tray = {};
    int updates = 0;
    int beeps = 0;

    /// @brief Records the tray payload and counts shell icon operations.
    /// @param operation Shell operation to simulate (add, modify, or delete).
    /// @param data Tray icon data copied for later assertions.
    BOOL WINAPI NotifyIcon(DWORD operation, PNOTIFYICONDATAW data)
    {
        assert(operation == NIM_ADD || operation == NIM_MODIFY || operation == NIM_DELETE);
        tray = *data;
        ++updates;
        return TRUE;
    }

    /// @brief Counts sound requests during a test run.
    /// @param type Requested Win32 sound type, ignored by the test double.
    BOOL WINAPI Beep([[maybe_unused]] UINT type)
    {
        ++beeps;
        return TRUE;
    }
}

// Exercise the real window procedures and resource icons without requiring Explorer
// or playing sounds. Include the implementation to test its internal state directly.
#define Shell_NotifyIconW Test::NotifyIcon
#define MessageBeep Test::Beep
#undef NOMINMAX
#include "../src/main.cpp"

namespace
{
    /// @brief Sends a button click command to the main window.
    /// @param id Identifier sent with the simulated button click.
    void Command(int id)
    {
        SendMessageW(app.window, WM_COMMAND, MAKEWPARAM(id, BN_CLICKED), 0);
    }

    /// @brief Sets a checkbox state and dispatches its click command.
    /// @param control Checkbox to update.
    /// @param id Command identifier of the checkbox.
    /// @param value True to check the box, false to clear it.
    void SetFlag(HWND control, int id, bool value)
    {
        SendMessageW(control, BM_SETCHECK, value ? BST_CHECKED : BST_UNCHECKED, 0);
        Command(id);
    }

    /// @brief Changes the language through the selector and verifies the application state.
    /// @param language Language to select and verify.
    void SelectLanguage(Strings::Language language)
    {
        HWND selector = GetDlgItem(app.window, LanguageSwitch);
        assert(SendMessageW(selector, CB_SETCURSEL, language, 0) == language);
        SendMessageW(app.window, WM_COMMAND, MAKEWPARAM(LanguageSwitch, CBN_SELCHANGE),
                     reinterpret_cast<LPARAM>(selector));
        assert(app.language == language);
    }

    /// @brief Creates a timer window using test-local settings and startup shortcut paths.
    /// @param settingsPath Test INI file path, whose directory also holds the test shortcut.
    void CreateTestWindow(const std::wstring& settingsPath)
    {
        app = App{};
        app.settingsPath = settingsPath;
        app.startupShortcut = settingsPath.substr(0, settingsPath.find_last_of(L'\\')) + L"\\Pomodomer.lnk";
        RECT size = {0, 0, WindowWidth, WindowHeight};
        AdjustWindowRect(&size, WS_OVERLAPPEDWINDOW, FALSE);
        HWND window = CreateWindowW(L"PomodomerRegression", L"", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                                     0, 0, size.right - size.left, size.bottom - size.top, nullptr, nullptr,
                                     GetModuleHandleW(nullptr), nullptr);
        assert(window);
    }

    /// @brief Verifies that the saved startup shortcut resolves to the expected executable.
    /// @param executablePath Expected executable path stored in the shortcut.
    void CheckStartupShortcutTarget(const std::wstring& executablePath)
    {
        assert(SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)));
        IShellLinkW* link = nullptr;
        assert(SUCCEEDED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&link))));
        IPersistFile* file = nullptr;
        assert(SUCCEEDED(link->QueryInterface(IID_PPV_ARGS(&file))));
        assert(SUCCEEDED(file->Load(app.startupShortcut.c_str(), STGM_READ)));
        wchar_t target[MAX_PATH] = {};
        assert(link->GetPath(target, MAX_PATH, nullptr, 0) == S_OK);
        assert(CompareStringOrdinal(target, -1, executablePath.c_str(), -1, TRUE) == CSTR_EQUAL);
        file->Release();
        link->Release();
        CoUninitialize();
    }

    /// @brief Checks hover and countdown repaint regions and idle checkpoint behavior.
    void CheckPaintInvalidation()
    {
        ShowWindow(app.window, SW_SHOWNOACTIVATE);
        const HWND button = GetDlgItem(app.window, NewSession);
        SendMessageW(button, WM_MOUSELEAVE, 0, 0);
        ValidateRect(button, nullptr);

        SendMessageW(button, WM_MOUSEMOVE, 0, MAKELPARAM(10, 10));
        assert(GetUpdateRect(button, nullptr, FALSE));
        UpdateWindow(button);
        SendMessageW(button, WM_MOUSEMOVE, 0, MAKELPARAM(11, 10));
        assert(!GetUpdateRect(button, nullptr, FALSE));

        ValidateRect(app.window, nullptr);
        app.deadline = GetTickCount64() + app.remaining - 100;
        app.running = true;
        assert(!UpdateClock());
        assert(!GetUpdateRect(app.window, nullptr, FALSE));
        app.deadline = GetTickCount64() + app.remaining - 1000;
        assert(!UpdateClock());
        RECT dirty = {};
        const RECT dial = DialClientArea();
        assert(GetUpdateRect(app.window, &dirty, FALSE) && EqualRect(&dirty, &dial));
        assert(!GetUpdateRect(button, nullptr, FALSE));
        UpdateWindow(app.window);

        SendMessageW(button, WM_MOUSELEAVE, 0, 0);
        assert(GetUpdateRect(button, nullptr, FALSE));
        UpdateWindow(button);
        ShowWindow(app.window, SW_HIDE);
        app.running = false;
        LoadPhase();
        Refresh();
        app.lastCheckpoint = GetTickCount64() - 10001;
        const ULONGLONG idleCheckpoint = app.lastCheckpoint;
        SendMessageW(app.window, WM_TIMER, TimerId, 0);
        assert(app.lastCheckpoint == idleCheckpoint);
    }

    /// @brief Renders a window and its children into a PNG file.
    /// @param window Window to capture along with its child controls.
    /// @param path Destination PNG file path.
    void SavePreview(HWND window, const std::wstring& path)
    {
        RECT client = {};
        GetClientRect(window, &client);
        HDC screen = GetDC(nullptr);
        HDC dc = CreateCompatibleDC(screen);
        HBITMAP bitmap = CreateCompatibleBitmap(screen, client.right, client.bottom);
        HGDIOBJ previous = SelectObject(dc, bitmap);
        SendMessageW(window, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(dc), PRF_CLIENT);
        for (HWND child = GetWindow(window, GW_CHILD); child; child = GetWindow(child, GW_HWNDNEXT))
        {
            RECT area = {};
            GetWindowRect(child, &area);
            MapWindowPoints(HWND_DESKTOP, window, reinterpret_cast<POINT*>(&area), 2);
            const int saved = SaveDC(dc);
            SetViewportOrgEx(dc, area.left, area.top, nullptr);
            IntersectClipRect(dc, 0, 0, area.right - area.left, area.bottom - area.top);
            SendMessageW(child, WM_PRINT, reinterpret_cast<WPARAM>(dc), PRF_CLIENT | PRF_ERASEBKGND | PRF_CHILDREN);
            RestoreDC(dc, saved);
        }
        {
            Gdiplus::Bitmap capture(bitmap, nullptr);
            const CLSID pngEncoder = {0x557cf406, 0x1a04, 0x11d3, {0x9a, 0x73, 0, 0, 0xf8, 0x1e, 0xf3, 0x2e}};
            assert(capture.Save(path.c_str(), &pngEncoder, nullptr) == Gdiplus::Ok);
        }
        SelectObject(dc, previous);
        DeleteObject(bitmap);
        DeleteDC(dc);
        ReleaseDC(nullptr, screen);
    }

    /// @brief Saves sample images for each phase and the completion popup.
    /// @param outputDirectory Directory for the phase and notification PNG files.
    void GeneratePreviews(const std::wstring& outputDirectory)
    {
        const App original = app;
        app.completed = 2;
        app.cycleCompleted = 2;
        app.dailyCompleted = 4;
        app.dailyFocusMinutes = 100;
        const wchar_t* names[] = {L"focus", L"short-break", L"long-break"};
        for (int i = 0; i < 3; ++i)
        {
            app.phase = static_cast<Phase>(i);
            LoadPhase();
            app.remaining = app.duration * 7 / 10;
            app.running = true;
            Refresh();
            SavePreview(app.window, outputDirectory + L"\\preview-" + names[i] + L".png");
        }
        ShowCompletionNotification(Phase::Focus);
        SavePreview(app.notification, outputDirectory + L"\\preview-notification.png");
        DestroyWindow(app.notification);
        app = original;
        Refresh();
    }
}

/// @brief Runs the Win32 regression checks and optionally writes preview images.
/// @param argc Number of command-line arguments, including the executable name.
/// @param argv Argument vector. Pass --preview as the first option to write PNG previews.
int main(int argc, char** argv)
{
    const std::wstring mutexName = L"Local\\Pomodomer.Regression." + std::to_wstring(GetCurrentProcessId());
    {
        SingleInstanceGuard first(mutexName.c_str());
        assert(first.handle && !first.alreadyExists);
        SingleInstanceGuard second(mutexName.c_str());
        assert(second.handle && second.alreadyExists);
    }
    {
        SingleInstanceGuard next(mutexName.c_str());
        assert(next.handle && !next.alreadyExists);
    }

    wchar_t executable[MAX_PATH] = {};
    assert(GetModuleFileNameW(nullptr, executable, MAX_PATH));
    const std::wstring executablePath = executable;
    const std::wstring directory = executablePath.substr(0, executablePath.find_last_of(L"\\"))
        + L"\\regression-" + std::to_wstring(GetCurrentProcessId());
    const std::wstring settingsPath = directory + L"\\settings.ini";

    WNDCLASSW windowClass = {};
    windowClass.hInstance = GetModuleHandleW(nullptr);
    windowClass.lpfnWndProc = WindowProcedure;
    windowClass.lpszClassName = L"PomodomerRegression";
    assert(RegisterClassW(&windowClass));
    windowClass.lpfnWndProc = NotificationProcedure;
    windowClass.lpszClassName = L"PomodomerNotification";
    assert(RegisterClassW(&windowClass));

    CreateTestWindow(settingsPath);
    assert(app.language == Strings::English);
    assert(SendMessageW(app.startAtLogin, BM_GETCHECK, 0, 0) == BST_UNCHECKED);
    SendMessageW(app.startAtLogin, BM_CLICK, 0, 0);
    assert(SendMessageW(app.startAtLogin, BM_GETCHECK, 0, 0) == BST_CHECKED);
    CheckStartupShortcutTarget(executablePath);
    CheckPaintInvalidation();
    if (argc > 1 && std::strcmp(argv[1], "--preview") == 0)
    {
        GeneratePreviews(executablePath.substr(0, executablePath.find_last_of(L"\\")));
    }
    assert(app.focusMinutes == 25 && app.cycleLength == 4);
    const HWND apply = GetDlgItem(app.window, Apply);
    assert(!IsWindowEnabled(apply));
    SetWindowTextW(app.edits[0], L"181");
    wchar_t hint[128] = {};
    GetDlgItemTextW(app.window, IntervalHint, hint, 128);
    assert(wcsstr(hint, L"Focus") && !IsWindowEnabled(apply));
    SelectLanguage(Strings::Russian);
    GetDlgItemTextW(app.window, IntervalHint, hint, 128);
    assert(wcscmp(hint, Strings::FocusHint.values[Strings::Russian]) == 0 && !IsWindowEnabled(apply));
    assert(GetDlgItemInt(app.window, FocusMinutes, nullptr, FALSE) == 181);
    SetWindowTextW(app.edits[0], L"025");
    assert(!IsWindowEnabled(apply));
    SetWindowPos(app.window, nullptr, 0, 0, 600, 400, SWP_NOMOVE | SWP_NOZORDER);
    RevealFocusedControl(app.soundEnabled);
    RECT field = {}, client = {}, visible = {};
    GetWindowRect(app.soundEnabled, &field);
    MapWindowPoints(HWND_DESKTOP, app.window, reinterpret_cast<POINT*>(&field), 2);
    GetClientRect(app.window, &client);
    assert(IntersectRect(&visible, &field, &client) && EqualRect(&visible, &field));
    SetWindowTextW(app.edits[0], L"37");
    SetWindowTextW(app.edits[1], L"6");
    SetWindowTextW(app.edits[2], L"17");
    SetWindowTextW(app.edits[3], L"3");
    assert(IsWindowEnabled(apply));
    Command(Apply);
    assert(!IsWindowEnabled(apply));
    assert(app.focusMinutes == 37 && app.remaining == 37ULL * 60 * 1000);
    SetFlag(app.autoStart, AutoStart, false);
    SetFlag(app.closeToTray, CloseToTray, false);
    SetFlag(app.soundEnabled, SoundEnabled, false);
    assert(!app.autoStartEnabled && !app.closeToTrayEnabled && !app.soundEnabledSetting);

    app.running = true;
    app.remaining -= 1000;
    app.deadline = GetTickCount64() + app.remaining;
    app.completed = 2;
    const ULONGLONG originalRemaining = app.remaining;
    Command(Apply);
    assert(app.running && app.completed == 2 && app.remaining == originalRemaining);
    Command(PreviewNotification);
    assert(app.notification && IsWindowVisible(app.notification));
    assert(wcscmp(Tr(app.notificationTitle), L"Проверка уведомления") == 0);
    SelectLanguage(Strings::English);
    GetDlgItemTextW(app.notification, TrayOpen, hint, 128);
    assert(wcscmp(hint, L"Open timer") == 0);
    assert(wcscmp(Tr(app.notificationTitle), L"Notification preview") == 0);
    GetWindowTextW(app.startButton, hint, 128);
    assert(wcsstr(hint, L"Pause"));
    for (auto language : {Strings::German, Strings::Korean, Strings::Chinese, Strings::French})
    {
        SelectLanguage(language);
        GetDlgItemTextW(app.notification, TrayOpen, hint, 128);
        assert(wcscmp(hint, Strings::OpenTimer.values[language]) == 0);
        GetDlgItemTextW(app.window, Start, hint, 128);
        assert(wcscmp(hint, Strings::PauseButton.values[language]) == 0);
        wchar_t saved[32] = {};
        GetPrivateProfileStringW(L"Settings", L"Language", L"", saved, 32, settingsPath.c_str());
        assert(wcscmp(saved, Strings::Languages[language].code) == 0);
    }
    SelectLanguage(Strings::Russian);
    assert(app.running && app.completed == 2 && app.remaining == originalRemaining);
    assert(Test::beeps == 0);
    const LONG notificationStyle = GetWindowLongW(app.notification, GWL_EXSTYLE);
    assert((notificationStyle & (WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_NOACTIVATE))
        == (WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_NOACTIVATE));
    SendMessageW(app.notification, WM_LBUTTONUP, 0, 0);
    assert(!app.notification);
    SendMessageW(app.window, WM_CLOSE, 0, 0);
    assert(!IsWindow(app.window));

    CreateTestWindow(settingsPath);
    assert(app.focusMinutes == 37 && app.shortMinutes == 6 && app.longMinutes == 17 && app.cycleLength == 3);
    assert(app.remaining <= originalRemaining && app.remaining > originalRemaining - 1000);
    assert(app.completed == 2 && !app.running && app.restoredSession);
    assert(!app.autoStartEnabled && !app.closeToTrayEnabled && !app.soundEnabledSetting);
    assert(SendMessageW(app.soundEnabled, BM_GETCHECK, 0, 0) == BST_UNCHECKED);

    assert(AddTrayIcon());
    std::set<HICON> unique;
    for (Phase phase : {Phase::Focus, Phase::ShortBreak, Phase::LongBreak})
    {
        app.phase = phase;
        app.running = false;
        LoadPhase();
        Refresh();
        assert(wcsstr(Test::tray.szTip, L"Ожидает старта"));
        assert(Test::tray.hIcon && (Test::tray.uFlags & (NIF_TIP | NIF_ICON)) == (NIF_TIP | NIF_ICON));
        unique.insert(Test::tray.hIcon);
        Toggle();
        assert(app.running && wcsstr(Test::tray.szTip, L"Идёт отсчёт"));
        unique.insert(Test::tray.hIcon);
        app.deadline = GetTickCount64() + app.duration - 1000;
        Toggle();
        assert(!app.running && wcsstr(Test::tray.szTip, L"На паузе"));
        unique.insert(Test::tray.hIcon);
        const int previousUpdates = Test::updates;
        Refresh();
        assert(Test::updates == previousUpdates);
    }
    assert(unique.size() == 9);

    app.phase = Phase::Focus;
    LoadPhase();
    app.cycleCompleted = 0;
    app.cycleLength = 1;
    app.running = true;
    app.deadline = GetTickCount64() - 1;
    Toggle();
    assert(app.phase == Phase::LongBreak && !app.running);
    assert(app.dailyCompleted == 1 && app.dailyFocusMinutes == 37);
    assert(Test::beeps == 0);
    const int completedBeforePreview = app.completed;
    SetFlag(app.soundEnabled, SoundEnabled, true);
    Command(PreviewNotification);
    assert(Test::beeps == 1);
    assert(GetDlgItem(app.notification, TrayOpen));
    SendMessageW(GetDlgItem(app.notification, TrayOpen), BM_CLICK, 0, 0);
    assert(!app.notification && IsWindowVisible(app.window));
    assert(app.completed == completedBeforePreview && app.dailyCompleted == 1);
    ShowWindow(app.window, SW_HIDE);
    Command(TrayExit);

    CreateTestWindow(settingsPath);
    assert(SendMessageW(app.startAtLogin, BM_GETCHECK, 0, 0) == BST_CHECKED);
    SendMessageW(app.startAtLogin, BM_CLICK, 0, 0);
    assert(SendMessageW(app.startAtLogin, BM_GETCHECK, 0, 0) == BST_UNCHECKED);
    assert(!StartupShortcutExists());
    SendMessageW(app.startAtLogin, BM_CLICK, 0, 0);
    CheckStartupShortcutTarget(executablePath);
    SendMessageW(app.startAtLogin, BM_CLICK, 0, 0);
    assert(app.phase == Phase::LongBreak && !app.running && app.restoredSession);
    assert(app.dailyCompleted == 1 && app.dailyFocusMinutes == 37);
    assert(app.completed == completedBeforePreview);
    Command(Skip);
    assert(app.phase == Phase::Focus && app.dailyCompleted == 1);
    BeginNewSession();
    assert(app.phase == Phase::Focus && app.completed == 0 && app.cycleCompleted == 0);
    assert(app.dailyCompleted == 1 && app.dailyFocusMinutes == 37);

    // A checkpoint captures the live deadline, not the stale value last painted.
    app.running = true;
    app.deadline = GetTickCount64() + 123456;
    app.lastCheckpoint = GetTickCount64() - 10001;
    SendMessageW(app.window, WM_TIMER, TimerId, 0);
    assert(ReadRuntimeNumber(L"Remaining", 0, app.duration) <= 123456);
    assert(ReadRuntimeNumber(L"Remaining", 0, app.duration) > 122456);
    Command(TrayExit);
    CreateTestWindow(settingsPath);
    assert(!app.running && app.restoredSession);
    assert(SendMessageW(app.startAtLogin, BM_GETCHECK, 0, 0) == BST_UNCHECKED);
    assert(app.remaining <= 123456 && app.remaining > 122456);
    Command(Reset);
    assert(app.remaining == app.duration && !app.restoredSession);
    assert(app.dailyCompleted == 1);
    Command(TrayExit);

    // The day rolls over even while paused, and a restart never repeats the last completion.
    assert(WritePrivateProfileStringW(L"Runtime", L"Day", L"2000-01-01", settingsPath.c_str()));
    CreateTestWindow(settingsPath);
    assert(app.dailyCompleted == 0 && app.dailyFocusMinutes == 0);
    app.dailyCompleted = 7;
    app.dailyFocusMinutes = 175;
    app.statisticsDay = L"2000-01-01";
    SendMessageW(app.window, WM_TIMER, TimerId, 0);
    assert(app.statisticsDay == LocalDay() && app.dailyCompleted == 0 && app.dailyFocusMinutes == 0);
    app.dailyCompleted = 2;
    app.dailyFocusMinutes = 74;
    SelectLanguage(Strings::French);
    Command(TrayExit);

    // Invalid checkpoints do not discard valid preferences or today's totals.
    assert(WritePrivateProfileStringW(L"Runtime", L"Remaining", L"18446744073709551616", settingsPath.c_str()));
    CreateTestWindow(settingsPath);
    assert(app.phase == Phase::Focus && app.remaining == app.duration && !app.restoredSession);
    assert(app.language == Strings::French);
    assert(SendDlgItemMessageW(app.window, LanguageSwitch, CB_GETCURSEL, 0, 0) == Strings::French);
    GetDlgItemTextW(app.window, NewSession, hint, 128);
    assert(wcscmp(hint, L"Nouvelle session") == 0);
    assert(app.dailyCompleted == 2 && app.dailyFocusMinutes == 74);
    Command(TrayExit);

    assert(WritePrivateProfileStringW(L"Settings", L"FocusMinutes", L"999", settingsPath.c_str()));
    assert(WritePrivateProfileStringW(L"Settings", L"CycleLength", L"-1", settingsPath.c_str()));
    assert(WritePrivateProfileStringW(L"Settings", L"Language", nullptr, settingsPath.c_str()));
    assert(WritePrivateProfileStringW(L"Settings", L"English", L"1", settingsPath.c_str()));
    CreateTestWindow(settingsPath);
    assert(app.language == Strings::English);
    assert(app.focusMinutes == 25 && app.cycleLength == 4);
    assert(app.shortMinutes == 6 && app.longMinutes == 17);
    Command(TrayExit);
    assert(WritePrivateProfileStringW(L"Settings", L"Language", nullptr, settingsPath.c_str()));
    assert(WritePrivateProfileStringW(L"Settings", L"English", L"0", settingsPath.c_str()));
    CreateTestWindow(settingsPath);
    assert(app.language == Strings::Russian);
    Command(TrayExit);
    assert(DeleteFileW(settingsPath.c_str()));
    assert(RemoveDirectoryW(directory.c_str()));
    std::cout << "PASS: settings round-trip and invalid values; checkbox persistence; unchanged settings preserve progress; "
                 "preview preserves timer and stats; notification dismissal; sound toggle; nine tray icons and status; "
                 "expiry on click; single-instance guard; paused session recovery; daily totals and midnight rollover; "
                 "checkpoint validation; notification open action; new session preserves daily totals; "
                 "button hover and timer paint invalidation; startup shortcut creation, persistence and removal.\n";
}
