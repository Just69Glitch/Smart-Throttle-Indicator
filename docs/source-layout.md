# Source layout

The native DLL runs inside ETS2. The installer is only used to install, repair or remove files.

## Native plugin

- `plugin.cpp`: SDK startup, event registration and shutdown.
- `game_build.cpp`: exact executable fingerprint verification, shared by the input and HUD hooks.
- `mode.cpp`: reads Smart Throttle Control's existing latch and digital accelerator state.
- `hud.cpp` / `hud_bridge.cpp`: finds the current native indicator control and updates its visibility.
- `render.cpp`: owns DirectX hooks, tracked resources, uploads and image replacement. These stay together because they share synchronization and resource lifetime.
- `core.cpp` / `images.cpp`: artwork and engagement/visibility rules, plus cached styled images.
- `settings.cpp` / `log.cpp`: bounded configuration parsing and diagnostics.

Native offsets and function prefixes apply only to the supported executable. Check its fingerprint before accessing them. Resolve HUD controls from the current window tree each tick; do not retain UI pointers across window recreation. Hook trampolines and their original function pointers remain valid until process exit.

## Installer

- `core/SteamDiscovery.cs`: Steam metadata parsing and game-folder discovery.
- `core/ReparseSafety.cs`: Windows file metadata and path redirection checks, including OneDrive placeholders.
- `core/GameSettings.cs`: bounded, read-only profile and Steam Cloud option checks.
- `core/InstallerService.cs`: health checks and transactional install, repair and removal.
- `InstallerWindow.cs`: the compact Windows interface.
- `Program.cs`: startup, assembly metadata and embedded resource loading.

The service accepts payload bytes and game checks as constructor arguments. Tests use temporary folders and injected failures; they never need a real career or game installation.

## Assets and builds

`tools/BrandAssets.cs` draws the shared pedal mark for the Mod Manager thumbnail and installer icon. `tools/build-artwork.cmd` regenerates the committed Mod Manager JPEG, ICO, PNG icon preview and Workshop JPEG with Windows' drawing library. It is a build-time tool and is never installed with the mod.

`tools/package_mod.py` appends the indicator to the stock UI layout and writes the deterministic SCS archive. `tools/validate_release.py` checks the built files, native executable icon resources, managed installer editions and embedded payloads, mandatory licence files and checksums.

The `double_throttle_indicator` filenames and `dti` native identifiers retain the original name to preserve existing installations and settings. The visible product name is Smart Throttle Indicator.
