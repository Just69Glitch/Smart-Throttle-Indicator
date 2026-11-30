#include "../src/game_build.h"
#include <windows.h>
#include <cstdio>

int wmain(int argc, wchar_t** argv)
{
    unsigned checks = 0;
    const auto check = [&checks](bool value, const char* name)
    {
        ++checks;
        std::printf("%s %s\n", value ? "PASS" : "FAIL", name);
        return value;
    };
    wchar_t executable[MAX_PATH] = {}, folder[MAX_PATH] = {}, empty[MAX_PATH] = {};
    if (!GetModuleFileNameW(nullptr, executable, MAX_PATH) || !GetTempPathW(MAX_PATH, folder) ||
        !GetTempFileNameW(folder, L"sti", 0, empty))
        return 1;
    bool passed = check(!dti::game::SupportedExecutable(executable), "ordinary x64 host is refused");
    passed &= check(!dti::game::SupportedExecutable(empty), "empty executable is refused");
    passed &= check(DeleteFileW(empty) != 0, "fingerprint check releases its file handle");
    passed &= check(!dti::game::SupportedExecutable(empty), "missing executable is refused");
    if (argc == 2)
        passed &= check(dti::game::SupportedExecutable(argv[1]),
                        "installed supported game matches exact fingerprint");
    std::printf("%u game compatibility checks completed.\n", checks);
    return passed ? 0 : 1;
}
