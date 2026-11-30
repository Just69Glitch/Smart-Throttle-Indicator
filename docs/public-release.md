# Release checklist

Use the exact reviewed source revision for every release asset. Original project author: Just69Glitch. The first source publication contains one clean initial snapshot, with no development history.

## Build and compatibility

- Run `tools\check.cmd --graphics` locally and the Windows workflow on GitHub.
- Verify the exact supported executable fingerprint before changing compatibility metadata. Review native addresses and repeat in-game checks for every new game fingerprint.
- Check active/released, Off/On, pause/resume, disabled configuration, missing DLL and disabled HUD package in a disposable local career.
- Preserve the missing-mod warning behavior; never edit saves to hide it.
- Rebuild both fixed-mode installers after changing their embedded documentation or payloads. Validate all ten payload/licence checksums.
- Publish original and upstream licences with manual files; preserve their ownership exclusions.

## Distribution

- Standalone setup installs the local HUD, DLL and defaults. Workshop plugin setup installs only DLL/settings and leaves local HUD and saves untouched.
- Validate `build/workshop` with the current official SCS Workshop Uploader. Our reproducibility checks do not replace that validation.
- Test the subscribed HUD with the external DLL, including update and removal. Check duplicate local HUD guidance.
- Review the separate original Workshop preview and untouched gameplay captures in the uploader.
- Verify the plugin download, support and source URLs in the page text before publishing the Workshop item.
- Confirm uploaded assets and checksums correspond to the tagged source revision.

## Notices

The project is unofficial and has no SCS Software or Valve endorsement. It uses private native game functions in addition to the official SDK. No written permission specifically covering this implementation has been obtained; the author elected to proceed with that uncertainty documented. Do not describe SDK licensing, other community plugins or uploader acceptance as SCS approval. SCS-derived layout and gameplay imagery remain excluded from the original-work MIT licence.
