# Windows x64, Rust stable GNU and MinGW windres. Use only a clean staging tree.
param(
    [Parameter(Mandatory)][string]$Staging,
    [Parameter(Mandatory)][string]$Output
)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath $Staging).Path
$out = [IO.Path]::GetFullPath($Output)
Push-Location $PSScriptRoot
try {
    cargo build --locked --release
    if ($LASTEXITCODE) {throw 'Tauri build failed'}
    $target = if ($env:CARGO_TARGET_DIR) {$env:CARGO_TARGET_DIR} else {"$PWD/target"}
    $release = (Resolve-Path -LiteralPath "$target/release").Path
    $env:FH_UI = Join-Path $release 'freesm-horizon-setup.exe'
    $env:FH_LOADER = Join-Path $release 'WebView2Loader.dll'
    Set-Content -Encoding Ascii -Value '1 ICON "icons/icon.ico"' "$release/fh-icon.rc"
    windres.exe -I "$PWD" "$release/fh-icon.rc" -O coff -o "$release/fh-icon.o"
    if ($LASTEXITCODE) {throw 'Icon compilation failed'}
    rustc --edition 2021 -C opt-level=s -C strip=symbols -C "link-arg=$release/fh-icon.o" -o "$release/bootstrap.exe" bootstrap.rs
    if ($LASTEXITCODE) {throw 'Setup bootstrap failed'}
    python -X utf8 package.py "$root" "$release/bootstrap.exe" "$out"
    if ($LASTEXITCODE) {throw 'Packaging failed'}
} finally {
    Pop-Location
}
