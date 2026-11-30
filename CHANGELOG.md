# Changelog

## 0.6.0

- Added a separate Workshop plugin-only installer and matching maintenance scope.
- Restricted package compatibility to ETS2 1.62.3.3 and prepared versioned Workshop content with an inert informational fallback.
- Included the original and upstream licence documents in installer and manual build outputs.
- Added release checks for both installer payloads, their fixed modes and the Workshop package.
- Kept native engagement, rendering and HUD hook behavior unchanged.

## 0.5.0

- Renamed the visible mod to Smart Throttle Indicator and used the game's Smart Throttle Control wording.
- Added the Mod Manager thumbnail and matching installer executable/window icons.
- Split installer discovery, file safety, settings and installation into focused modules.
- Shared the native executable fingerprint guard between the input and HUD hooks.
- Retained existing installation filenames, configuration and game behavior.

## 0.4.0

- Simplified the installer and moved maintenance controls under More.
- Added installation checks, repair, removal and profile-aware double-throttle setting status.
- Fixed disabled mode so the packaged HUD slot stays hidden.
- Added SDK input/lifecycle checks and clear option-state diagnostics.
- Added portable compiler discovery, a shared check command and Windows CI.
- Separated generated output and local development records from source files.

## 0.3.0

- Integrated native HUD visibility so the icon joins the existing indicator bar while active and its slot collapses while inactive.

## 0.2.0

- Added configuration, cached artwork and the one-time installer.

## 0.1.0

- Initial native HUD indicator and game-loaded plugin.
