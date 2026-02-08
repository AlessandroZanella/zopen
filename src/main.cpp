#include "config.hpp"
#include "launcher.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>
#include <iostream>
#include <string>
#include <vector>
#include <algorithm>
#include <filesystem>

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

std::string wideToUtf8(const std::wstring& wide) {
    if (wide.empty()) return "";
    int size = WideCharToMultiByte(CP_UTF8, 0, wide.c_str(),
                                   static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
    std::string utf8(size, 0);
    WideCharToMultiByte(CP_UTF8, 0, wide.c_str(),
                        static_cast<int>(wide.size()), utf8.data(), size, nullptr, nullptr);
    return utf8;
}

void printHelp() {
    std::cout << R"(zopen - Open files with configured programs

Usage: zopen [options] <file>

Options:
  -h, --help      Show this help message
  -l, --config    Show current configuration and config file path
  -d, --default   Open file with Windows default program
  -a, --admin     Open program with administrator privileges
  --name <name>   Force open with specified program name

Examples:
  zopen file.ui                Open file.ui with configured program
  zopen -d file.txt            Open file.txt with Windows default
  zopen --name qdesigner file  Open file with qdesigner program
  zopen -a file.exe            Open file.exe as administrator

Config file location: %APPDATA%\zopen\zopenconfig.json
)";
}

struct Options {
    bool showHelp = false;
    bool showConfig = false;
    bool useDefault = false;
    bool asAdmin = false;
    std::string forceProgramName;
    std::wstring filePath;
};

Options parseArgs(int argc, wchar_t* argv[]) {
    Options opts;

    for (int i = 1; i < argc; ++i) {
        std::wstring arg = argv[i];

        if (arg == L"-h" || arg == L"--help") {
            opts.showHelp = true;
        } else if (arg == L"-l" || arg == L"--config") {
            opts.showConfig = true;
        } else if (arg == L"-d" || arg == L"--default") {
            opts.useDefault = true;
        } else if (arg == L"-a" || arg == L"--admin") {
            opts.asAdmin = true;
        } else if (arg == L"--name") {
            if (i + 1 < argc) {
                opts.forceProgramName = wideToUtf8(argv[++i]);
            } else {
                std::cerr << "Error: --name requires a program name argument\n";
            }
        } else if (arg[0] != L'-') {
            if (opts.filePath.empty()) {
                opts.filePath = arg;
            }
        } else {
            std::wcerr << L"Unknown option: " << arg << L"\n";
        }
    }

    return opts;
}

std::string getFileExtension(const std::wstring& filePath) {
    std::filesystem::path path(filePath);
    std::string ext = path.extension().string();
    if (!ext.empty() && ext[0] == '.') {
        ext = ext.substr(1);
    }
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return ext;
}

std::wstring getAbsolutePath(const std::wstring& filePath) {
    wchar_t fullPath[MAX_PATH];
    DWORD result = GetFullPathNameW(filePath.c_str(), MAX_PATH, fullPath, nullptr);
    if (result > 0 && result < MAX_PATH) {
        return fullPath;
    }
    return filePath;
}

} // anonymous namespace

int wmain(int argc, wchar_t* argv[]) {
    SetConsoleOutputCP(CP_UTF8);

    Options opts = parseArgs(argc, argv);

    if (opts.showHelp) {
        printHelp();
        return 0;
    }

    if (opts.showConfig) {
        zopen::printConfig();
        return 0;
    }

    if (opts.filePath.empty()) {
        std::cerr << "Error: No file specified\n";
        std::cerr << "Use -h or --help for usage information\n";
        return 1;
    }

    std::wstring absFilePath = getAbsolutePath(opts.filePath);

    DWORD attrs = GetFileAttributesW(absFilePath.c_str());
    if (attrs == INVALID_FILE_ATTRIBUTES) {
        std::wcerr << L"Error: File not found: " << absFilePath << L"\n";
        return 1;
    }

    if (opts.useDefault) {
        bool success;
        if (opts.asAdmin) {
            success = zopen::launchDefaultAsAdmin(absFilePath);
        } else {
            success = zopen::launchDefault(absFilePath);
        }
        return success ? 0 : 1;
    }

    auto configOpt = zopen::loadConfig();
    if (!configOpt) {
        return 1;
    }

    const auto& config = *configOpt;
    std::string programName;
    std::vector<std::string> arguments;

    if (!opts.forceProgramName.empty()) {
        programName = opts.forceProgramName;
        auto progPath = zopen::getProgramPath(config, programName);
        if (!progPath) {
            std::cerr << "Error: Program '" << programName << "' not found in config\n";
            return 1;
        }
    } else {
        std::string ext = getFileExtension(absFilePath);
        if (ext.empty()) {
            std::wcout << L"No extension found, opening with Windows default...\n";
            bool success = opts.asAdmin ?
                zopen::launchDefaultAsAdmin(absFilePath) :
                zopen::launchDefault(absFilePath);
            return success ? 0 : 1;
        }

        auto progConfig = zopen::getProgramForExtension(config, ext);
        if (!progConfig) {
            std::cout << "No program configured for extension '" << ext
                      << "', opening with Windows default...\n";
            bool success = opts.asAdmin ?
                zopen::launchDefaultAsAdmin(absFilePath) :
                zopen::launchDefault(absFilePath);
            return success ? 0 : 1;
        }

        programName = progConfig->programName;
        arguments = progConfig->arguments;
    }

    auto progPath = zopen::getProgramPath(config, programName);
    if (!progPath) {
        std::cerr << "Error: Program '" << programName << "' not defined in programs section\n";
        return 1;
    }

    bool success;
    if (opts.asAdmin) {
        success = zopen::launchAsAdmin(*progPath, arguments, absFilePath);
    } else {
        success = zopen::launchProgram(*progPath, arguments, absFilePath);
    }

    return success ? 0 : 1;
}
