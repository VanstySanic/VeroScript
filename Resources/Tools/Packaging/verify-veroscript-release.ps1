#Requires -Version 5.1
# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

[CmdletBinding()]
param(
	[string]$ReleaseDirectory = '',
	[ValidatePattern('^\d+\.\d+\.\d+$')][string]$Version = '',
	[ValidateSet('win-x64','win-x86','win-arm64','linux-x64','linux-arm64','macos-x64','macos-arm64','android','ios','any','wasm32')]
	[string]$Target = 'win-x64',
	[switch]$AllTargets,
	[string[]]$ExpectPlan = @(),
	[string]$SummaryReport = '',
	[string]$PythonExecutable = '',
	[switch]$RequireSignedInstallers,
	[string]$SigningCertificateThumbprint = $env:VEROSCRIPT_SIGNING_CERTIFICATE_THUMBPRINT,
	[hashtable]$SignedBusinessVersions = @{},
	[switch]$RequireComplete,
	[string[]]$RequireBusiness = @(),
	[switch]$RequireAllOptional,
	[switch]$RequireQualified,
	[switch]$CheckSource,
	[int]$Jobs = 0
)
$ErrorActionPreference = 'Stop'
$RepoRoot = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../../..'))
. (Join-Path $PSScriptRoot 'veroscript-output.ps1')
if (-not $ReleaseDirectory)
{
	$ReleaseDirectory = Join-Path $RepoRoot 'Release'
}
$Root = if ([IO.Path]::IsPathRooted($ReleaseDirectory))
{
	[IO.Path]::GetFullPath($ReleaseDirectory)
}
else
{
	[IO.Path]::GetFullPath((Join-Path $RepoRoot $ReleaseDirectory))
}
if (-not $PythonExecutable)
{
	$Commands = @(Get-Command python3, python -All -CommandType Application -ErrorAction SilentlyContinue)
	$Python = $Commands | Where-Object { $_.Source -notmatch '[/\\]Microsoft[/\\]WindowsApps[/\\]' } | Select-Object -First 1
	if (-not $Python)
	{
		$Python = $Commands | Select-Object -First 1
	}
	if (-not $Python)
	{
		throw 'Python 3.11 or newer is required to audit a release.'
	}
	$PythonExecutable = $Python.Source
}
& $PythonExecutable -c 'import sys; sys.exit(0 if sys.version_info >= (3, 11) else 1)'
if ($LASTEXITCODE -ne 0)
{
	throw 'Python 3.11 or newer is required to audit a release.'
}
if ($AllTargets -and $PSBoundParameters.ContainsKey('Target'))
{
	throw '-AllTargets cannot be combined with -Target.'
}
if ($ExpectPlan.Count -gt 0 -and -not $AllTargets)
{
	throw '-ExpectPlan requires -AllTargets.'
}
if ($SummaryReport -and -not $AllTargets)
{
	throw '-SummaryReport requires -AllTargets.'
}
if ($AllTargets -and $RequireSignedInstallers)
{
	throw '-RequireSignedInstallers requires a single Windows -Target and cannot be combined with -AllTargets.'
}
$Collection = Test-Path -LiteralPath (Join-Path $Root 'release-index.json') -PathType Leaf
$AuditArguments = @('--release-directory', $Root, '--repo-root', $RepoRoot)
if ($AllTargets)
{
	$AuditArguments += '--all-targets'
	foreach ($PlanPath in $ExpectPlan)
	{
		if ($PlanPath)
		{
			$AuditArguments += @('--expect-plan', $PlanPath)
		}
	}
	if ($SummaryReport)
	{
		$AuditArguments += @('--summary-report', $SummaryReport)
	}
}
elseif ($Collection -or $PSBoundParameters.ContainsKey('Target'))
{
	$AuditArguments += @('--target', $Target)
}
if ($RequireComplete)
{
	$AuditArguments += '--require-complete'
}
foreach ($Business in $RequireBusiness)
{
	if ($Business)
	{
		$AuditArguments += @('--require-business', $Business)
	}
}
if ($RequireAllOptional)
{
	$AuditArguments += '--require-all-optional'
}
if ($RequireQualified)
{
	$AuditArguments += '--require-qualified'
}
if ($CheckSource)
{
	$AuditArguments += '--check-source'
}
if ($Version)
{
	$AuditArguments += @('--version', $Version)
}
if ($PSBoundParameters.ContainsKey('Jobs'))
{
	if ($Jobs -lt 1)
	{
		throw '-Jobs must be a positive integer.'
	}
	$AuditArguments += @('--jobs', [string]$Jobs)
}
# Validate schemas, paths and references before using their contents in PowerShell.
& $PythonExecutable (Join-Path $PSScriptRoot 'verify-veroscript-release.py') @AuditArguments
if ($LASTEXITCODE -ne 0)
{
	throw 'Release verification failed.'
}
if ($AllTargets)
{
	return
}
if ($Collection)
{
	$Index = Get-Content -LiteralPath (Join-Path $Root "indexes/$Target.json") -Raw -Encoding UTF8 | ConvertFrom-Json
	$IndexedBusinesses = @($Index.businesses.PSObject.Properties)
	if ($Version -and $IndexedBusinesses.Count -eq 0)
	{
		throw "Requested version $Version does not match an empty business index for $Target."
	}
	foreach ($Business in $IndexedBusinesses)
	{
		foreach ($Reference in $Business.Value.manifests)
		{
			if ($Version -and $Reference.version -ne $Version)
			{
				throw "Requested version $Version does not match indexed business $($Business.Name) ($($Reference.version)) for $Target."
			}
		}
	}
}
else
{
	$Manifest = Get-Content -LiteralPath (Join-Path $Root 'release-manifest.json') -Raw -Encoding UTF8 | ConvertFrom-Json
	if (-not $PSBoundParameters.ContainsKey('Target'))
	{
		$Target = [string]$Manifest.target
	}
	foreach ($Business in $Manifest.businessVersions.PSObject.Properties)
	{
		if (($null -eq $Manifest.selectedBusinesses -or @($Manifest.selectedBusinesses).Count -eq 0 -or $Business.Name -in $Manifest.selectedBusinesses) -and $Version -and $Business.Value -ne $Version)
		{
			throw 'Requested version does not match a candidate business version.'
		}
	}
	if ($null -eq $Manifest.businessVersions -and $Version -and $Manifest.version -ne $Version)
	{
		throw 'Requested version does not match the candidate version.'
	}
}
if ($RequireSignedInstallers)
{
	$Verifier = Join-Path $PSScriptRoot 'veroscript_installer.py'
	$ScopeJson = $SignedBusinessVersions | ConvertTo-Json -Compress
	$ScopeArgument = [Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes($ScopeJson))
	$PathsJson = & $PythonExecutable -B $Verifier signed-inventory $Root $Target $ScopeArgument
	if ($LASTEXITCODE -ne 0) { throw 'Windows installer signing inventory failed.' }
	$InstallerPaths = @($PathsJson | ConvertFrom-Json)
	if ($InstallerPaths.Count -eq 0) { throw 'Windows installer signing inventory is empty.' }
	. (Join-Path $PSScriptRoot 'veroscript-authenticode.ps1')
	$ExpectedInstallerVersion = $null
	if ($SignedBusinessVersions.Count -gt 0)
	{
		$ProjectPath = Join-Path (Get-VeroScriptModuleRoot $RepoRoot) 'VeroScriptInstaller/App/VeroScriptInstaller.csproj'
		$ExpectedInstallerVersion = [version](([xml](Get-Content -LiteralPath $ProjectPath -Raw)).Project.PropertyGroup.Version | Select-Object -First 1)
	}
	foreach ($Installer in $InstallerPaths)
	{
		$FileVersion = (Get-Item -LiteralPath $Installer).VersionInfo
		$EmbeddedVersion = [version]::new($FileVersion.FileMajorPart, $FileVersion.FileMinorPart, $FileVersion.FileBuildPart)
		if ($ExpectedInstallerVersion -and $EmbeddedVersion -ne $ExpectedInstallerVersion)
		{
			throw "Installer assembly version differs from the signed release scope: $Installer"
		}
		$RequireMaintenance = $null -ne $ExpectedInstallerVersion -or $EmbeddedVersion -ge [version]'0.3.1'
		Assert-VeroScriptSignedInstaller -Path $Installer -Target $Target -CertificateThumbprint $SigningCertificateThumbprint `
			-PythonExecutable $PythonExecutable -RequireMaintenance:$RequireMaintenance
	}
}
