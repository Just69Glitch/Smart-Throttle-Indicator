#include "../src/hud_bridge.h"
#include <array>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
using namespace dti::hud;
struct Control
{
    std::uintptr_t* vtable = nullptr;
    unsigned char padding[12] = {};
    std::uint32_t id = static_cast<std::uint32_t>(IndicatorId);
    unsigned char space[56] = {};
    void* parent = nullptr;
    bool shown = true;
    unsigned calls = 0, invalidations = 0;
};
static_assert(offsetof(Control, id) == 0x14 && offsetof(Control, parent) == 0x50,
              "test object follows verified native fields");
struct Window
{
    Control* icon;
    void* strip;
    unsigned lookups = 0;
};
void* __fastcall Find(void* root, std::uint64_t id)
{
    auto& w = *static_cast<Window*>(root);
    w.lookups++;
    return id == IndicatorId ? static_cast<void*>(w.icon) : id == StripId ? w.strip : nullptr;
}
bool __fastcall Show(void* ptr, bool value)
{
    auto& c = *static_cast<Control*>(ptr);
    bool old = c.shown;
    c.shown = value;
    c.calls++;
    if (old != value)
        c.invalidations++;
    return old;
}
static unsigned checks = 0;
void check(bool b, const char* name)
{
    if (!b)
    {
        printf("FAIL %s\n", name);
        exit(1);
    }
    checks++;
    printf("PASS %s\n", name);
}
int main()
{
    std::array<std::uintptr_t, 28> table = {};
    table[0xD8 / 8] = reinterpret_cast<std::uintptr_t>(&Show);
    int strip = 0;
    Control icon;
    icon.vtable = table.data();
    icon.parent = &strip;
    Window root = {&icon, &strip};
    void* roots[] = {&root};
    UiApi api = {Find, Show, reinterpret_cast<std::uintptr_t>(table.data())};
    auto result = ApplyWindows(roots, 1, false, api);
    check(result.bound == 1 && result.changed == 1 && !icon.shown,
          "inactive native slot is hidden through the engine setter");
    check(icon.invalidations == 1, "engine visibility setter owns parent layout invalidation");
    result = ApplyWindows(roots, 1, true, api);
    check(result.bound == 1 && result.changed == 1 && icon.shown, "engaged slot rejoins its native strip");
    result = ApplyWindows(roots, 1, true, api);
    check(result.bound == 1 && result.changed == 0 && icon.invalidations == 2,
          "unchanged visibility does not trigger redundant layout invalidation");
    Control replacement;
    replacement.vtable = table.data();
    replacement.parent = &strip;
    root.icon = &replacement;
    auto priorCalls = icon.calls;
    ApplyWindows(roots, 1, false, api);
    check(!replacement.shown && icon.calls == priorCalls,
          "each tick resolves the live control instead of reusing a stale pointer");
    replacement.parent = nullptr;
    result = ApplyWindows(roots, 1, true, api);
    check(result.rejected == 1 && !replacement.shown, "control outside the native strip is refused");
    replacement.parent = &strip;
    replacement.id = 123;
    result = ApplyWindows(roots, 1, true, api);
    check(result.rejected == 1 && !replacement.shown, "unexpected control identity is refused");
    replacement.id = static_cast<std::uint32_t>(IndicatorId);
    auto wrong = api;
    wrong.textVtable++;
    result = ApplyWindows(roots, 1, true, wrong);
    check(result.rejected == 1 && !replacement.shown, "unexpected text type is refused");
    table[0xD8 / 8] = 0;
    result = ApplyWindows(roots, 1, true, api);
    check(result.rejected == 1 && !replacement.shown, "unexpected native setter slot is refused");
    table[0xD8 / 8] = reinterpret_cast<std::uintptr_t>(&Show);
    root.icon = nullptr;
    result = ApplyWindows(roots, 1, true, api);
    check(!result.bound && !result.rejected, "missing mod element is left alone");
    check(!ApplyWindows(nullptr, 1, true, api).bound && !ApplyWindows(roots, 65, true, api).bound,
          "invalid or excessive root vectors are refused");
    check(!ApplyWindows(roots, 1, true, UiApi{}).bound, "absent native API is refused");
    printf("%u native HUD bridge checks passed\n", checks);
}
