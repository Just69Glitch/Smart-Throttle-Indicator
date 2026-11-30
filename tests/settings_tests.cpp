#include "../src/settings.h"
#include "../src/images.h"
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <chrono>
#include <cstring>

static unsigned checks = 0;
void check(bool ok, const char* label)
{
    if (!ok)
    {
        printf("FAIL %s\n", label);
        exit(1);
    }
    checks++;
    printf("PASS %s\n", label);
}
int main()
{
    auto defaults = dti::ParseSettings("");
    check(defaults.value.enabled && defaults.value.hideInactive && !defaults.value.verboseLogging &&
              defaults.value.opacity == 100,
          "missing settings default to an active-only icon");
    auto custom = dti::ParseSettings(
        "\xEF\xBB\xBF[Indicator]\r\nenabled=false\r\ninactive=hide\r\nactive_color=#12abEF\r\ninactive_color="
        "#234567\r\nopacity=40 ; percent\r\n[Diagnostics]\r\nverbose_logging=true\r\n");
    check(!custom.value.enabled && custom.value.hideInactive && custom.value.verboseLogging &&
              custom.value.opacity == 40,
          "INI behavior and logging settings are parsed");
    check(custom.value.active.r == 0x12 && custom.value.active.g == 0xab && custom.value.active.b == 0xef,
          "active RGB hex color preserves channel order");
    check(custom.value.inactive.r == 0x23 && custom.value.inactive.g == 0x45 &&
              custom.value.inactive.b == 0x67 && custom.invalidValues == 0,
          "inactive RGB hex color is parsed");
    auto invalid =
        dti::ParseSettings("[Indicator]\nenabled=perhaps\ninactive=blink\nactive_color=#xyz123\ninactive_"
                           "color=#12\nopacity=101\n[Diagnostics]\nverbose_logging=never\n");
    check(invalid.invalidValues == 6 && invalid.value.enabled && invalid.value.hideInactive &&
              invalid.value.opacity == 100 && !invalid.value.verboseLogging,
          "malformed fields fall back individually");
    auto mixed = dti::ParseSettings("[INDICATOR]\nopacity=-1\nopacity=25\nInactive=GRAY\nactive_color=#"
                                    "010203\nunknown=99\n[other]\nopacity=0\n");
    check(mixed.value.opacity == 25 && !mixed.value.hideInactive && mixed.value.active.r == 1 &&
              mixed.invalidValues == 1,
          "case, repeated fields, unknown sections and invalid numbers are handled");
    check(dti::ParseSettings(std::string(65537, 'x')).invalidValues == 1,
          "oversized configuration is bounded");
    check(!dti::LoadSettingsFile(L"build\\missing-dti-config-for-test.ini").fileFound,
          "absent config uses defaults without writing files");
    std::filesystem::create_directories(L"build\\settings-tests");
    const std::wstring path = L"build\\settings-tests\\settings.ini";
    {
        std::ofstream file(std::filesystem::path(path), std::ios::binary);
        file << "[Indicator]\nopacity=70\n";
    }
    auto disk = dti::LoadSettingsFile(path);
    check(disk.fileFound && disk.value.opacity == 70, "config is read from the specified file");
    dti::ImageCache normal;
    bool defaultHidden = true;
    for (auto pixel : normal.Get(false, true))
        defaultHidden = defaultHidden && pixel.a == 0;
    check(defaultHidden, "inactive image is hidden with untouched defaults");
    auto c = normal.Get(true, true)[14 * 128 + 25];
    check(c.r == 255 && c.g == 180 && c.b == 0 && c.a == 255,
          "cached default active image matches original amber");
    dti::Settings style;
    style.hideInactive = false;
    style.active = {30, 20, 10, 255};
    style.inactive = {60, 50, 40, 255};
    style.opacity = 40;
    dti::ImageCache styled(style);
    c = styled.Get(true, true)[14 * 128 + 25];
    check(c.r == 10 && c.g == 20 && c.b == 30 && c.a == 102,
          "cached custom active color and opacity are applied");
    c = styled.Get(false, true)[14 * 128 + 25];
    check(c.r == 40 && c.g == 50 && c.b == 60 && c.a == 102, "cached inactive style is applied");
    c = styled.Get(true, true, true)[14 * 128 + 25];
    check(c.b == 10 && c.g == 20 && c.r == 30 && c.a == 102, "RGBA cache swaps channels once");
    style.hideInactive = true;
    dti::ImageCache hidden(style);
    bool clear = true;
    for (auto pixel : hidden.Get(false, true))
        clear = clear && pixel.a == 0;
    check(clear && hidden.Get(true, true)[14 * 128 + 25].a == 102, "hide mode hides only inactive artwork");
    clear = true;
    for (auto pixel : styled.Get(true, false))
        clear = clear && pixel.a == 0;
    check(clear, "menus remain transparent");
    check(normal.Get(false, true)[0].a == 0 &&
              !dti::IsOurTexture(128, 64, 512, normal.Get(false, true).data()),
          "render cache removes the private registration marker");
    const auto* active = styled.Get(true, true).data();
    const auto* inactive = styled.Get(false, true).data();
    bool stable = true;
    for (unsigned i = 0; i < 10000; i++)
        stable = stable && styled.Get((i & 1) != 0, true).data() == ((i & 1) ? active : inactive);
    check(stable, "repeated toggles select existing immutable image buffers");
    volatile unsigned checksum = 0;
    auto start = std::chrono::steady_clock::now();
    for (unsigned i = 0; i < 100; i++)
    {
        auto image = dti::Pixels((i & 1) != 0);
        checksum += image[14 * 128 + 25].r;
    }
    auto middle = std::chrono::steady_clock::now();
    for (unsigned i = 0; i < 100; i++)
        checksum += normal.Get((i & 1) != 0, true)[14 * 128 + 25].r;
    auto finish = std::chrono::steady_clock::now();
    printf("CPU sample (100 toggles): old image generation %.3f ms; cached selection %.3f ms; checksum=%u\n",
           std::chrono::duration<double, std::milli>(middle - start).count(),
           std::chrono::duration<double, std::milli>(finish - middle).count(), checksum);
    printf("%u settings/artwork checks passed\n", checks);
}
