# Grows the shipped shader list, runtime/assets/pipeline/initial_pipeline_cache.db (doc 55, "Growing the shipped list").
# Run it when characters, vehicles, Mii outfits or the Characters & Vehicles page's drawing change.
#
#   .\Launcher\Grow-PipelineList.ps1 -ExeDir <a test build's folder> -WorkDir <a new folder, about 120 MB>
#
# 30 headless runs, one at a time through a pass/fail slot (about 12 minutes on a quiet PC): Characters & Vehicles with
# 12 players, all 24 cards standing, then on each of the 12 vehicles, then on the Mii cards, then for battle. The shader
# recipes each run meets are kept from run to run; Merge-PipelineList.py adds the new ones to the shipped list.
# -Only V03c12,Mii runs just those. The games run below normal priority.
[CmdletBinding()]
param([Parameter(Mandatory = $true)][string]$ExeDir, [Parameter(Mandatory = $true)][string]$WorkDir, [string[]]$Only = @(), [switch]$NoMerge)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'Test-Slot.ps1')
$sheet = 'MKW_TEST_FRONT_END_MODELS'
$runs = [ordered]@{ Page = @{}; St00 = @{ $sheet = '100000' }; St12 = @{ $sheet = '100012' } }
foreach ($v in 0..11) { foreach ($c in '00', '12') { $runs["V{0:00}c$c" -f $v] = @{ $sheet = "1{0:00}1$c" -f $v } } }
$runs['Mii'] = @{ MKW_TEST_FRONT_END_MII = '1,2,3,4,5,6,7,8,9,10,11,12' }
$runs['Battle'] = @{ MKW_TEST_FRONT_END_MODE = '2' }
$runs['BattleKarts'] = @{ MKW_TEST_FRONT_END_MODE = '2'; $sheet = '100100' }
New-Item -ItemType Directory -Force $WorkDir | Out-Null
foreach ($name in $runs.Keys) {
    if ($Only.Count -gt 0 -and $Only -notcontains $name) { continue }
    $vars = @{ MKW_EIGHT_VIEW = '1'; MKW_EIGHT_VIEW_PADS = '1'; MKW_EIGHT_VIEW_PADS_CPU = '1'; MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'
               MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_DISPLAYS = '2' }
    foreach ($k in $runs[$name].Keys) { $vars[$k] = $runs[$name][$k] }
    $slot = Enter-TestSlot -Kind PassFail
    $proc = $null; $dir = $null
    try {
        $dir = New-TestCopy -ExeDir $ExeDir -Name $name
        $cache = Join-Path $dir 'UserData\Cache'
        Copy-Item (Join-Path $WorkDir '*cache.db*') $cache -Force
        $t0 = Get-Date
        $proc = Start-TestGame -Dir $dir -Arguments @('--headless', '--race-players=4', '--race=0x08') -Env $vars
        $seen = $null
        while (((Get-Date) - $t0).TotalSeconds -lt 300 -and -not $proc.HasExited) {
            Start-Sleep -Milliseconds 500
            try { if ($proc.PriorityClass -ne 'BelowNormal') { $proc.PriorityClass = 'BelowNormal' } } catch {}
            $log = Get-ChildItem (Join-Path $dir 'UserData\Logs\*\console.log') -ErrorAction SilentlyContinue | Select-Object -First 1
            if (-not $seen -and $log -and (Select-String -LiteralPath $log.FullName -Pattern 'page: characters: \d+ buttons' -Quiet)) { $seen = Get-Date }
            if ($seen -and ((Get-Date) - $seen).TotalSeconds -ge 7) { break }
        }
        Stop-TestGame $proc
        if (-not $seen) { throw "$name never got to Characters & Vehicles (its log: $dir\UserData\Logs)" }
        Get-ChildItem $WorkDir -Filter '*cache.db*' | Remove-Item
        Copy-Item (Join-Path $cache '*cache.db*') $WorkDir -Force
        "$name done"
    } finally {
        if ($proc) { Stop-TestGame $proc }
        if ($dir) { Remove-TestCopyFiles $dir }
        Exit-TestSlot $slot
    }
}
if (-not $NoMerge) { & python (Join-Path $PSScriptRoot 'Merge-PipelineList.py') $WorkDir (Join-Path $PSScriptRoot '..\runtime\assets\pipeline\initial_pipeline_cache.db') }
