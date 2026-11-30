#include "core.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace dti
{
static const Color mark[8] = {{31, 23, 17, 255}, {47, 29, 19, 255}, {59, 37, 23, 255},  {71, 41, 31, 255},
                              {83, 43, 37, 255}, {97, 53, 41, 255}, {109, 61, 47, 255}, {127, 67, 53, 255}};
namespace
{
float RoundedBox(float x, float y, float halfWidth, float halfHeight, float radius)
{
    const float qx = std::abs(x) - halfWidth + radius, qy = std::abs(y) - halfHeight + radius;
    return std::hypot(std::max(qx, 0.f), std::max(qy, 0.f)) + std::min(std::max(qx, qy), 0.f) - radius;
}
float Segment(float x, float y, float ax, float ay, float bx, float by)
{
    const float vx = bx - ax, vy = by - ay;
    const float t = std::clamp(((x - ax) * vx + (y - ay) * vy) / (vx * vx + vy * vy), 0.f, 1.f);
    return std::hypot(x - ax - t * vx, y - ay - t * vy);
}
float Coverage(float distance)
{
    return std::clamp(.5f - distance, 0.f, 1.f);
}
} // namespace
std::vector<Color> Pixels(bool engaged, bool hidden)
{
    std::vector<Color> out(Width * Height);
    if (hidden)
        return out;
    const Color ink = engaged ? Color{0, 180, 255, 255} : Color{145, 145, 145, 255};
    for (unsigned y = 0; y < Height; y++)
        for (unsigned x = 0; x < Width; x++)
        {
            const float px = x + .5f, py = y + .5f, dx = px - 37.f, dy = py - 32.f;
            // Solid rounded accelerator pedal, with three transparent tread slots.
            const float u = dx * .98558f - dy * .16918f, v = dx * .16918f + dy * .98558f;
            float pedal = Coverage(RoundedBox(u, v, 14.f, 24.f, 3.5f));
            float tread = 0;
            for (float offset : {-12.f, -2.f, 8.f})
                tread = std::max(tread, Coverage(RoundedBox(u, v - offset, 9.f, 1.75f, 1.3f)));
            pedal *= 1.f - tread;
            // Bold, rounded double chevrons remain legible at the HUD's small size.
            float arrows = 0;
            for (float left : {69.f, 91.f})
            {
                arrows = std::max(arrows, Coverage(Segment(px, py, left, 19.f, left + 14.f, 32.f) - 3.5f));
                arrows = std::max(arrows, Coverage(Segment(px, py, left + 14.f, 32.f, left, 45.f) - 3.5f));
            }
            const float alpha = std::max(pedal, arrows);
            if (alpha > 0)
            {
                auto color = ink;
                color.a = static_cast<uint8_t>(255 * alpha + .5f);
                out[y * Width + x] = color;
            }
        }
    if (!engaged)
        std::memcpy(out.data(), mark, sizeof(mark));
    return out;
}
bool IsOurTexture(unsigned w, unsigned h, unsigned pitch, const void* data)
{
    return w == Width && h == Height && pitch >= Width * 4 && data &&
           std::memcmp(data, mark, sizeof(mark)) == 0;
}
bool SlotVisible(bool enabled, bool hideInactive, bool engaged, bool driving)
{
    return enabled && driving && (engaged || !hideInactive);
}
bool NativeEngaged(int mode, uint8_t latch, float digital, bool driving)
{
    return driving && mode == 2 && latch == 1 && digital > 0.5f && digital <= 1.01f;
}
} // namespace dti
