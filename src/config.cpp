#include "config.hpp"
#include "json_parser.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>
#include <ShlObj.h>
#include <iostream>
#include <sstream>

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

std::string wideToUtf8(const std::wstring& wide) {
    if (wide.empty()) return "";
    int size = WideCharToMultiByte(CP_UTF8, 0, wide.c_str(),
                                   static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
    std::string utf8(size, 0);
    WideCharToMultiByte(CP_UTF8, 0, wide.c_str(),
                        static_cast<int>(wide.size()), utf8.data(), size, nullptr, nullptr);
    return utf8;
}

std::string readFileUtf8(const std::wstring& path) {
    HANDLE hFile = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ,
                               nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) {
        return "";
    }

    LARGE_INTEGER fileSize;
    if (!GetFileSizeEx(hFile, &fileSize)) {
        CloseHandle(hFile);
        return "";
    }

    std::string content(static_cast<size_t>(fileSize.QuadPart), '\0');
    DWORD bytesRead;
    if (!ReadFile(hFile, content.data(), static_cast<DWORD>(fileSize.QuadPart), &bytesRead, nullptr)) {
        CloseHandle(hFile);
        return "";
    }

    CloseHandle(hFile);
    return content;
}

bool writeFileUtf8(const std::wstring& path, const std::string& content) {
    HANDLE hFile = CreateFileW(path.c_str(), GENERIC_WRITE, 0,
                               nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) {
        return false;
    }

    DWORD bytesWritten;
    bool success = WriteFile(hFile, content.data(),
                            static_cast<DWORD>(content.size()), &bytesWritten, nullptr);
    CloseHandle(hFile);
    return success && bytesWritten == content.size();
}

} // anonymous namespace

std::wstring getConfigDir() {
    PWSTR appDataPath = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &appDataPath))) {
        std::wstring configDir = appDataPath;
        CoTaskMemFree(appDataPath);
        configDir += L"\\zopen";
        return configDir;
    }
    return L"";
}

std::wstring getConfigPath() {
    std::wstring configDir = getConfigDir();
    if (configDir.empty()) return L"";
    return configDir + L"\\zopenconfig.json";
}

bool createDefaultConfigIfNotExists() {
    std::wstring configDir = getConfigDir();
    if (configDir.empty()) {
        std::cerr << "Error: Could not determine AppData path\n";
        return false;
    }

    CreateDirectoryW(configDir.c_str(), nullptr);

    std::wstring configPath = getConfigPath();

    DWORD attrs = GetFileAttributesW(configPath.c_str());
    if (attrs != INVALID_FILE_ATTRIBUTES) {
        return true;
    }

    const std::string defaultConfig = R"({
    "programs": {
    },
    "extensionprograms": {
    }
})";

    if (!writeFileUtf8(configPath, defaultConfig)) {
        std::cerr << "Error: Could not create config file\n";
        return false;
    }

    std::wcout << L"Created default config at: " << configPath << L"\n";
    return true;
}

std::optional<Config> loadConfig() {
    if (!createDefaultConfigIfNotExists()) {
        return std::nullopt;
    }

    std::wstring configPath = getConfigPath();
    std::string content = readFileUtf8(configPath);
    if (content.empty()) {
        std::cerr << "Error: Could not read config file or file is empty\n";
        return std::nullopt;
    }

    try {
        JsonValue root = JsonParser::parse(content);
        if (!root.isObject()) {
            std::cerr << "Error: Config file must contain a JSON object\n";
            return std::nullopt;
        }

        Config config;

        if (root.contains("programs") && root["programs"].isObject()) {
            const auto& programs = root["programs"].asObject();
            for (const auto& [name, path] : programs) {
                if (path.isString()) {
                    config.programs[name] = utf8ToWide(path.asString());
                }
            }
        }

        if (root.contains("extensionprograms") && root["extensionprograms"].isObject()) {
            const auto& extProgs = root["extensionprograms"].asObject();
            for (const auto& [ext, value] : extProgs) {
                if (value.isArray()) {
                    const auto& arr = value.asArray();
                    if (!arr.empty() && arr[0].isString()) {
                        ProgramConfig pc;
                        pc.programName = arr[0].asString();
                        for (size_t i = 1; i < arr.size(); ++i) {
                            if (arr[i].isString()) {
                                pc.arguments.push_back(arr[i].asString());
                            }
                        }
                        config.extensionPrograms[ext] = std::move(pc);
                    }
                }
            }
        }

        return config;
    } catch (const std::exception& e) {
        std::cerr << "Error parsing config: " << e.what() << "\n";
        return std::nullopt;
    }
}

void printConfig() {
    std::wstring configPath = getConfigPath();
    std::wcout << L"Config file: " << configPath << L"\n\n";

    std::string content = readFileUtf8(configPath);
    if (content.empty()) {
        std::cout << "(Config file is empty or could not be read)\n";
        return;
    }

    std::cout << content << "\n";
}

std::optional<ProgramConfig> getProgramForExtension(const Config& config, const std::string& extension) {
    auto it = config.extensionPrograms.find(extension);
    if (it != config.extensionPrograms.end()) {
        return it->second;
    }
    return std::nullopt;
}

std::optional<std::wstring> getProgramPath(const Config& config, const std::string& programName) {
    auto it = config.programs.find(programName);
    if (it != config.programs.end()) {
        return it->second;
    }
    return std::nullopt;
}

} // namespace zopen
