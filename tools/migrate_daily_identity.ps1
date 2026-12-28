#Requires -Version 7.2
<#
.SYNOPSIS
    Adopt an older personal Azur Daily installation before replacing the plugin.
.DESCRIPTION
    Run once with the host stopped. Retains the old identity's files. Never merges
    two active histories or overwrites a destination file. No player IDs in output.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string] $CabbirdRoot,
    [switch] $CheckOnly
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$oldId = 'local.special-kibo-daily'
$newId = 'cabbird.special-kibo-daily'
$root = (Get-Item -LiteralPath $CabbirdRoot -Force).FullName
if (!(Test-Path -LiteralPath "$root/plugins/SpecialKiboDaily/manifest.json" -PathType Leaf)) {
    throw 'Expected the Cabbird directory containing plugins/SpecialKiboDaily.'
}

function Test-DailyPath([string] $Name) {
    $item = $root
    foreach ($part in @('') + $Name.Split('/')) {
        if ($part) { $item = Join-Path $item $part }
        if (!(Test-Path -LiteralPath $item)) { return $false }
        if ((Get-Item -LiteralPath $item -Force).Attributes -band [IO.FileAttributes]::ReparsePoint) {
            throw 'Linked profile paths are not supported.'
        }
    }
    return $true
}

$manifest = 'plugins/SpecialKiboDaily/manifest.json'
if (!(Test-DailyPath $manifest) -or
    (Get-Content -LiteralPath "$root/$manifest" -Raw | ConvertFrom-Json).id -notin @($oldId,$newId)) {
    throw 'Unexpected plugin identity.'
}

$setting = 'config/plugin-enablement.json'
$addFlag = $false
$migrated = $false
if (Test-DailyPath $setting) {
    $file = Join-Path $root $setting
    $original = [IO.File]::ReadAllText($file)
    $config = $original | ConvertFrom-Json -AsHashtable
    $flags = $config.plugins
    if ($flags -isnot [Collections.IDictionary]) { throw 'Invalid enablement settings.' }
    $migrated = $flags.Contains($newId)
    if ($flags.Contains($oldId)) {
        if ($flags[$oldId] -isnot [bool] -or ($migrated -and $flags[$oldId] -ne $flags[$newId])) {
            throw 'Conflicting enablement settings. No changes made.'
        }
        $addFlag = !$migrated
        $flags[$newId] = $flags[$oldId]
    }
}

$entries = @()
$pending = @()
$daily = '^(daily|history)-(cn|global|jp)-[0-9]+-[0-9]+(-[0-9]{4}-[0-9]{2}-[0-9]{2}(-individuals)?)?\.json(\.[01]\.[0-9]+)?$'
$gacha = '^gacha/(cn|global|jp)/[0-9a-f]{16}\.json$'
foreach ($area in 'state','config') {
    $source = "$area/plugins/$oldId"
    $target = "$area/plugins/$newId"
    if (Test-DailyPath $target) {
        foreach ($item in Get-ChildItem -LiteralPath "$root/$target" -Recurse -Force) {
            $name = [IO.Path]::GetRelativePath("$root/$target", $item.FullName).Replace('\','/')
            if (!(Test-DailyPath "$target/$name") -or (!$item.PSIsContainer -and !(Test-DailyPath "$source/$name"))) {
                throw 'Destination already contains a different installation. No changes made.'
            }
        }
    }
    if (!(Test-DailyPath $source)) { continue }
    foreach ($item in Get-ChildItem -LiteralPath "$root/$source" -Recurse -Force) {
        $name = [IO.Path]::GetRelativePath("$root/$source", $item.FullName).Replace('\','/')
        if (!(Test-DailyPath "$source/$name")) { throw 'Source changed during inspection.' }
        if ($item.PSIsContainer) { continue }
        if ($area -eq 'config' -and $name -ne 'config-filter.json') { continue }
        if ($area -eq 'state' -and $name -notmatch $daily -and $name -notmatch $gacha) { continue }
        $entry = @{ From=$item.FullName; To="$root/$target/$name"; Hash=(Get-FileHash -LiteralPath $item.FullName).Hash }
        $entries += $entry
        if (Test-DailyPath "$target/$name") {
            if ((Get-FileHash -LiteralPath $entry.To).Hash -ne $entry.Hash) {
                throw 'Two different versions of a record exist. No changes made.'
            }
        } else {
            $pending += $entry
        }
    }
}
if ($migrated -and $pending.Count) { throw 'New identity already in use. Do not reimport deleted records.' }
if (!$CheckOnly) {
    foreach ($entry in $pending) {
        [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($entry.To))
        [IO.File]::Copy($entry.From, $entry.To, $false)
    }
    foreach ($entry in $entries) {
        if ((Get-FileHash -LiteralPath $entry.From).Hash -ne $entry.Hash -or
            (Get-FileHash -LiteralPath $entry.To).Hash -ne $entry.Hash) {
            throw 'Data changed during migration. Check both directories before enabling the plugin.'
        }
    }
    if ($addFlag) {
        if ([IO.File]::ReadAllText($file) -cne $original) { throw 'Host settings changed during migration.' }
        $staging = "$file.$([guid]::NewGuid().ToString('N')).tmp"
        [IO.File]::WriteAllText($staging, ($config | ConvertTo-Json -Depth 20))
        [IO.File]::Move($staging, $file, $true)
    }
}
[pscustomobject]@{ CheckOnly=[bool]$CheckOnly; Files=$entries.Count; NewFiles=$pending.Count; CopyEnablement=$addFlag }
