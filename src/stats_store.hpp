#pragma once

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "slip_detector.hpp"

namespace capslip {

inline std::wstring GetDataDirectory() {
    wchar_t buffer[MAX_PATH]{};
    const DWORD len = GetEnvironmentVariableW(L"LOCALAPPDATA", buffer, MAX_PATH);
    if (len == 0 || len >= MAX_PATH) {
        return L".";
    }
    return std::wstring(buffer, len) + L"\\CapSlip";
}

inline std::wstring GetStatsFilePath() {
    return GetDataDirectory() + L"\\stats.json";
}

inline std::wstring GetConfigFilePath() {
    return GetDataDirectory() + L"\\config.json";
}

inline std::uint64_t ParseJsonUint(const char* json, const char* key, std::uint64_t fallback = 0) noexcept {
    const char* found = std::strstr(json, key);
    if (found == nullptr) {
        return fallback;
    }
    const char* colon = std::strchr(found + std::strlen(key), ':');
    if (colon == nullptr) {
        return fallback;
    }
    return std::strtoull(colon + 1, nullptr, 10);
}

inline bool ReadSmallFile(const std::wstring& filePath, char* buffer, DWORD bufferSize) noexcept {
    HANDLE file = CreateFileW(
        filePath.c_str(),
        GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        nullptr,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        nullptr
    );
    if (file == INVALID_HANDLE_VALUE) {
        return false;
    }

    DWORD bytesRead = 0;
    const BOOL ok = ReadFile(file, buffer, bufferSize - 1, &bytesRead, nullptr);
    CloseHandle(file);
    if (!ok || bytesRead == 0) {
        return false;
    }
    buffer[bytesRead] = '\0';
    return true;
}

inline bool WriteSmallFile(const std::wstring& dirPath, const std::wstring& filePath, const char* data, int len) noexcept {
    if (len <= 0) {
        return false;
    }
    CreateDirectoryW(dirPath.c_str(), nullptr);

    HANDLE file = CreateFileW(
        filePath.c_str(),
        GENERIC_WRITE,
        FILE_SHARE_READ,
        nullptr,
        CREATE_ALWAYS,
        FILE_ATTRIBUTE_NORMAL,
        nullptr
    );
    if (file == INVALID_HANDLE_VALUE) {
        return false;
    }

    DWORD bytesWritten = 0;
    const BOOL ok = WriteFile(file, data, static_cast<DWORD>(len), &bytesWritten, nullptr);
    CloseHandle(file);
    return ok != FALSE && bytesWritten == static_cast<DWORD>(len);
}

inline std::uint64_t LoadWindowMs(const std::wstring& configPath) noexcept {
    char buffer[256]{};
    if (!ReadSmallFile(configPath, buffer, sizeof(buffer))) {
        return SlipDetector::kDefaultWindowMs;
    }
    return SlipDetector::ClampWindowMs(ParseJsonUint(buffer, "\"window_ms\"", SlipDetector::kDefaultWindowMs));
}

inline bool SaveWindowMs(const std::wstring& dirPath, const std::wstring& configPath, std::uint64_t windowMs) noexcept {
    char payload[128]{};
    const int written = std::snprintf(
        payload,
        sizeof(payload),
        "{\n  \"window_ms\": %llu\n}\n",
        static_cast<unsigned long long>(SlipDetector::ClampWindowMs(windowMs))
    );
    if (written <= 0 || static_cast<std::size_t>(written) >= sizeof(payload)) {
        return false;
    }
    return WriteSmallFile(dirPath, configPath, payload, written);
}

inline SlipStats LoadStats(const std::wstring& filePath) noexcept {
    char buffer[1024]{};
    if (!ReadSmallFile(filePath, buffer, sizeof(buffer))) {
        return {};
    }

    SlipStats stats;
    stats.blocked = ParseJsonUint(buffer, "\"blocked\"");
    stats.allowed = ParseJsonUint(buffer, "\"allowed\"");

    stats.blockedBuckets[0] = ParseJsonUint(buffer, "\"blocked_0_150ms\"");
    stats.blockedBuckets[1] = ParseJsonUint(buffer, "\"blocked_151_300ms\"");
    stats.blockedBuckets[2] = ParseJsonUint(buffer, "\"blocked_301_500ms\"");
    stats.blockedBuckets[3] = ParseJsonUint(buffer, "\"blocked_501_750ms\"");
    stats.blockedBuckets[4] = ParseJsonUint(buffer, "\"blocked_751_plus_ms\"");

    stats.allowedBuckets[0] = ParseJsonUint(buffer, "\"allowed_0_500ms\"");
    stats.allowedBuckets[1] = ParseJsonUint(buffer, "\"allowed_501_900ms\"");
    stats.allowedBuckets[2] = ParseJsonUint(buffer, "\"allowed_901_1500ms\"");
    stats.allowedBuckets[3] = ParseJsonUint(buffer, "\"allowed_1501_3000ms\"");
    stats.allowedBuckets[4] = ParseJsonUint(buffer, "\"allowed_3001_plus_ms\"");
    return stats;
}

inline bool SaveStats(
    const std::wstring& dirPath,
    const std::wstring& filePath,
    std::uint64_t activeWindowMs,
    const SlipStats& stats
) noexcept {
    char payload[768]{};
    const int written = std::snprintf(
        payload,
        sizeof(payload),
        "{\n"
        "  \"active_window_ms\": %llu,\n"
        "  \"blocked\": %llu,\n"
        "  \"allowed\": %llu,\n"
        "  \"blocked_0_150ms\": %llu,\n"
        "  \"blocked_151_300ms\": %llu,\n"
        "  \"blocked_301_500ms\": %llu,\n"
        "  \"blocked_501_750ms\": %llu,\n"
        "  \"blocked_751_plus_ms\": %llu,\n"
        "  \"allowed_0_500ms\": %llu,\n"
        "  \"allowed_501_900ms\": %llu,\n"
        "  \"allowed_901_1500ms\": %llu,\n"
        "  \"allowed_1501_3000ms\": %llu,\n"
        "  \"allowed_3001_plus_ms\": %llu\n"
        "}\n",
        static_cast<unsigned long long>(activeWindowMs),
        static_cast<unsigned long long>(stats.blocked),
        static_cast<unsigned long long>(stats.allowed),
        static_cast<unsigned long long>(stats.blockedBuckets[0]),
        static_cast<unsigned long long>(stats.blockedBuckets[1]),
        static_cast<unsigned long long>(stats.blockedBuckets[2]),
        static_cast<unsigned long long>(stats.blockedBuckets[3]),
        static_cast<unsigned long long>(stats.blockedBuckets[4]),
        static_cast<unsigned long long>(stats.allowedBuckets[0]),
        static_cast<unsigned long long>(stats.allowedBuckets[1]),
        static_cast<unsigned long long>(stats.allowedBuckets[2]),
        static_cast<unsigned long long>(stats.allowedBuckets[3]),
        static_cast<unsigned long long>(stats.allowedBuckets[4])
    );
    if (written <= 0 || static_cast<std::size_t>(written) >= sizeof(payload)) {
        return false;
    }
    return WriteSmallFile(dirPath, filePath, payload, written);
}

} // namespace capslip
