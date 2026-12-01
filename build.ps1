# Builds the mod and installs it into Geometry Dash.
# Usage (from this folder):  powershell -ExecutionPolicy Bypass -File build.ps1
# Add -Clean to wipe the build folder first (needed after changing Geode / GD versions).
param([switch]$Clean)

$ErrorActionPreference = "Stop"
Set-Location $PSScriptRoot

# Visual Studio build environment (Windows SDK, linker) for clang-cl
$env:PATH = "C:\Program Files (x86)\Microsoft Visual Studio\Installer;" + $env:PATH
$vc = "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
cmd /c "`"$vc`" >nul && set" | ForEach-Object {
    if ($_ -match '^([^=]+)=(.*)$') { Set-Item -Path "env:$($matches[1])" -Value $matches[2] }
}

if ($Clean -and (Test-Path build)) { Remove-Item -Recurse -Force build }

# Geode 6 needs clang-cl (MSVC's cl.exe fails on Geode's headers) and Ninja
# (the VS generator breaks on the non-ASCII user folder name).
if (Test-Path build/build.ninja) {
    geode build --ninja -b
} else {
    geode build --ninja -- -DCMAKE_C_COMPILER=clang-cl -DCMAKE_CXX_COMPILER=clang-cl
}
