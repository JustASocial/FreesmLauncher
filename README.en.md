<div align="center">

# Freesm Horizon

**Minecraft Java Edition and the Rust-based Horizon client in one Windows launcher.**

[Windows x64 Setup](https://github.com/JustASocial/FreesmLauncher/releases/latest/download/Freesm-Horizon-x64-Setup.exe) · [Portable ZIP](https://github.com/JustASocial/FreesmLauncher/releases/latest/download/Freesm-Horizon-x64.zip) · [Releases](https://github.com/JustASocial/FreesmLauncher/releases) · [Русский](README.md)

</div>

![Freesm Horizon with Material You Dark](docs/screenshots/horizon/dark.png)

This fork of [FreesmLauncher](https://github.com/FreesmTeam/FreesmLauncher) adds [Horizon](https://github.com/horizon-rust/horizon) alongside existing Java instances. Each instance has its own settings, saves and mod folders.

## Getting started

1. Install the Windows x64 release into a separate directory. Setup needs WebView2. Alternatively, unpack the portable ZIP and run `freesmlauncher.exe`.
2. Choose a Microsoft or Ely.by account. You need your own Java Edition game files and Java 25 for preparation. Mojang game files are excluded from the package.
3. Select Horizon 26.4.1 or Elyhorizon 26.3. Use **Add Instance → Horizon · Rust** to browse the available builds, or **Minecraft · Java** for the original Java client.
4. Choose **Launch**. Allow several minutes for resource preparation on the first run.

The launcher passes the public Ely.by skin and classic/slim model to the 26.4.1 client. Multiplayer servers must support Ely.by. Realms and signed chat require Microsoft. Back up worlds before switching versions.

## Make it yours

- **Settings → Appearance → Theme** offers Material You Dark and Light. Fresh installations start with Freesm Dark.
- **Edit → Mods → Download → Horizon** opens the registry. Resource packs and shaders have dedicated pages. Native mods require a local build and run with your permissions. Only build trusted sources.
- **Translator** imports supported content from Java archives. Partial conversions require confirmation. Java logic and dependencies are not automatically translated.

![Horizon registry](docs/screenshots/horizon/catalog.png)

## Performance and updates

Across three paired runs the median time for 96 assets from Mojang fell from 1.805 s to 1.421 s. Reusing all 96 from a verified local cache took 0.631 s. Checking 5,404 already installed assets took 0.175 s instead of 0.610 s. [See the benchmark](docs/Horizon-performance.md) for individual timings and limitations.

Setup installations check this fork for updates every six hours by default. Verified packages install on exit. Allow extraction to finish before reopening. The previous installation is backed up and UserData is preserved. Update portable copies manually.

[Stable upstream synchronization](https://github.com/JustASocial/FreesmLauncher/actions/workflows/horizon-sync.yml) requires a clean merge, a successful build and installation checks. A conflict pauses publication for review.

[Checksums](https://github.com/JustASocial/FreesmLauncher/releases/latest/download/Horizon-SHA256.txt) · [Build guide](docs/README.md) · [Elyhorizon and Translator changes](integrations/README.md) · [License](LICENSE)
