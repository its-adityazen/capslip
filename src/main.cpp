#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>

#include <cstdio>
#include <cstdlib>
#include <cwchar>

#include "slip_detector.hpp"
#include "stats_store.hpp"

namespace {

constexpr UINT_PTR kFlushTimerId = 1;
constexpr UINT kFlushIntervalMs = 15000;
constexpr UINT kMsgSetWindowMs = WM_APP + 1;
constexpr UINT kMsgResetStats = WM_APP + 2;
constexpr wchar_t kWindowClassName[] = L"CapSlipHiddenWindow";

struct ScopedHandle {
    HANDLE handle = nullptr;
    ~ScopedHandle() {
        if (handle != nullptr) {
            CloseHandle(handle);
        }
    }
    ScopedHandle(const ScopedHandle&) = delete;
    ScopedHandle& operator=(const ScopedHandle&) = delete;
};

struct ScopedHook {
    HHOOK hook = nullptr;
    ~ScopedHook() {
        if (hook != nullptr) {
            UnhookWindowsHookEx(hook);
        }
    }
    ScopedHook(const ScopedHook&) = delete;
    ScopedHook& operator=(const ScopedHook&) = delete;
};

capslip::SlipDetector g_detector;
HHOOK g_hookHandle = nullptr;
std::wstring g_dataDir;
std::wstring g_statsFile;
std::wstring g_configFile;

void FlushStatsIfDirty() noexcept {
    if (!g_detector.IsDirty()) {
        return;
    }
    if (capslip::SaveStats(g_dataDir, g_statsFile, g_detector.WindowMs(), g_detector.Stats())) {
        g_detector.ClearDirty();
    }
}

void EnsureConsole() noexcept {
    if (GetFileType(GetStdHandle(STD_OUTPUT_HANDLE)) != FILE_TYPE_UNKNOWN) {
        return;
    }
    if (AttachConsole(ATTACH_PARENT_PROCESS) || AllocConsole()) {
        FILE* stream = nullptr;
        freopen_s(&stream, "CONOUT$", "w", stdout);
    }
}

void NotifyRunningInstance(UINT msg, WPARAM wParam) noexcept {
    HWND hwnd = FindWindowW(kWindowClassName, nullptr);
    if (hwnd != nullptr) {
        PostMessageW(hwnd, msg, wParam, 0);
    }
}

LRESULT CALLBACK KeyboardHookProc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode != HC_ACTION) {
        return CallNextHookEx(g_hookHandle, nCode, wParam, lParam);
    }

    const auto* kb = reinterpret_cast<const KBDLLHOOKSTRUCT*>(lParam);

    // Leave synthetic keystrokes alone (remappers, macros, accessibility tools).
    if ((kb->flags & LLKHF_INJECTED) != 0) {
        return CallNextHookEx(g_hookHandle, nCode, wParam, lParam);
    }

    const bool isKeyDown = (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN);
    const bool isKeyUp = (wParam == WM_KEYUP || wParam == WM_SYSKEYUP);
    const bool isExtended = (kb->flags & LLKHF_EXTENDED) != 0;

    const bool shouldBlock = g_detector.ProcessKey(
        kb->vkCode,
        kb->scanCode,
        isExtended,
        isKeyDown,
        isKeyUp,
        GetTickCount64()
    );

    if (shouldBlock) {
        return 1;
    }

    return CallNextHookEx(g_hookHandle, nCode, wParam, lParam);
}

LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_TIMER:
            if (wParam == kFlushTimerId) {
                FlushStatsIfDirty();
            }
            return 0;
        case kMsgSetWindowMs:
            g_detector.SetWindowMs(static_cast<std::uint64_t>(wParam));
            capslip::SaveStats(g_dataDir, g_statsFile, g_detector.WindowMs(), g_detector.Stats());
            g_detector.ClearDirty();
            return 0;
        case kMsgResetStats:
            g_detector.ResetStats();
            FlushStatsIfDirty();
            return 0;
        case WM_QUERYENDSESSION:
            FlushStatsIfDirty();
            return TRUE;
        case WM_ENDSESSION:
            if (wParam != FALSE) {
                FlushStatsIfDirty();
            }
            return 0;
        case WM_DESTROY:
            FlushStatsIfDirty();
            PostQuitMessage(0);
            return 0;
        default:
            return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

int PrintStatsAndExit() {
    EnsureConsole();

    const std::uint64_t windowMs = capslip::LoadWindowMs(capslip::GetConfigFilePath());
    const capslip::SlipStats stats = capslip::LoadStats(capslip::GetStatsFilePath());
    const std::uint64_t total = stats.blocked + stats.allowed;
    const double blockRate = total > 0 ? (100.0 * static_cast<double>(stats.blocked) / static_cast<double>(total)) : 0.0;

    std::printf(
        "CapSlip Status & Stats\n"
        "  Active window: %llu ms\n"
        "  Total hits:    %llu (%.1f%% blocked)\n\n"
        "  Blocked (slips): %llu\n"
        "    0-150 ms:    %llu\n"
        "    151-300 ms:  %llu\n"
        "    301-500 ms:  %llu\n"
        "    501-750 ms:  %llu\n"
        "    751+ ms:     %llu\n\n"
        "  Allowed (manual): %llu\n"
        "    <=500 ms:       %llu\n"
        "    501-900 ms:     %llu\n"
        "    901-1500 ms:    %llu\n"
        "    1501-3000 ms:   %llu\n"
        "    >3000ms / idle: %llu\n",
        static_cast<unsigned long long>(windowMs),
        static_cast<unsigned long long>(total),
        blockRate,
        static_cast<unsigned long long>(stats.blocked),
        static_cast<unsigned long long>(stats.blockedBuckets[0]),
        static_cast<unsigned long long>(stats.blockedBuckets[1]),
        static_cast<unsigned long long>(stats.blockedBuckets[2]),
        static_cast<unsigned long long>(stats.blockedBuckets[3]),
        static_cast<unsigned long long>(stats.blockedBuckets[4]),
        static_cast<unsigned long long>(stats.allowed),
        static_cast<unsigned long long>(stats.allowedBuckets[0]),
        static_cast<unsigned long long>(stats.allowedBuckets[1]),
        static_cast<unsigned long long>(stats.allowedBuckets[2]),
        static_cast<unsigned long long>(stats.allowedBuckets[3]),
        static_cast<unsigned long long>(stats.allowedBuckets[4])
    );
    return 0;
}

int PrintHelpAndExit() {
    EnsureConsole();
    std::printf(
        "CapSlip CLI\n"
        "  capslip.exe              Run in background\n"
        "  capslip.exe --stats      Show active window_ms and bucketed stats\n"
        "  capslip.exe --get-ms     Print active window_ms\n"
        "  capslip.exe --set-ms N   Set slip window in ms (%llu-%llu) and apply live\n"
        "  capslip.exe --reset-stats Clear recorded stats\n",
        static_cast<unsigned long long>(capslip::SlipDetector::kMinWindowMs),
        static_cast<unsigned long long>(capslip::SlipDetector::kMaxWindowMs)
    );
    return 0;
}

int HandleCliIfPresent() {
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv == nullptr) {
        return -1;
    }

    int result = -1;
    if (argc >= 2) {
        const wchar_t* arg1 = argv[1];
        if (std::wcscmp(arg1, L"--stats") == 0) {
            result = PrintStatsAndExit();
        } else if (std::wcscmp(arg1, L"--get-ms") == 0) {
            EnsureConsole();
            const std::uint64_t ms = capslip::LoadWindowMs(capslip::GetConfigFilePath());
            std::printf("%llu ms\n", static_cast<unsigned long long>(ms));
            result = 0;
        } else if (std::wcscmp(arg1, L"--set-ms") == 0) {
            EnsureConsole();
            if (argc < 3) {
                std::printf("Usage: capslip.exe --set-ms <milliseconds>\n");
                result = 1;
            } else {
                const std::uint64_t requested = std::wcstoull(argv[2], nullptr, 10);
                const std::uint64_t clamped = capslip::SlipDetector::ClampWindowMs(requested);
                const std::wstring dir = capslip::GetDataDirectory();
                const std::wstring cfg = capslip::GetConfigFilePath();
                capslip::SaveWindowMs(dir, cfg, clamped);
                NotifyRunningInstance(kMsgSetWindowMs, static_cast<WPARAM>(clamped));
                std::printf("Active window set to %llu ms.\n", static_cast<unsigned long long>(clamped));
                result = 0;
            }
        } else if (std::wcscmp(arg1, L"--reset-stats") == 0) {
            EnsureConsole();
            const std::wstring dir = capslip::GetDataDirectory();
            const std::wstring statsPath = capslip::GetStatsFilePath();
            const std::uint64_t ms = capslip::LoadWindowMs(capslip::GetConfigFilePath());
            capslip::SaveStats(dir, statsPath, ms, {});
            NotifyRunningInstance(kMsgResetStats, 0);
            std::printf("Stats reset.\n");
            result = 0;
        } else if (std::wcscmp(arg1, L"--help") == 0 || std::wcscmp(arg1, L"-h") == 0) {
            result = PrintHelpAndExit();
        }
    }

    LocalFree(argv);
    return result;
}

} // namespace

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int) {
    const int cliExitCode = HandleCliIfPresent();
    if (cliExitCode >= 0) {
        return cliExitCode;
    }

    ScopedHandle instanceMutex{
        CreateMutexW(nullptr, TRUE, L"Local\\CapSlip_SingleInstance_Mutex")
    };
    if (instanceMutex.handle == nullptr || GetLastError() == ERROR_ALREADY_EXISTS) {
        return 0;
    }

    g_dataDir = capslip::GetDataDirectory();
    g_statsFile = capslip::GetStatsFilePath();
    g_configFile = capslip::GetConfigFilePath();

    const std::uint64_t activeWindowMs = capslip::LoadWindowMs(g_configFile);
    g_detector = capslip::SlipDetector(activeWindowMs, capslip::LoadStats(g_statsFile));

    WNDCLASSW wc{};
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = kWindowClassName;
    RegisterClassW(&wc);

    HWND hwnd = CreateWindowExW(
        0,
        kWindowClassName,
        L"CapSlip",
        WS_OVERLAPPED,
        0, 0, 0, 0,
        nullptr, nullptr, hInstance, nullptr
    );
    if (hwnd == nullptr) {
        return 1;
    }

    SetTimer(hwnd, kFlushTimerId, kFlushIntervalMs, nullptr);

    ScopedHook keyboardHook{
        SetWindowsHookExW(WH_KEYBOARD_LL, KeyboardHookProc, hInstance, 0)
    };
    if (keyboardHook.hook == nullptr) {
        return 1;
    }
    g_hookHandle = keyboardHook.hook;

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    FlushStatsIfDirty();
    return 0;
}
