<#
.SYNOPSIS
    Cleanly removes LgnReader Start Menu shortcut, user PATH entry, HKCU App Paths, and HKCU .md associations.
#>
[CmdletBinding()]
param()

$ErrorActionPreference = "Stop"

$InstallDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$NormalizedInstall = $InstallDir.TrimEnd('\')

Write-Host "Uninstalling LgnReader integration for: $InstallDir" -ForegroundColor Cyan

# Restore/remove .txt association registered by install.ps1 or Setup.exe.
$TxtAssociationScript = Join-Path $InstallDir "txt-association.ps1"
if (Test-Path -LiteralPath $TxtAssociationScript) {
    & $TxtAssociationScript -Action Uninstall
    Write-Host "  [OK] Cleaned HKCU .txt association" -ForegroundColor Green
} elseif (Test-Path "HKCU:\Software\LegionFactory\LgnReaderTxtAssociation") {
    throw "txt-association.ps1 is missing; restore it from the LgnReader ZIP to remove the .txt association."
}

# 1. Remove Start Menu shortcut
$ShortcutPath = Join-Path $env:APPDATA "Microsoft\Windows\Start Menu\Programs\LgnReader.lnk"
if (Test-Path $ShortcutPath) {
    Remove-Item $ShortcutPath -Force
    Write-Host "  [OK] Removed Start Menu shortcut" -ForegroundColor Green
}

# 2. Remove from user PATH
$CurrentUserPath = [Environment]::GetEnvironmentVariable("Path", "User")
if ($CurrentUserPath) {
    $Filtered = $CurrentUserPath.Split(';') | Where-Object {
        $_ -and $_.Trim() -ne "" -and $_.TrimEnd('\') -ine $NormalizedInstall
    }
    [Environment]::SetEnvironmentVariable("Path", ($Filtered -join ';'), "User")
    Write-Host "  [OK] Removed from user PATH" -ForegroundColor Green
}

# 3. Remove HKCU App Paths
$AppPathKey = "HKCU:\Software\Microsoft\Windows\CurrentVersion\App Paths\LgnReader.exe"
if (Test-Path $AppPathKey) {
    Remove-Item $AppPathKey -Recurse -Force
    Write-Host "  [OK] Removed HKCU App Paths entry" -ForegroundColor Green
}

# 4. Remove HKCU ProgId & .md/.markdown references pointing to LgnReader.Markdown
$ProgId = "LgnReader.Markdown"
$ProgIdKey = "HKCU:\Software\Classes\$ProgId"
if (Test-Path $ProgIdKey) {
    Remove-Item $ProgIdKey -Recurse -Force
}
foreach ($ext in @(".md", ".markdown")) {
    $ExtKey = "HKCU:\Software\Classes\$ext"
    if (Test-Path $ExtKey) {
        $cur = (Get-ItemProperty -Path $ExtKey -ErrorAction SilentlyContinue).'(default)'
        if ($cur -eq $ProgId) {
            Remove-ItemProperty -Path $ExtKey -Name "(Default)" -ErrorAction SilentlyContinue
        }
        $owp = "$ExtKey\OpenWithProgids"
        if (Test-Path $owp) {
            Remove-ItemProperty -Path $owp -Name $ProgId -ErrorAction SilentlyContinue
        }
    }
}
Write-Host "  [OK] Cleaned HKCU .md / .markdown associations" -ForegroundColor Green

Write-Host ""
Write-Host "Uninstall complete. You may now delete the folder: $InstallDir" -ForegroundColor Cyan
