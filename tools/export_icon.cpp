#include "../src/core.h"
#include <cstdio>

namespace
{
bool WritePixels(const char* path)
{
    const auto pixels = dti::Pixels(false);
    FILE* file = nullptr;
    if (fopen_s(&file, path, "wb") || !file)
        return false;
    const auto count = fwrite(pixels.data(), sizeof(dti::Color), pixels.size(), file);
    const bool closed = fclose(file) == 0;
    return count == pixels.size() && closed;
}
} // namespace

int main()
{
    return WritePixels("build/icon_off.bgra") ? 0 : 1;
}
