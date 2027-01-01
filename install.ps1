<#
.SYNOPSIS
    Zero-admin Windows setup for LgnReader (Start Menu shortcut for Flow Launcher, user PATH, App Paths, and optional .md file association).
.PARAMETER SkipFileAssoc
    Do not modify HKCU .md / .markdown / .txt file associations.
.PARAMETER SkipTxtFileAssoc
    Do not modify the HKCU .txt file association, but keep .md / .markdown associations.
.PARAMETER AssociateTxt
    Associate .txt files even when -SkipFileAssoc is specified. Without either skip option, .txt is associated by default.
#>
[CmdletBinding()]
param(
    [switch]$SkipFileAssoc,
    [switch]$SkipTxtFileAssoc,
    [switch]$AssociateTxt
)

$ErrorActionPreference = "Stop"

$InstallDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$ExePath = Join-Path $InstallDir "LgnReader.exe"

if (-not (Test-Path $ExePath)) {
    throw "LgnReader.exe not found in $InstallDir. Run install.ps1 from the extracted LgnReader folder."
}

Write-Host "Installing LgnReader from: $InstallDir" -ForegroundColor Cyan

# 1. Start Menu shortcut (indexed automatically by Windows Start Menu and Flow Launcher)
$StartMenuDir = Join-Path $env:APPDATA "Microsoft\Windows\Start Menu\Programs"
$ShortcutPath = Join-Path $StartMenuDir "LgnReader.lnk"
$WshShell = New-Object -ComObject WScript.Shell
$Shortcut = $WshShell.CreateShortcut($ShortcutPath)
$Shortcut.TargetPath = $ExePath
$Shortcut.WorkingDirectory = $InstallDir
$Shortcut.IconLocation = "$ExePath,0"
$Shortcut.Description = "LgnReader - AI-Native Markdown Reader & Editor"
$Shortcut.Save()
Write-Host "  [OK] Start Menu shortcut created: $ShortcutPath" -ForegroundColor Green

# 2. Add install directory to user PATH (idempotent)
$CurrentUserPath = [Environment]::GetEnvironmentVariable("Path", "User")
$PathParts = @()
if ($CurrentUserPath) {
    $PathParts = $CurrentUserPath.Split(';') | Where-Object { $_ -and $_.Trim() -ne "" }
}
$NormalizedInstall = $InstallDir.TrimEnd('\')
$AlreadyInPath = $PathParts | Where-Object { $_.TrimEnd('\') -ieq $NormalizedInstall }
if (-not $AlreadyInPath) {
    $NewPath = ($PathParts + $NormalizedInstall) -join ';'
    [Environment]::SetEnvironmentVariable("Path", $NewPath, "User")
    Write-Host "  [OK] Added to user PATH: $NormalizedInstall" -ForegroundColor Green
} else {
    Write-Host "  [OK] Already in user PATH: $NormalizedInstall" -ForegroundColor DarkGray
}

# 3. Register HKCU App Paths (allows Win+R -> LgnReader and Flow Launcher / ShellExecute lookup)
$AppPathKey = "HKCU:\Software\Microsoft\Windows\CurrentVersion\App Paths\LgnReader.exe"
New-Item -Path $AppPathKey -Force | Out-Null
Set-ItemProperty -Path $AppPathKey -Name "(Default)" -Value $ExePath
Set-ItemProperty -Path $AppPathKey -Name "Path" -Value $InstallDir
Write-Host "  [OK] Registered HKCU App Paths for LgnReader.exe" -ForegroundColor Green

# 4. Optional HKCU .md / .markdown file association
if (-not $SkipFileAssoc) {
    $ProgId = "LgnReader.Markdown"
    $ProgIdKey = "HKCU:\Software\Classes\$ProgId"
    New-Item -Path "$ProgIdKey\DefaultIcon" -Force | Out-Null
    New-Item -Path "$ProgIdKey\shell\open\command" -Force | Out-Null
    Set-ItemProperty -Path $ProgIdKey -Name "(Default)" -Value "Markdown Document (LgnReader)"
    Set-ItemProperty -Path "$ProgIdKey\DefaultIcon" -Name "(Default)" -Value "`"$ExePath`",0"
    Set-ItemProperty -Path "$ProgIdKey\shell\open\command" -Name "(Default)" -Value "`"$ExePath`" `"%1`""

    foreach ($ext in @(".md", ".markdown")) {
        $ExtKey = "HKCU:\Software\Classes\$ext"
        New-Item -Path $ExtKey -Force | Out-Null
        Set-ItemProperty -Path $ExtKey -Name "(Default)" -Value $ProgId
        New-Item -Path "$ExtKey\OpenWithProgids" -Force | Out-Null
        New-ItemProperty -Path "$ExtKey\OpenWithProgids" -Name $ProgId -Value "" -PropertyType String -Force | Out-Null
    }
    Write-Host "  [OK] Associated .md and .markdown in HKCU with LgnReader" -ForegroundColor Green
} else {
    Write-Host "  [SKIP] File association skipped (-SkipFileAssoc)" -ForegroundColor Yellow
}

# 5. .txt association (enabled by default). Windows UserChoice is never modified.
if (-not $SkipTxtFileAssoc -and (-not $SkipFileAssoc -or $AssociateTxt)) {
    & (Join-Path $InstallDir "txt-association.ps1") -Action Install -ExePath $ExePath
    Write-Host "  [OK] Associated .txt in HKCU and added LgnReader to Open with" -ForegroundColor Green
} else {
    Write-Host "  [SKIP] .txt file association skipped" -ForegroundColor Yellow
}

# Notify Windows Explorer of environment/association changes
try {
    Add-Type -Namespace Win32 -Name ShellNotify -MemberDefinition @"
[System.Runtime.InteropServices.DllImport("shell32.dll")]
public static extern void SHChangeNotify(uint wEventId, uint uFlags, System.IntPtr dwItem1, System.IntPtr dwItem2);
"@ -ErrorAction SilentlyContinue
    [Win32.ShellNotify]::SHChangeNotify(0x08000000, 0x0000, [IntPtr]::Zero, [IntPtr]::Zero)
} catch {
    # Non-fatal
}

Write-Host ""
Write-Host "Done! Open a new terminal to use 'LgnReader.exe' from PATH, or type 'lgn' in Flow Launcher." -ForegroundColor Cyan
