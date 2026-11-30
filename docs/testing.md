# Testing

## Automated checks

`tools\check.cmd` covers compiler setup, icon/state rules, configuration parsing and cached artwork, native HUD binding, SDK startup/shutdown, package structure and installer behavior. Release validation checks architecture, archive reproducibility, configuration and checksums.

`tools\check.cmd --graphics` additionally uses a real DirectX 11 device and WARP to read back texture pixels. It covers custom colors/opacity, hidden state, uploads and copies, unrelated resources, resource reuse, stale readback invalidation and restart.

The HUD bridge tests use controlled objects to verify ID/type/parent/setter checks, fresh lookup after recreation, and slot state. They complement actual game tests; they cannot prove the game's layout behavior on their own.

## Local automated results

Version 0.4.0 passed the complete local suite on Windows: 4 build-bootstrap tests, 19 core checks, 18 settings/artwork checks, 12 native HUD checks, 19 runtime policy checks, 199 SDK checks, 5 package tests and 24 installer groups. The real DirectX 11/WARP suite also passed. A source-only export built and passed the non-GPU suite without pre-existing build output.

The Windows workflow is prepared; it has not yet been run on GitHub.

## Game release checks

Use a disposable local career with Steam Cloud off. Keep normal profiles untouched.

1. Confirm the default active-only icon joins the shared native bar with another indicator visible.
2. Release the throttle and confirm the slot and excess background collapse.
3. Test `enabled=false`: no icon/empty slot and no input or image hooks.
4. Save with the package active, close the game, remove both the package and plugin, then load and save the same career. Record any normal mod-list notice.
5. Restore both components and load that save again.
6. Check pause/resume and HUD recreation; compare windowed and fullscreen layout at different resolutions/scales.

The package contains only a manifest, description, Mod Manager thumbnail, one UI layout, material, texture object and HUD icon texture. It has no saved-world definitions. Do not edit a save to hide dependency warnings or claim compatibility with unrelated gameplay mods.

## Verified baseline

Version 0.3.0 was confirmed in-game on ETS2 1.62.3.3s: the active icon shares the stock indicator background and the inactive slot collapses. Electric-truck input behavior was also verified during development.

Version 0.4.0 was checked on the same supported build using the disposable local DTI Test career:

- Disabled configuration: the user confirmed no icon or empty slot while testing Smart Throttle Control. The plugin log showed only the guarded HUD hiding hook, with no input/image hooks; it bound the hidden slot and shut down normally.
- Both components absent: the DLL and test-home package were removed with the production uninstall code. No indicator module was loaded. ETS2 showed a missing-mod warning; the user chose Continue, loaded the cab normally, saved again and closed the game. The game log records the local DTI Test career and its autosave load.
- Restored-mod save load: the save made without either component loaded successfully after reinstalling both. The user confirmed no icon with the game option Off, then the active amber icon in the shared bar and hidden inactive slot after enabling the option. Pause/resume also worked. Logs recorded native mode 0 (Off), then mode 2 (On), followed by normal shutdown.
- Display checks: disabled-mode testing ran windowed at 1280×720; restored/Off-to-On testing ran windowed at 1600×900. Earlier 0.3.0 integration was also checked on the normal fullscreen HUD. Arbitrary HUD replacement mods and every UI scale have not been exhaustively tested.

The temporary test used a separate game home. Normal career saves were not used for the removal test. The game can still issue its standard missing-mod warning; no save was rewritten to suppress it.

## 0.5.0 cleanup checks

The complete local non-GPU suite and DirectX hardware/WARP checks passed after the source refactor. Added checks cover the 276x162 JPEG, nine alpha-enabled ICO sizes, the executable's actual native icon resources, and the shared game fingerprint guard. The guard also passed a separate positive check against the installed supported game executable.

The native HUD layout and its three material/texture files are byte-identical to installed 0.4.0. The 0.4.0 in-game save/Off/On/pause tests above are retained as the gameplay baseline; they are not represented as a new driving test of 0.5.0.

The 0.5.0 plugin was also started in the supported game using the disposable local career. Its log confirmed the Smart Throttle Control and HUD hooks initialized. Mod Manager visibly showed the new thumbnail and Smart Throttle Indicator name while retaining the active package. The delivered source archive passed a fresh non-GPU build/test run, including the protected Windows temporary-folder path case.

## 0.6.0 release candidate

On 30 November 2026 the user tested the isolated DTI Test career on ETS2 1.62.3.3s. Active amber, release hiding, shared background and pause/resume all passed. Disabling the HUD package with the DLL still installed produced neither an icon nor an empty slot. The two untouched F10 captures are included under `assets/screenshots`; their filenames describe their actual contents, rather than capture order. The runtime log records 7,193 ticks, eight HUD visibility transitions, game-option Off/On transitions and orderly plugin shutdown.

The actual Workshop plugin-only setup was exercised against the local installation: the DLL matched the 0.6.0 payload afterward, and both the existing INI and the normal home's local SCS retained their prior hashes. This verifies local installer scope; it is not a live subscription/update test.

The package enabled with the DLL absent was also tested: the user confirmed a static gray icon, no crash, a successful save and normal closure. The F10 capture was inspected and confirms the inactive pedal occupying its native bar slot. This is the documented missing-plugin behavior, not the active-only behavior of a complete installation. The 0.6.0 DLL and local SCS were then restored to the normal installation through the production installer service; both payload hashes matched and the pre-test INI hash was preserved. Current official SCS Workshop Uploader validation, a live Workshop subscription and the first remote Windows workflow remain unverified. Local archive validation is not official uploader validation.

Final local verification for 0.6.0 completed successfully: 4 build-bootstrap tests, 19 core checks, 18 settings/artwork checks, 12 HUD bridge checks, 19 runtime-policy checks, 199 SDK lifecycle checks, 19 Python tests and 30 installer groups, followed by the real DirectX hardware/WARP suite. Release validation checks ten SHA-256 entries, both fixed installer editions, exact embedded bytes/metadata and reproducible standard/Workshop content. The source-only ZIP was extracted into a fresh folder and passed the complete non-GPU check without pre-existing build output. No remote CI result is implied.
