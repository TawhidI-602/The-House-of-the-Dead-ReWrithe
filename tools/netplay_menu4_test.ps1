# 4P Online from the game's own menu (#117): the Host page's "4P Online: Up to 4 PCs", Start Game once -Joiners PCs are in
# (HOTD_ONLINE_TEST=host4:N), N menu joiners (address + password) on 127.0.0.1, hidden windows (HOTD_WINDOW_DISPLAY=99), --mute.
# Every PC plays -Frames frames (--autofire) (the host's menu game must start
# with the players the joiners got: before #117 it started with the menu's players and the host refused "Player 2's game is
# different at the start"). Prints PASS / FAIL; the exit code is 1 on a failure.
param([string]$Root = "$PSScriptRoot\..", [string]$Exe = "$PSScriptRoot\..\build\Release\hotd.exe",
      [string]$Scratch = "$env:TEMP\hotd_netplay_menu4_test", [int]$Port = 47980, [int]$Joiners = 3, [int]$Frames = 3000,
      [int]$TimeoutS = 240, [string]$Arcade = "", [string]$Pc = "", [string]$Extra = "")
$ErrorActionPreference = "Stop"
$Root = (Resolve-Path $Root).Path
$files = $(if ($Arcade) { " --arcade `"$Arcade`"" } else { "" }) + $(if ($Pc) { " --pc `"$Pc`"" } else { "" })
$common = "--root `"$Root`" --autofire --mute --lives-kept 1$files --stop-at $Frames $Extra"
New-Item -ItemType Directory -Force $Scratch | Out-Null
function Start-Hotd($name, $argList, $onlineTest) {
    New-Item -ItemType Directory -Force "$Scratch\pref_$name" | Out-Null
    $env:HOTD_PREF_DIR = "$Scratch\pref_$name"
    $env:HOTD_WINDOW_DISPLAY = "99"
    $env:HOTD_ONLINE_TEST = $onlineTest
    $p = Start-Process $Exe -ArgumentList $argList -NoNewWindow -PassThru -RedirectStandardOutput "$Scratch\$name.txt" -RedirectStandardError "$Scratch\$name.err"
    $null = $p.Handle
    Remove-Item Env:HOTD_ONLINE_TEST -ErrorAction SilentlyContinue
    try { $p.PriorityClass = "BelowNormal" } catch {}
    return $p
}
function Log-Of($name) { (Get-Content "$Scratch\$name.txt", "$Scratch\$name.err" -ErrorAction SilentlyContinue) -join "`n" }
$h = Start-Hotd "host" "$common --net-bind 127.0.0.1 --net-port $Port --upnp off --no-lan --code MENU4PCS1" "host4:$Joiners"
for ($i = 0; $i -lt 600 -and -not ((Log-Of "host") -match "join code"); $i++) { Start-Sleep -Milliseconds 100 }
$procs = @($h)
for ($k = 1; $k -le $Joiners; $k++) {
    $procs += Start-Hotd "c$k" "$common --net-timeout 60 --net-name c$k" "join:127.0.0.1:$Port|MENU4PCS1"
    Start-Sleep -Milliseconds 500
}
$deadline = (Get-Date).AddSeconds($TimeoutS)
foreach ($p in $procs) { $left = [int][Math]::Max(1000, ($deadline - (Get-Date)).TotalMilliseconds); $p.WaitForExit($left) | Out-Null }
foreach ($p in $procs) { if (-not $p.HasExited) { $p.Kill(); "  killed $($p.Id) (timed out)" } }
# --stop-at ends each PC at its own frame in a relayed game (a PC runs a frame or two ahead until the host's BYE reaches
# it), so the final hashes of different frames are not compared; the pass is: every PC's start state matched the host's
# ("every PC's game started the same", the start check #117 broke), the games ran to the stop with every state hash
# compared on the host and joiners (hashes_compared > 0) and no desync (desync_frame=-1, result ok or mismatch only)
$ok = $true
$hostLog = Log-Of "host"
if ($hostLog -notmatch "every PC's game started the same") { $ok = $false; "  host: the start check did not pass" }
foreach ($n in @("host") + (1..$Joiners | % { "c$_" })) {
    $line = (Log-Of $n) -split "`n" | Where-Object { $_ -match "^NET: result=" } | Select-Object -First 1
    if (-not $line) { $line = "(no NET: line)"; $ok = $false }
    elseif ($line -notmatch "^NET: result=(ok|mismatch) " -or $line -notmatch "desync_frame=-1" -or $line -notmatch "hashes_compared=[1-9]") { $ok = $false }
    "  ${n}: $line"
}
if ($ok) { "PASS: menu 4P Online, $($Joiners + 1) PCs, started the same, no desync" } else { "FAIL: menu 4P Online ($Joiners joiners)" }
exit $(if ($ok) { 0 } else { 1 })
