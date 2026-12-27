# SPDX-FileCopyrightText: 2026 Suborno IME Authors
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Package the simple Inno Setup installer from the staged x64 files.
# Stock wizard, LZMA2 ultra solid compression, no screen images.
[CmdletBinding()]
param(
  [string]$StagingDir = "dist\staging-x64",
  [string]$OutputDir = "dist\installer"
)

$ErrorActionPreference = "Stop"
$repoRoot = Split-Path -Parent $PSScriptRoot
Set-Location $repoRoot
foreach ($name in @('StagingDir', 'OutputDir')) {
  $value = Get-Variable -Name $name -ValueOnly
  if (-not [System.IO.Path]::IsPathRooted($value)) {
    Set-Variable -Name $name -Value (Join-Path $repoRoot $value)
  }
}
if (-not (Test-Path -LiteralPath (Join-Path $StagingDir 'SubornoIME.dll'))) {
  throw "Staging directory incomplete: $StagingDir (run scripts\build_windows.bat first)"
}

$versionText = Get-Content -LiteralPath "src\core\common\SubornoVersion.h" -Raw
if ($versionText -notmatch 'kString = "([0-9]+\.[0-9]+\.[0-9]+)"') {
  throw "Could not read version from src\core\common\SubornoVersion.h"
}
$version = $Matches[1]

$iscc = $null
foreach ($candidate in @(
    "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe",
    "$env:ProgramFiles\Inno Setup 6\ISCC.exe")) {
  if ($candidate -and (Test-Path -LiteralPath $candidate)) {
    $iscc = $candidate
    break
  }
}
if (-not $iscc) {
  $command = Get-Command ISCC.exe -ErrorAction SilentlyContinue
  if ($command) { $iscc = $command.Source }
}
if (-not $iscc) {
  throw "ISCC.exe (Inno Setup 6) not found. Install Inno Setup 6 first."
}

New-Item -ItemType Directory -Force -Path $OutputDir | Out-Null
& $iscc "/DStagingDir=$StagingDir" "/DOutputDir=$OutputDir" `
  "/DMyAppVersion=$version" "installer\windows\suborno_installer.iss"
if ($LASTEXITCODE -ne 0) {
  throw "Inno Setup compilation failed with exit code $LASTEXITCODE"
}

$output = Join-Path $OutputDir "Suborno-Setup-x64.exe"
$item = Get-Item -LiteralPath $output
$hash = (Get-FileHash -LiteralPath $output -Algorithm SHA256).Hash.ToLowerInvariant()
Write-Host "Built $output"
Write-Host "Size: $($item.Length) bytes"
Write-Host "Suborno-Setup-x64.exe SHA256: $hash"
