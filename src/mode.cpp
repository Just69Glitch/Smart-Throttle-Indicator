#include "mode.h"
#include "game_build.h"
#include "core.h"
#include "render.h"
#include "log.h"
#include <windows.h>
#include <MinHook.h>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <mutex>

namespace dti::mode
{
constexpr std::uintptr_t ProcessRva = 0x5E7620, GetterRva = 0x1D3180;
constexpr std::uintptr_t SettingRva = 0x2DAC7A0, LatchOffset = 0x1DD0;
constexpr unsigned char processPrefix[] = {0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x08, 0x48, 0x89, 0x68,
                                           0x10, 0x48, 0x89, 0x70, 0x18, 0x57, 0x41, 0x56, 0x41, 0x57,
                                           0x48, 0x81, 0xEC, 0x80, 0,    0,    0,    0x0F, 0x29, 0x70,
                                           0xD8, 0x48, 0x8B, 0xD9, 0x0F, 0x29, 0x78, 0xC8};
static const unsigned char getterPrefix[] = {0x40, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x83, 0xB9, 0x20,
                                             0x01, 0,    0,    0,    0x48, 0x8B, 0xF9, 0x74, 0x39, 0x0F};
using ProcessFn = void(__fastcall*)(void*, float, float, float);
using GetterFn = int(__fastcall*)(void*);
static ProcessFn original = nullptr;
static GetterFn getter = nullptr;
static void* target = nullptr;
static void* setting = nullptr;
static std::atomic<bool> driving{false}, stopping{false};
static std::atomic<unsigned> calls{0};
static std::mutex lifecycle;
static bool enabled = false;
static bool lastHeld = false, lastDigital = false;
static int lastMode = -1, lastLatch = -1;
static bool optionRead = false;
static int lastOptionMode = 0;

static void __fastcall ProcessHook(void* self, float dt, float contribution, float digital)
{
    calls.fetch_add(1);
    original(self, dt, contribution, digital);
    if (!stopping.load())
    {
        const int mode = getter(setting);
        if (!optionRead || mode != lastOptionMode)
        {
            Log("Game Smart Throttle Control: %s (native mode=%d).",
                mode == 2                  ? "On"
                : (mode == 0 || mode == 1) ? "Off"
                                           : "Unknown",
                mode);
            optionRead = true;
            lastOptionMode = mode;
        }
        const auto latch =
            *reinterpret_cast<const unsigned char*>(static_cast<const char*>(self) + LatchOffset);
        bool held = NativeEngaged(mode, latch, digital, driving.load());
        render::SetState(held, driving.load());
        if (held != lastHeld || mode != lastMode || lastDigital != (digital > 0.5f) || lastLatch != latch)
        {
            DebugLog("Native mode=%d latch=%u digital=%.3f held=%d", mode, static_cast<unsigned>(latch),
                     digital, held);
            lastHeld = held;
            lastMode = mode;
            lastDigital = digital > 0.5f;
            lastLatch = latch;
        }
    }
    calls.fetch_sub(1);
}
bool Initialize()
{
    std::lock_guard<std::mutex> life(lifecycle);
    if (enabled)
        return true;
    if (target)
    {
        stopping.store(false);
        driving.store(false);
        if (MH_EnableHook(target) != MH_OK)
        {
            stopping.store(true);
            return false;
        }
        enabled = true;
        return true;
    }
    wchar_t path[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (!game::SupportedExecutable(path))
    {
        Log("Unsupported executable: exact ETS2 1.62.3.3 fingerprint required. No game memory touched.");
        return false;
    }
    auto base = reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr));
    if (memcmp(base + ProcessRva, processPrefix, sizeof(processPrefix)) ||
        memcmp(base + GetterRva, getterPrefix, sizeof(getterPrefix)))
    {
        Log("Native function validation failed. Hook refused.");
        return false;
    }
    auto status = MH_Initialize();
    if (status != MH_OK && status != MH_ERROR_ALREADY_INITIALIZED)
        return false;
    HMODULE module = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                            reinterpret_cast<LPCWSTR>(&Initialize), &module))
    {
        Log("Could not retain plugin for safe process-lifetime callbacks.");
        return false;
    }
    getter = reinterpret_cast<GetterFn>(base + GetterRva);
    setting = base + SettingRva;
    target = base + ProcessRva;
    stopping.store(false);
    driving.store(false);
    if (MH_CreateHook(target, reinterpret_cast<void*>(&ProcessHook), reinterpret_cast<void**>(&original)) !=
        MH_OK)
    {
        target = nullptr;
        return false;
    }
    if (MH_EnableHook(target) != MH_OK)
    {
        stopping.store(true);
        return false;
    }
    enabled = true;
    Log("Validated native Smart Throttle Control hook installed (exact-build latch, no timing "
        "reconstruction).");
    return true;
}
void SetDriving(bool value)
{
    driving.store(value);
    render::SetState(false, value);
}
void Shutdown()
{
    std::lock_guard<std::mutex> life(lifecycle);
    stopping.store(true);
    driving.store(false);
    render::SetState(false, false);
    if (target)
    {
        MH_DisableHook(target);
        while (calls.load())
            Sleep(1);
    }
    enabled = false;
    // Original/getter/trampoline remain valid for any late detour entry.
    lastHeld = false;
    lastMode = -1;
    lastDigital = false;
    lastLatch = -1;
    optionRead = false;
    lastOptionMode = 0;
}
} // namespace dti::mode
