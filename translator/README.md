# Horizon runtime tools

The launcher uses three executables in the runtime folder next to freesmlauncher.exe.

1. From the launcher repository build `cargo build --locked --release --manifest-path translator/Cargo.toml`. Copy horizon-catalog.exe into runtime. This utility reads the signed index cached by Horizon and returns only the fields needed for display. Downloads still go through the official CLI.
2. In a separate [Horizon checkout](https://github.com/horizon-rust/horizon/tree/de1eaaee2cee4d66398e30b943aa5566715c198d), build `cargo build --locked --release -p horizon-port-pack-cli`. Copy horizon-port-pack.exe into runtime.
3. Build pack.rs against the same checkout. In a temporary Cargo project use this manifest, replacing the path with the absolute path to the checkout. Copy pack.rs into src/main.rs, build with Cargo and place horizon-pack-content.exe in runtime.

```toml
[package]
name = "horizon-pack-content"
version = "0.1.0"
edition = "2021"
[dependencies]
horizon-mod-package = { path = "C:/src/horizon/crates/horizon-mod-package" }
```

The packer validates both the input folder and the packed archive. Only content mods are accepted. It creates a new file exclusively and refuses a different mod ID or executable modules.

The optional local Horizon Translator build adds the modern command, detailed reports and nested-module checks. It is not redistributed. The Windows integration recognises the tested local JAR and runtime by their SHA-256 values. Other builds use the two official Horizon libraries for content import. Legacy Fabric source export remains separate.

## GUI regression test

Configure CMake with `-DFREESM_THEME_QA=ON` only for test builds. With a disposable profile containing two instances including Horizon-26.4.1 and a local registry, set QT_QPA_PLATFORM=offscreen and FREESM_QA_OUTPUT to an existing screenshot directory. Launch with --dir pointing to that profile. Check the process exit code and THEME_QA log messages. Release builds use the default OFF setting.
