# Capture-Strap.ps1: the start of the game with and without the fast strap screen (MKW_FAST_STRAP, upstream #510).
# Boots the multiplayer menus headless and lets port 1 walk into a race, once each way, with a warm and with a cold
# shader cache (warm only by default). Fades 1 and 2 are the strap screen's and may be short with the switch on; every later fade must be as
# long as with it off. Also: the start-up cover goes in every run (the start-up sound is let go by the same check).
# Pictures come from the game's own frames only and pair up by fade number and update: one sheet per cache, off | on.
#
#   .\Launcher\Capture-Strap.ps1 -ExeDir "$env:LOCALAPPDATA\Programs\WiiCompiled\MergePlay" -OutDir D:\caps\strap
#
# The race is a 12-player one from the menus with MKW_LOAD_LOG=1, so each run's console.log has the load times too.
#
# The sound itself and the look of the cover aren't in a headless run: those two are for the playtest.
param(
    [Parameter(Mandatory = $true)][string]$ExeDir,
    [Parameter(Mandatory = $true)][string]$OutDir,
    [ValidateSet('warm', 'cold')][string[]]$Cache = @('warm'),
    [int]$Fades = 6,                                   # stop once this many are logged (8 is the most the game logs)
    [int]$RunTimeout = 420
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'Test-Slot.ps1')
Add-Type -AssemblyName System.Drawing

function Read-Log([string]$Path) {
    if (-not $Path -or -not (Test-Path -LiteralPath $Path)) { return @() }
    $in = [System.IO.File]::Open($Path, 'Open', 'Read', 'ReadWrite')   # the game still writes it
    try { return @((New-Object System.IO.StreamReader($in)).ReadToEnd() -split "`r?`n") } finally { $in.Dispose() }
}

# Rows of "fade N, update M": off on the left, on on the right.
function Save-Sheet([string]$Path, [string]$OffDir, [string]$OnDir) {
    $names = @(Get-ChildItem $OffDir, $OnDir -Filter 'fade-*.bmp' | ForEach-Object { $_.BaseName } | Sort-Object -Unique |
        Where-Object { $_ -match '^fade-(\d+)-(\d+)$' -and [int]$Matches[1] -le 4 })
    if (-not $names) { return }
    $w = 480; $h = 270; $label = 20
    $sheet = New-Object System.Drawing.Bitmap(($w * 2 + 6), (($h + $label) * $names.Count))
    $g = [System.Drawing.Graphics]::FromImage($sheet)
    $font = New-Object System.Drawing.Font('Segoe UI', 10)
    try {
        $g.Clear([System.Drawing.Color]::FromArgb(24, 24, 24))
        for ($i = 0; $i -lt $names.Count; $i++) {
            $y = $i * ($h + $label); $x = 0
            foreach ($side in @(@('off', $OffDir), @('on', $OnDir))) {
                $g.DrawString("$($names[$i])  MKW_FAST_STRAP $($side[0])", $font, [System.Drawing.Brushes]::White, $x, $y)
                $file = Join-Path $side[1] "$($names[$i]).bmp"
                if (Test-Path -LiteralPath $file) {
                    $img = [System.Drawing.Image]::FromFile($file)
                    try { $g.DrawImage($img, $x, $y + $label, $w, $h) } finally { $img.Dispose() }
                }
                $x += $w + 6
            }
        }
        $sheet.Save($Path, [System.Drawing.Imaging.ImageFormat]::Png)
    } finally { $font.Dispose(); $g.Dispose(); $sheet.Dispose() }
}

New-Item -ItemType Directory -Force $OutDir | Out-Null
$failed = 0
foreach ($c in $Cache) {
    $runs = @{}
    foreach ($fast in '0', '1') {
        $name = "$c-$(if ($fast -eq '1') { 'on' } else { 'off' })"
        $caps = Join-Path $OutDir $name
        if (Test-Path $caps) { Remove-Item -LiteralPath $caps -Recurse -Force }
        New-Item -ItemType Directory -Force $caps | Out-Null
        $slot = Enter-TestSlot -Kind PassFail
        try {
            $copyArgs = @{ ExeDir = $ExeDir; Name = "strap-$name" }
            if ($c -eq 'cold') { $copyArgs.ShaderCacheFrom = '' }
            $dir = New-TestCopy @copyArgs
            $vars = @{ MKW_MENU_BOOT = 'race'; MKW_EIGHT_VIEW = '1'; MKW_TEST_MENU_PLAYERS = '12'; MKW_TEST_SKIP_INTRO = '1'
                       MKW_TEST_END_RACE = '5'; MKW_FADE_LOG = '1'; MKW_LOAD_LOG = '1'; MKW_CAPTURE_DIR = $caps; MKW_FAST_STRAP = $fast }
            $t0 = Get-Date
            $proc = Start-TestGame -Dir $dir -Arguments @('--headless', '--race-players=4', '--race=0x08') -Env $vars
            $lines = @(); $done = $false
            while (-not $done -and -not $proc.HasExited -and ((Get-Date) - $t0).TotalSeconds -lt $RunTimeout) {
                Start-Sleep 2
                $folder = Find-TestRunFolder @(Join-Path $dir 'UserData\Logs') $proc.Id $t0
                if ($folder) { $lines = Read-Log (Join-Path $folder 'console.log') }
                $done = @($lines -match '\[fade\] \d+ ').Count -ge $Fades
            }
            Stop-TestGame $proc
            $lines | Set-Content -LiteralPath (Join-Path $caps 'console.log') -Encoding UTF8
            Remove-TestCopyFiles $dir
        } finally { Exit-TestSlot $slot }
        $length = @{}
        foreach ($l in $lines) { if ($l -match '\[fade\] (\d+) (in|out): (\d+) updates') { $length[[int]$Matches[1]] = @($Matches[2], [int]$Matches[3]) } }
        $cover = $null
        foreach ($l in $lines) { if ($l -match 'start-up cover gone at ([\d.]+) s') { $cover = $Matches[1]; break } }
        $runs[$fast] = $length
        $text = ($length.Keys | Sort-Object | ForEach-Object { "$_ $($length[$_][0]) $($length[$_][1])" }) -join ', '
        if ($cover) { "PASS $name`: the cover goes at $cover s; fades: $text" }
        else { "FAIL $name`: the start-up cover never went; fades: $text"; $failed++ }
        if ($length.Count -lt $Fades) { "FAIL $name`: $($length.Count) of $Fades fades in $RunTimeout s"; $failed++ }
    }
    $off = $runs['0']; $on = $runs['1']
    foreach ($n in 1..$Fades) {
        if (-not $off.ContainsKey($n) -or -not $on.ContainsKey($n)) { continue }   # (already a FAIL above)
        $same = $off[$n][0] -eq $on[$n][0]
        if ($n -le 2) { $ok = $same -and $on[$n][1] -le 2; $want = '2 updates at most' }
        else { $ok = $same -and $on[$n][1] -eq $off[$n][1]; $want = 'the same as off' }
        "$(if ($ok) { 'PASS' } else { 'FAIL' }) $c fade $n ($($off[$n][0])): off $($off[$n][1]), on $($on[$n][1]) updates; wanted $want"
        if (-not $ok) { $failed++ }
    }
    $png = Join-Path $OutDir "strap-$c.png"
    Save-Sheet $png (Join-Path $OutDir "$c-off") (Join-Path $OutDir "$c-on")
    if (Test-Path $png) { "sheet: $png" }
}
if ($failed) { "$failed problem(s)"; exit 1 }
'Fast strap screen: all as wanted'
exit 0
