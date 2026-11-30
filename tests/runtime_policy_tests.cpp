#include "scssdk_telemetry.h"
#include "../src/settings.h"
#include "../src/render.h"
#include "../src/mode.h"
#include "../src/hud.h"
#include "../src/log.h"
#include <cstdio>
#include <cstdlib>
#include <string>

// The supported game cannot run in a unit-test process. Substitute only the
// hook/configuration boundaries; exercise the real exported SDK orchestration.
namespace
{
dti::Settings config;
bool hudAllowed = true, modeAllowed = true, renderAllowed = true;
bool configuredEnabled = true, initialized = false;
unsigned hudStarts = 0, modeStarts = 0, renderStarts = 0;
unsigned eventStarts = 0, eventStops = 0, liveEvents = 0, gameLogs = 0;
unsigned failEvent = 0, checks = 0;
std::string order;
void Check(bool value, const char* name)
{
    ++checks;
    if (!value)
    {
        std::fprintf(stderr, "FAIL %s\n", name);
        std::exit(1);
    }
    std::printf("PASS %s\n", name);
}
SCSAPI_VOID GameLog(scs_log_type_t, scs_string_t)
{
    ++gameLogs;
}
SCSAPI_RESULT RegisterEvent(scs_event_t, scs_telemetry_event_callback_t, scs_context_t)
{
    ++eventStarts;
    if (eventStarts == failEvent)
        return SCS_RESULT_generic_error;
    ++liveEvents;
    return SCS_RESULT_ok;
}
SCSAPI_RESULT UnregisterEvent(scs_event_t)
{
    ++eventStops;
    Check(liveEvents > 0, "only successfully registered SDK events are removed");
    --liveEvents;
    return SCS_RESULT_ok;
}
scs_telemetry_init_params_v100_t Parameters()
{
    scs_telemetry_init_params_v100_t value{};
    value.common.game_id = "eut2";
    value.common.game_name = "Native policy tests";
    value.common.log = GameLog;
    value.register_for_event = RegisterEvent;
    value.unregister_from_event = UnregisterEvent;
    // Channel callbacks are unused by this plugin and intentionally absent.
    return value;
}
void Reset()
{
    scs_telemetry_shutdown();
    config = {};
    hudAllowed = modeAllowed = renderAllowed = true;
    configuredEnabled = true;
    hudStarts = modeStarts = renderStarts = 0;
    eventStarts = eventStops = liveEvents = gameLogs = failEvent = 0;
    order.clear();
}
} // namespace
namespace dti
{
SettingsResult LoadSettingsFile(const std::wstring&)
{
    return {config, 0, true};
}
std::wstring SettingsPath()
{
    return L"policy-fixture.ini";
}
void OpenLog() {}
void CloseLog() {}
void SetVerbose(bool) {}
void Log(const char*, ...) {}
void DebugLog(const char*, ...) {}
} // namespace dti
namespace dti::render
{
bool Configure(const Settings& value)
{
    order += 'C';
    configuredEnabled = value.enabled;
    return true;
}
bool Initialize()
{
    order += 'R';
    ++renderStarts;
    return renderAllowed;
}
void Shutdown()
{
    initialized = false;
}
void SetState(bool, bool) {}
} // namespace dti::render
namespace dti::hud
{
bool Initialize()
{
    order += 'H';
    ++hudStarts;
    initialized = hudAllowed;
    return hudAllowed;
}
void Shutdown()
{
    initialized = false;
}
} // namespace dti::hud
namespace dti::mode
{
bool Initialize()
{
    order += 'M';
    ++modeStarts;
    return modeAllowed;
}
void Shutdown() {}
void SetDriving(bool) {}
} // namespace dti::mode
int main()
{
    auto params = Parameters();
    Reset();
    config.enabled = false;
    Check(scs_telemetry_init(SCS_TELEMETRY_VERSION_1_01, &params) == SCS_RESULT_ok,
          "disabled supported game initializes successfully");
    Check(!configuredEnabled && order == "CH" && initialized,
          "disabled startup configures hidden policy before installing HUD hook");
    Check(hudStarts == 1 && modeStarts == 0 && renderStarts == 0,
          "disabled startup never installs input or DirectX hooks");
    Check(eventStarts == 0 && liveEvents == 0, "disabled startup never registers driving callbacks");
    Check(scs_telemetry_init(SCS_TELEMETRY_VERSION_1_00, &params) == SCS_RESULT_not_now,
          "second init is rejected without replacing active SDK state");
    Check(order == "CH", "second init does not reconfigure active visibility policy");
    scs_telemetry_shutdown();
    scs_telemetry_shutdown();
    Check(!initialized && eventStops == 0, "disabled shutdown is idempotent with no SDK callbacks");

    Reset();
    config.enabled = false;
    hudAllowed = false;
    Check(scs_telemetry_init(SCS_TELEMETRY_VERSION_1_01, &params) == SCS_RESULT_generic_error,
          "disabled HUD guard failure propagates as SDK error");
    Check(modeStarts == 0 && renderStarts == 0 && eventStarts == 0 && gameLogs == 0,
          "disabled HUD refusal never starts other hooks or reports readiness");
    hudAllowed = true;
    Check(scs_telemetry_init(SCS_TELEMETRY_VERSION_1_01, &params) == SCS_RESULT_ok,
          "failed disabled startup can retry cleanly");

    Reset();
    failEvent = 2;
    Check(scs_telemetry_init(SCS_TELEMETRY_VERSION_1_00, &params) == SCS_RESULT_generic_error,
          "event subscription failure propagates as SDK error");
    Check(order == "CMHR" && liveEvents == 0 && eventStarts == 2 && eventStops == 1 && !initialized,
          "partial startup rolls back the first SDK event and installed hooks");
    scs_telemetry_shutdown();
    scs_telemetry_shutdown();
    Check(eventStops == 1, "repeated cleanup does not unregister an event twice");
    failEvent = 0;
    Check(scs_telemetry_init(SCS_TELEMETRY_VERSION_1_01, &params) == SCS_RESULT_ok,
          "enabled startup succeeds after rollback");
    Check(liveEvents == 2 && gameLogs == 1, "enabled readiness follows two successful driving subscriptions");
    scs_telemetry_shutdown();
    Check(liveEvents == 0 && eventStops == 3, "successful startup removes both driving subscriptions");
    std::printf("%u native runtime policy checks passed.\n", checks);
}
