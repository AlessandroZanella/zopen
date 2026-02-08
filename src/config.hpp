#pragma once

#include <string>
#include <map>
#include <vector>
#include <optional>

namespace zopen {

struct ProgramConfig {
    std::string programName;
    std::vector<std::string> arguments;
};

struct Config {
    std::map<std::string, std::wstring> programs;
    std::map<std::string, ProgramConfig> extensionPrograms;
};

std::wstring getConfigPath();
std::wstring getConfigDir();
bool createDefaultConfigIfNotExists();
std::optional<Config> loadConfig();
void printConfig();
std::optional<ProgramConfig> getProgramForExtension(const Config& config, const std::string& extension);
std::optional<std::wstring> getProgramPath(const Config& config, const std::string& programName);

} // namespace zopen
