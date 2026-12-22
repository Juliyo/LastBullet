# End-to-end network check: the dedicated server with bots and two real ENet
# clients on loopback. Headless peers must agree on the winner. -Graphics
# starts the actual OpenGL game twice and verifies that both enter play.
param([string]$Build = "build", [string]$Server = "", [switch]$WaitForPlayers, [switch]$Arsenal, [switch]$Core, [switch]$Heist,
      [switch]$Graphics, [string]$Client = "", [ValidateRange(1,65535)][int]$Port = 39617,
      [switch]$Vertice, [switch]$Distrito, [switch]$Haneul, [string]$WorkingDirectory = "")
$ErrorActionPreference = 'Stop'
Push-Location "$PSScriptRoot\.."
$children = @()
try {
    if (!$WorkingDirectory) { $WorkingDirectory = $PWD.Path }
    if (!$Server) { $Server = "$Build\LastBulletServer.exe" }
    if (!$Client) { $Client = "$Build\LastBullet.exe" }
    $map = if ($Haneul) { 'haneul' } elseif ($Heist -or $Distrito) { 'distrito' } elseif ($Vertice) { 'vertice' } else { 'landing' }
    $arguments = "--port $Port --bots $(if ($Heist -and $Haneul) { 10 } elseif ($Heist) { 7 } else { 4 }) --difficulty 3 --goal 3 --map $map"
    if ($WaitForPlayers) { $arguments += ' --wait-for 2' }
    $mode = if ($Heist) { ' --heist' } elseif ($Core) { ' --core' } elseif ($Arsenal) { ' --arsenal' } else { '' }
    $arguments += $mode
    $serverProcess = Start-Process -FilePath $Server -WorkingDirectory $WorkingDirectory -ArgumentList $arguments `
        -WindowStyle Hidden -PassThru -RedirectStandardOutput "$Build/server.log" -RedirectStandardError "$Build/server.err"
    $children += $serverProcess
    Start-Sleep -Milliseconds 300
    if ($serverProcess.HasExited) { throw (Get-Content "$Build/server.err" -Raw) }
    $clients = foreach ($name in 'Alpha', 'Bravo') {
        if ($Graphics) {
            $exe = $Client
            $argsForClient = "--smoke --size 1280x720 --name $name --connect 127.0.0.1:$Port"
        } else {
            $exe = "$Build\LastBulletTests.exe"
            $argsForClient = "--peer $name 127.0.0.1:$Port$mode --expect-map $map"
        }
        $p = Start-Process $exe -WorkingDirectory $WorkingDirectory -ArgumentList $argsForClient -WindowStyle Hidden `
            -PassThru -RedirectStandardOutput "$Build/$name.log" -RedirectStandardError "$Build/$name.err"
        $null = $p.Handle # Windows PowerShell needs a cached handle when output is redirected.
        $children += $p
        $p
    }
    foreach ($p in $clients) {
        if (!$p.WaitForExit($(if ($Heist) { 210000 } else { 60000 })) -or $p.ExitCode -ne 0) {
            Get-Content "$Build/Alpha.err", "$Build/Bravo.err"
            throw 'Network check failed'
        }
    }
    Get-Content "$Build/Alpha.log", "$Build/Bravo.log"
    if ($Graphics) {
        $modeName = if ($Heist) { 'Heist' } elseif ($Core) { 'Core' } elseif ($Arsenal) { 'Arsenal' } else { 'Classic' }
        $slots = foreach ($name in 'Alpha', 'Bravo') {
            $log = Get-Content "$Build/$name.log" -Raw
            if ($log -match '(?m)^(?:ERROR:|WARNING: (?:MODEL|FILEIO|TEXTURE|SHADER):).*$') {
                throw "$name had a rendering or resource error: $($Matches[0])"
            }
            if ($log -notmatch "playing $modeName, slot (\d+), humans 2, round \d+, map $map") {
                throw "$name did not see both players in $modeName on $map"
            }
            $Matches[1]
        }
        if ($slots[0] -eq $slots[1]) { throw 'Two clients were assigned the same slot' }
    } else {
        $alpha = Get-Content "$Build/Alpha.log" -TotalCount 1
        $bravo = Get-Content "$Build/Bravo.log" -TotalCount 1
        if ($alpha -notmatch '^winner .+' -or $alpha -ne $bravo) { throw 'Clients disagree about the winner' }
    }
    if ($WaitForPlayers -and !(Select-String -LiteralPath "$Build/server.log" -Pattern '^Starting with 2 human')) {
        throw 'Dedicated server did not start after two human clients joined'
    }
} finally {
    foreach ($p in $children) { if (!$p.HasExited) { $p.Kill(); $p.WaitForExit() } }
    Pop-Location
}
'Network check passed'
