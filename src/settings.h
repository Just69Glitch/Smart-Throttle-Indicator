#pragma once
#include "core.h"
#include <string>
#include <string_view>

namespace dti
{
struct Settings
{
    bool enabled = true;
    bool hideInactive = true;
    bool verboseLogging = false;
    unsigned opacity = 100;
    Color active = {0, 180, 255, 255};
    Color inactive = {145, 145, 145, 255};
};
struct SettingsResult
{
    Settings value;
    unsigned invalidValues = 0;
    bool fileFound = false;
};
SettingsResult ParseSettings(std::string_view text);
SettingsResult LoadSettingsFile(const std::wstring& path);
std::wstring SettingsPath();
} // namespace dti
