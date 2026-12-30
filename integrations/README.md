# Optional source integrations

Freesm supports the bundled stock Horizon 26.4.1 via a loopback session service, Ely.by public textures, HORIZON_OFFLINE_SKIN and HORIZON_OFFLINE_SKIN_MODEL. The game receives an ephemeral ticket. The service uses the account token only for the Ely.by join endpoint. An explicit skin supplied by a server can take precedence. Microsoft accounts use the original client path.

## Native Ely client

The optional source patch is for [Horizon de1eaaee](https://github.com/horizon-rust/horizon/tree/de1eaaee2cee4d66398e30b943aa5566715c198d), under LGPL-3.0-or-later. It adapts the provider model used in [Elyhorizon](https://github.com/kkerneldev/Elyhorizon). It requires the Freesm session service. To build on Windows x64, install the Visual Studio C++ desktop toolchain with SDK, CMake and stable Rust MSVC. From the Freesm repository run:

```powershell
$patch = (Resolve-Path integrations/ely-26.4.1.patch).Path
git clone https://github.com/horizon-rust/horizon.git horizon-src
git -C horizon-src checkout de1eaaee2cee4d66398e30b943aa5566715c198d
git -C horizon-src apply --check $patch
git -C horizon-src apply $patch
Set-Location horizon-src
$env:RUSTFLAGS = '-C target-feature=+crt-static'
cargo build --locked --profile fast -p horizon-game
```

Install target/fast/horizon-client.exe under runtime/ely-26.4.1/ beside the launcher. Keep the matching client libraries and notices with it. Freesm selects this binary for the matching 26.4.1 build and Ely.by account only. Native mod builds use the compatible skin handoff. The 26.3 binary remains separate.

## Horizon Translator

The [upstream translator](https://github.com/merenotnoonereal/Horizon-Translator/tree/2c75a2fcaff7288e458d0b17bf7a7fad9be94eac) is installed separately. Only the added lines ship in translator-modern.patch. Apply to a clean checkout at the pinned revision using `git apply --unidiff-zero /path/to/translator-modern.patch`. Build with Java 21. The modern command accepts an input JAR, a new output directory and the runtime tools directory. See [runtime tools](../translator/README.md). The launcher checks its known local JAR digest and falls back to the Rust port tool for unrecognized builds. A valid content package does not imply Java gameplay parity.
