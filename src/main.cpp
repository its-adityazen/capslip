#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "slip_detector.hpp"

namespace {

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

} // namespace

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int) {
    ScopedHandle instanceMutex{
        CreateMutexW(nullptr, TRUE, L"Local\\CapSlip_SingleInstance_Mutex")
    };
    if (instanceMutex.handle == nullptr || GetLastError() == ERROR_ALREADY_EXISTS) {
        return 0;
    }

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

    return 0;
}
