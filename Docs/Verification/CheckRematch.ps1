# Run against an unpacked Win64 Development build, with each human seat in its own process.
param(
	[Parameter(Mandatory)][string]$WindowsRoot,
	[ValidateRange(2, 5)][int]$Seats = 5,
	[ValidateRange(2, 5)][int]$Humans = 2,
	[ValidateRange(1, 100)][int]$Rounds = 20,
	[ValidateRange(0, 100)][int]$Lag = 100,
	[ValidateRange(0, 2)][int]$Loss = 2,
	[string]$LogRoot = 'Saved/Verification'
)
$ErrorActionPreference = 'Stop'
if ($Humans -gt $Seats) { throw 'More connected players than seats' }
$exe = (Resolve-Path (Join-Path $WindowsRoot 'GardenOfRealms/Binaries/Win64/GardenOfRealms.exe')).Path
$label = "L07-$Seats-$Humans-$Rounds-$Lag-$Loss-$(Get-Date -Format yyyyMMdd-HHmmss)"
$logs = (New-Item -ItemType Directory -Force -Path $LogRoot).FullName
$prefix = Join-Path $logs $label
$scenario = "$Seats $Humans $Rounds"
$peers = [ordered]@{}
function Start-RealmTestPlayer([string]$Name, [string]$Command) {
	$arguments = @(
		'-nullrhi', '-nosound', '-NoSplash', '-NoAnalytics', '-unattended', '-FORCELOGFLUSH',
		'-RealmBattleLog', "-PktLag=$Lag", "-PktLoss=$Loss",
		('"-abslog=' + $prefix + '-' + $Name + '.log"'),
		('"-ExecCmds=t.MaxFPS 45,Realm.TestRematch ' + $Command + '"')
	)
	Start-Process -FilePath $exe -WorkingDirectory (Split-Path $exe) -ArgumentList $arguments -WindowStyle Hidden -PassThru
}
Write-Output "Running $label"
$peers.host = Start-RealmTestPlayer 'host' "Host $scenario"
$address = $null
for ($i = 0; $i -lt 100 -and !$peers.host.HasExited; $i++) {
	Start-Sleep -Milliseconds 400
	if (Test-Path "$prefix-host.log") {
		$created = Select-String "$prefix-host.log" -Pattern 'RealmLAN action=1 success=1 rooms=0 ([0-9.:]+)' | Select-Object -First 1
		if ($created) {
			$address = $created.Matches[0].Groups[1].Value
			break
		}
	}
}
if (!$address) { throw "Host did not start. See $label-host.log" }
for ($i = 1; $i -lt $Humans; $i++) {
	$peers["client$i"] = Start-RealmTestPlayer "client$i" "Client $scenario $address"
	Start-Sleep -Milliseconds 450
}
$deadline = [DateTime]::UtcNow.AddSeconds(110 + 18 * $Rounds)
foreach ($peer in $peers.Values) {
	$limit = [Math]::Max(1, [int]($deadline - [DateTime]::UtcNow).TotalMilliseconds)
	if (!$peer.WaitForExit($limit)) { throw "$label timed out" }
}
$expected = $null
$uniqueSeats = @{}
foreach ($name in $peers.Keys) {
	$file = "$prefix-$name.log"
	$log = Get-Content -Raw -LiteralPath $file
	if ($peers[$name].ExitCode -ne 0 -or $log -match 'Fatal error|Ensure condition failed|RematchPeer failed|Realm takeover') {
		throw "Process error in $file"
	}
	if (($Lag -and $log -notmatch "PktLag set to $Lag\b") -or ($Loss -and $log -notmatch "PktLoss set to $Loss\b")) {
		throw "Missing packet simulation in $file"
	}
	if ($log -notmatch "RematchPeer passed seats=$Seats humans=$Humans rounds=$Rounds seat=(\d+)") {
		throw "No completion in $file"
	}
	$seat = [int]$Matches[1]
	if ($uniqueSeats.ContainsKey($seat) -or $seat -ge $Humans) { throw "Invalid seat in $file" }
	$uniqueSeats[$seat] = $true
	$results = [regex]::Matches($log, "RematchPeer round=(\d+) seat=$seat winner=(\d+) step=(\d+)")
	$returns = [regex]::Matches($log, "RematchPeer return=(\d+) seat=$seat revision=(\d+)")
	if ($results.Count -ne $Rounds -or $returns.Count -ne $Rounds) { throw "Missing rounds in $file" }
	$summary = for ($i = 0; $i -lt $Rounds; $i++) {
		$result = $results[$i].Groups
		$back = $returns[$i].Groups
		if ([int]$result[1].Value -ne ($i + 1) -or [int]$back[1].Value -ne ($i + 1) -or [int]$result[2].Value -ne ($Seats - 1)) {
			throw "Unexpected round or winner in $file"
		}
		"$($result[1].Value),$($result[2].Value),$($result[3].Value),$($back[2].Value)"
	}
	if ($name -eq 'host') {
		$expected = $summary -join '|'
		foreach ($id in 0..($Humans - 1)) {
			$orders = [regex]::Matches($log, "BattlePeer order seat=$id seq=1 result=0\b")
			if ($orders.Count -ne $Rounds) { throw "Wrong command count for seat $id in $file" }
		}
	} elseif (($summary -join '|') -ne $expected) {
		throw "Mismatched result or revision in $file"
	}
}
Write-Output "Passed $label"
Write-Output $expected
