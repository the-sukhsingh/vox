# Builds vox.exe, embeds the icon and produces dist\VoxStudio-Setup-<version>.exe
# Requires: Blood SDK on PATH (or -BloodBin), LLVM clang/lld-link, Python + Pillow, Inno Setup 6.
param(
    [string]$BloodBin = "$env:LOCALAPPDATA\blood\sdk-0.0.28\bin",
    [string]$LlvmBin = "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Tools\Llvm\x64\bin"
)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root
$env:PATH = "$BloodBin;$LlvmBin;$env:PATH"

$iscc = @("$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe", "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe") |
    Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $iscc) { throw "Inno Setup 6 not found (winget install JRSoftware.InnoSetup)" }

python installer\gen_icon.py
New-Item -ItemType Directory -Force dist | Out-Null
blood build vox.main.main -o dist\vox.exe
if ($LASTEXITCODE -ne 0) { throw "blood build failed" }
python installer\embed_icon.py dist\vox.exe assets\vox.ico
& $iscc installer\vox.iss
if ($LASTEXITCODE -ne 0) { throw "ISCC failed" }
Copy-Item dist\vox.exe vox.exe -Force
Write-Host "Installer: $(Get-ChildItem dist -Filter 'VoxStudio-Setup-*.exe' | Select-Object -First 1 -ExpandProperty FullName)"
