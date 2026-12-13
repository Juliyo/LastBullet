# End-to-end network check: the dedicated server with bots and two real ENet
# clients (LastBulletTests --peer) on loopback. Both must see the same winner.
param([string]$Build = "build")
$ErrorActionPreference = 'Stop'
Push-Location "$PSScriptRoot\.."
$children = @()
try {
    $server = Start-Process "$Build\LastBulletServer.exe" -ArgumentList '--port 39617 --bots 4 --difficulty 3 --goal 3' `
        -WindowStyle Hidden -PassThru -RedirectStandardOutput "$Build/server.log" -RedirectStandardError "$Build/server.err"
    $children += $server
    Start-Sleep -Milliseconds 300
    if ($server.HasExited) { throw (Get-Content "$Build/server.err" -Raw) }
    $clients = foreach ($name in 'Alpha', 'Bravo') {
        $p = Start-Process "$Build\LastBulletTests.exe" -ArgumentList "--peer $name 127.0.0.1:39617" -WindowStyle Hidden `
            -PassThru -RedirectStandardOutput "$Build/$name.log" -RedirectStandardError "$Build/$name.err"
        $null = $p.Handle # Windows PowerShell needs a cached handle when output is redirected.
        $children += $p
        $p
    }
    foreach ($p in $clients) {
        if (!$p.WaitForExit(60000) -or $p.ExitCode -ne 0) {
            Get-Content "$Build/Alpha.err", "$Build/Bravo.err"
            throw 'Network check failed'
        }
    }
    Get-Content "$Build/Alpha.log", "$Build/Bravo.log"
    if ((Get-Content "$Build/Alpha.log")[0] -ne (Get-Content "$Build/Bravo.log")[0]) { throw 'Clients disagree about the winner' }
    'Network check passed'
} finally {
    foreach ($p in $children) { if (!$p.HasExited) { $p.Kill(); $p.WaitForExit() } }
    Pop-Location
}
