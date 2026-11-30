#pragma once
#include <cstdint>
#include <vector>
namespace dti
{
constexpr unsigned Width = 128, Height = 64;
struct Color
{
    uint8_t b, g, r, a;
};
std::vector<Color> Pixels(bool engaged, bool hidden = false);
bool IsOurTexture(unsigned width, unsigned height, unsigned rowPitch, const void* data);
bool SlotVisible(bool enabled, bool hideInactive, bool engaged, bool driving);
bool NativeEngaged(int mode, uint8_t latch, float digital, bool driving);
} // namespace dti
