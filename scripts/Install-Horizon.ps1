# Run after cmake --install, pointing at the directory containing freesmlauncher.exe.
param([Parameter(Mandatory)][string]$LauncherDirectory, [string]$Cache = (Join-Path $env:TEMP 'FreesmHorizonReleases'))
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath $LauncherDirectory).Path
if (!(Test-Path -LiteralPath (Join-Path $root 'freesmlauncher.exe'))) { throw 'Launcher executable not found' }
$runtime = Join-Path $root 'runtime'
New-Item -ItemType Directory -Force -Path $Cache,"$runtime/ely" | Out-Null
function Get-HorizonArchive([string]$Url,[string]$Digest,[string]$ArchiveName) {
    $file = Join-Path $Cache $ArchiveName
    if (!(Test-Path -LiteralPath $file)) {
        curl.exe -fsSL --retry 3 $Url -o $file
        if ($LASTEXITCODE) { throw "Download failed for $ArchiveName" }
    }
    if ((Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash -ne $Digest) { throw "Checksum mismatch for $ArchiveName" }
    return $file
}
$manager = Get-HorizonArchive 'https://github.com/horizon-rust/horizon/releases/download/launcher%400.2.162/horizon-launcher-windows-x64.zip' '65e4ca9363a99d94082b283a8c361db0b70ab1dc58fc17e00c1d88734a8ab26b' 'l.zip'
$ely = Get-HorizonArchive 'https://github.com/kkerneldev/Elyhorizon/releases/download/elyhorizon-v1.1.1/Elyhorizon-1.1.1-windows-x64.zip' 'c0f0a725ca933e1951f0f9f64b42fd648957aa9e95f60bfa7aa23849fa865822' 'ely.zip'
tar.exe -xf $manager -C $runtime
if ($LASTEXITCODE) { throw 'Could not extract Horizon launcher' }
tar.exe -xf $ely --strip-components 1 -C "$runtime/ely" Elyhorizon/horizon-client.exe Elyhorizon/LICENSE Elyhorizon/THIRD_PARTY_NOTICES.md
if ($LASTEXITCODE) { throw 'Could not extract Elyhorizon' }
if (!(Test-Path "$runtime/ely/horizon-client.exe") -or !(Test-Path "$runtime/horizon-launcher.exe")) { throw 'Incomplete installation' }
