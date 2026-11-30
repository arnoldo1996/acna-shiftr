[CmdletBinding()]
param([switch]$Clean)

$ErrorActionPreference = "Stop"
$root = $PSScriptRoot
$buildDir = Join-Path $root "build"

function Find-CMake {
    $cmd = Get-Command cmake -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }
    $candidates = @(
        "C:\Program Files\Microsoft Visual Studio\2022\*\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe",
        "C:\Program Files (x86)\Microsoft Visual Studio\2022\*\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
    ) | ForEach-Object { Get-ChildItem $_ -ErrorAction SilentlyContinue } | Select-Object -First 1
    if ($candidates) { return $candidates.FullName }
    throw "CMake not found. Install CMake or the VS2022 C++ workload."
}

$cmake = Find-CMake

if ($Clean -and (Test-Path $buildDir)) {
    Remove-Item -Recurse -Force $buildDir
}

Write-Host "Configuring ACNA SHIFTR..."
& $cmake -S $root -B $buildDir -G "Visual Studio 17 2022" -A x64
if ($LASTEXITCODE -ne 0) { throw "Configure failed." }

Write-Host "Building VST3 + Standalone..."
& $cmake --build $buildDir --config Release --target SHIFTR_VST3 SHIFTR_Standalone -- /m
if ($LASTEXITCODE -ne 0) { throw "Build failed." }

$dist = Join-Path $root "dist"
New-Item -ItemType Directory -Force -Path $dist | Out-Null
$vst3 = Join-Path $buildDir "SHIFTR_artefacts\Release\VST3\ACNA SHIFTR.vst3"
if (Test-Path $vst3) {
    Remove-Item -Recurse -Force (Join-Path $dist "ACNA SHIFTR.vst3") -ErrorAction SilentlyContinue
    Copy-Item -Recurse $vst3 $dist
    Write-Host "VST3 -> dist\ACNA SHIFTR.vst3"
}
$exe = Join-Path $buildDir "SHIFTR_artefacts\Release\Standalone\ACNA SHIFTR.exe"
if (Test-Path $exe) {
    Copy-Item $exe $dist -Force
    Write-Host "Standalone -> dist\ACNA SHIFTR.exe"
}

$packageScript = Join-Path $root "scripts\package.ps1"
if (Test-Path $packageScript) {
    Write-Host "Packaging (ZIP + NSIS installer + checksums)..."
    try {
        & powershell -NoProfile -ExecutionPolicy Bypass -File $packageScript -SkipBuild -SkipTests
        if ($LASTEXITCODE -ne 0) { throw "exit $LASTEXITCODE" }
    }
    catch {
        Write-Warning "Packaging skipped: $($_.Exception.Message)"
    }
}

Write-Host "Done." -ForegroundColor Green
