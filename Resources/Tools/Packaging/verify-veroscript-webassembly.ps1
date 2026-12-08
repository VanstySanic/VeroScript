#Requires -Version 5.1
# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

[CmdletBinding(DefaultParameterSetName = 'Verify')]
param(
	[Parameter(Mandatory = $true, ParameterSetName = 'Verify')]
	[string]$ArtifactDirectory,
	[Parameter(Mandatory = $true, ParameterSetName = 'Prerequisites')]
	[switch]$PrerequisitesOnly,
	[ValidateSet('Debug', 'Release')]
	[string]$Configuration = 'Release'
)

$ErrorActionPreference = 'Stop'
$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot '../../..')).Path
$ModuleRoot = (Resolve-Path (Join-Path $PSScriptRoot '../../..')).Path
$ModuleRelative = if ($ModuleRoot -eq $RepoRoot) { '.' }
else
{
	$ModuleRoot.Substring($RepoRoot.TrimEnd('\', '/').Length + 1)
}
$WebAssemblyRoot = Join-Path $RepoRoot "$ModuleRelative\Extensions\Platform\WebAssembly\VeroScriptWebAssembly"
$NormalizedConfiguration = if ($Configuration -ieq 'Debug') { 'Debug' }
else
{
	'Release'
}

function Invoke-Checked([string]$FilePath, [string[]]$Arguments)
{
	$null = Get-Command $FilePath -ErrorAction Stop
	# Windows PowerShell turns redirected native stderr into error records.
	# Tools also write progress there; their exit code decides success.
	$ErrorActionPreference = 'Continue'
	$global:LASTEXITCODE = 1
	& $FilePath @Arguments 2>&1 | ForEach-Object { $_.ToString() }
	if ($LASTEXITCODE -ne 0) {
		throw "Command failed ($LASTEXITCODE): $FilePath $($Arguments -join ' ')"
	}
}

$NodeLauncher = if ($env:EMSDK_NODE -and (Test-Path -LiteralPath $env:EMSDK_NODE -PathType Leaf)) {
	(Resolve-Path -LiteralPath $env:EMSDK_NODE).Path
}
else
{
	$Node = Get-Command node, node.exe -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
	if ($Node) { $Node.Source }
	else
	{
		$null
	}
}
if (-not $NodeLauncher) {
	throw 'Node.js 20 or newer is required to verify the generated WebAssembly SDK.'
}

# A PATH entry can be a launcher. Encode the probe so paths with Unicode
# characters survive the Windows PowerShell console code page.
$NodeProbe = "Buffer.from(JSON.stringify({executable:process.execPath,version:process.versions.node})).toString('base64')"
$NodeOutput = & $NodeLauncher '-p' $NodeProbe
if ($LASTEXITCODE -ne 0) {
	throw "Could not inspect the Node.js runtime selected by $NodeLauncher."
}
$NodeRuntime = try {
	if ($NodeOutput -isnot [string]) { throw 'Expected one probe result.' }
	[Text.Encoding]::UTF8.GetString([Convert]::FromBase64String($NodeOutput)) | ConvertFrom-Json -ErrorAction Stop
}
catch
{
	throw "Invalid Node.js runtime probe output from $NodeLauncher."
}
[version]$NodeVersion = $null
$AbsolutePathPattern = '^(?:[a-zA-Z]:[\\/]|\\\\|/)'
if ($NodeRuntime.executable -isnot [string] -or
	$NodeRuntime.executable -notmatch $AbsolutePathPattern -or
	-not (Test-Path -LiteralPath $NodeRuntime.executable -PathType Leaf) -or
	$NodeRuntime.version -isnot [string] -or
	-not [version]::TryParse(($NodeRuntime.version -split '[-+]', 2)[0], [ref]$NodeVersion)) {
	throw "Invalid Node.js runtime probe output from $NodeLauncher."
}
$NodeCommand = (Resolve-Path -LiteralPath $NodeRuntime.executable).Path
if ($NodeVersion.Major -lt 20) {
	throw "Node.js 20 or newer is required to verify the WebAssembly SDK. Selected Node.js version $($NodeRuntime.version) ($NodeCommand)."
}

$NodeDirectory = Split-Path -Parent $NodeCommand
$OldPath = $env:PATH
$SelectedPath = $NodeDirectory + [IO.Path]::PathSeparator + $OldPath
$NpmCli = Join-Path $NodeDirectory 'node_modules/npm/bin/npm-cli.js'
$Npm = $null
if (-not (Test-Path -LiteralPath $NpmCli -PathType Leaf)) {
	$Npm = Get-Command npm, npm.cmd -ErrorAction SilentlyContinue | Select-Object -First 1
	if ($Npm) {
		$NpmCli = Join-Path (Split-Path -Parent $Npm.Source) 'node_modules/npm/bin/npm-cli.js'
	}
}
if ($Npm -and -not (Test-Path -LiteralPath $NpmCli -PathType Leaf)) {
	# Ask a standalone launcher for its CLI path without resolving or installing packages.
	$NpmProbe = "node -p Buffer.from(process.env.npm_execpath).toString('base64')"
	$env:PATH = $SelectedPath
	try {
		$NpmOutput = & $Npm.Source 'exec' '--offline' '--ignore-scripts' '--silent' '--call' $NpmProbe
		if ($LASTEXITCODE -eq 0 -and $NpmOutput -is [string]) {
			$DiscoveredNpmCli = [Text.Encoding]::UTF8.GetString([Convert]::FromBase64String($NpmOutput))
			if ($DiscoveredNpmCli -match $AbsolutePathPattern -and
				[IO.Path]::GetFileName($DiscoveredNpmCli) -eq 'npm-cli.js' -and
				(Test-Path -LiteralPath $DiscoveredNpmCli -PathType Leaf)) {
				$NpmCli = (Resolve-Path -LiteralPath $DiscoveredNpmCli).Path
			}
		}
	}
	catch
	{
		Write-Verbose "Could not resolve the npm CLI through $($Npm.Source)."
	}
	finally
	{
		$env:PATH = $OldPath
	}
}
if (-not (Test-Path -LiteralPath $NpmCli -PathType Leaf)) {
	throw 'Install npm alongside Node.js to type-check and browser-test the WebAssembly SDK.'
}

# Honor the global npm update selected by the standard Windows npm launchers.
$NpmPrefixScript = Join-Path (Split-Path -Parent $NpmCli) 'npm-prefix.js'
if (Test-Path -LiteralPath $NpmPrefixScript -PathType Leaf) {
	$NpmPrefix = & $NodeCommand $NpmPrefixScript
	if ($LASTEXITCODE -eq 0 -and $NpmPrefix -is [string] -and $NpmPrefix) {
		$GlobalNpmCli = Join-Path $NpmPrefix 'node_modules/npm/bin/npm-cli.js'
		if (Test-Path -LiteralPath $GlobalNpmCli -PathType Leaf) {
			$NpmCli = $GlobalNpmCli
		}
	}
}
if ($PrerequisitesOnly) {
	return
}

$ArtifactRoot = (Resolve-Path -LiteralPath $ArtifactDirectory).Path
$ArtifactAudit = Join-Path $WebAssemblyRoot 'Tests\VeroScriptWebAssemblyArtifactAudit.mjs'
$SmokeTest = Join-Path $WebAssemblyRoot 'Tests\VeroScriptWebAssemblySmoke.mjs'
$BindingsSmokeTest = Join-Path $WebAssemblyRoot 'Tests\VeroScriptWebAssemblyBindingsSmoke.mjs'
# Launch the npm CLI with the selected Node and use it for npm script subprocesses.
$env:PATH = $SelectedPath
try {
	Write-Host 'Type-checking WebAssembly SDK bindings and declarations...' -ForegroundColor Cyan
	Push-Location $WebAssemblyRoot
	try {
		Invoke-Checked $NodeCommand @($NpmCli, 'ci', '--no-audit', '--no-fund')
		Invoke-Checked $NodeCommand @($NpmCli, 'run', 'typecheck')
	}
	finally
	{
		Pop-Location
	}

	Write-Host 'Validating staged WebAssembly SDK artifacts...' -ForegroundColor Cyan
	Invoke-Checked $NodeCommand @($ArtifactAudit, $ArtifactRoot, $NormalizedConfiguration)
	Invoke-Checked $NodeCommand @($SmokeTest, (Join-Path $ArtifactRoot 'veroscript-engine.mjs'))
	Invoke-Checked $NodeCommand @(
		$SmokeTest,
		(Join-Path $ArtifactRoot 'veroscript-engine-fast.mjs'),
		'--non-interactive'
	)
	Invoke-Checked $NodeCommand @(
		$BindingsSmokeTest,
		(Join-Path $ArtifactRoot 'veroscript-webassembly.ts')
	)
	Invoke-Checked $NodeCommand @(
		$NpmCli,
		'--prefix',
		$WebAssemblyRoot,
		'run',
		'test:browser',
		'--',
		$ArtifactRoot
	)
}
finally
{
	$env:PATH = $OldPath
}

Write-Host "VeroScript WebAssembly SDK verification passed: $ArtifactRoot" -ForegroundColor Green
