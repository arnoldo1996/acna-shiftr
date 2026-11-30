# Builds dist\ACNA_SHIFTR_<version>_Setup.exe with Inno Setup 6.
[CmdletBinding()]
param()

$ErrorActionPreference = "Stop"
$root = Split-Path $PSScriptRoot -Parent

function Find-ISCC {
    $cmd = Get-Command iscc -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }

    $candidates = @(
        (Join-Path $env:LOCALAPPDATA "Programs\Inno Setup 6\ISCC.exe"),
        "C:\Program Files\Inno Setup 6\ISCC.exe",
        "C:\Program Files (x86)\Inno Setup 6\ISCC.exe",
        "C:\Program Files\Inno Setup 5\ISCC.exe"
    )

    foreach ($p in $candidates)
    {
        if (Test-Path $p) { return $p }
    }

    throw "Inno Setup 6 not found. Install it with: winget install JRSoftware.InnoSetup"
}

$plugin = Join-Path $root "build\SHIFTR_artefacts\Release\VST3\ACNA SHIFTR.vst3"
if (-not (Test-Path $plugin)) {
    throw "Plugin build not found at $plugin. Run .\build.ps1 first."
}

$iscc = Find-ISCC
$script = Join-Path $root "installer\SHIFTR.iss"

Write-Host "Compiling installer with $iscc"
& $iscc $script
if ($LASTEXITCODE -ne 0) { throw "Inno Setup failed with exit code $LASTEXITCODE." }

$version = (Select-String -Path (Join-Path $root "installer\SHIFTR.iss") -Pattern 'MyAppVersion "([0-9.]+)"').Matches[0].Groups[1].Value
$out = Join-Path $root "dist\ACNA_SHIFTR_${version}_Setup.exe"
if (Test-Path $out) { Write-Host "Installer -> $out" -ForegroundColor Green }
else { throw "Installer was not produced." }
