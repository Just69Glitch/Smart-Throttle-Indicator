# Native interface

The official telemetry SDK loads and unloads the plugin. It does not expose the game's Smart Throttle Control latch or adviser visibility, so this release uses a small version-specific interface in addition to the SDK.

Supported ETS2 1.62.3.3s executable SHA-256:

```text
055ec5343d53bd427de54b06eca74937f0d348dbb0c5d71862edddcf45e2db66
```

The plugin checks this fingerprint before native access, validates function prefixes and UI vtable entries, and refuses unsupported builds. Updating the version requires reviewing the new binary and repeating game tests; changing the version string alone is insufficient.

The input hook calls the original routine unchanged, then reads the existing latch and held digital input. It does not infer engagement from key timing or alter acceleration. The Smart Throttle Control option is enabled only in mode 2 on this supported build.

The HUD hook runs after the engine's adviser update and before native layout. It finds control `19062` in the current window, requires the expected text type and direct parent strip `1000`, then calls the engine's visibility setter. That setter invalidates the parent layout, allowing the existing shared background to resize. No UI object pointer survives between ticks.

The renderer recognizes only the dedicated image's dimensions and private pixel fingerprint. Cached images update that resource; it adds no overlay window or draw calls. Native slot visibility and image visibility share the same policy.

Shutdown disables callbacks and drains current work. Validated trampolines and module storage remain available until process exit for callbacks already entering a detour. General concurrent/deferred rendering and other game builds are outside this release's scope.
