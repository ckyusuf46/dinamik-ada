#pragma once

#include <windows.h>
#include <atomic>
#include <shlobj.h>
#include <strsafe.h>
#include <cstdarg>
#include <cwctype>
#include <string>

#ifndef WH_MOD_ID
#define WH_MOD_ID L"dinamik-ada-standalone"
#endif
#ifndef WH_MOD_VERSION
#define WH_MOD_VERSION L"1.5.0"
#endif

inline constexpr UINT kStandaloneSettingsRequestMessage = WM_APP + 42;
inline constexpr UINT kStandaloneCloseRequestMessage = WM_APP + 43;
inline constexpr UINT kHotkeyStatusChangedMessage = WM_APP + 0x54;
inline std::atomic<unsigned> g_hotkeyConflictFlags{0};

inline BOOL CALLBACK StandaloneHostWindowProc(HWND window, LPARAM context) {
    auto* result = reinterpret_cast<HWND*>(context);
    wchar_t className[128]{};
    if (GetClassNameW(window, className, ARRAYSIZE(className)) &&
        _wcsicmp(className, L"DinamikAda.StandaloneHost") == 0) {
        *result = window;
        return FALSE;
    }
    return TRUE;
}

inline HWND FindStandaloneHostWindow() {
    HWND result = nullptr;
    EnumWindows(StandaloneHostWindowProc, reinterpret_cast<LPARAM>(&result));
    return result;
}

inline std::wstring StandaloneConfigPath() {
    PWSTR local = nullptr;
    std::wstring path;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local))) {
        path = local;
        CoTaskMemFree(local);
        path += L"\\Dinamik Ada\\ayarlar.ini";
    }
    return path;
}

inline std::wstring StandaloneStoragePath() {
    PWSTR local = nullptr;
    std::wstring path;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local))) {
        path = local;
        CoTaskMemFree(local);
        path += L"\\Dinamik Ada\\Depolama";
        CreateDirectoryW(path.c_str(), nullptr);
    }
    return path;
}

inline std::wstring StandaloneRead(PCWSTR section, PCWSTR key, PCWSTR fallback = L"") {
    wchar_t buffer[4096]{};
    const auto path = StandaloneConfigPath();
    if (path.empty()) return fallback;
    GetPrivateProfileStringW(section, key, fallback, buffer, ARRAYSIZE(buffer), path.c_str());
    return buffer;
}

inline int Wh_GetIntSetting(PCWSTR name, ...) {
    std::wstring full = name ? name : L"";
    const auto dot = full.find(L'.');
    if (dot == std::wstring::npos) return 0;
    const auto value = StandaloneRead(full.substr(0, dot).c_str(), full.substr(dot + 1).c_str());
    if (value.empty()) return 0;
    if (_wcsicmp(value.c_str(), L"true") == 0) return 1;
    if (_wcsicmp(value.c_str(), L"false") == 0) return 0;
    wchar_t* end = nullptr;
    const long parsed = wcstol(value.c_str(), &end, 10);
    return end == value.c_str() ? 0 : static_cast<int>(parsed);
}

inline PWSTR Wh_GetStringSetting(PCWSTR name, ...) {
    std::wstring full = name ? name : L"";
    const auto dot = full.find(L'.');
    std::wstring value;
    if (dot != std::wstring::npos) {
        value = StandaloneRead(full.substr(0, dot).c_str(), full.substr(dot + 1).c_str());
    }
    auto* result = static_cast<PWSTR>(LocalAlloc(LMEM_FIXED, (value.size() + 1) * sizeof(wchar_t)));
    if (result) StringCchCopyW(result, value.size() + 1, value.c_str());
    return result;
}

inline void Wh_FreeStringSetting(PCWSTR value) { if (value) LocalFree(const_cast<PWSTR>(value)); }

inline int Wh_GetIntValue(PCWSTR name, int defaultValue) {
    const auto value = StandaloneRead(L"Yerel", name, L"#missing#");
    if (value == L"#missing#") return defaultValue;
    return _wtoi(value.c_str());
}

inline BOOL Wh_SetIntValue(PCWSTR name, int value) {
    const auto path = StandaloneConfigPath();
    if (path.empty()) return FALSE;
    const auto dir = path.substr(0, path.find_last_of(L"\\/"));
    CreateDirectoryW(dir.c_str(), nullptr);
    wchar_t buffer[32]; StringCchPrintfW(buffer, ARRAYSIZE(buffer), L"%d", value);
    return WritePrivateProfileStringW(L"Yerel", name, buffer, path.c_str());
}

inline size_t Wh_GetModStoragePath(PWSTR buffer, size_t capacity) {
    const auto path = StandaloneStoragePath();
    if (path.empty() || path.size() + 1 > capacity) return 0;
    StringCchCopyW(buffer, capacity, path.c_str());
    return path.size();
}

inline void Wh_Log(PCWSTR format, ...) {
    if (!format) return;
    // Keep only actionable diagnostic messages; the upstream debug stream also
    // contains track titles and file names, which do not belong in a local log.
    std::wstring probe(format);
    for (auto& ch : probe) ch = static_cast<wchar_t>(towlower(ch));
    const wchar_t* markers[] = {L"failed", L"error", L"denied", L"unavailable",
                                L"exception", L"could not", L"no createprocess",
                                L"reloading settings", L"standalonelyrics", L"ping kaynağı",
                                };
    bool actionable = false;
    for (const auto* marker : markers) {
        if (probe.find(marker) != std::wstring::npos) { actionable = true; break; }
    }
    if (!actionable) return;

    wchar_t message[2048]{};
    va_list args;
    va_start(args, format);
    StringCchVPrintfW(message, ARRAYSIZE(message), format, args);
    va_end(args);

    const auto config = StandaloneConfigPath();
    if (config.empty()) return;
    std::wstring logPath = config.substr(0, config.find_last_of(L"\\/"));
    logPath += L"\\dinamik-ada.log";
    HANDLE file = CreateFileW(logPath.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ,
                              nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;
    LARGE_INTEGER length{};
    if (GetFileSizeEx(file, &length) && length.QuadPart == 0) {
        const WORD bom = 0xFEFF;
        DWORD written{};
        WriteFile(file, &bom, sizeof(bom), &written, nullptr);
    }
    SYSTEMTIME now{}; GetLocalTime(&now);
    wchar_t line[2304]{};
    const int chars = _snwprintf_s(line, ARRAYSIZE(line), _TRUNCATE,
        L"%04u-%02u-%02u %02u:%02u:%02u  %s\r\n",
        now.wYear, now.wMonth, now.wDay, now.wHour, now.wMinute, now.wSecond, message);
    if (chars > 0) {
        DWORD written{};
        WriteFile(file, line, static_cast<DWORD>(chars * sizeof(wchar_t)), &written, nullptr);
    }
    CloseHandle(file);
}
inline BOOL Wh_SetFunctionHook(void*, void*, void**) { return TRUE; }
inline void Wh_OpenStandaloneSettings() {
    HWND host = FindStandaloneHostWindow();
    if (host) PostMessageW(host, kStandaloneSettingsRequestMessage, 0, 0);
}
inline void Wh_CloseStandaloneApp() {
    HWND host = FindStandaloneHostWindow();
    if (host) PostMessageW(host, kStandaloneCloseRequestMessage, 0, 0);
}
