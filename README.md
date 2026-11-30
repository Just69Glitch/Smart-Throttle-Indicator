# Smart Throttle Indicator

A pedal icon in Euro Truck Simulator 2's stock speedometer indicator bar. It turns amber during Smart Throttle Control's full-throttle hold and disappears on release, including its space in the bar.

![Smart Throttle Indicator](assets/mod_icon.jpg)

**Unofficial community mod.** Not affiliated with or endorsed by SCS Software or Valve. This plugin uses private game interfaces as described below; SDK licensing and technical tests do not constitute SCS approval.

The mod contains a HUD package and a required game-loaded DLL. Install them once; there is no companion application to start or close while playing. The indicator reads the game's existing state and does not change throttle behavior.

## In game

The amber pedal appears beside the parking brake at the lower left in this untouched capture. Compare the [active](assets/screenshots/active.png) and [released](assets/screenshots/inactive.png) views; the released view has no extra slot.

![Active indicator in the stock HUD](assets/screenshots/active.png)

## Requirements

| Requirement | Supported |
| --- | --- |
| Game | ETS2 **1.62.3.3s**, exact executable build |
| Platform | Windows x64, DirectX 11 |
| Display | Normal monitor play; VR is not supported |
| Controls | Smart Throttle Control enabled in the game's Controls settings |
| HUD | Stock speedometer indicator layout |
| Multiplayer | Not validated; single-player testing only |

This release uses a version-specific native interface in addition to the official SDK. A game update can require a new plugin, even if the displayed version changes only slightly. Unsupported executable fingerprints are refused before native game access. See the [native interface notes](docs/native-interface.md).

Other mods replacing `ui/adviser_tachometer.sii` can conflict. Giving this package priority selects its layout; it does not merge two different HUD layouts.

## Install the standalone release

[Downloads](https://github.com/Just69Glitch/Smart-Throttle-Indicator/releases/latest) · [Report a problem](https://github.com/Just69Glitch/Smart-Throttle-Indicator/issues)

1. Close ETS2 and run `SmartThrottleIndicator-Setup-0.6.0.exe` from the release download.
2. Click **Install**. The installer finds the game and ETS2 data folder automatically. Use **More** to choose different folders if needed.
3. Start ETS2 and enable **Smart Throttle Indicator** in your career's Mod Manager.
4. Enable **Smart Throttle Control** in Controls. Double-tap the accelerator key and hold the second press to engage full throttle.

The game's SDK notice may appear at startup. The DLL loads with the game; Mod Manager enables the HUD package separately.

**More** also contains installation checks, Repair, Uninstall and a shortcut to the indicator settings. Repair preserves your configuration. If the installer cannot reliably read the career's Smart Throttle Control setting, it displays **check in game**; the Controls screen is the source of truth.

### Manual installation

| File | Destination |
| --- | --- |
| `double_throttle_indicator.scs` | Your ETS2 data folder's `mod` directory |
| `double_throttle_indicator.dll` | The game's `bin/win_x64/plugins` directory |
| `double_throttle_indicator.ini` | Beside the DLL; keep an existing file when updating |

The filenames retain the original Double Throttle Indicator name so existing installations and settings stay compatible.

### Workshop plugin-only setup

The release includes `SmartThrottleIndicator-Workshop-Plugin-Setup-0.6.0.exe`. It installs, checks, repairs and removes only the DLL and settings; it never changes your local SCS package or saves and does not require an ETS2 data folder.

Use this edition with the subscribed Workshop HUD. If a local HUD package is already installed, disable that local copy in Mod Manager so it does not shadow Workshop updates. The installer reports a detected local copy and leaves it unchanged. To remove a Workshop installation, disable/unsubscribe its HUD and use the plugin-only setup's Uninstall action.

The Workshop HUD uses an exact supported-version package and an informational fallback containing no HUD modification. Download the [matching plugin-only setup](https://github.com/Just69Glitch/Smart-Throttle-Indicator/releases/download/v0.6.0/SmartThrottleIndicator-Workshop-Plugin-Setup-0.6.0.exe) for the required DLL. The standalone installer is the complete local-install option; Workshop availability is tracked in the release notes.

## Configuration

Close ETS2 before editing `double_throttle_indicator.ini` beside the installed DLL. Changes take effect on the next launch.

```ini
[Indicator]
enabled=true
inactive=hide
active_color=#FFB400
inactive_color=#919191
opacity=100

[Diagnostics]
verbose_logging=false
```

- `enabled`: enable or hide the indicator.
- `inactive=hide`: hide the inactive icon and collapse its slot. Use `gray` to keep the inactive icon visible.
- `active_color` / `inactive_color`: colors in `#RRGGBB` format.
- `opacity`: 0–100 percent.
- `verbose_logging`: detailed diagnostics, normally off.

Position and size follow the game's native widget. There is no separate placement menu. Invalid configuration values fall back individually to defaults.

## Removal and saves

Use **More → Uninstall** with ETS2 closed to remove both installed components. Your INI is retained. For manual removal, close ETS2 and delete the local SCS and DLL from the paths above; keep the INI if you want to reuse your settings. Disabling the package in Mod Manager removes the HUD widget but leaves the DLL installed; use Uninstall to remove the plugin too.

The package adds no trucks, parts, cargo, economy or map definitions. The DLL does not edit saves. Loading and saving the temporary career with both components removed, then restoring them and loading again, was tested successfully.

ETS2 displayed its missing-mod warning during that test. Choosing **Continue** loaded the truck normally. This mod does not suppress that game warning or guarantee compatibility with unrelated mods. [Recorded test results](docs/testing.md).

## Troubleshooting

| Symptom | Check |
| --- | --- |
| No icon during normal driving | Hidden while inactive is the default. Confirm the package, DLL and game option are enabled, then test the double-tap hold. |
| No response after a game update | Run **More → Check installation**. An unsupported build needs a compatible plugin release; disable the HUD package while waiting. |
| Icon stays inactive or its slot remains visible | Check that the DLL loaded successfully and the game build is supported. A static gray icon and occupied slot were confirmed when the DLL was absent; disable the HUD package until the matching plugin is installed. |
| Incorrect placement with another HUD mod | Check for a conflict over `ui/adviser_tachometer.sii`. |
| Installer says **check in game** | Profile settings are unavailable, unreadable or disagree. Check the game's Controls screen. |

The plugin writes `double_throttle_indicator.log` beside its DLL. For a report, include the exact game build, mod version, renderer and relevant error lines. Review logs before sharing; full game logs can contain local paths and career names. Never upload a whole profile or save unless it is needed and you choose to share it.

## Development

Build with Visual Studio C++ tools, a Windows SDK and Python 3. The installer uses Windows' .NET Framework compiler. No Python packages are required.

```bat
tools\build.cmd
tools\check.cmd
```

Run `tools\check.cmd --graphics` for the local DirectX checks. Actual game tests are separate from automated host tests. The [Windows workflow](https://github.com/Just69Glitch/Smart-Throttle-Indicator/actions) runs the non-GPU checks on GitHub. DirectX and actual game tests run locally.

See [source layout](docs/source-layout.md), [building](docs/building.md), [testing](docs/testing.md), and the [public release checklist](docs/public-release.md).

## License and credits

Original source and artwork are available under the [MIT License](LICENSE), authored and copyrighted by **[Just69Glitch](https://github.com/Just69Glitch)** for **Smart Throttle Indicator**. Reuse and modification are allowed; redistributed copies must retain the copyright and license notice. An on-screen credit is not required.

MIT does not relicense the vendored dependencies, SCS Software's stock UI layout or derivatives of that layout. Their notices and terms remain in effect. See [third-party notices](THIRD-PARTY-NOTICES.txt).
