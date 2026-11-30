#include "settings.h"
#include <windows.h>
#include <cctype>
#include <filesystem>
#include <fstream>

namespace dti
{
namespace
{
std::string Trim(std::string_view value)
{
    const auto first = value.find_first_not_of(" \t\r\n");
    if (first == value.npos)
        return {};
    return std::string(value.substr(first, value.find_last_not_of(" \t\r\n") - first + 1));
}
std::string Lower(std::string value)
{
    for (auto& c : value)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return value;
}
bool Boolean(const std::string& value, bool& result)
{
    auto text = Lower(value);
    if (text == "true" || text == "1")
    {
        result = true;
        return true;
    }
    if (text == "false" || text == "0")
    {
        result = false;
        return true;
    }
    return false;
}
bool HexColor(const std::string& value, Color& result)
{
    if (value.size() != 7 || value[0] != '#')
        return false;
    unsigned n = 0;
    for (size_t i = 1; i < 7; i++)
    {
        unsigned char c = static_cast<unsigned char>(std::tolower(static_cast<unsigned char>(value[i])));
        if (c >= '0' && c <= '9')
            n = n * 16 + c - '0';
        else if (c >= 'a' && c <= 'f')
            n = n * 16 + c - 'a' + 10;
        else
            return false;
    }
    result = {static_cast<uint8_t>(n & 255), static_cast<uint8_t>((n >> 8) & 255),
              static_cast<uint8_t>((n >> 16) & 255), 255};
    return true;
}
bool Percent(const std::string& value, unsigned& result)
{
    if (value.empty() || value.size() > 3)
        return false;
    unsigned n = 0;
    for (auto c : value)
    {
        if (c < '0' || c > '9')
            return false;
        n = n * 10 + static_cast<unsigned>(c - '0');
    }
    if (n > 100)
        return false;
    result = n;
    return true;
}
} // namespace
SettingsResult ParseSettings(std::string_view text)
{
    SettingsResult result;
    if (text.size() > 65536)
    {
        result.invalidValues = 1;
        return result;
    }
    if (text.substr(0, 3) == "\xEF\xBB\xBF")
        text.remove_prefix(3);
    if (text.find('\0') != text.npos || text.substr(0, 2) == "\xFF\xFE")
    {
        result.invalidValues = 1;
        return result;
    }
    std::string section;
    while (!text.empty())
    {
        const auto newline = text.find('\n');
        auto line = Trim(text.substr(0, newline));
        if (newline == text.npos)
            text = {};
        else
            text.remove_prefix(newline + 1);
        if (line.empty() || line[0] == ';' || line[0] == '#')
            continue;
        if (line.front() == '[' && line.back() == ']')
        {
            section = Lower(Trim(std::string_view(line).substr(1, line.size() - 2)));
            continue;
        }
        const auto equal = line.find('=');
        if (equal == line.npos)
            continue;
        const auto key = Lower(Trim(std::string_view(line).substr(0, equal)));
        auto value = Trim(std::string_view(line).substr(equal + 1));
        for (size_t i = 1; i < value.size(); i++)
            if (value[i] == ';' && std::isspace(static_cast<unsigned char>(value[i - 1])))
            {
                value = Trim(std::string_view(value).substr(0, i));
                break;
            }
        bool valid = true;
        if (section == "indicator")
        {
            if (key == "enabled")
                valid = Boolean(value, result.value.enabled);
            else if (key == "inactive")
            {
                auto behavior = Lower(value);
                valid = behavior == "gray" || behavior == "hide";
                if (valid)
                    result.value.hideInactive = behavior == "hide";
            }
            else if (key == "active_color")
                valid = HexColor(value, result.value.active);
            else if (key == "inactive_color")
                valid = HexColor(value, result.value.inactive);
            else if (key == "opacity")
                valid = Percent(value, result.value.opacity);
        }
        else if (section == "diagnostics" && key == "verbose_logging")
            valid = Boolean(value, result.value.verboseLogging);
        if (!valid)
            result.invalidValues++;
    }
    return result;
}
SettingsResult LoadSettingsFile(const std::wstring& path)
{
    try
    {
        std::ifstream file(std::filesystem::path(path), std::ios::binary);
        if (!file)
            return {};
        std::string text(65537, '\0');
        file.read(text.data(), static_cast<std::streamsize>(text.size()));
        text.resize(static_cast<size_t>(file.gcount()));
        auto result = ParseSettings(text);
        result.fileFound = true;
        return result;
    }
    catch (const std::exception&)
    {
        SettingsResult result;
        result.invalidValues = 1;
        return result;
    }
}
std::wstring SettingsPath()
{
    HMODULE module = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                                GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCWSTR>(&SettingsPath), &module))
        return {};
    std::wstring path(32768, L'\0');
    DWORD length = GetModuleFileNameW(module, path.data(), static_cast<DWORD>(path.size()));
    if (!length || length >= path.size())
        return {};
    path.resize(length);
    const auto slash = path.find_last_of(L"\\/");
    if (slash == path.npos)
        return {};
    return path.substr(0, slash + 1) + L"double_throttle_indicator.ini";
}
} // namespace dti
