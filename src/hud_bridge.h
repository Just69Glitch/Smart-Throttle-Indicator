#pragma once
#include <cstddef>
#include <cstdint>
namespace dti::hud
{
constexpr std::uint64_t IndicatorId = 19062, StripId = 1000;
using FindFn = void*(__fastcall*)(void*, std::uint64_t);
using VisibleFn = bool(__fastcall*)(void*, bool);
struct UiApi
{
    FindFn find;
    VisibleFn visible;
    std::uintptr_t textVtable;
};
struct Result
{
    unsigned bound = 0, changed = 0, rejected = 0;
};
Result ApplyWindows(void* const* windows, std::size_t count, bool show, const UiApi& api);
} // namespace dti::hud
