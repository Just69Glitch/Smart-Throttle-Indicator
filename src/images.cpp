#include "images.h"
#include <algorithm>

namespace dti
{
ImageCache::ImageCache(const Settings& settings)
    : enabled(settings.enabled), hideInactive(settings.hideInactive)
{
    for (unsigned state = 0; state < 3; state++)
    {
        images[state] = Pixels(state == 1, state == 2);
        for (unsigned i = 0; i < 8; i++)
            images[state][i] = {};
        const Color ink = state == 1 ? settings.active : settings.inactive;
        for (auto& c : images[state])
        {
            c.b = ink.b;
            c.g = ink.g;
            c.r = ink.r;
            c.a = static_cast<uint8_t>((static_cast<unsigned>(c.a) * settings.opacity + 50) / 100);
        }
        images[state + 3] = images[state];
        for (auto& c : images[state + 3])
            std::swap(c.r, c.b);
    }
}
const std::vector<Color>& ImageCache::Get(bool engaged, bool visible, bool rgba) const
{
    const unsigned state = !SlotVisible(enabled, hideInactive, engaged, visible) ? 2 : engaged ? 1 : 0;
    return images[(rgba ? 3 : 0) + state];
}
} // namespace dti
