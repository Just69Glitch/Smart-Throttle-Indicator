#include "hud_bridge.h"
#include <cstring>
namespace dti::hud
{
Result ApplyWindows(void* const* windows, std::size_t count, bool show, const UiApi& api)
{
    Result result;
    if (!windows || count > 64 || !api.find || !api.visible || !api.textVtable)
        return result;
    for (std::size_t i = 0; i < count; i++)
    {
        if (!windows[i])
            continue;
        void* strip = api.find(windows[i], StripId);
        if (!strip)
            continue;
        void* item = api.find(windows[i], IndicatorId);
        if (!item)
            continue;
        const auto bytes = static_cast<const unsigned char*>(item);
        std::uintptr_t table = 0;
        std::uint32_t id = 0;
        void* parent = nullptr;
        std::memcpy(&table, bytes, sizeof(table));
        if (table != api.textVtable)
        {
            result.rejected++;
            continue;
        }
        std::memcpy(&id, bytes + 0x14, sizeof(id));
        std::memcpy(&parent, bytes + 0x50, sizeof(parent));
        const auto slots = reinterpret_cast<const std::uintptr_t*>(table);
        if (id != IndicatorId || parent != strip ||
            slots[0xD8 / 8] != reinterpret_cast<std::uintptr_t>(api.visible))
        {
            result.rejected++;
            continue;
        }
        const bool previous = api.visible(item, show);
        result.bound++;
        result.changed += previous != show;
    }
    return result;
}
} // namespace dti::hud
