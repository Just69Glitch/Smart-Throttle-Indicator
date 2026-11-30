#pragma once
#include "settings.h"
namespace dti::render
{
bool Configure(const Settings& settings);
bool Initialize();
void Shutdown();
void SetState(bool active, bool visible);
bool WantsSlotVisible();
unsigned TextureCount();
} // namespace dti::render
