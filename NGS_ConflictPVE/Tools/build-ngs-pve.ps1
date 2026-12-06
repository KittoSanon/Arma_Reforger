[CmdletBinding()]
param(
	[string]$Preset = "default",
	[string]$SyncTo
)

$ErrorActionPreference = "Stop"
$addonRoot = Split-Path -Parent $PSScriptRoot

function Read-JsonFile {
	param([string]$Path)

	if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) {
		throw "Required JSON file not found: $Path"
	}

	try {
		return (Get-Content -LiteralPath $Path -Raw | ConvertFrom-Json -ErrorAction Stop)
	}
	catch {
		throw "Invalid JSON in '$Path': $($_.Exception.Message)"
	}
}

function Test-IntegerRange {
	param(
		[string]$Name,
		[int]$Value,
		[int]$Minimum,
		[int]$Maximum
	)

	if ($Value -lt $Minimum -or $Value -gt $Maximum) {
		throw "$Name must be between $Minimum and $Maximum; found $Value."
	}
}

$presetPath = $Preset
if (-not [System.IO.Path]::IsPathRooted($presetPath)) {
	if (-not [System.IO.Path]::HasExtension($presetPath)) {
		$presetPath = Join-Path "Configs\presets" ($presetPath + ".json")
	}

	$presetPath = Join-Path $addonRoot $presetPath
}

$presetConfig = Read-JsonFile -Path $presetPath
if ($presetConfig.configVersion -ne 1) {
	throw "Unsupported preset configVersion in '$presetPath'."
}

if (-not $presetConfig.gameplay -or -not $presetConfig.limits -or [string]::IsNullOrWhiteSpace($presetConfig.modpack)) {
	throw "Preset must provide gameplay paths, limits, and a modpack path."
}

Test-IntegerRange -Name "limits.maxActiveEnemyFobs" -Value $presetConfig.limits.maxActiveEnemyFobs -Minimum 1 -Maximum 1
Test-IntegerRange -Name "limits.maxPlayers" -Value $presetConfig.limits.maxPlayers -Minimum 1 -Maximum 128
Test-IntegerRange -Name "limits.maxActiveEnemyAi" -Value $presetConfig.limits.maxActiveEnemyAi -Minimum 0 -Maximum 128
Test-IntegerRange -Name "limits.maxActiveEnemyVehicles" -Value $presetConfig.limits.maxActiveEnemyVehicles -Minimum 0 -Maximum 32
Test-IntegerRange -Name "limits.maxActiveEnemyAircraft" -Value $presetConfig.limits.maxActiveEnemyAircraft -Minimum 0 -Maximum 8
Test-IntegerRange -Name "limits.maxActiveFriendlyAircraft" -Value $presetConfig.limits.maxActiveFriendlyAircraft -Minimum 0 -Maximum 8
Test-IntegerRange -Name "limits.maxActivePatrolHelicopters" -Value $presetConfig.limits.maxActivePatrolHelicopters -Minimum 0 -Maximum 4

$gameplayPaths = @(
	$presetConfig.gameplay.fobLoop,
	$presetConfig.gameplay.cleanup,
	$presetConfig.gameplay.aiAndVehicles
)

foreach ($relativePath in $gameplayPaths) {
	if ([string]::IsNullOrWhiteSpace($relativePath)) {
		throw "Preset contains an empty gameplay config path."
	}

	$path = Join-Path $addonRoot $relativePath
	$config = Read-JsonFile -Path $path
	if ($config.configVersion -ne 1) {
		throw "Unsupported configVersion in '$path'."
	}
}

$modpackPath = Join-Path $addonRoot $presetConfig.modpack
$modpack = Read-JsonFile -Path $modpackPath
if ($modpack.configVersion -ne 1 -or -not $modpack.resources) {
	throw "Modpack '$modpackPath' must have configVersion 1 and a resources object."
}

$resourceLists = @(
	"friendlyMob",
	"friendlyFob",
	"supplyPoints",
	"enemyFob",
	"enemyAi",
	"enemyGroundVehicles",
	"enemyPatrolHelicopters",
	"enemyAircraft",
	"friendlyAircraft"
)

foreach ($listName in $resourceLists) {
	$list = $modpack.resources.$listName
	if ($null -eq $list) {
		throw "Modpack '$modpackPath' is missing resources.$listName."
	}

	foreach ($resourceId in $list) {
		if ([string]::IsNullOrWhiteSpace([string]$resourceId)) {
			throw "Modpack '$modpackPath' contains an empty resource ID in '$listName'."
		}
	}
}

if ($SyncTo) {
	$sourceConfigRoot = [System.IO.Path]::GetFullPath((Join-Path $addonRoot "Configs"))
	$targetRoot = [System.IO.Path]::GetFullPath($SyncTo)
	$targetConfigRoot = [System.IO.Path]::GetFullPath((Join-Path $targetRoot "Configs"))
	$sourcePrefix = $sourceConfigRoot.TrimEnd('\') + '\'

	if ($targetConfigRoot.Equals($sourceConfigRoot, [System.StringComparison]::OrdinalIgnoreCase) -or $targetConfigRoot.StartsWith($sourcePrefix, [System.StringComparison]::OrdinalIgnoreCase)) {
		throw "Sync target must not be the addon's Configs folder or a folder inside it."
	}

	if (-not (Test-Path -LiteralPath $targetConfigRoot -PathType Container)) {
		New-Item -ItemType Directory -Path $targetConfigRoot -Force | Out-Null
	}

	Copy-Item -Path (Join-Path $sourceConfigRoot "*") -Destination $targetConfigRoot -Recurse -Force
	Write-Output "Synced Configs to '$targetConfigRoot'."
}

Write-Output "Preset '$($presetConfig.name)' and its referenced JSON configs are valid."
if ($modpack.resources.enemyFob.Count -eq 0) {
	Write-Warning "No enemyFob prefab IDs are configured; enemy FOBs will not spawn until valid resource IDs are added."
}
