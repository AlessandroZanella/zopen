#include "launcher.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>
#include <shellapi.h>
#include <iostream>

namespace zopen {

namespace {

std::wstring utf8ToWide(const std::string& utf8) {
    if (utf8.empty()) return L"";
    int size = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(),
                                   static_cast<int>(utf8.size()), nullptr, 0);
    std::wstring wide(size, 0);
    MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(),
                        static_cast<int>(utf8.size()), wide.data(), size);
    return wide;
}

std::wstring buildCommandLine(const std::wstring& programPath,
                              const std::vector<std::string>& arguments,
                              const std::wstring& filePath) {
    std::wstring cmdLine = L"\"" + programPath + L"\"";

    for (const auto& arg : arguments) {
        cmdLine += L" " + utf8ToWide(arg);
    }

    cmdLine += L" \"" + filePath + L"\"";

    return cmdLine;
}

std::wstring buildArgumentsOnly(const std::vector<std::string>& arguments,
                                const std::wstring& filePath) {
    std::wstring args;

    for (const auto& arg : arguments) {
        if (!args.empty()) args += L" ";
        args += utf8ToWide(arg);
    }

    if (!args.empty()) args += L" ";
    args += L"\"" + filePath + L"\"";

    return args;
}

} // anonymous namespace

bool launchProgram(const std::wstring& programPath,
                   const std::vector<std::string>& arguments,
                   const std::wstring& filePath) {
    std::wstring cmdLine = buildCommandLine(programPath, arguments, filePath);

    STARTUPINFOW si = {};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi = {};

    if (!CreateProcessW(
            nullptr,
            cmdLine.data(),
            nullptr,
            nullptr,
            FALSE,
            0,
            nullptr,
            nullptr,
            &si,
            &pi)) {
        std::wcerr << L"Error: Could not start process. Error code: "
                   << GetLastError() << L"\n";
        return false;
    }

    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);

    return true;
}

bool launchAsAdmin(const std::wstring& programPath,
                   const std::vector<std::string>& arguments,
                   const std::wstring& filePath) {
    std::wstring args = buildArgumentsOnly(arguments, filePath);

    SHELLEXECUTEINFOW sei = {};
    sei.cbSize = sizeof(sei);
    sei.fMask = SEE_MASK_DEFAULT;
    sei.lpVerb = L"runas";
    sei.lpFile = programPath.c_str();
    sei.lpParameters = args.c_str();
    sei.nShow = SW_SHOWNORMAL;

    if (!ShellExecuteExW(&sei)) {
        DWORD error = GetLastError();
        if (error == ERROR_CANCELLED) {
            std::wcerr << L"Error: User cancelled the elevation request\n";
        } else {
            std::wcerr << L"Error: Could not start process as admin. Error code: "
                       << error << L"\n";
        }
        return false;
    }

    return true;
}

bool launchDefault(const std::wstring& filePath) {
    HINSTANCE result = ShellExecuteW(
        nullptr,
        L"open",
        filePath.c_str(),
        nullptr,
        nullptr,
        SW_SHOWNORMAL);

    if (reinterpret_cast<intptr_t>(result) <= 32) {
        std::wcerr << L"Error: Could not open file with default program. Error code: "
                   << reinterpret_cast<intptr_t>(result) << L"\n";
        return false;
    }

    return true;
}

bool launchDefaultAsAdmin(const std::wstring& filePath) {
    SHELLEXECUTEINFOW sei = {};
    sei.cbSize = sizeof(sei);
    sei.fMask = SEE_MASK_DEFAULT;
    sei.lpVerb = L"runas";
    sei.lpFile = filePath.c_str();
    sei.nShow = SW_SHOWNORMAL;

    if (!ShellExecuteExW(&sei)) {
        DWORD error = GetLastError();
        if (error == ERROR_CANCELLED) {
            std::wcerr << L"Error: User cancelled the elevation request\n";
        } else {
            std::wcerr << L"Error: Could not open file as admin. Error code: "
                       << error << L"\n";
        }
        return false;
    }

    return true;
}

} // namespace zopen
