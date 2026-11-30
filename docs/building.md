# Building

Build on Windows x64 with Visual Studio C++ tools, a Windows SDK and Python 3. No Python packages are required. The optional installer uses Windows' .NET Framework C# compiler.

`tools\build.cmd` discovers the x64 compiler through an existing Developer Prompt or `vswhere`, creates output directories, exports the original icon, packages the UI and links the plugin. If automatic discovery is unavailable, set `DTI_VCVARS64` to your `vcvars64.bat` path.

`VERSION` supplies the release version. Generated binaries and packages go in `dist`; intermediate files go in `build`. Neither directory belongs in source control. The official SCS telemetry headers and MinHook source are vendored with their licenses. The stock layout needed to rebuild the package is included; the game executable and extraction tool are not required to build a release.

`tools\check.cmd` builds the release, runs non-graphics tests, builds the installer and verifies its output. It also writes and checks `dist\SHA256SUMS.txt`. Run it after changing release inputs. `--graphics` adds the local DirectX suite.

The GitHub workflow runs the non-graphics checks on Windows. Hardware rendering and actual game behavior remain separate manual release checks. The release validator verifies executable architecture, default configuration, deterministic UI packaging and the built payload checksums; it does not claim every compiler produces an identical DLL.

Artwork is committed under `assets`. Run `tools\build-artwork.cmd` to regenerate the Mod Manager JPEG and multi-resolution installer ICO from `tools\BrandAssets.cs`. No extra package installation is required. The installer embeds the ICO both as its native executable icon and as the window icon.

Version 0.6.0 builds two installers: the full standalone setup and the Workshop plugin-only setup. Both use the same one-button interface and licence documents; the latter has no embedded local HUD package. `build/workshop` is the unpacked uploader tree, and `dist/SmartThrottleIndicator-Workshop-<version>.zip` is its deterministic archive. These are local artifacts, not a published Workshop item.

Every build copies the original MIT licence, third-party notices and full MinHook/SCS SDK licences beside the release payload. Public publication is separately gated by the policy review; passing the build or uploader does not establish permission for private game interfaces.
