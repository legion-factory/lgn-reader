# Shared by Setup.exe and the portable ZIP scripts.
# Registers or removes only LgnReader's .txt association. Never changes Windows UserChoice.
[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)]
    [ValidateSet("Install","Uninstall")]
    [string]$Action,
    [string]$ExePath,
    [string]$RegistryRoot = ""
)

$ErrorActionPreference = "Stop"
$script:UserRoot = [Microsoft.Win32.Registry]::CurrentUser
$script:RootPath = $RegistryRoot.Trim('\')
$BackupPath = "Software\LegionFactory\LgnReaderTxtAssociation"
$ProgId = "LgnReader.Text"

function Full-Path([string]$Path) {
    if ($script:RootPath) { return "$($script:RootPath)\$Path" }
    return $Path
}

function Key-Exists([string]$Path) {
    $k = $script:UserRoot.OpenSubKey((Full-Path $Path))
    if ($null -eq $k) { return $false }
    $k.Dispose()
    return $true
}

function Read-Value([string]$Path, [string]$Name) {
    $result = [ordered]@{ Exists = $false; Kind = ""; Data = $null }
    $k = $script:UserRoot.OpenSubKey((Full-Path $Path))
    if ($null -eq $k) { return [pscustomobject]$result }
    try {
        if (@($k.GetValueNames()) -contains $Name) {
            $kind = $k.GetValueKind($Name)
            $value = $k.GetValue($Name, $null, [Microsoft.Win32.RegistryValueOptions]::DoNotExpandEnvironmentNames)
            $result.Exists = $true
            $result.Kind = $kind.ToString()
            switch ($kind.ToString()) {
                "Binary" { $result.Data = [Convert]::ToBase64String([byte[]]$value) }
                "None"   { $result.Data = [Convert]::ToBase64String([byte[]]$value) }
                "MultiString" { $result.Data = @($value) }
                "String" { $result.Data = [string]$value }
                "ExpandString" { $result.Data = [string]$value }
                "DWord" { $result.Data = [string]$value }
                "QWord" { $result.Data = [string]$value }
                default { throw "Unsupported registry value type $kind at HKCU\$Path ($Name)" }
            }
        }
    } finally {
        $k.Dispose()
    }
    return [pscustomobject]$result
}

function Same-Value($A, $B) {
    if ([bool]$A.Exists -ne [bool]$B.Exists) { return $false }
    if (-not $A.Exists) { return $true }
    if ([string]$A.Kind -ne [string]$B.Kind) { return $false }
    return ((ConvertTo-Json -InputObject $A.Data -Compress) -ceq (ConvertTo-Json -InputObject $B.Data -Compress))
}

function Write-Value([string]$Path, [string]$Name, $Value) {
    if (-not $Value.Exists) {
        $k = $script:UserRoot.OpenSubKey((Full-Path $Path), $true)
        if ($null -ne $k) {
            try { $k.DeleteValue($Name, $false) } finally { $k.Dispose() }
        }
        return
    }

    $kind = [Microsoft.Win32.RegistryValueKind]$Value.Kind
    $data = $Value.Data
    switch ([string]$Value.Kind) {
        { $_ -in @("Binary","None") } {
            $data = [Convert]::FromBase64String([string]$Value.Data)
        }
        "MultiString" { $data = [string[]]$Value.Data }
        "DWord" { $data = [int]$Value.Data }
        "QWord" { $data = [long]$Value.Data }
        default { $data = [string]$Value.Data }
    }

    $k = $script:UserRoot.CreateSubKey((Full-Path $Path))
    try { $k.SetValue($Name, $data, $kind) } finally { $k.Dispose() }
}

function Save-State($State) {
    $k = $script:UserRoot.CreateSubKey((Full-Path $BackupPath))
    try {
        $k.SetValue("State", (ConvertTo-Json -InputObject $State -Depth 10 -Compress), [Microsoft.Win32.RegistryValueKind]::String)
    } finally { $k.Dispose() }
}

$state = $null
$backup = $script:UserRoot.OpenSubKey((Full-Path $BackupPath))
if ($null -ne $backup) {
    try {
        $json = $backup.GetValue("State")
        if ($json) { $state = $json | ConvertFrom-Json }
    } finally { $backup.Dispose() }
}

if ($Action -eq "Install") {
    if (-not $ExePath -or -not (Test-Path -LiteralPath $ExePath)) {
        throw "LgnReader.exe not found: $ExePath"
    }
    $ExePath = (Resolve-Path -LiteralPath $ExePath).Path
    $command = '"' + $ExePath + '" "%1"'
    $icon = '"' + $ExePath + '",0'

    $entries = @(
        @("Software\Classes\$ProgId", "", "Text Document (LgnReader)"),
        @("Software\Classes\$ProgId\DefaultIcon", "", $icon),
        @("Software\Classes\$ProgId\shell\open\command", "", $command),
        @("Software\Classes\Applications\LgnReader.exe", "FriendlyAppName", "LgnReader"),
        @("Software\Classes\Applications\LgnReader.exe\DefaultIcon", "", $icon),
        @("Software\Classes\Applications\LgnReader.exe\shell\open\command", "", $command),
        @("Software\Classes\Applications\LgnReader.exe\SupportedTypes", ".txt", ""),
        @("Software\Classes\.txt\OpenWithProgids", $ProgId, ""),
        @("Software\Classes\.txt", "", $ProgId)
    )
    $unique = New-Object System.Collections.ArrayList
    $seen = @{}
    foreach ($e in $entries) {
        $id = $e[0] + "|" + $e[1]
        if (-not $seen.ContainsKey($id)) {
            [void]$unique.Add($e)
            $seen[$id] = $true
        }
    }

    $created = New-Object System.Collections.ArrayList
    $values = New-Object System.Collections.ArrayList
    $previous = @{}
    if ($null -ne $state) {
        foreach ($p in @($state.CreatedKeys)) { if ($p) { [void]$created.Add([string]$p) } }
        foreach ($v in @($state.Values)) { $previous[[string]$v.Path + "|" + [string]$v.Name] = $v }
    }

    foreach ($e in $unique) {
        $path = [string]$e[0]
        $name = [string]$e[1]
        $current = Read-Value $path $name
        $newValue = [pscustomobject]@{ Exists = $true; Kind = "String"; Data = [string]$e[2] }
        $id = "$path|$name"
        if ($previous.ContainsKey($id)) {
            $old = $previous[$id]
            if ((Same-Value $current $old.Written) -or (Same-Value $current $old.Original)) {
                $original = $old.Original
            } else {
                # Another program changed it after our installation.
                $original = $current
            }
        } else {
            $original = $current
        }
        [void]$values.Add([pscustomobject]@{ Path=$path; Name=$name; Original=$original; Written=$newValue })

        $parts = $path.Split('\')
        $prefix = [string]$parts[0]
        for ($i = 1; $i -lt $parts.Count; $i++) {
            $prefix += "\" + $parts[$i]
            if (-not (Key-Exists $prefix) -and -not $created.Contains($prefix)) {
                [void]$created.Add($prefix)
            }
        }
    }

    $state = [pscustomobject]@{ CreatedKeys=@($created.ToArray()); Values=@($values.ToArray()) }
    Save-State $state
    foreach ($v in $state.Values) {
        Write-Value $v.Path $v.Name $v.Written
    }
} else {
    if ($null -eq $state) { return }

    $values = @($state.Values)
    [array]::Reverse($values)
    foreach ($v in $values) {
        $current = Read-Value $v.Path $v.Name
        if (Same-Value $current $v.Written) {
            Write-Value $v.Path $v.Name $v.Original
        }
    }

    $keys = @($state.CreatedKeys)
    [array]::Reverse($keys)
    foreach ($path in $keys) {
        if (-not $path) { continue }
        $k = $script:UserRoot.OpenSubKey((Full-Path $path))
        if ($null -ne $k) {
            $empty = ($k.SubKeyCount -eq 0 -and $k.ValueCount -eq 0)
            $k.Dispose()
            if ($empty) {
                $script:UserRoot.DeleteSubKey((Full-Path $path), $false)
            }
        }
    }

    $script:UserRoot.DeleteSubKey((Full-Path $BackupPath), $false)
    $parent = "Software\LegionFactory"
    $k = $script:UserRoot.OpenSubKey((Full-Path $parent))
    if ($null -ne $k) {
        $empty = ($k.SubKeyCount -eq 0 -and $k.ValueCount -eq 0)
        $k.Dispose()
        if ($empty) { $script:UserRoot.DeleteSubKey((Full-Path $parent), $false) }
    }
}

if (-not $RegistryRoot) {
    try {
        if (-not ("LgnReaderTxtAssociation.ShellNotify" -as [type])) {
            Add-Type -Namespace LgnReaderTxtAssociation -Name ShellNotify -MemberDefinition @"
[System.Runtime.InteropServices.DllImport("shell32.dll")]
public static extern void SHChangeNotify(uint wEventId, uint uFlags, System.IntPtr dwItem1, System.IntPtr dwItem2);
"@
        }
        [LgnReaderTxtAssociation.ShellNotify]::SHChangeNotify(0x08000000, 0, [IntPtr]::Zero, [IntPtr]::Zero)
    } catch {
        # Explorer notification is not essential.
    }
}
