# Retire (delete) published Workshop addons through Workbench.
#
# There is no web route and no CLI switch for this: deletion is the
# File > Remove from Workshop menu item, and it is irreversible. This script
# does everything except the click. For each ID it writes a stub project that
# carries the published GUID (no source needed), opens Workbench on it, waits
# for the window to close, then verifies against the public page with a
# cache-busted request.
#
#   # what have I published?
#   .\remove-addon.ps1 -Author goxy701 -List
#
#   # remove one
#   .\remove-addon.ps1 -Id 4BA01CCF4DCFF99B
#
#   # remove several, one window at a time (default)
#   .\remove-addon.ps1 -Id 4BA01CCF4DCFF99B,830189C2DD6CD8F1,F3B4B03D773D4374
#
#   # several windows at once, opened 20 s apart (works, see caveat below)
#   .\remove-addon.ps1 -Id a,b,c,d -Parallel
#
#   # write the stub projects and stop; open Workbench on them yourself
#   .\remove-addon.ps1 -Id a,b -PrepareOnly
#
# Caveat for -Parallel: only the first instance authenticates immediately. The
# rest often log "[RestApi] TYPE:[WorkshopApi/DeleteAsset] ... Timeout" and then
# claim the project is not on the Workshop. Retrying File > Remove from Workshop
# in that same window is safe - the delete is idempotent. One instance costs
# roughly 1 GB of RAM, so stay below a third of physical memory.
param(
    [string[]]$Id = @(),
    # remove an existing project folder instead of a generated stub
    [string]$Project,
    [string]$StubRoot = (Join-Path $env:LOCALAPPDATA 'Temp\ArmaReforger-Removal-Stubs'),
    [string]$Workbench,
    [string]$GameAddons,
    [switch]$Parallel,
    [switch]$KeepStubs,
    # write the stub projects and stop; open Workbench yourself
    [switch]$PrepareOnly,
    [switch]$List,
    [string]$Author,
    [int]$TimeoutMinutes = 20,
    [int]$StaggerSeconds = 20
)

$ErrorActionPreference = 'Stop'
# -File cannot carry an array, so callers pass "a,b" - split it back
$Id = @($Id | ForEach-Object { $_ -split ',' } | Where-Object { $_.Trim() } | ForEach-Object { $_.Trim() })

. (Join-Path $PSScriptRoot 'find-arma.ps1')
if (-not $Workbench -or -not $GameAddons) {
    $arma = Find-Arma
    if (-not $Workbench) { $Workbench = $arma.Workbench }
    if (-not $GameAddons) { $GameAddons = $arma.GameAddons }
}

function Get-PublishedMods {
    param([string]$User)
    $uri = 'https://api.reforgermods.net/v2/mods?search=' + [uri]::EscapeDataString($User)
    $r = Invoke-RestMethod -Uri $uri -TimeoutSec 30 -Headers @{ 'User-Agent' = 'arma-reforger-ai-toolkit' }
    @($r.data) | Where-Object { $_.author -eq $User }
}

# A stub is enough to remove a published addon: Workbench only needs the GUID
# to be the one that was uploaded. The Configurations block is mandatory -
# without it you get "Can't get base configurations from game project file"
# and the engine never initialises.
function New-RemovalStub {
    param([string]$AssetId)
    $dir = Join-Path $StubRoot $AssetId
    New-Item -ItemType Directory -Force $dir | Out-Null
    $tpl = @"
GameProject {
 ID "RemoveStub_$AssetId"
 GUID "$AssetId"
 TITLE "RemoveStub $AssetId"
 Dependencies {
  "58D0FB3206B6F859"
 }
 Configurations {
  GameProjectConfig PC {
  }
  GameProjectConfig XBOX_ONE {
  }
  GameProjectConfig XBOX_SERIES {
  }
  GameProjectConfig PS4 {
  }
  GameProjectConfig PS5 {
  }
  GameProjectConfig HEADLESS {
  }
 }
}
"@
    $gproj = Join-Path $dir 'addon.gproj'
    Set-Content -Path $gproj -Value $tpl -Encoding ASCII
    $gproj
}

# The public page serves a cached 200 for minutes after a successful delete, so
# a plain GET lies. The random query parameter is what makes the answer real.
# The reforgermods API lags even longer and is useless as a delete check.
function Test-WorkshopGone {
    param([string]$AssetId, [int]$Attempts = 4, [int]$DelaySeconds = 8)
    for ($i = 1; $i -le $Attempts; $i++) {
        $uri = "https://reforger.armaplatform.com/workshop/$AssetId" + '?cb=' + [guid]::NewGuid().ToString('N')
        try {
            $resp = Invoke-WebRequest -Uri $uri -UseBasicParsing -TimeoutSec 30 `
                -Headers @{ 'Cache-Control' = 'no-cache'; 'Pragma' = 'no-cache'; 'User-Agent' = 'Mozilla/5.0' }
            if ($resp.StatusCode -eq 404) { return $true }
        }
        catch {
            $code = 0
            if ($_.Exception.Response) { $code = [int]$_.Exception.Response.StatusCode }
            if ($code -eq 404) { return $true }
        }
        if ($i -lt $Attempts) { Start-Sleep -Seconds $DelaySeconds }
    }
    $false
}

function Wait-ForWorkbench {
    while (Get-Process -Name ArmaReforgerWorkbenchSteamDiag -ErrorAction SilentlyContinue) { Start-Sleep -Seconds 3 }
}

if ($List) {
    if (-not $Author) { throw 'Pass -Author <workshop name> with -List.' }
    $mods = Get-PublishedMods -User $Author
    Write-Host "$($mods.Count) items returned for $Author (the search index lags, so Status is the truth)" -ForegroundColor Cyan
    $rows = foreach ($m in $mods) {
        [pscustomobject]@{
            id     = $m.id
            name   = $m.name
            status = if (Test-WorkshopGone -AssetId $m.id -Attempts 2 -DelaySeconds 3) { 'deleted' } else { 'live' }
        }
    }
    $rows | Format-Table -AutoSize
    exit 0
}

if (-not $Id -and -not $Project) {
    throw 'Nothing to do. Pass -Id <GUID> (repeat or comma-separated) or -Project <folder>, or -Author <name> -List.'
}

# Workbench must own the Steam identity; a running game or dedicated server
# makes it hang at startup or time out on WorkshopApi/DeleteAsset.
foreach ($name in 'ArmaReforgerSteam', 'ArmaReforgerServer') {
    $p = Get-Process -Name $name -ErrorAction SilentlyContinue
    if ($p) { throw "$name is running (pid $($p.Id | Select-Object -First 1)). Close the game and any dedicated server first." }
}

if (-not (Test-Path $Workbench)) { throw "Workbench not found: $Workbench" }
if (-not (Test-Path $GameAddons)) { throw "Game addons folder not found: $GameAddons" }
$Workbench = (Resolve-Path $Workbench).Path
$GameAddons = (Resolve-Path $GameAddons).Path

# Resolve targets: either an existing project, or one stub per GUID.
$targets = @()
if ($Project) {
    $p = (Resolve-Path $Project).Path
    $gproj = Join-Path $p 'addon.gproj'
    if (-not (Test-Path $gproj)) { throw "No addon.gproj in $p" }
    $guid = ([regex]::Match((Get-Content $gproj -Raw), 'GUID\s+"([0-9A-Fa-f]{16})"')).Groups[1].Value
    if (-not $guid) { throw "No GUID in $gproj" }
    $targets += [pscustomobject]@{ Id = $guid; Gproj = $gproj }
}
foreach ($assetId in $Id) {
    if ($assetId -notmatch '^[0-9A-Fa-f]{16}$') { throw "Not a Workshop GUID: $assetId" }
    $targets += [pscustomobject]@{ Id = $assetId.ToUpperInvariant(); Gproj = (New-RemovalStub -AssetId $assetId.ToUpperInvariant()) }
}

if ($PrepareOnly) {
    $targets | ForEach-Object { Write-Host "stub: $($_.Gproj)" }
    exit 0
}

$logFile = Join-Path $StubRoot 'removal-results.txt'
"=== removal started $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss') ===" | Set-Content $logFile
$results = @()
$procs = @()

foreach ($t in $targets) {
    if (-not $Parallel) { Wait-ForWorkbench }

    Write-Host ''
    Write-Host ('=' * 74) -ForegroundColor DarkGray
    Write-Host "  $($t.Id)" -ForegroundColor Cyan
    Write-Host '  File > Remove from Workshop  ->  confirm  ->  close this window' -ForegroundColor Yellow
    Write-Host ('=' * 74) -ForegroundColor DarkGray
    "OPEN  $($t.Id)" | Add-Content $logFile

    $procs += Start-Process -FilePath $Workbench -PassThru -ArgumentList @(
        '-wbModule=ResourceManager',
        '-gproj', "`"$($t.Gproj)`"",
        '-addonsDir', "`"$GameAddons`""
    ) -WorkingDirectory (Split-Path $Workbench)

    if ($Parallel) { Start-Sleep -Seconds $StaggerSeconds }
}

$deadline = (Get-Date).AddMinutes($TimeoutMinutes)
if ($Parallel) {
    while ($procs | Where-Object { -not $_.HasExited }) {
        if ((Get-Date) -gt $deadline) { break }
        Start-Sleep -Seconds 2
        foreach ($p in $procs) { $p.Refresh() }
    }
}
else {
    foreach ($p in $procs) {
        while (-not $p.HasExited) {
            if ((Get-Date) -gt $deadline) { break }
            Start-Sleep -Seconds 2
            $p.Refresh()
        }
    }
}
if ($procs | Where-Object { -not $_.HasExited }) {
    Write-Host "Timed out after $TimeoutMinutes min - leaving windows open, not killing them." -ForegroundColor Red
    "TIMEOUT" | Add-Content $logFile
    exit 2
}

Write-Host ''
Write-Host 'Verifying against the public page (cache-busted)...' -ForegroundColor DarkGray
foreach ($t in $targets) {
    $gone = Test-WorkshopGone -AssetId $t.Id
    if ($gone) {
        Write-Host "  GONE  $($t.Id)" -ForegroundColor Green
        "GONE  $($t.Id)" | Add-Content $logFile
    }
    else {
        Write-Host "  LIVE  $($t.Id)  - confirm dialog accepted? retry in the same window" -ForegroundColor Red
        "LIVE  $($t.Id)" | Add-Content $logFile
    }
    $results += [pscustomobject]@{ Id = $t.Id; Removed = $gone }
}

if (-not $KeepStubs) {
    foreach ($t in $targets) {
        $dir = Join-Path $StubRoot $t.Id
        if (Test-Path $dir) { Remove-Item $dir -Recurse -Force -ErrorAction SilentlyContinue }
    }
}

$results | Format-Table -AutoSize
"=== removal finished $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss') ===" | Add-Content $logFile
Write-Host "Log: $logFile" -ForegroundColor DarkGray

if ($results | Where-Object { -not $_.Removed }) { exit 1 }
