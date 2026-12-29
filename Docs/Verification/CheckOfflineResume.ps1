# Run against a compiled Win64 Development Editor project.
param(
    [string]$Project = (Join-Path $PSScriptRoot '../../GardenOfRealms.uproject'),
    [string]$Engine = 'D:/Epic Games/UE_5.9/Engine',
    [int]$Port = 18762
)
$ErrorActionPreference = 'Stop'
$projectFile = (Resolve-Path -LiteralPath $Project).Path
$editor = (Resolve-Path -LiteralPath (Join-Path $Engine 'Binaries/Win64/UnrealEditor-Cmd.exe')).Path
$saved = Join-Path (Split-Path -Parent $projectFile) 'Saved'
$run = [guid]::NewGuid().ToString('N').ToUpperInvariant()
$slots = foreach ($count in 2..5) {
    foreach ($step in 1103,1104,1200,1600) {
        Join-Path $saved ('SaveGames/RealmOffline_{0}{1}{2}.sav' -f $run.Substring(0,27),$count,$step)
    }
}
foreach ($slot in $slots) {
    if (Test-Path -LiteralPath $slot) { throw "Test slot already exists $slot" }
}
try {
    foreach ($phase in 'Write','Read') {
        $log = Join-Path $saved "Logs/Offline-$run-$phase.log"
        & $editor $projectFile -unattended -nosplash -nullrhi -nosound -NoLiveCoding "-ModelContextProtocolPort=$Port" "-abslog=$log" "-RealmOffline$phase=$run" "-ExecCmds=Automation RunTests GardenOfRealms.Save.Match;Quit" | Out-Null
        $code = $LASTEXITCODE
        $lines = Get-Content -LiteralPath $log
        $lines | Select-String 'OfflineProcess |LogAutomationController: Error|TEST COMPLETE' | ForEach-Object { $_.Line }
        if ($code -or !($lines -match 'Result=\{Success\}.*Path=\{GardenOfRealms.Save.Match\}') -or
            ($lines -match 'LogAutomationController: Error') -or !($lines -match 'TEST COMPLETE. EXIT CODE: 0')) {
            throw "Failed $phase automation. See $log"
        }
        foreach ($count in 2..5) {
            foreach ($step in 1103,1104,1200,1600) {
                if (@($lines -match "OfflineProcess $phase BAY_$count step $step bytes [1-9]").Count -ne 1) {
                    throw "Missing or repeated checkpoint BAY_$count step $step in $log"
                }
            }
        }
    }
}
finally {
    foreach ($slot in $slots) {
        if (Test-Path -LiteralPath $slot -PathType Leaf) { Remove-Item -LiteralPath $slot }
    }
}
