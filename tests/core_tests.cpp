#include "../src/core.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
void check(bool b, const char* n)
{
    if (!b)
    {
        std::printf("FAIL %s\n", n);
        std::exit(1);
    }
    std::printf("PASS %s\n", n);
}
int main()
{
    auto off = dti::Pixels(false), on = dti::Pixels(true);
    check(dti::IsOurTexture(128, 64, 512, off.data()), "original image fingerprint is recognized");
    check(!dti::IsOurTexture(128, 64, 512, on.data()),
          "updated amber pixels are not mistaken for an original registration");
    auto other = off;
    other[0].r ^= 1;
    check(!dti::IsOurTexture(128, 64, 512, other.data()), "unrelated image refused");
    check(!dti::IsOurTexture(128, 64, 4, off.data()), "undersized row pitch refused");
    check(!dti::IsOurTexture(128, 64, 512, nullptr), "missing initial data refused");
    check(!dti::IsOurTexture(64, 64, 256, off.data()), "unrelated size refused");
    unsigned opaque = 0, changed = 0;
    for (size_t i = 16; i < off.size(); i++)
    {
        opaque += off[i].a > 0;
        changed += std::memcmp(&off[i], &on[i], 4) != 0;
    }
    check(opaque > 200 && changed > 200, "visible artwork changes gray to amber");
    bool transparent = true;
    for (auto c : dti::Pixels(false, true))
        transparent = transparent && c.a == 0;
    check(transparent, "hidden image transparent");
    check(dti::NativeEngaged(2, 1, 1, true), "native full latch and held input light the icon");
    check(!dti::NativeEngaged(0, 1, 1, true), "disabled mode ignores stale latch");
    check(!dti::NativeEngaged(2, 1, 0, true), "release hides persisted latch");
    check(!dti::NativeEngaged(2, 1, 1, false), "pause clears indication");
    check(!dti::NativeEngaged(2, 255, 1, true), "invalid latch refused");
    check(!dti::NativeEngaged(2, 1, std::numeric_limits<float>::quiet_NaN(), true),
          "invalid digital input refused");
    check(!dti::SlotVisible(true, true, false, true), "inactive native slot must collapse in hide mode");
    check(dti::SlotVisible(true, true, true, true), "engaged native slot must participate in the strip");
    check(dti::SlotVisible(true, false, false, true), "optional gray mode keeps the inactive native slot");
    check(!dti::SlotVisible(false, false, true, true), "disabled indicator never requests a native slot");
    check(!dti::SlotVisible(true, false, true, false), "menu or paused state does not request a native slot");
    std::printf("19 core checks passed\n");
}
