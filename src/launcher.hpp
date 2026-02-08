#pragma once

#include <string>
#include <vector>

namespace zopen {

bool launchProgram(const std::wstring& programPath,
                   const std::vector<std::string>& arguments,
                   const std::wstring& filePath);

bool launchAsAdmin(const std::wstring& programPath,
                   const std::vector<std::string>& arguments,
                   const std::wstring& filePath);

bool launchDefault(const std::wstring& filePath);

bool launchDefaultAsAdmin(const std::wstring& filePath);

} // namespace zopen
