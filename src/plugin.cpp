#include "scssdk_telemetry.h"
#include "mode.h"
#include "render.h"
#include "log.h"
#include "settings.h"
#include "hud.h"
#include <cstring>
#include <type_traits>

// The official SDK aliases v101 to v100; review access if a future SDK changes it.
static_assert(std::is_same_v<scs_telemetry_init_params_v100_t, scs_telemetry_init_params_v101_t>);
static scs_telemetry_init_params_v100_t api = {};
static unsigned registered = 0;
static bool initialized = false;
static const scs_event_t events[] = {SCS_TELEMETRY_EVENT_started, SCS_TELEMETRY_EVENT_paused};
SCSAPI_VOID onEvent(scs_event_t event, const void*, scs_context_t)
{
    dti::mode::SetDriving(event == SCS_TELEMETRY_EVENT_started);
    dti::DebugLog(event == SCS_TELEMETRY_EVENT_started ? "Game driving" : "Game paused/menu");
}
static void cleanup()
{
    for (unsigned i = 0; i < 2; i++)
    {
        if (registered & (1u << i))
        {
            registered &= ~(1u << i);
            api.unregister_from_event(events[i]);
        }
    }
    dti::hud::Shutdown();
    dti::mode::Shutdown();
    dti::render::Shutdown();
    initialized = false;
    api = {};
    dti::Log("Plugin shut down; hooks disabled, callback storage retained until process exit.");
    dti::CloseLog();
}
SCSAPI_RESULT scs_telemetry_init(scs_u32_t version, const scs_telemetry_init_params_t* params)
{
    if (version != SCS_TELEMETRY_VERSION_1_00 && version != SCS_TELEMETRY_VERSION_1_01)
        return SCS_RESULT_unsupported;
    if (initialized)
        return SCS_RESULT_not_now;
    if (!params)
        return SCS_RESULT_invalid_parameter;
    const auto& incoming = *static_cast<const scs_telemetry_init_params_v100_t*>(params);
    if (!incoming.common.game_id || !incoming.common.log || !incoming.register_for_event ||
        !incoming.unregister_from_event)
        return SCS_RESULT_invalid_parameter;
    if (std::strcmp(incoming.common.game_id, "eut2"))
        return SCS_RESULT_unsupported;
    // Channel callbacks are not used; do not impose additional SDK requirements.
    api = incoming;
    dti::OpenLog();
    dti::Log("Smart Throttle Indicator native HUD plugin starting.");
    auto loaded = dti::LoadSettingsFile(dti::SettingsPath());
    dti::SetVerbose(loaded.value.verboseLogging);
    dti::Log("Settings: %s; enabled=%d inactive=%s opacity=%u%% verbose=%d",
             loaded.fileFound ? "INI" : "defaults", loaded.value.enabled,
             loaded.value.hideInactive ? "hide" : "gray", loaded.value.opacity, loaded.value.verboseLogging);
    if (loaded.invalidValues)
        dti::Log("Ignored %u invalid configuration value(s); valid values and defaults retained.",
                 loaded.invalidValues);
    // Configure publishes the slot visibility policy without installing DirectX hooks.
    // Even disabled mode needs the guarded HUD hook to collapse the packaged UI slot.
    if (!dti::render::Configure(loaded.value))
    {
        cleanup();
        return SCS_RESULT_generic_error;
    }
    if (!loaded.value.enabled)
    {
        dti::Log("Indicator disabled in configuration; installing only native HUD hiding hook.");
        if (!dti::hud::Initialize())
        {
            cleanup();
            return SCS_RESULT_generic_error;
        }
        initialized = true;
        api.common.log(SCS_LOG_TYPE_message, "[STI] Indicator disabled; native HUD slot hiding active.");
        return SCS_RESULT_ok;
    }
    if (!dti::mode::Initialize() || !dti::hud::Initialize() || !dti::render::Initialize())
    {
        cleanup();
        return SCS_RESULT_generic_error;
    }
    for (unsigned i = 0; i < 2; i++)
    {
        if (api.register_for_event(events[i], onEvent, nullptr) != SCS_RESULT_ok)
        {
            cleanup();
            return SCS_RESULT_generic_error;
        }
        registered |= 1u << i;
    }
    initialized = true;
    api.common.log(SCS_LOG_TYPE_message,
                   "[STI] Native HUD indicator ready. Enable Smart Throttle Indicator in Mod Manager.");
    return SCS_RESULT_ok;
}
SCSAPI_VOID scs_telemetry_shutdown()
{
    cleanup();
}
