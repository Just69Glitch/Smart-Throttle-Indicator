#pragma once
#include "settings.h"
#include <array>

namespace dti
{
class ImageCache
{
  public:
    explicit ImageCache(const Settings& settings = Settings{});
    const std::vector<Color>& Get(bool engaged, bool visible, bool rgba = false) const;

  private:
    std::array<std::vector<Color>, 6> images;
    bool enabled = true, hideInactive = false;
};
} // namespace dti
