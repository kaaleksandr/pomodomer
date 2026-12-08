/**
 * @file main.cpp
 * @brief Win32 Pomodoro timer, session persistence, and notification handling.
 */
#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX

#include <windows.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <shlobj.h>
#include "resource.h"
#include "ui.h"
#include "strings.h"
#include <algorithm>
#include <array>
#include <cwchar>
#include <string>

namespace
{
    constexpr int WindowWidth = 1000;
    constexpr int WindowHeight = 700;
    constexpr UINT_PTR TimerId = 1;
    constexpr UINT TrayMessage = WM_APP + 1;
    constexpr UINT TrayOpen = 200;
    constexpr UINT TrayToggle = 201;
    constexpr UINT TrayExit = 202;
    const UINT TaskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    constexpr RECT DialArea = {44, 153, 564, 443};

    /// @brief Identifies child controls in window messages.
    enum ControlId
    {
        Start = 100,
        Reset,
        Skip,
        Apply,
        FocusMinutes,
        ShortMinutes,
        LongMinutes,
        CycleLength,
        AutoStart,
        CloseToTray,
        SoundEnabled,
        PreviewNotification,
        NewSession,
        StartAtLogin,
        IntervalHint,
        LanguageSwitch,
        FirstIntervalLabel
    };

    /// @brief Identifies the focus or break interval currently on the timer.
    enum class Phase
    {
        Focus,
        ShortBreak,
        LongBreak
    };

    /// @brief Holds timer state, user preferences, statistics, and Win32 UI resources.
    struct App
    {
        HWND window = nullptr;
        HWND startButton = nullptr;
        HWND autoStart = nullptr;
        HWND closeToTray = nullptr;
        HWND soundEnabled = nullptr;
        HWND startAtLogin = nullptr;
        HWND notification = nullptr;
        NOTIFYICONDATAW tray = {};
        bool trayAdded = false;
        Strings::Translation notificationTitle{};
        Strings::Translation notificationBody{};
        Strings::Translation notificationSuffix = Strings::Empty;
        HWND edits[4] = {};
        HFONT font = nullptr;
        HFONT titleFont = nullptr;
        HFONT timerFont = nullptr;
        HFONT smallFont = nullptr;
        HFONT inputFont = nullptr;
        HFONT statFont = nullptr;
        HBRUSH background = nullptr;
        HBRUSH cardBrush = nullptr;
        HBRUSH fieldBrush = nullptr;
        ULONG_PTR graphicsToken = 0;
        int scrollX = 0;
        int scrollY = 0;
        int wheelDelta = 0;
        Phase phase = Phase::Focus;
        Phase buttonPhase = Phase::Focus;
        int focusMinutes = 25;
        int shortMinutes = 5;
        int longMinutes = 15;
        int cycleLength = 4;
        int completed = 0;
        int cycleCompleted = 0;
        ULONGLONG duration = 25 * 60 * 1000;
        ULONGLONG remaining = duration;
        ULONGLONG deadline = 0;
        Strings::Language language = Strings::English;
        bool running = false;
        bool autoStartEnabled = true;
        bool closeToTrayEnabled = true;
        bool soundEnabledSetting = true;
        std::wstring settingsPath;
        std::wstring startupShortcut;
        bool restoredSession = false;
        bool runtimeSaveFailed = false;
        ULONGLONG lastCheckpoint = GetTickCount64();
        std::wstring statisticsDay;
        int dailyCompleted = 0;
        int dailyFocusMinutes = 0;
    } app;

    /// @brief Returns the translation for the active interface language.
    /// @param text Translation table to index with the active language.
    const wchar_t* Tr(const Strings::Translation& text)
    {
        return text.values[app.language];
    }

    /// @brief Keeps a named mutex open for the lifetime of the application instance.
    class SingleInstanceGuard
    {
    public:
        /// @param name Name of the mutex shared by application instances.
        explicit SingleInstanceGuard(const wchar_t* name)
        {
            handle = CreateMutexW(nullptr, FALSE, name);
            alreadyExists = handle && GetLastError() == ERROR_ALREADY_EXISTS;
        }

        ~SingleInstanceGuard()
        {
            if (handle)
            {
                CloseHandle(handle);
            }
        }

        /// @param other Guard whose mutex handle cannot be copied.
        SingleInstanceGuard(const SingleInstanceGuard& other) = delete;
        /// @param other Guard whose mutex handle cannot be assigned.
        SingleInstanceGuard& operator=(const SingleInstanceGuard& other) = delete;

        HANDLE handle = nullptr;
        bool alreadyExists = false;
    };

    /// @brief Loads preferences from the INI file, using defaults for invalid interval values.
    void LoadSettings()
    {
        if (app.settingsPath.empty())
        {
            wchar_t folder[MAX_PATH] = {};
            if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, SHGFP_TYPE_CURRENT, folder)))
            {
                app.settingsPath = std::wstring(folder) + L"\\Pomodomer\\settings.ini";
            }
        }
        /// @param key Entry in the Settings section.
        /// @param fallback Value used for a missing or invalid entry.
        /// @param maximum Largest accepted interval setting.
        const auto read = [](const wchar_t* key, int fallback, int maximum)
        {
            if (app.settingsPath.empty())
            {
                return fallback;
            }
            const UINT value = GetPrivateProfileIntW(L"Settings", key, fallback, app.settingsPath.c_str());
            return value >= 1 && value <= static_cast<UINT>(maximum) ? static_cast<int>(value) : fallback;
        };
        /// @param key Boolean entry in the Settings section.
        const auto readFlag = [](const wchar_t* key)
        {
            return app.settingsPath.empty()
                || GetPrivateProfileIntW(L"Settings", key, 1, app.settingsPath.c_str()) != 0;
        };
        app.language = Strings::English;
        if (!app.settingsPath.empty())
        {
            const bool legacyEnglish = GetPrivateProfileIntW(L"Settings", L"English", 1, app.settingsPath.c_str()) == 1;
            wchar_t code[32] = {};
            GetPrivateProfileStringW(L"Settings", L"Language", legacyEnglish ? L"en" : L"ru",
                                     code, 32, app.settingsPath.c_str());
            for (int i = 0; i < Strings::LanguageCount; ++i)
            {
                if (wcscmp(code, Strings::Languages[i].code) == 0)
                {
                    app.language = static_cast<Strings::Language>(i);
                    break;
                }
            }
        }
        app.focusMinutes = read(L"FocusMinutes", 25, 180);
        app.shortMinutes = read(L"ShortMinutes", 5, 180);
        app.longMinutes = read(L"LongMinutes", 15, 180);
        app.cycleLength = read(L"CycleLength", 4, 12);
        app.autoStartEnabled = readFlag(L"AutoStart");
        app.closeToTrayEnabled = readFlag(L"CloseToTray");
        app.soundEnabledSetting = readFlag(L"SoundEnabled");
    }

    /// @brief Creates the settings directory if needed and reports whether it is available.
    bool EnsureSettingsDirectory()
    {
        if (app.settingsPath.empty())
        {
            return false;
        }
        const std::wstring directory = app.settingsPath.substr(0, app.settingsPath.find_last_of(L"\\/"));
        if (!CreateDirectoryW(directory.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS)
        {
            return false;
        }
        return true;
    }

    /// @brief Writes the preferences as one INI section and reports whether the write succeeded.
    bool SaveSettings()
    {
        if (!EnsureSettingsDirectory())
        {
            return false;
        }
        // Replace the entire section in one write so preferences stay together.
        std::wstring section;
        /// @param key INI entry name.
        /// @param value Number to serialize as decimal text.
        const auto append = [&section](const wchar_t* key, int value)
        {
            section += std::wstring(key) + L"=" + std::to_wstring(value);
            section.push_back(L'\0');
        };
        section += L"Language=";
        section += Strings::Languages[app.language].code;
        section.push_back(L'\0');
        append(L"FocusMinutes", app.focusMinutes);
        append(L"ShortMinutes", app.shortMinutes);
        append(L"LongMinutes", app.longMinutes);
        append(L"CycleLength", app.cycleLength);
        append(L"AutoStart", app.autoStartEnabled);
        append(L"CloseToTray", app.closeToTrayEnabled);
        append(L"SoundEnabled", app.soundEnabledSetting);
        section.push_back(L'\0');
        return WritePrivateProfileSectionW(L"Settings", section.c_str(), app.settingsPath.c_str()) != FALSE;
    }

    /// @brief Returns the local calendar date in YYYY-MM-DD format for daily statistics.
    std::wstring LocalDay()
    {
        SYSTEMTIME now = {};
        GetLocalTime(&now);
        wchar_t day[16] = {};
        swprintf(day, 16, L"%04u-%02u-%02u", now.wYear, now.wMonth, now.wDay);
        return day;
    }

    /// @brief Resets daily totals when the recorded date changes.
    /// @param day Local calendar date in YYYY-MM-DD format.
    /// @return True if the counters were reset.
    bool EnsureDailyStatistics(const std::wstring& day = LocalDay())
    {
        if (app.statisticsDay == day)
        {
            return false;
        }
        app.statisticsDay = day;
        app.dailyCompleted = 0;
        app.dailyFocusMinutes = 0;
        return true;
    }

    /// @brief Reads an unsigned decimal checkpoint value, using the fallback for missing, malformed, or oversized values.
    /// @param key Entry in the Runtime section.
    /// @param fallback Value used for a missing or invalid entry.
    /// @param maximum Largest accepted value, inclusive.
    ULONGLONG ReadRuntimeNumber(const wchar_t* key, ULONGLONG fallback, ULONGLONG maximum)
    {
        wchar_t text[32] = {};
        GetPrivateProfileStringW(L"Runtime", key, L"", text, 32, app.settingsPath.c_str());
        if (text[0] == L'\0')
        {
            return fallback;
        }
        ULONGLONG value = 0;
        for (const wchar_t* digit = text; *digit; ++digit)
        {
            if (*digit < L'0' || *digit > L'9')
            {
                return fallback;
            }
            const ULONGLONG next = static_cast<ULONGLONG>(*digit - L'0');
            if (next > maximum || value > (maximum - next) / 10)
            {
                return fallback;
            }
            value = value * 10 + next;
        }
        return value;
    }

    /// @brief Restores today's saved totals and loads a valid timer checkpoint with the timer stopped.
    void LoadRuntime()
    {
        EnsureDailyStatistics();
        if (app.settingsPath.empty() || ReadRuntimeNumber(L"Version", 0, 1) != 1)
        {
            return;
        }
        wchar_t savedDay[16] = {};
        GetPrivateProfileStringW(L"Runtime", L"Day", L"", savedDay, 16, app.settingsPath.c_str());
        if (app.statisticsDay == savedDay)
        {
            app.dailyCompleted = static_cast<int>(ReadRuntimeNumber(L"DailyCompleted", 0, 1000000));
            app.dailyFocusMinutes = static_cast<int>(ReadRuntimeNumber(L"DailyFocusMinutes", 0, 180000000));
        }
        const ULONGLONG phase = ReadRuntimeNumber(L"Phase", 3, 2);
        const ULONGLONG duration = ReadRuntimeNumber(L"Duration", 0, 180ULL * 60000);
        const ULONGLONG remaining = ReadRuntimeNumber(L"Remaining", 0, duration);
        const ULONGLONG cycle = ReadRuntimeNumber(L"CycleCompleted", 13, app.cycleLength);
        const ULONGLONG expected = static_cast<ULONGLONG>(phase == 0 ? app.focusMinutes :
                                                          (phase == 1 ? app.shortMinutes : app.longMinutes)) * 60000;
        if (phase > 2 || duration != expected || remaining == 0 || cycle > static_cast<ULONGLONG>(app.cycleLength))
        {
            return;
        }
        app.phase = static_cast<Phase>(phase);
        app.duration = duration;
        app.remaining = remaining;
        app.completed = static_cast<int>(ReadRuntimeNumber(L"Completed", 0, 1000000));
        app.cycleCompleted = static_cast<int>(cycle);
        app.running = false;
        app.restoredSession = app.remaining < app.duration || app.phase != Phase::Focus || app.completed > 0;
    }

    /// @brief Saves the phase, remaining milliseconds, and counters together.
    /// @return True if the checkpoint was written.
    bool SaveRuntime()
    {
        app.lastCheckpoint = GetTickCount64();
        EnsureDailyStatistics();
        if (!EnsureSettingsDirectory())
        {
            app.runtimeSaveFailed = true;
            return false;
        }
        // Persist the next phase and daily totals together to avoid counting a finished interval twice.
        std::wstring section;
        /// @param key INI entry name.
        /// @param value Number to serialize as decimal text.
        const auto append = [&section](const wchar_t* key, ULONGLONG value)
        {
            section += std::wstring(key) + L"=" + std::to_wstring(value);
            section.push_back(L'\0');
        };
        const ULONGLONG now = GetTickCount64();
        const ULONGLONG remaining = app.running ? (app.deadline > now ? app.deadline - now : 1) : app.remaining;
        append(L"Version", 1);
        append(L"Phase", static_cast<ULONGLONG>(app.phase));
        append(L"Duration", app.duration);
        append(L"Remaining", std::max(1ULL, std::min(remaining, app.duration)));
        append(L"Completed", app.completed);
        append(L"CycleCompleted", app.cycleCompleted);
        append(L"DailyCompleted", app.dailyCompleted);
        append(L"DailyFocusMinutes", app.dailyFocusMinutes);
        section += L"Day=" + app.statisticsDay;
        section.push_back(L'\0');
        section.push_back(L'\0');
        app.runtimeSaveFailed = !WritePrivateProfileSectionW(L"Runtime", section.c_str(), app.settingsPath.c_str());
        return !app.runtimeSaveFailed;
    }

    /// @brief Saves preferences and displays a warning if the write fails.
    void SavePreferences()
    {
        if (!SaveSettings())
        {
            MessageBoxW(app.window, Tr(Strings::SaveFailure),
                        Tr(Strings::SaveSettingsTitle), MB_OK | MB_ICONWARNING);
        }
    }

    /// @brief Resolves the application's shortcut path in the current user's Startup folder.
    std::wstring StartupShortcutPath()
    {
        PWSTR folder = nullptr;
        const HRESULT result = SHGetKnownFolderPath(FOLDERID_Startup, KF_FLAG_DONT_VERIFY, nullptr, &folder);
        const std::wstring path = SUCCEEDED(result) ? std::wstring(folder) + L"\\Pomodomer.lnk" : L"";
        CoTaskMemFree(folder);
        return path;
    }

    /// @brief Checks whether the configured startup shortcut exists.
    bool StartupShortcutExists()
    {
        if (app.startupShortcut.empty())
        {
            return false;
        }
        const DWORD attributes = GetFileAttributesW(app.startupShortcut.c_str());
        return attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY);
    }

    /// @brief Creates or removes the startup shortcut according to the requested sign-in setting.
    /// @param enabled True to create the shortcut, false to remove it.
    bool SetStartupShortcut(bool enabled)
    {
        const wchar_t* shortcut = app.startupShortcut.c_str();
        if (!enabled)
        {
            if (DeleteFileW(shortcut))
            {
                return true;
            }
            const DWORD error = GetLastError();
            return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND;
        }

        std::wstring executable(32768, L'\0');
        const DWORD length = GetModuleFileNameW(nullptr, executable.data(), static_cast<DWORD>(executable.size()));
        if (length == 0 || length == executable.size())
        {
            return false;
        }
        executable.resize(length);

        const std::wstring folder = app.startupShortcut.substr(0, app.startupShortcut.find_last_of(L'\\'));
        const DWORD attributes = GetFileAttributesW(folder.c_str());
        if (attributes == INVALID_FILE_ATTRIBUTES)
        {
            const int result = SHCreateDirectoryExW(nullptr, folder.c_str(), nullptr);
            if (result != ERROR_SUCCESS && result != ERROR_ALREADY_EXISTS && result != ERROR_FILE_EXISTS)
            {
                return false;
            }
        }
        else if (!(attributes & FILE_ATTRIBUTE_DIRECTORY))
        {
            return false;
        }

        const HRESULT initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        if (FAILED(initialized))
        {
            return false;
        }
        IShellLinkW* link = nullptr;
        HRESULT result = CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&link));
        if (SUCCEEDED(result))
        {
            IPersistFile* file = nullptr;
            result = link->SetPath(executable.c_str());
            if (SUCCEEDED(result))
            {
                result = link->QueryInterface(IID_PPV_ARGS(&file));
            }
            if (SUCCEEDED(result))
            {
                result = file->Save(shortcut, TRUE);
                file->Release();
            }
            link->Release();
        }
        CoUninitialize();
        return SUCCEEDED(result);
    }

    /// @brief Applies the sign-in checkbox setting and handles shortcut update failures.
    void ChangeStartupShortcut()
    {
        const bool enabled = SendMessageW(app.startAtLogin, BM_GETCHECK, 0, 0) == BST_CHECKED;
        if (!SetStartupShortcut(enabled))
        {
            SendMessageW(app.startAtLogin, BM_SETCHECK, StartupShortcutExists() ? BST_CHECKED : BST_UNCHECKED, 0);
            MessageBoxW(app.window, Tr(Strings::StartupFailure),
                        Tr(Strings::StartupTitle), MB_OK | MB_ICONWARNING);
        }
    }

    const wchar_t* PhaseName();
    COLORREF Accent();

    /// @brief Returns the localized running, ready, or paused label.
    const wchar_t* TimerStatus()
    {
        return app.running ? Tr(Strings::Running) :
            (app.remaining == app.duration ? Tr(Strings::Ready) : Tr(Strings::Paused));
    }

    /// @brief Formats the current phase, status, and countdown for the tray tooltip.
    std::wstring TrayTip()
    {
        const ULONGLONG seconds = (app.remaining + 999) / 1000;
        wchar_t text[128] = {};
        swprintf(text, 128, L"Pomodoro • %ls\n%ls • %02llu:%02llu",
                 PhaseName(), TimerStatus(), seconds / 60, seconds % 60);
        return text;
    }

    /// @brief Returns the shared tray icon for the current phase and timer state.
    HICON CurrentTrayIcon()
    {
        const int phaseIndex = static_cast<int>(app.phase);
        const int stateIndex = app.running ? 0 : (app.remaining == app.duration ? 1 : 2);
        const int index = stateIndex * 3 + phaseIndex;
        const int resources[] =
        {
            IDI_POMODOMER, IDI_SHORT_BREAK, IDI_LONG_BREAK,
            IDI_FOCUS_READY, IDI_SHORT_BREAK_READY, IDI_LONG_BREAK_READY,
            IDI_FOCUS_PAUSED, IDI_SHORT_BREAK_PAUSED, IDI_LONG_BREAK_PAUSED
        };
        // Shared resource icons live until process exit; cache them across timer ticks.
        static HICON icons[9] = {};
        if (!icons[index])
        {
            icons[index] = static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr),
                                                        MAKEINTRESOURCEW(resources[index]), IMAGE_ICON,
                                                        GetSystemMetrics(SM_CXSMICON),
                                                        GetSystemMetrics(SM_CYSMICON), LR_SHARED));
        }
        return icons[index];
    }

    /// @brief Brings the timer window to the foreground and removes its tray icon.
    void RestoreWindow()
    {
        ShowWindow(app.window, SW_RESTORE);
        SetForegroundWindow(app.window);
        if (app.trayAdded)
        {
            Shell_NotifyIconW(NIM_DELETE, &app.tray);
            app.trayAdded = false;
        }
    }

    /// @brief Registers the tray icon or updates an existing shell entry.
    /// @return True if the icon is available.
    bool AddTrayIcon()
    {
        if (app.trayAdded)
        {
            return true;
        }
        app.tray = {};
        app.tray.cbSize = sizeof(app.tray);
        app.tray.hWnd = app.window;
        app.tray.uID = 1;
        app.tray.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
        app.tray.uCallbackMessage = TrayMessage;
        app.tray.hIcon = CurrentTrayIcon();
        lstrcpynW(app.tray.szTip, TrayTip().c_str(), 128);
        app.trayAdded = Shell_NotifyIconW(NIM_ADD, &app.tray) != FALSE
            || Shell_NotifyIconW(NIM_MODIFY, &app.tray) != FALSE;
        return app.trayAdded;
    }

    /// @brief Draws the localized notification text and background.
    /// @param window Popup whose client rectangle defines the layout.
    /// @param dc Destination device context.
    void RenderNotification(HWND window, HDC dc)
    {
        RECT area = {};
        GetClientRect(window, &area);
        Ui::Rect(dc, 0, 0, area.right, area.bottom, Ui::Surface, Ui::Border);
        Ui::Rect(dc, 1, 0, 62, 3, Accent());
        HICON icon = static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDI_POMODOMER),
                                                   IMAGE_ICON, 32, 32, LR_SHARED));
        DrawIconEx(dc, 20, 17, icon, 32, 32, 0, nullptr, DI_NORMAL);
        Ui::Text(dc, Tr(app.notificationTitle), app.titleFont, Ui::Ink, {64, 13, area.right - 20, 52});
        HGDIOBJ previous = SelectObject(dc, app.font);
        SetTextColor(dc, Ui::Ink);
        SetBkMode(dc, TRANSPARENT);
        RECT text = {26, 58, area.right - 22, 110};
        const std::wstring body = std::wstring(Tr(app.notificationBody)) + Tr(app.notificationSuffix);
        DrawTextW(dc, body.c_str(), -1, &text, DT_LEFT | DT_WORDBREAK);
        SelectObject(dc, previous);
        Ui::Rect(dc, 22, 104, area.right - 44, 1, Ui::Border);
        Ui::Text(dc, Tr(Strings::Dismiss), app.smallFont, Ui::Muted,
                 {26, 117, area.right - 220, 143});
    }

    /// @brief Handles painting, dismissal, and timer activation from the notification window.
    /// @param window Window receiving the message.
    /// @param message Win32 message identifier.
    /// @param wParam First message-specific value supplied by the sender.
    /// @param lParam Second message-specific value supplied by the sender.
    LRESULT CALLBACK NotificationProcedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
    {
        switch (message)
        {
            case WM_PAINT:
            {
                PAINTSTRUCT paint = {};
                HDC dc = BeginPaint(window, &paint);
                RenderNotification(window, dc);
                EndPaint(window, &paint);
                return 0;
            }
            case WM_PRINTCLIENT:
                RenderNotification(window, reinterpret_cast<HDC>(wParam));
                return 0;
            case WM_TIMER:
            case WM_LBUTTONUP:
            case WM_CLOSE:
                DestroyWindow(window);
                return 0;
            case WM_COMMAND:
                if (LOWORD(wParam) == TrayOpen)
                {
                    DestroyWindow(window);
                    RestoreWindow();
                }
                return 0;
            case WM_DRAWITEM:
                Ui::Button(*reinterpret_cast<DRAWITEMSTRUCT*>(lParam), app.font, Accent(), true, Ui::Surface);
                return TRUE;
            case WM_MOUSEACTIVATE:
                return MA_NOACTIVATE;
            case WM_DESTROY:
                KillTimer(window, 1);
                app.notification = nullptr;
                return 0;
            default:
                return DefWindowProcW(window, message, wParam, lParam);
        }
    }

    /// @brief Replaces the current notification with a timed popup on the foreground monitor.
    /// @param title Localized heading.
    /// @param body Localized message text.
    /// @param suffix Optional localized text appended directly to the body.
    void ShowNotification(Strings::Translation title, Strings::Translation body,
                          Strings::Translation suffix = Strings::Empty)
    {
        if (app.notification)
        {
            DestroyWindow(app.notification);
        }
        app.notificationTitle = title;
        app.notificationBody = body;
        app.notificationSuffix = suffix;

        MONITORINFO monitor = {};
        monitor.cbSize = sizeof(monitor);
        GetMonitorInfoW(MonitorFromWindow(GetForegroundWindow(), MONITOR_DEFAULTTOPRIMARY), &monitor);
        const int width = std::min(580L, monitor.rcWork.right - monitor.rcWork.left - 32);
        const int x = monitor.rcWork.left + (monitor.rcWork.right - monitor.rcWork.left - width) / 2;
        app.notification = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
                                           L"PomodomerNotification", Tr(Strings::NotificationWindow), WS_POPUP | WS_CLIPCHILDREN,
                                           x, monitor.rcWork.top + 20, width, 155,
                                           nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
        if (app.notification)
        {
            HWND openButton = CreateWindowW(L"BUTTON", Tr(Strings::OpenTimer), WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                             width - 205, 112, 183, 32, app.notification,
                                             reinterpret_cast<HMENU>(static_cast<INT_PTR>(TrayOpen)),
                                             GetModuleHandleW(nullptr), nullptr);
            SendMessageW(openButton, WM_SETFONT, reinterpret_cast<WPARAM>(app.font), TRUE);
            Ui::StyleButton(openButton);
            SetLayeredWindowAttributes(app.notification, 0, 255, LWA_ALPHA);
            SetWindowPos(app.notification, HWND_TOPMOST, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
            if (SetTimer(app.notification, 1, 8000, nullptr) == 0)
            {
                DestroyWindow(app.notification);
            }
        }
    }

    /// @brief Describes the completed interval and how the next interval will start.
    /// @param finishedPhase Interval that just ended.
    void ShowCompletionNotification(Phase finishedPhase)
    {
        ShowNotification(finishedPhase == Phase::Focus ? Strings::FocusComplete : Strings::BreakComplete,
                         app.phase == Phase::Focus ? Strings::BackToWork : Strings::TakeABreak,
                         app.running ? Strings::AlreadyStarted : Strings::PressStart);
    }

    /// @brief Returns the localized name of the active phase.
    const wchar_t* PhaseName()
    {
        switch (app.phase)
        {
            case Phase::Focus:
                return Tr(Strings::FocusPhase);
            case Phase::ShortBreak:
                return Tr(Strings::ShortBreak);
            case Phase::LongBreak:
                return Tr(Strings::LongBreak);
        }
        return L"Pomodoro";
    }

    /// @brief Returns the accent color for the active phase.
    COLORREF Accent()
    {
        switch (app.phase)
        {
            case Phase::Focus:
                return Ui::Lime;
            case Phase::ShortBreak:
                return Ui::Mint;
            case Phase::LongBreak:
                return Ui::Amber;
        }
        return Ui::Lime;
    }

    /// @brief Updates the window title, tray tooltip, and icon when their displayed values change.
    void RefreshClock()
    {
        const ULONGLONG seconds = (app.remaining + 999) / 1000;
        wchar_t title[128] = {};
        swprintf(title, 128, L"%02llu:%02llu — %ls | Pomodoro",
                 seconds / 60, seconds % 60, PhaseName());
        wchar_t currentTitle[128] = {};
        GetWindowTextW(app.window, currentTitle, 128);
        if (wcscmp(title, currentTitle) != 0)
        {
            SetWindowTextW(app.window, title);
        }
        if (!app.trayAdded)
        {
            return;
        }
        const HICON trayIcon = CurrentTrayIcon();
        const std::wstring tip = TrayTip();
        if (app.tray.hIcon != trayIcon || wcscmp(app.tray.szTip, tip.c_str()) != 0)
        {
            app.tray.uFlags = NIF_TIP | NIF_ICON;
            app.tray.hIcon = trayIcon;
            lstrcpynW(app.tray.szTip, tip.c_str(), 128);
            Shell_NotifyIconW(NIM_MODIFY, &app.tray);
        }
    }

    /// @brief Updates the timer controls and requests a repaint after a state change.
    void Refresh()
    {
        const wchar_t* startLabel = app.running ? Tr(Strings::PauseButton) :
            (app.remaining < app.duration ? Tr(Strings::ResumeButton) : Tr(Strings::StartButton));
        wchar_t currentLabel[32] = {};
        GetWindowTextW(app.startButton, currentLabel, 32);
        if (wcscmp(startLabel, currentLabel) != 0)
        {
            SetWindowTextW(app.startButton, startLabel);
        }
        RefreshClock();
        if (app.buttonPhase != app.phase)
        {
            app.buttonPhase = app.phase;
            for (int id : {Start, Reset, Skip, PreviewNotification, NewSession})
            {
                InvalidateRect(GetDlgItem(app.window, id), nullptr, FALSE);
            }
        }
        InvalidateRect(app.window, nullptr, FALSE);
    }

    /// @brief Returns the dial bounds in client coordinates at the current scroll position.
    RECT DialClientArea()
    {
        RECT area = DialArea;
        OffsetRect(&area, -app.scrollX, -app.scrollY);
        return area;
    }

    /// @brief Sets the phase duration, remaining time, and deadline from the configured interval.
    void LoadPhase()
    {
        int minutes = app.focusMinutes;
        if (app.phase == Phase::ShortBreak)
        {
            minutes = app.shortMinutes;
        }
        else if (app.phase == Phase::LongBreak)
        {
            minutes = app.longMinutes;
        }
        app.duration = static_cast<ULONGLONG>(minutes) * 60 * 1000;
        app.remaining = app.duration;
        app.deadline = GetTickCount64() + app.remaining;
    }

    /// @brief Selects the next phase and checkpoints the transition.
    /// @param finished True on expiry. A manual skip leaves the next timer stopped and earns no focus credit.
    void Advance(bool finished)
    {
        app.restoredSession = false;
        EnsureDailyStatistics();
        const Phase finishedPhase = app.phase;
        if (app.phase == Phase::Focus)
        {
            if (finished)
            {
                ++app.completed;
                ++app.cycleCompleted;
                ++app.dailyCompleted;
                app.dailyFocusMinutes += static_cast<int>(app.duration / 60000);
            }
            app.phase = app.cycleCompleted >= app.cycleLength
                ? Phase::LongBreak : Phase::ShortBreak;
        }
        else
        {
            if (app.phase == Phase::LongBreak)
            {
                app.cycleCompleted = 0;
            }
            app.phase = Phase::Focus;
        }

        // A manual skip always waits for an explicit start.
        app.running = finished && SendMessageW(app.autoStart, BM_GETCHECK, 0, 0) == BST_CHECKED;
        LoadPhase();
        SaveRuntime();
        if (finished)
        {
            if (app.soundEnabledSetting)
            {
                MessageBeep(MB_ICONASTERISK);
            }
            FLASHWINFO flash = {sizeof(FLASHWINFO), app.window, FLASHW_TRAY, 3, 0};
            FlashWindowEx(&flash);
            ShowCompletionNotification(finishedPhase);
        }
        Refresh();
    }

    /// @brief Updates the remaining time from the monotonic deadline.
    /// @return True if the timer expired and advanced to the next phase.
    bool UpdateClock()
    {
        if (!app.running)
        {
            return false;
        }
        const ULONGLONG previous = app.remaining;
        const ULONGLONG now = GetTickCount64();
        app.remaining = now < app.deadline ? app.deadline - now : 0;
        if (app.remaining == 0)
        {
            Advance(true);
            return true;
        }
        if ((previous + 999) / 1000 != (app.remaining + 999) / 1000)
        {
            RefreshClock();
            if (IsWindowVisible(app.window) && !IsIconic(app.window))
            {
                const RECT dial = DialClientArea();
                InvalidateRect(app.window, &dial, FALSE);
            }
        }
        return false;
    }

    /// @brief Pauses or resumes the timer after accounting for a deadline reached before the click.
    void Toggle()
    {
        // Resolve a deadline before processing a click after sleep or a busy UI.
        if (UpdateClock())
        {
            return;
        }
        app.running = !app.running;
        app.restoredSession = false;
        if (app.running)
        {
            app.deadline = GetTickCount64() + app.remaining;
        }
        SaveRuntime();
        Refresh();
    }

    /// @brief Reads an integer from an edit control in the inclusive range from one to maximum.
    /// @param edit Edit control containing the numeric text.
    /// @param maximum Largest accepted value.
    /// @param[out] result Receives the parsed value on success.
    /// @return True if the control contains a valid value.
    bool ReadNumber(HWND edit, int maximum, int& result)
    {
        wchar_t buffer[32] = {};
        GetWindowTextW(edit, buffer, 32);
        wchar_t* end = nullptr;
        const long value = wcstol(buffer, &end, 10);
        if (end == buffer || *end != L'\0' || value < 1 || value > maximum)
        {
            return false;
        }
        result = static_cast<int>(value);
        return true;
    }

    /// @brief Starts a fresh focus session with a stopped timer and preserves daily statistics.
    void BeginNewSession()
    {
        app.running = false;
        app.restoredSession = false;
        app.completed = 0;
        app.cycleCompleted = 0;
        app.phase = Phase::Focus;
        LoadPhase();
        SaveRuntime();
        Refresh();
    }

    /// @brief Stores focus, short-break, and long-break durations in minutes, followed by the cycle length.
    using IntervalValues = std::array<int, 4>;

    /// @brief Returns the interval settings currently in effect.
    IntervalValues CurrentIntervals()
    {
        return {app.focusMinutes, app.shortMinutes, app.longMinutes, app.cycleLength};
    }

    /// @brief Validates interval fields in display order.
    /// @param[out] values Receives each valid field up to the first error.
    /// @return The zero-based index of the first invalid field, or -1 if all fields are valid.
    int ReadIntervals(IntervalValues& values)
    {
        for (int i = 0; i < 4; ++i)
        {
            if (!ReadNumber(app.edits[i], i == 3 ? 12 : 180, values[i]))
            {
                return i;
            }
        }
        return -1;
    }

    /// @brief Updates the validation hint and enables Apply for valid, changed intervals.
    void UpdateIntervalControls()
    {
        const HWND apply = GetDlgItem(app.window, Apply);
        if (!apply)
        {
            return;
        }
        IntervalValues values{};
        const int invalid = ReadIntervals(values);
        const wchar_t* hints[] = {Tr(Strings::FocusHint),
                                  Tr(Strings::ShortHint),
                                  Tr(Strings::LongHint),
                                  Tr(Strings::CycleHint)};
        SetDlgItemTextW(app.window, IntervalHint, invalid < 0
                        ? Tr(Strings::IntervalHint) : hints[invalid]);
        EnableWindow(apply, invalid < 0 && values != CurrentIntervals());
    }

    /// @brief Saves valid interval changes and resets the session after any required confirmation.
    void ApplySettings()
    {
        IntervalValues values{};
        if (ReadIntervals(values) >= 0 || values == CurrentIntervals())
        {
            return;
        }
        if ((app.running || app.remaining != app.duration || app.phase != Phase::Focus || app.completed > 0)
            && MessageBoxW(app.window,
                           Tr(Strings::ApplyPrompt),
                           Tr(Strings::NewSession), MB_YESNO | MB_ICONQUESTION) != IDYES)
        {
            return;
        }
        app.focusMinutes = values[0];
        app.shortMinutes = values[1];
        app.longMinutes = values[2];
        app.cycleLength = values[3];
        SavePreferences();
        BeginNewSession();
        if (GetFocus() == GetDlgItem(app.window, Apply))
        {
            SetFocus(app.edits[0]);
        }
        UpdateIntervalControls();
    }

    /// @brief Creates a visible child control and applies the application's font and button styling.
    /// @param type Registered Win32 control class.
    /// @param text Initial caption or field contents.
    /// @param style Additional window and control style flags.
    /// @param x Left edge in pixels.
    /// @param y Top edge in pixels.
    /// @param width Width in pixels.
    /// @param height Height in pixels.
    /// @param id Child control identifier used for command routing.
    HWND AddControl(const wchar_t* type, const wchar_t* text, DWORD style,
                    int x, int y, int width, int height, int id)
    {
        HWND control = CreateWindowExW(0, type, text, WS_CHILD | WS_VISIBLE | style,
                                       x, y, width, height, app.window,
                                       reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                                       GetModuleHandleW(nullptr), nullptr);
        SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(app.font), TRUE);
        if (wcscmp(type, L"BUTTON") == 0 && (style & BS_TYPEMASK) != BS_AUTOCHECKBOX)
        {
            Ui::StyleButton(control);
        }
        return control;
    }

    /// @brief Updates the main window's control captions for the selected language.
    void RefreshControlLabels()
    {
        const struct
        {
            int id;
            Strings::Translation text;
        } labels[] = {
            {Reset, Strings::Reset},
            {Skip, Strings::Skip},
            {Apply, Strings::Apply},
            {AutoStart, Strings::AutoStart},
            {CloseToTray, Strings::CloseToTray},
            {SoundEnabled, Strings::Sound},
            {StartAtLogin, Strings::StartAtLogin},
            {PreviewNotification, Strings::Preview},
            {NewSession, Strings::NewSession},
            {FirstIntervalLabel + 0, Strings::FocusMinutes},
            {FirstIntervalLabel + 1, Strings::ShortMinutes},
            {FirstIntervalLabel + 2, Strings::LongMinutes},
            {FirstIntervalLabel + 3, Strings::CycleLength}
        };
        for (const auto& label : labels)
        {
            SetDlgItemTextW(app.window, label.id, Tr(label.text));
        }
        UpdateIntervalControls();
    }

    /// @brief Creates and initializes the timer and preference controls.
    void CreateControls()
    {
        app.startButton = AddControl(L"BUTTON", Tr(Strings::Start), WS_TABSTOP | BS_DEFPUSHBUTTON,
                                     44, 504, 234, 48, Start);
        AddControl(L"BUTTON", L"", WS_TABSTOP, 288, 504, 128, 48, Reset);
        AddControl(L"BUTTON", L"", WS_TABSTOP, 426, 504, 138, 48, Skip);

        AddControl(L"STATIC", L"", 0, 636, 148, 312, 24, IntervalHint);
        const auto values = CurrentIntervals();
        for (int i = 0; i < 4; ++i)
        {
            const int x = 636 + (i % 2) * 164;
            const int y = 184 + (i / 2) * 84;
            AddControl(L"STATIC", L"", 0, x, y, 150, 24, FirstIntervalLabel + i);
            app.edits[i] = AddControl(L"EDIT", std::to_wstring(values[i]).c_str(), WS_TABSTOP | ES_NUMBER | ES_CENTER,
                                      x + 7, y + 34, 134, 28, FocusMinutes + i);
            SendMessageW(app.edits[i], WM_SETFONT, reinterpret_cast<WPARAM>(app.inputFont), TRUE);
            SendMessageW(app.edits[i], EM_SETLIMITTEXT, 3, 0);
        }
        AddControl(L"BUTTON", L"", WS_TABSTOP, 636, 356, 312, 42, Apply);
        SendDlgItemMessageW(app.window, IntervalHint, WM_SETFONT, reinterpret_cast<WPARAM>(app.smallFont), FALSE);
        app.autoStart = AddControl(L"BUTTON", L"",
                                    WS_TABSTOP | BS_AUTOCHECKBOX, 636, 420, 312, 28, AutoStart);
        SendMessageW(app.autoStart, BM_SETCHECK, app.autoStartEnabled ? BST_CHECKED : BST_UNCHECKED, 0);
        app.closeToTray = AddControl(L"BUTTON", L"",
                                     WS_TABSTOP | BS_AUTOCHECKBOX, 636, 452, 312, 28, CloseToTray);
        SendMessageW(app.closeToTray, BM_SETCHECK, app.closeToTrayEnabled ? BST_CHECKED : BST_UNCHECKED, 0);
        app.soundEnabled = AddControl(L"BUTTON", L"", WS_TABSTOP | BS_AUTOCHECKBOX,
                                      636, 484, 312, 28, SoundEnabled);
        SendMessageW(app.soundEnabled, BM_SETCHECK, app.soundEnabledSetting ? BST_CHECKED : BST_UNCHECKED, 0);
        app.startAtLogin = AddControl(L"BUTTON", L"",
                                      WS_TABSTOP | BS_AUTOCHECKBOX, 636, 516, 312, 28, StartAtLogin);
        if (app.startupShortcut.empty())
        {
            app.startupShortcut = StartupShortcutPath();
        }
        EnableWindow(app.startAtLogin, !app.startupShortcut.empty());
        SendMessageW(app.startAtLogin, BM_SETCHECK, StartupShortcutExists() ? BST_CHECKED : BST_UNCHECKED, 0);
        AddControl(L"BUTTON", L"", WS_TABSTOP, 636, 551, 312, 34, PreviewNotification);
        HWND selector = AddControl(L"COMBOBOX", L"", WS_TABSTOP | CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS,
                                   636, 27, 164, 240, LanguageSwitch);
        SendMessageW(selector, CB_SETITEMHEIGHT, static_cast<WPARAM>(-1), 32);
        SetWindowSubclass(selector, Ui::SelectorProcedure, 1, 0);
        for (const auto& language : Strings::Languages)
        {
            SendMessageW(selector, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(language.name));
        }
        SendMessageW(selector, CB_SETCURSEL, app.language, 0);
        AddControl(L"BUTTON", L"", WS_TABSTOP, 814, 27, 162, 38, NewSession);
        RefreshControlLabels();
    }

    /// @brief Draws the progress dial and countdown at the supplied origin.
    /// @param dc Destination device context.
    /// @param x Left edge in pixels.
    /// @param y Top edge in pixels.
    void RenderTimer(HDC dc, int x, int y)
    {
        const int width = DialArea.right - DialArea.left;
        const int height = DialArea.bottom - DialArea.top;
        const int cx = x + width / 2;
        const int cy = y + height / 2;
        const COLORREF accent = Accent();
        Ui::DialBackdrop(dc, x, y, width, height);
        Ui::Dial(dc, cx, cy, 132, static_cast<double>(app.remaining) / app.duration, accent);
        Ui::Text(dc, Tr(Strings::Remaining), app.smallFont, Ui::Muted,
                 {cx - 90, cy - 59, cx + 90, cy - 38}, DT_CENTER);
        const ULONGLONG seconds = (app.remaining + 999) / 1000;
        wchar_t time[32] = {};
        swprintf(time, 32, L"%02llu:%02llu", seconds / 60, seconds % 60);
        Ui::Text(dc, time, app.timerFont, Ui::Ink, {cx - 109, cy - 36, cx + 109, cy + 40}, DT_CENTER);
        Ui::Text(dc, TimerStatus(), app.font, accent, {cx - 94, cy + 40, cx + 94, cy + 62}, DT_CENTER);
    }

    /// @brief Draws the main window content at the current scroll position.
    /// @param target Device context that receives the completed frame.
    void RenderMain(HDC target)
    {
        HDC dc = CreateCompatibleDC(target);
        RECT client = {};
        GetClientRect(app.window, &client);
        HBITMAP bitmap = CreateCompatibleBitmap(target, client.right, client.bottom);
        HGDIOBJ oldBitmap = SelectObject(dc, bitmap);
        FillRect(dc, &client, app.background);
        SetViewportOrgEx(dc, -app.scrollX, -app.scrollY, nullptr);
        SetBkMode(dc, TRANSPARENT);

        HICON brand = static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDI_POMODOMER),
                                                   IMAGE_ICON, 40, 40, LR_SHARED));
        DrawIconEx(dc, 28, 23, brand, 40, 40, 0, nullptr, DI_NORMAL);
        Ui::Text(dc, L"POMODOMER", app.titleFont, Ui::Ink, {80, 18, 400, 49});
        Ui::Text(dc, Tr(Strings::Subtitle), app.smallFont, Ui::Muted, {81, 47, 500, 66});
        Ui::Rect(dc, 24, 79, 952, 1, Ui::Border);

        Ui::Rect(dc, 24, 94, 560, 500, Ui::Surface, Ui::Border);
        Ui::Rect(dc, 608, 94, 368, 500, Ui::Surface, Ui::Border);
        const COLORREF accent = Accent();
        Ui::Rect(dc, 24, 94, 60, 3, accent);
        Ui::Text(dc, PhaseName(), app.titleFont, Ui::Ink, {44, 106, 444, 143});
        const std::wstring duration = std::to_wstring(app.duration / 60000) + Tr(Strings::Minutes);
        Ui::Text(dc, duration, app.inputFont, accent, {446, 106, 564, 143}, DT_RIGHT);

        RenderTimer(dc, DialArea.left, DialArea.top);
        const std::wstring cycle = app.restoredSession ? Tr(Strings::Restored) :
            Tr(Strings::CompletedInCycle) + std::to_wstring(app.cycleCompleted) + Tr(Strings::Of) + std::to_wstring(app.cycleLength);
        Ui::Text(dc, cycle, app.smallFont, Ui::Muted, {44, 451, 564, 476});
        for (int i = 0; i < app.cycleLength; ++i)
        {
            const int left = 44 + 524 * i / app.cycleLength;
            const int right = 44 + 524 * (i + 1) / app.cycleLength - 4;
            Ui::Rect(dc, left, 481, right - left, 4, i < app.cycleCompleted ? accent : Ui::Border);
        }
        Ui::Text(dc, Tr(Strings::Shortcut), app.smallFont, Ui::Muted, {44, 562, 564, 585}, DT_CENTER);

        Ui::Text(dc, Tr(Strings::SettingsHeading), app.titleFont, Ui::Ink, {636, 106, 956, 143});
        for (int i = 0; i < 4; ++i)
        {
            const int left = 636 + (i % 2) * 164;
            const int top = 210 + (i / 2) * 84;
            Ui::Rect(dc, left, top, 148, 42, Ui::Field, GetFocus() == app.edits[i] ? Ui::Lime : Ui::Border);
        }
        Ui::Rect(dc, 636, 409, 312, 1, Ui::Border);

        Ui::Rect(dc, 24, 609, 952, 66, Ui::Surface, Ui::Border);
        const std::wstring values[] = {std::to_wstring(app.dailyCompleted),
                                       std::to_wstring(app.dailyFocusMinutes) + Tr(Strings::Minutes),
                                       std::to_wstring(app.completed) + Tr(Strings::Completed)};
        const Strings::Translation* labels[] = {&Strings::Today, &Strings::FocusToday, &Strings::CurrentSession};
        for (int i = 0; i < 3; ++i)
        {
            const int left = 24 + i * 317;
            if (i > 0)
            {
                Ui::Rect(dc, left, 621, 1, 42, Ui::Border);
            }
            Ui::Text(dc, Tr(*labels[i]), app.smallFont, Ui::Muted, {left + 20, 616, left + 306, 636});
            Ui::Text(dc, values[i], app.statFont, Ui::Ink, {left + 20, 636, left + 306, 670});
        }
        if (app.runtimeSaveFailed)
        {
            Ui::Text(dc, Tr(Strings::SessionSaveFailure),
                     app.smallFont, Ui::Amber, {24, 677, 976, 698}, DT_CENTER);
        }

        SetViewportOrgEx(dc, 0, 0, nullptr);
        BitBlt(target, 0, 0, client.right, client.bottom, dc, 0, 0, SRCCOPY);
        SelectObject(dc, oldBitmap);
        DeleteObject(bitmap);
        DeleteDC(dc);
    }

    /// @brief Repaints only the dial when it contains the entire invalidated region.
    void Paint()
    {
        PAINTSTRUCT paint = {};
        HDC target = BeginPaint(app.window, &paint);
        const RECT dial = DialClientArea();
        RECT intersection = {};
        if (IntersectRect(&intersection, &dial, &paint.rcPaint) && EqualRect(&intersection, &paint.rcPaint))
        {
            Ui::PaintBuffered(target, dial, [](HDC dc, int x, int y, int, int)
            {
                RenderTimer(dc, x, y);
            });
        }
        else if (!IsRectEmpty(&paint.rcPaint))
        {
            RenderMain(target);
        }
        EndPaint(app.window, &paint);
    }

    /// @brief Moves the viewport and its child controls along the selected scroll axis.
    /// @param horizontal True for the horizontal scrollbar, false for the vertical scrollbar.
    /// @param position Requested scroll offset in pixels.
    void ScrollTo(bool horizontal, int position)
    {
        const int bar = horizontal ? SB_HORZ : SB_VERT;
        int& previous = horizontal ? app.scrollX : app.scrollY;
        SCROLLINFO info = {};
        info.cbSize = sizeof(info);
        info.fMask = SIF_POS;
        info.nPos = position;
        SetScrollInfo(app.window, bar, &info, TRUE);
        GetScrollInfo(app.window, bar, &info);
        const int delta = previous - info.nPos;
        previous = info.nPos;
        if (delta != 0)
        {
            ScrollWindowEx(app.window, horizontal ? delta : 0, horizontal ? 0 : delta,
                           nullptr, nullptr, nullptr, nullptr, SW_SCROLLCHILDREN | SW_INVALIDATE);
        }
    }

    /// @brief Adjusts the scroll ranges and viewport offsets to the current client size.
    void UpdateScrollbars()
    {
        RECT client = {};
        GetClientRect(app.window, &client);
        SCROLLINFO info = {};
        info.cbSize = sizeof(info);
        info.fMask = SIF_RANGE | SIF_PAGE;
        info.nMin = 0;
        info.nMax = WindowWidth - 1;
        info.nPage = static_cast<UINT>(client.right);
        SetScrollInfo(app.window, SB_HORZ, &info, TRUE);
        info.nMax = WindowHeight - 1;
        info.nPage = static_cast<UINT>(client.bottom);
        SetScrollInfo(app.window, SB_VERT, &info, TRUE);
        ScrollTo(true, app.scrollX);
        ScrollTo(false, app.scrollY);
    }

    /// @brief Scrolls the viewport to bring the focused control into view.
    /// @param control Child window to bring into the visible client area.
    void RevealFocusedControl(HWND control)
    {
        if (!IsChild(app.window, control))
        {
            return;
        }
        RECT field = {}, client = {};
        GetWindowRect(control, &field);
        MapWindowPoints(HWND_DESKTOP, app.window, reinterpret_cast<POINT*>(&field), 2);
        GetClientRect(app.window, &client);
        InflateRect(&field, 8, 8);
        const int dx = field.left < 0 ? field.left : std::max(0L, field.right - client.right);
        const int dy = field.top < 0 ? field.top : std::max(0L, field.bottom - client.bottom);
        if (dx != 0)
        {
            ScrollTo(true, app.scrollX + dx);
        }
        if (dy != 0)
        {
            ScrollTo(false, app.scrollY + dy);
        }
    }

    /// @brief Dispatches main window input, timer ticks, tray events, painting, and cleanup.
    /// @param window Window receiving the message.
    /// @param message Win32 message identifier.
    /// @param wParam First message-specific value supplied by the sender.
    /// @param lParam Second message-specific value supplied by the sender.
    LRESULT CALLBACK WindowProcedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
    {
        if (message == TaskbarCreated)
        {
            // Explorer restarts discard tray icons; never leave the timer inaccessible.
            const bool wasInTray = app.trayAdded;
            app.trayAdded = false;
            if (wasInTray && !AddTrayIcon())
            {
                RestoreWindow();
            }
            return 0;
        }
        switch (message)
        {
            case WM_CREATE:
            {
                app.window = window;
                const BOOL darkCaption = TRUE;
                // DWMWA_USE_IMMERSIVE_DARK_MODE is absent from older SDK headers.
                DwmSetWindowAttribute(window, 20, &darkCaption, sizeof(darkCaption));
                LoadSettings();
                LoadPhase();
                LoadRuntime();
                Gdiplus::GdiplusStartupInput graphicsInput;
                if (Gdiplus::GdiplusStartup(&app.graphicsToken, &graphicsInput, nullptr) != Gdiplus::Ok)
                {
                    return -1;
                }
                app.background = CreateSolidBrush(Ui::Background);
                app.cardBrush = CreateSolidBrush(Ui::Surface);
                app.fieldBrush = CreateSolidBrush(Ui::Field);
                app.font = CreateFontW(-16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                       DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
                app.titleFont = CreateFontW(-25, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                                            DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Bahnschrift");
                app.timerFont = CreateFontW(-62, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                            DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Consolas");
                app.smallFont = CreateFontW(-14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                            DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
                app.inputFont = CreateFontW(-21, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                                            DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Consolas");
                app.statFont = CreateFontW(-25, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                                           DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Bahnschrift");
                CreateControls();
                if (SetTimer(window, TimerId, 250, nullptr) == 0)
                {
                    MessageBoxW(window, Tr(Strings::TimerFailure), Tr(Strings::Error), MB_ICONERROR);
                    return -1;
                }
                Refresh();
                return 0;
            }
            case WM_COMMAND:
            {
                switch (LOWORD(wParam))
                {
                    case LanguageSwitch:
                        if (HIWORD(wParam) == CBN_SELCHANGE || HIWORD(wParam) == CBN_DROPDOWN
                            || HIWORD(wParam) == CBN_CLOSEUP)
                        {
                            InvalidateRect(reinterpret_cast<HWND>(lParam), nullptr, FALSE);
                        }
                        if (HIWORD(wParam) == CBN_SELCHANGE)
                        {
                            const LRESULT index = SendDlgItemMessageW(window, LanguageSwitch, CB_GETCURSEL, 0, 0);
                            if (index < 0 || index >= Strings::LanguageCount || index == app.language)
                            {
                                break;
                            }
                            app.language = static_cast<Strings::Language>(index);
                            if (app.notification)
                            {
                                SetWindowTextW(app.notification, Tr(Strings::NotificationWindow));
                                SetDlgItemTextW(app.notification, TrayOpen, Tr(Strings::OpenTimer));
                                InvalidateRect(app.notification, nullptr, FALSE);
                            }
                            RefreshControlLabels();
                            Refresh();
                            SavePreferences();
                        }
                        break;
                    case FocusMinutes:
                    case ShortMinutes:
                    case LongMinutes:
                    case CycleLength:
                        if (HIWORD(wParam) == EN_CHANGE)
                        {
                            UpdateIntervalControls();
                        }
                        else if (HIWORD(wParam) == EN_SETFOCUS || HIWORD(wParam) == EN_KILLFOCUS)
                        {
                            InvalidateRect(window, nullptr, FALSE);
                        }
                        break;
                    case Start:
                        Toggle();
                        break;
                    case Reset:
                        app.running = false;
                        app.restoredSession = false;
                        LoadPhase();
                        SaveRuntime();
                        Refresh();
                        break;
                    case Skip:
                        Advance(false);
                        break;
                    case Apply:
                        ApplySettings();
                        break;
                    case AutoStart:
                    case CloseToTray:
                    case SoundEnabled:
                        if (HIWORD(wParam) == BN_CLICKED)
                        {
                            app.autoStartEnabled = SendMessageW(app.autoStart, BM_GETCHECK, 0, 0) == BST_CHECKED;
                            app.closeToTrayEnabled = SendMessageW(app.closeToTray, BM_GETCHECK, 0, 0) == BST_CHECKED;
                            app.soundEnabledSetting = SendMessageW(app.soundEnabled, BM_GETCHECK, 0, 0) == BST_CHECKED;
                            SavePreferences();
                        }
                        break;
                    case StartAtLogin:
                        if (HIWORD(wParam) == BN_CLICKED)
                        {
                            ChangeStartupShortcut();
                        }
                        break;
                    case PreviewNotification:
                        ShowNotification(Strings::PreviewTitle, Strings::PreviewBody);
                        if (app.soundEnabledSetting)
                        {
                            MessageBeep(MB_ICONASTERISK);
                        }
                        break;
                    case NewSession:
                        if ((app.running || app.remaining != app.duration || app.phase != Phase::Focus || app.completed > 0)
                            && MessageBoxW(window, Tr(Strings::SessionPrompt),
                                           Tr(Strings::NewSession), MB_YESNO | MB_ICONQUESTION) != IDYES)
                        {
                            break;
                        }
                        BeginNewSession();
                        break;
                    case TrayOpen:
                        RestoreWindow();
                        break;
                    case TrayToggle:
                        Toggle();
                        break;
                    case TrayExit:
                        DestroyWindow(window);
                        break;
                }
                return 0;
            }
            case TrayMessage:
            {
                if (lParam == WM_LBUTTONUP || lParam == WM_LBUTTONDBLCLK)
                {
                    RestoreWindow();
                }
                else if (lParam == WM_RBUTTONUP || lParam == WM_CONTEXTMENU)
                {
                    HMENU menu = CreatePopupMenu();
                    AppendMenuW(menu, MF_STRING, TrayOpen, Tr(Strings::OpenTimer));
                    AppendMenuW(menu, MF_STRING, TrayToggle, app.running ? Tr(Strings::Pause) :
                                (app.remaining < app.duration ? Tr(Strings::Resume) : Tr(Strings::Start)));
                    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
                    AppendMenuW(menu, MF_STRING, TrayExit, Tr(Strings::Exit));
                    POINT cursor = {};
                    GetCursorPos(&cursor);
                    SetForegroundWindow(window);
                    const UINT command = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON,
                                                         cursor.x, cursor.y, 0, window, nullptr);
                    DestroyMenu(menu);
                    PostMessageW(window, WM_NULL, 0, 0);
                    if (command != 0)
                    {
                        SendMessageW(window, WM_COMMAND, command, 0);
                    }
                }
                return 0;
            }
            case WM_CLOSE:
                if (SendMessageW(app.closeToTray, BM_GETCHECK, 0, 0) == BST_CHECKED)
                {
                    if (AddTrayIcon())
                    {
                        ShowWindow(window, SW_HIDE);
                    }
                    else
                    {
                        MessageBoxW(window, Tr(Strings::TrayFailure),
                                    L"Pomodoro", MB_OK | MB_ICONWARNING);
                    }
                }
                else
                {
                    DestroyWindow(window);
                }
                return 0;
            case WM_TIMER:
            {
                UpdateClock();
                const bool dayChanged = EnsureDailyStatistics();
                if (dayChanged || ((app.running || app.runtimeSaveFailed)
                    && GetTickCount64() - app.lastCheckpoint >= 10000))
                {
                    const bool saveFailed = app.runtimeSaveFailed;
                    SaveRuntime();
                    if (dayChanged || saveFailed != app.runtimeSaveFailed)
                    {
                        InvalidateRect(window, nullptr, FALSE);
                    }
                }
                return 0;
            }
            case WM_SIZE:
                if (wParam != SIZE_MINIMIZED)
                {
                    UpdateScrollbars();
                }
                return 0;
            case WM_MOUSEWHEEL:
                app.wheelDelta += static_cast<short>(HIWORD(wParam));
                ScrollTo(false, app.scrollY - (app.wheelDelta / WHEEL_DELTA) * 96);
                app.wheelDelta %= WHEEL_DELTA;
                return 0;
            case WM_HSCROLL:
            case WM_VSCROLL:
            {
                const bool horizontal = message == WM_HSCROLL;
                SCROLLINFO info = {};
                info.cbSize = sizeof(info);
                info.fMask = SIF_ALL;
                GetScrollInfo(window, horizontal ? SB_HORZ : SB_VERT, &info);
                int position = info.nPos;
                switch (LOWORD(wParam))
                {
                    case SB_LINEUP:
                        position -= 32;
                        break;
                    case SB_LINEDOWN:
                        position += 32;
                        break;
                    case SB_PAGEUP:
                        position -= static_cast<int>(info.nPage);
                        break;
                    case SB_PAGEDOWN:
                        position += static_cast<int>(info.nPage);
                        break;
                    case SB_THUMBTRACK:
                    case SB_THUMBPOSITION:
                        position = info.nTrackPos;
                        break;
                    case SB_TOP:
                        position = 0;
                        break;
                    case SB_BOTTOM:
                        position = info.nMax;
                        break;
                }
                ScrollTo(horizontal, position);
                return 0;
            }
            case WM_QUERYENDSESSION:
                SaveRuntime();
                return TRUE;
            case WM_PAINT:
                Paint();
                return 0;
            case WM_PRINTCLIENT:
                RenderMain(reinterpret_cast<HDC>(wParam));
                return 0;
            case WM_NOTIFY:
            {
                const auto& header = *reinterpret_cast<NMHDR*>(lParam);
                if (header.code == NM_CUSTOMDRAW
                    && (GetWindowLongPtrW(header.hwndFrom, GWL_STYLE) & BS_TYPEMASK) == BS_AUTOCHECKBOX)
                {
                    const auto& draw = *reinterpret_cast<NMCUSTOMDRAW*>(lParam);
                    if (draw.dwDrawStage == CDDS_PREPAINT)
                    {
                        Ui::Checkbox(draw, app.font);
                        return CDRF_SKIPDEFAULT;
                    }
                }
                return CDRF_DODEFAULT;
            }
            case WM_MEASUREITEM:
            {
                auto& item = *reinterpret_cast<MEASUREITEMSTRUCT*>(lParam);
                if (item.CtlID == LanguageSwitch)
                {
                    item.itemHeight = 32;
                    return TRUE;
                }
                return FALSE;
            }
            case WM_DRAWITEM:
            {
                const auto& item = *reinterpret_cast<DRAWITEMSTRUCT*>(lParam);
                if (item.CtlID == LanguageSwitch)
                {
                    if (item.itemState & ODS_COMBOBOXEDIT)
                    {
                        InvalidateRect(item.hwndItem, nullptr, FALSE);
                    }
                    else if (item.itemID < Strings::LanguageCount)
                    {
                        const bool selected = (item.itemState & ODS_SELECTED) != 0;
                        RECT area = item.rcItem;
                        Ui::Rect(item.hDC, area.left, area.top, area.right - area.left, area.bottom - area.top,
                                 selected ? Ui::Lime : Ui::Field);
                        area.left += 12;
                        Ui::Text(item.hDC, Strings::Languages[item.itemID].name, app.font, selected ? Ui::Field : Ui::Ink, area);
                    }
                    return TRUE;
                }
                Ui::Button(item, app.font, item.CtlID == Apply ? Ui::Lime : Accent(),
                           item.CtlID == Start || item.CtlID == Apply, item.CtlID == NewSession ? Ui::Background : Ui::Surface);
                return TRUE;
            }
            case WM_ERASEBKGND:
                return 1;
            case WM_CTLCOLORLISTBOX:
                SetBkColor(reinterpret_cast<HDC>(wParam), Ui::Field);
                SetTextColor(reinterpret_cast<HDC>(wParam), Ui::Ink);
                return reinterpret_cast<LRESULT>(app.fieldBrush);
            case WM_CTLCOLORSTATIC:
            case WM_CTLCOLORBTN:
                SetBkColor(reinterpret_cast<HDC>(wParam), Ui::Surface);
                SetTextColor(reinterpret_cast<HDC>(wParam), Ui::Muted);
                return reinterpret_cast<LRESULT>(app.cardBrush);
            case WM_CTLCOLOREDIT:
                SetBkColor(reinterpret_cast<HDC>(wParam), Ui::Field);
                SetTextColor(reinterpret_cast<HDC>(wParam), Ui::Ink);
                return reinterpret_cast<LRESULT>(app.fieldBrush);
            case WM_DESTROY:
                SaveRuntime();
                KillTimer(window, TimerId);
                if (app.trayAdded)
                {
                    Shell_NotifyIconW(NIM_DELETE, &app.tray);
                }
                if (app.notification)
                {
                    DestroyWindow(app.notification);
                }
                DeleteObject(app.font);
                DeleteObject(app.titleFont);
                DeleteObject(app.timerFont);
                DeleteObject(app.smallFont);
                DeleteObject(app.inputFont);
                DeleteObject(app.statFont);
                DeleteObject(app.background);
                DeleteObject(app.cardBrush);
                DeleteObject(app.fieldBrush);
                if (app.graphicsToken)
                {
                    Gdiplus::GdiplusShutdown(app.graphicsToken);
                }
                PostQuitMessage(0);
                return 0;
            default:
                return DefWindowProcW(window, message, wParam, lParam);
        }
    }
}

/// @brief Enforces single-instance startup and runs the Win32 message loop.
/// @param instance Module handle used to register classes and load resources.
/// @param previousInstance Legacy instance handle supplied by Windows (always null).
/// @param commandLine Command line excluding the executable name, unused by the timer.
/// @param show Initial window display mode passed to ShowWindow.
int WINAPI WinMain(HINSTANCE instance, [[maybe_unused]] HINSTANCE previousInstance,
                   [[maybe_unused]] LPSTR commandLine, int show)
{
    SingleInstanceGuard instanceGuard(L"Local\\Pomodomer.SingleInstance.v1");
    if (!instanceGuard.handle)
    {
        LoadSettings();
        MessageBoxW(nullptr, Tr(Strings::InstanceFailure), L"Pomodoro", MB_OK | MB_ICONERROR);
        return 1;
    }
    // Older builds also use this window class, so reopening them preserves their active timer.
    HWND existing = FindWindowW(L"PomodomerWindow", nullptr);
    if (instanceGuard.alreadyExists || existing)
    {
        for (int attempt = 0; !existing && attempt < 60; ++attempt)
        {
            Sleep(50);
            existing = FindWindowW(L"PomodomerWindow", nullptr);
        }
        if (existing)
        {
            SetForegroundWindow(existing);
            PostMessageW(existing, WM_COMMAND, TrayOpen, 0);
            return 0;
        }
        LoadSettings();
        MessageBoxW(nullptr, Tr(Strings::Starting),
                    L"Pomodoro", MB_OK | MB_ICONINFORMATION);
        return 0;
    }
    // Windows scales this fixed-size interface automatically on high-DPI displays.
    WNDCLASSW windowClass = {};
    windowClass.lpfnWndProc = WindowProcedure;
    windowClass.hInstance = instance;
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    windowClass.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(IDI_POMODOMER));
    windowClass.lpszClassName = L"PomodomerWindow";
    if (!RegisterClassW(&windowClass))
    {
        return 1;
    }
    WNDCLASSW notificationClass = {};
    notificationClass.lpfnWndProc = NotificationProcedure;
    notificationClass.hInstance = instance;
    notificationClass.hCursor = LoadCursorW(nullptr, IDC_HAND);
    notificationClass.lpszClassName = L"PomodomerNotification";
    if (!RegisterClassW(&notificationClass))
    {
        return 1;
    }

    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;
    RECT size = {0, 0, WindowWidth, WindowHeight};
    AdjustWindowRect(&size, style, FALSE);
    RECT work = {};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    const int width = std::min(size.right - size.left, work.right - work.left - 32);
    const int height = std::min(size.bottom - size.top, work.bottom - work.top - 32);
    HWND window = CreateWindowExW(WS_EX_CONTROLPARENT, windowClass.lpszClassName,
                                   L"Pomodoro", style, work.left + (work.right - work.left - width) / 2,
                                   work.top + (work.bottom - work.top - height) / 2, width, height,
                                   nullptr, nullptr, instance, nullptr);
    if (!window)
    {
        return 1;
    }
    SendMessageW(window, WM_SETICON, ICON_SMALL,
                 reinterpret_cast<LPARAM>(LoadImageW(instance, MAKEINTRESOURCEW(IDI_POMODOMER), IMAGE_ICON,
                                                    GetSystemMetrics(SM_CXSMICON),
                                                    GetSystemMetrics(SM_CYSMICON), LR_SHARED)));
    ShowWindow(window, show);
    UpdateWindow(window);

    MSG message = {};
    int result = 0;
    while ((result = GetMessageW(&message, nullptr, 0, 0)) > 0)
    {
        if (message.message == WM_KEYDOWN && message.wParam == VK_SPACE
            && (message.hwnd == window || message.hwnd == app.startButton))
        {
            if ((message.lParam & (1LL << 30)) == 0)
            {
                Toggle();
            }
            continue;
        }
        const bool tab = message.message == WM_KEYDOWN && message.wParam == VK_TAB;
        if (!IsDialogMessageW(window, &message))
        {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        else if (tab)
        {
            RevealFocusedControl(GetFocus());
        }
    }
    return result == -1 ? 1 : static_cast<int>(message.wParam);
}
