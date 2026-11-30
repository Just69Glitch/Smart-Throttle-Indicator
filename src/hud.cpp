#include "hud.h"
#include "hud_bridge.h"
#include "game_build.h"
#include "render.h"
#include "log.h"
#include <windows.h>
#include <MinHook.h>
#include <atomic>
#include <mutex>
#include <cstring>

namespace dti::hud
{
namespace
{
constexpr std::uintptr_t TickRva = 0xF7CED0, FindRva = 0x38F000, VisibleRva = 0x37FFB0;
constexpr std::uintptr_t TextVtableRva = 0x227E3B8, HandlerVtableRva = 0x23B5AA0;
constexpr unsigned char TickPrefix[] = {0x48, 0x89, 0x5C, 0x24, 0x20, 0x55, 0x57, 0x41, 0x56, 0x48,
                                        0x8B, 0xEC, 0x48, 0x81, 0xEC, 0x80, 0,    0,    0,    0x4C,
                                        0x8B, 0xF1, 0xE8, 0x25, 0xF0, 0xF9, 0xFF, 0x48, 0x8D, 0x0D,
                                        0xCE, 0xBA, 0xE1, 0x01, 0xE8, 0x29, 0x59, 0x26, 0xFF};
constexpr unsigned char FindPrefix[] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10,
                                        0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x59, 0x70, 0x48,
                                        0x8B, 0xF2, 0x48, 0x8B, 0x41, 0x78, 0x48, 0x8B, 0xF9, 0x4C,
                                        0x8D, 0x04, 0xC3, 0x49, 0x3B, 0xD8, 0x74, 0x52};
constexpr unsigned char VisiblePrefix[] = {0x48, 0x89, 0x5C, 0x24, 0x18, 0x55, 0x48, 0x83, 0xEC, 0x20,
                                           0x44, 0x8B, 0x41, 0x60, 0x48, 0x8B, 0xD9, 0x41, 0x8B, 0xE8,
                                           0x0F, 0xB6, 0xC2, 0xC1, 0xED, 0x1B, 0x8B, 0xCD, 0x83, 0xE1,
                                           0x01, 0x3B, 0xC8, 0x0F, 0x84, 0x5F, 0x01, 0,    0};
using TickFn = void(__fastcall*)(void*);
TickFn original = nullptr;
void* target = nullptr;
UiApi api = {};
std::mutex lifecycle;
std::atomic<bool> stopping{true};
std::atomic<unsigned> callbacks{0};
std::atomic<std::uint64_t> ticks{0}, bindings{0}, transitions{0};
bool enabled = false, reportedBinding = false, reportedRejection = false;
void __fastcall TickHook(void* self)
{
    callbacks.fetch_add(1);
    original(self);
    if (!stopping.load())
    {
        ticks.fetch_add(1, std::memory_order_relaxed);
        // Re-read the current window vector after the engine update. No UI object is cached.
        auto bytes = static_cast<const unsigned char*>(self);
        void** windows = nullptr;
        std::uint64_t count = 0;
        std::memcpy(&windows, bytes + 0x1E0, sizeof(windows));
        std::memcpy(&count, bytes + 0x1E8, sizeof(count));
        if (count <= 64)
        {
            const bool show = render::WantsSlotVisible();
            auto result = ApplyWindows(windows, static_cast<std::size_t>(count), show, api);
            bindings.fetch_add(result.bound, std::memory_order_relaxed);
            transitions.fetch_add(result.changed, std::memory_order_relaxed);
            if (result.bound && !reportedBinding)
            {
                Log("Native HUD slot bound inside indicator strip; initial visibility=%d.", show);
                reportedBinding = true;
            }
            if (result.rejected && !reportedRejection)
            {
                Log("Native HUD control identity/parent check refused; matching UI package required.");
                reportedRejection = true;
            }
            if (result.changed)
                DebugLog("Native HUD slot visibility=%d; parent layout invalidated by engine.", show);
        }
    }
    callbacks.fetch_sub(1);
}
} // namespace
bool Initialize()
{
    std::lock_guard<std::mutex> lock(lifecycle);
    if (enabled)
        return true;
    if (target)
    {
        stopping.store(false);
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
        Log("Native HUD hook refused unsupported executable.");
        return false;
    }
    auto base = reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr));
    if (std::memcmp(base + TickRva, TickPrefix, sizeof(TickPrefix)) ||
        std::memcmp(base + FindRva, FindPrefix, sizeof(FindPrefix)) ||
        std::memcmp(base + VisibleRva, VisiblePrefix, sizeof(VisiblePrefix)))
    {
        Log("Native HUD function validation failed.");
        return false;
    }
    const auto text = reinterpret_cast<const std::uintptr_t*>(base + TextVtableRva),
               handler = reinterpret_cast<const std::uintptr_t*>(base + HandlerVtableRva);
    if (text[0xD8 / 8] != reinterpret_cast<std::uintptr_t>(base + VisibleRva) ||
        handler[0x60 / 8] != reinterpret_cast<std::uintptr_t>(base + TickRva))
    {
        Log("Native HUD vtable validation failed.");
        return false;
    }
    auto status = MH_Initialize();
    if (status != MH_OK && status != MH_ERROR_ALREADY_INITIALIZED)
        return false;
    HMODULE module = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                            reinterpret_cast<LPCWSTR>(&Initialize), &module))
        return false;
    api = {reinterpret_cast<FindFn>(base + FindRva), reinterpret_cast<VisibleFn>(base + VisibleRva),
           reinterpret_cast<std::uintptr_t>(base + TextVtableRva)};
    target = base + TickRva;
    if (MH_CreateHook(target, reinterpret_cast<void*>(&TickHook), reinterpret_cast<void**>(&original)) !=
        MH_OK)
    {
        target = nullptr;
        return false;
    }
    stopping.store(false);
    if (MH_EnableHook(target) != MH_OK)
    {
        stopping.store(true);
        return false;
    }
    enabled = true;
    Log("Validated native HUD visibility hook installed.");
    return true;
}
void Shutdown()
{
    std::lock_guard<std::mutex> lock(lifecycle);
    stopping.store(true);
    if (target)
    {
        MH_DisableHook(target);
        while (callbacks.load())
            Sleep(1);
    }
    if (enabled)
        Log("Native HUD summary: ticks=%llu bindings=%llu transitions=%llu.",
            static_cast<unsigned long long>(ticks.load()), static_cast<unsigned long long>(bindings.load()),
            static_cast<unsigned long long>(transitions.load()));
    enabled = false;
    // Retain module, original function, API addresses and trampoline for late entries.
}
} // namespace dti::hud
