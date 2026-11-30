#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "scssdk_telemetry.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <share.h>
#include <type_traits>

namespace
{
using Init = scs_result_t(SCSAPIFUNC*)(scs_u32_t, const scs_telemetry_init_params_t*);
using Shutdown = void(SCSAPIFUNC*)();
unsigned checks = 0;
unsigned eventRegistrations = 0, eventUnregistrations = 0;
unsigned channelRegistrations = 0, channelUnregistrations = 0;
unsigned activeEvents = 0, gameLogs = 0;
static_assert(std::is_same_v<scs_telemetry_init_params_v100_t, scs_telemetry_init_params_v101_t>,
              "SDK 1.00/1.01 parameter alias changed; review version-specific access");

// Keep invalid SDK input from taking down the test host before it can report the contract failure.
scs_result_t CallInit(Init init, scs_u32_t version, const scs_telemetry_init_params_t* params)
{
    __try
    {
        return init(version, params);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return -32767; // Distinct from every documented SDK result.
    }
}

void Check(bool condition, const char* name)
{
    ++checks;
    if (!condition)
    {
        std::fprintf(stderr, "FAIL %s (Win32 error %lu)\n", name, GetLastError());
        std::exit(1);
    }
    std::printf("PASS %s\n", name);
}

SCSAPI_VOID GameLog(scs_log_type_t, scs_string_t)
{
    ++gameLogs;
}
SCSAPI_RESULT RegisterEvent(scs_event_t, scs_telemetry_event_callback_t, scs_context_t)
{
    ++eventRegistrations;
    ++activeEvents;
    return SCS_RESULT_ok;
}
SCSAPI_RESULT UnregisterEvent(scs_event_t)
{
    ++eventUnregistrations;
    if (activeEvents)
        --activeEvents;
    return SCS_RESULT_ok;
}
SCSAPI_RESULT RegisterChannel(scs_string_t, scs_u32_t, scs_value_type_t, scs_u32_t,
                              scs_telemetry_channel_callback_t, scs_context_t)
{
    ++channelRegistrations;
    return SCS_RESULT_ok;
}
SCSAPI_RESULT UnregisterChannel(scs_string_t, scs_u32_t, scs_value_type_t)
{
    ++channelUnregistrations;
    return SCS_RESULT_ok;
}

scs_telemetry_init_params_v101_t Parameters(const char* gameId)
{
    scs_telemetry_init_params_v101_t params{};
    params.common.game_name = "SDK lifecycle smoke-test host";
    params.common.game_id = gameId;
    params.common.game_version = SCS_MAKE_VERSION(1, 22);
    params.common.log = GameLog;
    params.register_for_event = RegisterEvent;
    params.unregister_from_event = UnregisterEvent;
    params.register_for_channel = RegisterChannel;
    params.unregister_from_channel = UnregisterChannel;
    return params;
}

void CheckNoCallbacks()
{
    Check(eventRegistrations == 0 && eventUnregistrations == 0 && activeEvents == 0,
          "refused initialization leaves zero SDK event registrations");
    Check(channelRegistrations == 0 && channelUnregistrations == 0,
          "refused initialization never subscribes to telemetry channels");
    Check(gameLogs == 0, "refused initialization does not report ready through SDK log");
}

std::string ReadLog(const std::wstring& dllPath)
{
    const auto slash = dllPath.find_last_of(L"\\/");
    const std::wstring path = dllPath.substr(0, slash + 1) + L"double_throttle_indicator.log";
    FILE* file = nullptr;
    file = _wfsopen(path.c_str(), L"rb", _SH_DENYNO);
    if (!file)
        return {};
    std::string result;
    char buffer[4096];
    size_t count = 0;
    while ((count = std::fread(buffer, 1, sizeof(buffer), file)) != 0)
        result.append(buffer, count);
    std::fclose(file);
    return result;
}

void CheckHashRejection(const std::wstring& path)
{
    const std::string log = ReadLog(path);
    Check(log.find(
              "Unsupported executable: exact ETS2 1.62.3.3 fingerprint required. No game memory touched.") !=
              std::string::npos,
          "runtime log confirms executable hash gate refused non-game host");
    Check(log.find("Validated native Smart Throttle Control hook installed") == std::string::npos,
          "non-game host does not install native mode hook");
    Check(log.find("Native HUD indicator ready") == std::string::npos,
          "non-game host never reaches ready state");
    Check(log.find("Plugin shut down; hooks disabled, callback storage retained until process exit.") !=
              std::string::npos,
          "hash rejection runs cleanup");
}

void ExerciseDisabled(const std::wstring& path)
{
    wchar_t fixtureDir[32768]{};
    const DWORD exeLength = GetModuleFileNameW(nullptr, fixtureDir, 32768);
    Check(exeLength != 0 && exeLength < 32768, "disabled fixture path resolves");
    const auto exe = std::wstring(fixtureDir);
    const auto directory = exe.substr(0, exe.find_last_of(L"\\/")) + L"\\sdk-settings-fixture";
    Check(directory.size() < 32768, "disabled fixture path fits buffer");
    wcscpy_s(fixtureDir, directory.c_str());
    CreateDirectoryW(fixtureDir, nullptr);
    const auto fixture = std::wstring(fixtureDir) + L"\\double_throttle_indicator.dll";
    Check(CopyFileW(path.c_str(), fixture.c_str(), FALSE) != FALSE,
          "candidate copied to isolated settings fixture");
    const auto ini = std::wstring(fixtureDir) + L"\\double_throttle_indicator.ini";
    FILE* config = nullptr;
    Check(_wfopen_s(&config, ini.c_str(), L"wb") == 0 && config, "disabled config fixture created");
    fputs("[Indicator]\nenabled=false\n[Diagnostics]\nverbose_logging=false\n", config);
    fclose(config);
    HMODULE module = LoadLibraryW(fixture.c_str());
    Check(module != nullptr, "configured fixture DLL loads");
    const FARPROC ia = GetProcAddress(module, "scs_telemetry_init"),
                  sa = GetProcAddress(module, "scs_telemetry_shutdown");
    Check(ia && sa, "configured fixture exports resolve");
    Init init = nullptr;
    Shutdown shutdown = nullptr;
    memcpy(&init, &ia, sizeof(init));
    memcpy(&shutdown, &sa, sizeof(shutdown));
    auto params = Parameters("eut2");
    Check(init(SCS_TELEMETRY_VERSION_1_01, &params) == SCS_RESULT_generic_error,
          "disabled config refuses unsupported host instead of claiming native slot is hidden");
    CheckNoCallbacks();
    auto log = ReadLog(fixture);
    Check(log.find("Indicator disabled in configuration; installing only native HUD hiding hook.") !=
              std::string::npos,
          "configured DLL selects HUD-only hiding policy");
    Check(log.find("Native HUD hook refused unsupported executable.") != std::string::npos,
          "disabled indicator still enforces native HUD executable guard");
    Check(log.find("Unsupported executable: exact ETS2") == std::string::npos &&
              log.find("Validated native Smart Throttle Control hook installed") == std::string::npos,
          "disabled indicator never initializes native input hook");
    Check(log.find("Validated native HUD visibility hook installed.") == std::string::npos,
          "unsupported host never installs HUD hiding hook");
    shutdown();
    shutdown();
    CheckNoCallbacks();
    Check(FreeLibrary(module) != FALSE, "disabled configured DLL unloads normally");
}

void Exercise(const std::wstring& path)
{
    HMODULE module = LoadLibraryW(path.c_str());
    Check(module != nullptr, "candidate DLL loads in non-game x64 host");
    const FARPROC initAddress = GetProcAddress(module, "scs_telemetry_init");
    const FARPROC shutdownAddress = GetProcAddress(module, "scs_telemetry_shutdown");
    Check(initAddress != nullptr && shutdownAddress != nullptr, "SDK lifecycle exports resolve");
    // memcpy avoids a warning-prone conversion between different function-pointer signatures.
    Init init = nullptr;
    Shutdown shutdown = nullptr;
    static_assert(sizeof(init) == sizeof(initAddress), "Windows function-pointer sizes differ");
    static_assert(sizeof(shutdown) == sizeof(shutdownAddress), "Windows function-pointer sizes differ");
    std::memcpy(&init, &initAddress, sizeof(init));
    std::memcpy(&shutdown, &shutdownAddress, sizeof(shutdown));
    auto eut2 = Parameters("eut2");
    auto wrongGame = Parameters("ats");

    shutdown();
    shutdown();
    CheckNoCallbacks();
    Check(init(SCS_MAKE_VERSION(99, 0), nullptr) == SCS_RESULT_unsupported,
          "unsupported API version is refused before accessing parameters");
    Check(init(SCS_TELEMETRY_VERSION_1_01, nullptr) == SCS_RESULT_invalid_parameter,
          "supported API with absent parameters is refused");
    Check(init(SCS_TELEMETRY_VERSION_1_01, &wrongGame) == SCS_RESULT_unsupported, "wrong game ID is refused");
    CheckNoCallbacks();

    auto invalid = eut2;
    invalid.common.game_id = nullptr;
    Check(CallInit(init, SCS_TELEMETRY_VERSION_1_01, &invalid) == SCS_RESULT_invalid_parameter,
          "null game ID is rejected without access violation");
    invalid = eut2;
    invalid.common.log = nullptr;
    Check(init(SCS_TELEMETRY_VERSION_1_01, &invalid) == SCS_RESULT_invalid_parameter,
          "missing game log callback is rejected before startup");
    invalid = eut2;
    invalid.register_for_event = nullptr;
    Check(init(SCS_TELEMETRY_VERSION_1_01, &invalid) == SCS_RESULT_invalid_parameter,
          "missing event registration callback is rejected before startup");
    invalid = eut2;
    invalid.unregister_from_event = nullptr;
    Check(init(SCS_TELEMETRY_VERSION_1_00, &invalid) == SCS_RESULT_invalid_parameter,
          "SDK 1.00 missing event cleanup callback is rejected before startup");
    CheckNoCallbacks();

    // The vendor aliases 1.01 to 1.00. Place exactly that documented object against
    // an inaccessible page to detect any copy beyond the selected API structure.
    SYSTEM_INFO system{};
    GetSystemInfo(&system);
    auto pages = static_cast<unsigned char*>(
        VirtualAlloc(nullptr, system.dwPageSize * 2, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    Check(pages != nullptr, "SDK parameter boundary fixture allocated");
    DWORD oldProtection = 0;
    Check(VirtualProtect(pages + system.dwPageSize, system.dwPageSize, PAGE_NOACCESS, &oldProtection) !=
              FALSE,
          "SDK parameter boundary guard established");
    auto bounded = reinterpret_cast<scs_telemetry_init_params_v100_t*>(
        pages + system.dwPageSize - sizeof(scs_telemetry_init_params_v100_t));
    std::memcpy(bounded, &eut2, sizeof(*bounded));
    bounded->register_for_channel = nullptr;
    bounded->unregister_from_channel = nullptr;
    Check(CallInit(init, SCS_TELEMETRY_VERSION_1_00, bounded) == SCS_RESULT_generic_error,
          "SDK 1.00 uses its exact structure and accepts unused channel callbacks");
    CheckNoCallbacks();
    CheckHashRejection(path);
    Check(CallInit(init, SCS_TELEMETRY_VERSION_1_01, bounded) == SCS_RESULT_generic_error,
          "SDK 1.01 alias uses the same bounded vendor structure");
    CheckNoCallbacks();
    CheckHashRejection(path);
    Check(VirtualFree(pages, 0, MEM_RELEASE) != FALSE, "SDK parameter boundary fixture released");

    Check(init(SCS_TELEMETRY_VERSION_1_00, &eut2) == SCS_RESULT_generic_error,
          "valid SDK 1.00 request fails closed in non-game host");
    CheckNoCallbacks();
    CheckHashRejection(path);
    shutdown();
    shutdown();
    CheckNoCallbacks();

    Check(init(SCS_TELEMETRY_VERSION_1_01, &eut2) == SCS_RESULT_generic_error,
          "valid SDK 1.01 request fails closed after earlier refusal");
    CheckNoCallbacks();
    CheckHashRejection(path);
    shutdown();
    shutdown();
    CheckNoCallbacks();
    Check(FreeLibrary(module) != FALSE, "candidate DLL unloads after repeated cleanup");
}
} // namespace

int wmain(int argc, wchar_t* argv[])
{
    if (argc != 2)
    {
        std::fprintf(stderr, "Usage: sdk_tests.exe <candidate DLL path>\n");
        return 2;
    }
    wchar_t fullPath[32768]{};
    const DWORD length = GetFullPathNameW(argv[1], static_cast<DWORD>(sizeof(fullPath) / sizeof(fullPath[0])),
                                          fullPath, nullptr);
    Check(length != 0 && length < sizeof(fullPath) / sizeof(fullPath[0]), "candidate path resolves");
    ExerciseDisabled(fullPath);
    for (unsigned cycle = 1; cycle <= 3; ++cycle)
    {
        std::printf("DLL load/init/shutdown/unload cycle %u\n", cycle);
        Exercise(fullPath);
    }
    std::printf("%u SDK lifecycle checks passed; 3 load/unload cycles; zero SDK registrations.\n", checks);
    return 0;
}
